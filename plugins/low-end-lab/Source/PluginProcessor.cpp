#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout LowEndLabProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto pctAttr = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);
    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<APF> (id ("monoFreq"), "Mono Below", NR (20.f, 300.f, 1.f, 0.5f), 120.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("monoAmt"), "Mono Amount", NR (0.f, 1.f), 1.f, pctAttr));
    l.add (std::make_unique<APF> (id ("harmMix"), "Harmonics", NR (0.f, 1.f), 0.f, pctAttr));
    l.add (std::make_unique<APF> (id ("harmDrive"), "Harmonic Drive", NR (0.f, 1.f), 0.5f, pctAttr));
    l.add (std::make_unique<APF> (id ("harmFreq"), "Harmonic Source", NR (30.f, 200.f, 1.f, 0.6f), 80.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("rumbleMix"), "Rumble", NR (0.f, 1.f), 0.f, pctAttr));
    l.add (std::make_unique<APF> (id ("rumbleDecay"), "Rumble Decay", NR (0.3f, 8.f, 0.01f, 0.5f), 2.5f, attr ("s")));
    l.add (std::make_unique<APF> (id ("rumbleFreq"), "Rumble Filter", NR (40.f, 250.f, 1.f, 0.6f), 100.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("rumbleDuck"), "Rumble Duck", NR (0.f, 1.f), 0.6f, pctAttr));
    l.add (std::make_unique<APF> (id ("harmTone"), "Harmonic Tone", NR (500.f, 8000.f, 1.f, 0.4f), 3000.f, attr ("Hz")));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("harmType"), "Harmonic Type", juce::StringArray { "Even", "Odd", "Both" }, 2));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("key"), "Key",
        juce::StringArray { "Off", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, attr ("dB")));
    return l;
}

LowEndLabProcessor::LowEndLabProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pMonoF = apvts.getRawParameterValue ("monoFreq"); pMonoA = apvts.getRawParameterValue ("monoAmt");
    pHF = apvts.getRawParameterValue ("harmFreq"); pHDrive = apvts.getRawParameterValue ("harmDrive");
    pHMix = apvts.getRawParameterValue ("harmMix"); pHTone = apvts.getRawParameterValue ("harmTone");
    pHType = apvts.getRawParameterValue ("harmType"); pRMix = apvts.getRawParameterValue ("rumbleMix");
    pRDecay = apvts.getRawParameterValue ("rumbleDecay"); pRF = apvts.getRawParameterValue ("rumbleFreq");
    pRDuck = apvts.getRawParameterValue ("rumbleDuck"); pOut = apvts.getRawParameterValue ("output");
}

bool LowEndLabProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void LowEndLabProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    engine.prepare (rate);
    sOut.reset (rate, 0.03);
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
}

void LowEndLabProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch < 1 || n < 1) return;

    lowend::Params p;
    p.monoFreq = pMonoF->load(); p.monoAmt = pMonoA->load();
    p.harmFreq = pHF->load(); p.harmDrive = pHDrive->load(); p.harmMix = pHMix->load(); p.harmTone = pHTone->load();
    p.harmType = juce::jlimit (0, 2, juce::roundToInt (pHType->load()));
    p.rumbleMix = pRMix->load(); p.rumbleDecay = pRDecay->load(); p.rumbleFreq = pRF->load(); p.rumbleDuck = pRDuck->load();

    float* d0 = buf.getWritePointer (0);
    float* d1 = ch > 1 ? buf.getWritePointer (1) : d0;
    engine.process (d0, d1, n, ch > 1, p);

    sOut.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    float peak = 0.f, chk = 0.f;
    for (int i = 0; i < n; ++i)
    {
        const float g = sOut.getNextValue();
        d0[i] *= g; if (ch > 1) d1[i] *= g;
        peak = juce::jmax (peak, std::abs (d0[i]), std::abs (d1[i]));
        chk += d0[i] * 0.f + d1[i] * 0.f + d0[i];
    }
    if (! std::isfinite (chk) || ! std::isfinite (peak))
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        engine.prepare (sr);
        peak = 0.f;
    }
    outLevel.store (peak); lowCorr.store (engine.getLowCorrelation());
}

// ---- presets & state ----
int LowEndLabProcessor::getNumPrograms() { return (int) lowend::getFactoryPresets().size(); }
const juce::String LowEndLabProcessor::getProgramName (int i) { return lowend::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void LowEndLabProcessor::setCurrentProgram (int i) { applyFactory (i); }

void LowEndLabProcessor::applyFactory (int i)
{
    auto& all = lowend::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("monoFreq", p.monoFreq); set ("monoAmt", p.monoAmt); set ("harmFreq", p.harmFreq); set ("harmDrive", p.harmDrive);
    set ("harmMix", p.harmMix); set ("harmTone", p.harmTone); set ("harmType", (float) p.harmType);
    set ("rumbleMix", p.rumbleMix); set ("rumbleDecay", p.rumbleDecay); set ("rumbleFreq", p.rumbleFreq);
    set ("rumbleDuck", p.rumbleDuck); set ("output", p.output);   // the Key setting is a project choice, presets leave it alone
    currentPreset = i; currentPresetName = p.name;
}

juce::File LowEndLabProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Low End Lab").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray LowEndLabProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.lelpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool LowEndLabProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".lelpreset")); }
    return false;
}
bool LowEndLabProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".lelpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void LowEndLabProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void LowEndLabProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* LowEndLabProcessor::createEditor() { return new LowEndLabEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LowEndLabProcessor(); }
