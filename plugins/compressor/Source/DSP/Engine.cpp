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
        ckDc[c].setup (sr); compDc[c].setup (sr);
    }
    xo.prepare (sr); xoSc.prepare (sr);
    os.prepare (kMaxBlock);
    fillDefaults (P);
    reset();
}

void Engine::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].reset(); laDelay[c].reset(); ckDry[c].reset();
        scHp[c].reset(); scLp[c].reset(); ckDc[c].reset(); compDc[c].reset();
        rms2[c] = 0; grDb[c] = 0; gLin[c] = 1;
    }
    xo.reset(); xoSc.reset(); os.reset();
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
    if (P[cpEnable] > 0.5f && (int) (P[cpStyle] + 0.5f) != S_Opto)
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
    if (P[cpEnable] > 0.5f) runComp (x, n, sc);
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
