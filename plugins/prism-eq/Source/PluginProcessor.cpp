#include "Presets.h"
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <chrono>

using namespace prism;

static juce::String floatsToString (const float* v, int n)
{
    juce::String s;
    for (int i = 0; i < n; ++i) s << juce::String (v[i], 3) << (i + 1 < n ? "," : "");
    return s;
}
static bool stringToFloats (const juce::String& s, float* v, int n)
{
    juce::StringArray t; t.addTokens (s, ",", "");
    if (t.size() != n) return false;
    for (int i = 0; i < n; ++i) v[i] = t[i].getFloatValue();
    return true;
}

PrismEqProcessor::PrismEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undo, "STATE", params::createLayout())
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [] { return (int) presets::factory().size(); };
    programs.name  = [] (int i) { return presets::factory()[(size_t) i].name; };
    programs.load  = [this] (int i)
    {
        presets::applyFactory (*this, i);
        apvts.state.setProperty ("presetName", presets::factory()[(size_t) i].name, nullptr);
    };
    pc.bind (apvts);
    for (auto& v : smartFit) v.store (0.f);
    for (auto& v : matchFit) v.store (0.f);
    for (auto& v : maskUi) v.store (0.f);
    instance = Registry::get().add ("");
    worker = std::thread ([this] { workerLoop(); });
}

PrismEqProcessor::~PrismEqProcessor()
{
    quitWorker = true;
    if (worker.joinable()) worker.join();
    Registry::get().remove (instance);
    cancelPendingUpdate();
}

bool PrismEqProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    if (l.getMainInputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::stereo() || sc == juce::AudioChannelSet::mono();
}

void PrismEqProcessor::prepareToPlay (double sr, int block)
{
    fs = sr;
    engine.prepare (sr, juce::jmax (64, block));
    analyzer.prepare (sr);
    // parameter snapshot buffers: sized here so processBlock never allocates
    lastRaw.assign ((size_t) kRawSize, 1e30f);
    raw.assign ((size_t) kRawSize, 0.f);
    setLatencySamples (engine.getLatency());
    lastLatency = engine.getLatency();
    dirtyAll = true;
}

void PrismEqProcessor::updateTrackProperties (const TrackProperties& p)
{
    if (p.name.has_value() && p.name->isNotEmpty() && Registry::get().getName (instance).rfind ("Instance ", 0) == 0)
        Registry::get().setName (instance, p.name->toStdString());
}

void PrismEqProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    auto mainBus = getBusBuffer (buffer, true, 0);
    if (mainBus.getNumChannels() < 2 || n == 0) return;

    // ---- parameters -> engine (only when something changed)
    if ((int) raw.size() != kRawSize || (int) lastRaw.size() != kRawSize) return;   // not prepared yet
    int k = 0;
    for (int i = 0; i < kBands; ++i)
    {
        const auto& s = pc.band[i];
        for (auto* a : { s.on, s.type, s.freq, s.gain, s.q, s.slope, s.place, s.dyn, s.thr, s.range, s.atk, s.rel, s.below, s.autoThr, s.sc }) raw[(size_t) k++] = a->load();
    }
    for (auto* a : { pc.out, pc.scale, pc.phase, pc.autogain, pc.solo, pc.bypass, pc.smOn, pc.smAmount, pc.mtOn, pc.mtAmount,
                     pc.spOn, pc.spAmount, pc.spDepth, pc.spThr, pc.spRange, pc.spAtk, pc.spRel, pc.spHp, pc.spLp, pc.spTarget, pc.spScMode }) raw[(size_t) k++] = a->load();
    while (k < kBands * kRawBands + 40) raw[(size_t) k++] = 0.f;
    for (int i = 0; i < kSpacerBands; ++i) raw[(size_t) k++] = pc.spBand[i]->load();
    for (int i = 0; i < W2Count; ++i) raw[(size_t) k++] = pc.w2[i]->load();
    const float smAmt = pc.smOn->load() > 0.5f ? pc.smAmount->load() * 0.01f : 0.f;
    const float mtAmt = pc.mtOn->load() > 0.5f ? pc.mtAmount->load() * 0.01f : 0.f;
    for (int i = 0; i < kSmartBands; ++i) raw[(size_t) k++] = smartFit[(size_t) i].load() * smAmt;
    for (int i = 0; i < kMatchBands; ++i) raw[(size_t) k++] = matchFit[(size_t) i].load() * mtAmt;
    if (raw != lastRaw)
    {
        std::copy (raw.begin(), raw.end(), lastRaw.begin());
        params::fillEngineParams (pc, ep);
        for (int i = 0; i < kSmartBands; ++i) ep.smartGain[i] = smartFit[(size_t) i].load() * smAmt;
        for (int i = 0; i < kMatchBands; ++i) ep.matchGain[i] = matchFit[(size_t) i].load() * mtAmt;
        engine.setParams (ep);
        if (engine.getLatency() != lastLatency) { lastLatency = engine.getLatency(); triggerAsyncUpdate(); }
    }

    float* L = mainBus.getWritePointer (0);
    float* R = mainBus.getWritePointer (1);

    const float* scL = nullptr; const float* scR = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() >= 1)
        {
            scL = sc.getReadPointer (0);
            scR = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : scL;
        }
    }
    scConnected = scL != nullptr;

    float ip = 0.f;
    for (int i = 0; i < n; ++i) ip = juce::jmax (ip, std::fabs (L[i]), std::fabs (R[i]));
    inPeak.store (juce::jmax (ip, inPeak.load() * 0.9f));
    analyzer.push (AnalyzerCore::Pre, L, R, n);
    if (scL) analyzer.push (AnalyzerCore::Sc, scL, scR, n);

    engine.process (L, R, n, scL, scR);

    float op = 0.f;
    for (int i = 0; i < n; ++i) op = juce::jmax (op, std::fabs (L[i]), std::fabs (R[i]));
    outPeak.store (juce::jmax (op, outPeak.load() * 0.9f));
    analyzer.push (AnalyzerCore::Post, L, R, n);
}

// ---------------------------------------------------------------- worker: analyzer, smart, registry
void PrismEqProcessor::workerLoop()
{
    int tick = 0;
    while (! quitWorker.load())
    {
        std::this_thread::sleep_for (std::chrono::milliseconds (25));
        static const int fftSizes[] = { 2048, 4096, 8192, 16384 };
        static const float taus[] = { 0.45f, 0.22f, 0.10f, 0.04f };
        if (! freeze) analyzer.update (fftSizes[juce::jlimit (0, 3, anaRes.load())], taus[juce::jlimit (0, 3, anaSpeed.load())]);
        if (captureEnded.exchange (false)) { /* handled in endCapture on the message thread */ }
        if (dirtyAll.exchange (false) || (tick % 40 == 0 && pc.smGroup->load() > 0.5f)) recompute();
        if (tick % 4 == 0) { exportToRegistry(); updateMaskingMap(); }
        ++tick;
    }
}

void PrismEqProcessor::recompute()
{
    const juce::SpinLock::ScopedLockType sl (curveLock);
    SmartSettings st;
    st.profile = (int) pc.smProfile->load(); st.genre = (int) pc.smGenre->load(); st.amount = 1.f;
    st.group = pc.smGroup->load() > 0.5f && (int) pc.grp->load() > 0; st.unmask = pc.smUnmask->load() * 0.01f;
    std::vector<std::array<float, kLearnBands>> others;
    if (st.group)
    {
        const int g = (int) pc.grp->load(), pr = (int) pc.prio->load();
        for (auto& o : Registry::get().snapshot())
            if (o != instance && o->group.load() == g && o->active.load() && (o->priority.load() > pr || (o->priority.load() == pr && o->id < instance->id)))
            {
                std::array<float, kLearnBands> a;
                for (int b = 0; b < kLearnBands; ++b) a[(size_t) b] = o->level[b].load();
                others.push_back (a);
            }
    }
    std::vector<const float*> ptrs; for (auto& o : others) ptrs.push_back (o.data());
    if (smartHas)
    {
        smartCorrection (smartLearned, st, smartCorr, ptrs);
        float g[kSmartBands];
        fitBank ([] (int i) { return smartCenter (i); }, kSmartBands, kSmartQ, [this] (double f) { return curveAt (smartCorr, f); }, g, 14.0);
        for (int i = 0; i < kSmartBands; ++i) smartFit[(size_t) i].store (g[i]);
    }
    else { for (auto& c : smartCorr) c = 0; for (auto& v : smartFit) v.store (0.f); }
    if (matchHasSrc && matchHasRef)
    {
        matchCurve (matchSrc, matchRef, 1.f, pc.mtSmooth->load() * 0.01f, matchCorr);
        float g[kMatchBands];
        fitBank ([] (int i) { return matchCenter (i); }, kMatchBands, kMatchQ, [this] (double f) { return curveAt (matchCorr, f); }, g, 16.0);
        for (int i = 0; i < kMatchBands; ++i) matchFit[(size_t) i].store (g[i]);
    }
    else { for (auto& c : matchCorr) c = 0; for (auto& v : matchFit) v.store (0.f); }
}

void PrismEqProcessor::exportToRegistry()
{
    float st[kLearnBands];
    analyzer.getShortTerm (st);
    for (int b = 0; b < kLearnBands; ++b) instance->level[b].store (st[b]);
    EngineParams p; params::fillEngineParams (pc, p);
    float gains[kSlots];
    for (int s = 0; s < kSlots; ++s) gains[s] = engine.getSlotGainDb (s);
    for (int b = 0; b < kLearnBands; ++b) instance->curve[b].store ((float) totalResponseDb (p, gains, learnCenter (b), juce::jmax (8000.0, fs.load()), false));
    instance->group.store ((int) pc.grp->load());
    instance->priority.store ((int) pc.prio->load());
}

void PrismEqProcessor::updateMaskingMap()
{
    const bool grpOnly = (int) pc.w2[MkScope]->load() == 0;
    const int g = (int) pc.grp->load();
    std::vector<MaskOther> others;
    for (auto& o : Registry::get().snapshot())
    {
        if (o == instance || ! o->active.load()) continue;
        if (grpOnly && (g == 0 || o->group.load() != g)) continue;
        MaskOther m; m.priority = o->priority.load();
        bool any = false;
        for (int b = 0; b < kLearnBands; ++b) { m.level[(size_t) b] = o->level[b].load(); any = any || m.level[(size_t) b] > -85.f; }
        if (any) others.push_back (m);
    }
    float own[kLearnBands], mask[kLearnBands];
    for (int b = 0; b < kLearnBands; ++b) own[b] = instance->level[b].load();
    computeMaskingMap (own, (int) pc.prio->load(), others, mask);
    for (int b = 0; b < kLearnBands; ++b)
    {
        const float prev = maskUi[(size_t) b].load();
        maskUi[(size_t) b].store (prev + (mask[b] - prev) * 0.35f);       // light smoothing so the map is readable
    }
    maskSources.store ((int) others.size());
}

int PrismEqProcessor::applyMaskCuts()
{
    float mask[kLearnBands];
    getMaskingMap (mask);
    auto cuts = suggestMaskCuts (mask, (int) pc.w2[MkBands]->load(), pc.w2[MkDepth]->load());
    auto setP = [this] (const juce::String& id, float realValue)
    {
        if (auto* p = apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (realValue)); p->endChangeGesture(); }
    };
    int written = 0;
    undo.beginNewTransaction ("Masking cuts");
    for (auto& b : cuts)
    {
        int slot = -1;
        for (int i = 0; i < kBands; ++i) if (pc.band[i].on->load() < 0.5f) { slot = i; break; }
        if (slot < 0) break;
        setP (params::bid (slot, "type"), (float) (int) BandType::Bell);
        setP (params::bid (slot, "freq"), b.freq); setP (params::bid (slot, "gain"), b.gainDb); setP (params::bid (slot, "q"), b.q);
        setP (params::bid (slot, "place"), 0.f); setP (params::bid (slot, "dyn"), 0.f);
        setP (params::bid (slot, "on"), 1.f);
        ++written;
    }
    return written;
}

void PrismEqProcessor::beginCapture (Capture c, bool fromSidechain)
{
    if (c == CapNone) return;
    capture.store (c);
    analyzer.startLearn (fromSidechain ? 1 : 0);
}

void PrismEqProcessor::endCapture()
{
    const Capture c = capture.exchange (CapNone);
    analyzer.stopLearn();
    if (c == CapNone) return;
    float db[kLearnBands];
    if (analyzer.getLearned (db))
    {
        {
            const juce::SpinLock::ScopedLockType sl (curveLock);
            if (c == CapSmart) { std::copy (db, db + kLearnBands, smartLearned); smartHas = true; }
            else if (c == CapMatchSource) { std::copy (db, db + kLearnBands, matchSrc); matchHasSrc = true; }
            else if (c == CapMatchRef) { std::copy (db, db + kLearnBands, matchRef); matchHasRef = true; }
        }
        saveExtraState();
        dirtyAll = true;
    }
}

void PrismEqProcessor::clearSmart() { { const juce::SpinLock::ScopedLockType sl (curveLock); smartHas = false; } saveExtraState(); dirtyAll = true; }
void PrismEqProcessor::clearMatch() { { const juce::SpinLock::ScopedLockType sl (curveLock); matchHasSrc = matchHasRef = false; } saveExtraState(); dirtyAll = true; }

void PrismEqProcessor::getSmartCurve (double* out) const
{
    const juce::SpinLock::ScopedLockType sl (curveLock);
    const double a = pc.smOn->load() > 0.5f ? pc.smAmount->load() * 0.01 : 0.0;
    for (int b = 0; b < kLearnBands; ++b) out[b] = smartHas ? smartCorr[b] * a : 0.0;
}
void PrismEqProcessor::getMatchCurve (double* out) const
{
    const juce::SpinLock::ScopedLockType sl (curveLock);
    const double a = pc.mtOn->load() > 0.5f ? pc.mtAmount->load() * 0.01 : 0.0;
    for (int b = 0; b < kLearnBands; ++b) out[b] = (matchHasSrc && matchHasRef) ? matchCorr[b] * a : 0.0;
}

int PrismEqProcessor::applySuggestions (bool fromMatch)
{
    double corr[kLearnBands];
    {
        const juce::SpinLock::ScopedLockType sl (curveLock);
        const double a = fromMatch ? pc.mtAmount->load() * 0.01 : pc.smAmount->load() * 0.01;
        for (int b = 0; b < kLearnBands; ++b) corr[b] = (fromMatch ? matchCorr[b] : smartCorr[b]) * a;
    }
    auto sug = suggestBands (corr, fromMatch ? 8 : 6);
    int written = 0;
    auto setP = [this] (const juce::String& id, float realValue)
    {
        if (auto* p = apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (realValue)); p->endChangeGesture(); }
    };
    undo.beginNewTransaction ("Suggest bands");
    for (auto& b : sug)
    {
        int slot = -1;
        for (int i = 0; i < kBands; ++i) if (pc.band[i].on->load() < 0.5f) { slot = i; break; }
        if (slot < 0) break;
        setP (params::bid (slot, "type"), (float) (int) b.type);
        setP (params::bid (slot, "freq"), b.freq);
        setP (params::bid (slot, "gain"), b.gainDb);
        setP (params::bid (slot, "q"), b.q);
        setP (params::bid (slot, "slope"), (float) b.slope);
        setP (params::bid (slot, "place"), 0.f);
        setP (params::bid (slot, "dyn"), 0.f);
        setP (params::bid (slot, "on"), 1.f);
        ++written;
    }
    return written;
}

void PrismEqProcessor::setInstanceName (const juce::String& n) { Registry::get().setName (instance, n.toStdString()); }

// ---------------------------------------------------------------- state
void PrismEqProcessor::saveExtraState()
{
    auto& s = apvts.state;
    const juce::SpinLock::ScopedLockType sl (curveLock);
    s.setProperty ("smartHas", smartHas, nullptr);
    s.setProperty ("smartData", smartHas ? floatsToString (smartLearned, kLearnBands) : juce::String(), nullptr);
    s.setProperty ("matchSrc", matchHasSrc ? floatsToString (matchSrc, kLearnBands) : juce::String(), nullptr);
    s.setProperty ("matchRef", matchHasRef ? floatsToString (matchRef, kLearnBands) : juce::String(), nullptr);
}

void PrismEqProcessor::loadExtraState()
{
    auto& s = apvts.state;
    {
        const juce::SpinLock::ScopedLockType sl (curveLock);
        smartHas = stringToFloats (s.getProperty ("smartData").toString(), smartLearned, kLearnBands);
        matchHasSrc = stringToFloats (s.getProperty ("matchSrc").toString(), matchSrc, kLearnBands);
        matchHasRef = stringToFloats (s.getProperty ("matchRef").toString(), matchRef, kLearnBands);
    }
    dirtyAll = true;
}

void PrismEqProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    saveExtraState();
    auto& s = apvts.state;
    s.setProperty ("name", getInstanceName(), nullptr);
    s.setProperty ("anaMode", anaMode, nullptr); s.setProperty ("anaRes", anaRes.load(), nullptr); s.setProperty ("anaSpeed", anaSpeed.load(), nullptr);
    s.setProperty ("anaTilt", anaTilt, nullptr); s.setProperty ("anaRange", anaRange, nullptr); s.setProperty ("dbRange", dbRange, nullptr);
    s.setProperty ("piano", pianoOn, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void PrismEqProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto v = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (v);
            auto& s = apvts.state;
            anaMode = (int) s.getProperty ("anaMode", 3); anaRes = (int) s.getProperty ("anaRes", 2); anaSpeed = (int) s.getProperty ("anaSpeed", 2);
            anaTilt = (int) s.getProperty ("anaTilt", 1); anaRange = (int) s.getProperty ("anaRange", 1); dbRange = (int) s.getProperty ("dbRange", 2);
            pianoOn = (bool) s.getProperty ("piano", true);
            const juce::String nm = s.getProperty ("name").toString();
            if (nm.isNotEmpty()) setInstanceName (nm);
            loadExtraState();
        }
}

void PrismEqProcessor::applyPresetState (const juce::ValueTree& v)
{
    // keep instance specific bits (name), replace every parameter + learned data
    auto keepName = getInstanceName();
    apvts.replaceState (v);
    setInstanceName (keepName);
    loadExtraState();
}

void PrismEqProcessor::copyAB (int from, int to) { saveExtraState(); abState[to] = apvts.copyState(); (void) from; }
void PrismEqProcessor::switchAB()
{
    saveExtraState();
    abState[abSlot] = apvts.copyState();
    abSlot = 1 - abSlot;
    if (! abState[abSlot].isValid()) abState[abSlot] = abState[1 - abSlot].createCopy();
    applyPresetState (abState[abSlot]);
}

juce::AudioProcessorEditor* PrismEqProcessor::createEditor() { return new PrismEqEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrismEqProcessor(); }
