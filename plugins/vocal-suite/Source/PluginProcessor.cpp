#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace vs
{
VocalSuiteProcessor::VocalSuiteProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "VocalSuite", createLayout()),
      presets (apvts)
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            raw.emplace_back (rp->getParameterID(), apvts.getRawParameterValue (rp->getParameterID()));

    setLatencySamples (dsp::SuiteEngine::latencySamplesFor (44100.0));
}

float VocalSuiteProcessor::getValue (const char* id) const
{
    for (const auto& e : raw)
        if (e.first == id) return e.second->load();
    jassertfalse;
    return 0.0f;
}

bool VocalSuiteProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

dsp::SuiteParams VocalSuiteProcessor::readParams() const
{
    dsp::SuiteParams p;
    p.tuneOn = getValue (pid::tuneOn) > 0.5f;
    p.tuneMode = (int) getValue (pid::tuneMode);
    p.key = (int) getValue (pid::key);
    p.scale = (int) getValue (pid::scale);
    p.retuneMs = getValue (pid::retune);
    p.tuneAmount = getValue (pid::tuneAmount) * 0.01f;
    p.flexCents = getValue (pid::flex);
    p.formantSemis = getValue (pid::formant);
    p.range = (int) getValue (pid::range);
    p.sensitivity = getValue (pid::sensitivity) * 0.01f;
    p.midiLatch = getValue (pid::midiLatch) > 0.5f;

    p.harm1 = juce::roundToInt (getValue (pid::harm1));
    p.harm2 = juce::roundToInt (getValue (pid::harm2));
    p.harm1Level = getValue (pid::harm1Level) * 0.01f;
    p.harm2Level = getValue (pid::harm2Level) * 0.01f;
    p.humanize = getValue (pid::humanize) * 0.01f;
    p.width = getValue (pid::width) * 0.01f;
    p.dbl = getValue (pid::dbl) * 0.01f;
    p.dblSpread = getValue (pid::dblSpread) * 0.01f;
    p.dblDrift = getValue (pid::dblDrift) * 0.01f;

    p.inputDb = getValue (pid::input);
    p.lowCutHz = getValue (pid::lowCut);
    p.comp = getValue (pid::comp) * 0.01f;
    p.limitMode = getValue (pid::limitMode) > 0.5f;
    p.compGainDb = getValue (pid::compGain);
    p.deess = getValue (pid::deess) * 0.01f;
    p.essHz = getValue (pid::essFreq);
    p.warmth = getValue (pid::warmth) * 0.01f;
    p.mud = getValue (pid::mud) * 0.01f;
    p.presence = getValue (pid::presence) * 0.01f;
    p.air = getValue (pid::air) * 0.01f;

    p.delayMix = getValue (pid::delayMix) * 0.01f;
    p.delayBeats = delayBeats ((int) getValue (pid::delayTime));
    p.delayFeedback = getValue (pid::delayFb) * 0.01f;
    p.plate = getValue (pid::plate) * 0.01f;
    p.decay = getValue (pid::decay) * 0.01f;
    p.preDelayMs = getValue (pid::preDelay);
    p.duck = getValue (pid::duck) * 0.01f;

    p.riderOn = getValue (pid::riderOn) > 0.5f;
    p.riderTargetDb = getValue (pid::riderTarget);
    p.riderRangeDb = getValue (pid::riderRange);
    p.riderSpeed = getValue (pid::riderSpeed) * 0.01f;
    p.riderGateDb = getValue (pid::riderGate);

    p.harmSource = (int) getValue (pid::harmSource);
    p.harmVoicing = (int) getValue (pid::harmVoicing);
    p.harm3Level = getValue (pid::harm3Level) * 0.01f;
    p.harm4Level = getValue (pid::harm4Level) * 0.01f;

    p.adlib = getValue (pid::adlib) * 0.01f;
    p.adlibStyle = (int) getValue (pid::adlibStyle);
    p.adlibTone = getValue (pid::adlibTone) * 0.01f;
    p.adlibGrit = getValue (pid::adlibGrit) * 0.01f;
    p.adlibBeats = delayBeats ((int) getValue (pid::adlibThrow));
    p.adlibFeedback = getValue (pid::adlibFb) * 0.01f;
    p.adlibWidth = getValue (pid::adlibWidth) * 0.01f;
    p.adlibDuck = getValue (pid::adlibDuck) * 0.01f;
    p.sheen = getValue (pid::sheen) * 0.01f;
    p.sheenHz = getValue (pid::sheenFreq);
    p.sheenShimmer = getValue (pid::sheenShimmer) * 0.01f;

    p.mix = getValue (pid::mix) * 0.01f;
    p.outputDb = getValue (pid::output);
    return p;
}

void VocalSuiteProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    engine.setParams (readParams());
    setLatencySamples (engine.getLatencySamples());
}

void VocalSuiteProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    // Mono in, stereo out: duplicate the input so the stereo effects have something to spread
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

    engine.setParams (readParams());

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
    telemetry.compGrDb.store (t.compGrDb);
    telemetry.essGrDb.store (t.essGrDb);
    telemetry.riderDb.store (t.riderDb);
    telemetry.chordMask.store (t.chordMask);
}

juce::AudioProcessorEditor* VocalSuiteProcessor::createEditor() { return new VocalSuiteEditor (*this); }

// ---------------------------------------------------------------- programs = factory presets
int VocalSuiteProcessor::getNumPrograms() { return std::max (1, presets.getNumFactoryPresets()); }
int VocalSuiteProcessor::getCurrentProgram() { return std::max (0, presets.getCurrentFactoryIndex()); }
void VocalSuiteProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, presets.getNumFactoryPresets())) presets.loadFactoryPreset (index);
}
const juce::String VocalSuiteProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, presets.getNumFactoryPresets()) ? presets.getFactoryName (index) : juce::String ("Init");
}

// ---------------------------------------------------------------- state
void VocalSuiteProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    presets.writeToState (state);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void VocalSuiteProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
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
}
} // namespace vs

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new vs::VocalSuiteProcessor(); }
