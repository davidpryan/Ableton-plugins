#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::String noteName(int v, int) { return juce::MidiMessage::getMidiNoteName(v, true, true, 3); }
juce::String signedInt(int v, int) { return (v > 0 ? "+" : "") + juce::String(v); }
}

juce::AudioProcessorValueTreeState::ParameterLayout ShaperProcessor::createLayout() {
    using Float = juce::AudioParameterFloat;
    using Int = juce::AudioParameterInt;
    using Bool = juce::AudioParameterBool;
    using Choice = juce::AudioParameterChoice;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto choice = [&](const juce::String& id, const juce::String& name, juce::StringArray items, int def) {
        L.add(std::make_unique<Choice>(pid(id), name, items, def));
    };
    auto integer = [&](const juce::String& id, const juce::String& name, int lo, int hi, int def,
                       juce::String (*text)(int, int) = nullptr) {
        juce::AudioParameterIntAttributes a;
        if (text != nullptr) a = a.withStringFromValueFunction(text);
        L.add(std::make_unique<Int>(pid(id), name, lo, hi, def, a));
    };
    auto boolean = [&](const juce::String& id, const juce::String& name, bool def) {
        L.add(std::make_unique<Bool>(pid(id), name, def));
    };
    auto percent = [&](const juce::String& id, const juce::String& name, float def) {
        L.add(std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(0.f, 1.f), def,
                                      juce::AudioParameterFloatAttributes().withStringFromValueFunction(pct)));
    };

    boolean(ids::active, "Shaper On", true);
    choice(ids::order, "Order", { "Sieve > Shape", "Shape > Sieve", "Shape Sieved Only" }, 0);
    boolean(ids::pitchSieve, "Pitch Sieve", false);
    integer(ids::lowNote, "Lowest Note", 0, 127, 36, noteName);
    integer(ids::highNote, "Highest Note", 0, 127, 84, noteName);
    boolean(ids::pitchInvert, "Invert Pitch Sieve", false);
    boolean(ids::velSieve, "Velocity Sieve", false);
    integer(ids::lowVel, "Softest Velocity", 1, 127, 1);
    integer(ids::highVel, "Hardest Velocity", 1, 127, 127);
    boolean(ids::velInvert, "Invert Velocity Sieve", false);
    boolean(ids::pitchOn, "Pitch On", true);
    choice(ids::pitchMode, "Pitch Mode", { "Shift", "Fixed" }, 0);
    integer(ids::semitones, "Semitones", -24, 24, 0, signedInt);
    integer(ids::fixedNote, "Fixed Note", 0, 127, 60, noteName);
    boolean(ids::octaveOn, "Octave On", true);
    integer(ids::octave, "Octave", -3, 3, 0, signedInt);
    boolean(ids::velOn, "Velocity On", false);
    choice(ids::velMode, "Velocity Mode", { "Add", "Fixed", "Scale" }, 0);
    integer(ids::velOffset, "Velocity Add", -127, 127, 0, signedInt);
    integer(ids::velFixed, "Fixed Velocity", 1, 127, 100);
    integer(ids::velScale, "Velocity Scale", 1, 800, 100, [](int v, int) { return juce::String(v) + "%"; });
    integer(ids::velFloor, "Velocity Floor", 1, 127, 1);
    integer(ids::velCeiling, "Velocity Ceiling", 1, 127, 127);
    for (int i = 0; i < shaper::kCurvePoints; ++i)
        integer(ids::curve(i), "Curve at " + juce::String(shaper::kCurveX[i]), 1, 127, shaper::kCurveX[i]);
    boolean(ids::lengthOn, "Length On", false);
    choice(ids::lengthMode, "Length Mode", { "At Least", "At Most", "Exactly" }, 2);
    juce::StringArray lengthNames;
    for (auto* n : lengths::names) lengthNames.add(n);
    choice(ids::length, "Length", lengthNames, lengths::kDefault);
    boolean(ids::polyOn, "Voice Limit On", false);
    integer(ids::voices, "Voices", 1, 16, 4);
    choice(ids::priority, "Voice Priority", { "First", "Low", "High", "Last" }, 3);
    boolean(ids::holdOn, "Hold On", false);
    choice(ids::holdMode, "Hold Mode", { "Everything", "Latch", "Chord" }, 2);
    boolean(ids::nudgeOn, "Delay On", false);
    L.add(std::make_unique<Float>(pid(ids::nudgeMs), "Delay", juce::NormalisableRange<float>(0.f, 500.f, 1.f, 0.6f), 20.f,
          juce::AudioParameterFloatAttributes().withStringFromValueFunction(
              [](float v, int) { return juce::String(juce::roundToInt(v)) + " ms"; })));
    integer(ids::outChannel, "Output Channel", 1, 16, 1);
    integer(ids::spillChannel, "Spill Channel", 0, 16, 0, [](int v, int) { return v == 0 ? juce::String("Off") : juce::String(v); });
    boolean(ids::synthOn, "Preview Synth", true);
    percent(ids::synthVol, "Synth Volume", 0.6f);
    choice(ids::synthWave, "Synth Wave", { "Saw", "Square", "Triangle" }, 0);
    percent(ids::synthTone, "Synth Tone", 0.55f);
    percent(ids::synthDecay, "Synth Decay", 0.6f);
    return L;
}

ShaperProcessor::ShaperProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "NoteShaper", createLayout()),
      events(std::make_unique<shaper::EventList>())
{
    programs.count = [] { return factory::size(); };
    programs.name = [] (int i) { return factory::name(i); };
    programs.load = [this] (int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex.load(); };
}

void ShaperProcessor::loadPreset(int i) {
    if (i < 0 || i >= factory::size()) return;
    factory::load(apvts, i);
    presetIndex = i;
}

shaper::Settings ShaperProcessor::buildSettings() const {
    shaper::Settings s;
    auto b = [this](const char* id) { return raw(id) > 0.5f; };
    auto n = [this](const char* id) { return juce::roundToInt(raw(id)); };
    s.order = (shaper::Order) n(ids::order);
    s.pitchSieve = b(ids::pitchSieve);  s.pitchInvert = b(ids::pitchInvert);
    s.lowNote = n(ids::lowNote);        s.highNote = n(ids::highNote);
    s.velSieve = b(ids::velSieve);      s.velInvert = b(ids::velInvert);
    s.lowVel = n(ids::lowVel);          s.highVel = n(ids::highVel);
    s.pitchOn = b(ids::pitchOn);        s.pitchMode = (shaper::PitchMode) n(ids::pitchMode);
    s.semitones = n(ids::semitones);    s.fixedNote = n(ids::fixedNote);
    s.octaveOn = b(ids::octaveOn);      s.octave = n(ids::octave);
    s.velOn = b(ids::velOn);            s.velMode = (shaper::VelMode) n(ids::velMode);
    s.velOffset = n(ids::velOffset);    s.velFixed = n(ids::velFixed);    s.velScale = n(ids::velScale);
    s.velFloor = n(ids::velFloor);      s.velCeiling = n(ids::velCeiling);
    for (int i = 0; i < shaper::kCurvePoints; ++i)
        s.curve[(size_t) i] = juce::roundToInt(apvts.getRawParameterValue(ids::curve(i))->load());
    s.lengthOn = b(ids::lengthOn);      s.lengthMode = (shaper::LengthMode) n(ids::lengthMode);
    s.lengthSamples = lengths::beats[juce::jlimit(0, lengths::kNum - 1, n(ids::length))] * 60.0 / bpm * sampleRate;
    s.polyOn = b(ids::polyOn);          s.voices = n(ids::voices);
    s.priority = (shaper::Priority) n(ids::priority);
    s.holdOn = b(ids::holdOn);          s.holdMode = (shaper::HoldMode) n(ids::holdMode);
    s.nudgeOn = b(ids::nudgeOn);        s.nudgeSamples = raw(ids::nudgeMs) * 0.001 * sampleRate;
    s.channel = juce::jlimit(1, 16, n(ids::outChannel));
    s.spillChannel = juce::jlimit(0, 16, n(ids::spillChannel));
    return s;
}

void ShaperProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr > 0 ? sr : 44100.0;
    synth.prepare(sampleRate);
    engine.reset();
    events->clear();
    passed = {};
    wasPlaying = false;
    wasActive = true;
    seen = 0;
    uiSounding = 0;
}

bool ShaperProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// Writes the engine's events to the MIDI output and plays the main channel on the preview synth.
void ShaperProcessor::emit(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio, int numSamples, bool synthOn) {
    float* L = audio.getNumChannels() > 0 ? audio.getWritePointer(0) : nullptr;
    float* R = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
    int pos = 0;
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.offset);
        if (L != nullptr && off > pos) { synth.render(L + pos, R != nullptr ? R + pos : nullptr, off - pos); pos = off; }
        if (e.on) midi.addEvent(juce::MidiMessage::noteOn(e.channel, e.note, (juce::uint8) e.velocity), off);
        else      midi.addEvent(juce::MidiMessage::noteOff(e.channel, e.note), off);
        if (e.channel == lastChannel) {
            if (e.on && synthOn) synth.noteOn(e.note, e.velocity);
            else if (!e.on) synth.noteOff(e.note);
        }
    }
    if (!synthOn) synth.allNotesOff();
    if (L != nullptr && pos < numSamples) synth.render(L + pos, R != nullptr ? R + pos : nullptr, numSamples - pos);
}

void ShaperProcessor::flush(juce::MidiBuffer& midi, int offset) {
    events->clear();
    engine.releaseAll(offset, *events);
    for (int i = 0; i < events->n; ++i)
        midi.addEvent(juce::MidiMessage::noteOff(events->e[(size_t) i].channel, events->e[(size_t) i].note), offset);
    events->clear();
    synth.allNotesOff();
}

void ShaperProcessor::track(const juce::MidiMessage& m) {
    if (m.isNoteOnOrOff()) passed[(size_t) m.getChannel()][(size_t) m.getNoteNumber()] = m.isNoteOn();
}

void ShaperProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = audio.getNumSamples();
    audio.clear();
    if (numSamples <= 0) return;
    keyboard.processNextMidiBuffer(midi, 0, numSamples, true);

    juce::MidiBuffer input;
    input.swapWith(midi);

    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
        }

    const auto settings = buildSettings();
    const bool active = raw(ids::active) > 0.5f;
    const bool synthOn = raw(ids::synthOn) > 0.5f;
    if (settings.channel != lastChannel) { synth.allNotesOff(); lastChannel = settings.channel; }
    synth.setParams(juce::roundToInt(raw(ids::synthWave)), raw(ids::synthTone), raw(ids::synthDecay), raw(ids::synthVol));
    events->clear();

    if (active != wasActive) {
        if (!active) flush(midi, 0);
        else {
            for (int ch = 1; ch <= 16; ++ch)
                for (int n = 0; n < 128; ++n)
                    if (passed[(size_t) ch][(size_t) n]) midi.addEvent(juce::MidiMessage::noteOff(ch, n), 0);
            passed = {};
            synth.allNotesOff();
        }
        wasActive = active;
    }

    if (!active) {          // pass everything through, and play it on the preview synth
        for (const auto meta : input) {
            const auto m = meta.getMessage();
            track(m);
            if (m.isNoteOn() && synthOn) synth.noteOn(m.getNoteNumber(), m.getVelocity());
            else if (m.isNoteOff()) synth.noteOff(m.getNoteNumber());
            else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allNotesOff();
            midi.addEvent(m, meta.samplePosition);
        }
        clearRequest = false;
        wasPlaying = playing;
        uiSounding = 0;
        emit(midi, audio, numSamples, synthOn);
        return;
    }

    if (clearRequest.exchange(false) || (wasPlaying && !playing && settings.holdOn))
        engine.dropHeld(settings, 0, *events);
    wasPlaying = playing;

    std::array<shaper::InEvent, 512> in {};
    int numIn = 0;
    for (const auto meta : input) {
        auto m = meta.getMessage();
        const int off = juce::jlimit(0, numSamples - 1, meta.samplePosition);
        shaper::InEvent ev { shaper::InEvent::AllOff, off, 0, 0 };
        bool forEngine = false;
        if (m.isNoteOn()) { ev = { shaper::InEvent::NoteOn, off, m.getNoteNumber(), m.getVelocity() }; forEngine = true; }
        else if (m.isNoteOff()) { ev = { shaper::InEvent::NoteOff, off, m.getNoteNumber(), 0 }; forEngine = true; }
        else {
            forEngine = m.isAllNotesOff() || m.isAllSoundOff();
            if (m.getChannel() > 0) m.setChannel(settings.channel);   // bend, wheel, pedal, pressure
            midi.addEvent(m, off);
        }
        if (!forEngine) continue;
        if (numIn < (int) in.size()) in[(size_t) numIn++] = ev;
    }

    engine.process(settings, numSamples, in.data(), numIn, *events);

    const uint32_t total = engine.reportCount();
    if (total - seen > (uint32_t) shaper::Engine::kReports) seen = total - shaper::Engine::kReports;
    for (; seen != total; ++seen) {
        const auto& r = engine.report(seen);
        const uint64_t packed = (uint64_t) r.inNote | ((uint64_t) r.inVel << 8) | ((uint64_t) (r.outNote + 1) << 16)
                              | ((uint64_t) r.outVel << 24) | ((uint64_t) (r.accepted ? 1 : 0) << 32);
        const uint32_t n = uiCount.load();
        uiTrail[(size_t) (n % kTrail)] = packed;
        uiCount = n + 1;
    }
    uiSounding = engine.soundingCount();

    emit(midi, audio, numSamples, synthOn);
}

void ShaperProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    flush(midi, 0);
    uiSounding = 0;
}

juce::AudioProcessorEditor* ShaperProcessor::createEditor() { return new ShaperEditor(*this); }

void ShaperProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = apvts.copyState().createXml()) {
        xml->setAttribute("preset", presetIndex.load());
        copyXmlToBinary(*xml, dest);
    }
}

void ShaperProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    presetIndex = juce::jlimit(0, factory::size() - 1, xml->getIntAttribute("preset", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ShaperProcessor(); }
