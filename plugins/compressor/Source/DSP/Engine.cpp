#include "Engine.h"

namespace cmp
{
using namespace dsp;

namespace
{
struct StyleCfg { float rms, fb, atkS, relS, sat, kneeMin, linkMin, ratioMul, rmsMs; bool forceAuto; };
const StyleCfg kStyles[8] = {
    /* Clean     */ { 0.20f, 0.0f, 1.0f, 1.0f, 0.00f,  0.f,  0.f, 1.0f,  8.f, false },
    /* Classic   */ { 0.35f, 0.5f, 1.2f, 1.0f, 0.50f,  4.f,  0.f, 1.0f, 10.f, false },
    /* Opto      */ { 0.50f, 0.0f, 1.0f, 1.0f, 0.35f, 14.f, 80.f, 1.0f,  8.f, false },
    /* Vocal     */ { 0.50f, 0.0f, 1.0f, 1.0f, 0.15f,  8.f,  0.f, 0.9f, 12.f, true  },
    /* Mastering */ { 0.80f, 0.0f, 2.0f, 1.5f, 0.00f, 12.f, 90.f, 1.0f, 25.f, false },
    /* Bus       */ { 0.40f, 0.0f, 1.0f, 1.0f, 0.10f,  3.f,  0.f, 1.0f, 10.f, false },
    /* Punch     */ { 0.10f, 0.0f, 3.0f, 0.6f, 0.20f,  2.f,  0.f, 1.0f,  6.f, false },
    /* Pumping   */ { 0.15f, 0.0f, 0.5f, 0.5f, 0.30f,  0.f,  0.f, 1.4f,  6.f, false },
};
inline float satShape (float x, float amount) noexcept
{
    const float k = 1.f + 3.f * amount;
    const float u = x + 0.1f * amount * x * std::fabs (x);
    return std::tanh (k * u) / k;
}
} // namespace

float Engine::gainComputer (float L, float thr, float ratio, float knee) noexcept
{
    const float over = L - thr, slope = 1.f / std::max (ratio, 1.f) - 1.f;
    if (knee < 0.05f) return over > 0 ? over * slope : 0.f;
    if (2.f * over < -knee) return 0.f;
    if (2.f * std::fabs (over) <= knee) { const float t = over + knee * 0.5f; return slope * t * t / (2.f * knee); }
    return over * slope;
}

void Engine::busValues (const float* p, float& ratio, float& atk, float& rel, bool& autoRel) noexcept
{
    static const float r[3] = { 2.f, 4.f, 10.f }, a[6] = { 0.1f, 0.3f, 1.f, 3.f, 10.f, 30.f }, re[4] = { 100.f, 300.f, 600.f, 1200.f };
    ratio = r[std::min (2, std::max (0, (int) (p[busRatio] + 0.5f)))];
    atk   = a[std::min (5, std::max (0, (int) (p[busAttack] + 0.5f)))];
    const int ri = std::min (4, std::max (0, (int) (p[busRelease] + 0.5f)));
    autoRel = ri == 4; rel = autoRel ? 1200.f : re[ri];
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate;
    const int maxLa = (int) (0.0201 * sr) + 4;
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].prepare (maxLa + 64 + 8);
        laDelay[c].prepare (maxLa + 8);
        ckDry[c].prepare (64);
        ckDc[c].setup (sr); compDc[c].setup (sr); modelDc[c].setup (sr);
    }
    xo.prepare (sr); xoSc.prepare (sr); xoOtt.prepare (sr);
    os.prepare (kMaxBlock);
    fillDefaults (P);
    reset();
}

void Engine::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].reset(); laDelay[c].reset(); ckDry[c].reset();
        scHp[c].reset(); scLp[c].reset(); ckDc[c].reset(); compDc[c].reset(); modelDc[c].reset();
        rms2[c] = 0; grDb[c] = 0; gLin[c] = 1;
    }
    xo.reset(); xoSc.reset(); xoOtt.reset(); os.reset();
    std::fill (ottEnv, ottEnv + 3, 0.f); std::fill (ottG, ottG + 3, 0.f);
    dpFast = dpSlow = dpTg = crEnv = crG = 0;
    fetInS = P[fetInput]; fetOutS = P[fetOutput]; vmOutS = P[vmOutput];
    ottInS = dbToLin (P[ottIn]); ottOutS = dbToLin (P[ottOut]); ottDepthS = P[ottDepth] * 0.01f;
    std::fill (bandRms, bandRms + 8, 0.f); std::fill (bandG, bandG + 8, 0.f);
    tsFast = tsSlow = tsG = 0; grMem = 0;
    thrS = P[cpThresh]; ratioS = P[cpRatio]; mkS = 0;
    inGPrev = outGPrev = 1; bypassPrev = P[bypass]; mixPrev = P[mix] * 0.01f;
    smPrimed = false;
    meters_ = Meters();
}

void Engine::setParams (const float* v) { std::memcpy (P, v, sizeof (float) * kNumParams); }

int Engine::latencySamples() const
{
    int l = 0;
    if (P[cpEnable] > 0.5f && modelOf (P) == M_Style && (int) (P[cpStyle] + 0.5f) != S_Opto)
        l += (int) std::lround (P[cpLookahead] * 0.001 * sr);
    if (P[ckEnable] > 0.5f) l += Oversampler::latencyFor ((int) (P[ckOS] + 0.5f));
    return l;
}

Meters Engine::takeMeters() { Meters m = meters_; meters_ = Meters(); return m; }

void Engine::process (float* l, float* r, int n, const float* scl, const float* scr)
{
    for (int pos = 0; pos < n; pos += kMaxBlock)
    {
        const int c = std::min (kMaxBlock, n - pos);
        processChunk ({ l + pos, r + pos, c, scl ? scl + pos : nullptr, scl ? (scr ? scr + pos : scl + pos) : nullptr });
    }
}

void Engine::derive()
{
    laSamples = (int) std::lround (P[cpLookahead] * 0.001 * sr);
    cDrive = dbToLin (P[ckDrive]);
    cCeil  = dbToLin (P[ckCeiling]);
    cKnee  = P[ckKnee] * 0.01f;
    cShape = (int) (P[ckShape] + 0.5f);
}

void Engine::processChunk (Chunk c)
{
    derive();
    if (! smPrimed)
    {
        compMixS = P[cpMix] * 0.01f; trOutPrev = dbToLin (P[trOut]); ckMixPrev = P[ckMix] * 0.01f;
        ckInvPrev = cDrive / cCeil; ckCeilPrev = cCeil; smPrimed = true;
        fetInS = P[fetInput]; fetOutS = P[fetOutput]; vmOutS = P[vmOutput];
        ottInS = dbToLin (P[ottIn]); ottOutS = dbToLin (P[ottOut]); ottDepthS = P[ottDepth] * 0.01f;
        thrS = modelOf (P) == M_VariMu ? P[vmThresh] : P[cpThresh];
    }
    const int n = c.n;
    const bool ms = P[msMode] > 0.5f;
    const bool hasSc = c.scl != nullptr;
    float* x[2] = { c.l, c.r };

    // input gain (linear ramp across the chunk)
    const float inT = dbToLin (P[inGain]);
    for (int i = 0; i < n; ++i)
    {
        const float g = inGPrev + (inT - inGPrev) * ((float) (i + 1) / (float) n);
        x[0][i] *= g; x[1][i] *= g;
    }
    inGPrev = inT;

    // dry path, aligned with the wet latency
    latencyNow = latencySamples();
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            dryDelay[ch].push (x[ch][i]);
            dry[ch][i] = dryDelay[ch].read (latencyNow);
        }
    }
    for (int i = 0; i < n; ++i)
    {
        meters_.inPk[0] = std::max (meters_.inPk[0], std::fabs (x[0][i]));
        meters_.inPk[1] = std::max (meters_.inPk[1], std::fabs (x[1][i]));
    }

    const float* sc[2] = { nullptr, nullptr };
    if (hasSc)
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = c.scl[i], b = c.scr[i];
            if (ms) { scBuf[0][i] = 0.5f * (a + b); scBuf[1][i] = 0.5f * (a - b); }
            else    { scBuf[0][i] = a; scBuf[1][i] = b; }
        }
        sc[0] = scBuf[0]; sc[1] = scBuf[1];
    }

    if (ms)
        for (int i = 0; i < n; ++i) { const float a = x[0][i], b = x[1][i]; x[0][i] = 0.5f * (a + b); x[1][i] = 0.5f * (a - b); }

    if (P[trEnable] > 0.5f) runTransient (x, n, sc);
    if (P[cpEnable] > 0.5f)
    {
        switch (modelOf (P))
        {
            case M_Fet:       runFet (x, n, sc); break;
            case M_VariMu:    runVariMu (x, n, sc); break;
            case M_Ott:       runOtt (x, n); break;
            case M_DrumPunch: runDrumPunch (x, n, sc); break;
            default:          runComp (x, n, sc); break;
        }
    }
    if (P[mbEnable] > 0.5f) runMultiband (x, n, sc);
    if (P[ckEnable] > 0.5f) runClipper (x, n);

    if (ms)
        for (int i = 0; i < n; ++i) { const float m = x[0][i], s = x[1][i]; x[0][i] = m + s; x[1][i] = m - s; }

    // output gain, mix and bypass
    const float outT = dbToLin (P[outGain]), mixT = P[mix] * 0.01f, byT = P[bypass] > 0.5f ? 1.f : 0.f;
    for (int i = 0; i < n; ++i)
    {
        const float f = (float) (i + 1) / (float) n;
        const float g = outGPrev + (outT - outGPrev) * f;
        const float m = mixPrev + (mixT - mixPrev) * f;
        const float b = bypassPrev + (byT - bypassPrev) * f;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float w = x[ch][i] * g;
            const float mixed = dry[ch][i] + (w - dry[ch][i]) * m;
            const float o = mixed + (dry[ch][i] - mixed) * b;
            x[ch][i] = std::isfinite (o) ? o : 0.f;
            meters_.outPk[ch] = std::max (meters_.outPk[ch], std::fabs (x[ch][i]));
        }
    }
    outGPrev = outT; mixPrev = mixT; bypassPrev = byT;
}

// ---------------------------------------------------------------- transient shaper
void Engine::runTransient (float* x[2], int n, const float* sc[2])
{
    const float atk = P[trAttack] * 0.01f, sus = P[trSustain] * 0.01f, outLin = dbToLin (P[trOut]);
    const float speed = P[trSpeed] * 0.01f;
    const float k = 2.5f + (0.4f - 2.5f) * speed;
    const float fA = timeCoef (0.5f * k, sr), fR = timeCoef (12.f * k, sr);
    const float sA = timeCoef (18.f * k, sr), sR = timeCoef (90.f * k, sr);
    const float gC = timeCoef (0.6f, sr);
    const bool ext = P[trScExt] > 0.5f && sc[0] != nullptr;
    float gMax = 0;
    for (int i = 0; i < n; ++i)
    {
        const float s = ext ? std::max (std::fabs (sc[0][i]), std::fabs (sc[1][i])) : std::max (std::fabs (x[0][i]), std::fabs (x[1][i]));
        tsFast = s + (s > tsFast ? fA : fR) * (tsFast - s);
        tsSlow = s + (s > tsSlow ? sA : sR) * (tsSlow - s);
        const float fd = linToDb (tsFast), sd = linToDb (tsSlow);
        const float d = fd - sd;
        float g;
        if (d > 0) g = atk * std::min (d, 20.f) * 0.9f;
        else
        {
            const float fade = clampf ((sd + 72.f) / 14.f, 0.f, 1.f);
            g = sus * std::min (-d, 20.f) * 0.9f * fade;
        }
        tsG = g + gC * (tsG - g);
        const float lin = dbToLin (tsG) * (trOutPrev + (outLin - trOutPrev) * ((float) (i + 1) / (float) n));
        x[0][i] *= lin; x[1][i] *= lin;
        if (std::fabs (tsG) > std::fabs (gMax)) gMax = tsG;
    }
    trOutPrev = outLin;
    if (std::fabs (gMax) > std::fabs (meters_.tsGain)) meters_.tsGain = gMax;
}

// ---------------------------------------------------------------- compressor
void Engine::runComp (float* x[2], int n, const float* sc[2])
{
    const int styleIdx = std::min (7, std::max (0, (int) (P[cpStyle] + 0.5f)));
    const StyleCfg st = kStyles[styleIdx];
    const bool opto = styleIdx == S_Opto, bus = styleIdx == S_Bus;
    const float charAmt = P[cpChar] * 0.01f;

    float thr = P[cpThresh], ratio = P[cpRatio], knee = std::max (P[cpKnee], st.kneeMin);
    float atkMs = P[cpAttack] * st.atkS, relMs = P[cpRelease] * st.relS;
    bool autoRel = P[cpAutoRel] > 0.5f || st.forceAuto;
    float mkTarget = P[cpMakeup];
    float rmsBlend = st.rms;
    float relFastMs = 0, relSlowMs = 0, memScale = 10.f, memAtkMs = 1000.f, memRelMs = 1000.f;
    const float range = P[cpRange];
    float link = std::max (P[cpLink] * 0.01f, st.linkMin * 0.01f);
    const int det = (int) (P[cpDetect] + 0.5f);
    if (det == 1) rmsBlend = 0.f; else if (det == 2) rmsBlend = 1.f;
    ratio *= st.ratioMul;

    if (bus)
    {
        busValues (P, ratio, atkMs, relMs, autoRel);
        knee = std::max (3.f, std::min (P[cpKnee], 8.f));
    }
    if (opto)
    {
        thr = -3.f - 0.5f * P[opPeak];
        ratio = P[opLimit] > 0.5f ? 12.f : 3.f;
        knee = 14.f; atkMs = 10.f; autoRel = true;
        relFastMs = 60.f; relSlowMs = 3000.f; memScale = 12.f; memAtkMs = 2000.f; memRelMs = 6000.f;
        rmsBlend = 0.6f;
    }
    else if (autoRel)
    {
        relFastMs = std::max (10.f, relMs * 0.2f); relSlowMs = std::min (5000.f, relMs * 4.f);
        if (bus) { relFastMs = 80.f; relSlowMs = 1200.f; }
    }
    if (P[cpAutoGain] > 0.5f && ! opto && ! bus)
        mkTarget += -P[cpThresh] * (1.f - 1.f / std::max (ratio, 1.f)) * 0.5f;

    const float aC = timeCoef (std::max (atkMs, 0.01f), sr);
    const float rC = timeCoef (relMs, sr);
    const float rcFast = timeCoef (relFastMs, sr), rcSlow = timeCoef (relSlowMs, sr);
    const float memA = timeCoef (memAtkMs, sr), memR = timeCoef (memRelMs, sr);
    const float rmsA = 1.f - timeCoef (st.rmsMs, sr);
    const float smC = timeCoef (8.f, sr);
    const float hpF = P[cpScHp], lpF = P[cpScLp];
    const bool useHp = hpF > 20.5f || bus, useLp = lpF < 19900.f;
    for (int ch = 0; ch < 2; ++ch)
    {
        if (useHp) scHp[ch].highpass (bus ? std::max (hpF, 60.f) : hpF, sr);
        if (useLp) scLp[ch].lowpass (lpF, sr);
    }
    const bool ext = P[cpScExt] > 0.5f && sc[0] != nullptr;
    const bool listen = P[cpScListen] > 0.5f;
    const int la = opto ? 0 : laSamples;
    const float mix = P[cpMix] * 0.01f;
    const float satAmt = st.sat * charAmt * (opto ? 1.f : 1.f);
    const bool noise = opto && P[opNoise] > 0.5f;
    const float fb = st.fb * (ext ? 0.f : 1.f);
    float grMaxBlock = 0, scPk = 0;

    for (int i = 0; i < n; ++i)
    {
        thrS   = thr   + smC * (thrS   - thr);
        ratioS = ratio + smC * (ratioS - ratio);
        mkS    = mkTarget + smC * (mkS - mkTarget);
        compMixS = mix + smC * (compMixS - mix);

        float in[2] = { x[0][i], x[1][i] }, s[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            float v = ext ? sc[ch][i] : in[ch] * (1.f - fb + fb * gLin[ch]);
            if (useHp) v = scHp[ch].process (v);
            if (useLp) v = scLp[ch].process (v);
            s[ch] = v;
            scPk = std::max (scPk, std::fabs (v));
        }
        if (listen) { x[0][i] = s[0]; x[1][i] = s[1]; laDelay[0].push (in[0]); laDelay[1].push (in[1]); continue; }

        float lv[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const float pk = std::fabs (s[ch]);
            rms2[ch] += (s[ch] * s[ch] - rms2[ch]) * rmsA;
            const float rms = std::sqrt (std::max (rms2[ch], 0.f));
            lv[ch] = linToDb (pk + (rms - pk) * rmsBlend);
        }
        const float mx = std::max (lv[0], lv[1]);
        lv[0] += link * (mx - lv[0]); lv[1] += link * (mx - lv[1]);

        float rcUse = rC;
        if (autoRel)
        {
            const float w = clampf (grMem / memScale, 0.f, 1.f);
            rcUse = rcFast + (rcSlow - rcFast) * w;
            if (opto) rcUse = rcFast + (rcSlow - rcFast) * w;
        }
        float depth = 0;
        for (int ch = 0; ch < 2; ++ch)
        {
            float gr = gainComputer (lv[ch], thrS, ratioS, knee);
            if (gr < -range) gr = -range;
            const float cc = gr < grDb[ch] ? aC : rcUse;
            grDb[ch] = gr + cc * (grDb[ch] - gr);
            depth = std::max (depth, -grDb[ch]);
        }
        grMem = depth + ((depth > grMem) ? memA : memR) * (grMem - depth);
        grMaxBlock = std::max (grMaxBlock, depth);

        for (int ch = 0; ch < 2; ++ch)
        {
            laDelay[ch].push (in[ch]);
            const float delayed = la > 0 ? laDelay[ch].read (la) : in[ch];
            gLin[ch] = dbToLin (grDb[ch]);
            float o = delayed * gLin[ch] * dbToLin (mkS);
            if (satAmt > 0.f)
            {
                const float a = satAmt * clampf (depth / 12.f, 0.f, 1.f) + satAmt * 0.15f;
                o = compDc[ch].process (satShape (o, a));
            }
            if (noise)
            {
                rng = rng * 1664525u + 1013904223u;
                const float nz = ((float) (rng >> 8) / 8388608.f - 1.f) * 0.0006f;
                o += nz;
            }
            x[ch][i] = delayed + (o - delayed) * compMixS;
        }
    }
    meters_.compGr = std::max (meters_.compGr, grMaxBlock);
    meters_.scPk = std::max (meters_.scPk, scPk);
}

// ---------------------------------------------------------------- wave 2 compressor models
namespace
{
/** FET colour: mostly odd harmonics from a soft symmetric curve plus a little even (asymmetric) content.
    The even term is returned separately so only it is DC-blocked. */
inline float fetSym (float v, float d) noexcept { return v + d * (std::tanh (1.5f * v) / 1.5f - v); }
inline float tubeSym (float v, float d) noexcept { return v + d * 0.6f * (std::tanh (1.6f * v) / 1.6f - v); }
}

float Engine::variMuCurve (float over) noexcept
{
    // Remote-cutoff tube: gain reduction grows smoothly and the ratio rises with level (about 1.2:1 near the
    // threshold, 2.3:1 at +10 dB, 4:1 at +20 dB, heading toward 6.7:1). Softplus gives the very wide knee.
    const float os = over > 40.f ? over : 5.f * std::log1p (std::exp (over / 5.f));
    return -0.85f * os * os / (os + 10.f);
}

float Engine::ottCurve (float L, float up01, float down01) noexcept
{
    constexpr float tD = -30.f, tU = -40.f, kn = 6.f, upSlope = 2.f / 3.f;   // 66:1 down above tD, 1:3 up below tU
    const float gd = gainComputer (L, tD, 66.f, kn) * down01;
    float gu;
    if (L >= tU + kn * 0.5f) gu = 0.f;
    else if (L > tU - kn * 0.5f) { const float q = tU + kn * 0.5f - L; gu = upSlope * q * q / (2.f * kn); }
    else gu = (tU - L) * upSlope;
    gu = std::min (gu, 24.f) * up01 * clampf ((L + 85.f) / 12.f, 0.f, 1.f);   // never lift the noise floor
    return gd + gu;
}

float Engine::modelStaticGain (const float* p, float L) noexcept
{
    switch (modelOf (p))
    {
        case M_Fet:
        {
            static const float ratios[5] = { 4.f, 8.f, 12.f, 20.f, 20.f }, knees[5] = { 6.f, 4.f, 3.f, 2.f, 2.f };
            const int ri = std::min (4, std::max (0, (int) (p[fetRatio] + 0.5f)));
            float gr = gainComputer (L + p[fetInput], kFetThreshold, ratios[ri], knees[ri]) * (ri == 4 ? 1.35f : 1.f);
            return std::max (gr, -p[cpRange]) + p[fetOutput];
        }
        case M_VariMu: return std::max (variMuCurve (L - p[vmThresh]), -p[cpRange]) + p[vmOutput];
        case M_Ott:
        {
            const float g = ottCurve (L + p[ottIn], p[ottUp] * 0.01f, p[ottDown] * 0.01f) + p[ottMid];
            const float lin = 1.f + p[ottDepth] * 0.01f * (dbToLin (g) - 1.f);
            return p[ottIn] + linToDb (std::max (lin, 1e-6f)) + p[ottOut];
        }
        case M_DrumPunch: return std::max (gainComputer (L, p[cpThresh], p[cpRatio], p[cpKnee]), -p[cpRange]) + p[cpMakeup];
        default: return gainComputer (L, p[cpThresh], p[cpRatio], p[cpKnee]);
    }
}

void Engine::setupScFilters (bool& useHp, bool& useLp, float minHp)
{
    const float hpF = std::max (P[cpScHp], minHp), lpF = P[cpScLp];
    useHp = hpF > 20.5f; useLp = lpF < 19900.f;
    for (int ch = 0; ch < 2; ++ch)
    {
        if (useHp) scHp[ch].highpass (hpF, sr);
        if (useLp) scLp[ch].lowpass (lpF, sr);
    }
}

// 1176-style FET: Input drives a fixed threshold, attack 800 us (1) to 20 us (7), release 1.1 s (1) to 50 ms (7),
// ratio buttons 4/8/12/20 and all-buttons mode. Level is compensated so Output acts as make-up gain.
void Engine::runFet (float* x[2], int n, const float* sc[2])
{
    static const float ratios[5] = { 4.f, 8.f, 12.f, 20.f, 20.f }, knees[5] = { 6.f, 4.f, 3.f, 2.f, 2.f };
    const int ri = std::min (4, std::max (0, (int) (P[fetRatio] + 0.5f)));
    const bool all = ri == 4;
    const float a01 = (clampf (P[fetAttack], 1.f, 7.f) - 1.f) / 6.f, r01 = (clampf (P[fetRelease], 1.f, 7.f) - 1.f) / 6.f;
    float atkMs = 0.8f * std::pow (0.025f, a01);
    const float relMs = 1100.f * std::pow (50.f / 1100.f, r01);
    if (all) atkMs *= 1.6f;   // all-buttons: the attack overshoots, letting a spike of the transient through
    const float aC = timeCoef (atkMs, sr), rcFast = timeCoef (relMs * 0.6f, sr), rcSlow = timeCoef (relMs * 1.8f, sr);
    const float memA = timeCoef (300.f, sr), memR = timeCoef (1500.f, sr), smC = timeCoef (8.f, sr);
    bool useHp, useLp; setupScFilters (useHp, useLp);
    const bool ext = P[cpScExt] > 0.5f && sc[0] != nullptr, listen = P[cpScListen] > 0.5f;
    const float range = P[cpRange], link = P[cpLink] * 0.01f, mix = P[cpMix] * 0.01f, charAmt = P[cpChar] * 0.02f;
    const float ratio = ratios[ri], knee = knees[ri], grScale = all ? 1.35f : 1.f;
    const float inT = P[fetInput], outT = P[fetOutput];
    float grMaxBlock = 0, scPk = 0;

    for (int i = 0; i < n; ++i)
    {
        fetInS = inT + smC * (fetInS - inT); fetOutS = outT + smC * (fetOutS - outT);
        compMixS = mix + smC * (compMixS - mix);
        const float inG = dbToLin (fetInS), outG = dbToLin (fetOutS);
        const float in[2] = { x[0][i], x[1][i] };
        float s[2];
        for (int ch = 0; ch < 2; ++ch) { s[ch] = detectorIn (ch, in[ch], sc, i, ext, useHp, useLp, 0.f); scPk = std::max (scPk, std::fabs (s[ch])); }
        if (listen) { x[0][i] = s[0]; x[1][i] = s[1]; continue; }

        float lv[2] = { linToDb (std::fabs (s[0]) * inG), linToDb (std::fabs (s[1]) * inG) };
        const float mx = std::max (lv[0], lv[1]);
        lv[0] += link * (mx - lv[0]); lv[1] += link * (mx - lv[1]);
        const float rcUse = rcFast + (rcSlow - rcFast) * clampf (grMem / 12.f, 0.f, 1.f);
        float depth = 0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float gr = std::max (gainComputer (lv[ch], kFetThreshold, ratio, knee) * grScale, -range);
            grDb[ch] = gr + (gr < grDb[ch] ? aC : rcUse) * (grDb[ch] - gr);
            depth = std::max (depth, -grDb[ch]);
        }
        grMem = depth + ((depth > grMem) ? memA : memR) * (grMem - depth);
        grMaxBlock = std::max (grMaxBlock, depth);
        const float d = std::min (1.f, charAmt * (0.04f + 0.3f * clampf (depth / 20.f, 0.f, 1.f) + (all ? 0.25f : 0.f)));
        for (int ch = 0; ch < 2; ++ch)
        {
            gLin[ch] = dbToLin (grDb[ch]);
            const float v = in[ch] * inG * gLin[ch];
            const float y = fetSym (v, d) + modelDc[ch].process (0.3f * d * v * v);
            const float o = y / inG * outG;
            x[ch][i] = in[ch] + (o - in[ch]) * compMixS;
        }
    }
    meters_.compGr = std::max (meters_.compGr, grMaxBlock);
    meters_.scPk = std::max (meters_.scPk, scPk);
}

// Vari-mu (tube remote-cutoff): the ratio rises with level, six time-constant positions modelled on the classic
// variable-mu limiters (5 and 6 are program-dependent), and tube colour that grows with gain reduction.
void Engine::runVariMu (float* x[2], int n, const float* sc[2])
{
    static const float atk[6] = { 0.2f, 0.2f, 0.4f, 0.4f, 0.4f, 0.2f }, rel[6] = { 300.f, 800.f, 2000.f, 5000.f, 2000.f, 300.f };
    const int ti = std::min (5, std::max (0, (int) (P[vmTime] + 0.5f)));
    const bool autoT = ti >= 4;
    const float aC = timeCoef (atk[ti], sr), rC = timeCoef (rel[ti], sr), rcSlow = timeCoef (ti == 5 ? 25000.f : 10000.f, sr);
    const float memA = timeCoef (1500.f, sr), memR = timeCoef (6000.f, sr), smC = timeCoef (8.f, sr);
    const float rmsA = 1.f - timeCoef (20.f, sr);
    bool useHp, useLp; setupScFilters (useHp, useLp);
    const bool ext = P[cpScExt] > 0.5f && sc[0] != nullptr, listen = P[cpScListen] > 0.5f;
    const float range = P[cpRange], link = P[cpLink] * 0.01f, mix = P[cpMix] * 0.01f, drive = P[vmDrive] * 0.01f;
    const float thr = P[vmThresh], outT = P[vmOutput];
    float grMaxBlock = 0, scPk = 0;

    for (int i = 0; i < n; ++i)
    {
        thrS = thr + smC * (thrS - thr); vmOutS = outT + smC * (vmOutS - outT);
        compMixS = mix + smC * (compMixS - mix);
        const float in[2] = { x[0][i], x[1][i] };
        float s[2];
        for (int ch = 0; ch < 2; ++ch) { s[ch] = detectorIn (ch, in[ch], sc, i, ext, useHp, useLp, 0.f); scPk = std::max (scPk, std::fabs (s[ch])); }
        if (listen) { x[0][i] = s[0]; x[1][i] = s[1]; continue; }

        float lv[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const float pk = std::fabs (s[ch]);
            rms2[ch] += (s[ch] * s[ch] - rms2[ch]) * rmsA;
            lv[ch] = linToDb (pk + (std::sqrt (std::max (rms2[ch], 0.f)) - pk) * 0.7f);
        }
        const float mx = std::max (lv[0], lv[1]);
        lv[0] += link * (mx - lv[0]); lv[1] += link * (mx - lv[1]);
        const float rcUse = autoT ? rC + (rcSlow - rC) * clampf (grMem / 8.f, 0.f, 1.f) : rC;
        float depth = 0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float gr = std::max (variMuCurve (lv[ch] - thrS), -range);
            grDb[ch] = gr + (gr < grDb[ch] ? aC : rcUse) * (grDb[ch] - gr);
            depth = std::max (depth, -grDb[ch]);
        }
        grMem = depth + ((depth > grMem) ? memA : memR) * (grMem - depth);
        grMaxBlock = std::max (grMaxBlock, depth);
        const float a = drive * (0.35f + 0.65f * clampf (depth / 10.f, 0.f, 1.f));
        const float outG = dbToLin (vmOutS);
        for (int ch = 0; ch < 2; ++ch)
        {
            gLin[ch] = dbToLin (grDb[ch]);
            const float v = in[ch] * gLin[ch];
            const float y = tubeSym (v, a) + modelDc[ch].process (0.18f * a * v * v);
            const float o = y * outG;
            x[ch][i] = in[ch] + (o - in[ch]) * compMixS;
        }
    }
    meters_.compGr = std::max (meters_.compGr, grMaxBlock);
    meters_.scPk = std::max (meters_.scPk, scPk);
}

// OTT-style three-band upward/downward compressor. Depth blends each band between unity and its compressed
// gain inside the crossover (output = sum of bands * (1 + depth * (gain - 1))), so the dry and wet parts share the
// same phase and never comb-filter. The crossover sums flat (an all-pass), so Depth 0 is flat in level.
void Engine::runOtt (float* x[2], int n)
{
    float fr[2] = { P[ottX1], std::max (P[ottX2], P[ottX1] * 1.5f) };
    for (auto& f : fr) f = std::min (f, (float) (sr * 0.45));
    xoOtt.setBands (3, fr);
    const float ts = std::pow (10.f, (P[ottTime] - 100.f) / 50.f);   // 100% = 1x, 0% = 0.01x
    static const float atkMs[3] = { 10.f, 5.f, 2.5f }, relMs[3] = { 180.f, 120.f, 80.f };
    float aC[3], rC[3];
    for (int b = 0; b < 3; ++b) { aC[b] = timeCoef (std::max (0.05f, atkMs[b] * ts), sr); rC[b] = timeCoef (std::max (2.f, relMs[b] * ts), sr); }
    const float bandGain[3] = { P[ottLow], P[ottMid], P[ottHigh] };
    const float up = P[ottUp] * 0.01f, down = P[ottDown] * 0.01f;
    const float rmsA = 1.f - timeCoef (3.f, sr), smC = timeCoef (8.f, sr);
    const float inT = dbToLin (P[ottIn]), outT = dbToLin (P[ottOut]), depT = P[ottDepth] * 0.01f;
    float bands[8][2];
    float gMax[3] = {}, downMax = 0;

    for (int i = 0; i < n; ++i)
    {
        ottInS = inT + smC * (ottInS - inT); ottOutS = outT + smC * (ottOutS - outT); ottDepthS = depT + smC * (ottDepthS - depT);
        const float in[2] = { x[0][i] * ottInS, x[1][i] * ottInS };
        xoOtt.process (in, bands);
        float dl = 0, dr = 0;
        for (int b = 0; b < 3; ++b)
        {
            const float pk = std::max (std::fabs (bands[b][0]), std::fabs (bands[b][1]));
            ottEnv[b] += (pk * pk - ottEnv[b]) * rmsA;
            const float L = linToDb (0.5f * (pk + std::sqrt (std::max (ottEnv[b], 0.f))));
            const float g = ottCurve (L, up, down) + bandGain[b];
            ottG[b] = g + (g < ottG[b] ? aC[b] : rC[b]) * (ottG[b] - g);
            if (std::fabs (ottG[b] - bandGain[b]) > std::fabs (gMax[b])) gMax[b] = ottG[b] - bandGain[b];
            downMax = std::max (downMax, bandGain[b] - ottG[b]);
            const float k = 1.f + ottDepthS * (dbToLin (ottG[b]) - 1.f);
            dl += bands[b][0] * k; dr += bands[b][1] * k;
        }
        x[0][i] = dl * ottOutS;
        x[1][i] = dr * ottOutS;
    }
    for (int b = 0; b < 3; ++b) if (std::fabs (gMax[b]) > std::fabs (meters_.ottGr[b])) meters_.ottGr[b] = gMax[b];
    meters_.compGr = std::max (meters_.compGr, downMax);
}

// Drum punch: a compressor built to keep the hit. Punch lifts the attack of each hit through the compressor,
// Body lifts (or cuts) the ring after it, and Crush blends in a parallel, heavily squashed copy (New York style).
void Engine::runDrumPunch (float* x[2], int n, const float* sc[2])
{
    const float thr = P[cpThresh], ratio = P[cpRatio], knee = P[cpKnee];
    float mkTarget = P[cpMakeup];
    if (P[cpAutoGain] > 0.5f) mkTarget += -thr * (1.f - 1.f / std::max (ratio, 1.f)) * 0.5f;
    const float aC = timeCoef (std::max (P[cpAttack], 0.05f), sr), rC = timeCoef (P[cpRelease], sr);
    const float rmsA = 1.f - timeCoef (6.f, sr), smC = timeCoef (8.f, sr);
    const float fA = timeCoef (0.3f, sr), fR = timeCoef (15.f, sr), sA = timeCoef (20.f, sr), sR = timeCoef (120.f, sr), gC = timeCoef (0.5f, sr);
    const float cA = timeCoef (0.1f, sr), cR = timeCoef (60.f, sr);
    bool useHp, useLp; setupScFilters (useHp, useLp);
    const bool ext = P[cpScExt] > 0.5f && sc[0] != nullptr, listen = P[cpScListen] > 0.5f;
    const float range = P[cpRange], link = P[cpLink] * 0.01f, mix = P[cpMix] * 0.01f;
    const float punch = P[dpPunch] * 0.01f, body = P[dpBody] * 0.01f, crush = P[dpCrush] * 0.01f * 0.8f;
    float grMaxBlock = 0, scPk = 0;

    for (int i = 0; i < n; ++i)
    {
        thrS = thr + smC * (thrS - thr); ratioS = ratio + smC * (ratioS - ratio);
        mkS = mkTarget + smC * (mkS - mkTarget); compMixS = mix + smC * (compMixS - mix);
        const float in[2] = { x[0][i], x[1][i] };
        float s[2];
        for (int ch = 0; ch < 2; ++ch) { s[ch] = detectorIn (ch, in[ch], sc, i, ext, useHp, useLp, 0.f); scPk = std::max (scPk, std::fabs (s[ch])); }
        if (listen) { x[0][i] = s[0]; x[1][i] = s[1]; continue; }

        float lv[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const float pk = std::fabs (s[ch]);
            rms2[ch] += (s[ch] * s[ch] - rms2[ch]) * rmsA;
            lv[ch] = linToDb (pk + (std::sqrt (std::max (rms2[ch], 0.f)) - pk) * 0.1f);
        }
        const float mx = std::max (lv[0], lv[1]);
        lv[0] += link * (mx - lv[0]); lv[1] += link * (mx - lv[1]);
        float depth = 0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float gr = std::max (gainComputer (lv[ch], thrS, ratioS, knee), -range);
            grDb[ch] = gr + (gr < grDb[ch] ? aC : rC) * (grDb[ch] - gr);
            depth = std::max (depth, -grDb[ch]);
        }
        grMaxBlock = std::max (grMaxBlock, depth);

        // transient detector on the (filtered) detector signal
        const float t = std::max (std::fabs (s[0]), std::fabs (s[1]));
        dpFast = t + (t > dpFast ? fA : fR) * (dpFast - t);
        dpSlow = t + (t > dpSlow ? sA : sR) * (dpSlow - t);
        const float sd = linToDb (dpSlow), dd = linToDb (dpFast) - sd;
        const float tgT = dd > 0 ? punch * std::min (dd, 15.f) * 0.7f
                                 : body * std::min (-dd, 15.f) * 0.5f * clampf ((sd + 72.f) / 14.f, 0.f, 1.f);
        dpTg = tgT + gC * (dpTg - tgT);

        // parallel crush path
        const float ci = std::max (std::fabs (in[0]), std::fabs (in[1]));
        crEnv = ci + (ci > crEnv ? cA : cR) * (crEnv - ci);
        crG = gainComputer (linToDb (crEnv), -36.f, 20.f, 2.f) + 12.f;
        const float cLin = dbToLin (crG), mk = dbToLin (mkS);

        for (int ch = 0; ch < 2; ++ch)
        {
            gLin[ch] = dbToLin (grDb[ch]);
            float o = in[ch] * dbToLin (grDb[ch] + dpTg) * mk;
            if (crush > 0.f) o += crush * 0.95f * std::tanh (in[ch] * cLin / 0.95f);
            x[ch][i] = in[ch] + (o - in[ch]) * compMixS;
        }
    }
    meters_.compGr = std::max (meters_.compGr, grMaxBlock);
    meters_.scPk = std::max (meters_.scPk, scPk);
}

// ---------------------------------------------------------------- multiband
void Engine::runMultiband (float* x[2], int n, const float* sc[2])
{
    const int nb = std::max (2, std::min (8, (int) (P[mbBands] + 0.5f)));
    float fr[7];
    fr[0] = P[mbX1];
    for (int k = 1; k < 7; ++k) fr[k] = P[mbX1 + k];
    for (int k = 1; k < 7; ++k) fr[k] = std::max (fr[k], fr[k - 1] * 1.2f);   // keep the crossovers ordered
    for (int k = 0; k < 7; ++k) fr[k] = std::min (fr[k], (float) (sr * 0.45));
    xo.setBands (nb, fr);
    bool anySolo = false, anyExt = false;
    float aC[8], rC[8], thr[8], ratio[8], gain[8], rng_[8]; int mode[8]; bool byp[8], solo[8], scx[8];
    for (int b = 0; b < nb; ++b)
    {
        thr[b] = P[bandParam (b, BF_Thr)]; ratio[b] = P[bandParam (b, BF_Ratio)]; mode[b] = (int) (P[bandParam (b, BF_Mode)] + 0.5f);
        aC[b] = timeCoef (P[bandParam (b, BF_Att)], sr); rC[b] = timeCoef (P[bandParam (b, BF_Rel)], sr);
        gain[b] = P[bandParam (b, BF_Gain)]; rng_[b] = P[bandParam (b, BF_Range)];
        solo[b] = P[bandParam (b, BF_Solo)] > 0.5f; byp[b] = P[bandParam (b, BF_Byp)] > 0.5f;
        scx[b] = P[bandParam (b, BF_Sc)] > 0.5f && sc[0] != nullptr;
        anySolo |= solo[b]; anyExt |= scx[b];
    }
    if (anyExt) xoSc.setBands (nb, fr);
    const bool dynPhase = P[mbPhase] > 0.5f && ! anySolo;
    const float knee = P[mbKnee], rmsA = 1.f - timeCoef (3.f, sr);
    float bands[8][2], scBands[8][2];
    float grMax[8] = {}, lvlMax[8];
    for (int b = 0; b < 8; ++b) lvlMax[b] = -120.f;

    for (int i = 0; i < n; ++i)
    {
        const float in[2] = { x[0][i], x[1][i] };
        xo.process (in, bands);
        if (anyExt) { const float s2[2] = { sc[0][i], sc[1][i] }; xoSc.process (s2, scBands); }
        float outL = dynPhase ? in[0] : 0.f, outR = dynPhase ? in[1] : 0.f;
        for (int b = 0; b < nb; ++b)
        {
            const float* d = scx[b] ? scBands[b] : bands[b];
            const float pk = std::max (std::fabs (d[0]), std::fabs (d[1]));
            bandRms[b] += (pk * pk - bandRms[b]) * rmsA;
            const float lin = 0.5f * (pk + std::sqrt (std::max (bandRms[b], 0.f)));
            const float L = linToDb (lin);
            lvlMax[b] = std::max (lvlMax[b], L);
            float g = 0;
            if (! byp[b])
            {
                const float t = thr[b], r = std::max (ratio[b], 1.f), R = rng_[b];
                if (mode[b] == 0)
                    g = std::max (gainComputer (L, t, r, knee), -R);
                else if (mode[b] == 1)
                {
                    const float slope = r - 1.f;
                    if (knee < 0.05f) g = L < t ? (L - t) * slope : 0.f;
                    else if (L >= t + knee * 0.5f) g = 0.f;
                    else if (L > t - knee * 0.5f) { const float q = t + knee * 0.5f - L; g = -slope * q * q / (2.f * knee); }
                    else g = (L - t) * slope;
                    g = std::max (g, -R);
                }
                else
                {
                    const float slope = 1.f - 1.f / r;
                    if (knee < 0.05f) g = L < t ? (t - L) * slope : 0.f;
                    else if (L >= t + knee * 0.5f) g = 0.f;
                    else if (L > t - knee * 0.5f) { const float q = t + knee * 0.5f - L; g = slope * q * q / (2.f * knee); }
                    else g = (t - L) * slope;
                    g *= clampf ((L + 85.f) / 12.f, 0.f, 1.f);       // never lift the noise floor
                    g = std::min (g, R);
                }
                g += gain[b];
            }
            const float cc = g < bandG[b] ? aC[b] : rC[b];
            bandG[b] = g + cc * (bandG[b] - g);
            if (std::fabs (bandG[b]) > std::fabs (grMax[b])) grMax[b] = bandG[b];
            if (anySolo && ! solo[b]) continue;
            const float lin2 = dbToLin (bandG[b]);
            const float k2 = dynPhase ? lin2 - 1.f : lin2;   // dynamic phase: only the gain *change* passes through the crossover
            outL += bands[b][0] * k2; outR += bands[b][1] * k2;
        }
        x[0][i] = outL; x[1][i] = outR;
    }
    for (int b = 0; b < nb; ++b)
    {
        if (std::fabs (grMax[b]) > std::fabs (meters_.bandGr[b])) meters_.bandGr[b] = grMax[b];
        meters_.bandLvl[b] = std::max (meters_.bandLvl[b], lvlMax[b]);
    }
}

// ---------------------------------------------------------------- clipper
float Engine::clipCurve (int shape, float knee, float v) noexcept
{
    const float a = std::fabs (v);
    float shaped, hard = v > 1.f ? 1.f : (v < -1.f ? -1.f : v);
    switch (shape)
    {
        case 0: return hard;
        case 1: shaped = std::tanh (v); break;
        case 2: { const float u = clampf (v, -1.5f, 1.5f); shaped = u - (4.f / 27.f) * u * u * u; } break;
        case 3: shaped = v >= 0 ? std::tanh (v) : std::tanh (0.8f * v); break;
        case 4: shaped = v >= 0 ? std::tanh (1.4f * v) : -(a / (1.f + a)) * 1.6f; shaped = clampf (shaped, -1.f, 1.f); break;
        default: shaped = std::sin (1.5707963f * v); break;
    }
    return hard + knee * (shaped - hard);
}

void Engine::runClipper (float* x[2], int n)
{
    const int osIdx = std::min (3, std::max (0, (int) (P[ckOS] + 0.5f)));
    const int lat = Oversampler::latencyFor (osIdx);
    const float mix = P[ckMix] * 0.01f;
    const bool asym = cShape == 3 || cShape == 4;
    const float invC = cDrive / cCeil;
    ckMaxIn = 0; ckMaxOut = 0;
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int i = 0; i < n; ++i) { ckDry[ch].push (x[ch][i]); ckScratch[ch][i] = ckDry[ch].read (lat); }
        // drive / ceiling ramp across the chunk (at whatever rate the curve runs) so automation does not zipper
        auto fn = [this, invC] (float* p, int len)
        {
            const float inv0 = ckInvPrev, ceil0 = ckCeilPrev, step = 1.f / (float) std::max (1, len);
            for (int i = 0; i < len; ++i)
            {
                const float f = (float) (i + 1) * step;
                const float v = p[i] * (inv0 + (invC - inv0) * f);
                const float y = clipCurve (cShape, cKnee, v);
                ckMaxIn = std::max (ckMaxIn, std::fabs (v)); ckMaxOut = std::max (ckMaxOut, std::fabs (y));
                p[i] = y * (ceil0 + (cCeil - ceil0) * f);
            }
        };
        if (osIdx == 0) fn (x[ch], n);
        else os.process (ch, x[ch], n, osIdx, fn);
        if (asym) for (int i = 0; i < n; ++i) x[ch][i] = ckDc[ch].process (x[ch][i]);
        if (mix < 0.999f || ckMixPrev < 0.999f)
            for (int i = 0; i < n; ++i)
            {
                const float m = ckMixPrev + (mix - ckMixPrev) * ((float) (i + 1) / (float) n);
                x[ch][i] = ckScratch[ch][i] + (x[ch][i] - ckScratch[ch][i]) * m;
            }
    }
    ckMixPrev = mix; ckInvPrev = invC; ckCeilPrev = cCeil;
    if (ckMaxIn > 1e-6f && ckMaxOut > 1e-6f) meters_.clipRed = std::max (meters_.clipRed, std::max (0.f, linToDb (ckMaxIn) - linToDb (ckMaxOut)));
}
} // namespace cmp
