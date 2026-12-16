#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace fr;

juce::AudioProcessorValueTreeState::ParameterLayout FieldRecorderProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < kNumParams; ++i)
    {
        const ParamDef& d = paramTable()[i];
        const juce::ParameterID pid (d.id, 1);
        const juce::String unit (d.unit);
        if (d.kind == 1)
        {
            l.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.defV));
        }
        else if (d.kind == 2)
        {
            l.add (std::make_unique<juce::AudioParameterInt> (pid, d.name, (int) d.minV, (int) d.maxV, (int) d.defV));
        }
        else
        {
            juce::NormalisableRange<float> range (d.minV, d.maxV, 0.f, d.skew);
            auto attrs = juce::AudioParameterFloatAttributes();
            if (unit == "%")
                attrs = attrs.withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; })
                             .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 100.f; });
            else if (unit == "Hz")
                attrs = attrs.withStringFromValueFunction ([] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; });
            else if (unit == "dB")
                attrs = attrs.withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; });
            l.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, range, d.defV, attrs));
        }
    }
    return l;
}

FieldRecorderProcessor::FieldRecorderProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int i = 0; i < kNumParams; ++i) raw[i] = apvts.getRawParameterValue (paramTable()[i].id);
}

bool FieldRecorderProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void FieldRecorderProcessor::prepareToPlay (double rate, int maxBlock)
{
    sampleRate = rate;
    for (int i = 0; i < kNumParams; ++i) values[i] = raw[i]->load();
    engine.prepare (rate);
    engine.setParams (values);
    engine.reset ((uint32_t) values[p_seed]);
    scratch.setSize (2, juce::jmax (maxBlock, 16384));
}

void FieldRecorderProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    midi.clear();   // MIDI is accepted so Live shows the plug-in on instrument tracks, but the bed always plays
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n == 0 || nch == 0) return;

    for (int i = 0; i < kNumParams; ++i) values[i] = raw[i]->load();
    engine.setParams (values);

    if (scratch.getNumSamples() < n) scratch.setSize (2, n, false, false, true);
    float* l = scratch.getWritePointer (0);
    float* r = scratch.getWritePointer (1);
    engine.process (l, r, n);

    bool bad = false;
    for (int i = 0; i < n; ++i) if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) { bad = true; break; }
    if (bad)
    {   // safety net: never emit NaN/Inf; rebuild all engine state
        buf.clear();
        engine.prepare (sampleRate);
        engine.setParams (values);
        return;
    }
    if (nch >= 2)
    {
        buf.copyFrom (0, 0, l, n); buf.copyFrom (1, 0, r, n);
        for (int c = 2; c < nch; ++c) buf.clear (c, 0, n);
    }
    else
    {
        float* d = buf.getWritePointer (0);
        for (int i = 0; i < n; ++i) d[i] = 0.5f * (l[i] + r[i]);
    }
}

// ---- presets & state ----
int FieldRecorderProcessor::getNumPrograms() { return (int) getFactoryPresets().size(); }
const juce::String FieldRecorderProcessor::getProgramName (int i)
{
    auto& all = getFactoryPresets();
    return all[(size_t) juce::jlimit (0, (int) all.size() - 1, i)].name;
}
void FieldRecorderProcessor::setCurrentProgram (int i) { applyFactory (i); }

void FieldRecorderProcessor::applyFactory (int i)
{
    auto& all = getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    float v[kNumParams];
    applyPresetSpec (all[(size_t) i].spec, v);
    for (int k = 0; k < kNumParams; ++k)
        if (auto* q = apvts.getParameter (paramTable()[k].id)) q->setValueNotifyingHost (q->convertTo0to1 (v[k]));
    currentPreset = i; currentPresetName = all[(size_t) i].name;
}

juce::File FieldRecorderProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Field Recorder").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
juce::StringArray FieldRecorderProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.frpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}
bool FieldRecorderProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".frpreset")); }
    return false;
}
bool FieldRecorderProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".frpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    currentPresetName = name;
    return true;
}

void FieldRecorderProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void FieldRecorderProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* FieldRecorderProcessor::createEditor() { return new FieldRecorderEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FieldRecorderProcessor(); }
