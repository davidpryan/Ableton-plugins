#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace gv
{
namespace
{
    constexpr const char* kSnapshotTag[2] = { "SnapshotA", "SnapshotB" };
}

GhostVoiceProcessor::GhostVoiceProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "GhostVoice", createLayout()),
      presets (apvts)
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            raw.emplace_back (rp->getParameterID(), apvts.getRawParameterValue (rp->getParameterID()));

    const auto& ids = morphableParamIDs();
    for (auto& slot : morphValues)
        slot = std::vector<std::atomic<float>> ((size_t) ids.size());

    setLatencySamples (dsp::GhostVoiceEngine::latencySamplesFor (44100.0));
}

float GhostVoiceProcessor::getValue (const char* id) const
{
    for (const auto& e : raw)
        if (e.first == id) return e.second->load();
    jassertfalse;
    return 0.0f;
}

bool GhostVoiceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void GhostVoiceProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    updateEngineParams();
    engine.reset();
    setLatencySamples (engine.getLatencySamples());
}

void GhostVoiceProcessor::updateEngineParams()
{
    dsp::EngineParams p;
    p.mode = (int) getValue (pid::mode);

    // Morph: continuous parameters blend from snapshot A to snapshot B
    const bool morphing = getValue (pid::morphOn) > 0.5f && hasMorph[0].load() && hasMorph[1].load();
    const float m = getValue (pid::morph) * 0.01f;
    const auto& ids = morphableParamIDs();
    auto val = [&] (const char* id) -> float
    {
        if (morphing)
        {
            const int idx = ids.indexOf (id);
            if (idx >= 0)
                return morphValues[0][(size_t) idx].load() + m * (morphValues[1][(size_t) idx].load() - morphValues[0][(size_t) idx].load());
        }
        return getValue (id);
    };

    float pitch = val (pid::pitch);
    if (getValue (pid::pitchSnap) > 0.5f) pitch = std::round (pitch);
    p.pitchSemis = pitch;
    p.formantSemis = val (pid::formant);
    p.link = getValue (pid::link) > 0.5f;
    p.key = (int) getValue (pid::key);
    p.scale = (int) getValue (pid::scale);
    p.retuneMs = val (pid::retune);
    p.glideMs = val (pid::glide);
    p.robotNote = (int) getValue (pid::robotNote);
    p.range = (int) getValue (pid::range);
    p.sensitivity = getValue (pid::sensitivity) * 0.01f;
    p.midiLatch = getValue (pid::midiLatch) > 0.5f;

    p.octDown = val (pid::octDown) * 0.01f;
    p.octUp = val (pid::octUp) * 0.01f;
    p.harm1 = (int) getValue (pid::harm1);
    p.harm2 = (int) getValue (pid::harm2);
    p.harm1Level = val (pid::harm1Level) * 0.01f;
    p.harm2Level = val (pid::harm2Level) * 0.01f;
    p.humanize = val (pid::humanize) * 0.01f;
    p.width = val (pid::width) * 0.01f;

    p.alpha = val (pid::alpha) * 0.01f;
    p.bend = val (pid::bend) * 0.01f;
    p.harmonics = val (pid::harmonics) * 0.01f;
    p.freeze = getValue (pid::freeze) > 0.5f;
    p.freezeBeats = freezeLenBeats ((int) getValue (pid::freezeLen));

    p.drive = val (pid::drive) * 0.01f;
    p.lowCutHz = val (pid::lowCut);
    p.highCutHz = val (pid::highCut);
    p.reverb = val (pid::reverb) * 0.01f;
    p.reverbSize = val (pid::reverbSize) * 0.01f;
    // wave 2: Harmonizer chords override the two harmony intervals
    if (p.mode == (int) Mode::Harmonizer)
    {
        const int chord = (int) getValue (pid::harmChord);
        if (chord > 0)
        {
            int a = 2, b = 4;
            harmChordSteps (chord, a, b);
            if (p.scale == 0)   // Chromatic: steps are semitones, so convert scale steps to semitones
            {
                a = juce::roundToInt ((float) a * 12.0f / 7.0f);
                b = juce::roundToInt ((float) b * 12.0f / 7.0f);
            }
            p.harm1 = a; p.harm2 = b;
        }
    }
    p.harmLeadSnap = getValue (pid::harmLeadSnap) > 0.5f;
    p.harmFormantSemis = val (pid::harmFormant);

    p.hyper = val (pid::hyper) * 0.01f;
    p.hyperCrush = val (pid::hyperCrush) * 0.01f;
    p.hyperShine = val (pid::hyperShine) * 0.01f;
    p.hyperSmash = val (pid::hyperSmash) * 0.01f;
    if (getValue (pid::hyperSnap) > 0.5f) p.retuneMs = 0.0f;   // hard-tune

    p.riserOn = getValue (pid::riser) > 0.5f;
    p.riserBeats = riserLenBeats ((int) getValue (pid::riserLen));
    p.riserDepth = getValue (pid::riserDepth);
    p.riserCurve = getValue (pid::riserCurve) * 0.01f;
    p.riserSwell = getValue (pid::riserSwell) * 0.01f;

    p.mix = val (pid::mix) * 0.01f;
    p.outputDb = val (pid::output);
    engine.setParams (p);
}

void GhostVoiceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    // Mono in -> stereo out: duplicate the input first
    if (numIn == 1 && numOut > 1) buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    for (int ch = std::max (numIn, numOut > 1 && numIn == 1 ? 2 : numIn); ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                engine.setTempo (*bpm);

    float inPeak = 0.0f;
    for (int ch = 0; ch < std::min (numIn, buffer.getNumChannels()); ++ch)
        inPeak = std::max (inPeak, buffer.getMagnitude (ch, 0, numSamples));

    updateEngineParams();

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // Sample-accurate MIDI: render up to each event, then apply it
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, numSamples, meta.samplePosition);
        if (at > pos)
        {
            engine.process (L + pos, R ? R + pos : nullptr, at - pos);
            pos = at;
        }
        const auto msg = meta.getMessage();
        if (msg.isNoteOn()) engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
        else if (msg.isPitchWheel()) engine.pitchBend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
    }
    if (pos < numSamples) engine.process (L + pos, R ? R + pos : nullptr, numSamples - pos);

    float outPeak = 0.0f;
    for (int ch = 0; ch < numOut; ++ch)
        outPeak = std::max (outPeak, buffer.getMagnitude (ch, 0, numSamples));

    const auto t = engine.getTelemetry();
    telemetry.inputPeak.store (inPeak);
    telemetry.outputPeak.store (outPeak);
    telemetry.detectedHz.store (t.voiced ? t.detectedHz : 0.0f);
    telemetry.targetHz.store (t.voiced ? t.targetHz : 0.0f);
    telemetry.voiced.store (t.voiced);
    telemetry.midiNote.store (t.midiNote);
    telemetry.frozen.store (t.frozen);
    telemetry.riserPhase.store (t.riserPhase);
}

juce::AudioProcessorEditor* GhostVoiceProcessor::createEditor() { return new GhostVoiceEditor (*this); }

// ---------------------------------------------------------------- programs = factory presets
int GhostVoiceProcessor::getNumPrograms() { return std::max (1, presets.getNumFactoryPresets()); }
int GhostVoiceProcessor::getCurrentProgram() { return std::max (0, presets.getCurrentFactoryIndex()); }
void GhostVoiceProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, presets.getNumFactoryPresets())) presets.loadFactoryPreset (index);
}
const juce::String GhostVoiceProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, presets.getNumFactoryPresets()) ? presets.getFactoryName (index) : juce::String ("Init");
}

// ---------------------------------------------------------------- A/B snapshots
void GhostVoiceProcessor::storeSnapshot (int slot)
{
    if (! juce::isPositiveAndBelow (slot, 2)) return;
    juce::ValueTree t (kSnapshotTag[slot]);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            t.setProperty (rp->getParameterID(), rp->convertFrom0to1 (rp->getValue()), nullptr);
    snapshots[(size_t) slot] = t;
    refreshMorphValues (slot);
    activeSlot = slot;
}

void GhostVoiceProcessor::recallSnapshot (int slot)
{
    if (! hasSnapshot (slot)) return;
    const auto& t = snapshots[(size_t) slot];
    undoManager.beginNewTransaction ("Recall " + juce::String (slot == 0 ? "A" : "B"));
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (id == pid::morph || id == pid::morphOn || id == pid::freeze || id == pid::riser || ! t.hasProperty (id)) continue;
            const float v = rp->convertTo0to1 ((float) t.getProperty (id));
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (v);
            rp->endChangeGesture();
        }
    activeSlot = slot;
}

bool GhostVoiceProcessor::hasSnapshot (int slot) const
{
    return juce::isPositiveAndBelow (slot, 2) && snapshots[(size_t) slot].isValid();
}

void GhostVoiceProcessor::refreshMorphValues (int slot)
{
    const auto& ids = morphableParamIDs();
    const auto& t = snapshots[(size_t) slot];
    for (int i = 0; i < ids.size(); ++i)
    {
        float v = getValue (ids[i].toRawUTF8());
        if (t.isValid() && t.hasProperty (ids[i])) v = (float) t.getProperty (ids[i]);
        morphValues[(size_t) slot][(size_t) i].store (v);
    }
    hasMorph[(size_t) slot].store (t.isValid());
}

// ---------------------------------------------------------------- state
void GhostVoiceProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    presets.writeToState (state);
    for (int s = 0; s < 2; ++s)
    {
        auto old = state.getChildWithName (kSnapshotTag[s]);
        if (old.isValid()) state.removeChild (old, nullptr);
        if (snapshots[(size_t) s].isValid()) state.appendChild (snapshots[(size_t) s].createCopy(), nullptr);
    }
    state.setProperty ("activeSlot", activeSlot, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void GhostVoiceProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    for (int s = 0; s < 2; ++s)
    {
        auto snap = state.getChildWithName (kSnapshotTag[s]);
        snapshots[(size_t) s] = snap.isValid() ? snap.createCopy() : juce::ValueTree();
        if (snap.isValid()) state.removeChild (snap, nullptr);
    }
    activeSlot = (int) state.getProperty ("activeSlot", 0);
    apvts.replaceState (state);

    // APVTS skips parameters whose denormalised value looks unchanged, which can leave a
    // bool/choice parameter holding an un-snapped normalised value. Push every value explicitly.
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto child = state.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid() && child.hasProperty ("value"))
            {
                const float norm = rp->convertTo0to1 ((float) child.getProperty ("value"));
                if (std::abs (rp->getValue() - norm) > 1.0e-6f) rp->setValueNotifyingHost (norm);
            }
        }

    presets.readFromState (apvts.state);
    for (int s = 0; s < 2; ++s) refreshMorphValues (s);
}
} // namespace gv

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new gv::GhostVoiceProcessor(); }
