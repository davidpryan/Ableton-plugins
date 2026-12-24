#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
// Order matches settingsRaw in buildSettings().
const char* const settingIds[] = { ids::on, ids::key, ids::scale, ids::correct, ids::chords, ids::notes,
                                   ids::inversion, ids::voicing, ids::octUp, ids::octDown, ids::colour,
                                   ids::alter, ids::sus, ids::reach, ids::added, ids::keySwitches,
                                   ids::channel, ids::synthOn };
}

juce::AudioProcessorValueTreeState::ParameterLayout KeyProcessor::createLayout() {
    using Float = juce::AudioParameterFloat;
    using Int = juce::AudioParameterInt;
    using Bool = juce::AudioParameterBool;
    using Choice = juce::AudioParameterChoice;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto choice = [&](const juce::String& id, const juce::String& name, juce::StringArray items, int def) {
        L.add(std::make_unique<Choice>(pid(id), name, items, def));
    };
    auto boolean = [&](const juce::String& id, const juce::String& name, bool def) {
        L.add(std::make_unique<Bool>(pid(id), name, def));
    };
    auto percent = [&](const juce::String& id, const juce::String& name, float lo, float def) {
        L.add(std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, 1.f), def,
                                      juce::AudioParameterFloatAttributes().withStringFromValueFunction(pct)));
    };
    juce::StringArray scales;
    for (const auto& s : kk::kScales) scales.add(s.name);
    scales.add("Custom");

    boolean(ids::on, "Key Keeper On", true);
    choice(ids::key, "Key", { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 0);
    choice(ids::scale, "Scale", scales, 0);
    for (int i = 0; i < 12; ++i)
        boolean(ids::custom(i), "Custom Scale Note " + juce::String(i + 1), (kk::kScales[0].mask >> i) & 1);
    choice(ids::correct, "Wrong Notes", { "Nearest", "Up", "Down", "Block" }, 0);
    boolean(ids::chords, "Chords", false);
    L.add(std::make_unique<Int>(pid(ids::notes), "Chord Notes", 1, 6, 3));
    L.add(std::make_unique<Int>(pid(ids::inversion), "Inversion", 0, 5, 0));
    choice(ids::voicing, "Voicing", { "Close", "Open", "Drop 2", "Wide" }, 0);
    boolean(ids::octUp, "Add Octave Up", false);
    boolean(ids::octDown, "Add Octave Down", false);
    boolean(ids::colour, "Add Colour", false);
    boolean(ids::alter, "Alter (hold)", false);
    boolean(ids::sus, "Sus (hold)", false);
    boolean(ids::reach, "Extra Note (hold)", false);
    percent(ids::added, "Added Note Level", 0.2f, 0.85f);
    boolean(ids::keySwitches, "Key Switches", false);
    L.add(std::make_unique<Int>(pid(ids::channel), "Output Channel", 0, 16, 0,
          juce::AudioParameterIntAttributes().withStringFromValueFunction(
              [](int v, int) { return v == 0 ? juce::String("As played") : juce::String(v); })));
    boolean(ids::synthOn, "Preview Synth", true);
    percent(ids::synthVol, "Synth Volume", 0.f, 0.6f);
    percent(ids::tone, "Synth Tone", 0.f, 0.5f);
    percent(ids::release, "Synth Release", 0.f, 0.3f);
    return L;
}

KeyProcessor::KeyProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "KeyKeeper", createLayout()),
      router(std::make_unique<kk::Router>()),
      events(std::make_unique<kk::OutList>())
{
    for (int i = 0; i < 12; ++i) customRaw[(size_t) i] = apvts.getRawParameterValue(ids::custom(i));
    for (size_t i = 0; i < settingsRaw.size(); ++i) settingsRaw[i] = apvts.getRawParameterValue(settingIds[i]);
    programs.count = [] { return factory::size(); };
    programs.name = [] (int i) { return factory::name(i); };
    programs.load = [this] (int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex.load(); };
}

void KeyProcessor::loadPreset(int i) {
    if (i < 0 || i >= factory::size()) return;
    factory::load(apvts, i);
    presetIndex = i;
}

void KeyProcessor::setParam(const juce::String& id, float value) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(value));
        p->endChangeGesture();
    }
}

void KeyProcessor::toggleScaleNote(int step) {
    auto s = buildSettings();
    const uint16_t mask = (uint16_t) (kk::scaleMask(s) ^ (1u << step));
    if (mask == 0) return;                                   // a scale keeps at least one note
    for (int i = 0; i < 12; ++i) setParam(ids::custom(i), (float) ((mask >> i) & 1));
    setParam(ids::scale, (float) kk::kCustom);
}

void KeyProcessor::learnHeldNotes() {
    const int key = juce::roundToInt(raw(ids::key));
    uint16_t mask = 0;
    for (int n = 0; n < 128; ++n)
        if ((uiIn[(size_t) (n / 64)].load() >> (n % 64)) & 1) mask |= (uint16_t) (1u << ((n - key + 120) % 12));
    if (mask == 0) return;
    for (int i = 0; i < 12; ++i) setParam(ids::custom(i), (float) ((mask >> i) & 1));
    setParam(ids::scale, (float) kk::kCustom);
}

kk::Settings KeyProcessor::buildSettings() const {
    // No string lookups here: this runs on the audio thread.
    auto f = [this](int i) { return settingsRaw[(size_t) i]->load(); };
    auto n = [&f](int i) { return juce::roundToInt(f(i)); };
    kk::Settings s;
    s.on = f(0) > 0.5f;
    s.key = n(1);
    s.scale = n(2);
    s.custom = 0;
    for (int i = 0; i < 12; ++i) if (customRaw[(size_t) i]->load() > 0.5f) s.custom |= (uint16_t) (1u << i);
    s.correct = (kk::Correct) juce::jlimit(0, 3, n(3));
    s.chords = f(4) > 0.5f;
    s.notes = n(5);
    s.inversion = n(6);
    s.voicing = (kk::Voicing) juce::jlimit(0, 3, n(7));
    s.octUp = f(8) > 0.5f;
    s.octDown = f(9) > 0.5f;
    s.colour = f(10) > 0.5f;
    s.alter = f(11) > 0.5f;
    s.sus = f(12) > 0.5f;
    s.reach = f(13) > 0.5f;
    s.addedLevel = f(14);
    s.keySwitches = f(15) > 0.5f;
    s.outChannel = n(16);
    return s;
}

void KeyProcessor::prepareToPlay(double sr, int) {
    synth.prepare(sr);
    router->reset();
    events->clear();
    const auto s = buildSettings();
    wasOn = s.on; wasAlter = s.alter; wasSus = s.sus; wasReach = s.reach;
    publish(s);
}

bool KeyProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// Sends the engine's events to the MIDI output and the preview synth.
void KeyProcessor::emit(juce::MidiBuffer& midi, bool synthOn) {
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        midi.addEvent(e.on ? juce::MidiMessage::noteOn(e.channel, e.note, (juce::uint8) e.velocity)
                           : juce::MidiMessage::noteOff(e.channel, e.note), e.offset);
        if (!e.on) synth.noteOff(e.note);
        else if (synthOn) synth.noteOn(e.note, e.velocity);
    }
    events->clear();
}

void KeyProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = audio.getNumSamples();
    audio.clear();
    if (numSamples <= 0) return;
    keyboard.processNextMidiBuffer(midi, 0, numSamples, true);

    juce::MidiBuffer input;
    input.swapWith(midi);

    const auto s = buildSettings();
    const bool synthOn = settingsRaw[17]->load() > 0.5f;
    float* left = audio.getNumChannels() > 0 ? audio.getWritePointer(0) : nullptr;
    float* right = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
    const float volume = raw(ids::synthVol), tone = raw(ids::tone), release = raw(ids::release);
    int rendered = 0;
    auto renderTo = [&](int end) {
        if (left != nullptr && end > rendered) {
            synth.render(left + rendered, right != nullptr ? right + rendered : nullptr, end - rendered, volume, tone, release);
            rendered = end;
        }
    };

    // Momentary buttons and the on switch re-voice the keys already held.
    events->clear();
    if (s.on != wasOn || s.alter != wasAlter || s.sus != wasSus || s.reach != wasReach)
        router->revoice(s, 0, *events);
    wasOn = s.on; wasAlter = s.alter; wasSus = s.sus; wasReach = s.reach;
    if (!synthOn) synth.allOff();
    emit(midi, synthOn);

    for (const auto meta : input) {
        auto m = meta.getMessage();
        const int off = juce::jlimit(0, numSamples - 1, meta.samplePosition);
        renderTo(off);
        if (m.isNoteOn()) router->noteOn(s, off, m.getChannel(), m.getNoteNumber(), m.getVelocity(), *events);
        else if (m.isNoteOff()) router->noteOff(s, off, m.getChannel(), m.getNoteNumber(), *events);
        else if (m.isAftertouch()) {              // poly pressure follows every note of the chord
            std::array<int, kk::kMaxChord> notes {};
            int channel = 1;
            const int n = router->outputsFor(m.getChannel(), m.getNoteNumber(), s, notes, channel);
            for (int i = 0; i < n; ++i)
                midi.addEvent(juce::MidiMessage::aftertouchChange(channel, notes[(size_t) i], m.getAfterTouchValue()), off);
        } else {
            if (m.isAllNotesOff() || m.isAllSoundOff()) {
                router->releaseAll(off, *events);
                emit(midi, synthOn);
                synth.allOff();
            }
            if (s.outChannel > 0 && m.getChannel() > 0) m.setChannel(s.outChannel);
            midi.addEvent(m, off);
        }
        emit(midi, synthOn);
    }
    renderTo(numSamples);
    publish(s);
}

void KeyProcessor::publish(const kk::Settings& s) {
    std::array<uint64_t, 2> in {}, out {};
    router->heldInput(in);
    router->heldOutput(out);
    for (size_t i = 0; i < 2; ++i) { uiIn[i] = in[i]; uiOut[i] = out[i]; }
    const auto e = router->effective(s);
    uiAlter = e.alter; uiSus = e.sus; uiReach = e.reach;
}

void KeyProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    events->clear();
    router->releaseAll(0, *events);          // close our notes; the incoming MIDI passes untouched
    emit(midi, false);
    router->reset();
    synth.allOff();
    publish(buildSettings());
}

juce::AudioProcessorEditor* KeyProcessor::createEditor() { return new KeyEditor(*this); }

void KeyProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = apvts.copyState();
    if (auto xml = state.createXml()) {
        xml->setAttribute("preset", presetIndex.load());
        copyXmlToBinary(*xml, dest);
    }
}

void KeyProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    presetIndex = juce::jlimit(0, factory::size() - 1, xml->getIntAttribute("preset", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    for (auto* id : { ids::alter, ids::sus, ids::reach }) setParam(id, 0.f);   // never reopen with a button stuck
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KeyProcessor(); }
