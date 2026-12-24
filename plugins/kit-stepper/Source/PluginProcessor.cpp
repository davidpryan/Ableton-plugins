#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <algorithm>
#include <cmath>

using namespace ks;

namespace
{
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
using Attr = juce::AudioParameterFloatAttributes;

std::unique_ptr<juce::AudioParameterFloat> fp(const juce::String& id, const juce::String& name, float lo, float hi,
                                              float def, const juce::String& unit)
{
    return std::make_unique<juce::AudioParameterFloat>(
        pid(id), name, juce::NormalisableRange<float>(lo, hi, 0.1f), def,
        Attr().withStringFromValueFunction([unit](float v, int) { return juce::String(juce::roundToInt(v)) + unit; }));
}

std::array<SamplePtr, kNumBuiltIns> sharedBuiltIns()
{
    static const auto all = [] {
        std::array<SamplePtr, kNumBuiltIns> a;
        for (int i = 0; i < kNumBuiltIns; ++i) a[(size_t) i] = renderBuiltIn(i);
        return a;
    }();
    return all;
}
} // namespace

juce::AudioProcessor::BusesProperties KitStepperProcessor::buses()
{
    auto b = BusesProperties().withOutput("Mix", juce::AudioChannelSet::stereo(), true);
    for (int i = 1; i <= kChannels; ++i)
        b = b.withOutput("Channel " + juce::String(i), juce::AudioChannelSet::stereo(), false);
    return b;
}

juce::AudioProcessorValueTreeState::ParameterLayout KitStepperProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    juce::StringArray sounds, patterns;
    for (int i = 0; i < kNumBuiltIns; ++i) sounds.add(builtInName(i));
    for (int i = 0; i < kPatterns; ++i) patterns.add(patternName(i));

    L.add(std::make_unique<juce::AudioParameterChoice>(pid(ids::pattern), "Pattern", patterns, 0));
    L.add(fp(ids::swing, "Shuffle Amount", 0.f, 100.f, 0.f, "%"));
    L.add(fp(ids::flam, "Flam Time", 5.f, 80.f, 25.f, " ms"));
    L.add(std::make_unique<juce::AudioParameterBool>(pid(ids::seqOn), "Follow Host Transport", true));
    L.add(std::make_unique<juce::AudioParameterBool>(pid(ids::run), "Run", false));
    L.add(std::make_unique<juce::AudioParameterBool>(pid(ids::midiOut), "MIDI Out", true));
    L.add(std::make_unique<juce::AudioParameterInt>(pid(ids::midiCh), "MIDI Out Channel", 1, 16, 1));
    L.add(fp(ids::master, "Master", -48.f, 6.f, -3.f, " dB"));

    const auto& first = factoryPreset(0);
    for (int c = 0; c < kChannels; ++c)
    {
        const juce::String n = "Ch " + juce::String(c + 1) + " ";
        const auto& d = first.channels[(size_t) c];
        L.add(std::make_unique<juce::AudioParameterChoice>(pid(ids::ch(c, ids::sound)), n + "Sound", sounds, d.sound));
        L.add(fp(ids::ch(c, ids::level), n + "Level", -48.f, 12.f, d.level, " dB"));
        L.add(fp(ids::ch(c, ids::pan), n + "Pan", -100.f, 100.f, d.pan * 100.f, ""));
        L.add(std::make_unique<juce::AudioParameterFloat>(pid(ids::ch(c, ids::pitch)), n + "Pitch",
                                                          juce::NormalisableRange<float>(-24.f, 24.f, 0.01f), d.pitch));
        L.add(fp(ids::ch(c, ids::length), n + "Length", 0.f, 100.f, d.length, "%"));
        L.add(fp(ids::ch(c, ids::vel), n + "Velocity Response", -100.f, 100.f, 75.f, "%"));
        L.add(fp(ids::ch(c, ids::tone), n + "Tone", -100.f, 100.f, d.tone * 100.f, ""));
        L.add(fp(ids::ch(c, ids::start), n + "Sample Start", 0.f, 90.f, 0.f, "%"));
        L.add(std::make_unique<juce::AudioParameterBool>(pid(ids::ch(c, ids::gate)), n + "Gate", false));
        L.add(std::make_unique<juce::AudioParameterChoice>(pid(ids::ch(c, ids::choke)), n + "Choke Group",
                                                           juce::StringArray { "Off", "A", "B", "C" }, c == 7 || c == 8 ? 1 : 0));
        L.add(std::make_unique<juce::AudioParameterBool>(pid(ids::ch(c, ids::mute)), n + "Mute", false));
        L.add(std::make_unique<juce::AudioParameterBool>(pid(ids::ch(c, ids::solo)), n + "Solo", false));
        L.add(std::make_unique<juce::AudioParameterInt>(pid(ids::ch(c, ids::note)), n + "MIDI Note", 0, 127, 36 + c));
    }
    return L;
}

KitStepperProcessor::KitStepperProcessor()
    : AudioProcessor(buses()), apvts(*this, &undo, "KitStepper", createLayout())
{
    formats.registerBasicFormats();
    builtIns = sharedBuiltIns();

    auto g = [this](const juce::String& id) { return apvts.getRawParameterValue(id); };
    for (int c = 0; c < kChannels; ++c)
    {
        auto& p = cp[(size_t) c];
        p.sound = g(ids::ch(c, ids::sound));  p.level = g(ids::ch(c, ids::level)); p.pan = g(ids::ch(c, ids::pan));
        p.pitch = g(ids::ch(c, ids::pitch));  p.length = g(ids::ch(c, ids::length)); p.vel = g(ids::ch(c, ids::vel));
        p.tone = g(ids::ch(c, ids::tone));    p.start = g(ids::ch(c, ids::start)); p.gate = g(ids::ch(c, ids::gate));
        p.choke = g(ids::ch(c, ids::choke));  p.mute = g(ids::ch(c, ids::mute));   p.solo = g(ids::ch(c, ids::solo));
        p.note = g(ids::ch(c, ids::note));
    }
    pPattern = g(ids::pattern); pSwing = g(ids::swing); pFlam = g(ids::flam); pSeqOn = g(ids::seqOn);
    pRun = g(ids::run); pMidiOut = g(ids::midiOut); pMidiCh = g(ids::midiCh); pMaster = g(ids::master);
    noteOffAt.fill(-1);

    bank = factoryBank(factoryPreset(0));
    apvts.state.setProperty(ids::bankProp, juce::String(encodeBank(bank)), nullptr);
    apvts.state.addListener(this);

    programs.count = [] { return numFactoryPresets(); };
    programs.name = [](int i) { return juce::String(factoryPreset(i).name); };
    programs.load = [this](int i) { loadFactory(i); };
    programs.currentIndex = [this] { return presetIndex; };
    startTimer(500);
}

KitStepperProcessor::~KitStepperProcessor()
{
    stopTimer();
    apvts.state.removeListener(this);
}

// ---- state ----------------------------------------------------------------------------------------
float KitStepperProcessor::param(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }

void KitStepperProcessor::setParam(const juce::String& id, float real)
{
    if (auto* p = apvts.getParameter(id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(real));
        p->endChangeGesture();
    }
}

Bank KitStepperProcessor::getBank() const
{
    const juce::SpinLock::ScopedLockType l(bankLock);
    return bank;
}

int KitStepperProcessor::selectedPattern() const { return juce::jlimit(0, kPatterns - 1, juce::roundToInt(pPattern->load())); }

void KitStepperProcessor::commitBank(const Bank& b, const juce::String& action)
{
    undo.beginNewTransaction(action);
    apvts.state.setProperty(ids::bankProp, juce::String(encodeBank(b)), &undo);
}

void KitStepperProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& prop)
{
    if (tree != apvts.state) return;
    if (prop == juce::Identifier(ids::bankProp))
    {
        Bank b;
        if (decodeBank(tree.getProperty(prop).toString().toStdString(), b))
        {
            const juce::SpinLock::ScopedLockType l(bankLock);
            bank = b;
            bankVersion.fetch_add(1);
        }
        return;
    }
    for (int c = 0; c < kChannels; ++c)
        if (prop == juce::Identifier(ids::sampleProp(c))) reloadSample(c);
}

void KitStepperProcessor::reloadFromState()
{
    valueTreePropertyChanged(apvts.state, ids::bankProp);
    for (int c = 0; c < kChannels; ++c) reloadSample(c);
}

void KitStepperProcessor::reloadSample(int c)
{
    const auto path = samplePath(c);
    SamplePtr next;
    if (path.isNotEmpty() && juce::File::isAbsolutePath(path))
    {
        if (path == loadedPath[(size_t) c] && userSamples[(size_t) c] != nullptr) return;
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(juce::File(path)));
        if (reader != nullptr && reader->lengthInSamples > 0 && reader->sampleRate > 0)
        {
            const int n = (int) std::min<juce::int64>(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
            const int chans = juce::jlimit(1, 2, (int) reader->numChannels);
            juce::AudioBuffer<float> tmp(chans, n);
            reader->read(&tmp, 0, n, 0, true, chans > 1);
            auto s = std::make_shared<Sample>();
            s->sampleRate = reader->sampleRate;
            s->left.assign(tmp.getReadPointer(0), tmp.getReadPointer(0) + n);
            if (chans > 1) s->right.assign(tmp.getReadPointer(1), tmp.getReadPointer(1) + n);
            for (auto* d : { &s->left, &s->right })
                for (auto& x : *d)
                    if (! std::isfinite(x)) x = 0.0f;
            next = s;
        }
    }
    loadedPath[(size_t) c] = next != nullptr ? path : juce::String();
    const juce::SpinLock::ScopedLockType l(sampleLock);
    if (userSamples[(size_t) c] != nullptr) retired.push_back(userSamples[(size_t) c]);
    userSamples[(size_t) c] = next;
    sampleVersion.fetch_add(1);
}

void KitStepperProcessor::timerCallback()
{
    const juce::SpinLock::ScopedLockType l(sampleLock);
    retired.erase(std::remove_if(retired.begin(), retired.end(), [](const SamplePtr& p) { return p.use_count() == 1; }),
                  retired.end());
}

bool KitStepperProcessor::loadSample(int c, const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(f));
    if (reader == nullptr || reader->lengthInSamples <= 0) return false;
    undo.beginNewTransaction("Load sample");
    loadedPath[(size_t) c].clear(); // the same path may hold new audio
    if (samplePath(c) == f.getFullPathName()) reloadSample(c);
    else apvts.state.setProperty(ids::sampleProp(c), f.getFullPathName(), &undo);
    return true;
}

void KitStepperProcessor::clearSample(int c)
{
    undo.beginNewTransaction("Use built-in sound");
    apvts.state.setProperty(ids::sampleProp(c), juce::String(), &undo);
}

void KitStepperProcessor::chooseBuiltIn(int c, int index)
{
    clearSample(c);
    setParam(ids::ch(c, ids::sound), (float) index);
}

juce::String KitStepperProcessor::channelName(int c) const
{
    const auto path = samplePath(c);
    if (path.isNotEmpty())
        return path.replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false).upToLastOccurrenceOf(".", false, false);
    return builtInName(juce::roundToInt(cp[(size_t) c].sound->load()));
}

bool KitStepperProcessor::sampleMissing(int c) const
{
    return samplePath(c).isNotEmpty() && loadedPath[(size_t) c].isEmpty();
}

void KitStepperProcessor::loadFactory(int index)
{
    presetIndex = juce::jlimit(0, numFactoryPresets() - 1, index);
    const auto& f = factoryPreset(presetIndex);
    commitBank(factoryBank(f), "Load preset");
    for (int c = 0; c < kChannels; ++c)
    {
        const auto& d = f.channels[(size_t) c];
        apvts.state.setProperty(ids::sampleProp(c), juce::String(), &undo);
        setParam(ids::ch(c, ids::sound), (float) d.sound);
        setParam(ids::ch(c, ids::level), d.level);
        setParam(ids::ch(c, ids::pan), d.pan * 100.f);
        setParam(ids::ch(c, ids::pitch), d.pitch);
        setParam(ids::ch(c, ids::length), d.length);
        setParam(ids::ch(c, ids::tone), d.tone * 100.f);
        setParam(ids::ch(c, ids::vel), 75.f);
        setParam(ids::ch(c, ids::start), 0.f);
        setParam(ids::ch(c, ids::gate), 0.f);
        setParam(ids::ch(c, ids::choke), c == 7 || c == 8 ? 1.f : 0.f);
        setParam(ids::ch(c, ids::mute), 0.f);
        setParam(ids::ch(c, ids::solo), 0.f);
    }
    setParam(ids::swing, f.swing);
    setParam(ids::pattern, 0.f);
    apvts.state.setProperty("presetName", f.name, &undo);
}

bool KitStepperProcessor::savePreset(const juce::File& file)
{
    apvts.state.setProperty("presetName", file.getFileNameWithoutExtension(), nullptr);
    auto xml = apvts.copyState().createXml();
    return xml != nullptr && xml->writeTo(file);
}

bool KitStepperProcessor::loadPreset(const juce::File& file)
{
    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || ! xml->hasTagName(apvts.state.getType())) return false;
    undo.clearUndoHistory();
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    reloadFromState();
    return true;
}

void KitStepperProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("factoryIndex", presetIndex, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void KitStepperProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            presetIndex = juce::jlimit(0, numFactoryPresets() - 1, (int) tree.getProperty("factoryIndex", 0));
            apvts.replaceState(tree);
            undo.clearUndoHistory();
            reloadFromState();
        }
}

juce::File KitStepperProcessor::createMidiFile() const
{
    const int index = selectedPattern();
    const auto b = getBank();
    ExportSettings s;
    bool anySolo = false;
    for (const auto& p : cp) anySolo = anySolo || p.solo->load() > 0.5f;
    for (int c = 0; c < kChannels; ++c)
    {
        const auto& p = cp[(size_t) c];
        s.note[(size_t) c] = juce::roundToInt(p.note->load());
        s.audible[(size_t) c] = anySolo ? p.solo->load() > 0.5f : p.mute->load() < 0.5f;
    }
    s.shuffleAmount = pSwing->load() / 100.0;
    s.flamMs = pFlam->load();
    s.midiChannel = juce::roundToInt(pMidiCh->load());
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) s.bpm = *bpm;

    const auto data = exportMidiFile(b[(size_t) index], s);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("KitStepper");
    dir.createDirectory();
    auto f = dir.getChildFile("KitStepper_" + juce::String(patternName(index)) + ".mid");
    f.replaceWithData(data.data(), data.size());
    return f;
}

// ---- audio ----------------------------------------------------------------------------------------
bool KitStepperProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i)
        if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void KitStepperProcessor::prepareToPlay(double sr, int)
{
    sampleRate = sr;
    sequencer.prepare(sr);
    for (auto& c : channels) c.prepare(sr);
    noteOffAt.fill(-1);
    clock = 0;
    freeQuarters = 0.0;
    masterGain = juce::Decibels::decibelsToGain(pMaster->load(), -48.0f);
    playStep.store(-1);
}

ChannelSettings KitStepperProcessor::settingsFor(int c) const
{
    const auto& p = cp[(size_t) c];
    ChannelSettings s;
    s.levelDb = p.level->load();
    s.pan = p.pan->load() / 100.0f;
    s.pitch = p.pitch->load();
    s.length = p.length->load() / 100.0f;
    s.velocity = p.vel->load() / 100.0f;
    s.tone = p.tone->load() / 100.0f;
    s.start = p.start->load() / 100.0f;
    s.gate = p.gate->load() > 0.5f;
    return s;
}

void KitStepperProcessor::startHit(int c, float velocity, int gate)
{
    const auto& p = cp[(size_t) c];
    const int group = juce::roundToInt(p.choke->load());
    if (group > 0)
        for (int o = 0; o < kChannels; ++o)
            if (o != c && juce::roundToInt(cp[(size_t) o].choke->load()) == group) channels[(size_t) o].choke();

    const Sample* s = audioSamples[(size_t) c].get();
    if (s == nullptr)
        s = builtIns[(size_t) juce::jlimit(0, kNumBuiltIns - 1, juce::roundToInt(p.sound->load()))].get();
    channels[(size_t) c].trigger(s, settingsFor(c), velocity, gate);
    hitCount[(size_t) c].fetch_add(1, std::memory_order_relaxed);
}

void KitStepperProcessor::sendNoteOff(juce::MidiBuffer& midi, int c, int offset)
{
    if (noteOffAt[(size_t) c] < 0) return;
    midi.addEvent(juce::MidiMessage::noteOff(sentChannel[(size_t) c], sentNote[(size_t) c]), offset);
    noteOffAt[(size_t) c] = -1;
}

void KitStepperProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) return;

    // newest samples and patterns from the message thread
    if (audioSampleVersion != sampleVersion.load())
    {
        const juce::SpinLock::ScopedTryLockType l(sampleLock);
        if (l.isLocked())
        {
            for (int c = 0; c < kChannels; ++c)
                if (audioSamples[(size_t) c] != userSamples[(size_t) c])
                {
                    channels[(size_t) c].reset(); // no voice may outlive the sample it reads
                    audioSamples[(size_t) c] = userSamples[(size_t) c];
                }
            audioSampleVersion = sampleVersion.load();
        }
    }
    if (audioBankVersion != bankVersion.load())
    {
        const juce::SpinLock::ScopedTryLockType l(bankLock);
        if (l.isLocked()) { audioBank = bank; audioBankVersion = bankVersion.load(); }
    }

    bool anySolo = false;
    for (const auto& p : cp) anySolo = anySolo || p.solo->load() > 0.5f;
    auto audible = [this, anySolo](int c) {
        return anySolo ? cp[(size_t) c].solo->load() > 0.5f : cp[(size_t) c].mute->load() < 0.5f;
    };

    // ---- transport ----
    bool hostPlaying = false;
    double bpm = 120.0, ppq = 0.0, bar = 4.0;
    bool hasPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
            if (auto q = pos->getPpqPosition()) { ppq = *q; hasPpq = true; }
            if (auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0) bar = ts->numerator * 4.0 / ts->denominator;
        }

    const bool followHost = pSeqOn->load() > 0.5f && hostPlaying && hasPpq;
    const bool freeRun = ! followHost && pRun->load() > 0.5f;

    // ---- collect triggers: sequencer, incoming notes, pad clicks ----
    int count = 0;
    auto add = [this, &count](const Trigger& t) { if (count < kMaxTriggers) triggers[(size_t) count++] = t; };

    bool stopped = false;
    if (followHost || freeRun)
    {
        SeqSettings s;
        s.shuffle = pSwing->load() / 100.0;
        s.flamMs = pFlam->load();
        s.barQuarters = bar;
        s.pattern = selectedPattern();
        const int got = sequencer.process(audioBank, s, followHost ? ppq : freeQuarters, bpm, n, hits.data());
        for (int i = 0; i < got; ++i)
        {
            const auto& h = hits[(size_t) i];
            add({ h.offset, h.channel, h.velocity, h.gate, false, true });
        }
        playStep.store(sequencer.playingStep());
        playPattern.store(sequencer.playingPattern());
    }
    else
    {
        stopped = sequencer.isRunning();
        sequencer.stop();
        playStep.store(-1);
        playPattern.store(selectedPattern());
    }
    if (freeRun) freeQuarters += n * bpm / 60.0 / sampleRate;
    else freeQuarters = 0.0;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isNoteOnOrOff()) continue;
        for (int c = 0; c < kChannels; ++c)
            if (juce::roundToInt(cp[(size_t) c].note->load()) == m.getNoteNumber())
                add({ juce::jlimit(0, n - 1, meta.samplePosition), c, m.isNoteOn() ? m.getVelocity() : 0, -1,
                      ! m.isNoteOn(), false });
    }
    midi.clear();

    const unsigned pads = auditionBits.exchange(0);
    for (int c = 0; c < kChannels; ++c)
        if ((pads >> c) & 1u) add({ 0, c, 110, (int) (sampleRate * 0.5), false, false });

    // in-place insertion sort keeps equal offsets in order and never allocates
    for (int i = 1; i < count; ++i)
    {
        const Trigger t = triggers[(size_t) i];
        int j = i - 1;
        while (j >= 0 && triggers[(size_t) j].offset > t.offset) { triggers[(size_t) j + 1] = triggers[(size_t) j]; --j; }
        triggers[(size_t) j + 1] = t;
    }

    // ---- render, splitting the block at each trigger ----
    std::array<float*, kChannels> outL {}, outR {};
    auto main = getBusBuffer(buffer, false, 0);
    if (main.getNumChannels() < 2) return;
    for (int c = 0; c < kChannels; ++c)
    {
        // channel pointers only: copying an AudioBuffer would copy its audio
        outL[(size_t) c] = main.getWritePointer(0);
        outR[(size_t) c] = main.getWritePointer(1);
        auto* bus = getBus(false, c + 1);
        if (bus != nullptr && bus->isEnabled())
        {
            const int first = getChannelIndexInProcessBlockBuffer(false, c + 1, 0);
            if (first + 1 < buffer.getNumChannels())
            {
                outL[(size_t) c] = buffer.getWritePointer(first);
                outR[(size_t) c] = buffer.getWritePointer(first + 1);
            }
        }
    }

    std::array<ChannelSettings, kChannels> settings;
    for (int c = 0; c < kChannels; ++c) settings[(size_t) c] = settingsFor(c);

    auto render = [&](int from, int to) {
        if (to <= from) return;
        for (int c = 0; c < kChannels; ++c)
            channels[(size_t) c].render(outL[(size_t) c] + from, outR[(size_t) c] + from, to - from, settings[(size_t) c]);
    };

    const bool emit = pMidiOut->load() > 0.5f;
    if (stopped || ! emit)
        for (int c = 0; c < kChannels; ++c) sendNoteOff(midi, c, 0);

    int done = 0;
    for (int i = 0; i < count; ++i)
    {
        const auto& t = triggers[(size_t) i];
        render(done, t.offset);
        done = t.offset;
        const int c = t.channel;
        if (t.noteOff) { channels[(size_t) c].release(); continue; }
        if (! audible(c) && (t.fromSequencer || t.gate < 0)) continue;
        startHit(c, (float) t.velocity / 127.0f, t.gate);
        if (t.fromSequencer && emit)
        {
            for (int o = 0; o < kChannels; ++o) // offs that fall before this hit
                if (noteOffAt[(size_t) o] >= 0 && noteOffAt[(size_t) o] <= clock + t.offset)
                    sendNoteOff(midi, o, (int) std::max(0LL, noteOffAt[(size_t) o] - clock));
            sendNoteOff(midi, c, t.offset);
            sentNote[(size_t) c] = juce::jlimit(0, 127, juce::roundToInt(cp[(size_t) c].note->load()));
            sentChannel[(size_t) c] = juce::jlimit(1, 16, juce::roundToInt(pMidiCh->load()));
            midi.addEvent(juce::MidiMessage::noteOn(sentChannel[(size_t) c], sentNote[(size_t) c], (juce::uint8) t.velocity), t.offset);
            noteOffAt[(size_t) c] = clock + t.offset + std::max(1, t.gate / 2);
        }
    }
    render(done, n);
    for (int c = 0; c < kChannels; ++c)
        if (noteOffAt[(size_t) c] >= 0 && noteOffAt[(size_t) c] < clock + n)
            sendNoteOff(midi, c, (int) std::max(0LL, noteOffAt[(size_t) c] - clock));
    clock += n;

    // ---- master gain and safety net on every output ----
    const float target = pMaster->load() <= -48.0f ? 0.0f : juce::Decibels::decibelsToGain(pMaster->load());
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* d = buffer.getWritePointer(ch);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i] * (masterGain + (target - masterGain) * (float) i / (float) n);
            if (! std::isfinite(x)) x = 0.0f;
            const float a = std::abs(x);
            if (a > 0.9f) x = std::copysign(0.9f + 0.1f * std::tanh((a - 0.9f) * 10.0f), x);
            d[i] = x;
        }
    }
    masterGain = target;
}

juce::AudioProcessorEditor* KitStepperProcessor::createEditor() { return new KitStepperEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KitStepperProcessor(); }
