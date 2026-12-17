#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;
using APC = juce::AudioParameterChoice;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout GateDeEssProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto pctAttr = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);
    auto ratioAttr = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + ":1"; });

    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<APF> (id ("gt_thresh"), "Gate Threshold", NR (-80.f, 0.f, 0.1f), -45.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("gt_range"), "Gate Range", NR (0.f, 80.f, 0.1f), 40.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("ds_freq"), "De-ess Frequency", NR (2000.f, 12000.f, 1.f, 0.5f), 6500.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("ds_thresh"), "De-ess Threshold", NR (-60.f, 0.f, 0.1f), -28.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("dn_amount"), "Denoise Amount", NR (0.f, 30.f, 0.1f), 12.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("db_amount"), "Breath Reduction", NR (0.f, 18.f, 0.1f), 9.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("ds_range"), "De-ess Range", NR (0.f, 24.f, 0.1f), 10.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, attr ("dB")));

    l.add (std::make_unique<APB> (id ("dn_on"), "Denoise On", false));
    l.add (std::make_unique<APB> (id ("gt_on"), "Gate On", false));
    l.add (std::make_unique<APB> (id ("db_on"), "De-breath On", false));
    l.add (std::make_unique<APB> (id ("ds_on"), "De-ess On", false));

    l.add (std::make_unique<APF> (id ("dn_sens"), "Denoise Sensitivity", NR (0.f, 1.f), 0.5f, pctAttr));
    l.add (std::make_unique<APF> (id ("dn_smooth"), "Denoise Smoothing", NR (0.f, 1.f), 0.5f, pctAttr));
    l.add (std::make_unique<APC> (id ("dn_source"), "Noise Source", juce::StringArray { "Adaptive", "Learned" }, 0));
    l.add (std::make_unique<APB> (id ("dn_learn"), "Learn Noise", false));

    l.add (std::make_unique<APC> (id ("gt_mode"), "Gate Mode", juce::StringArray { "Gate", "Expander" }, 0));
    l.add (std::make_unique<APF> (id ("gt_ratio"), "Expander Ratio", NR (1.5f, 20.f, 0.1f, 0.5f), 4.f, ratioAttr));
    l.add (std::make_unique<APF> (id ("gt_attack"), "Gate Attack", NR (0.05f, 50.f, 0.01f, 0.4f), 0.5f, attr ("ms")));
    l.add (std::make_unique<APF> (id ("gt_hold"), "Gate Hold", NR (0.f, 500.f, 1.f, 0.5f), 50.f, attr ("ms")));
    l.add (std::make_unique<APF> (id ("gt_release"), "Gate Release", NR (5.f, 2000.f, 1.f, 0.4f), 150.f, attr ("ms")));
    l.add (std::make_unique<APF> (id ("gt_hyst"), "Gate Hysteresis", NR (0.f, 12.f, 0.1f), 3.f, attr ("dB")));
    l.add (std::make_unique<APF> (id ("gt_hp"), "Key High-pass", NR (20.f, 2000.f, 1.f, 0.4f), 20.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("gt_lp"), "Key Low-pass", NR (1000.f, 20000.f, 1.f, 0.4f), 20000.f, attr ("Hz")));
    l.add (std::make_unique<APB> (id ("gt_listen"), "Gate Key Listen", false));

    l.add (std::make_unique<APF> (id ("db_thresh"), "Breath Level", NR (-60.f, -20.f, 0.1f), -40.f, attr ("dB")));

    l.add (std::make_unique<APC> (id ("ds_mode"), "De-ess Mode", juce::StringArray { "Split-band", "Wideband" }, 0));
    l.add (std::make_unique<APF> (id ("ds_width"), "De-ess Width (Q)", NR (0.5f, 4.f, 0.01f, 0.6f), 1.5f));
    l.add (std::make_unique<APB> (id ("ds_listen"), "De-ess Listen", false));
    return l;
}

GateDeEssProcessor::GateDeEssProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const char* s) { return apvts.getRawParameterValue (s); };
    pDnOn = g ("dn_on"); pDnAmount = g ("dn_amount"); pDnSens = g ("dn_sens"); pDnSmooth = g ("dn_smooth"); pDnSource = g ("dn_source"); pDnLearn = g ("dn_learn");
    pGtOn = g ("gt_on"); pGtMode = g ("gt_mode"); pGtThresh = g ("gt_thresh"); pGtRatio = g ("gt_ratio"); pGtRange = g ("gt_range");
    pGtAttack = g ("gt_attack"); pGtHold = g ("gt_hold"); pGtRelease = g ("gt_release"); pGtHyst = g ("gt_hyst"); pGtHp = g ("gt_hp"); pGtLp = g ("gt_lp"); pGtListen = g ("gt_listen");
    pDbOn = g ("db_on"); pDbAmount = g ("db_amount"); pDbThresh = g ("db_thresh");
    pDsOn = g ("ds_on"); pDsMode = g ("ds_mode"); pDsFreq = g ("ds_freq"); pDsWidth = g ("ds_width"); pDsThresh = g ("ds_thresh"); pDsRange = g ("ds_range"); pDsListen = g ("ds_listen");
    pOut = g ("output");
    setLatencySamples (gd::LATENCY);
}

bool GateDeEssProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void GateDeEssProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    engine.prepare (rate);
    setLatencySamples (gd::LATENCY);
}

void GateDeEssProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch < 1 || n < 1) return;

    if (hasPending.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (pendingLock);
        if (lock.isLocked() && pendingProfile.size() == (size_t) gd::BINS * 2)
        {
            engine.dn.setProfile (pendingProfile.data());
            hasPending.store (false);
        }
    }

    gd::Params p;
    p.dn.enabled = pDnOn->load() > 0.5f; p.dn.amountDb = pDnAmount->load(); p.dn.sens = pDnSens->load(); p.dn.smooth = pDnSmooth->load();
    p.dn.useLearned = pDnSource->load() > 0.5f; p.dn.learn = pDnLearn->load() > 0.5f;
    p.gate.enabled = pGtOn->load() > 0.5f; p.gate.expander = pGtMode->load() > 0.5f; p.gate.threshold = pGtThresh->load(); p.gate.ratio = pGtRatio->load();
    p.gate.range = pGtRange->load(); p.gate.attackMs = pGtAttack->load(); p.gate.holdMs = pGtHold->load(); p.gate.releaseMs = pGtRelease->load();
    p.gate.hysteresis = pGtHyst->load(); p.gate.keyHp = pGtHp->load(); p.gate.keyLp = pGtLp->load(); p.gate.listen = pGtListen->load() > 0.5f;
    p.db.enabled = pDbOn->load() > 0.5f; p.db.amountDb = pDbAmount->load(); p.db.threshold = pDbThresh->load();
    p.ds.enabled = pDsOn->load() > 0.5f; p.ds.wideband = pDsMode->load() > 0.5f; p.ds.freq = pDsFreq->load(); p.ds.width = pDsWidth->load();
    p.ds.threshold = pDsThresh->load(); p.ds.range = pDsRange->load(); p.ds.listen = pDsListen->load() > 0.5f;
    p.outputDb = pOut->load();

    float* d0 = buf.getWritePointer (0);
    float* d1 = ch > 1 ? buf.getWritePointer (1) : nullptr;

    float inPeak = 0.f;
    for (int i = 0; i < n; ++i) inPeak = juce::jmax (inPeak, std::abs (d0[i]), d1 != nullptr ? std::abs (d1[i]) : 0.f);

    engine.process (d0, d1, n, ch > 1, p);

    float peak = 0.f, chk = 0.f;
    for (int i = 0; i < n; ++i)
    {
        peak = juce::jmax (peak, std::abs (d0[i]), d1 != nullptr ? std::abs (d1[i]) : 0.f);
        chk += d0[i] * 0.f + (d1 != nullptr ? d1[i] * 0.f : 0.f) + d0[i];
    }
    if (! std::isfinite (chk) || ! std::isfinite (peak))
    {   // safety net: never emit NaN/Inf; rebuild DSP state (the learned noise profile survives reset)
        buf.clear();
        engine.reset();
        peak = 0.f;
    }
    inLevel.store (inPeak); outLevel.store (peak);
    grGate.store (engine.meters.gate); grBreath.store (engine.meters.breath);
    grDeess.store (engine.meters.deess); grDenoise.store (engine.meters.denoise);
}

// ---- presets & state ----
int GateDeEssProcessor::getNumPrograms() { return (int) gd::getFactoryPresets().size(); }
const juce::String GateDeEssProcessor::getProgramName (int i) { return gd::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void GateDeEssProcessor::setCurrentProgram (int i) { applyFactory (i); }

void GateDeEssProcessor::applyFactory (int i)
{
    auto& all = gd::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("dn_on", p.dnOn); set ("dn_amount", p.dnAmount); set ("dn_sens", p.dnSens); set ("dn_smooth", p.dnSmooth); set ("dn_source", p.dnSource);
    set ("gt_on", p.gtOn); set ("gt_mode", p.gtMode); set ("gt_thresh", p.gtThresh); set ("gt_ratio", p.gtRatio); set ("gt_range", p.gtRange);
    set ("gt_attack", p.gtAttack); set ("gt_hold", p.gtHold); set ("gt_release", p.gtRelease); set ("gt_hyst", p.gtHyst); set ("gt_hp", p.gtHp); set ("gt_lp", p.gtLp);
    set ("db_on", p.dbOn); set ("db_amount", p.dbAmount); set ("db_thresh", p.dbThresh);
    set ("ds_on", p.dsOn); set ("ds_mode", p.dsMode); set ("ds_freq", p.dsFreq); set ("ds_width", p.dsWidth); set ("ds_thresh", p.dsThresh); set ("ds_range", p.dsRange);
    set ("output", p.output);
    currentPreset = i; currentPresetName = p.name;
}

juce::File GateDeEssProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Gate and De-ess").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray GateDeEssProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.gdpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool GateDeEssProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".gdpreset")); }
    return false;
}
bool GateDeEssProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".gdpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); stopLearning(); currentPresetName = name; return true;
}

void GateDeEssProcessor::stopLearning()
{
    if (auto* q = apvts.getParameter ("dn_learn")) q->setValueNotifyingHost (0.f);   // never restore into "learning"
}

void GateDeEssProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (engine.dn.hasProfile() && pDnLearn->load() < 0.5f)
    {
        std::vector<float> prof ((size_t) gd::BINS * 2);
        engine.dn.getProfile (prof.data());
        juce::MemoryBlock mb (prof.data(), prof.size() * sizeof (float));
        s.setProperty ("noiseProfile", mb.toBase64Encoding(), nullptr);
    }
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void GateDeEssProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            const auto prof = s.getProperty ("noiseProfile", {}).toString();
            apvts.replaceState (s);
            stopLearning();
            if (prof.isNotEmpty())
            {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding (prof) && mb.getSize() == sizeof (float) * (size_t) gd::BINS * 2)
                {
                    const juce::SpinLock::ScopedLockType lock (pendingLock);
                    pendingProfile.assign ((size_t) gd::BINS * 2, 0.f);
                    std::memcpy (pendingProfile.data(), mb.getData(), mb.getSize());
                    hasPending.store (true);
                }
            }
        }
}

juce::AudioProcessorEditor* GateDeEssProcessor::createEditor() { return new GateDeEssEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GateDeEssProcessor(); }
