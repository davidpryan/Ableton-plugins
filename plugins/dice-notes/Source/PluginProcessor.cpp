#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
}

juce::AudioProcessorValueTreeState::ParameterLayout DiceProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto choice = [&](const juce::String& id, const juce::String& name, juce::StringArray items, int def) {
        L.add(std::make_unique<juce::AudioParameterChoice>(pid(id), name, items, def));
    };
    auto integer = [&](const juce::String& id, const juce::String& name, int lo, int hi, int def,
                       std::function<juce::String (int, int)> text = nullptr) {
        juce::AudioParameterIntAttributes a;
        if (text) a = a.withStringFromValueFunction(std::move(text));
        L.add(std::make_unique<juce::AudioParameterInt>(pid(id), name, lo, hi, def, a));
    };
    auto boolean = [&](const juce::String& id, const juce::String& name, bool def) {
        L.add(std::make_unique<juce::AudioParameterBool>(pid(id), name, def));
    };
    auto percent = [&](const juce::String& id, const juce::String& name, float def) {
        L.add(std::make_unique<juce::AudioParameterFloat>(pid(id), name, juce::NormalisableRange<float>(0.f, 1.f), def,
              juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                  [](float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; })));
    };
    auto noteName = [](int v, int) { return juce::MidiMessage::getMidiNoteName(v, true, true, 3); };
    juce::StringArray scales, keys, lengths;
    for (auto* n : tables::scaleNames) scales.add(n);
    for (auto* n : tables::keyNames) keys.add(n);
    for (auto* n : tables::lengthNames) lengths.add(n);

    boolean(ids::diceOn, "Dice On", true);
    choice(ids::repeatMode, "Repeat", { "Free", "Song Position", "Note Order" }, 0);
    integer(ids::seed, "Seed", 1, 9999, 1);
    boolean(ids::syncChance, "Sync Chance", false);
    boolean(ids::chordAsOne, "Chords As One", true);
    choice(ids::key, "Key", keys, 0);
    choice(ids::scale, "Scale", scales, 1);
    boolean(ids::snapAll, "Snap All Notes", false);
    percent(ids::playChance, "Play Chance", 1.f);
    boolean(ids::condOn, "Conditional", false);
    integer(ids::condLength, "Conditional Steps", 2, 8, 4);
    choice(ids::condReset, "Conditional Reset", { "Never", "On Play", "After 1 s", "After 5 s" }, 1);
    for (int i = 0; i < dice::kMaxSteps; ++i) boolean(ids::cond(i), "Condition " + juce::String(i + 1), true);
    percent(ids::pitchChance, "Pitch Chance", 0.25f);
    choice(ids::pitchMode, "Pitch Mode", { "Semitones +/-", "Between", "Set To" }, 0);
    integer(ids::pitchRange, "Pitch Range", 0, 24, 5);
    integer(ids::pitchLow, "Pitch Low", 0, 127, 48, noteName);
    integer(ids::pitchHigh, "Pitch High", 0, 127, 72, noteName);
    integer(ids::pitchNote, "Pitch Note", 0, 127, 60, noteName);
    percent(ids::octaveChance, "Octave Chance", 0.f);
    choice(ids::octaveDir, "Octave Direction", { "Up and Down", "Up", "Down" }, 0);
    integer(ids::octaveRange, "Octave Range", 1, 4, 1);
    percent(ids::velChance, "Velocity Chance", 0.5f);
    choice(ids::velMode, "Velocity Mode", { "Offset +/-", "Between", "Set To" }, 0);
    integer(ids::velRange, "Velocity Offset", 0, 126, 20);
    integer(ids::velLow, "Velocity Low", 1, 127, 60);
    integer(ids::velHigh, "Velocity High", 1, 127, 120);
    integer(ids::velValue, "Velocity Value", 1, 127, 100);
    percent(ids::timeChance, "Timing Chance", 0.f);
    integer(ids::timeMs, "Timing Amount", 0, 250, 25, [](int v, int) { return juce::String(v) + " ms"; });
    percent(ids::lenChance, "Length Chance", 0.f);
    choice(ids::lenMode, "Length Mode", { "Set To", "Between", "Stretch", "Shorten" }, 1);
    choice(ids::lenA, "Length A", lengths, 3);
    choice(ids::lenB, "Length B", lengths, 7);
    boolean(ids::midiOut, "MIDI Out", true);
    integer(ids::outChannel, "Output Channel", 0, 16, 0, [](int v, int) { return v == 0 ? juce::String("As In") : juce::String(v); });
    integer(ids::rejectChannel, "Rejected Channel", 0, 16, 0, [](int v, int) { return v == 0 ? juce::String("Drop") : juce::String(v); });
    integer(ids::exportBars, "Export Bars", 1, 16, 4);
    boolean(ids::synthOn, "Preview Synth", true);
    percent(ids::synthVol, "Synth Volume", 0.6f);
    choice(ids::synthWave, "Synth Wave", { "Saw", "Square", "Triangle" }, 2);
    percent(ids::synthTone, "Synth Tone", 0.6f);
    percent(ids::synthDecay, "Synth Decay", 0.45f);
    return L;
}

DiceProcessor::DiceProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DiceNotes", createLayout()),
      engine(std::make_unique<dice::Engine>()),
      events(std::make_unique<dice::EventList>())
{
    programs.count = [] { return factory::size(); };
    programs.name = [] (int i) { return factory::name(i); };
    programs.load = [this] (int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex.load(); };
    engine->seedFree((uint32_t) juce::Random::getSystemRandom().nextInt(0x7fffffff));
}

void DiceProcessor::loadPreset(int i) {
    if (i < 0 || i >= factory::size()) return;
    factory::load(apvts, i);
    presetIndex = i;
}

dice::Settings DiceProcessor::buildSettings(double sr) const {
    dice::Settings s;
    auto f = [this](const juce::String& id) { return raw(id)->load(); };
    auto n = [this](const juce::String& id) { return juce::roundToInt(raw(id)->load()); };
    s.repeat = (dice::Repeat) n(ids::repeatMode);
    s.seed = (uint32_t) n(ids::seed);
    s.syncChance = f(ids::syncChance) > 0.5f;
    s.chordAsOne = f(ids::chordAsOne) > 0.5f;
    s.playChance = f(ids::playChance);
    s.condOn = f(ids::condOn) > 0.5f;
    s.condLength = n(ids::condLength);
    for (int i = 0; i < dice::kMaxSteps; ++i) s.cond[(size_t) i] = f(ids::cond(i)) > 0.5f;
    s.condReset = (dice::CondReset) n(ids::condReset);
    s.pitchChance = f(ids::pitchChance);
    s.pitchMode = (dice::PitchMode) n(ids::pitchMode);
    s.pitchRange = n(ids::pitchRange);
    s.pitchLow = n(ids::pitchLow);
    s.pitchHigh = n(ids::pitchHigh);
    s.pitchNote = n(ids::pitchNote);
    s.root = n(ids::key);
    s.scaleMask = tables::scaleMasks[juce::jlimit(0, tables::kScales - 1, n(ids::scale))];
    s.snapAll = f(ids::snapAll) > 0.5f;
    s.octaveChance = f(ids::octaveChance);
    s.octaveDir = (dice::OctaveDir) n(ids::octaveDir);
    s.octaveRange = n(ids::octaveRange);
    s.velChance = f(ids::velChance);
    s.velMode = (dice::VelMode) n(ids::velMode);
    s.velRange = n(ids::velRange);
    s.velLow = n(ids::velLow);
    s.velHigh = n(ids::velHigh);
    s.velValue = n(ids::velValue);
    s.timeChance = f(ids::timeChance);
    s.timeMax = 0.001 * n(ids::timeMs) * sr;
    s.lenChance = f(ids::lenChance);
    s.lenMode = (dice::LenMode) n(ids::lenMode);
    s.lenA = tables::lengthBeats[juce::jlimit(0, tables::kLengths - 1, n(ids::lenA))];
    s.lenB = tables::lengthBeats[juce::jlimit(0, tables::kLengths - 1, n(ids::lenB))];
    return s;
}

void DiceProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    engine->reset();
    events->clear();
    wasOn = true;
    sent.fill(0);
    passHeld.fill(0);
    uiStep = -1;
}

bool DiceProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DiceProcessor::record(double beat, int kind, bool on, int note, int velocity) {
    const uint32_t n = histCount.load(std::memory_order_relaxed);
    histBeat[n % kHistory] = beat;
    histData[n % kHistory] = (uint32_t) (kind | ((on ? 1 : 0) << 2) | ((note & 127) << 3) | ((velocity & 127) << 10));
    histCount.store(n + 1, std::memory_order_release);
}

std::vector<DiceProcessor::Record> DiceProcessor::history() const {
    const uint32_t n = histCount.load(std::memory_order_acquire);
    std::vector<Record> r;
    for (uint32_t i = n > kHistory ? n - kHistory : 0; i < n; ++i) {
        const uint32_t d = histData[i % kHistory].load();
        r.push_back({ histBeat[i % kHistory].load(), (int) (d & 3), ((d >> 2) & 1) != 0,
                      (int) ((d >> 3) & 127), (int) ((d >> 10) & 127) });
    }
    return r;
}

void DiceProcessor::send(juce::MidiBuffer& midi, const dice::Event& e, int offset, bool midiOut) {
    const auto slot = (size_t) (((e.channel - 1) & 15) * 128 + (e.note & 127));
    if (e.on) {
        if (midiOut) {
            midi.addEvent(juce::MidiMessage::noteOn(e.channel, e.note, (juce::uint8) e.velocity), offset);
            sent[slot] = 1;
        }
    } else if (sent[slot] != 0) {
        midi.addEvent(juce::MidiMessage::noteOff(e.channel, e.note), offset);
        sent[slot] = 0;
    }
}

void DiceProcessor::releaseSent(juce::MidiBuffer& midi, int offset) {
    for (size_t i = 0; i < sent.size(); ++i)
        if (sent[i] != 0) {
            midi.addEvent(juce::MidiMessage::noteOff((int) (i / 128) + 1, (int) (i % 128)), offset);
            sent[i] = 0;
        }
}

void DiceProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = audio.getNumSamples();
    audio.clear();
    if (numSamples <= 0) return;
    keyboard.processNextMidiBuffer(midi, 0, numSamples, true);

    juce::MidiBuffer input;
    input.swapWith(midi);

    const bool on = raw(ids::diceOn)->load() > 0.5f;
    const bool midiOut = raw(ids::midiOut)->load() > 0.5f;
    const bool synthOn = raw(ids::synthOn)->load() > 0.5f;

    dice::Clock clock;
    double bpm = lastBpm.load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm = bpm; }
            if (auto p = pos->getPpqPosition()) { clock.ppq = *p; clock.playing = pos->getIsPlaying(); }
        }
    clock.sampleRate = sampleRate;
    clock.beatsPerSample = bpm / 60.0 / sampleRate;
    const double beat0 = clockBeats.load();

    synth.setParams(juce::roundToInt(raw(ids::synthWave)->load()), raw(ids::synthTone)->load(),
                    raw(ids::synthDecay)->load(), raw(ids::synthVol)->load());
    events->clear();

    if (wasMidiOut && !midiOut) releaseSent(midi, 0);
    wasMidiOut = midiOut;

    if (on != wasOn) {
        if (on) {                   // keys that went straight through are released
            for (size_t i = 0; i < passHeld.size(); ++i)
                if (passHeld[i] != 0) {
                    midi.addEvent(juce::MidiMessage::noteOff((int) (i / 128) + 1, (int) (i % 128)), 0);
                    synth.noteOff((int) (i % 128));
                }
            passHeld.fill(0);
        } else {
            engine->flush(0, *events);
            releaseSent(midi, 0);
            synth.allNotesOff();
            events->clear();
        }
        wasOn = on;
    }

    std::array<dice::InEvent, 512> in {};
    int numIn = 0;
    for (const auto meta : input) {
        const auto m = meta.getMessage();
        const int off = juce::jlimit(0, numSamples - 1, meta.samplePosition);
        const double beat = beat0 + off * clock.beatsPerSample;
        const bool noteOn = m.isNoteOn(), noteOff = m.isNoteOff();
        if (noteOn || noteOff) record(beat, In, noteOn, m.getNoteNumber(), noteOn ? m.getVelocity() : 0);

        if (!on) {                  // pass everything through, and play it on the preview synth
            if (noteOn || noteOff) {
                const auto slot = (size_t) ((m.getChannel() - 1) * 128 + m.getNoteNumber());
                passHeld[slot] = noteOn ? 1 : 0;
                if (noteOn && synthOn) synth.noteOn(m.getNoteNumber(), m.getVelocity());
                if (noteOff) synth.noteOff(m.getNoteNumber());
                record(beat, Out, noteOn, m.getNoteNumber(), noteOn ? m.getVelocity() : 0);
            } else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allNotesOff();
            midi.addEvent(m, off);
            continue;
        }
        if (noteOn || noteOff) {
            if (numIn < (int) in.size())
                in[(size_t) numIn++] = { noteOn ? dice::InEvent::NoteOn : dice::InEvent::NoteOff, off,
                                         m.getNoteNumber(), noteOn ? m.getVelocity() : 0, m.getChannel() };
        } else {
            if ((m.isAllNotesOff() || m.isAllSoundOff()) && numIn < (int) in.size())
                in[(size_t) numIn++] = { dice::InEvent::AllOff, off, 0, 0, 1 };
            auto copy = m;          // pedal, bend, mod wheel and pressure go to the instrument
            const int channel = juce::roundToInt(raw(ids::outChannel)->load());
            if (channel > 0 && copy.getChannel() > 0) copy.setChannel(channel);
            midi.addEvent(copy, off);
        }
    }

    if (on) {
        dice::Routing routing;
        routing.outChannel = juce::roundToInt(raw(ids::outChannel)->load());
        routing.rejectChannel = juce::roundToInt(raw(ids::rejectChannel)->load());
        engine->process(buildSettings(sampleRate), routing, clock, numSamples, in.data(), numIn, *events);
        uiStep = engine->conditionStep();
    } else uiStep = -1;

    float* L = audio.getNumChannels() > 0 ? audio.getWritePointer(0) : nullptr;
    float* R = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
    int pos = 0;
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, numSamples - 1, e.offset);
        if (L != nullptr && off > pos) { synth.render(L + pos, R != nullptr ? R + pos : nullptr, off - pos); pos = off; }
        send(midi, e, off, midiOut);
        record(beat0 + off * clock.beatsPerSample, e.kind == dice::Event::Out ? Out : Rejected, e.on, e.note, e.velocity);
        if (e.kind == dice::Event::Out) {       // rejected notes are for another instrument
            if (!e.on) synth.noteOff(e.note);
            else if (synthOn) synth.noteOn(e.note, e.velocity);
        }
    }
    if (!synthOn) synth.allNotesOff();
    if (L != nullptr && pos < numSamples) synth.render(L + pos, R != nullptr ? R + pos : nullptr, numSamples - pos);
    clockBeats = beat0 + numSamples * clock.beatsPerSample;
}

void DiceProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    events->clear();
    engine->flush(0, *events);
    synth.allNotesOff();
    releaseSent(midi, 0);       // incoming MIDI stays in the buffer and passes through
    uiStep = -1;
}

juce::File DiceProcessor::createMidiExportFile() const {
    constexpr int ticks = 960;
    const int bars = juce::jlimit(1, 16, juce::roundToInt(raw(ids::exportBars)->load()));
    const double end = beatNow(), length = bars * 4.0;
    const auto records = history();

    // Start the clip on the first note inside the window.
    double first = end;
    for (const auto& r : records)
        if (r.kind == Out && r.on && r.beat >= end - length) { first = r.beat; break; }

    juce::MidiMessageSequence seq;
    std::array<bool, 128> open {};
    for (const auto& r : records) {
        if (r.kind != Out || r.beat < first) continue;
        const double t = (r.beat - first) * ticks;
        if (r.on) { seq.addEvent(juce::MidiMessage::noteOn(1, r.note, (juce::uint8) r.velocity), t); open[(size_t) r.note] = true; }
        else if (open[(size_t) r.note]) { seq.addEvent(juce::MidiMessage::noteOff(1, r.note), t); open[(size_t) r.note] = false; }
    }
    for (int n = 0; n < 128; ++n)
        if (open[(size_t) n]) seq.addEvent(juce::MidiMessage::noteOff(1, n), (end - first) * ticks);
    seq.addEvent(juce::MidiMessage::endOfTrack(), length * ticks);

    juce::MidiFile file;
    file.setTicksPerQuarterNote(ticks);
    file.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DiceNotes");
    dir.createDirectory();
    auto f = dir.getChildFile(juce::File::createLegalFileName("DiceNotes " + factory::name(presetIndex.load()) + ".mid"));
    f.deleteFile();
    juce::FileOutputStream stream(f);
    if (stream.openedOk()) file.writeTo(stream);
    return f;
}

juce::AudioProcessorEditor* DiceProcessor::createEditor() { return new DiceEditor(*this); }

void DiceProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = apvts.copyState().createXml()) {
        xml->setAttribute("preset", presetIndex.load());
        copyXmlToBinary(*xml, dest);
    }
}

void DiceProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    presetIndex = juce::jlimit(0, factory::size() - 1, xml->getIntAttribute("preset", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DiceProcessor(); }
