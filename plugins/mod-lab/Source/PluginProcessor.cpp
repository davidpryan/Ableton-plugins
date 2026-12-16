#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout ModLabProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("mode"), "Mode",
        juce::StringArray { "Chorus", "Ensemble", "Flanger", "Phaser", "Dimension", "Disperser" }, 0));
    l.add (std::make_unique<APF> (id ("rate"), "Rate", NR (0.02f, 10.f, 0.001f, 0.4f), 0.6f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("depth"), "Depth", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("mix"), "Mix", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("feedback"), "Feedback", NR (-0.95f, 0.95f), 0.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("delay"), "Delay", NR (0.1f, 30.f, 0.01f, 0.5f), 12.f, attr ("ms")));
    l.add (std::make_unique<APF> (id ("freq"), "Frequency", NR (80.f, 8000.f, 1.f, 0.35f), 800.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("stereo"), "Stereo", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("stages"), "Stages", 2, 32, 6));
    l.add (std::make_unique<APF> (id ("tone"), "Tone", NR (0.f, 1.f), 0.8f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, attr ("dB")));
    return l;
}

ModLabProcessor::ModLabProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pMode = apvts.getRawParameterValue ("mode"); pRate = apvts.getRawParameterValue ("rate");
    pDepth = apvts.getRawParameterValue ("depth"); pDelay = apvts.getRawParameterValue ("delay");
    pFreq = apvts.getRawParameterValue ("freq"); pFb = apvts.getRawParameterValue ("feedback");
    pStages = apvts.getRawParameterValue ("stages"); pStereo = apvts.getRawParameterValue ("stereo");
    pTone = apvts.getRawParameterValue ("tone"); pMix = apvts.getRawParameterValue ("mix");
    pOut = apvts.getRawParameterValue ("output");
}

bool ModLabProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void ModLabProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    engine.prepare (rate);
    sOut.reset (rate, 0.03);
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
}

void ModLabProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch < 1 || n < 1) return;

    modlab::Params p;
    p.mode = juce::jlimit (0, (int) modlab::NumModes - 1, juce::roundToInt (pMode->load()));
    p.rate = pRate->load(); p.depth = pDepth->load(); p.delayMs = pDelay->load(); p.freq = pFreq->load(); p.feedback = pFb->load();
    p.stages = juce::roundToInt (pStages->load()); p.stereo = pStereo->load(); p.tone = pTone->load(); p.mix = pMix->load();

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
    outLevel.store (peak); lfoPhase.store (engine.getPhase());
}

// ---- presets & state ----
int ModLabProcessor::getNumPrograms() { return (int) modlab::getFactoryPresets().size(); }
const juce::String ModLabProcessor::getProgramName (int i) { return modlab::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void ModLabProcessor::setCurrentProgram (int i) { applyFactory (i); }

void ModLabProcessor::applyFactory (int i)
{
    auto& all = modlab::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("mode", (float) p.mode); set ("rate", p.rate); set ("depth", p.depth); set ("delay", p.delay);
    set ("freq", p.freq); set ("feedback", p.feedback); set ("stages", (float) p.stages); set ("stereo", p.stereo);
    set ("tone", p.tone); set ("mix", p.mix); set ("output", p.output);
    currentPreset = i; currentPresetName = p.name;
}

juce::File ModLabProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mod Lab").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray ModLabProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.mlpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool ModLabProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".mlpreset")); }
    return false;
}
bool ModLabProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".mlpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void ModLabProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void ModLabProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* ModLabProcessor::createEditor() { return new ModLabEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModLabProcessor(); }
