#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace vm;

VoxMachineProcessor::VoxMachineProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Voice", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Carrier (sidechain)", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "VoxMachine", createLayout())
{
    const auto& t = paramTable();
    for (size_t i = 0; i < NumParams; ++i) raw[i] = apvts.getRawParameterValue (t[i].id);
    applyFactoryPreset (0);
}

juce::AudioProcessorValueTreeState::ParameterLayout VoxMachineProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& p : paramTable())
    {
        const juce::ParameterID id { p.id, 1 };
        switch (p.type)
        {
            case PType::Float:
            {
                juce::NormalisableRange<float> range (p.min, p.max);
                if (p.skewCentre > p.min && p.skewCentre < p.max) range.setSkewForCentre (p.skewCentre);
                const juce::String unit (p.unit);
                const float span = p.max - p.min;
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    id, p.name, range, p.def,
                    juce::AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (
                        [unit, span, isVowel = juce::String (p.id) == "vowel"] (float v, int) {
                            if (isVowel)
                            {
                                static const char* letters[] = { "A", "E", "I", "O", "U" };
                                const int i0 = juce::jlimit (0, 4, (int) std::floor (v + 0.001f));
                                const float t = v - (float) i0;
                                if (t < 0.05f || i0 == 4) return juce::String (letters[i0]);
                                if (t > 0.95f) return juce::String (letters[i0 + 1]);
                                return juce::String (letters[i0]) + ">" + letters[i0 + 1] + " " + juce::String (juce::roundToInt (t * 100)) + "%";
                            }
                            if (unit.isEmpty() && span <= 1.0f) return juce::String (juce::roundToInt (v * 100.0f)) + "%";
                            if (unit == "st" || unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " " + unit;
                            if (std::fabs (v) >= 100.0f) return juce::String (juce::roundToInt (v)) + " " + unit;
                            return juce::String (v, 1) + (unit.isEmpty() ? "" : " " + unit);
                        })));
                break;
            }
            case PType::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (id, p.name, (int) p.min, (int) p.max, (int) p.def));
                break;
            case PType::Choice:
            {
                juce::StringArray names;
                for (int c = 0; c < p.numChoices; ++c) names.add (p.choices[c]);
                layout.add (std::make_unique<juce::AudioParameterChoice> (id, p.name, names, (int) p.def));
                break;
            }
            case PType::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (id, p.name, p.def > 0.5f));
                break;
        }
    }
    return layout;
}

bool VoxMachineProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void VoxMachineProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    scratch.setSize (4, juce::jmax (64, samplesPerBlock), false, true, false);
    lastParams = readParams();
    engine.setParams (lastParams);
    paramsValid = true;
    engine.reset();
    setLatencySamples (0);
}

ParamValues VoxMachineProcessor::readParams() const
{
    ParamValues v {};
    for (size_t i = 0; i < NumParams; ++i) v[i] = raw[i]->load();
    return v;
}

void VoxMachineProcessor::previewNote (int note, bool on)
{
    const auto scope = previewFifo.write (1);
    if (scope.blockSize1 > 0) previewQueue[(size_t) scope.startIndex1] = note | (on ? 0x100 : 0);
    else if (scope.blockSize2 > 0) previewQueue[(size_t) scope.startIndex2] = note | (on ? 0x100 : 0);
}

void VoxMachineProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0) return;

    const auto p = readParams();
    if (! paramsValid || p != lastParams)
    {
        engine.setParams (p);
        lastParams = p;
        paramsValid = true;
    }

    {
        const auto scope = previewFifo.read (previewFifo.getNumReady());
        auto handle = [this] (int start, int size) {
            for (int i = 0; i < size; ++i)
            {
                const int ev = previewQueue[(size_t) (start + i)];
                if (ev & 0x100) engine.noteOn (ev & 0x7f, 0.8f);
                else engine.noteOff (ev & 0x7f);
            }
        };
        handle (scope.startIndex1, scope.blockSize1);
        handle (scope.startIndex2, scope.blockSize2);
    }

    if (scratch.getNumSamples() < n) scratch.setSize (4, n, false, true, true); // hosts may exceed the prepared size

    auto mainIn = getBusBuffer (buffer, true, 0);
    const int inCh = mainIn.getNumChannels();
    float* inL = scratch.getWritePointer (0);
    float* inR = scratch.getWritePointer (1);
    if (inCh > 0)
    {
        juce::FloatVectorOperations::copy (inL, mainIn.getReadPointer (0), n);
        juce::FloatVectorOperations::copy (inR, mainIn.getReadPointer (inCh > 1 ? 1 : 0), n);
    }
    else
    {
        juce::FloatVectorOperations::clear (inL, n);
        juce::FloatVectorOperations::clear (inR, n);
    }

    const float* scL = nullptr;
    const float* scR = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            juce::FloatVectorOperations::copy (scratch.getWritePointer (2), sc.getReadPointer (0), n);
            juce::FloatVectorOperations::copy (scratch.getWritePointer (3), sc.getReadPointer (sc.getNumChannels() > 1 ? 1 : 0), n);
            scL = scratch.getReadPointer (2);
            scR = scratch.getReadPointer (3);
        }
    }

    auto mainOut = getBusBuffer (buffer, false, 0);
    const int outCh = mainOut.getNumChannels();
    for (int ch = outCh; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
    if (outCh == 0) return;
    float* outL = mainOut.getWritePointer (0);
    float* outR = outCh > 1 ? mainOut.getWritePointer (1) : nullptr;

    int pos = 0;
    auto run = [&] (int upTo) {
        if (upTo <= pos) return;
        float* rDst = outR != nullptr ? outR + pos : nullptr;
        if (rDst != nullptr)
            engine.process (inL + pos, inR + pos, scL ? scL + pos : nullptr, scR ? scR + pos : nullptr, outL + pos, rDst, upTo - pos);
        else
        {
            // mono out: let the engine write R into the voice-right scratch after reading it
            engine.process (inL + pos, inR + pos, scL ? scL + pos : nullptr, scR ? scR + pos : nullptr, outL + pos, inR + pos, upTo - pos);
            for (int i = pos; i < upTo; ++i) outL[i] = 0.5f * (outL[i] + inR[i]);
        }
        pos = upTo;
    };

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        run (juce::jlimit (0, n, meta.samplePosition));
        if (msg.isNoteOn()) engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber());
        else if (msg.isPitchWheel()) engine.setPitchBend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
    }
    run (n);
    midi.clear();
}

const juce::String VoxMachineProcessor::getProgramName (int index)
{
    const auto& ps = factoryPresets();
    if (index < 0 || index >= (int) ps.size()) return {};
    return juce::String (ps[(size_t) index].name);
}

void VoxMachineProcessor::applyFactoryPreset (int index)
{
    const auto& ps = factoryPresets();
    if (index < 0 || index >= (int) ps.size()) return;
    currentPreset = index;
    const auto& t = paramTable();
    for (size_t i = 0; i < NumParams; ++i)
        if (auto* prm = apvts.getParameter (t[i].id))
        {
            const float norm = prm->convertTo0to1 (ps[(size_t) index].values[i]);
            if (std::fabs (prm->getValue() - norm) > 1.0e-6f)
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (norm);
                prm->endChangeGesture();
            }
        }
}

void VoxMachineProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void VoxMachineProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("preset", 0));
            apvts.replaceState (tree);
            // A stepped parameter keeps whatever raw value the host last set (e.g. 0.6 on a bool).
            // If the saved state snaps to the same step, replaceState skips it: re-send it so the
            // host's copy matches the restored state.
            for (const auto& info : paramTable())
                if (info.type != PType::Float)
                    if (auto* prm = apvts.getParameter (info.id))
                        prm->setValueNotifyingHost (prm->convertTo0to1 (apvts.getRawParameterValue (info.id)->load()));
        }
}

juce::AudioProcessorEditor* VoxMachineProcessor::createEditor()
{
    return new VoxMachineEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxMachineProcessor();
}
