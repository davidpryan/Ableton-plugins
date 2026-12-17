#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

static const int kOsFactor[6] = { 1, 2, 4, 8, 16, 32 };
static const int kDitherBits[6] = { 0, 16, 18, 20, 22, 24 };

juce::AudioProcessorValueTreeState::ParameterLayout LimiterMetersProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto fl = [&] (const char* i, const char* n, NR r, float d, std::function<juce::String (float, int)> f)
    {
        l.add (std::make_unique<APF> (id (i), n, r, d, juce::AudioParameterFloatAttributes().withStringFromValueFunction (f)));
    };
    auto dbStr = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };

    // Order matters: the first 8 appear first in Live's Configure mode and on Push.
    fl ("gain", "Gain", NR (-12.f, 36.f, 0.1f), 0.f, dbStr);
    fl ("ceiling", "Ceiling", NR (-30.f, 0.f, 0.1f), -1.f, [] (float v, int) { return juce::String (v, 1) + " dBTP"; });
    fl ("release", "Release", NR (1.f, 5000.f, 0.1f, 0.3f), 150.f, [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms"; });
    fl ("lookahead", "Lookahead", NR (0.f, 5.f, 0.01f), 2.f, [] (float v, int) { return juce::String (v, 2) + " ms"; });
    {
        juce::StringArray s; for (auto& d : lm::styles()) s.add (d.name);
        l.add (std::make_unique<APC> (id ("style"), "Style", s, 3));
    }
    fl ("attack", "Attack", NR (0.f, 100.f, 1.f), 100.f, pct);
    l.add (std::make_unique<APC> (id ("oversample"), "Oversampling", juce::StringArray { "Off", "2x", "4x", "8x", "16x", "32x" }, 2));
    l.add (std::make_unique<APB> (id ("truepeak"), "True Peak Limiting", true));
    l.add (std::make_unique<APB> (id ("autorelease"), "Auto Release", true));
    fl ("linkt", "Link Transients", NR (0.f, 100.f, 1.f), 100.f, pct);
    fl ("linkr", "Link Release", NR (0.f, 100.f, 1.f), 100.f, pct);
    l.add (std::make_unique<APB> (id ("midside"), "Mid/Side", false));
    l.add (std::make_unique<APC> (id ("dither"), "Dither", juce::StringArray { "Off", "16 bit", "18 bit", "20 bit", "22 bit", "24 bit" }, 0));
    l.add (std::make_unique<APC> (id ("dithershape"), "Noise Shaping", juce::StringArray { "None", "Basic", "Optimized", "Weighted" }, 2));
    l.add (std::make_unique<APB> (id ("unity"), "Unity Gain", false));
    l.add (std::make_unique<APB> (id ("delta"), "Delta", false));
    l.add (std::make_unique<APB> (id ("limiter"), "Limiter", true));
    l.add (std::make_unique<APB> (id ("bypass"), "Bypass", false));
    l.add (std::make_unique<APC> (id ("source"), "Meter Source", juce::StringArray { "Output", "Input" }, 0));
    {
        juce::StringArray t; for (auto& x : lm::targets()) t.add (x.name);
        l.add (std::make_unique<APC> (id ("target"), "Loudness Target", t, 0));
    }
    l.add (std::make_unique<APB> (id ("streampreview"), "Streaming Preview", false));
    {
        juce::StringArray t; for (auto& x : lm::streamPlatforms()) t.add (x.name);
        l.add (std::make_unique<APC> (id ("streamplat"), "Streaming Platform", t, 0));
    }
    fl ("customlufs", "Custom Target", NR (-36.f, -3.f, 0.1f), -14.f, [] (float v, int) { return juce::String (v, 1) + " LUFS"; });
    fl ("customtp", "Custom Peak Limit", NR (-6.f, 0.f, 0.1f), -1.f, [] (float v, int) { return juce::String (v, 1) + " dBTP"; });
    return l;
}

LimiterMetersProcessor::LimiterMetersProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "STATE", createLayout())
{
    for (auto& a : ui.inPeak) a = 0.f;
    for (auto& a : ui.outPeak) a = 0.f;
    for (auto& v : ui.hIn) v = -120.f;
    for (auto& v : ui.hOut) v = -120.f;
    for (auto& v : ui.hGr) v = 0.f;
    for (auto& v : ui.lMom) v = -120.f;
    for (auto& v : ui.lShort) v = -120.f;
    for (auto& v : ui.lTp) v = -120.f;
    for (auto& v : ui.gonio) v = 0.f;
    for (auto& v : ui.spec) v = -120.f;
    for (auto& v : ui.specPeak) v = -120.f;
    abState[0] = apvts.copyState(); abState[1] = apvts.copyState();
    auto raw = [this] (const char* i) { return apvts.getRawParameterValue (i); };
    rp = { raw ("gain"), raw ("ceiling"), raw ("lookahead"), raw ("attack"), raw ("release"), raw ("autorelease"), raw ("style"), raw ("oversample"),
           raw ("truepeak"), raw ("linkt"), raw ("linkr"), raw ("midside"), raw ("limiter"), raw ("unity"), raw ("delta"), raw ("dither"),
           raw ("dithershape"), raw ("bypass"), raw ("source"), raw ("streampreview"), raw ("streamplat") };
}

bool LimiterMetersProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void LimiterMetersProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    chain.prepare (rate);
    loud.prepare (rate); stereo.prepare (rate); spectrum.reset();
    setLatencySamples (chain.latency());
    colLen = juce::jmax (1, (int) (rate * 0.01)); colCount = 0;
    loudLen = juce::jmax (1, (int) rate); loudCount = 0;
    colIn = colOut = -120.f; colGr = 0.f; secMom = secTp = -120.f;
    streamGain = 1.f; streamCoef = 1.f - std::exp (-1.f / (0.15f * (float) rate));   // 150 ms glide, no zipper noise
}

lm::LimParams LimiterMetersProcessor::readParams() const
{
    // cached parameter pointers: no string lookups on the audio thread
    lm::LimParams p;
    p.gainDb = rp.gain->load(); p.ceilingDb = rp.ceiling->load(); p.lookaheadMs = rp.lookahead->load(); p.attack = rp.attack->load() * 0.01f;
    p.releaseMs = rp.release->load(); p.autoRelease = rp.autorelease->load() > 0.5f;
    p.style = juce::jlimit (0, 7, (int) rp.style->load());
    p.oversample = kOsFactor[juce::jlimit (0, 5, (int) rp.oversample->load())];
    p.truePeak = rp.truepeak->load() > 0.5f;
    p.linkTransient = rp.linkt->load() * 0.01f; p.linkRelease = rp.linkr->load() * 0.01f;
    p.midSide = rp.midside->load() > 0.5f; p.limiterOn = rp.limiter->load() > 0.5f;
    p.unity = rp.unity->load() > 0.5f; p.delta = rp.delta->load() > 0.5f;
    p.ditherBits = kDitherBits[juce::jlimit (0, 5, (int) rp.dither->load())];
    p.ditherShape = juce::jlimit (0, 3, (int) rp.dithershape->load());
    return p;
}

void LimiterMetersProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const bool byp = rp.bypass->load() > 0.5f;
    if (chainResetRequest.exchange (false)) chain.reset();
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch == 0 || n == 0) return;
    const auto p = readParams();
    auto* l = buf.getWritePointer (0);
    auto* r = ch > 1 ? buf.getWritePointer (1) : nullptr;
    for (int off = 0; off < n; off += 512)
        runChunk (l + off, r ? r + off : nullptr, juce::jmin (512, n - off), p, byp);

    float chk = 0.f;
    for (int c = 0; c < ch; ++c) { auto* d = buf.getReadPointer (c); for (int i = 0; i < n; ++i) chk += d[i] * 0.f; }
    if (! std::isfinite (chk))
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear(); chain.reset(); loud.reset(); stereo.reset();
    }
}

void LimiterMetersProcessor::processBlockBypassed (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch == 0 || n == 0) return;
    if (chainResetRequest.exchange (false)) chain.reset();
    const auto p = readParams();
    auto* l = buf.getWritePointer (0);
    auto* r = ch > 1 ? buf.getWritePointer (1) : nullptr;
    for (int off = 0; off < n; off += 512)
        runChunk (l + off, r ? r + off : nullptr, juce::jmin (512, n - off), p, true);
}

void LimiterMetersProcessor::runChunk (float* l, float* r, int n, const lm::LimParams& p, bool bypass)
{
    if (seenReset != resetRequest.load())
    {
        seenReset = resetRequest.load();
        loud.reset(); stereo.reset(); grSum = 0.0; grBlocks = 0;
    }
    float dryL[512], dryR[512];
    float inPk[2] = { 0.f, 0.f };
    for (int i = 0; i < n; ++i) { inPk[0] = juce::jmax (inPk[0], std::abs (l[i])); if (r) inPk[1] = juce::jmax (inPk[1], std::abs (r[i])); }

    chain.process (l, r, n, p, bypass, dryL, r ? dryR : nullptr);

    float outPk[2] = { 0.f, 0.f };
    for (int i = 0; i < n; ++i) { outPk[0] = juce::jmax (outPk[0], std::abs (l[i])); if (r) outPk[1] = juce::jmax (outPk[1], std::abs (r[i])); }

    const bool inputSrc = rp.source->load() > 0.5f;
    const float* ml = inputSrc ? dryL : l;
    const float* mr = r ? (inputSrc ? dryR : r) : nullptr;
    loud.process (ml, mr, n);
    stereo.process (ml, mr, n);
    spectrum.push (ml, mr, n);

    const float gr = bypass ? 0.f : chain.blockGrDb();
    if (juce::jmax (inPk[0], inPk[1]) > 0.001f) { grSum += gr; ++grBlocks; }

    // ---- publish
    for (int c = 0; c < 2; ++c) { ui.inPeak[c].store (inPk[c]); ui.outPeak[c].store (outPk[c]); }
    ui.grNow.store (bypass ? 0.f : chain.currentGrDb()); ui.grMax.store (gr);
    ui.momentary.store (loud.momentary()); ui.shortTerm.store (loud.shortTerm()); ui.integrated.store (loud.integrated());
    ui.lra.store (loud.range()); ui.maxMomentary.store (loud.maxMomentary()); ui.maxShort.store (loud.maxShortTerm());
    ui.truePeak.store (loud.truePeakDb()); ui.samplePeak.store (loud.samplePeakDb()); ui.plr.store (loud.plr());
    ui.avgGr.store (grBlocks > 0 ? (float) (grSum / (double) grBlocks) : 0.f);
    ui.corr.store (stereo.correlationFast()); ui.corrAll.store (stereo.correlation()); ui.monoLoss.store (stereo.monoLossDb());
    ui.width.store (stereo.widthPct()); ui.balance.store (stereo.balanceDb()); ui.lowSide.store (stereo.lowSideDb());
    ui.lowCorr.store (stereo.lowCorrelation()); ui.hasLow.store (stereo.hasLow() ? 1 : 0); ui.seconds.store (loud.seconds());
    const int gp = stereo.gonioWrite();
    if (gp != ui.gonioPos.load())
    {
        const float* g = stereo.gonioPoints();
        for (int i = 0; i < lm::StereoMeter::kGonio * 2; ++i) ui.gonio[(size_t) i].store (g[i], std::memory_order_relaxed);
        ui.gonioPos.store (gp);
    }
    const float* sl = spectrum.levels(); const float* sp = spectrum.peaks();
    for (int i = 0; i < UiData::kSpec; ++i) { ui.spec[(size_t) i].store (sl[i], std::memory_order_relaxed); ui.specPeak[(size_t) i].store (sp[i], std::memory_order_relaxed); }

    // ---- streaming preview: play the master at the level the chosen service would play it (meters stay un-normalised)
    {
        float targetG = 1.f;
        if (! bypass && rp.streampreview->load() > 0.5f && loud.seconds() >= 3.0)
        {
            const auto& pf = lm::streamPlatforms()[(size_t) juce::jlimit (0, (int) lm::streamPlatforms().size() - 1, (int) rp.streamplat->load())];
            const auto sr2 = lm::streamPreview (pf, loud.integrated(), loud.truePeakDb());
            if (sr2.valid) targetG = std::pow (10.f, sr2.gainDb / 20.f);
        }
        for (int i = 0; i < n; ++i)
        {
            streamGain += (targetG - streamGain) * streamCoef;
            l[i] *= streamGain; if (r) r[i] *= streamGain;
        }
    }

    colIn = juce::jmax (colIn, inPk[0], inPk[1]); colOut = juce::jmax (colOut, outPk[0], outPk[1]); colGr = juce::jmin (colGr, gr);
    colCount += n;
    while (colCount >= colLen)
    {
        const int pos = ui.histPos.load();
        ui.hIn[(size_t) (pos % UiData::kCols)].store (lm::linToDb (colIn));
        ui.hOut[(size_t) (pos % UiData::kCols)].store (lm::linToDb (colOut));
        ui.hGr[(size_t) (pos % UiData::kCols)].store (colGr);
        ui.histPos.store (pos + 1);
        colCount -= colLen; colIn = colOut = 0.f; colGr = 0.f;
    }
    secMom = juce::jmax (secMom, loud.momentary()); secTp = juce::jmax (secTp, loud.truePeakDb());
    loudCount += n;
    while (loudCount >= loudLen)
    {
        const int pos = ui.loudPos.load();
        ui.lMom[(size_t) (pos % UiData::kLoudCols)].store (secMom);
        ui.lShort[(size_t) (pos % UiData::kLoudCols)].store (loud.shortTerm());
        ui.lTp[(size_t) (pos % UiData::kLoudCols)].store (secTp);
        ui.loudPos.store (pos + 1);
        loudCount -= loudLen; secMom = -120.f; secTp = -120.f;
    }
}

lm::Measurements LimiterMetersProcessor::measurements() const
{
    lm::Measurements m;
    m.truePeakDb = ui.truePeak.load(); m.samplePeakDb = ui.samplePeak.load();
    m.integrated = ui.integrated.load(); m.shortTermMax = ui.maxShort.load(); m.lra = ui.lra.load(); m.plr = ui.plr.load();
    m.correlation = ui.corrAll.load(); m.monoLossDb = ui.monoLoss.load(); m.lowSideDb = ui.lowSide.load();
    m.lowCorrelation = ui.lowCorr.load(); m.widthPct = ui.width.load(); m.avgGrDb = ui.avgGr.load();
    m.seconds = ui.seconds.load(); m.hasLow = ui.hasLow.load() != 0;
    return m;
}

int LimiterMetersProcessor::targetIndex() const { return juce::jlimit (0, (int) lm::targets().size() - 1, (int) apvts.getRawParameterValue ("target")->load()); }
float LimiterMetersProcessor::targetLufs() const { const int i = targetIndex(); return i == (int) lm::targets().size() - 1 ? apvts.getRawParameterValue ("customlufs")->load() : lm::targets()[(size_t) i].lufs; }
float LimiterMetersProcessor::targetTp() const { const int i = targetIndex(); return i == (int) lm::targets().size() - 1 ? apvts.getRawParameterValue ("customtp")->load() : lm::targets()[(size_t) i].tp; }
int LimiterMetersProcessor::streamPlatformIndex() const { return juce::jlimit (0, (int) lm::streamPlatforms().size() - 1, (int) rp.streamplat->load()); }
float LimiterMetersProcessor::targetMaxLra() const { return lm::targets()[(size_t) targetIndex()].maxLra; }

void LimiterMetersProcessor::applyTarget()
{
    auto set = [this] (const char* id, float v)
    {
        if (auto* q = apvts.getParameter (id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (v)); q->endChangeGesture(); }
    };
    set ("ceiling", targetTp());
    const float integ = ui.integrated.load();
    if (integ > -69.f)
        set ("gain", juce::jlimit (-12.f, 36.f, apvts.getRawParameterValue ("gain")->load() + (targetLufs() - integ)));
    resetMeters();
}

// ---- presets & state
int LimiterMetersProcessor::getNumPrograms() { return (int) lmpresets::factoryPresets().size(); }
const juce::String LimiterMetersProcessor::getProgramName (int i) { return lmpresets::factoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void LimiterMetersProcessor::setCurrentProgram (int i) { applyFactory (i); }

void LimiterMetersProcessor::applyFactory (int i)
{
    auto& all = lmpresets::factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    undo.beginNewTransaction();
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (rp->paramID != "bypass") rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& kv : all[(size_t) i].values)
        if (auto* q = apvts.getParameter (kv.first)) q->setValueNotifyingHost (q->convertTo0to1 (kv.second));
    currentPreset = i; currentPresetName = all[(size_t) i].name;
    chainResetRequest = true;   // never touch the DSP state from the message thread
}

juce::File LimiterMetersProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Limiter and Meters").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray LimiterMetersProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.lmpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool LimiterMetersProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".lmpreset")); }
    return false;
}
bool LimiterMetersProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".lmpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    undo.beginNewTransaction();
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void LimiterMetersProcessor::toggleAB()
{
    abState[abSlot] = apvts.copyState();
    abSlot = 1 - abSlot;
    apvts.replaceState (abState[abSlot].createCopy());
}
void LimiterMetersProcessor::copyToOther()
{
    abState[1 - abSlot] = apvts.copyState();
}

void LimiterMetersProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void LimiterMetersProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* LimiterMetersProcessor::createEditor() { return new LimiterMetersEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LimiterMetersProcessor(); }
