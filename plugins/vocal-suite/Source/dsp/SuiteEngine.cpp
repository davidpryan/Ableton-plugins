#include "SuiteEngine.h"
#include "Chain.h"
#include "Rider.h"
#include "AdlibSheen.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace vs::dsp
{
struct SuiteEngine::Impl
{
    double sr = 48000.0;
    int latency = 0;
    int maxBlock = 512;
    double bpm = 120.0;
    SuiteParams p;
    bool needSnap = true;

    PitchEngine pitch;
    std::array<Biquad, 2> hp, hp2, mudEq, presEq, airEq;
    VocalRider rider;
    OptoComp comp;
    DeEsser deesser;
    Warmth warmth;
    Doubler doubler;
    PlateReverb plate;
    PingPongDelay delay;
    AdlibChain adlibChain;
    SheenChain sheenChain;
    DelayLine dryL, dryR;

    Smooth smOut, smMix, smDbl, smDelay, smPlate, smComp, smIn, smAdlib, smSheen;
    float lastLowCut = -1, lastMud = -1, lastPres = -1, lastAir = -1;
    float sumCompGr = 0, sumEssGr = 0;
    SuiteTelemetry tele;
    std::vector<float> mono;

    void prepare (double sampleRate, int block)
    {
        sr = sampleRate;
        maxBlock = std::max (1, block);
        pitch.prepare (sr, maxBlock);
        latency = pitch.getLatencySamples();
        rider.prepare (sr);
        comp.prepare (sr);
        deesser.prepare (sr);
        warmth.prepare (sr);
        doubler.prepare (sr);
        plate.prepare (sr);
        delay.prepare (sr);
        adlibChain.prepare (sr);
        sheenChain.prepare (sr);
        dryL.init (latency + 8);
        dryR.init (latency + 8);
        // scratch for the dry copy / mono duplicate; process() works in pieces of this size, so the
        // audio thread never allocates even if the host sends a bigger block than announced
        dryTmpL.assign ((size_t) std::max (maxBlock, 512), 0.0f);
        dryTmpR.assign (dryTmpL.size(), 0.0f);
        rtmp.assign (dryTmpL.size(), 0.0f);
        for (auto* s : { &smOut, &smMix, &smDbl, &smDelay, &smPlate, &smComp, &smIn, &smAdlib, &smSheen }) s->setTime (0.02f, sr);
        reset();
    }

    void reset()
    {
        pitch.reset();
        rider.reset(); comp.reset(); deesser.reset(); warmth.reset(); doubler.reset(); plate.reset(); delay.reset();
        adlibChain.reset(); sheenChain.reset();
        dryL.clear(); dryR.clear();
        for (auto& b : hp) b.reset();
        for (auto& b : hp2) b.reset();
        for (auto& b : mudEq) b.reset();
        for (auto& b : presEq) b.reset();
        for (auto& b : airEq) b.reset();
        lastLowCut = lastMud = lastPres = lastAir = -1;
        needSnap = true;
    }

    void snapSmoothers()
    {
        smOut.snap (dbToLin (p.outputDb)); smMix.snap (p.mix); smDbl.snap (p.dbl);
        smDelay.snap (p.delayMix); smPlate.snap (p.plate); smIn.snap (dbToLin (p.inputDb));
        smComp.snap (dbToLin (p.compGainDb));
        smAdlib.snap (p.adlib); smSheen.snap (p.sheen);
        needSnap = false;
    }

    void applyParams()
    {
        EngineParams e;
        const bool harmOn = p.harm1Level > 0.001f || p.harm2Level > 0.001f
                           || (p.harmSource == 1 && (p.harm3Level > 0.001f || p.harm4Level > 0.001f));
        const bool midi = p.tuneMode == 1;
        e.mode = midi ? 3 : (p.tuneOn ? 1 : 0);
        e.key = p.key; e.scale = p.scale;
        e.retuneMs = p.retuneMs; e.tuneAmount = p.tuneAmount; e.flexCents = p.flexCents;
        e.formantSemis = p.formantSemis;
        e.range = p.range; e.sensitivity = p.sensitivity; e.midiLatch = p.midiLatch;
        e.harm1 = p.harm1; e.harm2 = p.harm2;
        e.harm1Level = p.harm1Level; e.harm2Level = p.harm2Level;
        e.chordHarm = p.harmSource == 1; e.chordVoicing = p.harmVoicing;
        e.harm3Level = p.harm3Level; e.harm4Level = p.harm4Level;
        e.humanize = p.humanize; e.width = p.width;
        e.lowCutHz = 20.0f; e.highCutHz = 20000.0f;
        e.drive = 0.0f; e.reverb = 0.0f;
        e.mix = (p.tuneOn || midi || harmOn || std::abs (p.formantSemis) > 0.01f) ? 1.0f : 0.0f;
        pitch.setParams (e);
        pitch.setTempo (bpm);

        if (p.lowCutHz != lastLowCut)
        {
            lastLowCut = p.lowCutHz;
            hp[0].setHighPass (sr, p.lowCutHz); hp[1].copyCoeffsFrom (hp[0]);
            hp2[0].setHighPass (sr, p.lowCutHz); hp2[1].copyCoeffsFrom (hp2[0]);
        }
        if (p.mud != lastMud)
        {
            lastMud = p.mud;
            mudEq[0].setPeak (sr, 300.0, 1.0, -7.0 * p.mud); mudEq[1].copyCoeffsFrom (mudEq[0]);
        }
        if (p.presence != lastPres)
        {
            lastPres = p.presence;
            presEq[0].setPeak (sr, 3500.0, 0.8, 6.0 * p.presence); presEq[1].copyCoeffsFrom (presEq[0]);
        }
        if (p.air != lastAir)
        {
            lastAir = p.air;
            airEq[0].setHighShelf (sr, 10000.0, 10.0 * p.air, 0.9); airEq[1].copyCoeffsFrom (airEq[0]);
        }
        rider.set (p.riderOn, p.riderTargetDb, p.riderRangeDb, p.riderSpeed, p.riderGateDb);
        comp.set (p.comp, p.limitMode);
        deesser.set (p.deess, p.essHz);
        warmth.set (p.warmth);
        doubler.set (p.dblSpread, p.dblDrift);
        plate.set (p.decay, p.preDelayMs, p.duck);
        delay.set (p.delayBeats, bpm, p.delayFeedback);
        adlibChain.set (p.adlibStyle, p.adlibTone, p.adlibGrit, p.adlibBeats, bpm, p.adlibFeedback, p.adlibWidth, p.adlibDuck);
        sheenChain.set (p.sheenHz, p.sheenShimmer);
    }

    void process (float* L, float* R, int n)
    {
        const int cap = (int) dryTmpL.size();
        if (cap <= 0) return;   // not prepared
        for (int off = 0; off < n; off += cap)
            processChunk (L + off, R != nullptr ? R + off : nullptr, std::min (cap, n - off));
    }

    void processChunk (float* L, float* R, int n)
    {
        if (n <= 0) return;
        const bool stereo = R != nullptr;
        // gain targets once per block (the smoothers interpolate per sample)
        const float inTarget = dbToLin (p.inputDb), compTarget = dbToLin (p.compGainDb), outTarget = dbToLin (p.outputDb);

        // raw input for the dry path (delayed by the pitch engine's latency further down)
        std::memcpy (dryTmpL.data(), L, sizeof (float) * (size_t) n);
        std::memcpy (dryTmpR.data(), stereo ? R : L, sizeof (float) * (size_t) n);

        // input trim
        for (int i = 0; i < n; ++i)
        {
            const float g = smIn.process (inTarget);
            L[i] *= g;
            if (stereo) R[i] *= g;
        }

        // the pitch engine works on a stereo pair; a mono input is duplicated
        float* rr = R;
        if (! stereo) { std::memcpy (rtmp.data(), L, sizeof (float) * (size_t) n); rr = rtmp.data(); }
        pitch.process (L, rr, n);

        float compGrMax = 0.0f, essGrMax = 0.0f, riderMax = 0.0f;
        const bool lowCutOn = p.lowCutHz > 20.5f;
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = rr[i];
            if (lowCutOn)
            {
                l = hp2[0].process (hp[0].process (l));
                r = hp2[1].process (hp[1].process (r));
            }
            // vocal rider: slow level automation ahead of the compressor
            const float rg = rider.process (l, r);
            l *= rg; r *= rg;
            if (std::abs (rider.getGainDb()) > std::abs (riderMax) ) riderMax = rider.getGainDb();
            // opto compressor with a linked detector
            const float gcomp = comp.process (std::max (std::abs (l), std::abs (r)));
            const float mk = smComp.process (compTarget);
            l *= gcomp * mk; r *= gcomp * mk;
            compGrMax = std::max (compGrMax, comp.getReductionDb());

            deesser.process (l, r);
            essGrMax = std::max (essGrMax, deesser.getReductionDb());
            warmth.process (l, r);

            if (p.mud > 0.001f) { l = mudEq[0].process (l); r = mudEq[1].process (r); }
            if (p.presence > 0.001f) { l = presEq[0].process (l); r = presEq[1].process (r); }
            if (p.air > 0.001f) { l = airEq[0].process (l); r = airEq[1].process (r); }

            const float mid = 0.5f * (l + r);
            const float sheenLevel = smSheen.process (p.sheen);
            if (sheenLevel > 0.0005f || p.sheen > 0.0005f)
            {
                float sl = 0, sr_ = 0; sheenChain.process (mid, sl, sr_); l += sheenLevel * sl; r += sheenLevel * sr_;
            }
            const float dblLevel = smDbl.process (p.dbl) * 0.8f;
            if (dblLevel > 0.0005f) doubler.process (mid, dblLevel, l, r);

            const float dm = smDelay.process (p.delayMix);
            float dl = 0, dr = 0;
            delay.process (mid, dl, dr);
            l += dm * dl; r += dm * dr;

            // ad-lib bus: also feeds the plate so throws sit in the same space as the lead
            const float am = smAdlib.process (p.adlib);
            float al = 0, ar = 0;
            adlibChain.process (mid, std::abs (mid), al, ar);
            al *= am; ar *= am;
            l += al; r += ar;

            const float pm = smPlate.process (p.plate);
            float wl = 0, wr = 0;
            plate.process (mid + al, mid + ar, wl, wr);
            l += pm * 1.6f * wl; r += pm * 1.6f * wr;

            const float og = smOut.process (outTarget);
            const float mx = smMix.process (p.mix);
            dryL.push (dryTmpL[(size_t) i]); dryR.push (dryTmpR[(size_t) i]);
            const float dl0 = dryL.readInt (latency), dr0 = dryR.readInt (latency);
            const float ol = dl0 + mx * (l * og - dl0), orr = dr0 + mx * (r * og - dr0);
            if (stereo) { L[i] = ol; R[i] = orr; }
            else L[i] = 0.5f * (ol + orr);
        }
        tele.riderDb = riderMax;
        tele.compGrDb = compGrMax;
        tele.essGrDb = essGrMax;
        const auto t = pitch.getTelemetry();
        tele.detectedHz = t.detectedHz; tele.targetHz = t.targetHz; tele.voiced = t.voiced; tele.chordMask = t.chordMask;
    }

    std::vector<float> dryTmpL, dryTmpR;
    std::vector<float> rtmp;
};
} // namespace vs::dsp

namespace vs::dsp
{
SuiteEngine::SuiteEngine() : impl (std::make_unique<Impl>()) {}
SuiteEngine::~SuiteEngine() = default;
void SuiteEngine::prepare (double sr, int block) { impl->prepare (sr, block); }
void SuiteEngine::reset() { impl->reset(); }
int SuiteEngine::getLatencySamples() const { return impl->latency; }
void SuiteEngine::setParams (const SuiteParams& p)
{
    impl->p = p;
    impl->applyParams();
    if (impl->needSnap)
    {
        // first parameters after prepare/reset: start every smoother at its target
        impl->snapSmoothers();
        impl->pitch.reset();
    }
}
void SuiteEngine::setTempo (double bpm) { if (bpm > 0.0) impl->bpm = bpm; }
void SuiteEngine::noteOn (int note, float v) { impl->pitch.noteOn (note, v); }
void SuiteEngine::noteOff (int note) { impl->pitch.noteOff (note); }
void SuiteEngine::allNotesOff() { impl->pitch.allNotesOff(); }
void SuiteEngine::pitchBend (float s) { impl->pitch.pitchBend (s); }
void SuiteEngine::process (float* l, float* r, int n) { impl->process (l, r, n); }
SuiteTelemetry SuiteEngine::getTelemetry() const { return impl->tele; }
} // namespace vs::dsp
