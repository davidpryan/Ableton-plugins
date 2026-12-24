#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <vector>

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::String noteName(int n, int) { return juce::MidiMessage::getMidiNoteName(n, true, true, 3); }
}

juce::AudioProcessorValueTreeState::ParameterLayout TwinProcessor::createLayout() {
    using Float = juce::AudioParameterFloat;
    using Int = juce::AudioParameterInt;
    using Bool = juce::AudioParameterBool;
    using Choice = juce::AudioParameterChoice;
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto choice = [&](const juce::String& id, const juce::String& name, juce::StringArray items, int def) {
        L.add(std::make_unique<Choice>(pid(id), name, items, def));
    };
    auto integer = [&](const juce::String& id, const juce::String& name, int lo, int hi, int def) {
        L.add(std::make_unique<Int>(pid(id), name, lo, hi, def));
    };
    auto boolean = [&](const juce::String& id, const juce::String& name, bool def) {
        L.add(std::make_unique<Bool>(pid(id), name, def));
    };
    auto percent = [&](const juce::String& id, const juce::String& name, float lo, float hi, float def) {
        L.add(std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi), def,
                                      Attr().withStringFromValueFunction(pct)));
    };
    auto note = [&](const juce::String& id, const juce::String& name, int def) {
        L.add(std::make_unique<Int>(pid(id), name, 0, 127, def,
                                    juce::AudioParameterIntAttributes().withStringFromValueFunction(noteName)));
    };
    juce::StringArray rateNames;
    for (auto* n : rates::names) rateNames.add(n);

    for (int a = 0; a < twin::kArps; ++a) {
        const juce::String p = a == 0 ? "A " : "B ";
        auto id = [a](const char* n) { return ids::arp(a, n); };
        boolean(id(ids::on), p + "On", true);
        note(id(ids::low), p + "Lowest Key", 0);
        note(id(ids::high), p + "Highest Key", 127);
        choice(id(ids::rate), p + "Rate", rateNames, a == 0 ? rates::kDefault : 14);
        choice(id(ids::direction), p + "Direction", { "Up", "Down", "Up+Down", "Random", "As Played" }, 0);
        integer(id(ids::octaves), p + "Octaves", 1, 4, 1);
        boolean(id(ids::repeat), p + "Repeat", false);
        boolean(id(ids::hold), p + "Hold", false);
        boolean(id(ids::stepsOn), p + "Fixed Steps", false);
        integer(id(ids::steps), p + "Step Count", 1, 16, 8);
        boolean(id(ids::patternOn), p + "Pattern", false);
        boolean(id(ids::velocityOn), p + "Velocity Lane", false);
        integer(id(ids::shift), p + "Shift Step", -16, 16, 0);
        integer(id(ids::transpose), p + "Transpose", -24, 24, a == 0 ? 0 : 12);
        percent(id(ids::gate), p + "Gate Length", 0.25f, 4.f, a == 0 ? 0.6f : 0.9f);
        percent(id(ids::shuffle), p + "Shuffle", 0.f, 1.f, 0.f);
        integer(id(ids::channel), p + "Output Channel", 1, 16, 1);
        for (int i = 0; i < twin::kSteps; ++i)
            integer(ids::velocity(a, i), p + "Velocity " + juce::String(i + 1), 0, 127, 100);
        for (int i = 0; i < twin::kSteps; ++i)
            integer(ids::cells(a, i), p + "Pattern Step " + juce::String(i + 1), 0, 255, i % 2 == 0 ? 2 : 0);
    }
    boolean(ids::midiOut, "MIDI Out", true);
    integer(ids::exportBars, "Export Bars", 1, 16, 2);
    boolean(ids::synthOn, "Preview Synth", true);
    percent(ids::synthVol, "Synth Volume", 0.f, 1.f, 0.6f);
    percent(ids::synthTone, "Synth Tone", 0.f, 1.f, 0.55f);
    percent(ids::synthDecay, "Synth Decay", 0.f, 1.f, 0.4f);
    return L;
}

TwinProcessor::TwinProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "TwinArp", createLayout()),
      events(std::make_unique<twin::EventList>())
{
    for (int a = 0; a < twin::kArps; ++a) {
        auto& p = params[(size_t) a];
        auto get = [&](const char* n) { return raw(ids::arp(a, n)); };
        p.on = get(ids::on); p.low = get(ids::low); p.high = get(ids::high); p.rate = get(ids::rate);
        p.direction = get(ids::direction); p.octaves = get(ids::octaves); p.repeat = get(ids::repeat);
        p.hold = get(ids::hold); p.stepsOn = get(ids::stepsOn); p.steps = get(ids::steps);
        p.patternOn = get(ids::patternOn); p.velocityOn = get(ids::velocityOn); p.shift = get(ids::shift);
        p.transpose = get(ids::transpose); p.gate = get(ids::gate); p.shuffle = get(ids::shuffle);
        p.channel = get(ids::channel);
        for (int i = 0; i < twin::kSteps; ++i) {
            p.velocity[(size_t) i] = raw(ids::velocity(a, i));
            p.cells[(size_t) i] = raw(ids::cells(a, i));
        }
    }
    programs.count = [] { return factory::size(); };
    programs.name = [] (int i) { return factory::name(i); };
    programs.load = [this] (int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex.load(); };
    engine.seed((uint32_t) juce::Random::getSystemRandom().nextInt(0x7fffffff));
}

void TwinProcessor::loadPreset(int i) {
    if (i < 0 || i >= factory::size()) return;
    factory::load(apvts, i);
    presetIndex = i;
}

twin::Settings TwinProcessor::buildSettings() const {
    twin::Settings s;
    for (int a = 0; a < twin::kArps; ++a) {
        const auto& p = params[(size_t) a];
        auto& d = s.arp[(size_t) a];
        auto n = [](const std::atomic<float>* v) { return juce::roundToInt(v->load()); };
        auto b = [](const std::atomic<float>* v) { return v->load() > 0.5f; };
        d.on = b(p.on);
        d.low = n(p.low);
        d.high = n(p.high);
        d.stepBeats = rates::beats[juce::jlimit(0, rates::kNum - 1, n(p.rate))];
        d.direction = (twin::Direction) juce::jlimit(0, 4, n(p.direction));
        d.octaves = n(p.octaves);
        d.repeat = b(p.repeat);
        d.hold = b(p.hold);
        d.stepsOn = b(p.stepsOn);
        d.steps = n(p.steps);
        d.patternOn = b(p.patternOn);
        d.velocityOn = b(p.velocityOn);
        d.shift = n(p.shift);
        d.transpose = n(p.transpose);
        d.gate = p.gate->load();
        d.shuffle = p.shuffle->load();
        d.channel = n(p.channel);
        for (int i = 0; i < twin::kSteps; ++i) {
            d.velocity[(size_t) i] = (uint8_t) juce::jlimit(0, 127, n(p.velocity[(size_t) i]));
            d.pattern[(size_t) i] = (uint8_t) juce::jlimit(0, 255, n(p.cells[(size_t) i]));
        }
    }
    return s;
}

void TwinProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    for (auto& s : synths) s.prepare(sr);
    engine.reset();
    events->clear();
    wasPlaying = false;
    for (auto& c : sent) c.fill(0);
    heldVelocity.fill(0);
    clearUi();
}

bool TwinProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TwinProcessor::releaseSent(juce::MidiBuffer& midi, int offset) {
    for (int c = 0; c < 16; ++c)
        for (int n = 0; n < 128; ++n)
            if (sent[(size_t) c][(size_t) n] != 0) {
                midi.addEvent(juce::MidiMessage::noteOff(c + 1, n), offset);
                sent[(size_t) c][(size_t) n] = 0;
            }
}

void TwinProcessor::emit(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio, int numSamples, bool midiOut, bool synthOn) {
    float* L = audio.getNumChannels() > 0 ? audio.getWritePointer(0) : nullptr;
    float* R = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
    int pos = 0;
    auto renderTo = [&](int end) {
        if (L == nullptr || end <= pos) return;
        for (auto& s : synths) s.render(L + pos, R != nullptr ? R + pos : nullptr, end - pos);
        pos = end;
    };
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.offset);
        renderTo(off);
        auto& s = sent[(size_t) ((e.channel - 1) & 15)][(size_t) (e.note & 127)];
        if (e.on) {
            if (midiOut) { midi.addEvent(juce::MidiMessage::noteOn((int) e.channel, e.note, (juce::uint8) e.velocity), off); s = 1; }
            if (synthOn) synths[e.source == 1 ? 1 : 0].noteOn(e.note, e.velocity);
        } else {
            if (s != 0) { midi.addEvent(juce::MidiMessage::noteOff((int) e.channel, e.note), off); s = 0; }
            // the engine sends one note-off per pitch, whichever arpeggiator started it
            for (auto& synth : synths) synth.noteOff(e.note);
        }
    }
    if (!synthOn) for (auto& s : synths) s.allNotesOff();
    renderTo(numSamples);
}

void TwinProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = audio.getNumSamples();
    audio.clear();
    if (numSamples <= 0) return;
    keyboard.processNextMidiBuffer(midi, 0, numSamples, true);

    juce::MidiBuffer input;
    input.swapWith(midi);

    const bool midiOut = raw(ids::midiOut)->load() > 0.5f;
    const bool synthOn = raw(ids::synthOn)->load() > 0.5f;

    bool playing = false, havePpq = false;
    double bpm = lastBpm.load(), ppq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm = bpm; }
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
        }

    const float tone = raw(ids::synthTone)->load(), decay = raw(ids::synthDecay)->load(), vol = raw(ids::synthVol)->load();
    synths[0].setParams(0, tone, decay, vol);                          // A: saw
    synths[1].setParams(2, juce::jmin(1.f, tone + 0.2f), decay, vol);  // B: triangle

    events->clear();
    if (wasMidiOut && !midiOut) releaseSent(midi, 0);
    wasMidiOut = midiOut;

    const auto settings = buildSettings();
    const int channel = settings.arp[0].channel;
    std::array<twin::InEvent, 512> in {};
    int numIn = 0;
    auto push = [&](twin::InEvent::Type t, int offset, int note, int vel, int ch) {
        if (numIn < (int) in.size()) in[(size_t) numIn++] = { t, offset, note, vel, ch };
    };

    for (const auto meta : input) {
        auto m = meta.getMessage();
        const int off = juce::jlimit(0, numSamples - 1, meta.samplePosition);
        const int ch = juce::jlimit(1, 16, m.getChannel());
        if (m.isNoteOn()) {
            push(twin::InEvent::NoteOn, off, m.getNoteNumber(), m.getVelocity(), ch);
            heldVelocity[(size_t) m.getNoteNumber()] = m.getVelocity();
            lastKey = m.getNoteNumber();
            ++keyCount;
        } else if (m.isNoteOff()) {
            push(twin::InEvent::NoteOff, off, m.getNoteNumber(), 0, ch);
        } else if (m.isSustainPedalOn() || m.isSustainPedalOff()) {
            push(twin::InEvent::Sustain, off, m.isSustainPedalOn() ? 1 : 0, 0, ch);
        } else {
            if (m.isAllNotesOff() || m.isAllSoundOff()) push(twin::InEvent::AllOff, off, 0, 0, ch);
            if (midiOut) {  // pitch bend, mod wheel, pressure and other controllers go to the instrument(s)
                if (m.getChannel() > 0) m.setChannel(channel);
                midi.addEvent(m, off);
                const int other = settings.arp[1].channel;
                if (m.getChannel() > 0 && other != channel) { m.setChannel(other); midi.addEvent(m, off); }
            }
        }
    }

    // While stopped the engine runs its own clock at Live's tempo.
    twin::Clock clock;
    clock.hostSynced = playing && havePpq;
    clock.hostBeat = ppq;
    clock.beatsPerSample = bpm / 60.0 / sampleRate;
    clock.chordWindow = 0.008 * sampleRate;

    if (wasPlaying && !playing) engine.dropLatched(0, *events);
    wasPlaying = playing;
    engine.process(settings, clock, numSamples, in.data(), numIn, *events);

    for (int a = 0; a < twin::kArps; ++a) uiStep[(size_t) a] = engine.currentStep(a);

    // Remember the chord: every key either arpeggiator is holding.
    std::array<uint8_t, 128> chord {};
    bool any = false;
    for (int a = 0; a < twin::kArps; ++a)
        for (int i = 0; i < engine.numKeys(a); ++i) {
            chord[(size_t) engine.keyNote(a, i)] = (uint8_t) engine.keyVelocity(a, i);
            any = true;
        }
    if (any) {
        int n = 0;
        for (int note = 0; note < 128 && n < twin::kMaxKeys; ++note)
            if (chord[(size_t) note] != 0) exportKeys[(size_t) n++] = note | (chord[(size_t) note] << 8);
        numExportKeys = n;
    }

    emit(midi, audio, numSamples, midiOut, synthOn);
}

void TwinProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    engine.reset();
    for (auto& s : synths) s.allNotesOff();
    releaseSent(midi, 0);
    clearUi();
}

juce::File TwinProcessor::createMidiExportFile() const {
    auto s = buildSettings();
    for (auto& a : s.arp) a.hold = false;
    constexpr int ticks = 960, block = 480;
    const int total = juce::jlimit(1, 16, juce::roundToInt(raw(ids::exportBars)->load())) * 4 * ticks;

    std::vector<twin::InEvent> keys;
    const int nk = numExportKeys.load();
    for (int i = 0; i < nk; ++i) {
        const int v = exportKeys[(size_t) i].load();
        keys.push_back({ twin::InEvent::NoteOn, 0, v & 127, v >> 8, s.arp[0].channel });
    }
    if (keys.empty())
        for (int n : { 48, 60, 64, 67, 71 }) keys.push_back({ twin::InEvent::NoteOn, 0, n, 100, s.arp[0].channel });

    twin::Engine e;
    auto out = std::make_unique<twin::EventList>();
    juce::MidiMessageSequence seq;
    auto add = [&](int tickOffset) {
        for (int i = 0; i < out->n; ++i) {
            const auto& ev = out->e[(size_t) i];
            const auto m = ev.on ? juce::MidiMessage::noteOn((int) ev.channel, ev.note, (juce::uint8) ev.velocity)
                                 : juce::MidiMessage::noteOff((int) ev.channel, ev.note);
            seq.addEvent(m, tickOffset + ev.offset);
        }
    };
    for (int t = 0; t < total; t += block) {       // one "sample" is one MIDI tick
        const int n = juce::jmin(block, total - t);
        out->clear();
        e.process(s, { true, (double) t / ticks, 1.0 / ticks, 0.0 }, n,
                  keys.data(), t == 0 ? (int) keys.size() : 0, *out);
        add(t);
    }
    out->clear();
    e.silence(0, *out);
    add(total);
    seq.addEvent(juce::MidiMessage::endOfTrack(), total);

    juce::MidiFile file;
    file.setTicksPerQuarterNote(ticks);
    file.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("TwinArp");
    dir.createDirectory();
    auto f = dir.getChildFile(juce::File::createLegalFileName("TwinArp " + factory::name(presetIndex.load()) + ".mid"));
    f.deleteFile();
    juce::FileOutputStream stream(f);
    if (stream.openedOk()) file.writeTo(stream);
    return f;
}

juce::AudioProcessorEditor* TwinProcessor::createEditor() { return new TwinEditor(*this); }

void TwinProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = apvts.copyState().createXml()) {
        xml->setAttribute("preset", presetIndex.load());
        copyXmlToBinary(*xml, dest);
    }
}

void TwinProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    presetIndex = juce::jlimit(0, factory::size() - 1, xml->getIntAttribute("preset", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TwinProcessor(); }
