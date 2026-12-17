#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::String hzText (float v)
{
    return v >= 1000.f ? juce::String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
}
static juce::String msText (float v)
{
    if (v >= 1000.f) return juce::String (v / 1000.f, 2) + " s";
    if (v < 1.f) return juce::String (juce::roundToInt (v * 1000.f)) + " us";
    return juce::String (v, v < 10.f ? 1 : 0) + " ms";
}

static juce::String valueText (const cs::ParamSpec& s, float v)
{
    const juce::String id (s.id), unit (s.label);
    if (id == "hpf" && cs::hpfOff (v)) return "Off";
    if (id == "lpf" && cs::lpfOff (v)) return "Off";
    if ((id == "gatekey" || id == "compschp") && v <= 21.f) return "Off";
    if (unit == "Hz") return hzText (v);
    if (unit == "ms") return msText (v);
    if (unit == "%") return juce::String (juce::roundToInt (v * 100.f)) + " %";
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == ":1") return juce::String (v, v < 10.f ? 1 : 0) + ":1";
    return juce::String (v, s.max <= 3.f ? 2 : 1);
}

juce::AudioProcessorValueTreeState::ParameterLayout ConsoleStripProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& s : cs::paramSpecs())
    {
        const juce::ParameterID pid (s.id, 1);
        switch (s.kind)
        {
            case cs::Kind::Bool:
                l.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
                break;
            case cs::Kind::Choice:
                l.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.def));
                break;
            case cs::Kind::Float:
            {
                juce::NormalisableRange<float> r (s.min, s.max);
                if (s.centre > 0.f) r.setSkewForCentre (s.centre);
                const cs::ParamSpec spec = s;
                auto attr = juce::AudioParameterFloatAttributes()
                                .withLabel (s.label)
                                .withStringFromValueFunction ([spec] (float v, int) { return valueText (spec, v); });
                l.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, r, s.def, attr));
                break;
            }
        }
    }
    return l;
}

ConsoleStripProcessor::ConsoleStripProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    const auto& s = cs::paramSpecs();
    for (int k = 0; k < cs::NumParams; ++k) ptr[(size_t) k] = apvts.getRawParameterValue (s[(size_t) k].id);
}

bool ConsoleStripProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono()) return false;
    return l.getMainInputChannelSet() == o;
}

cs::Params ConsoleStripProcessor::readParams() const
{
    float v[cs::NumParams];
    for (int k = 0; k < cs::NumParams; ++k) v[k] = ptr[(size_t) k]->load();
    return cs::paramsFromValues (v);
}

void ConsoleStripProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    strip.prepare (rate);
}

void ConsoleStripProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    midi.clear();
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n < 1 || nch < 1) return;
    for (int c = getTotalNumInputChannels(); c < nch; ++c) buf.clear (c, 0, n);

    const auto p = readParams();
    float* l = buf.getWritePointer (0);
    float* r = nch > 1 ? buf.getWritePointer (1) : nullptr;
    strip.process (l, r, n, p);

    bool ok = true;
    for (int c = 0; c < juce::jmin (2, nch) && ok; ++c)
    {
        const float* d = buf.getReadPointer (c);
        for (int i = 0; i < n; ++i) if (! std::isfinite (d[i])) { ok = false; break; }
    }
    if (! ok)
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        strip.prepare (sr);
    }
    const auto& m = strip.meters;
    inLevel.store (m.inPeak); outLevel.store (ok ? m.outPeak : 0.f); gateGr.store (m.gateDb); compGr.store (m.compDb);
}

// ---- presets & state ----
int ConsoleStripProcessor::getNumPrograms() { return (int) cs::getFactoryPresets().size(); }
const juce::String ConsoleStripProcessor::getProgramName (int i)
{
    return cs::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name;
}
void ConsoleStripProcessor::setCurrentProgram (int i) { applyFactory (i); }

void ConsoleStripProcessor::applyFactory (int i)
{
    auto& all = cs::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& pr = all[(size_t) i];
    float v[cs::NumParams];
    cs::defaultValues (v);
    for (auto& kv : pr.values)
        if (const int k = cs::findParam (kv.first); k >= 0) v[k] = kv.second;
    const auto& specs = cs::paramSpecs();
    for (int k = 0; k < cs::NumParams; ++k)
        if (auto* q = apvts.getParameter (specs[(size_t) k].id))
            q->setValueNotifyingHost (q->convertTo0to1 (v[k]));
    currentPreset = i; currentPresetName = pr.name;
}

juce::File ConsoleStripProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Console Strip").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
juce::StringArray ConsoleStripProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.cspreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}
bool ConsoleStripProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml())
    {
        currentPresetName = clean;
        return xml->writeTo (userPresetDir().getChildFile (clean + ".cspreset"));
    }
    return false;
}
bool ConsoleStripProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".cspreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    currentPresetName = name;
    return true;
}

void ConsoleStripProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void ConsoleStripProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* ConsoleStripProcessor::createEditor() { return new ConsoleStripEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ConsoleStripProcessor(); }
