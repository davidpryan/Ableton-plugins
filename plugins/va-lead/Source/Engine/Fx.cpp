#include "Fx.h"

namespace va
{
void FxChain::prepare(double sampleRate)
{
    sr = (float) sampleRate;
    const int chN = (int) (sr * 0.06f) + 8;
    for (auto& d : chD) d.init(chN);
    dlL.init((int) (sr * 2.2f) + 8); dlR.init((int) (sr * 2.2f) + 8);
    static const float baseLen[kLines] = { 1087, 1283, 1481, 1699, 1877, 2053, 2311, 2579 };
    for (int i = 0; i < kLines; ++i) { rvLen[i] = baseLen[i] * sr / 44100.f; rvLine[i].init((int) (rvLen[i] * 1.6f) + 64); }
    for (auto& d : rvPre) d.init((int) (sr * 0.25f) + 8);
    for (auto& d : rvAp) d.init(2048);
    reset();
}

void FxChain::reset()
{
    for (auto& d : chD) d.clear();
    dlL.clear(); dlR.clear();
    for (auto& d : rvLine) d.clear();
    for (auto& d : rvPre) d.clear();
    for (auto& d : rvAp) d.clear();
    for (auto& o : distTone) o.reset();
    for (auto& o : dlLp) o.reset();
    for (auto& o : rvDamp) o.reset();
    for (int c = 0; c < 2; ++c) { dcX[c] = dcY[c] = 0.f; crushHold[c] = 0.f; phFb[c] = 0.f; flFb[c] = 0.f; dlHpState[c] = dlHpIn[c] = 0.f; for (float& v : phAp[c]) v = 0.f; }
    eqLow[0].reset(); eqMid[0].reset(); eqHigh[0].reset();
    eqLastLow = eqLastMid = eqLastHigh = eqLastF = 1e9f;
    cpEnv = 0.f; grDb = 0.f; phLfo = chLfo = rvLfoPh = 0.f;
    dlTimeL = dlTimeR = 0.f;
}

void FxChain::process(float* L, float* R, int n, const float* p)
{
    if (p[X_DIST_ON] > 0.5f) distortion(L, R, n, p);
    if (p[X_PH_ON] > 0.5f) phaser(L, R, n, p);
    if (p[X_CH_ON] > 0.5f) chorus(L, R, n, p);
    if (p[X_EQ_ON] > 0.5f) eq(L, R, n, p);
    if (p[X_DL_ON] > 0.5f) delay(L, R, n, p);
    if (p[X_RV_ON] > 0.5f) reverb(L, R, n, p);
    if (p[X_CP_ON] > 0.5f) compressor(L, R, n, p); else grDb = 0.f;
    // output safety: soft limiter above 0.85, hard guard against NaN
    for (int i = 0; i < n; ++i)
    {
        for (float* ch : { L, R })
        {
            float x = sanitize(ch[i]);
            const float ax = std::fabs(x);
            if (ax > 0.85f) { const float over = ax - 0.85f; x = (x < 0 ? -1.f : 1.f) * (0.85f + 0.15f * fastTanh(over / 0.15f)); }
            ch[i] = x;
        }
    }
}

void FxChain::distortion(float* L, float* R, int n, const float* p)
{
    const int type = (int) std::lround(p[X_DIST_TYPE]);
    const float drive = p[X_DIST_DRIVE];
    const float pre = 1.f + drive * drive * 30.f;
    const float mix = p[X_DIST_MIX];
    const float toneHz = 800.f * std::pow(25.f, p[X_DIST_TONE]);
    for (auto& o : distTone) o.setCutoff(toneHz, sr);
    const int hold = std::max(1, (int) (1.f + drive * 24.f));
    const float comp = 1.f / std::sqrt(pre * 0.5f + 0.5f);
    float* ch[2] = { L, R };
    for (int c = 0; c < 2; ++c)
    {
        float* x = ch[c];
        for (int i = 0; i < n; ++i)
        {
            const float dry = x[i];
            float v = dry * pre, y = 0.f;
            switch (type)
            {
                case 0: y = fastTanh(v); break;
                case 1: y = clampf(v, -1.f, 1.f); break;
                case 2: { float t = v * 0.5f; y = std::sin(clampf(t, -8.f, 8.f) * kPi * 0.5f); break; }
                case 3:
                {
                    if (--crushCnt[c] <= 0) { crushCnt[c] = hold; crushHold[c] = dry; }
                    const float bits = 14.f - drive * 11.f;
                    const float q = std::pow(2.f, bits);
                    y = std::round(crushHold[c] * q * 0.5f) / (q * 0.5f);
                    y = fastTanh(y * (1.f + drive * 2.f));
                    break;
                }
                default: y = fastTanh(v + 0.35f * v * v + 0.1f) - 0.0997f; break; // asymmetric tube-ish
            }
            if (type != 3) y *= comp * (type == 1 ? 0.8f : 1.f);
            // DC block
            const float dcOut = y - dcX[c] + 0.995f * dcY[c];
            dcX[c] = y; dcY[c] = dcOut;
            const float t = distTone[c].lp(dcOut);
            x[i] = dry * (1.f - mix) + t * mix;
        }
    }
}

void FxChain::phaser(float* L, float* R, int n, const float* p)
{
    const int stages = 4 + 2 * (int) std::lround(p[X_PH_STAGES]);
    const float rate = p[X_PH_RATE], depth = p[X_PH_DEPTH], fb = p[X_PH_FB], mix = p[X_PH_MIX];
    const float inc = kTwoPi * rate / sr;
    float* ch[2] = { L, R };
    float coef[2] = { 0.f, 0.f };
    for (int i = 0; i < n; ++i)
    {
        phLfo += inc; if (phLfo > kTwoPi) phLfo -= kTwoPi;
        if ((i & 7) == 0)   // all-pass coefficient at control rate (sin/pow/tan per sample was a CPU hotspot)
            for (int c = 0; c < 2; ++c)
            {
                const float lfo = 0.5f + 0.5f * std::sin(phLfo + (c ? kPi * 0.5f : 0.f));
                const float fc = 250.f * std::exp2(4.f * (lfo * depth + (1.f - depth) * 0.3f));  // ~250..4000 Hz
                const float tn = std::tan(kPi * clampf(fc, 20.f, sr * 0.4f) / sr);
                coef[c] = (tn - 1.f) / (tn + 1.f);
            }
        for (int c = 0; c < 2; ++c)
        {
            const float a = coef[c];
            const float in = ch[c][i];
            float v = in + phFb[c] * fb;
            for (int s = 0; s < stages; ++s)
            {
                const float y = a * v + phAp[c][s];
                phAp[c][s] = v - a * y;
                v = y;
            }
            phFb[c] = sanitize(fastTanh(v));
            ch[c][i] = in * (1.f - mix) + (in + v) * 0.5f * mix;
        }
    }
}

void FxChain::chorus(float* L, float* R, int n, const float* p)
{
    const int mode = (int) std::lround(p[X_CH_MODE]);
    const float rate = p[X_CH_RATE], depth = p[X_CH_DEPTH], dly = p[X_CH_DELAY], mix = p[X_CH_MIX];
    float baseMs, depthMs, fb = 0.f; int taps;
    switch (mode)
    {
        case 0: baseMs = 6.f + dly * 6.f; depthMs = 1.f + depth * 3.f; taps = 1; break;
        case 1: baseMs = 10.f + dly * 10.f; depthMs = 1.5f + depth * 4.5f; taps = 2; break;
        case 2: baseMs = 12.f + dly * 8.f; depthMs = 2.f + depth * 5.f; taps = 3; break;
        default: baseMs = 0.6f + dly * 5.f; depthMs = 0.2f + depth * 2.5f; taps = 1; fb = 0.55f; break;
    }
    const float inc = kTwoPi * rate / sr;
    float* ch[2] = { L, R };
    for (int i = 0; i < n; ++i)
    {
        chLfo += inc; if (chLfo > kTwoPi) chLfo -= kTwoPi;
        const float inL = L[i], inR = R[i];
        for (int c = 0; c < 2; ++c)
        {
            const float in = ch[c][i];
            chD[c].push(in + (mode == 3 ? flFb[c] * fb : 0.f));
            float wet = 0.f;
            for (int t = 0; t < taps; ++t)
            {
                const float ph = chLfo + (c ? kPi : 0.f) * (mode == 3 ? 0.f : 1.f) + t * kTwoPi / (float) taps + (mode == 3 && c ? 1.0f : 0.f);
                const float d = (baseMs + depthMs * std::sin(ph)) * 0.001f * sr;
                wet += chD[c].read(std::max(1.f, d));
            }
            wet /= (float) taps * (taps > 1 ? 0.7f : 1.f);
            flFb[c] = sanitize(wet);
            ch[c][i] = in * (1.f - mix * 0.5f) + wet * mix * (mode == 2 ? 0.9f : 0.8f);
        }
        (void) inL; (void) inR;
    }
}

void FxChain::eq(float* L, float* R, int n, const float* p)
{
    if (p[X_EQ_LOW] != eqLastLow) { eqLow[0].setLowShelf(120.f, p[X_EQ_LOW], sr); eqLastLow = p[X_EQ_LOW]; }
    if (p[X_EQ_MID] != eqLastMid || p[X_EQ_MIDF] != eqLastF) { eqMid[0].setPeak(p[X_EQ_MIDF], 0.8f, p[X_EQ_MID], sr); eqLastMid = p[X_EQ_MID]; eqLastF = p[X_EQ_MIDF]; }
    if (p[X_EQ_HIGH] != eqLastHigh) { eqHigh[0].setHighShelf(7000.f, p[X_EQ_HIGH], sr); eqLastHigh = p[X_EQ_HIGH]; }
    float* ch[2] = { L, R };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
            ch[c][i] = eqHigh[0].process(eqMid[0].process(eqLow[0].process(ch[c][i], c), c), c);
}

void FxChain::delay(float* L, float* R, int n, const float* p)
{
    const float beatMs = 60000.f / tempo;
    auto timeMs = [&](int syncIdx, float freeMs) { const float b = syncBeats(syncIdx); return b > 0.f ? b * beatMs : freeMs; };
    float tL = clampf(timeMs((int) std::lround(p[X_DL_SYNCL]), p[X_DL_TIMEL]), 1.f, 2000.f) * 0.001f * sr;
    float tR = clampf(timeMs((int) std::lround(p[X_DL_SYNCR]), p[X_DL_TIMER]), 1.f, 2000.f) * 0.001f * sr;
    if (dlTimeL <= 0.f) { dlTimeL = tL; dlTimeR = tR; }
    const float fb = p[X_DL_FB], mix = p[X_DL_MIX];
    const bool ping = p[X_DL_PING] > 0.5f;
    for (auto& o : dlLp) o.setCutoff(p[X_DL_LP], sr);
    const float smooth = 0.0008f;
    for (int i = 0; i < n; ++i)
    {
        dlTimeL += (tL - dlTimeL) * smooth; dlTimeR += (tR - dlTimeR) * smooth;
        const float inL = L[i], inR = R[i];
        const float dL = dlL.read(dlTimeL), dR = dlR.read(dlTimeR);
        float fL = dlLp[0].lp(dL), fR = dlLp[1].lp(dR);
        // high-pass the feedback a little to keep it from building up lows
        const float hL = fL - dlHpIn[0] + 0.995f * dlHpState[0]; dlHpIn[0] = fL; dlHpState[0] = hL;
        const float hR = fR - dlHpIn[1] + 0.995f * dlHpState[1]; dlHpIn[1] = fR; dlHpState[1] = hR;
        if (ping)
        {
            dlL.push(sanitize(fastTanh((inL + inR) * 0.5f + hR * fb)));
            dlR.push(sanitize(fastTanh(hL * fb)));
        }
        else
        {
            dlL.push(sanitize(fastTanh(inL + hL * fb)));
            dlR.push(sanitize(fastTanh(inR + hR * fb)));
        }
        L[i] = inL + dL * mix;
        R[i] = inR + dR * mix;
    }
}

void FxChain::reverb(float* L, float* R, int n, const float* p)
{
    const float size = p[X_RV_SIZE], damp = p[X_RV_DAMP], width = p[X_RV_WIDTH], mix = p[X_RV_MIX];
    const float preSamples = p[X_RV_PRE] * 0.001f * sr;
    const float scale = 0.55f + size * 1.0f;
    const float rt60 = 0.4f + size * size * 9.f;               // seconds
    const float dampHz = 18000.f * std::pow(1.f - damp, 2.f) + 1500.f;
    for (auto& d : rvDamp) d.setCutoff(dampHz, sr);
    float gains[kLines];
    for (int i = 0; i < kLines; ++i) { const float len = rvLen[i] * scale; gains[i] = std::pow(10.f, -3.f * len / (sr * rt60)); }
    const float h = 0.35355339f; // 1/sqrt(8)
    for (int i = 0; i < n; ++i)
    {
        rvPre[0].push(L[i]); rvPre[1].push(R[i]);
        float inL = rvPre[0].read(std::max(1.f, preSamples)), inR = rvPre[1].read(std::max(1.f, preSamples));
        float in = (inL + inR) * 0.5f;
        // input diffusion
        for (int a = 0; a < 4; ++a)
        {
            const float d = rvAp[a].read(rvApLen[a] * sr / 44100.f);
            const float v = in + d * 0.6f;
            rvAp[a].push(v);
            in = d - v * 0.6f;
        }
        float out[kLines];
        for (int l = 0; l < kLines; ++l) out[l] = rvLine[l].read(rvLen[l] * scale);
        // Hadamard-ish mixing (8x8 via butterflies)
        float t[kLines];
        for (int l = 0; l < kLines; ++l) t[l] = out[l];
        for (int step = 1; step < kLines; step <<= 1)
            for (int a = 0; a < kLines; a += step << 1)
                for (int b = a; b < a + step; ++b) { const float x = t[b], y = t[b + step]; t[b] = x + y; t[b + step] = x - y; }
        for (int l = 0; l < kLines; ++l)
        {
            const float fbv = rvDamp[l].lp(t[l] * h) * gains[l];
            rvLine[l].push(sanitize(fastTanh(in * 0.35f + fbv)));
        }
        float wl = 0.f, wr = 0.f;
        for (int l = 0; l < kLines; ++l) { if (l & 1) wr += out[l]; else wl += out[l]; }
        wl *= 0.5f; wr *= 0.5f;
        const float m = (wl + wr) * 0.5f, s = (wl - wr) * 0.5f * width;
        wl = m + s; wr = m - s;
        const float wetGain = mix, dryGain = 1.f - mix * 0.5f;
        L[i] = L[i] * dryGain + wl * wetGain * 1.4f;
        R[i] = R[i] * dryGain + wr * wetGain * 1.4f;
    }
}

void FxChain::compressor(float* L, float* R, int n, const float* p)
{
    const float thr = p[X_CP_THR], ratio = p[X_CP_RATIO];
    const float att = std::exp(-1.f / (std::max(0.05f, p[X_CP_ATT]) * 0.001f * sr));
    const float rel = std::exp(-1.f / (std::max(1.f, p[X_CP_REL]) * 0.001f * sr));
    const float makeup = dbToGain(p[X_CP_MAKEUP]);
    float maxGr = 0.f;
    for (int i = 0; i < n; ++i)
    {
        const float lvl = std::max(std::fabs(L[i]), std::fabs(R[i]));
        cpEnv = lvl > cpEnv ? att * cpEnv + (1.f - att) * lvl : rel * cpEnv + (1.f - rel) * lvl;
        const float db = 20.f * std::log10(std::max(1e-6f, cpEnv));
        const float over = db - thr;
        float gr = 0.f;
        const float knee = 6.f;
        if (over > knee * 0.5f) gr = over * (1.f - 1.f / ratio);
        else if (over > -knee * 0.5f) { const float x = over + knee * 0.5f; gr = (1.f - 1.f / ratio) * x * x / (2.f * knee); }
        maxGr = std::max(maxGr, gr);
        const float g = dbToGain(-gr) * makeup;
        L[i] *= g; R[i] *= g;
    }
    grDb = maxGr;
}
} // namespace va
