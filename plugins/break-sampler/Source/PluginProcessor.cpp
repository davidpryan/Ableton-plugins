#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout BreakSamplerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto attrs = [] { return juce::AudioParameterFloatAttributes(); };

    // The first eight appear first in Live's Configure mode and on Push.
    l.add (std::make_unique<APF> (id ("bits"), "Bits", NR (4.f, 16.f, 0.01f), 12.f, attrs().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " bit"; })));
    l.add (std::make_unique<APF> (id ("rate"), "Sample Rate", NR (3000.f, 48000.f, 1.f, 0.45f), 26040.f,
                                  attrs().withStringFromValueFunction ([] (float v, int) { return v >= 10000.f ? juce::String (v / 1000.f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; })));
    l.add (std::make_unique<APF> (id ("filter"), "Filter", NR (1000.f, 20000.f, 1.f, 0.4f), 9000.f,
                                  attrs().withStringFromValueFunction ([] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; })));
    l.add (std::make_unique<APF> (id ("drive"), "Drive", NR (0.f, 1.f), 0.25f, attrs().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("mix"), "Colour Mix", NR (0.f, 1.f), 1.f, attrs().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("tune"), "Tune", NR (-24.f, 24.f, 0.01f), 0.f, attrs().withLabel ("st")));
    l.add (std::make_unique<APF> (id ("gain"), "Gain", NR (-24.f, 12.f, 0.1f), 0.f, attrs().withLabel ("dB")));
    l.add (std::make_unique<APF> (id ("swing"), "Swing", NR (0.f, 1.f), 0.f, attrs().withStringFromValueFunction (pct)));

    l.add (std::make_unique<APF> (id ("noise"), "Hiss", NR (-90.f, -30.f, 0.1f), -70.f,
                                  attrs().withStringFromValueFunction ([] (float v, int) { return v <= -89.f ? juce::String ("Off") : juce::String (v, 0) + " dB"; })));
    l.add (std::make_unique<APF> (id ("alias"), "Aliasing", NR (0.f, 1.f), 0.6f, attrs().withStringFromValueFunction (pct)));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("compand"), "Companded", false));

    l.add (std::make_unique<APF> (id ("length"), "Slice Length", NR (0.05f, 1.f), 1.f, attrs().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("decay"), "Decay", NR (0.02f, 2.f, 0.001f, 0.4f), 2.f,
                                  attrs().withStringFromValueFunction ([] (float v, int) { return v >= 1.99f ? juce::String ("Off") : (v < 1.f ? juce::String (juce::roundToInt (v * 1000.f)) + " ms" : juce::String (v, 2) + " s"); })));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("fit"), "Fit To Tempo", false));
    l.add (std::make_unique<APF> (id ("srcbpm"), "Source BPM", NR (40.f, 240.f, 0.01f), 136.f, attrs().withLabel ("BPM")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("choke"), "Choke", true));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("gate"), "MIDI Gate", false));
    l.add (std::make_unique<APF> (id ("velocity"), "Velocity", NR (0.f, 1.f), 0.6f, attrs().withStringFromValueFunction (pct)));

    l.add (std::make_unique<juce::AudioParameterChoice> (id ("slicemode"), "Slice Mode", juce::StringArray { "Even", "Transient", "Manual" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("div"), "Divisions", juce::StringArray { "4", "8", "16", "32" }, 2));
    l.add (std::make_unique<APF> (id ("sens"), "Sensitivity", NR (0.f, 1.f), 0.5f, attrs().withStringFromValueFunction (pct)));

    l.add (std::make_unique<juce::AudioParameterChoice> (id ("run"), "Sequencer", juce::StringArray { "Host Sync", "Free Run", "Off" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("grid"), "Step Size", juce::StringArray { "1/8", "1/16", "1/32" }, 1));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("steps"), "Steps", 1, 16, 16));
    l.add (std::make_unique<APF> (id ("bpm"), "Free Tempo", NR (40.f, 240.f, 0.1f), 120.f, attrs().withLabel ("BPM")));
    return l;
}

BreakSamplerProcessor::BreakSamplerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const char* i) { return apvts.getRawParameterValue (i); };
    pBits = g ("bits"); pRate = g ("rate"); pFilter = g ("filter"); pDrive = g ("drive"); pNoise = g ("noise"); pAlias = g ("alias");
    pCompand = g ("compand"); pMix = g ("mix"); pTune = g ("tune"); pLength = g ("length"); pDecay = g ("decay"); pGain = g ("gain");
    pFit = g ("fit"); pSrcBpm = g ("srcbpm"); pChoke = g ("choke"); pGate = g ("gate"); pVel = g ("velocity");
    pSliceMode = g ("slicemode"); pDiv = g ("div"); pSens = g ("sens"); pRun = g ("run"); pGrid = g ("grid"); pSteps = g ("steps");
    pSwing = g ("swing"); pBpm = g ("bpm");
    for (auto& s : steps) s.store (0);
    formats.registerBasicFormats();
    loadDemo();
    applyFactory (0);
}

BreakSamplerProcessor::~BreakSamplerProcessor() = default;

bool BreakSamplerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void BreakSamplerProcessor::prepareToPlay (double rate, int block)
{
    sr = rate;
    for (auto& v : voices) v.prepare (rate);
    colour.prepare (rate); colourDirty = true;
    numPend = 0; lastK = -1; seqWasActive = false; freeSteps = 0.0;
    scratch.setSize (2, std::max (block, 512), false, true, true);
    gainSmooth.reset (rate, 0.02);
    gainSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((float) *pGain));
}

// ------------------------------------------------------------------------------------------------
// audio thread
bsm::ColourParams BreakSamplerProcessor::colourParams() const
{
    bsm::ColourParams c;
    c.bits = *pBits; c.rate = *pRate; c.filterHz = *pFilter; c.drive = *pDrive; c.noiseDb = *pNoise; c.alias = *pAlias;
    c.compand = *pCompand > 0.5f; c.mix = *pMix;
    return c;
}

void BreakSamplerProcessor::syncModel()
{
    const int v = modelVersion.load();
    if (v == liveVersion) return;
    juce::SpinLock::ScopedTryLockType l (modelLock);
    if (l.isLocked()) { live = pending; liveVersion = modelVersion.load(); }
}

void BreakSamplerProcessor::trigger (int slice, float vel, int pitch, bool reverse, bool fromSeq, int note)
{
    if (! live || live->slices.empty()) return;
    slice = ((slice % (int) live->slices.size()) + (int) live->slices.size()) % (int) live->slices.size();
    if (*pChoke > 0.5f) for (auto& v : voices) if (v.isActive() && ! v.isReleasing()) v.fastRelease();
    bsm::SliceVoice* pick = nullptr;
    for (auto& v : voices) if (! v.isActive()) { pick = &v; break; }
    if (! pick) for (auto& v : voices) if (! pick || v.age() < pick->age()) pick = &v;
    bsm::VoiceParams vp;
    float fit = 1.f;
    if (*pFit > 0.5f) fit = juce::jlimit (0.25f, 4.f, (float) (hostBpmNow / std::max (20.0, (double) pSrcBpm->load())));
    vp.ratio = std::pow (2.f, ((float) *pTune + (float) pitch) / 12.f) * fit;
    vp.length = *pLength; vp.decaySec = *pDecay; vp.reverse = reverse; vp.gain = velGain (vel);
    pick->start (live, slice, note, fromSeq, vp, ++stamp);
    playSlice.store (slice);
}

void BreakSamplerProcessor::noteOffMidi (int note)
{
    if (*pGate < 0.5f) return;
    for (auto& v : voices) if (v.isActive() && ! v.fromSeq() && v.note() == note && ! v.isReleasing()) v.fastRelease();
}

void BreakSamplerProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    buf.clear();
    syncModel();
    keyState.processNextMidiBuffer (midi, 0, n, true);

    bool playing = false, havePpq = false, haveBpm = false; double ppq = 0.0, bpm = pBpm->load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) { bpm = *b; haveBpm = true; }
            if (auto q = pos->getPpqPosition()) { ppq = *q; havePpq = true; }
        }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    hostBpmNow = haveBpm ? bpm : (double) pSrcBpm->load();
    if (scratch.getNumSamples() < n) scratch.setSize (2, n, false, false, true);
    scratch.clear();
    float* L = scratch.getWritePointer (0);
    float* R = scratch.getWritePointer (1);

    int ne = 0;
    auto addEv = [&] (const Ev& e) { if (ne < kMaxEvents) events[(size_t) ne++] = e; };

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        Ev e; e.pos = juce::jlimit (0, n - 1, meta.samplePosition);
        if (m.isNoteOn()) { e.kind = 0; e.a = m.getNoteNumber(); e.vel = m.getFloatVelocity(); addEv (e); }
        else if (m.isNoteOff()) { e.kind = 1; e.a = m.getNoteNumber(); addEv (e); }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { e.kind = 3; addEv (e); }
    }

    // ---- sequencer ----
    const int runMode = juce::roundToInt (pRun->load());
    const int spb = stepsPerBeat();
    const bool active = runMode == 1 || (runMode == 0 && playing);
    const double stepsPerSample = bpm / 60.0 / sr * spb;
    if (active)
    {
        double start;
        const bool useHost = runMode == 0 && havePpq;
        start = useHost ? ppq * spb : freeSteps;
        if (! seqWasActive || std::abs (start - expectedStart) > 1.5) lastK = (long long) std::ceil (start - 1e-4) - 1;
        const double end = start + n * stepsPerSample;
        const int len = juce::jlimit (1, bsm::kSteps, juce::roundToInt (pSteps->load()));
        const double delay = 0.5 * pSwing->load();
        for (;;)
        {
            const long long k = lastK + 1;
            const double t = (double) k + ((k & 1LL) ? delay : 0.0);
            if (t >= end) break;
            lastK = k;
            const int idx = (int) (((k % len) + len) % len);
            const auto st = bsm::unpackStep (steps[(size_t) idx].load());
            playStep.store (idx);
            if (! st.on || (st.prob < 100 && rng.uniform() * 100.f >= (float) st.prob)) continue;
            const double offset = std::max (0.0, (t - start) / stepsPerSample);
            const double spacing = 1.0 / stepsPerSample / (double) st.ratchet;
            for (int j = 0; j < st.ratchet && numPend < kMaxPending; ++j)
            {
                Pend& p = pend[(size_t) numPend++];
                p.left = offset + j * spacing; p.slice = st.slice; p.reverse = st.reverse; p.pitch = st.pitch;
                p.vel = (st.accent ? 1.f : 0.7f) * std::pow (0.82f, (float) j);
            }
        }
        expectedStart = end;
        if (runMode == 1 || ! useHost) freeSteps = end;
    }
    else if (seqWasActive) playStep.store (-1);
    seqWasActive = active;
    for (int i = 0; i < numPend;)
    {
        if (pend[(size_t) i].left < n)
        {
            Ev e; e.kind = 2; e.pos = juce::jlimit (0, n - 1, (int) pend[(size_t) i].left); e.a = pend[(size_t) i].slice; e.vel = pend[(size_t) i].vel;
            e.reverse = pend[(size_t) i].reverse; e.pitch = pend[(size_t) i].pitch; addEv (e);
            pend[(size_t) i] = pend[(size_t) --numPend];
        }
        else { pend[(size_t) i].left -= n; ++i; }
    }
    std::stable_sort (events.begin(), events.begin() + ne, [] (const Ev& a, const Ev& b) { return a.pos < b.pos; });

    int cur = 0;
    auto renderTo = [&] (int end)
    {
        const int len = end - cur;
        if (len > 0) for (auto& v : voices) if (v.isActive()) v.render (L + cur, R + cur, len);
        cur = end;
    };
    for (int i = 0; i < ne; ++i)
    {
        const Ev& e = events[(size_t) i];
        renderTo (juce::jlimit (cur, n, e.pos));
        if (e.kind == 0) { const int s = e.a - bsm::kBaseNote; if (s >= 0 && s < bsm::kMaxSlices && live && s < (int) live->slices.size()) trigger (s, e.vel, 0, false, false, e.a); }
        else if (e.kind == 1) noteOffMidi (e.a);
        else if (e.kind == 2) trigger (e.a, e.vel, e.pitch, e.reverse, true, -1);
        else if (e.kind == 3) for (auto& v : voices) if (v.isActive()) v.fastRelease();
    }
    renderTo (n);

    // ---- sampler colour + output ----
    const auto cp = colourParams();
    if (colourDirty || cp.bits != lastColour.bits || cp.rate != lastColour.rate || cp.filterHz != lastColour.filterHz || cp.drive != lastColour.drive
        || cp.noiseDb != lastColour.noiseDb || cp.alias != lastColour.alias || cp.compand != lastColour.compand || cp.mix != lastColour.mix)
    {
        colour.set (cp); lastColour = cp; colourDirty = false;
    }
    gainSmooth.setTargetValue (juce::Decibels::decibelsToGain ((float) *pGain));
    float peak = 0.f, chk = 0.f;
    const int chs = buf.getNumChannels();
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];
        colour.process (l, r);
        const float g = gainSmooth.getNextValue();
        l = juce::jlimit (-4.f, 4.f, l * g); r = juce::jlimit (-4.f, 4.f, r * g);
        chk += l + r; peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
        if (chs > 1) { buf.getWritePointer (0)[i] = l; buf.getWritePointer (1)[i] = r; }
        else if (chs == 1) buf.getWritePointer (0)[i] = 0.5f * (l + r);
    }
    if (! std::isfinite (chk))
    {   // safety net: never emit NaN/Inf
        buf.clear(); for (auto& v : voices) v.kill(); colourDirty = true; colour.prepare (sr); peak = 0.f;
    }
    outLevel.store (peak);
}

// ------------------------------------------------------------------------------------------------
// model (message thread)
std::shared_ptr<const bsm::Model> BreakSamplerProcessor::getModel() const
{
    juce::SpinLock::ScopedLockType l (modelLock);
    return pending;
}

void BreakSamplerProcessor::setModel (std::shared_ptr<const bsm::Model> m)
{
    {
        juce::SpinLock::ScopedLockType l (modelLock);
        if (pending) retired.push_back (std::move (pending));
        pending = std::move (m);
        modelVersion.fetch_add (1);
    }
    while (retired.size() > 8) retired.erase (retired.begin());
    sendChangeMessage();
}

juce::String BreakSamplerProcessor::getSampleName() const
{
    auto m = getModel(); return (m && m->audio) ? juce::String (m->audio->name) : juce::String();
}

std::shared_ptr<bsm::Sample> BreakSamplerProcessor::makeSample (const juce::AudioBuffer<float>& b, double rate, const juce::String& name) const
{
    auto d = std::make_shared<bsm::Sample>();
    const int n = std::min (b.getNumSamples(), (int) (rate * bsm::kMaxSeconds));
    d->sr = rate > 1000.0 ? rate : 44100.0; d->name = name.toStdString();
    d->numCh = std::max (1, std::min (2, b.getNumChannels()));
    float peak = 0.f;
    for (int c = 0; c < d->numCh; ++c)
    {
        d->ch[c].assign (b.getReadPointer (c), b.getReadPointer (c) + n);
        for (float x : d->ch[c]) peak = std::max (peak, std::abs (x));
    }
    if (peak > 1e-4f) { const float g = 0.89f / peak; for (int c = 0; c < d->numCh; ++c) for (auto& x : d->ch[c]) x *= g; }
    d->buildMono();
    return d;
}

void BreakSamplerProcessor::installData (std::shared_ptr<bsm::Sample> d, const std::vector<bsm::Slice>* slices)
{
    auto m = std::make_shared<bsm::Model>();
    m->audio = d;
    if (slices) m->slices = *slices;
    else
    {
        const int mode = juce::roundToInt (pSliceMode->load());
        const int count = 4 << juce::roundToInt (pDiv->load());
        m->slices = mode == 1 ? bsm::transientSlices (d->mono, d->sr, *pSens) : bsm::evenSlices (d->size(), count);
    }
    if (m->slices.empty()) m->slices.push_back ({ 0, std::max (1, d->size()) });
    cachedAudioValid = false;
    selectedSlice.store (0);
    setModel (m);
}

void BreakSamplerProcessor::loadDemo()
{
    installData (bsm::makeDemoBreak (44100.0), nullptr);
}

bool BreakSamplerProcessor::loadAudioFile (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples < 256) return false;
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * bsm::kMaxSeconds));
    juce::AudioBuffer<float> b (std::min (2, (int) r->numChannels), n);
    if (! r->read (&b, 0, n, 0, true, true)) return false;
    auto d = makeSample (b, r->sampleRate, f.getFileNameWithoutExtension());
    installData (d, nullptr);
    if (auto* p = apvts.getParameter ("srcbpm"))
        p->setValueNotifyingHost (p->convertTo0to1 (bsm::guessSourceBpm (d->size(), d->sr, stepsPerBeat())));
    if (auto m = getModel()) setPattern (bsm::originalPattern (m->slices, d->size()));
    return true;
}

void BreakSamplerProcessor::setSlices (std::vector<bsm::Slice> s)
{
    auto m = getModel();
    if (! m || ! m->audio) return;
    auto nm = std::make_shared<bsm::Model>();
    nm->audio = m->audio;
    const int total = m->audio->size();
    for (auto& x : s) { x.start = juce::jlimit (0, total - 1, x.start); x.end = juce::jlimit (x.start + 1, total, x.end); nm->slices.push_back (x); }
    if ((int) nm->slices.size() > bsm::kMaxSlices) nm->slices.resize (bsm::kMaxSlices);
    if (nm->slices.empty()) nm->slices.push_back ({ 0, total });
    selectedSlice.store (juce::jlimit (0, (int) nm->slices.size() - 1, selectedSlice.load()));
    setModel (nm);
}

void BreakSamplerProcessor::autoSlice()
{
    auto m = getModel();
    if (! m || ! m->audio) return;
    const int mode = juce::roundToInt (pSliceMode->load());
    if (mode > 1) return;
    auto& d = *m->audio;
    setSlices (mode == 1 ? bsm::transientSlices (d.mono, d.sr, *pSens) : bsm::evenSlices (d.size(), 4 << juce::roundToInt (pDiv->load())));
}

void BreakSamplerProcessor::markManual()
{
    if (auto* p = apvts.getParameter ("slicemode")) p->setValueNotifyingHost (p->convertTo0to1 (2.f));
}

void BreakSamplerProcessor::addMarker (int pos)
{
    auto m = getModel(); if (! m || (int) m->slices.size() >= bsm::kMaxSlices) return;
    auto v = m->slices;
    for (size_t i = 0; i < v.size(); ++i)
        if (pos - v[i].start >= 64 && v[i].end - pos >= 64)
        {
            bsm::Slice s { pos, v[i].end }; v[i].end = pos;
            v.insert (v.begin() + (long) i + 1, s);
            setSlices (v); markManual(); return;
        }
}

void BreakSamplerProcessor::removeMarker (int i)
{
    auto m = getModel(); if (! m || i < 1 || i >= (int) m->slices.size()) return;
    auto v = m->slices;
    v[(size_t) i - 1].end = v[(size_t) i].end;
    v.erase (v.begin() + i);
    setSlices (v); markManual();
}

void BreakSamplerProcessor::moveMarker (int i, int newStart)
{
    auto m = getModel(); if (! m || i < 1 || i >= (int) m->slices.size()) return;
    auto v = m->slices;
    const int lo = v[(size_t) i - 1].start + 64, hi = v[(size_t) i].end - 64;
    newStart = juce::jlimit (lo, std::max (lo, hi), newStart);
    v[(size_t) i - 1].end = newStart; v[(size_t) i].start = newStart;
    setSlices (v); markManual();
}

void BreakSamplerProcessor::setSelectedSlice (int i)
{
    auto m = getModel(); if (! m) return;
    selectedSlice.store (juce::jlimit (0, std::max (0, (int) m->slices.size() - 1), i));
    sendChangeMessage();
}

// ------------------------------------------------------------------------------------------------
// pattern
bsm::Pattern BreakSamplerProcessor::getPattern() const
{
    bsm::Pattern p;
    for (int i = 0; i < bsm::kSteps; ++i) p[(size_t) i] = getStep (i);
    return p;
}

void BreakSamplerProcessor::setPattern (const bsm::Pattern& p)
{
    for (int i = 0; i < bsm::kSteps; ++i) setStep (i, p[(size_t) i]);
    sendChangeMessage();
}

void BreakSamplerProcessor::generate (int kind)
{
    auto m = getModel(); if (! m || ! m->audio) return;
    const int ns = (int) m->slices.size();
    bsm::Rng r ((uint32_t) juce::Time::getMillisecondCounter());
    switch (kind)
    {
        case 0: setPattern (bsm::originalPattern (m->slices, m->audio->size())); break;
        case 1: setPattern (bsm::shufflePattern (getPattern(), r)); break;
        case 2: setPattern (bsm::randomPattern (ns, r)); break;
        case 3: setPattern (bsm::rollPattern (getPattern(), r, ns)); break;
        default: setPattern (bsm::Pattern {}); break;
    }
}

// ------------------------------------------------------------------------------------------------
// presets
void BreakSamplerProcessor::applyColourModel (int i)
{
    auto& all = bsm::colourModels();
    if (i < 0 || i >= (int) all.size()) return;
    auto& c = all[(size_t) i].p;
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("bits", c.bits); set ("rate", c.rate); set ("filter", c.filterHz); set ("drive", c.drive); set ("noise", c.noiseDb);
    set ("alias", c.alias); set ("compand", c.compand ? 1.f : 0.f); set ("mix", c.mix);
}

int BreakSamplerProcessor::getNumPrograms() { return (int) bsp::getFactoryPresets().size(); }
const juce::String BreakSamplerProcessor::getProgramName (int i) { return bsp::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void BreakSamplerProcessor::setCurrentProgram (int i) { applyFactory (i); }

void BreakSamplerProcessor::applyFactory (int i)
{
    auto& all = bsp::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("bits", p.bits); set ("rate", p.rate); set ("filter", p.filter); set ("drive", p.drive); set ("noise", p.noise); set ("alias", p.alias);
    set ("compand", p.compand ? 1.f : 0.f); set ("mix", p.mix); set ("tune", p.tune); set ("length", p.length); set ("decay", p.decay);
    set ("grid", (float) p.division); set ("steps", (float) p.steps); set ("swing", p.swing); set ("choke", p.choke ? 1.f : 0.f);
    setPattern (bsm::parsePattern (p.pattern));
    currentPreset = i; currentPresetName = p.name;
    sendChangeMessage();
}

juce::File BreakSamplerProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Break Sampler").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray BreakSamplerProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.bspreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool BreakSamplerProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto st = apvts.copyState();
    juce::String pat;
    for (int i = 0; i < bsm::kSteps; ++i) pat << (juce::int64) bsm::packStep (getStep (i)) << ",";
    st.setProperty ("pattern", pat, nullptr);
    if (auto xml = st.createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".bspreset")); }
    return false;
}
bool BreakSamplerProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".bspreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    auto keep = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const float sm = keep ("slicemode"), se = keep ("sens"), dv = keep ("div"), sb = keep ("srcbpm");
    apvts.replaceState (tree);
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("slicemode", sm); set ("sens", se); set ("div", dv); set ("srcbpm", sb);
    juce::StringArray t; t.addTokens (tree.getProperty ("pattern").toString(), ",", "");
    if (t.size() >= bsm::kSteps) for (int i = 0; i < bsm::kSteps; ++i) steps[(size_t) i].store ((uint32_t) t[i].getLargeIntValue());
    currentPresetName = name; sendChangeMessage(); return true;
}

// ------------------------------------------------------------------------------------------------
// state: parameters + pattern + the sample (embedded as FLAC) + slice list
juce::MemoryBlock BreakSamplerProcessor::encodeAudio (const bsm::Sample& d) const
{
    juce::MemoryBlock block;
    juce::FlacAudioFormat flac;
    auto* mos = new juce::MemoryOutputStream (block, false);
    std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (mos, d.sr, (unsigned) d.numCh, 24, {}, 5));
    if (w == nullptr) { delete mos; return {}; }
    const float* ptrs[2] = { d.ch[0].data(), d.ch[d.numCh > 1 ? 1 : 0].data() };
    w->writeFromFloatArrays (ptrs, d.numCh, d.size());
    w.reset();
    return block;
}

std::shared_ptr<bsm::Sample> BreakSamplerProcessor::decodeAudio (const void* data, size_t size, const juce::String& name) const
{
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (data, size, false), true));
    if (r == nullptr || r->lengthInSamples < 16) return nullptr;
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * bsm::kMaxSeconds));
    juce::AudioBuffer<float> b (std::min (2, (int) r->numChannels), n);
    if (! r->read (&b, 0, n, 0, true, true)) return nullptr;
    return makeSample (b, r->sampleRate, name);
}

void BreakSamplerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("BreakSampler");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("presetName", currentPresetName, nullptr);
    root.setProperty ("selected", selectedSlice.load(), nullptr);
    juce::String pat;
    for (int i = 0; i < bsm::kSteps; ++i) pat << (juce::int64) steps[(size_t) i].load() << ",";
    root.setProperty ("pattern", pat, nullptr);
    root.addChild (apvts.copyState(), -1, nullptr);
    if (auto m = getModel(); m && m->audio)
    {
        juce::String s;
        for (auto& x : m->slices) s << x.start << "," << x.end << ";";
        root.setProperty ("slices", s, nullptr);
        root.setProperty ("sampleName", juce::String (m->audio->name), nullptr);
        if (m->audio->isDemo) root.setProperty ("demo", true, nullptr);
        else
        {
            if (! cachedAudioValid) { cachedAudio = encodeAudio (*m->audio); cachedAudioValid = true; }
            if (cachedAudio.getSize() > 0) root.setProperty ("audio", cachedAudio, nullptr);
        }
    }
    juce::MemoryOutputStream out (dest, false);
    root.writeToStream (out);
}

void BreakSamplerProcessor::setStateInformation (const void* data, int size)
{
    auto root = juce::ValueTree::readFromData (data, (size_t) size);
    if (! root.isValid() || ! root.hasType ("BreakSampler")) return;
    currentPresetName = root.getProperty ("presetName", "Init Break").toString();
    if (auto st = root.getChildWithName (apvts.state.getType()); st.isValid())
    {
        apvts.replaceState (st);
        // replaceState only reaches parameters whose tree value differs from the tree's current one; push every stored value explicitly
        for (int i = 0; i < st.getNumChildren(); ++i)
        {
            auto c = st.getChild (i);
            if (auto* q = apvts.getParameter (c.getProperty ("id").toString()))
                q->setValueNotifyingHost (q->convertTo0to1 ((float) (double) c.getProperty ("value", q->convertFrom0to1 (q->getDefaultValue()))));
        }
    }
    {
        juce::StringArray t; t.addTokens (root.getProperty ("pattern").toString(), ",", "");
        if (t.size() >= bsm::kSteps) for (int i = 0; i < bsm::kSteps; ++i) steps[(size_t) i].store ((uint32_t) t[i].getLargeIntValue());
    }
    std::vector<bsm::Slice> slices;
    {
        juce::StringArray recs; recs.addTokens (root.getProperty ("slices").toString(), ";", "");
        for (auto& r : recs)
        {
            juce::StringArray f; f.addTokens (r, ",", "");
            if (f.size() >= 2) slices.push_back ({ f[0].getIntValue(), f[1].getIntValue() });
        }
    }
    std::shared_ptr<bsm::Sample> d;
    if ((bool) root.getProperty ("demo", false)) d = bsm::makeDemoBreak (44100.0);
    else if (auto* mb = root["audio"].getBinaryData(); mb != nullptr && mb->getSize() > 0)
    {
        d = decodeAudio (mb->getData(), mb->getSize(), root.getProperty ("sampleName").toString());
        if (d) cachedAudio = *mb;
    }
    if (d)
    {
        std::vector<bsm::Slice> ok;
        for (auto& s : slices) if (s.start >= 0 && s.end > s.start && s.end <= d->size() && (int) ok.size() < bsm::kMaxSlices) ok.push_back (s);
        installData (d, ok.empty() ? nullptr : &ok);
        cachedAudioValid = ! d->isDemo && cachedAudio.getSize() > 0;
        selectedSlice.store (juce::jlimit (0, std::max (0, (int) getModel()->slices.size() - 1), (int) root.getProperty ("selected", 0)));
    }
    colourDirty = true;
    sendChangeMessage();
}

juce::AudioProcessorEditor* BreakSamplerProcessor::createEditor() { return new BreakSamplerEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BreakSamplerProcessor(); }
