#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout FilterLabProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    auto pctA = [] { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; }); };
    auto hzA = [] { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
        return v >= 1000.f ? juce::String (v / 1000.f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }); };
    juce::StringArray divs;
    for (int i = 0; i < filterlab::NumDivs; ++i) divs.add (filterlab::divNames()[i]);

    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("mode"), "Mode", juce::StringArray { "Low-pass", "High-pass", "Band-pass", "Notch", "Peak" }, 0));
    l.add (std::make_unique<APF> (id ("cutoff"), "Cutoff", NR (20.f, 20000.f, 0.f, 0.3f), 1000.f, hzA()));
    l.add (std::make_unique<APF> (id ("res"), "Resonance", NR (0.f, 1.f), 0.3f, pctA()));
    l.add (std::make_unique<APF> (id ("drive"), "Drive", NR (0.f, 1.f), 0.f, pctA()));
    l.add (std::make_unique<APF> (id ("envAmt"), "Envelope Amount", NR (-1.f, 1.f), 0.f, pctA()));
    l.add (std::make_unique<APF> (id ("lfoAmt"), "LFO Amount", NR (0.f, 1.f), 0.f, pctA()));
    l.add (std::make_unique<APF> (id ("seqAmt"), "Sequencer Amount", NR (-1.f, 1.f), 0.f, pctA()));
    l.add (std::make_unique<APF> (id ("mix"), "Mix", NR (0.f, 1.f), 1.f, pctA()));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("slope"), "Slope", juce::StringArray { "12 dB/oct", "24 dB/oct" }, 0));
    l.add (std::make_unique<APF> (id ("envAttack"), "Envelope Attack", NR (0.1f, 200.f, 0.01f, 0.4f), 5.f, attr ("ms")));
    l.add (std::make_unique<APF> (id ("envRelease"), "Envelope Release", NR (5.f, 2000.f, 0.1f, 0.4f), 120.f, attr ("ms")));
    l.add (std::make_unique<APF> (id ("envSens"), "Envelope Sensitivity", NR (-12.f, 36.f, 0.1f), 12.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("lfoRate"), "LFO Rate", NR (0.02f, 20.f, 0.001f, 0.35f), 1.f, attr ("Hz")));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("lfoSync"), "LFO Sync", juce::StringArray { "Free", "Tempo" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("lfoDiv"), "LFO Division", divs, 2));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("lfoShape"), "LFO Shape", juce::StringArray { "Sine", "Triangle", "Saw", "Square", "Sample & hold" }, 0));
    l.add (std::make_unique<APF> (id ("lfoStereo"), "LFO Stereo", NR (0.f, 1.f), 0.f, pctA()));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("seqDiv"), "Sequencer Rate", divs, 4));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("seqSteps"), "Sequencer Steps", 2, 16, 8));
    l.add (std::make_unique<APF> (id ("seqGlide"), "Sequencer Glide", NR (0.f, 1.f), 0.2f, pctA()));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("voice"), "Voice", juce::StringArray { "Off", "AM radio", "Telephone", "Walkie-talkie", "Megaphone", "Tiny speaker" }, 0));
    l.add (std::make_unique<APF> (id ("voiceAmt"), "Voice Amount", NR (0.f, 1.f), 1.f, pctA()));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, attr ("dB")));
    filterlab::Params def;
    for (int i = 0; i < filterlab::MaxSteps; ++i)
        l.add (std::make_unique<APF> (juce::ParameterID (stepId (i), 1), "Step " + juce::String (i + 1), NR (0.f, 1.f), def.steps[i], pctA()));
    return l;
}

FilterLabProcessor::FilterLabProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const char* n) { return apvts.getRawParameterValue (n); };
    pMode = g ("mode"); pSlope = g ("slope"); pCutoff = g ("cutoff"); pRes = g ("res"); pDrive = g ("drive");
    pEnvAmt = g ("envAmt"); pEnvAtk = g ("envAttack"); pEnvRel = g ("envRelease"); pEnvSens = g ("envSens");
    pLfoAmt = g ("lfoAmt"); pLfoRate = g ("lfoRate"); pLfoSync = g ("lfoSync"); pLfoDiv = g ("lfoDiv");
    pLfoShape = g ("lfoShape"); pLfoStereo = g ("lfoStereo");
    pSeqAmt = g ("seqAmt"); pSeqDiv = g ("seqDiv"); pSeqSteps = g ("seqSteps"); pSeqGlide = g ("seqGlide");
    pVoice = g ("voice"); pVoiceAmt = g ("voiceAmt"); pMix = g ("mix"); pOut = g ("output");
    for (int i = 0; i < filterlab::MaxSteps; ++i) pStep[i] = apvts.getRawParameterValue (stepId (i));
}

bool FilterLabProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void FilterLabProcessor::prepareToPlay (double rate, int)
{
    sr = rate; sampleRate.store (rate);
    engine.prepare (rate);
    sOut.reset (rate, 0.03);
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
}

void FilterLabProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch < 1 || n < 1) return;

    filterlab::Params p;
    p.mode = juce::jlimit (0, (int) filterlab::NumModes - 1, juce::roundToInt (pMode->load()));
    p.slope24 = juce::roundToInt (pSlope->load());
    p.cutoff = pCutoff->load(); p.res = pRes->load(); p.drive = pDrive->load();
    p.envAmt = pEnvAmt->load(); p.envAttackMs = pEnvAtk->load(); p.envReleaseMs = pEnvRel->load(); p.envSensDb = pEnvSens->load();
    p.lfoAmt = pLfoAmt->load(); p.lfoRate = pLfoRate->load(); p.lfoSync = juce::roundToInt (pLfoSync->load());
    p.lfoDiv = juce::roundToInt (pLfoDiv->load()); p.lfoShape = juce::roundToInt (pLfoShape->load()); p.lfoStereo = pLfoStereo->load();
    p.seqAmt = pSeqAmt->load(); p.seqDiv = juce::roundToInt (pSeqDiv->load()); p.seqSteps = juce::roundToInt (pSeqSteps->load());
    p.seqGlide = pSeqGlide->load();
    for (int i = 0; i < filterlab::MaxSteps; ++i) p.steps[i] = pStep[i]->load();
    p.voice = juce::roundToInt (pVoice->load()); p.voiceAmt = pVoiceAmt->load(); p.mix = pMix->load();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) p.bpm = *bpm;
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition()) p.ppq = *ppq;
        }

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
    outLevel.store (peak); modCutoff.store (engine.getCutoff()); currentStep.store (engine.getStep());
}

// ---- presets & state ----
int FilterLabProcessor::getNumPrograms() { return (int) filterlab::getFactoryPresets().size(); }
const juce::String FilterLabProcessor::getProgramName (int i) { return filterlab::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void FilterLabProcessor::setCurrentProgram (int i) { applyFactory (i); }

void FilterLabProcessor::applyFactory (int i)
{
    auto& all = filterlab::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    // reset everything first so a preset never inherits the previous one's settings
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm)) rp->setValueNotifyingHost (rp->getDefaultValue());
    auto set = [this] (const juce::String& id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    for (auto& kv : p.values) set (kv.first, kv.second);
    for (size_t s = 0; s < p.steps.size() && s < (size_t) filterlab::MaxSteps; ++s) set (stepId ((int) s), p.steps[s]);
    currentPreset = i; currentPresetName = p.name;
}

juce::File FilterLabProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Filter Lab").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray FilterLabProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.flpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool FilterLabProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".flpreset")); }
    return false;
}
bool FilterLabProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".flpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void FilterLabProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void FilterLabProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* FilterLabProcessor::createEditor() { return new FilterLabEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FilterLabProcessor(); }
