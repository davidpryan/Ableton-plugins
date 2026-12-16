#include "BloomEngine.h"

namespace bloom
{
static const float kShimBases[8]  = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 61.9f, 71.3f, 79.9f };
static const float kNatBases[8]   = { 7.3f, 9.1f, 11.7f, 13.9f, 17.3f, 19.9f, 23.3f, 29.1f };
static const float kSpaceBases[8] = { 143.f, 171.f, 199.f, 233.f, 271.f, 307.f, 353.f, 397.f };
static const float kRevBases[8]   = { 19.1f, 23.3f, 27.7f, 31.9f, 37.1f, 41.9f, 47.3f, 53.9f };
static const float kRoomMul[4]    = { 0.6f, 0.9f, 1.6f, 2.8f };
// Dattorro plate lengths (samples at 29761 Hz)
static constexpr float kVf = 29761.0f;
static const float kVintTypeScale[4] = { 1.0f, 1.5f, 2.2f, 3.0f };
static const float kVintDampMul[4]   = { 1.0f, 0.8f, 0.65f, 1.0f };
static const float kVintBwHz[4]      = { 14000.f, 9000.f, 6000.f, 12000.f };

void BloomEngine::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate; maxBlock = maxBlockSize;
    const float fs = (float) sr;
    for (auto& d : pd) d.init ((int) (0.52 * sr));

    shim.fdn.prepare (sr, kShimBases, 2.6f);
    static const float dl[2][4] = { { 4.77f, 3.59f, 12.7f, 9.3f }, { 4.2f, 3.9f, 11.3f, 8.6f } };
    for (int c = 0; c < 2; ++c)
    {
        for (int k = 0; k < 4; ++k) { shim.diff[c][k].init ((int) (dl[c][k] * 0.001f * fs)); space.diff[c][k].init ((int) (dl[c][k] * 0.001f * fs * 1.7f)); }
        for (int k = 0; k < 2; ++k) { shim.sh[c][k].prepare (sr); }
        for (int k = 0; k < 3; ++k) nat.diff[c][k].init ((int) (dl[c][k] * 0.001f * fs));
        for (int k = 0; k < 2; ++k) rev.diff[c][k].init ((int) (dl[c][k] * 0.001f * fs));
    }
    space.fdn.prepare (sr, kSpaceBases, 2.6f);
    nat.fdn.prepare (sr, kNatBases, 7.2f);
    nat.er.init ((int) (1.0 * sr)); nat.lateIn.init ((int) (0.3 * sr));
    rev.fdn.prepare (sr, kRevBases, 2.6f);
    classic.prepare (sr);

    // vintage plate
    const float f = fs / kVf, ms = 4.7f;
    static const int ia[4] = { 142, 107, 379, 277 };
    for (int k = 0; k < 4; ++k) vint.inAp[k].init ((int) (ia[k] * f) + 2);
    static const int a1[2] = { 672, 908 }, d1l[2] = { 4453, 4217 }, a2[2] = { 1800, 2656 }, d2l[2] = { 3720, 3163 };
    for (int c = 0; c < 2; ++c)
    {
        vint.ap1[c].init ((int) (a1[c] * f * ms)); vint.d1[c].init ((int) (d1l[c] * f * ms));
        vint.ap2[c].init ((int) (a2[c] * f * ms)); vint.d2[c].init ((int) (d2l[c] * f * ms));
    }

    // natural early reflection tap sets
    for (int t = 0; t < 4; ++t)
    {
        Rng rng (0x1234567u + (uint32_t) t * 977u);
        nat.taps[t].clear();
        const int cnt = 18;
        for (int k = 0; k < cnt; ++k)
        {
            const float u = ((float) k + rng.uniform() * 0.7f) / (float) cnt;
            const float ms2 = 3.0f + 85.0f * std::pow (u, 1.5f);
            const float amp = 0.85f * std::exp (-ms2 / 55.0f) * (rng.uniform() > 0.5f ? 1.0f : -1.0f);
            const float pan = rng.uniform();
            nat.taps[t].push_back ({ ms2, amp * std::sqrt (pan), amp * std::sqrt (1.0f - pan) });
        }
    }

    // reverse buffers
    rev.maxLen = (int) (4.2 * sr);
    for (int c = 0; c < 2; ++c) { rev.bufA[c].assign ((size_t) rev.maxLen, 0.f); rev.bufB[c].assign ((size_t) rev.maxLen, 0.f); rev.cap[c] = rev.bufA[c].data(); rev.play[c] = rev.bufB[c].data(); }

    inEnv.set (3.0f, 120.0f, sr); duckEnv.set (4.0f, 180.0f, sr); scEnv.set (4.0f, 180.0f, sr);
    sMix.setTime (0.02f, sr); sOut.setTime (0.02f, sr); sWidth.setTime (0.02f, sr); sDuck.setTime (0.02f, sr);
    sPre.setTime (0.08f, sr); sFreezeIn.setTime (0.03f, sr); sKillOut.setTime (0.005f, sr);
    reset();
}

void BloomEngine::resetMode (int m)
{
    switch (m)
    {
        case Shimmer:
            shim.fdn.clear();
            for (auto& r : shim.diff) for (auto& a : r) a.clear();
            for (auto& r : shim.sh) for (auto& s : r) s.clear();
            for (auto& t : shim.tone) t.clear();
            shim.injL = shim.injR = 0; break;
        case Vintage:
            for (auto& a : vint.inAp) a.clear();
            vint.bw.clear();
            for (int c = 0; c < 2; ++c) { vint.d1[c].clear(); vint.d2[c].clear(); vint.ap1[c].clear(); vint.ap2[c].clear(); vint.damp[c].clear(); }
            vint.feedL = vint.feedR = 0; break;
        case Natural:
            nat.fdn.clear(); nat.er.clear(); nat.lateIn.clear();
            for (auto& r : nat.diff) for (auto& a : r) a.clear();
            break;
        case Space:
            space.fdn.clear(); for (auto& r : space.diff) for (auto& a : r) a.clear();
            space.tailAge = 0; break;
        case Reverse:
            for (int c = 0; c < 2; ++c) { std::fill (rev.bufA[c].begin(), rev.bufA[c].end(), 0.f); std::fill (rev.bufB[c].begin(), rev.bufB[c].end(), 0.f); }
            rev.idx = 0; rev.playLen = 0; rev.fdn.clear();
            for (auto& r : rev.diff) for (auto& a : r) a.clear();
            break;
        default: classic.reset (m); break;
    }
}

void BloomEngine::reset()
{
    for (int m = 0; m < NumModes; ++m) resetMode (m);
    for (auto& d : pd) d.clear();
    for (auto& r : lc) for (auto& o : r) o.clear();
    for (auto& r : hc) for (auto& o : r) o.clear();
    inEnv.env = duckEnv.env = scEnv.env = 0;
    needSnap = true;
    prevMode = -1; xfade = 1.0f; quietSamples = (int) sr; swellPos = 1.0e9f;
    convGain = 1.0f; convTarget = 1.0f;
    inPeak = outPeak = 0;
}

void BloomEngine::configureMode (int m, const EngineParams& p, int n)
{
    const float killGain = sKill.v;
    const float scale = sizeScale (p.size);
    switch (m)
    {
        case Shimmer:
        {
            shim.fdn.setParams (scale, p.decay, p.freeze, p.diffusion, p.modDepth, p.modRate, p.hiDampHz, p.bassMult, killGain);
            const float g = 0.22f + 0.45f * p.diffusion;
            for (auto& r : shim.diff) for (auto& a : r) a.g = g;
            for (int c = 0; c < 2; ++c)
            {
                shim.sh[c][0].setSemitones (p.pitch1); shim.sh[c][1].setSemitones (p.pitch2);
                shim.tone[c].setCutoff (p.shimToneHz, sr);
            }
            break;
        }
        case Vintage:
        {
            const int t = std::max (0, std::min (3, p.vintType));
            const float f = (float) sr / kVf;
            vint.tgtScale = kVintTypeScale[t] * (0.5f + 1.0f * p.size);
            const float thalf = 0.363f * vint.tgtScale;
            vint.gHalf = (p.freeze ? 1.0f : std::pow (10.0f, -3.0f * thalf / std::max (0.05f, p.decay))) * killGain;
            vint.gHalf = std::min (vint.gHalf, 1.0f);
            const float dampHz = p.freeze ? 20000.0f : p.hiDampHz * kVintDampMul[t];
            for (auto& d : vint.damp) d.setCutoff (dampHz, sr);
            vint.bw.setCutoff (kVintBwHz[t], sr);
            const float d = 0.6f + 0.4f * p.diffusion;
            vint.inAp[0].g = vint.inAp[1].g = 0.75f * d; vint.inAp[2].g = vint.inAp[3].g = 0.625f * d;
            vint.dd1 = 0.7f * d; vint.dd2 = 0.5f * d;
            for (int c = 0; c < 2; ++c) { vint.ap1[c].g = vint.dd1; vint.ap2[c].g = vint.dd2; }
            vint.modS = p.modDepth * 14.0f * f;
            vint.modInc = (0.2f + 1.6f * p.modRate) / (float) sr;
            vint.holdN = 1 + (int) (p.age * 3.0f);
            vint.quant = std::pow (2.0f, 15.0f - p.age * 7.0f);
            vint.drive = 1.0f + p.age * 1.5f;
            break;
        }
        case Natural:
        {
            const int t = std::max (0, std::min (3, p.roomType));
            nat.tgtScale = kRoomMul[t] * scale;
            nat.fdn.setParams (nat.tgtScale, p.decay, p.freeze, p.diffusion, p.modDepth, p.modRate, p.hiDampHz, p.bassMult, killGain);
            const float g = 0.25f + 0.4f * p.diffusion;
            for (auto& r : nat.diff) for (auto& a : r) a.g = g;
            nat.erLevel = p.erLevel; nat.lateGain = 1.0f;
            break;
        }
        case Space:
        {
            if (inEnv.env > 0.01f) space.tailAge = 0; else space.tailAge += (float) n / (float) sr;
            const float ageN = std::min (1.0f, space.tailAge / std::max (1.0f, p.decay));
            const float bend = 1.0f + 3.0f * std::max (0.0f, p.gravity) * ageN;
            space.fdn.setParams (scale, p.decay, p.freeze, p.diffusion, std::min (1.0f, p.modDepth * 1.3f), p.modRate, p.hiDampHz, p.bassMult, killGain, bend);
            const float g = 0.2f + 0.4f * p.diffusion;
            for (auto& r : space.diff) for (auto& a : r) a.g = g;
            break;
        }
        case Reverse:
        {
            rev.fdn.setParams (scale * 0.8f, p.decay, p.freeze, p.diffusion, p.modDepth, p.modRate, p.hiDampHz, p.bassMult, killGain);
            for (auto& r : rev.diff) for (auto& a : r) a.g = 0.3f + 0.3f * p.diffusion;
            break;
        }
        default: classic.configure (m, p, n, killGain, inEnv.env); break;
    }
}

void BloomEngine::tickMode (int m, float l, float r, float& oL, float& oR)
{
    switch (m)
    {
        case Shimmer:
        {
            float uL = l, uR = r;
            for (int k = 0; k < 4; ++k) { uL = shim.diff[0][k].process (uL); uR = shim.diff[1][k].process (uR); }
            shim.fdn.tick (uL, uR, shim.injL, shim.injR, oL, oR);
            const float tl = shim.tone[0].lp (oL), tr = shim.tone[1].lp (oR);
            const float a1 = shimTarget1, a2 = shimTarget2;
            shim.injL = (shim.sh[0][0].process (tl) * a1 + shim.sh[0][1].process (tl) * a2);
            shim.injR = (shim.sh[1][0].process (tr) * a1 + shim.sh[1][1].process (tr) * a2);
            break;
        }
        case Vintage:
        {
            auto& v = vint;
            const float f = (float) sr / kVf;
            v.curScale += 0.0004f * (v.tgtScale - v.curScale);
            const float s = f * v.curScale;
            v.phase += v.modInc; if (v.phase >= 1.0f) v.phase -= 1.0f;
            const float lfo = fastSin (v.phase) * v.modS, lfo2 = fastSin (v.phase + 0.5f >= 1.0f ? v.phase - 0.5f : v.phase + 0.5f) * v.modS;
            float x = v.bw.lp (0.5f * (l + r));
            for (auto& a : v.inAp) x = a.process (x);
            // left half
            float a = v.ap1[0].process (x + v.feedR, 672.0f * s + lfo);
            v.d1[0].push (a);
            float t = v.damp[0].lp (v.d1[0].read (4453.0f * s)) * v.gHalf;
            t = v.ap2[0].process (t, 1800.0f * s);
            v.d2[0].push (t);
            v.feedL = loopSat (v.d2[0].read (3720.0f * s));
            // right half
            a = v.ap1[1].process (x + v.feedL, 908.0f * s + lfo2);
            v.d1[1].push (a);
            t = v.damp[1].lp (v.d1[1].read (4217.0f * s)) * v.gHalf;
            t = v.ap2[1].process (t, 2656.0f * s);
            v.d2[1].push (t);
            v.feedR = loopSat (v.d2[1].read (3163.0f * s));
            auto tap = [&] (const DelayLine& d, float n) { return d.readInt (std::max (1, std::min ((int) (n * s), d.mask - 4))); };
            const float yl = tap (v.d1[1], 266) + tap (v.d1[1], 2974) - tap (v.ap2[1].d, 1913) + tap (v.d2[1], 1996)
                           - tap (v.d1[0], 1990) - tap (v.ap2[0].d, 187) - tap (v.d2[0], 1066);
            const float yr = tap (v.d1[0], 353) + tap (v.d1[0], 3627) - tap (v.ap2[0].d, 1228) + tap (v.d2[0], 2673)
                           - tap (v.d1[1], 2111) - tap (v.ap2[1].d, 335) - tap (v.d2[1], 121);
            oL = yl * 0.6f; oR = yr * 0.6f;
            if (v.holdN > 1 || v.quant < 32000.f)       // "Age": sample-rate reduction + quantisation + drive
            {
                if (v.holdCount++ % v.holdN == 0) { v.holdL = oL; v.holdR = oR; }
                const float q = v.quant, dr = v.drive;
                oL = std::tanh (std::round (v.holdL * q) / q * dr) / dr;
                oR = std::tanh (std::round (v.holdR * q) / q * dr) / dr;
            }
            break;
        }
        case Natural:
        {
            nat.curScale += 0.0004f * (nat.tgtScale - nat.curScale);
            nat.er.push (0.5f * (l + r));
            const int t = std::max (0, std::min (3, cp.roomType));
            const float fs = (float) sr * 0.001f * nat.curScale;
            float eL = 0, eR = 0;
            for (const auto& tp : nat.taps[t])
            {
                const float v = nat.er.read (std::max (1.0f, std::min (tp.ms * fs, (float) nat.er.mask - 8.0f)));
                eL += v * tp.gl; eR += v * tp.gr;
            }
            const float lin = nat.er.read (std::max (1.0f, std::min (12.0f * fs, (float) nat.er.mask - 8.0f)));
            float uL = lin, uR = lin;
            for (int k = 0; k < 3; ++k) { uL = nat.diff[0][k].process (uL); uR = nat.diff[1][k].process (uR); }
            float fl, fr;
            nat.fdn.tick (uL, uR, 0, 0, fl, fr);
            oL = eL * nat.erLevel * 1.4f + fl * nat.lateGain;
            oR = eR * nat.erLevel * 1.4f + fr * nat.lateGain;
            break;
        }
        case Space:
        {
            float uL = l, uR = r;
            for (int k = 0; k < 4; ++k) { uL = space.diff[0][k].process (uL); uR = space.diff[1][k].process (uR); }
            space.fdn.tick (uL, uR, 0, 0, oL, oR);
            break;
        }
        case Convolution:
        {
            if (!curConv) { oL = oR = 0; break; }
            convGain += 0.01f * (convTarget - convGain);
            // Kill: the convolver has no feedback gain to zero, so gate its input and output instead
            // (otherwise Kill did nothing in this mode).
            const float k = sKill.v;
            oL = curConv->ch[0].tick (*curConv->ir, 0, l * k) * convGain * k;
            oR = curConv->ch[1].tick (*curConv->ir, 1, r * k) * convGain * k;
            break;
        }
        case Reverse:
        {
            auto& R = rev;
            R.cap[0][R.idx] = l; R.cap[1][R.idx] = r;
            float pl = 0, pr = 0;
            if (R.idx < R.playLen)
            {
                const float u = (float) R.idx / (float) R.playLen;
                const float sh = cp.swellShape;
                float w = (1.0f - sh) + sh * u * u;
                w *= std::min (1.0f, (float) R.idx / (0.005f * (float) sr));
                w *= std::min (1.0f, (float) (R.playLen - R.idx) / (0.002f * (float) sr));
                w *= sKill.v;   // Kill also silences the reversed swell, not just its reverb tail
                pl = R.play[0][R.playLen - 1 - R.idx] * w; pr = R.play[1][R.playLen - 1 - R.idx] * w;
            }
            float uL = pl, uR = pr;
            for (int k = 0; k < 2; ++k) { uL = R.diff[0][k].process (uL); uR = R.diff[1][k].process (uR); }
            float fl, fr;
            R.fdn.tick (uL * 0.7f, uR * 0.7f, 0, 0, fl, fr);
            oL = pl * 0.8f + fl; oR = pr * 0.8f + fr;
            if (++R.idx >= R.segLen)
            {
                std::swap (R.cap[0], R.play[0]); std::swap (R.cap[1], R.play[1]);
                R.playLen = R.segLen; R.idx = 0;
                double len = cp.swellSync ? cp.swellQuarters * 60.0 / std::max (20.0, cp.bpm) * sr : (double) cp.swellMs * 0.001 * sr;
                R.segLen = (int) std::max (0.1 * sr, std::min (len, (double) R.maxLen - 4));
            }
            break;
        }
        default: classic.tick (m, l, r, oL, oR); break;
    }
}

void BloomEngine::process (const float* inL, const float* inR, const float* scL, const float* scR,
                           float* outL, float* outR, int n, const EngineParams& p)
{
    cp = p;
    if (needSnap)
    {
        needSnap = false;
        sFreezeIn.snap (p.freeze ? 0.0f : 1.0f); sKill.snap (p.kill ? 0.0f : 1.0f); sKillOut.snap (p.kill ? 0.0f : 1.0f);
        sMix.snap (p.mix); sOut.snap (dbToGain (p.outputDb)); sWidth.snap (p.width); sDuck.snap (p.duck);
        sPre.snap (p.predelayMs * 0.001f * (float) sr);
        curMode = p.mode;
        if (curMode == Reverse) { rev.segLen = (int) (0.5 * sr); }
        vint.curScale = vint.tgtScale = kVintTypeScale[std::max (0, std::min (3, p.vintType))] * (0.5f + p.size);
        nat.curScale = nat.tgtScale = kRoomMul[std::max (0, std::min (3, p.roomType))] * sizeScale (p.size);
        classic.snap (p);
    }
    // mode switching with equal-power crossfade
    if (p.mode != curMode)
    {
        prevMode = curMode; curMode = p.mode; xfade = 0.0f;
        resetMode (curMode);
        if (curMode == Reverse) { rev.idx = 0; rev.playLen = 0; rev.segLen = (int) (0.5 * sr); }
    }
    // pending convolution swap
    if (pendingConv)
    {
        if (!curConv || (curMode != Convolution && prevMode != Convolution))
        {
            retired = std::move (curConv); curConv = std::move (pendingConv); pendingConv.reset();
            convGain = 0.0f; convTarget = 1.0f;
        }
        else convTarget = 0.0f;
    }
    // block-rate smoothing of kill
    sKill.v += std::min (1.0f, (float) n / (0.02f * (float) sr)) * ((p.kill ? 0.0f : 1.0f) - sKill.v);
    if (p.mode == Reverse || prevMode == Reverse)
    {
        if (p.swellSync && p.playing && p.ppq >= 0.0 && rev.segLen > 0)
        {
            const double expected = std::fmod (p.ppq / p.swellQuarters, 1.0) * rev.segLen;
            if (std::fabs (expected - rev.idx) > 32.0 && expected < rev.segLen) rev.idx = (int) expected;
        }
        if (rev.segLen > rev.maxLen - 4) rev.segLen = rev.maxLen - 4;
    }
    configureMode (curMode, p, n);
    if (prevMode >= 0) configureMode (prevMode, p, n);
    shimTarget1 = p.shim1 * 0.5f * (p.freeze ? 0.4f : 1.0f);
    shimTarget2 = p.shim2 * 0.5f * (p.freeze ? 0.4f : 1.0f);
    for (int c = 0; c < 2; ++c)
    {
        lc[c][0].setCutoff (p.lowCutHz, sr); lc[c][1].setCutoff (p.lowCutHz, sr);
        hc[c][0].setCutoff (p.highCutHz, sr); hc[c][1].setCutoff (p.highCutHz, sr);
    }
    const bool useLc = p.lowCutHz > 21.0f, useHc = p.highCutHz < 19500.0f;
    const float tgtOut = dbToGain (p.outputDb);
    const float bloomSec = std::max (p.bloom * 4.0f, ((curMode == Space || curMode == HugeSpace) && p.gravity < 0) ? -p.gravity * 4.0f : 0.0f);
    const float xfStep = 1.0f / (0.05f * (float) sr);
    float pkIn = 0, pkOut = 0;

    for (int i = 0; i < n; ++i)
    {
        const float xl = inL[i], xr = inR[i];
        const float sl = scL ? scL[i] : xl, sr_ = scR ? scR[i] : xr;
        pkIn = std::max (pkIn, std::max (std::fabs (xl), std::fabs (xr)));
        const float env = inEnv.tick (std::max (std::fabs (xl), std::fabs (xr)));
        const float scE = scEnv.tick (std::max (std::fabs (sl), std::fabs (sr_)));
        // bloom: swell the input in after each new onset
        if (env > 0.003f) { if (quietSamples > (int) (0.15 * sr)) swellPos = 0; quietSamples = 0; }
        else if (quietSamples < 1000000) ++quietSamples;
        swellPos += 1.0f;
        float swellGain = 1.0f;
        if (bloomSec > 0.001f) { const float u = std::min (1.0f, swellPos / (bloomSec * (float) sr)); swellGain = u * u * (3.0f - 2.0f * u); }
        // Auto-Swell: a volume swell on every new note (dry too, by Dry Swell), weighted by the mode crossfade
        float autoG = 1.0f;
        if (curMode == AutoSwell || prevMode == AutoSwell)
        {
            const float g = classic.swellGain (xl, xr);
            const float w = prevMode < 0 ? 1.0f : (curMode == AutoSwell ? std::sin (xfade * 1.5707963f) : std::cos (xfade * 1.5707963f));
            autoG = 1.0f - w * (1.0f - g);
        }
        const float dryAuto = 1.0f - p.autoDry * (1.0f - autoG);
        const float gin = swellGain * autoG * sFreezeIn.tick (p.freeze ? 0.0f : 1.0f);
        pd[0].push (xl * gin); pd[1].push (xr * gin);
        const float pre = sPre.tick (p.predelayMs * 0.001f * (float) sr);
        float dl, dr;
        if (pre < 1.0f) { dl = pd[0].readInt (0) * (1.0f - pre) + pd[0].read (1.0f) * pre; dr = pd[1].readInt (0) * (1.0f - pre) + pd[1].read (1.0f) * pre; }
        else { dl = pd[0].read (pre); dr = pd[1].read (pre); }

        float wl, wr;
        tickMode (curMode, dl, dr, wl, wr);
        if (prevMode >= 0)
        {
            float pl, pr;
            tickMode (prevMode, dl, dr, pl, pr);
            const float a = xfade * 1.5707963f;
            wl = pl * std::cos (a) + wl * std::sin (a); wr = pr * std::cos (a) + wr * std::sin (a);
            xfade += xfStep;
            if (xfade >= 1.0f) { prevMode = -1; xfade = 1.0f; }
        }
        // wet filters
        if (useLc) { wl = lc[0][1].hp (lc[0][0].hp (wl)); wr = lc[1][1].hp (lc[1][0].hp (wr)); }
        if (useHc) { wl = hc[0][1].lp (hc[0][0].lp (wl)); wr = hc[1][1].lp (hc[1][0].lp (wr)); }
        // kill: the loop gains drop to zero (emptying the tank while held), and the wet output is
        // gated with a 5 ms fade so the cut is immediate even for long delay lines (Space, Vintage).
        const float kg = sKillOut.tick (p.kill ? 0.0f : 1.0f);
        wl *= kg; wr *= kg;
        // ducking
        const float dk = sDuck.tick (p.duck);
        const float duckGain = 1.0f - dk * clampf ((scE - 0.01f) * 8.0f, 0.0f, 1.0f);
        wl *= duckGain; wr *= duckGain;
        // width
        const float wd = sWidth.tick (p.width);
        const float m = 0.5f * (wl + wr), sd = 0.5f * (wl - wr) * wd;
        wl = m + sd; wr = m - sd;
        // mix
        const float mx = sMix.tick (p.mix);
        const float wetG = std::sin (mx * 1.5707963f), dryG = std::cos (mx * 1.5707963f);
        const float og = sOut.tick (tgtOut);
        const float ol = (xl * dryG * dryAuto + wl * wetG) * og, orr = (xr * dryG * dryAuto + wr * wetG) * og;
        outL[i] = ol; outR[i] = orr;
        pkOut = std::max (pkOut, std::max (std::fabs (ol), std::fabs (orr)));
    }
    if (pendingConv && convGain <= 0.0005f)
    {
        retired = std::move (curConv); curConv = std::move (pendingConv); pendingConv.reset();
        convGain = 0.0f; convTarget = 1.0f;
    }
    // block peak with release
    const float rel = std::exp (-(float) n / (0.25f * (float) sr));
    inPeak = std::max (pkIn, inPeak * rel); outPeak = std::max (pkOut, outPeak * rel);
}
} // namespace bloom
