#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
}

juce::AudioProcessorValueTreeState::ParameterLayout WeaverProcessor::createLayout() {
    using Float = juce::AudioParameterFloat;
    using Int = juce::AudioParameterInt;
    using Bool = juce::AudioParameterBool;
    using Choice = juce::AudioParameterChoice;
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto choice = [&](const char* id, const juce::String& name, juce::StringArray items, int def) {
        L.add(std::make_unique<Choice>(pid(id), name, items, def));
    };
    auto integer = [&](const char* id, const juce::String& name, int lo, int hi, int def) {
        L.add(std::make_unique<Int>(pid(id), name, lo, hi, def));
    };
    auto boolean = [&](const char* id, const juce::String& name, bool def) {
        L.add(std::make_unique<Bool>(pid(id), name, def));
    };
    auto percent = [&](const char* id, const juce::String& name, float def) {
        L.add(std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(0.f, 1.f), def,
                                      Attr().withStringFromValueFunction(pct)));
    };
    auto length = [&](const char* id, const juce::String& name, float def) {
        L.add(std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(0.1f, weave::kHoldLength), def,
              Attr().withStringFromValueFunction([](float v, int) { return v > 4.f ? juce::String("Hold") : pct(v, 0); })));
    };
    juce::StringArray rateNames, shapeNames;
    for (auto* n : rates::names) rateNames.add(n);
    for (int i = 0; i < weave::kShapes; ++i) shapeNames.add(weave::shapeName(i));
    const juce::StringArray velModes { "Offset", "Fixed" };

    boolean(ids::arpOn, "Arpeggiator On", true);
    choice(ids::hold, "Hold", { "Off", "Add", "Replace", "While Held", "Toggle" }, 0);
    choice(ids::playMode, "Play Mode", { "Restart", "Follow Song" }, 0);
    choice(ids::rate, "Rate", rateNames, rates::kDefault);
    integer(ids::steps, "Steps", 4, weave::kMaxSteps, 16);
    integer(ids::shuffle, "Shuffle %", 50, 75, 50);
    percent(ids::humanize, "Humanize", 0.f);

    boolean(ids::warpOn, "Warp On", true);
    integer(ids::warpPattern, "Warp Pattern", 0, weave::kWarpPatterns - 1, 1);
    length(ids::warpLength, "Warp Length", 0.8f);
    choice(ids::warpVelMode, "Warp Velocity Mode", velModes, 0);
    integer(ids::warpVelOffset, "Warp Velocity Offset", -127, 127, 0);
    integer(ids::warpVel, "Warp Fixed Velocity", 1, 127, 100);
    integer(ids::warpOct, "Warp Octave", -2, 2, 0);

    boolean(ids::weftOn, "Weft On", true);
    choice(ids::shape, "Weft Shape", shapeNames, 0);
    percent(ids::density, "Weft Density", 0.5f);
    integer(ids::shift, "Weft Shift", -16, 16, 0);
    length(ids::weftLength, "Weft Length", 0.7f);
    choice(ids::weftVelMode, "Weft Velocity Mode", velModes, 0);
    integer(ids::weftVelOffset, "Weft Velocity Offset", -127, 127, 0);
    integer(ids::weftVel, "Weft Fixed Velocity", 1, 127, 90);
    integer(ids::weftOct, "Weft Octave", -2, 2, 0);

    choice(ids::ratchetType, "Ratchet Type", { "Mute", "Mute / x2", "x2", "x2 / x3", "x3", "x3 / x4", "x4" }, 2);
    percent(ids::ratchetAmount, "Ratchet Amount", 0.f);
    boolean(ids::ratchetWeftOnly, "Ratchet Weft Only", false);
    integer(ids::ratchetSeed, "Ratchet Seed", 1, 999, 1);
    choice(ids::jumpType, "Octave Jump Type", { "-2", "-2 / -1", "-1", "-1 / +1", "+1", "+1 / +2", "+2" }, 4);
    percent(ids::jumpAmount, "Octave Jump Amount", 0.f);
    boolean(ids::jumpWeftOnly, "Octave Jump Weft Only", true);
    integer(ids::jumpSeed, "Octave Jump Seed", 1, 999, 1);

    boolean(ids::midiOut, "MIDI Out", true);
    integer(ids::warpChannel, "Warp Channel", 1, 16, 1);
    integer(ids::weftChannel, "Weft Channel", 1, 16, 1);
    integer(ids::exportBars, "Export Bars", 1, 16, 2);
    boolean(ids::synthOn, "Preview Synth", true);
    percent(ids::synthVol, "Synth Volume", 0.6f);
    choice(ids::synthWave, "Synth Wave", { "Saw", "Square", "Triangle" }, 0);
    percent(ids::synthTone, "Synth Tone", 0.55f);
    percent(ids::synthDecay, "Synth Decay", 0.4f);
    return L;
}

WeaverProcessor::WeaverProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ArpWeaver", createLayout()),
      events(std::make_unique<weave::EventList>())
{
    programs.count = [] { return factory::size(); };
    programs.name = [] (int i) { return factory::name(i); };
    programs.load = [this] (int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex.load(); };
    engine.seed((uint32_t) juce::Random::getSystemRandom().nextInt(0x7fffffff));
}

void WeaverProcessor::loadPreset(int i) {
    if (i < 0 || i >= factory::size()) return;
    factory::load(apvts, i);
    presetIndex = i;
}

weave::Settings WeaverProcessor::buildSettings() const {
    weave::Settings s;
    auto f = [this](const char* id) { return raw(id)->load(); };
    auto n = [this](const char* id) { return juce::roundToInt(raw(id)->load()); };
    s.hold = (weave::HoldMode) juce::jlimit(0, 4, n(ids::hold));
    s.songSync = n(ids::playMode) == 1;
    s.swing = (float) n(ids::shuffle) / 100.f;
    s.stepBeats = rates::beats[juce::jlimit(0, rates::kNum - 1, n(ids::rate))];
    s.steps = n(ids::steps);
    s.humanize = f(ids::humanize);
    s.warp = { f(ids::warpOn) > 0.5f, f(ids::warpLength), n(ids::warpVelMode) == 1, n(ids::warpVelOffset), n(ids::warpVel), n(ids::warpOct) };
    s.weft = { f(ids::weftOn) > 0.5f, f(ids::weftLength), n(ids::weftVelMode) == 1, n(ids::weftVelOffset), n(ids::weftVel), n(ids::weftOct) };
    s.warpPattern = n(ids::warpPattern);
    s.shape = n(ids::shape);
    s.density = f(ids::density);
    s.shift = n(ids::shift);
    s.ratchet = (weave::Ratchet) juce::jlimit(0, 6, n(ids::ratchetType));
    s.ratchetAmount = f(ids::ratchetAmount);
    s.ratchetWeftOnly = f(ids::ratchetWeftOnly) > 0.5f;
    s.ratchetSeed = (uint32_t) n(ids::ratchetSeed);
    s.jump = (weave::Jump) juce::jlimit(0, 6, n(ids::jumpType));
    s.jumpAmount = f(ids::jumpAmount);
    s.jumpWeftOnly = f(ids::jumpWeftOnly) > 0.5f;
    s.jumpSeed = (uint32_t) n(ids::jumpSeed);
    return s;
}

void WeaverProcessor::randomize() {
    auto& r = juce::Random::getSystemRandom();
    auto set = [this](const char* id, float v) {
        if (auto* p = apvts.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(v));
            p->endChangeGesture();
        }
    };
    auto between = [&r](float lo, float hi) { return lo + r.nextFloat() * (hi - lo); };
    if (raw(ids::warpOn)->load() > 0.5f) {
        set(ids::warpPattern, (float) (1 + r.nextInt(weave::kWarpPatterns - 1)));
        set(ids::warpLength, between(0.3f, 1.5f));
        set(ids::warpOct, (float) (r.nextInt(2) - 1));
    }
    if (raw(ids::weftOn)->load() > 0.5f) {
        set(ids::shape, (float) r.nextInt(weave::kShapes));
        set(ids::density, between(0.3f, 0.9f));
        set(ids::shift, (float) (r.nextInt(4) == 0 ? r.nextInt(7) - 3 : 0));
        set(ids::weftLength, between(0.3f, 1.2f));
        set(ids::weftOct, (float) r.nextInt(2));
    }
    set(ids::ratchetType, (float) r.nextInt(7));
    set(ids::ratchetAmount, r.nextBool() ? 0.f : between(0.05f, 0.3f));
    set(ids::jumpType, (float) r.nextInt(7));
    set(ids::jumpAmount, r.nextBool() ? 0.f : between(0.05f, 0.35f));
    set(ids::ratchetSeed, (float) (1 + r.nextInt(999)));
    set(ids::jumpSeed, (float) (1 + r.nextInt(999)));
}

weave::Chord WeaverProcessor::lastChord() const {
    weave::Chord c;
    const int n = juce::jmin(numExportKeys.load(), weave::kMaxKeys);
    for (int i = 0; i < n; ++i) { const int v = exportKeys[(size_t) i].load(); c.add(v & 127, v >> 8); }
    return c;
}

void WeaverProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    engine.reset();
    events->clear();
    wasPlaying = false;
    wasOn = true;
    sentChannel.fill(0);
    passHeld.fill(0);
    uiStep = -1; uiKeys = 0;
}

bool WeaverProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void WeaverProcessor::releaseSent(juce::MidiBuffer& midi, int offset) {
    for (int note = 0; note < 128; ++note)
        if (sentChannel[(size_t) note] != 0) {
            midi.addEvent(juce::MidiMessage::noteOff((int) sentChannel[(size_t) note], note), offset);
            sentChannel[(size_t) note] = 0;
        }
}

void WeaverProcessor::emit(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio, int numSamples,
                        bool midiOut, bool synthOn) {
    const int channels[2] = { juce::jlimit(1, 16, juce::roundToInt(raw(ids::warpChannel)->load())),
                             juce::jlimit(1, 16, juce::roundToInt(raw(ids::weftChannel)->load())) };
    float* L = audio.getNumChannels() > 0 ? audio.getWritePointer(0) : nullptr;
    float* R = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
    int pos = 0;
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.offset);
        if (L != nullptr && off > pos) { synth.render(L + pos, R != nullptr ? R + pos : nullptr, off - pos); pos = off; }
        const auto note = (size_t) (e.note & 127);
        if (e.on) {
            if (midiOut) {
                const int channel = channels[e.part & 1];
                midi.addEvent(juce::MidiMessage::noteOn(channel, e.note, (juce::uint8) e.velocity), off);
                sentChannel[note] = (uint8_t) channel;
            }
            if (synthOn) synth.noteOn(e.note, e.velocity);
        } else {
            if (sentChannel[note] != 0) {
                midi.addEvent(juce::MidiMessage::noteOff((int) sentChannel[note], e.note), off);
                sentChannel[note] = 0;
            }
            synth.noteOff(e.note);
        }
    }
    if (!synthOn) synth.allNotesOff();
    if (L != nullptr && pos < numSamples) synth.render(L + pos, R != nullptr ? R + pos : nullptr, numSamples - pos);
}

void WeaverProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = audio.getNumSamples();
    audio.clear();
    if (numSamples <= 0) return;
    keyboard.processNextMidiBuffer(midi, 0, numSamples, true);

    juce::MidiBuffer input;
    input.swapWith(midi);

    const bool on = raw(ids::arpOn)->load() > 0.5f;
    const bool midiOut = raw(ids::midiOut)->load() > 0.5f;
    const bool synthOn = raw(ids::synthOn)->load() > 0.5f;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(raw(ids::warpChannel)->load()));

    bool playing = false, havePpq = false;
    double bpm = lastBpm.load(), ppq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm = bpm; }
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
        }

    synth.setParams(juce::roundToInt(raw(ids::synthWave)->load()), raw(ids::synthTone)->load(),
                    raw(ids::synthDecay)->load(), raw(ids::synthVol)->load());
    events->clear();

    if (wasMidiOut && !midiOut) releaseSent(midi, 0);
    wasMidiOut = midiOut;

    const auto settings = buildSettings();
    std::array<weave::InEvent, 512> in {};
    int numIn = 0;
    auto push = [&](weave::InEvent::Type t, int offset, int note, int vel) {
        if (numIn < (int) in.size()) in[(size_t) numIn++] = { t, offset, note, vel };
    };

    if (on != wasOn) {
        if (on) {           // keys already held carry on into the arpeggio
            for (int note = 0; note < 128; ++note)
                if (passHeld[(size_t) note] != 0) {
                    if (midiOut) midi.addEvent(juce::MidiMessage::noteOff(channel, note), 0);
                    synth.noteOff(note);
                    push(weave::InEvent::NoteOn, 0, note, passHeld[(size_t) note]);
                }
            passHeld.fill(0);
        } else {
            engine.reset();
            releaseSent(midi, 0);
            synth.allNotesOff();
        }
        wasOn = on;
    }

    for (const auto meta : input) {
        auto m = meta.getMessage();
        const int off = juce::jlimit(0, numSamples - 1, meta.samplePosition);
        if (!on) {          // pass everything through, and play it on the preview synth
            if (m.isNoteOn()) {
                passHeld[(size_t) m.getNoteNumber()] = m.getVelocity();
                if (synthOn) synth.noteOn(m.getNoteNumber(), m.getVelocity());
            } else if (m.isNoteOff()) {
                passHeld[(size_t) m.getNoteNumber()] = 0;
                synth.noteOff(m.getNoteNumber());
            } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
                passHeld.fill(0);
                synth.allNotesOff();
            }
            if (midiOut) midi.addEvent(m, off);
            continue;
        }
        if (m.isNoteOn()) push(weave::InEvent::NoteOn, off, m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) push(weave::InEvent::NoteOff, off, m.getNoteNumber(), 0);
        else if (m.isSustainPedalOn() || m.isSustainPedalOff()) push(weave::InEvent::Sustain, off, m.isSustainPedalOn() ? 1 : 0, 0);
        else {
            if (m.isAllNotesOff() || m.isAllSoundOff()) push(weave::InEvent::AllOff, off, 0, 0);
            if (midiOut) {  // pitch bend, mod wheel, pressure and other controllers go to the instrument
                if (m.getChannel() > 0) m.setChannel(channel);
                midi.addEvent(m, off);
            }
        }
    }

    if (on) {
        weave::Clock clock;
        clock.hostSynced = playing && havePpq;
        clock.hostPosition = ppq / settings.stepBeats;
        clock.stepsPerSample = bpm / 60.0 / sampleRate / settings.stepBeats;
        clock.chordWindow = 0.008 * sampleRate;

        if (clearRequest.exchange(false)) { engine.clearKeys(0, *events); numExportKeys = 0; }
        if (wasPlaying && !playing) engine.dropLatched(0, *events);
        engine.process(settings, clock, numSamples, in.data(), numIn, *events);
        publish();
    } else {
        uiStep = -1; uiKeys = 0;
    }
    wasPlaying = playing;

    emit(midi, audio, numSamples, midiOut, synthOn);
}

void WeaverProcessor::publish() {
    uiStep = engine.patternStep();
    uiCycle = (int) engine.patternCycle();
    uiKeys = engine.numKeys();
    if (engine.numKeys() > 0) {
        const auto chord = engine.chord();
        for (int i = 0; i < chord.n; ++i)
            exportKeys[(size_t) i] = chord.note[(size_t) i] | (chord.velocity[(size_t) i] << 8);
        numExportKeys = chord.n;
    }
}

void WeaverProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    engine.reset();
    synth.allNotesOff();
    releaseSent(midi, 0);
    uiStep = -1; uiKeys = 0;
}

juce::File WeaverProcessor::createMidiExportFile() const {
    auto s = buildSettings();
    s.hold = weave::HoldMode::Off;
    s.songSync = false;
    const int bars = juce::jlimit(1, 16, juce::roundToInt(raw(ids::exportBars)->load()));
    constexpr int ppqTicks = 960, block = 512;
    const double samplesPerStep = s.stepBeats * ppqTicks;      // one "sample" is one MIDI tick
    const int total = bars * 4 * ppqTicks;

    auto chord = lastChord();
    if (chord.n == 0)
        for (int n : { 60, 63, 67, 70 }) chord.add(n, 100);
    std::vector<weave::InEvent> keys;
    for (int i = 0; i < chord.n; ++i)
        keys.push_back({ weave::InEvent::NoteOn, 0, chord.note[(size_t) i], chord.velocity[(size_t) i] });

    weave::Engine e;
    auto out = std::make_unique<weave::EventList>();
    juce::MidiMessageSequence seq;
    const int channels[2] = { juce::jlimit(1, 16, juce::roundToInt(raw(ids::warpChannel)->load())),
                              juce::jlimit(1, 16, juce::roundToInt(raw(ids::weftChannel)->load())) };
    std::array<int, 128> open {};
    auto add = [&](const weave::OutEvent& ev, int time) {
        const auto note = (size_t) (ev.note & 127);
        if (ev.on) {
            open[note] = channels[ev.part & 1];
            seq.addEvent(juce::MidiMessage::noteOn(open[note], ev.note, (juce::uint8) ev.velocity), time);
        } else if (open[note] != 0) {
            seq.addEvent(juce::MidiMessage::noteOff(open[note], ev.note), time);
            open[note] = 0;
        }
    };
    for (int t = 0; t < total; t += block) {
        const int n = juce::jmin(block, total - t);
        out->clear();
        e.process(s, { true, t / samplesPerStep, 1.0 / samplesPerStep, 0.0 }, n,
                  keys.data(), t == 0 ? (int) keys.size() : 0, *out);
        for (int i = 0; i < out->n; ++i) add(out->e[(size_t) i], t + out->e[(size_t) i].offset);
    }
    for (int note = 0; note < 128; ++note)
        if (open[(size_t) note] != 0) seq.addEvent(juce::MidiMessage::noteOff(open[(size_t) note], note), total);
    seq.addEvent(juce::MidiMessage::endOfTrack(), total);

    juce::MidiFile file;
    file.setTicksPerQuarterNote(ppqTicks);
    file.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ArpWeaver");
    dir.createDirectory();
    auto f = dir.getChildFile(juce::File::createLegalFileName("ArpWeaver " + factory::name(presetIndex.load()) + ".mid"));
    f.deleteFile();
    juce::FileOutputStream stream(f);
    if (stream.openedOk()) file.writeTo(stream);
    return f;
}

juce::AudioProcessorEditor* WeaverProcessor::createEditor() { return new WeaverEditor(*this); }

void WeaverProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = apvts.copyState().createXml()) {
        xml->setAttribute("preset", presetIndex.load());
        copyXmlToBinary(*xml, dest);
    }
}

void WeaverProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    presetIndex = juce::jlimit(0, factory::size() - 1, xml->getIntAttribute("preset", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WeaverProcessor(); }
