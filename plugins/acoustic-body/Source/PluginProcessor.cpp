#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using NR = juce::NormalisableRange<float>;

static juce::StringArray toArray (const char* const* names, int n)
{
    juce::StringArray a;
    for (int i = 0; i < n; ++i) a.add (names[i]);
    return a;
}

static juce::String positionText (float v)
{
    // name the landmarks the editor draws so automation lanes read naturally
    if (v < 0.08f) return "12th fret";
    if (v < 0.22f) return "Neck (" + juce::String (juce::roundToInt (v * 100.f)) + ")";
    if (v < 0.38f) return "Neck joint";
    if (v < 0.44f) return "Upper bout";
    if (v < 0.57f) return "Sound hole";
    if (v < 0.69f) return "Waist";
    if (v < 0.82f) return "Bridge";
    return "Lower bout";
}

juce::AudioProcessorValueTreeState::ParameterLayout AcousticBodyProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    auto pctA = [] { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; }); };
    auto bipA = [] { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
        const int i = juce::roundToInt (v * 100.f); return (i > 0 ? "+" : "") + juce::String (i) + " %"; }); };
    auto posA = [] { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return positionText (v); }); };
    auto cmA = [] { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " cm"; }); };
    auto hzA = [] { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; }); };
    auto mics = toArray (acousticbody::micNames(), acousticbody::NumMicTypes);
    const NR distRange (5.f, 100.f, 0.f, 0.5f);

    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<APC> (id ("body"), "Body", toArray (acousticbody::bodyNames(), acousticbody::NumBodies), 0));
    l.add (std::make_unique<APF> (id ("mic1Pos"), "Mic 1 Position", NR (0.f, 1.f), 0.25f, posA()));
    l.add (std::make_unique<APF> (id ("mic1Dist"), "Mic 1 Distance", distRange, 20.f, cmA()));
    l.add (std::make_unique<APF> (id ("bodyAmt"), "Body Amount", NR (0.f, 1.5f), 1.f, pctA()));
    l.add (std::make_unique<APF> (id ("piezo"), "Piezo Tamer", NR (0.f, 1.f), 0.5f, pctA()));
    l.add (std::make_unique<APF> (id ("room"), "Room", NR (0.f, 1.f), 0.15f, pctA()));
    l.add (std::make_unique<APF> (id ("di"), "DI Blend", NR (0.f, 1.f), 0.f, pctA()));
    l.add (std::make_unique<APF> (id ("mix"), "Mix", NR (0.f, 1.f), 1.f, pctA()));
    l.add (std::make_unique<APC> (id ("mic1Type"), "Mic 1 Type", mics, 0));
    l.add (std::make_unique<APF> (id ("mic2Pos"), "Mic 2 Position", NR (0.f, 1.f), 0.78f, posA()));
    l.add (std::make_unique<APF> (id ("mic2Dist"), "Mic 2 Distance", distRange, 25.f, cmA()));
    l.add (std::make_unique<APC> (id ("mic2Type"), "Mic 2 Type", mics, 0));
    l.add (std::make_unique<APC> (id ("setup"), "Mic Setup", toArray (acousticbody::setupNames(), acousticbody::NumSetups), 0));
    l.add (std::make_unique<APF> (id ("blend"), "Mic Blend", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
        return juce::String (juce::roundToInt ((1.f - v) * 100.f)) + " / " + juce::String (juce::roundToInt (v * 100.f)); })));
    l.add (std::make_unique<APF> (id ("width"), "Stereo Width", NR (0.f, 1.5f), 1.f, pctA()));
    l.add (std::make_unique<APF> (id ("size"), "Body Size", NR (-1.f, 1.f), 0.f, bipA()));
    l.add (std::make_unique<APF> (id ("ring"), "Body Ring", NR (-1.f, 1.f), 0.f, bipA()));
    l.add (std::make_unique<APF> (id ("roomSize"), "Room Size", NR (0.f, 1.f), 0.4f, pctA()));
    l.add (std::make_unique<APF> (id ("lowCut"), "Low Cut", NR (20.f, 400.f, 0.f, 0.4f), 60.f, hzA()));
    l.add (std::make_unique<APF> (id ("air"), "Air", NR (0.f, 1.f), 0.f, pctA()));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, attr ("dB")));
    return l;
}

AcousticBodyProcessor::AcousticBodyProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const char* n) { return apvts.getRawParameterValue (n); };
    pBody = g ("body"); pM1Pos = g ("mic1Pos"); pM1Dist = g ("mic1Dist"); pM1Type = g ("mic1Type");
    pM2Pos = g ("mic2Pos"); pM2Dist = g ("mic2Dist"); pM2Type = g ("mic2Type"); pSetup = g ("setup");
    pBlend = g ("blend"); pWidth = g ("width"); pBodyAmt = g ("bodyAmt"); pSize = g ("size"); pRing = g ("ring");
    pPiezo = g ("piezo"); pDi = g ("di"); pRoom = g ("room"); pRoomSize = g ("roomSize"); pLowCut = g ("lowCut");
    pAir = g ("air"); pMix = g ("mix"); pOut = g ("output");
}

bool AcousticBodyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

acousticbody::Params AcousticBodyProcessor::readParams() const
{
    using namespace acousticbody;
    Params p;
    p.body = juce::jlimit (0, NumBodies - 1, juce::roundToInt (pBody->load()));
    p.mic[0] = { pM1Pos->load(), pM1Dist->load(), juce::jlimit (0, NumMicTypes - 1, juce::roundToInt (pM1Type->load())) };
    p.mic[1] = { pM2Pos->load(), pM2Dist->load(), juce::jlimit (0, NumMicTypes - 1, juce::roundToInt (pM2Type->load())) };
    p.setup = juce::jlimit (0, NumSetups - 1, juce::roundToInt (pSetup->load()));
    p.blend = pBlend->load(); p.width = pWidth->load();
    p.bodyAmt = pBodyAmt->load(); p.size = pSize->load(); p.ring = pRing->load(); p.piezo = pPiezo->load();
    p.di = pDi->load(); p.room = pRoom->load(); p.roomSize = pRoomSize->load(); p.lowCut = pLowCut->load();
    p.air = pAir->load(); p.mix = pMix->load();
    return p;
}

void AcousticBodyProcessor::prepareToPlay (double rate, int)
{
    sr = rate; sampleRate.store (rate);
    engine.prepare (rate);
    sOut.reset (rate, 0.03);
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
}

void AcousticBodyProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch < 1 || n < 1) return;

    const auto p = readParams();
    float* d0 = buf.getWritePointer (0);
    float* d1 = ch > 1 ? buf.getWritePointer (1) : d0;
    engine.process (d0, d1, d0, d1, n, ch > 1, p);

    sOut.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    float peak = 0.f, chk = 0.f;
    for (int i = 0; i < n; ++i)
    {
        const float g = sOut.getNextValue();
        d0[i] *= g; if (ch > 1) d1[i] *= g;
        peak = juce::jmax (peak, std::abs (d0[i]), std::abs (d1[i]));
        chk += d0[i] + d1[i];
    }
    if (! std::isfinite (chk) || ! std::isfinite (peak))
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        engine.reset();
        peak = 0.f;
    }
    outLevel.store (peak);
    micLevel1.store (engine.getMicLevel (0)); micLevel2.store (engine.getMicLevel (1));
}

// ---- presets & state ----
int AcousticBodyProcessor::getNumPrograms() { return (int) acousticbody::getFactoryPresets().size(); }
const juce::String AcousticBodyProcessor::getProgramName (int i) { return acousticbody::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void AcousticBodyProcessor::setCurrentProgram (int i) { applyFactory (i); }

void AcousticBodyProcessor::applyFactory (int i)
{
    auto& all = acousticbody::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    // reset everything first so a preset never inherits the previous one's settings
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm)) rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& kv : p.values)
        if (auto* q = apvts.getParameter (kv.first)) q->setValueNotifyingHost (q->convertTo0to1 (kv.second));
    currentPreset = i; currentPresetName = p.name;
}

juce::File AcousticBodyProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Acoustic Body").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray AcousticBodyProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.abpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool AcousticBodyProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".abpreset")); }
    return false;
}
bool AcousticBodyProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".abpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void AcousticBodyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    s.setProperty ("presetIndex", currentPreset, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void AcousticBodyProcessor::setStateInformation (const void* data, int size)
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

juce::AudioProcessorEditor* AcousticBodyProcessor::createEditor() { return new AcousticBodyEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AcousticBodyProcessor(); }
