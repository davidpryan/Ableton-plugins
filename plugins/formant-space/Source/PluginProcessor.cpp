#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout FormantSpaceProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    // Defaults match the README and the "Init" factory preset (shown as the preset name on first load).
    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<APF> (id ("depth"), "Depth", NR (0.f, 1.f), 1.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("formant"), "Formant", NR (-12.f, 12.f, 0.01f), 0.f,
        juce::AudioParameterFloatAttributes().withLabel ("st")));
    l.add (std::make_unique<APF> (id ("mix"), "Reverb Mix", NR (0.f, 1.f), 0.3f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("size"), "Size", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("decay"), "Decay", NR (0.2f, 20.f, 0.01f, 0.4f), 2.5f, juce::AudioParameterFloatAttributes().withLabel ("s")));
    l.add (std::make_unique<APF> (id ("damping"), "Damping", NR (0.f, 1.f), 0.4f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("lowcut"), "Low Cut", NR (20.f, 1000.f, 0.1f, 0.4f), 150.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<APF> (id ("predelay"), "Pre-Delay", NR (0.f, 250.f, 0.1f, 0.6f), 20.f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<APF> (id ("width"), "Width", NR (0.f, 1.f), 1.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("link"), "Depth Link", true));
    return l;
}

FormantSpaceProcessor::FormantSpaceProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pFormant = apvts.getRawParameterValue ("formant"); pDepth = apvts.getRawParameterValue ("depth");
    pSize = apvts.getRawParameterValue ("size"); pDecay = apvts.getRawParameterValue ("decay");
    pDamp = apvts.getRawParameterValue ("damping"); pPre = apvts.getRawParameterValue ("predelay");
    pLow = apvts.getRawParameterValue ("lowcut"); pMix = apvts.getRawParameterValue ("mix");
    pWidth = apvts.getRawParameterValue ("width"); pOut = apvts.getRawParameterValue ("output");
    pLink = apvts.getRawParameterValue ("link");
}

bool FormantSpaceProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void FormantSpaceProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    setLatencySamples (FormantShifter::latency());
    for (auto& s : shifter) { s.reset(); s.setLifter (juce::roundToInt (40.0 * rate / 44100.0)); }
    reverb.prepare (rate);
    for (auto& h : hp) h.reset();
    sFormant.reset (rate, 0.05); sMix.reset (rate, 0.05); sOut.reset (rate, 0.03); sWidth.reset (rate, 0.05);
    sLow.reset (rate, 0.05); sLow.setCurrentAndTargetValue (juce::jlimit (20.f, 1000.f, (float) *pLow));
    sFormant.setCurrentAndTargetValue (*pFormant); sMix.setCurrentAndTargetValue (*pMix);
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((float) *pOut)); sWidth.setCurrentAndTargetValue (*pWidth);
    lastSize = lastDecay = lastDamp = lastPre = lastLow = -1;
}

void FormantSpaceProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);

    const float depth = *pDepth; const bool link = *pLink > 0.5f;
    const float k = link ? depth : 1.f;
    sFormant.setTargetValue (*pFormant * k);
    sMix.setTargetValue (*pMix * (link ? std::sqrt (depth) : 1.f));
    sOut.setTargetValue (juce::Decibels::decibelsToGain ((float) *pOut));
    sWidth.setTargetValue (*pWidth);

    if (*pSize != lastSize || *pDecay != lastDecay || *pDamp != lastDamp || *pPre != lastPre)
    {
        reverb.setParams (*pSize, *pDecay, *pDamp, *pPre);
        if (lastSize < 0) reverb.snapLengths();
        lastSize = *pSize; lastDecay = *pDecay; lastDamp = *pDamp; lastPre = *pPre;
    }
    sLow.setTargetValue (juce::jlimit (20.f, 1000.f, (float) *pLow));
    if (lastLow < 0)
    {
        for (auto& h : hp) h.setHighPass (sr, sLow.getCurrentValue(), 0.707f);
        lastLow = sLow.getCurrentValue();
    }

    auto* d0 = buf.getWritePointer (0);
    auto* d1 = ch > 1 ? buf.getWritePointer (1) : d0;
    float peak = 0.f, rpeak = 0.f, chk = 0.f;
    for (int i = 0; i < n; ++i)
    {
        if ((i & 31) == 0 && sLow.isSmoothing())
        {   // glide the low-cut in 32-sample steps so automating it does not zipper
            const float fc = sLow.skip (juce::jmin (32, n - i));
            for (auto& h : hp) h.setHighPass (sr, fc, 0.707f);
        }
        const float st = sFormant.getNextValue(), mix = sMix.getNextValue(), og = sOut.getNextValue(), w = sWidth.getNextValue();
        shifter[0].setShiftSemitones (st); shifter[1].setShiftSemitones (st);
        const float inL = d0[i], inR = ch > 1 ? d1[i] : d0[i];
        const float fl = shifter[0].process (inL), fr = ch > 1 ? shifter[1].process (inR) : fl;
        float sendL = hp[0].process (fl), sendR = ch > 1 ? hp[1].process (fr) : sendL;
        float rl, rr; reverb.process (sendL, sendR, rl, rr);
        float m = 0.5f * (rl + rr), s = 0.5f * (rl - rr) * w; rl = m + s; rr = m - s;
        rpeak = juce::jmax (rpeak, std::abs (rl));
        float oL = (fl + rl * mix * 1.5f) * og, oR = (fr + rr * mix * 1.5f) * og;
        d0[i] = oL; if (ch > 1) d1[i] = oR;
        peak = juce::jmax (peak, std::abs (oL), std::abs (oR)); chk += oL * 0.f + oR * 0.f + oL;
    }
    if (! std::isfinite (chk) || ! std::isfinite (peak) || ! std::isfinite (rpeak))
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        for (auto& s : shifter) s.reset();
        reverb.reset(); lastSize = -1;
        for (auto& h : hp) h.reset();
        peak = rpeak = 0.f;
    }
    outLevel.store (peak); reverbLevel.store (rpeak);
}

// ---- presets & state ----
int FormantSpaceProcessor::getNumPrograms() { return (int) fs::getFactoryPresets().size(); }
const juce::String FormantSpaceProcessor::getProgramName (int i) { return fs::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void FormantSpaceProcessor::setCurrentProgram (int i) { applyFactory (i); }

void FormantSpaceProcessor::applyFactory (int i)
{
    auto& all = fs::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("formant", p.formant); set ("depth", p.depth); set ("size", p.size); set ("decay", p.decay);
    set ("damping", p.damping); set ("predelay", p.predelay); set ("lowcut", p.lowcut); set ("mix", p.mix);
    set ("width", p.width); set ("output", p.output); set ("link", p.link ? 1.f : 0.f);
    currentPreset = i; currentPresetName = p.name;
}

juce::File FormantSpaceProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Formant Space").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray FormantSpaceProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.fspreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool FormantSpaceProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".fspreset")); }
    return false;
}
bool FormantSpaceProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".fspreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void FormantSpaceProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    s.setProperty ("presetIndex", currentPreset, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void FormantSpaceProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("presetIndex", 0));
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* FormantSpaceProcessor::createEditor() { return new FormantSpaceEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FormantSpaceProcessor(); }
