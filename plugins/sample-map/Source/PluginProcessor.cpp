#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

namespace sm
{
namespace
{
constexpr double kPadSampleRate = 48000.0;
const char* kRateNames[] = { "1/8", "1/16", "1/32", "1/16T" };

juce::String laneToHex(const Pattern& p, int lane)
{
    juce::String s;
    for (int i = 0; i < kMaxSteps; ++i) s << juce::String::toHexString((int) p.vel[lane][i].load()).paddedLeft('0', 2);
    return s;
}
void laneFromHex(Pattern& p, int lane, const juce::String& s)
{
    for (int i = 0; i < kMaxSteps; ++i)
        p.vel[lane][i].store((uint8_t) juce::jlimit(0, 127, s.substring(i * 2, i * 2 + 2).getHexValue32()));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout SampleMapProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (int p = 0; p < kNumPads; ++p)
    {
        const String n = "Pad " + String(p + 1) + " ";
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { padParamId(p, "level"), 1 }, n + "Level", NormalisableRange<float>(-48.0f, 6.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel("dB")));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { padParamId(p, "pan"), 1 }, n + "Pan", NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { padParamId(p, "tune"), 1 }, n + "Tune", NormalisableRange<float>(-24.0f, 24.0f, 0.01f), 0.0f, AudioParameterFloatAttributes().withLabel("st")));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { padParamId(p, "decay"), 1 }, n + "Decay", NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { padParamId(p, "filter"), 1 }, n + "Filter", NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { padParamId(p, "start"), 1 }, n + "Start", NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
        // Two-state choices instead of bools: they restore exactly the value the host set (pluginval checks this).
        l.add(std::make_unique<AudioParameterChoice>(ParameterID { padParamId(p, "mute"), 1 }, n + "Mute", StringArray { "Off", "On" }, 0));
    }
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "master", 1 }, "Master", NormalisableRange<float>(-36.0f, 6.0f, 0.1f), -3.0f, AudioParameterFloatAttributes().withLabel("dB")));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "swing", 1 }, "Swing", NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "follow", 1 }, "Sequencer follows host", StringArray { "Off", "On" }, 1));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "rate", 1 }, "Step rate", StringArray(kRateNames, 4), 1));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "velsens", 1 }, "Velocity sensitivity", NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.7f));
    return l;
}

SampleMapProcessor::SampleMapProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout())
{
    for (int p = 0; p < kNumPads; ++p)
    {
        pLevel[(size_t) p] = apvts.getRawParameterValue(padParamId(p, "level"));
        pPan[(size_t) p] = apvts.getRawParameterValue(padParamId(p, "pan"));
        pTune[(size_t) p] = apvts.getRawParameterValue(padParamId(p, "tune"));
        pDecay[(size_t) p] = apvts.getRawParameterValue(padParamId(p, "decay"));
        pFilter[(size_t) p] = apvts.getRawParameterValue(padParamId(p, "filter"));
        pStart[(size_t) p] = apvts.getRawParameterValue(padParamId(p, "start"));
        pMute[(size_t) p] = apvts.getRawParameterValue(padParamId(p, "mute"));
    }
    pMaster = apvts.getRawParameterValue("master");
    pSwing = apvts.getRawParameterValue("swing");
    pFollow = apvts.getRawParameterValue("follow");
    pRate = apvts.getRawParameterValue("rate");
    pVelSens = apvts.getRawParameterValue("velsens");
    choke[3].store(1); choke[4].store(1);
    applyKit(0);
}

SampleMapProcessor::~SampleMapProcessor() = default;

bool SampleMapProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SampleMapProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    engine.prepare(sr);
    sequencer.prepare(sr);
    const int n = juce::jmax(samplesPerBlock, 32);
    scratchL.assign((size_t) n, 0.0f);
    scratchR.assign((size_t) n, 0.0f);
    seqTriggers.reserve(256);
    events.reserve(512);
    pendingOffs.reserve(256);
    pendingOffs.clear();
    wasPlaying = false;
}

PadParams SampleMapProcessor::currentPadParams(int p) const
{
    PadParams pp;
    pp.levelDb = pLevel[(size_t) p]->load();
    pp.pan = pPan[(size_t) p]->load();
    pp.tune = pTune[(size_t) p]->load();
    pp.decay = pDecay[(size_t) p]->load();
    pp.filter = pFilter[(size_t) p]->load();
    pp.start = pStart[(size_t) p]->load();
    pp.mute = pMute[(size_t) p]->load() > 0.5f;
    pp.velSens = pVelSens->load();
    pp.choke = choke[(size_t) p].load();
    pp.reverse = reverse[(size_t) p].load();
    return pp;
}

void SampleMapProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) { midi.clear(); return; }
    if ((int) scratchL.size() < n) { scratchL.resize((size_t) n); scratchR.resize((size_t) n); } // only if the host lied about the block size

    PadParams params[kNumPads];
    for (int p = 0; p < kNumPads; ++p) params[p] = currentPadParams(p);

    events.clear();
    // Incoming MIDI: notes 36..43 (C1..G1 in Live) play pads 1..8.
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int note = m.getNoteNumber();
            if (note >= 36 && note < 36 + kNumPads)
                events.push_back({ juce::jlimit(0, n - 1, meta.samplePosition), note - 36, m.getFloatVelocity() });
        }
    }
    midi.clear();

    // Pads clicked in the editor.
    const uint32_t ui = uiTriggers.exchange(0);
    for (int p = 0; p < kNumPads; ++p)
        if (ui & (1u << p)) events.push_back({ 0, p, uiVelocity[(size_t) p].load() });
    if (previewPending.exchange(false)) events.push_back({ 0, -1, 1.0f });

    // Sequencer.
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    bpm = juce::jlimit(20.0, 400.0, bpm);
    hostPlaying.store(playing);
    const auto rate = (StepRate) juce::jlimit(0, 3, (int) pRate->load());
    const float swing = pSwing->load();
    bool laneMute[kNumPads];
    for (int p = 0; p < kNumPads; ++p) laneMute[p] = params[p].mute;
    seqTriggers.clear();
    if (playing && pFollow->load() > 0.5f)
    {
        if (! wasPlaying) sequencer.reset();
        sequencer.process(ppq, bpm, n, pattern, rate, swing, seqTriggers, laneMute);
    }
    else if (internalPlay.load())
        sequencer.processInternal(bpm, n, pattern, rate, swing, seqTriggers, laneMute);
    else if (wasPlaying || sequencer.currentStep() >= 0)
        sequencer.stop();
    wasPlaying = playing && pFollow->load() > 0.5f;

    const int gate = juce::jmax(1, (int) (stepBeats(rate) * 0.5 * 60.0 / bpm * sr));
    for (auto& t : seqTriggers)
    {
        events.push_back({ t.offset, t.pad, t.velocity / 127.0f });
        // MIDI out on channel 10, so another track can record or play the pattern ("MIDI From: Sample Map").
        midi.addEvent(juce::MidiMessage::noteOn(10, 36 + t.pad, (juce::uint8) t.velocity), t.offset);
        if (pendingOffs.size() < pendingOffs.capacity()) pendingOffs.push_back({ t.offset + gate, 36 + t.pad });
    }
    for (auto it = pendingOffs.begin(); it != pendingOffs.end();)
    {
        if (it->samplesLeft < n)
        {
            midi.addEvent(juce::MidiMessage::noteOff(10, it->note), juce::jmax(0, it->samplesLeft));
            it = pendingOffs.erase(it);
        }
        else { it->samplesLeft -= n; ++it; }
    }
    std::stable_sort(events.begin(), events.end(), [] (const PadEvent& a, const PadEvent& b) { return a.offset < b.offset; });

    std::fill(scratchL.begin(), scratchL.begin() + n, 0.0f);
    std::fill(scratchR.begin(), scratchR.begin() + n, 0.0f);
    engine.process(scratchL.data(), scratchR.data(), n, events.data(), (int) events.size(), params);

    const float g = juce::Decibels::decibelsToGain(pMaster->load());
    if (buffer.getNumChannels() >= 2)
    {
        auto* l = buffer.getWritePointer(0);
        auto* r = buffer.getWritePointer(1);
        for (int i = 0; i < n; ++i)
        {
            l[i] = juce::jlimit(-4.0f, 4.0f, scratchL[(size_t) i] * g);
            r[i] = juce::jlimit(-4.0f, 4.0f, scratchR[(size_t) i] * g);
        }
    }
    else if (buffer.getNumChannels() == 1)
    {
        auto* m = buffer.getWritePointer(0);
        for (int i = 0; i < n; ++i) m[i] = juce::jlimit(-4.0f, 4.0f, 0.5f * (scratchL[(size_t) i] + scratchR[(size_t) i]) * g);
    }
}

// ---------------------------------------------------------------- samples

void SampleMapProcessor::retire(std::shared_ptr<const SampleData> s)
{
    // Replaced samples are kept for a few seconds, because the audio thread may still be reading them.
    // No timer here: hosts (and pluginval) may create and destroy the processor off the message thread.
    const juce::ScopedLock sl(retireLock);
    const auto now = juce::Time::getMillisecondCounter();
    retired.erase(std::remove_if(retired.begin(), retired.end(), [now] (auto& r) { return now - r.second > 3000; }), retired.end());
    if (s != nullptr) retired.push_back({ std::move(s), now });
}

void SampleMapProcessor::installSample(int pad, std::shared_ptr<const SampleData> s, const PadSource& src)
{
    if (pad < 0 || pad >= kNumPads) return;
    auto old = owned[(size_t) pad];
    owned[(size_t) pad] = s;
    sources[(size_t) pad] = src;
    padFeatures[(size_t) pad] = s ? analyse(*s) : Features();
    engine.setSample(pad, s.get());
    retire(old);
    ++stateVersion;
}

bool SampleMapProcessor::setPadFile(int pad, const juce::File& f)
{
    auto s = std::make_shared<SampleData>();
    PadSource src;
    src.type = PadSource::Type::File;
    src.path = f.getFullPathName();
    src.name = f.getFileNameWithoutExtension();
    if (! Library::readSample(f, *s, 10.0))
    {
        src.missing = true;
        installSample(pad, nullptr, src);
        return false;
    }
    Features feat = analyse(*s);
    src.category = classify(src.path.toStdString(), feat);
    installSample(pad, s, src);
    return true;
}

void SampleMapProcessor::setPadGen(int pad, const GenSpec& spec)
{
    auto s = std::make_shared<SampleData>(DrumGen::render(spec, kPadSampleRate));
    PadSource src;
    src.type = PadSource::Type::Gen;
    src.gen = spec;
    src.name = DrumGen::describe(spec);
    src.category = spec.category;
    installSample(pad, s, src);
}

void SampleMapProcessor::clearPad(int pad) { installSample(pad, nullptr, PadSource()); }

void SampleMapProcessor::triggerPad(int pad, float velocity)
{
    if (pad < 0 || pad >= kNumPads) return;
    uiVelocity[(size_t) pad].store(velocity);
    uiTriggers.fetch_or(1u << pad);
}

void SampleMapProcessor::previewSample(std::shared_ptr<const SampleData> s)
{
    if (s == nullptr) return;
    auto old = previewOwned;
    previewOwned = s;
    engine.setPreview(s.get());
    retire(old);
    previewPending.store(true);
}

void SampleMapProcessor::previewFile(const juce::File& f)
{
    auto s = std::make_shared<SampleData>();
    if (Library::readSample(f, *s, 6.0)) previewSample(s);
}

// ---------------------------------------------------------------- kits

void SampleMapProcessor::applyKit(int index)
{
    const auto& kits = factoryKits();
    if (index < 0 || index >= (int) kits.size()) return;
    const auto& k = kits[(size_t) index];
    currentProgram = index;
    kitName = k.name;
    for (int p = 0; p < kNumPads; ++p)
    {
        setPadGen(p, k.pads[(size_t) p]);
        auto set = [&] (const char* id, float v) {
            if (auto* prm = apvts.getParameter(padParamId(p, id))) prm->setValueNotifyingHost(prm->convertTo0to1(v));
        };
        set("level", k.levelDb[(size_t) p]); set("pan", k.pan[(size_t) p]); set("tune", k.tune[(size_t) p]);
        set("decay", k.decay[(size_t) p]); set("filter", k.filter[(size_t) p]); set("start", 0.0f); set("mute", 0.0f);
        pattern.setLane(p, k.lanes[(size_t) p]);
        reverse[(size_t) p].store(false);
        locked[(size_t) p].store(false);
    }
    pattern.length.store(k.length);
    if (auto* sw = apvts.getParameter("swing")) sw->setValueNotifyingHost(sw->convertTo0to1(k.swing));
    if (auto* rt = apvts.getParameter("rate")) rt->setValueNotifyingHost(rt->convertTo0to1((float) k.rate));
    ++stateVersion;
}

void SampleMapProcessor::setCurrentProgram(int index) { applyKit(index); }

const juce::String SampleMapProcessor::getProgramName(int index)
{
    const auto& kits = factoryKits();
    return index >= 0 && index < (int) kits.size() ? juce::String(kits[(size_t) index].name) : juce::String();
}

void SampleMapProcessor::randomKit(uint32_t seed, bool fromLibrary)
{
    Rng rng(seed * 7919u + 17u);
    auto snap = library->snapshot();
    for (int p = 0; p < kNumPads; ++p)
    {
        if (locked[(size_t) p].load()) continue;
        const Category role = padRole(p);
        std::vector<int> candidates;
        if (fromLibrary && snap)
            for (int i = 0; i < (int) snap->entries.size(); ++i)
                if (snap->entries[(size_t) i].category == role
                    || (role == Category::Tom && snap->entries[(size_t) i].category == Category::Bass808))
                    candidates.push_back(i);
        if (! candidates.empty())
            setPadFile(p, juce::File(snap->entries[(size_t) candidates[(size_t) rng.below((int) candidates.size())]].path));
        else
        {
            GenSpec g; g.category = role; g.seed = (uint32_t) (rng.next() % 100000u) + 1u;
            setPadGen(p, g);
        }
    }
}

void SampleMapProcessor::kitFromRegion(float cx, float cy, float radius)
{
    auto snap = library->snapshot();
    if (! snap || snap->entries.empty()) return;
    for (int p = 0; p < kNumPads; ++p)
    {
        if (locked[(size_t) p].load()) continue;
        const Category role = padRole(p);
        int best = -1, bestAny = -1;
        float bd = 1e9f, bdAny = 1e9f;
        for (int i = 0; i < (int) snap->entries.size(); ++i)
        {
            const auto& e = snap->entries[(size_t) i];
            const float d = std::hypot(e.x - cx, e.y - cy);
            // Prefer the pad's role; fall back to any sound inside the circle.
            if (e.category == role && d < bd) { bd = d; best = i; }
            if (d < bdAny && d <= radius)
            {
                bool used = false;
                for (int q = 0; q < p; ++q) if (sources[(size_t) q].path == e.path) used = true;
                if (! used) { bdAny = d; bestAny = i; }
            }
        }
        const int pick = (best >= 0 && bd <= radius * 2.5f) ? best : (bestAny >= 0 ? bestAny : best);
        if (pick >= 0) setPadFile(p, juce::File(snap->entries[(size_t) pick].path));
    }
}

bool SampleMapProcessor::swapSimilar(int pad, int direction)
{
    auto snap = library->snapshot();
    if (! snap || snap->entries.empty() || ! padFeatures[(size_t) pad].valid) return false;
    // Ranked list of neighbours of the pad's current sound; step through it.
    auto& chain = similarChain[(size_t) pad];
    const auto cur = sources[(size_t) pad].path;
    int pos = -1;
    for (int i = 0; i < (int) chain.size(); ++i)
        if ((size_t) chain[(size_t) i] < snap->entries.size() && snap->entries[(size_t) chain[(size_t) i]].path == cur) pos = i;
    if (pos < 0)
    {
        chain = snap->similar(padFeatures[(size_t) pad], 24, cur);
        const int self = snap->indexOf(cur);
        if (self >= 0) { chain.insert(chain.begin(), self); pos = 0; }
        else if (! chain.empty())
        {
            // The pad holds a generated hit or an outside file: jump to the closest library sound.
            return setPadFile(pad, juce::File(snap->entries[(size_t) chain[0]].path));
        }
    }
    if (chain.empty()) return false;
    const int next = juce::jlimit(0, (int) chain.size() - 1, pos + (direction >= 0 ? 1 : -1));
    if (next == pos) return false;
    return setPadFile(pad, juce::File(snap->entries[(size_t) chain[(size_t) next]].path));
}

void SampleMapProcessor::generateForPad(int pad, Category c, float variation, bool variationOfCurrent, uint32_t seed)
{
    if (pad < 0 || pad >= kNumPads) return;
    const auto& src = sources[(size_t) pad];
    if (variationOfCurrent && src.type == PadSource::Type::Gen)
    {
        // Variation of a generated sound: new seed near the old settings, stored as overrides.
        GenParams base = DrumGen::paramsFor(src.gen);
        GenParams v = DrumGen::vary(base, variation, seed);
        GenSpec s = src.gen;
        s.pitch = v.pitch; s.decay = v.decay; s.tone = v.tone; s.noise = v.noise; s.drive = v.drive;
        setPadGen(pad, s);
        return;
    }
    if (variationOfCurrent && padFeatures[(size_t) pad].valid)
    {
        // Variation of a sample: settings fitted to its analysis, then varied.
        const Category cat = src.category == Category::Other ? c : src.category;
        GenParams fit = DrumGen::fitTo(cat, padFeatures[(size_t) pad]);
        GenParams v = DrumGen::vary(fit, variation, seed);
        GenSpec s; s.category = cat; s.seed = seed;
        s.pitch = v.pitch; s.decay = v.decay; s.tone = v.tone; s.noise = v.noise; s.drive = v.drive;
        setPadGen(pad, s);
        return;
    }
    GenSpec s; s.category = c; s.seed = seed;
    if (variation < 0.999f)
    {
        // Lower "variation" keeps the sound closer to the category's typical settings.
        GenParams typical = DrumGen::paramsFor(c, 1), wild = DrumGen::paramsFor(c, seed);
        auto mix = [&] (float a, float b) { return a + (b - a) * variation; };
        s.pitch = mix(typical.pitch, wild.pitch); s.decay = mix(typical.decay, wild.decay);
        s.tone = mix(typical.tone, wild.tone); s.noise = mix(typical.noise, wild.noise); s.drive = mix(typical.drive, wild.drive);
    }
    setPadGen(pad, s);
}

juce::File SampleMapProcessor::saveGeneratedToLibrary(int pad)
{
    auto s = owned[(size_t) pad];
    const auto& src = sources[(size_t) pad];
    if (s == nullptr || src.type != PadSource::Type::Gen) return {};
    auto dir = Library::generatedFolder().getChildFile(categoryName(src.category));
    dir.createDirectory();
    auto f = dir.getNonexistentChildFile(juce::String(categoryKey(src.category)) + "_" + juce::String(src.gen.seed), ".wav", false);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os(f.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), s->sampleRate, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    const float* ch[2] = { s->left.data(), s->right.data() };
    w->writeFromFloatArrays(ch, 2, s->frames());
    w.reset();
    library->addFile(f);
    return f;
}

juce::File SampleMapProcessor::renderPadToFile(int pad, const juce::File& dest) const
{
    auto s = owned[(size_t) pad];
    if (s == nullptr) return {};
    // Offline render through the pad engine, so tune, decay, filter, start and reverse are baked in.
    PadEngine e;
    e.prepare(s->sampleRate);
    e.setSample(0, s.get());
    PadParams arr[kNumPads];
    arr[0] = currentPadParams(pad);
    arr[0].mute = false; arr[0].choke = 0; arr[0].velSens = 0; arr[0].levelDb = 0; arr[0].pan = 0;
    PadEvent ev { 0, 0, 1.0f };
    const int block = 1024, maxFrames = (int) (s->sampleRate * 12.0);
    juce::AudioBuffer<float> out(2, maxFrames);
    out.clear();
    int written = 0;
    for (; written < maxFrames; written += block)
    {
        const int nn = juce::jmin(block, maxFrames - written);
        e.process(out.getWritePointer(0, written), out.getWritePointer(1, written), nn, written == 0 ? &ev : nullptr, written == 0 ? 1 : 0, arr);
        if (written > 0 && ! e.anyVoiceActive()) { written += nn; break; }
    }
    written = juce::jmin(written, maxFrames);
    dest.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os(dest.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), s->sampleRate, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer(out, 0, written);
    return dest;
}

juce::File SampleMapProcessor::writePatternMidi(const juce::File& dest) const
{
    const auto rate = (StepRate) juce::jlimit(0, 3, (int) pRate->load());
    auto data = patternToMidiFile(pattern, rate, pSwing->load(), 4);
    dest.deleteFile();
    if (! dest.replaceWithData(data.data(), data.size())) return {};
    return dest;
}

juce::File SampleMapProcessor::exportKit(const juce::File& folder) const
{
    folder.createDirectory();
    for (int p = 0; p < kNumPads; ++p)
    {
        if (owned[(size_t) p] == nullptr) continue;
        const auto nm = juce::File::createLegalFileName(juce::String(p + 1) + " " + sources[(size_t) p].name);
        renderPadToFile(p, folder.getChildFile(nm + ".wav"));
    }
    writePatternMidi(folder.getChildFile(juce::File::createLegalFileName(kitName) + " pattern.mid"));
    return folder;
}

void SampleMapProcessor::generatePatternFor(PatternStyle style, uint32_t seed, int onlyLane)
{
    Category cats[kNumPads];
    bool lk[kNumPads];
    for (int p = 0; p < kNumPads; ++p)
    {
        const auto c = sources[(size_t) p].category;
        cats[p] = (sources[(size_t) p].type == PadSource::Type::Empty || c == Category::Other) ? padRole(p) : c;
        lk[p] = locked[(size_t) p].load();
    }
    generatePattern(pattern, style, cats, seed, onlyLane >= 0 ? nullptr : lk, onlyLane);
    ++stateVersion;
}

// ---------------------------------------------------------------- state

juce::ValueTree SampleMapProcessor::padsToTree() const
{
    juce::ValueTree pads("PADS");
    for (int p = 0; p < kNumPads; ++p)
    {
        const auto& s = sources[(size_t) p];
        juce::ValueTree t("PAD");
        t.setProperty("index", p, nullptr);
        t.setProperty("type", s.type == PadSource::Type::File ? "file" : s.type == PadSource::Type::Gen ? "gen" : "empty", nullptr);
        t.setProperty("path", s.path, nullptr);
        t.setProperty("name", s.name, nullptr);
        t.setProperty("cat", juce::String(categoryKey(s.type == PadSource::Type::Gen ? s.gen.category : s.category)), nullptr);
        t.setProperty("seed", (int) s.gen.seed, nullptr);
        t.setProperty("gPitch", s.gen.pitch, nullptr);
        t.setProperty("gDecay", s.gen.decay, nullptr);
        t.setProperty("gTone", s.gen.tone, nullptr);
        t.setProperty("gNoise", s.gen.noise, nullptr);
        t.setProperty("gDrive", s.gen.drive, nullptr);
        t.setProperty("choke", choke[(size_t) p].load(), nullptr);
        t.setProperty("reverse", reverse[(size_t) p].load(), nullptr);
        t.setProperty("locked", locked[(size_t) p].load(), nullptr);
        t.setProperty("lane", laneToHex(pattern, p), nullptr);
        pads.appendChild(t, nullptr);
    }
    pads.setProperty("length", pattern.length.load(), nullptr);
    pads.setProperty("kit", kitName, nullptr);
    pads.setProperty("program", currentProgram, nullptr);
    pads.setProperty("hover", hoverPreview.load(), nullptr);
    return pads;
}

void SampleMapProcessor::padsFromTree(const juce::ValueTree& pads)
{
    if (! pads.isValid()) return;
    for (int i = 0; i < pads.getNumChildren(); ++i)
    {
        auto t = pads.getChild(i);
        const int p = (int) t.getProperty("index", -1);
        if (p < 0 || p >= kNumPads) continue;
        const juce::String type = t.getProperty("type", "empty").toString();
        const Category cat = categoryFromKey(t.getProperty("cat", "other").toString().toStdString());
        if (type == "gen")
        {
            GenSpec g;
            g.category = cat;
            g.seed = (uint32_t) (int) t.getProperty("seed", 1);
            g.pitch = (float) t.getProperty("gPitch", -1.0); g.decay = (float) t.getProperty("gDecay", -1.0);
            g.tone = (float) t.getProperty("gTone", -1.0); g.noise = (float) t.getProperty("gNoise", -1.0);
            g.drive = (float) t.getProperty("gDrive", -1.0);
            setPadGen(p, g);
        }
        else if (type == "file")
        {
            const juce::File f(t.getProperty("path", "").toString());
            if (! setPadFile(p, f))
            {
                sources[(size_t) p].name = t.getProperty("name", f.getFileNameWithoutExtension()).toString();
                sources[(size_t) p].category = cat;
            }
        }
        else clearPad(p);
        choke[(size_t) p].store(juce::jlimit(0, 4, (int) t.getProperty("choke", 0)));
        reverse[(size_t) p].store((bool) t.getProperty("reverse", false));
        locked[(size_t) p].store((bool) t.getProperty("locked", false));
        const juce::String lane = t.getProperty("lane", "").toString();
        if (lane.length() >= kMaxSteps * 2) laneFromHex(pattern, p, lane);
    }
    pattern.length.store(juce::jlimit(1, kMaxSteps, (int) pads.getProperty("length", 16)));
    kitName = pads.getProperty("kit", kitName).toString();
    currentProgram = juce::jlimit(0, getNumPrograms() - 1, (int) pads.getProperty("program", 0));
    hoverPreview.store((bool) pads.getProperty("hover", true));
    ++stateVersion;
}

void SampleMapProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ValueTree root("SAMPLEMAP");
    root.setProperty("version", 1, nullptr);
    root.appendChild(apvts.copyState(), nullptr);
    root.appendChild(padsToTree(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary(*xml, destData);
}

void SampleMapProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml(*xml);
    if (! root.hasType("SAMPLEMAP")) return;
    auto params = root.getChildWithName(apvts.state.getType());
    if (params.isValid()) apvts.replaceState(params);
    padsFromTree(root.getChildWithName("PADS"));
}

juce::AudioProcessorEditor* SampleMapProcessor::createEditor() { return new SampleMapEditor(*this); }
} // namespace sm

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new sm::SampleMapProcessor(); }
