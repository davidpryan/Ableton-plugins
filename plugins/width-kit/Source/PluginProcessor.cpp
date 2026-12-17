#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout WidthKitProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto db1 = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    auto hz = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; };
    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("widener"), "Widener", juce::StringArray { "Off", "Micro-Pitch", "Haas" }, 1));
    l.add (std::make_unique<APF> (id ("amount"), "Amount", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("detune"), "Detune", NR (0.f, 30.f, 0.1f), 8.f, attr ("cents")));
    l.add (std::make_unique<APF> (id ("haas"), "Haas Time", NR (1.f, 30.f, 0.1f), 12.f, attr ("ms")));
    l.add (std::make_unique<APF> (id ("width"), "Width Mid", NR (0.f, 2.f), 1.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("widthlo"), "Width Low", NR (0.f, 2.f), 1.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("widthhi"), "Width High", NR (0.f, 2.f), 1.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("monobelow"), "Mono Below", NR (0.f, 400.f, 1.f, 0.5f), 0.f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= 20.f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " Hz"; })));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("haasside"), "Haas Side", juce::StringArray { "Left", "Right" }, 1));
    l.add (std::make_unique<APF> (id ("mid"), "Mid Gain", NR (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (db1)));
    l.add (std::make_unique<APF> (id ("side"), "Side Gain", NR (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (db1)));
    l.add (std::make_unique<APF> (id ("xlo"), "Low Crossover", NR (60.f, 1000.f, 1.f, 0.4f), 200.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (hz)));
    l.add (std::make_unique<APF> (id ("xhi"), "High Crossover", NR (1000.f, 10000.f, 1.f, 0.4f), 3000.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (hz)));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("mono"), "Mono Check", false));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (db1)));
    return l;
}

WidthKitProcessor::WidthKitProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const char* s) { return apvts.getRawParameterValue (s); };
    pWidener = g ("widener"); pAmount = g ("amount"); pDetune = g ("detune"); pHaas = g ("haas"); pHaasSide = g ("haasside");
    pMid = g ("mid"); pSide = g ("side"); pWLo = g ("widthlo"); pWMid = g ("width"); pWHi = g ("widthhi");
    pXLo = g ("xlo"); pXHi = g ("xhi"); pMonoBelow = g ("monobelow"); pMono = g ("mono"); pOut = g ("output");
    for (auto& a : scopeM) a.store (0.f);
    for (auto& a : scopeS) a.store (0.f);
}

bool WidthKitProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    // A width tool needs two channels; mono is accepted so hosts can still load it, and passes through.
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void WidthKitProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    engine.prepare (rate);
}

void WidthKitProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (nch < 2 || n < 1)
    {   // mono: apply output gain only
        if (nch == 1) buf.applyGain (juce::Decibels::decibelsToGain (pOut->load()));
        return;
    }
    for (int c = 2; c < nch; ++c) buf.clear (c, 0, n);

    widthkit::Params p;
    p.widener = juce::jlimit (0, widthkit::NumWideners - 1, juce::roundToInt (pWidener->load()));
    p.amount = pAmount->load(); p.detuneCents = pDetune->load(); p.haasMs = pHaas->load();
    p.haasSide = juce::roundToInt (pHaasSide->load());
    p.midDb = pMid->load(); p.sideDb = pSide->load();
    p.widthLo = pWLo->load(); p.widthMid = pWMid->load(); p.widthHi = pWHi->load();
    p.xoverLo = pXLo->load(); p.xoverHi = pXHi->load(); p.monoBelow = pMonoBelow->load();
    p.mono = pMono->load() > 0.5f; p.outDb = pOut->load();

    float* l = buf.getWritePointer (0);
    float* r = buf.getWritePointer (1);
    engine.process (l, r, n, p);

    float pkL = 0.f, pkR = 0.f, chk = 0.f;
    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        pkL = juce::jmax (pkL, std::abs (l[i])); pkR = juce::jmax (pkR, std::abs (r[i]));
        chk += l[i] * 0.f + r[i] * 0.f + l[i];
        if (++scopeCounter >= 16)
        {
            scopeCounter = 0;
            scopeM[(size_t) w].store ((l[i] + r[i]) * 0.5f, std::memory_order_relaxed);
            scopeS[(size_t) w].store ((l[i] - r[i]) * 0.5f, std::memory_order_relaxed);
            w = (w + 1) % kScopePoints;
        }
    }
    scopeWrite.store (w, std::memory_order_release);
    if (! std::isfinite (chk) || ! std::isfinite (pkL) || ! std::isfinite (pkR))
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        engine.prepare (sr);
        pkL = pkR = 0.f;
    }
    outLevelL.store (pkL); outLevelR.store (pkR);
    correlation.store (engine.getCorrelation());
}

// ---- presets & state ----
int WidthKitProcessor::getNumPrograms() { return (int) widthkit::getFactoryPresets().size(); }
const juce::String WidthKitProcessor::getProgramName (int i) { return widthkit::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void WidthKitProcessor::setCurrentProgram (int i) { applyFactory (i); }

void WidthKitProcessor::applyFactory (int i)
{
    auto& all = widthkit::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("widener", (float) p.widener); set ("amount", p.amount); set ("detune", p.detune); set ("haas", p.haasMs);
    set ("haasside", (float) p.haasSide); set ("mid", p.midDb); set ("side", p.sideDb);
    set ("widthlo", p.wLo); set ("width", p.wMid); set ("widthhi", p.wHi);
    set ("xlo", p.xLo); set ("xhi", p.xHi); set ("monobelow", p.monoBelow); set ("mono", 0.f); set ("output", p.output);
    currentPreset = i; currentPresetName = p.name;
}

juce::File WidthKitProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Width Kit").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray WidthKitProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.wkpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool WidthKitProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".wkpreset")); }
    return false;
}
bool WidthKitProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".wkpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void WidthKitProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void WidthKitProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* WidthKitProcessor::createEditor() { return new WidthKitEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WidthKitProcessor(); }
