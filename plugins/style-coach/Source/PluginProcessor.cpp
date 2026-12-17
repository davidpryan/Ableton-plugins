#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

//==============================================================================
/** Pops the audio the processor pushed and runs the analysis off the audio thread. */
class StyleCoachProcessor::AnalysisThread : public juce::Thread
{
public:
    explicit AnalysisThread (StyleCoachProcessor& p) : juce::Thread ("Style Coach analysis"), owner (p)
    {
        L.resize (8192); R.resize (8192);
    }

    std::atomic<double> wantedRate { 48000.0 };

    void run() override
    {
        double rate = 0;
        auto lastPublish = juce::Time::getMillisecondCounterHiRes();
        double lastHistory = 0;
        while (! threadShouldExit())
        {
            const double want = wantedRate.load();
            if (std::abs (want - rate) > 0.5) { rate = want; analyzer.prepare (rate); meter.prepare (rate); hist.clear(); lastHistory = 0; clearEnergy(); }
            if (owner.resetRequested.exchange (false)) { analyzer.reset(); meter.reset(); hist.clear(); lastHistory = 0; clearEnergy(); }

            int got = 0;
            while ((got = owner.ring.pop (L.data(), R.data(), (int) L.size())) > 0 && ! threadShouldExit())
            {
                analyzer.process (L.data(), R.data(), got);
                slices.clear();
                meter.process (L.data(), R.data(), got, slices);
                if (! slices.empty())
                {
                    const auto recent = analyzer.snapshot (true);
                    const auto target = owner.selectedStyleTarget();
                    const juce::ScopedLock sl (owner.energyLock);
                    for (auto& slc : slices) { owner.energyMap.add (slc); owner.alertEngine.add (slc, recent, target); }
                    ++owner.energyVer;
                }
                const double secs = analyzer.secondsAnalysed();
                while (secs - lastHistory >= 0.1)
                {
                    lastHistory += 0.1;
                    hist.push_back ((float) analyzer.snapshot (true).shortTerm);
                    if (hist.size() > 300) hist.erase (hist.begin());
                }
            }

            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (now - lastPublish > 100)
            {
                lastPublish = now;
                const auto a = analyzer.snapshot (false), b = analyzer.snapshot (true);
                {
                    const juce::SpinLock::ScopedLockType sl (owner.snapLock);
                    owner.snapLong = a; owner.snapRecent = b; owner.history = hist;
                }
                owner.mixLufsLong = (float) a.integrated;
                owner.mixLufsRecent = (float) b.integrated;
            }
            wait (20);
        }
    }

private:
    void clearEnergy()
    {
        const juce::ScopedLock sl (owner.energyLock);
        owner.energyMap.reset();
        owner.alertEngine.reset();
        ++owner.energyVer;
    }

    StyleCoachProcessor& owner;
    sc::Analyzer analyzer;
    sc::SliceMeter meter;
    std::vector<sc::Slice> slices;
    std::vector<float> L, R, hist;
};

//==============================================================================
StyleCoachProcessor::StyleCoachProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "StyleCoach", sc::createLayout()),
      presets (apvts)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return (int) presets.factory().size(); };
    programs.name  = [this] (int i) { return presets.factory()[(size_t) i].name; };
    programs.load  = [this] (int i) { presets.apply (presets.factory()[(size_t) i]); };
    programs.currentIndex = [this]
    {
        const auto& f = presets.factory();
        for (size_t i = 0; i < f.size(); ++i)
            if (f[i].name == presets.currentName) return (int) i;
        return -1;
    };
    for (int i = 0; i < sc::kNumParams; ++i) raw[(size_t) i] = apvts.getRawParameterValue (sc::kParamDefs[i].id);
    ring.prepare (1 << 18);
    analysis = std::make_unique<AnalysisThread> (*this);
    analysis->startThread (juce::Thread::Priority::low);
}

StyleCoachProcessor::~StyleCoachProcessor()
{
    analysis->signalThreadShouldExit();
    analysis->notify();
    analysis->stopThread (4000);
}

bool StyleCoachProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == out;
}

void StyleCoachProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    analysis->wantedRate = sr;
    resetRequested = true;
    references.setSampleRate (sr);
    refBuffer.setSize (2, std::max (1, samplesPerBlock), false, true, true);
    refGain.reset (sr, 0.25); refGain.setCurrentAndTargetValue (1.0f);
    refMix.reset (sr, 0.03);  refMix.setCurrentAndTargetValue (0.0f);
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
        {
            listenLp[c][s].lowPass (sr, sc::kWidthSplitLowHz);
            listenHp[c][s].highPass (sr, std::min (sc::kWidthSplitHighHz, sr * 0.45));
            listenBandHp[c][s].highPass (sr, sc::kWidthSplitLowHz);
            listenBandLp[c][s].lowPass (sr, std::min (sc::kWidthSplitHighHz, sr * 0.45));
            listenLp[c][s].reset(); listenHp[c][s].reset(); listenBandHp[c][s].reset(); listenBandLp[c][s].reset();
        }
}

void StyleCoachProcessor::setParam (int idx, float value)
{
    if (auto* p = apvts.getParameter (sc::kParamDefs[idx].id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

//==============================================================================
void StyleCoachProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = std::min (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n <= 0 || numCh == 0) return;

    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) playing = pos->getIsPlaying();
    if (playing && ! wasPlaying && param (sc::pResetOnPlay) != 0) resetRequested = true;
    wasPlaying = playing;

    // 1. analyse what comes in (always your mix, whatever you're monitoring)
    ring.push (buffer.getReadPointer (0), numCh > 1 ? buffer.getReadPointer (1) : nullptr, n);

    if (param (sc::pBypass) != 0)
    {
        monitorRef = false;
        refMix.setCurrentAndTargetValue (0.0f);
        renderReference (refBuffer, n, playing, true);
        return;
    }

    // 2. reference A/B
    if (refBuffer.getNumSamples() < n) refBuffer.setSize (2, n, false, false, true);
    const bool wantRef = param (sc::pMonitor) == 1;
    refMix.setTargetValue (wantRef ? 1.0f : 0.0f);
    const bool needRender = wantRef || refMix.isSmoothing() || refMix.getCurrentValue() > 0.0f;
    renderReference (refBuffer, n, playing, ! needRender);
    monitorRef = wantRef;

    if (needRender)
    {
        auto* L = buffer.getWritePointer (0);
        auto* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
        const auto* rl = refBuffer.getReadPointer (0);
        const auto* rr = refBuffer.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float g = refMix.getNextValue();
            if (R != nullptr)
            {
                L[i] = L[i] * (1.0f - g) + rl[i] * g;
                R[i] = R[i] * (1.0f - g) + rr[i] * g;
            }
            else L[i] = L[i] * (1.0f - g) + 0.5f * (rl[i] + rr[i]) * g;
        }
    }

    // 3. listen modes
    const int listen = param (sc::pListen);
    if (listen != lastListen)
    {
        for (auto* arr : { &listenLp, &listenHp, &listenBandLp, &listenBandHp })
            for (auto& ch : *arr) for (auto& b : ch) b.reset();
        lastListen = listen;
    }
    if (listen != 0 && numCh == 2) applyListen (buffer, listen);
}

void StyleCoachProcessor::renderReference (juce::AudioBuffer<float>& out, int n, bool hostPlaying, bool advanceOnly)
{
    if (! advanceOnly) out.clear (0, n);
    const int slot = param (sc::pRefSlot);
    const bool follow = param (sc::pFollow) != 0;
    const bool loop = param (sc::pLoop) != 0;
    const bool advance = ! follow || hostPlaying;

    const juce::SpinLock::ScopedTryLockType tl (references.renderLock);
    if (! tl.isLocked()) return;
    auto* t = references.trackForAudio (slot);
    if (t == nullptr) { refPosSec = 0; return; }

    const int len = t->audio.getNumSamples();
    int a = 0, b = len;
    if (loop)
    {
        a = juce::jlimit (0, len, (int) (references.regionStartSec (slot) * t->sampleRate));
        b = juce::jlimit (a, len, (int) (references.regionEndSec (slot) * t->sampleRate));
        if (b - a < (int) (t->sampleRate * 0.5)) { a = 0; b = len; }
    }
    const double seek = seekRequest.exchange (-1.0);
    if (seek >= 0) refPos = seek * t->sampleRate;
    if (refPos < a || refPos >= b) refPos = a;

    // level match: bring the reference to your mix's loudness
    float gainDb = paramF (sc::pRefTrim);
    if (param (sc::pLevelMatch) != 0)
    {
        const float mix = param (sc::pWindow) == 1 ? mixLufsRecent.load() : mixLufsLong.load();
        const float ref = references.getMatchLufs (slot);
        if (mix > -70.f && ref > -70.f) gainDb += juce::jlimit (-30.f, 30.f, mix - ref);
    }
    refGainDb = gainDb;
    refGain.setTargetValue (juce::Decibels::decibelsToGain (gainDb));

    if (! advance)
    {
        refPosSec = refPos / t->sampleRate;
        return;
    }
    if (advanceOnly)
    {
        refPos += n;
        while (refPos >= b) refPos = a + (refPos - b);
        refGain.skip (n);
        refPosSec = refPos / t->sampleRate;
        return;
    }

    const auto* sl = t->audio.getReadPointer (0);
    const auto* sr2 = t->audio.getReadPointer (1);
    auto* dl = out.getWritePointer (0);
    auto* dr = out.getWritePointer (1);
    const int fade = std::max (1, (int) (t->sampleRate * 0.005));   // 5 ms fades at the loop edges
    int p = (int) refPos;
    for (int i = 0; i < n; ++i)
    {
        const float g = refGain.getNextValue();
        const float env = (float) std::min ({ 1.0, (double) (p - a) / fade, (double) (b - p) / fade });
        dl[i] = sl[p] * g * env;
        dr[i] = sr2[p] * g * env;
        if (++p >= b) p = a;
    }
    refPos = p;
    refPosSec = refPos / t->sampleRate;
}

void StyleCoachProcessor::applyListen (juce::AudioBuffer<float>& buf, int mode)
{
    const int n = buf.getNumSamples();
    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        double l = L[i], r = R[i];
        switch (mode)
        {
            case 1: { const double m = 0.5 * (l + r); l = r = m; break; }
            case 2: { const double s = 0.5 * (l - r); l = s; r = -s; break; }
            case 3: l = listenLp[0][1].process (listenLp[0][0].process (l)); r = listenLp[1][1].process (listenLp[1][0].process (r)); break;
            case 4:
                l = listenBandLp[0][1].process (listenBandLp[0][0].process (listenBandHp[0][1].process (listenBandHp[0][0].process (l))));
                r = listenBandLp[1][1].process (listenBandLp[1][0].process (listenBandHp[1][1].process (listenBandHp[1][0].process (r))));
                break;
            case 5: l = listenHp[0][1].process (listenHp[0][0].process (l)); r = listenHp[1][1].process (listenHp[1][0].process (r)); break;
            default: break;
        }
        L[i] = (float) l; R[i] = (float) r;
    }
}

//==============================================================================
sc::Snapshot StyleCoachProcessor::mixSnapshot() const
{
    const juce::SpinLock::ScopedLockType sl (snapLock);
    return param (sc::pWindow) == 1 ? snapRecent : snapLong;
}

std::vector<float> StyleCoachProcessor::loudnessHistory() const
{
    const juce::SpinLock::ScopedLockType sl (snapLock);
    return history;
}

const sc::GenreTemplate* StyleCoachProcessor::activeTemplate() const
{
    const int choice = param (sc::pTemplate);
    if (choice == 1) return nullptr;
    const auto& all = sc::genreTemplates();
    int idx = choice >= 2 ? choice - 2 : sc::templateForTarget (param (sc::pTarget));
    if (idx < 0 || idx >= (int) all.size()) return nullptr;
    return &all[(size_t) idx];
}

sc::ArrangementReport StyleCoachProcessor::arrangementReport() const
{
    const auto* t = activeTemplate();
    const int tpl = t != nullptr ? (int) (t - sc::genreTemplates().data()) : -1;
    const juce::ScopedLock sl (energyLock);
    const int ver = energyVer.load();
    if (ver != cachedVer || tpl != cachedTemplate)
    {
        cachedReport = energyMap.report (t);
        cachedVer = ver; cachedTemplate = tpl;
    }
    return cachedReport;
}

sc::AlertEngine StyleCoachProcessor::alerts() const
{
    const juce::ScopedLock sl (energyLock);
    return alertEngine;
}

sc::Target StyleCoachProcessor::selectedStyleTarget() const
{
    const int idx = param (sc::pTarget);
    const auto& all = sc::builtInTargets();
    if (idx < (int) all.size()) return all[(size_t) idx];
    const juce::ScopedLock sl (customLock);
    if (customValid) return customTarget;
    auto t = all[0];
    t.name = "Custom (not built yet, using Pop)";
    return t;
}

bool StyleCoachProcessor::referenceSnapshot (sc::Snapshot& out, juce::String& name) const
{
    const int slot = param (sc::pRefSlot);
    auto t = references.get (slot);
    if (t == nullptr) return false;
    name = t->name;
    if (param (sc::pLoop) != 0 && references.getRegionSnapshot (slot, out)) return out.valid;
    out = t->full;
    return out.valid;
}

sc::Target StyleCoachProcessor::currentTarget() const
{
    if (param (sc::pCompareTo) == 1)
    {
        sc::Snapshot r; juce::String name;
        if (referenceSnapshot (r, name)) return sc::targetFromReference (r, name.toStdString());
    }
    return selectedStyleTarget();
}

sc::AdvisorInput StyleCoachProcessor::advisorInput() const
{
    sc::AdvisorInput in;
    in.mix = mixSnapshot();
    in.target = currentTarget();
    in.stage = param (sc::pStage) == 1 ? sc::Stage::Master : sc::Stage::Mix;
    in.loudnessGoal = sc::goalLufs (param (sc::pGoal), selectedStyleTarget().lufs);
    juce::String name;
    in.hasReference = referenceSnapshot (in.reference, name);
    in.referenceName = name.toStdString();
    if (param (sc::pCompareTo) == 1) in.hasReference = false;   // already the target
    return in;
}

void StyleCoachProcessor::setCustomTarget (const sc::Target& t)
{
    const juce::ScopedLock sl (customLock);
    customTarget = t; customTarget.custom = true; customValid = true;
}

bool StyleCoachProcessor::hasCustomTarget() const { const juce::ScopedLock sl (customLock); return customValid; }
sc::Target StyleCoachProcessor::getCustomTarget() const { const juce::ScopedLock sl (customLock); return customTarget; }

juce::String StyleCoachProcessor::analysisJson() const
{
    const auto in = advisorInput();
    const auto& m = in.mix; const auto& t = in.target;
    auto r1 = [] (double v) { return juce::var (std::round (v * 10.0) / 10.0); };
    auto o = [] { return new juce::DynamicObject(); };

    auto* root = o();
    root->setProperty ("stage", in.stage == sc::Stage::Master ? "mastering" : "mixing");
    root->setProperty ("analysisWindow", param (sc::pWindow) == 1 ? "last 10 seconds" : "long-term since reset");
    root->setProperty ("secondsAnalysed", r1 (m.seconds));
    if (! m.valid) root->setProperty ("note", "Not enough audio analysed yet (needs 3 s).");

    auto* loud = o();
    loud->setProperty ("integratedLUFS", r1 (m.integrated));
    loud->setProperty ("shortTermLUFS", r1 (m.shortTerm));
    loud->setProperty ("maxShortTermLUFS", r1 (m.maxShortTerm));
    loud->setProperty ("loudnessRangeLU", r1 (m.lra));
    loud->setProperty ("truePeakDBTP", r1 (m.truePeak));
    loud->setProperty ("samplePeakDBFS", r1 (m.samplePeak));
    loud->setProperty ("plrDB", r1 (m.plr));
    loud->setProperty ("crestDB", r1 (m.crest));
    loud->setProperty ("clipsPerMinute", r1 (m.clipsPerMinute));
    loud->setProperty ("loudnessGoalLUFS", r1 (in.loudnessGoal));
    root->setProperty ("loudness", juce::var (loud));

    auto* st = o();
    st->setProperty ("widthPercentOverall", r1 (m.widthAll));
    st->setProperty ("widthPercentLowUnder150Hz", r1 (m.width[0]));
    st->setProperty ("widthPercentMid", r1 (m.width[1]));
    st->setProperty ("widthPercentHighOver4k", r1 (m.width[2]));
    st->setProperty ("correlation", juce::var (std::round (m.correlation * 100.0) / 100.0));
    st->setProperty ("lowBandCorrelation", juce::var (std::round (m.lowCorrelation * 100.0) / 100.0));
    root->setProperty ("stereo", juce::var (st));

    auto* tg = o();
    tg->setProperty ("name", juce::String (t.name));
    tg->setProperty ("kind", juce::String (t.category));
    tg->setProperty ("description", juce::String (t.description));
    tg->setProperty ("typicalMasterLUFS", r1 (t.lufs));
    tg->setProperty ("plrRange", juce::String (t.plrLo, 1) + " to " + juce::String (t.plrHi, 1));
    tg->setProperty ("widthRangePercent", juce::String (juce::roundToInt (t.widthLo)) + " to " + juce::String (juce::roundToInt (t.widthHi)));
    tg->setProperty ("lowWidthMaxPercent", r1 (t.lowWidthMax));
    root->setProperty ("target", juce::var (tg));

    {
        const auto rep = arrangementReport();
        auto* ar = o();
        ar->setProperty ("secondsPlayed", r1 (rep.seconds));
        if (rep.valid)
        {
            ar->setProperty ("energyRange0to100", r1 (rep.range));
            ar->setProperty ("peakAtSeconds", r1 (rep.peakTime));
            if (auto* gt = activeTemplate())
            {
                ar->setProperty ("genreTemplate", juce::String (gt->name));
                ar->setProperty ("templateMatch0to100", r1 (rep.match));
            }
            juce::Array<juce::var> secs;
            for (auto& sec : rep.sections)
            {
                auto* so = o();
                so->setProperty ("fromSeconds", r1 (sec.start));
                so->setProperty ("toSeconds", r1 (sec.end));
                so->setProperty ("energy", r1 (sec.energy));
                so->setProperty ("level", juce::String (sec.label));
                secs.add (juce::var (so));
            }
            ar->setProperty ("sections", secs);
        }
        juce::Array<juce::var> tt;
        for (auto& t2 : rep.tips) tt.add (juce::String (t2.title));
        ar->setProperty ("arrangementNotes", tt);
        root->setProperty ("arrangement", juce::var (ar));

        const auto al = alerts();
        juce::Array<juce::var> list;
        for (int k = 0; k < sc::kNumAlerts; ++k)
        {
            const auto& a = al.states()[(size_t) k];
            if (a.count == 0) continue;
            auto* ao = o();
            ao->setProperty ("alert", juce::String (sc::alertInfo (k).name));
            ao->setProperty ("activeNow", a.active);
            ao->setProperty ("occurrences", a.count);
            ao->setProperty ("lastSeenAtSeconds", r1 (a.lastTime));
            ao->setProperty ("detail", juce::String (a.detail));
            list.add (juce::var (ao));
        }
        root->setProperty ("mixAlerts", list);
    }

    juce::Array<juce::var> broad;
    for (int g = 0; g < sc::kNumBroad; ++g)
    {
        auto* b = o();
        b->setProperty ("band", juce::String (sc::broadName (g)));
        b->setProperty ("mixDB", r1 (m.broad[(size_t) g]));
        b->setProperty ("targetDB", r1 (t.broad[(size_t) g]));
        b->setProperty ("diffVsTarget", r1 (m.broad[(size_t) g] - t.broad[(size_t) g]));
        b->setProperty ("tolerance", r1 (t.broadTol));
        broad.add (juce::var (b));
    }
    root->setProperty ("broadBands", broad);

    juce::Array<juce::var> bands;
    for (int i = 1; i < sc::kNumBands - 1; ++i)
    {
        auto* b = o();
        b->setProperty ("hz", juce::String (sc::bandLabel (i)));
        b->setProperty ("diffVsTarget", r1 (m.bands[(size_t) i] - t.curve[(size_t) i]));
        b->setProperty ("tolerance", r1 (t.tol[(size_t) i]));
        bands.add (juce::var (b));
    }
    root->setProperty ("thirdOctaveBands", bands);

    if (in.hasReference)
    {
        auto* rf = o();
        const auto& r = in.reference;
        rf->setProperty ("name", juce::String (in.referenceName));
        rf->setProperty ("integratedLUFS", r1 (r.integrated));
        rf->setProperty ("truePeakDBTP", r1 (r.truePeak));
        rf->setProperty ("plrDB", r1 (r.plr));
        rf->setProperty ("widthPercentOverall", r1 (r.widthAll));
        juce::Array<juce::var> rb;
        for (int g = 0; g < sc::kNumBroad; ++g) rb.add (r1 (m.broad[(size_t) g] - r.broad[(size_t) g]));
        rf->setProperty ("broadBandDiffMixMinusRef", rb);
        root->setProperty ("reference", juce::var (rf));
    }

    juce::Array<juce::var> tips;
    for (auto& tp : sc::advise (in))
    {
        auto* x = o();
        x->setProperty ("severity", juce::String (sc::severityName (tp.severity)));
        x->setProperty ("area", juce::String (tp.area));
        x->setProperty ("title", juce::String (tp.title));
        tips.add (juce::var (x));
    }
    root->setProperty ("pluginTips", tips);
    return juce::JSON::toString (juce::var (root), true);
}

//==============================================================================
void StyleCoachProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.currentName, nullptr);
    state.setProperty ("presetCategory", presets.currentCategory, nullptr);
    state.removeChild (state.getChildWithName ("References"), nullptr);
    state.appendChild (references.toState(), nullptr);
    {
        const juce::ScopedLock sl (customLock);
        state.setProperty ("customTarget", customValid ? juce::String (customTarget.serialise()) : juce::String(), nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void StyleCoachProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            presets.currentName = vt.getProperty ("presetName", "Init").toString();
            presets.currentCategory = vt.getProperty ("presetCategory", "").toString();
            const auto refs = vt.getChildWithName ("References").createCopy();
            const auto custom = vt.getProperty ("customTarget").toString();
            vt.removeChild (vt.getChildWithName ("References"), nullptr);
            apvts.replaceState (vt);
            {
                sc::Target t;
                const juce::ScopedLock sl (customLock);
                customValid = custom.isNotEmpty() && sc::Target::deserialise (custom.toStdString(), t);
                if (customValid) customTarget = t;
            }
            if (refs.isValid()) references.fromState (refs);
        }
}

juce::AudioProcessorEditor* StyleCoachProcessor::createEditor() { return new StyleCoachEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StyleCoachProcessor(); }
