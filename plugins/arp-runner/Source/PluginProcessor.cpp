#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
}

juce::AudioProcessorValueTreeState::ParameterLayout ArpProcessor::createLayout() {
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
    auto percent = [&](const juce::String& id, const juce::String& name, float lo, float def) {
        L.add(std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, 1.f), def,
                                      Attr().withStringFromValueFunction(pct)));
    };
    juce::StringArray rateNames;
    for (auto* n : rates::names) rateNames.add(n);

    boolean(ids::arpOn, "Arpeggiator On", true);
    choice(ids::mode, "Direction", { "Up", "Down", "Up+Down", "Random", "As Played" }, 0);
    choice(ids::insert, "Insert", { "Off", "Low", "High", "3-1", "4-2" }, 0);
    integer(ids::octaves, "Octave Range", 1, 4, 1);
    integer(ids::octShift, "Octave Shift", -3, 3, 0);
    boolean(ids::hold, "Hold", false);
    L.add(std::make_unique<Float>(pid(ids::gate), "Gate Length", juce::NormalisableRange<float>(0.05f, 1.f), 0.6f,
          Attr().withStringFromValueFunction([](float v, int) { return v >= 0.999f ? juce::String("Tie") : pct(v, 0); })));
    percent(ids::shuffle, "Shuffle", 0.f, 0.f);
    boolean(ids::sync, "Tempo Sync", true);
    choice(ids::rate, "Rate", rateNames, rates::kDefault);
    juce::NormalisableRange<float> hz(0.1f, 250.f);
    hz.setSkewForCentre(8.f);
    L.add(std::make_unique<Float>(pid(ids::freeHz), "Free Rate", hz, 8.f, Attr().withStringFromValueFunction(
          [](float v, int) { return juce::String(v, v < 10.f ? 2 : 1) + " Hz"; })));
    choice(ids::velMode, "Velocity Mode", { "As Played", "Fixed" }, 0);
    integer(ids::velocity, "Velocity", 1, 127, 100);
    integer(ids::accent, "Accent", 0, 64, 24);
    boolean(ids::repeatSingle, "Repeat Single Note", true);
    choice(ids::rests, "Rests", { "Wait", "Skip" }, 0);
    integer(ids::patLen, "Pattern Length", 1, 16, 16);
    for (int i = 0; i < arp::kSteps; ++i)
        choice(ids::step(i), "Step " + juce::String(i + 1), { "Rest", "On", "Accent" }, 1);
    boolean(ids::midiOut, "MIDI Out", true);
    integer(ids::outChannel, "Output Channel", 1, 16, 1);
    integer(ids::exportBars, "Export Bars", 1, 16, 2);
    boolean(ids::synthOn, "Preview Synth", true);
    percent(ids::synthVol, "Synth Volume", 0.f, 0.6f);
    choice(ids::synthWave, "Synth Wave", { "Saw", "Square", "Triangle" }, 0);
    percent(ids::synthTone, "Synth Tone", 0.f, 0.55f);
    percent(ids::synthDecay, "Synth Decay", 0.f, 0.4f);
    return L;
}

ArpProcessor::ArpProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ArpRunner", createLayout()),
      events(std::make_unique<arp::EventList>())
{
    programs.count = [] { return factory::size(); };
    programs.name = [] (int i) { return factory::name(i); };
    programs.load = [this] (int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex.load(); };
    engine.seed((uint32_t) juce::Random::getSystemRandom().nextInt(0x7fffffff));
}

void ArpProcessor::loadPreset(int i) {
    if (i < 0 || i >= factory::size()) return;
    factory::load(apvts, i);
    presetIndex = i;
}

arp::Settings ArpProcessor::buildSettings() const {
    arp::Settings s;
    auto f = [this](const juce::String& id) { return raw(id)->load(); };
    auto n = [this](const juce::String& id) { return juce::roundToInt(raw(id)->load()); };
    s.mode = (arp::Mode) juce::jlimit(0, 4, n(ids::mode));
    s.insert = (arp::Insert) juce::jlimit(0, 4, n(ids::insert));
    s.octaves = n(ids::octaves);
    s.octaveShift = n(ids::octShift);
    s.hold = f(ids::hold) > 0.5f;
    s.gate = f(ids::gate);
    s.shuffle = f(ids::shuffle);
    s.fixedVelocity = n(ids::velMode) == 1;
    s.velocity = n(ids::velocity);
    s.accent = n(ids::accent);
    s.repeatSingle = f(ids::repeatSingle) > 0.5f;
    s.restsAdvance = n(ids::rests) == 1;
    s.patternLength = n(ids::patLen);
    return s;
}

void ArpProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    engine.reset();
    events->clear();
    wasPlaying = false;
    wasOn = true;
    sentChannel.fill(0);
    passHeld.fill(0);
    uiStep = -1; uiNote = -1; uiSequenceIndex = -1; uiSequenceLength = 0;
}

bool ArpProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ArpProcessor::releaseSent(juce::MidiBuffer& midi, int offset) {
    for (int note = 0; note < 128; ++note)
        if (sentChannel[(size_t) note] != 0) {
            midi.addEvent(juce::MidiMessage::noteOff((int) sentChannel[(size_t) note], note), offset);
            sentChannel[(size_t) note] = 0;
        }
}

void ArpProcessor::emit(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio, int numSamples,
                        bool midiOut, int channel, bool synthOn) {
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

void ArpProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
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
    const int channel = juce::jlimit(1, 16, juce::roundToInt(raw(ids::outChannel)->load()));
    const bool sync = raw(ids::sync)->load() > 0.5f;
    const int rate = juce::jlimit(0, rates::kNum - 1, juce::roundToInt(raw(ids::rate)->load()));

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
    std::array<arp::InEvent, 512> in {};
    int numIn = 0;
    auto push = [&](arp::InEvent::Type t, int offset, int note, int vel) {
        if (numIn < (int) in.size()) in[(size_t) numIn++] = { t, offset, note, vel };
    };

    if (on != wasOn) {
        if (on) {           // keys already held carry on into the arpeggio
            for (int note = 0; note < 128; ++note)
                if (passHeld[(size_t) note] != 0) {
                    if (midiOut) midi.addEvent(juce::MidiMessage::noteOff(channel, note), 0);
                    synth.noteOff(note);
                    push(arp::InEvent::NoteOn, 0, note, passHeld[(size_t) note]);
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
        if (m.isNoteOn()) push(arp::InEvent::NoteOn, off, m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) push(arp::InEvent::NoteOff, off, m.getNoteNumber(), 0);
        else if (m.isSustainPedalOn() || m.isSustainPedalOff()) push(arp::InEvent::Sustain, off, m.isSustainPedalOn() ? 1 : 0, 0);
        else {
            if (m.isAllNotesOff() || m.isAllSoundOff()) push(arp::InEvent::AllOff, off, 0, 0);
            if (midiOut) {  // pitch bend, mod wheel, pressure and other controllers go to the instrument
                if (m.getChannel() > 0) m.setChannel(channel);
                midi.addEvent(m, off);
            }
        }
    }

    if (on) {
        const double stepBeats = rates::beats[rate];
        arp::Clock clock;
        clock.hostSynced = sync && playing && havePpq;
        clock.hostPosition = ppq / stepBeats;
        clock.stepsPerSample = sync ? bpm / 60.0 / sampleRate / stepBeats
                                    : (double) raw(ids::freeHz)->load() / sampleRate;
        clock.chordWindow = 0.008 * sampleRate;

        // the step pattern lives in the settings
        auto s = settings;
        for (int i = 0; i < arp::kSteps; ++i)
            s.steps[(size_t) i] = (uint8_t) juce::jlimit(0, 2, juce::roundToInt(raw(ids::step(i))->load()));

        if (wasPlaying && !playing) engine.dropLatched(s, 0, *events);
        engine.process(s, clock, numSamples, in.data(), numIn, *events);
        publish();
    } else {
        uiStep = -1; uiNote = -1; uiSequenceIndex = -1; uiSequenceLength = 0;
    }
    wasPlaying = playing;

    emit(midi, audio, numSamples, midiOut, channel, synthOn);
}

void ArpProcessor::publish() {
    std::array<arp::Note, kUiSeq> notes {};
    const int n = engine.buildSequence(buildSettings(), notes.data(), kUiSeq);
    for (int i = 0; i < n; ++i) uiSequence[(size_t) i] = notes[(size_t) i].note;
    uiSequenceLength = n;
    uiSequenceIndex = engine.sequenceIndex();
    uiStep = engine.patternStep();
    uiNote = engine.sounding();
    if (engine.numKeys() > 0) {
        for (int i = 0; i < engine.numKeys(); ++i)
            exportKeys[(size_t) i] = engine.keyNote(i) | (engine.keyVelocity(i) << 8);
        numExportKeys = engine.numKeys();
    }
}

void ArpProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    engine.reset();
    synth.allNotesOff();
    releaseSent(midi, 0);
    uiStep = -1; uiNote = -1; uiSequenceIndex = -1; uiSequenceLength = 0;
}

juce::File ArpProcessor::createMidiExportFile() const {
    auto s = buildSettings();
    for (int i = 0; i < arp::kSteps; ++i)
        s.steps[(size_t) i] = (uint8_t) juce::jlimit(0, 2, juce::roundToInt(raw(ids::step(i))->load()));
    s.hold = false;

    const bool sync = raw(ids::sync)->load() > 0.5f;
    const double bpm = lastBpm.load();
    const double stepBeats = sync ? rates::beats[juce::jlimit(0, rates::kNum - 1, juce::roundToInt(raw(ids::rate)->load()))]
                                  : bpm / 60.0 / (double) raw(ids::freeHz)->load();
    const int bars = juce::jlimit(1, 16, juce::roundToInt(raw(ids::exportBars)->load()));
    constexpr int ppqTicks = 960, block = 512;
    const double samplesPerStep = stepBeats * ppqTicks;        // one "sample" is one MIDI tick
    const int total = bars * 4 * ppqTicks;

    std::vector<arp::InEvent> keys;
    const int nk = numExportKeys.load();
    for (int i = 0; i < nk; ++i) {
        const int v = exportKeys[(size_t) i].load();
        keys.push_back({ arp::InEvent::NoteOn, 0, v & 127, v >> 8 });
    }
    if (keys.empty())
        for (int n : { 60, 63, 67 }) keys.push_back({ arp::InEvent::NoteOn, 0, n, 100 });

    arp::Engine e;
    auto out = std::make_unique<arp::EventList>();
    juce::MidiMessageSequence seq;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(raw(ids::outChannel)->load()));
    for (int t = 0; t < total; t += block) {
        const int n = juce::jmin(block, total - t);
        out->clear();
        e.process(s, { true, t / samplesPerStep, 1.0 / samplesPerStep, 0.0 }, n,
                  keys.data(), t == 0 ? (int) keys.size() : 0, *out);
        for (int i = 0; i < out->n; ++i) {
            const auto& ev = out->e[(size_t) i];
            seq.addEvent(ev.on ? juce::MidiMessage::noteOn(channel, ev.note, (juce::uint8) ev.velocity)
                               : juce::MidiMessage::noteOff(channel, ev.note), t + ev.offset);
        }
    }
    if (e.sounding() >= 0) seq.addEvent(juce::MidiMessage::noteOff(channel, e.sounding()), total);
    seq.addEvent(juce::MidiMessage::endOfTrack(), total);

    juce::MidiFile file;
    file.setTicksPerQuarterNote(ppqTicks);
    file.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ArpRunner");
    dir.createDirectory();
    auto f = dir.getChildFile(juce::File::createLegalFileName("ArpRunner " + factory::name(presetIndex.load()) + ".mid"));
    f.deleteFile();
    juce::FileOutputStream stream(f);
    if (stream.openedOk()) file.writeTo(stream);
    return f;
}

juce::AudioProcessorEditor* ArpProcessor::createEditor() { return new ArpEditor(*this); }

void ArpProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = apvts.copyState().createXml()) {
        xml->setAttribute("preset", presetIndex.load());
        copyXmlToBinary(*xml, dest);
    }
}

void ArpProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    presetIndex = juce::jlimit(0, factory::size() - 1, xml->getIntAttribute("preset", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ArpProcessor(); }
