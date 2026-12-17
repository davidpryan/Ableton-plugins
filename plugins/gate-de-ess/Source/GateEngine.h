// Gate and De-ess DSP engine. Header-only and JUCE-free so it can be unit-tested on its own.
// Chain: spectral denoise -> gate/expander -> de-breath -> de-esser.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace gd
{
constexpr int FFT_N = 1024, HOP = 256, BINS = FFT_N / 2 + 1, DISP = 64;
constexpr int LATENCY = FFT_N - 1;   // fixed plug-in latency (samples), reported to the host
constexpr float PI = 3.14159265358979f;

inline float dbToLin (float d) { return std::pow (10.f, d * 0.05f); }
inline float linToDb (float x) { return 20.f * std::log10 (std::max (x, 1e-9f)); }
inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
// y += (1-c) * (x - y), c = exp(-1/(tau*sr)); c=0 means instant
inline float coefFromMs (float ms, double sr) { return ms <= 0.f ? 0.f : (float) std::exp (-1.0 / (0.001 * (double) ms * sr)); }

// ---------------------------------------------------------------- biquad
struct Biquad
{
    enum Type { LP, HP, BP };
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float process (float x)
    {
        const double xd = (double) x, y = b0 * xd + z1;
        z1 = b1 * xd - a1 * y + z2;
        z2 = b2 * xd - a2 * y;
        return (float) y;
    }
    void set (Type t, double f, double q, double sr)
    {
        f = std::min (std::max (f, 10.0), sr * 0.45);
        q = std::max (q, 0.1);
        const double w0 = 2.0 * 3.14159265358979323846 * f / sr, cs = std::cos (w0), sn = std::sin (w0), al = sn / (2.0 * q);
        const double a0 = 1.0 + al;
        if (t == LP)      { b0 = (1 - cs) * 0.5; b1 = 1 - cs; b2 = (1 - cs) * 0.5; }
        else if (t == HP) { b0 = (1 + cs) * 0.5; b1 = -(1 + cs); b2 = (1 + cs) * 0.5; }
        else              { b0 = al; b1 = 0; b2 = -al; }   // band-pass, 0 dB peak gain
        a1 = -2 * cs; a2 = 1 - al;
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
};

// ---------------------------------------------------------------- FFT (radix-2, out of place twiddles, not in-place library)
struct FFT
{
    std::vector<float> cosT, sinT;
    std::vector<int> rev;
    FFT()
    {
        cosT.resize (FFT_N / 2); sinT.resize (FFT_N / 2); rev.resize (FFT_N);
        for (int k = 0; k < FFT_N / 2; ++k)
        {
            const double a = -2.0 * 3.14159265358979323846 * k / FFT_N;
            cosT[(size_t) k] = (float) std::cos (a); sinT[(size_t) k] = (float) std::sin (a);
        }
        int bits = 0; while ((1 << bits) < FFT_N) ++bits;
        for (int i = 0; i < FFT_N; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
    }
    // unscaled transform; inverse = conjugate twiddles
    void run (float* re, float* im, bool inverse) const
    {
        for (int i = 0; i < FFT_N; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
        for (int len = 2; len <= FFT_N; len <<= 1)
        {
            const int half = len >> 1, step = FFT_N / len;
            for (int i = 0; i < FFT_N; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = cosT[(size_t) (j * step)], wi = inverse ? -sinT[(size_t) (j * step)] : sinT[(size_t) (j * step)];
                    const int a = i + j, b = a + half;
                    const float tr = wr * re[b] - wi * im[b], ti = wr * im[b] + wi * re[b];
                    re[b] = re[a] - tr; im[b] = im[a] - ti;
                    re[a] += tr;        im[a] += ti;
                }
        }
    }
};

// ---------------------------------------------------------------- classic spectral denoise
struct Denoise
{
    struct Params { bool enabled = false; float amountDb = 12.f, sens = 0.5f, smooth = 0.5f; bool useLearned = false, learn = false; };

    std::atomic<float> dispSpec[DISP], dispNoise[DISP];   // dBFS-ish, for the editor
    std::atomic<float> reductionDb { 0.f };                // average gain reduction (negative dB)

    Denoise() : fft() {}
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < FFT_N; ++i) win[i] = std::sin (PI * ((float) i + 0.5f) / (float) FFT_N);
        // log-spaced display bands, 40 Hz .. 20 kHz
        for (int b = 0; b <= DISP; ++b)
        {
            const double f = 40.0 * std::pow (20000.0 / 40.0, (double) b / DISP);
            bandEdge[b] = std::min (BINS - 1, std::max (1, (int) std::lround (f * FFT_N / sr)));
        }
        for (int b = 1; b <= DISP; ++b) bandEdge[b] = std::max (bandEdge[b], bandEdge[b - 1] + 0);
        reset();
    }
    void reset()
    {
        for (auto& c : ch) c.reset();
        pos = 0; emitIdx = 0; learnCount = 0; prevLearn = false; reductionSmooth = 0.f;
        for (int b = 0; b < DISP; ++b) { dispSpec[b].store (-120.f); dispNoise[b].store (-120.f); }
        reductionDb.store (0.f);
    }
    bool hasProfile() const { return profileValid; }
    void clearProfile() { profileValid = false; for (auto& c : ch) std::fill (std::begin (c.profile), std::end (c.profile), 0.f); }
    void getProfile (float* out) const { for (int c = 0; c < 2; ++c) std::memcpy (out + c * BINS, ch[c].profile, sizeof (float) * BINS); }
    void setProfile (const float* in)
    {
        for (int c = 0; c < 2; ++c) std::memcpy (ch[c].profile, in + c * BINS, sizeof (float) * BINS);
        profileValid = true;
    }

    void processSample (float inL, float inR, float& outL, float& outR, const Params& p)
    {
        ch[0].inRing[wi] = inL; ch[1].inRing[wi] = inR;
        wi = (wi + 1) & (FFT_N - 1);
        if (++pos == HOP) { pos = 0; processFrame (p); emitIdx = 0; }
        if (emitIdx < HOP) { outL = ch[0].emit[emitIdx]; outR = ch[1].emit[emitIdx]; ++emitIdx; }
        else { outL = outR = 0.f; }
    }

private:
    struct Chan
    {
        float inRing[FFT_N], ola[FFT_N], emit[HOP], smoothPow[BINS], track[BINS], profile[BINS], gain[BINS];
        bool trackInit = false;
        void reset()
        {
            std::fill (std::begin (inRing), std::end (inRing), 0.f); std::fill (std::begin (ola), std::end (ola), 0.f);
            std::fill (std::begin (emit), std::end (emit), 0.f); std::fill (std::begin (smoothPow), std::end (smoothPow), 0.f);
            std::fill (std::begin (track), std::end (track), 0.f); std::fill (std::begin (gain), std::end (gain), 1.f);
            trackInit = false;
            // profile survives reset (it is user data)
        }
    };

    void processFrame (const Params& p)
    {
        const bool learnEdge = p.learn && ! prevLearn;
        if (learnEdge) { learnCount = 0; for (auto& c : ch) std::fill (std::begin (c.profile), std::end (c.profile), 0.f); profileValid = false; }
        prevLearn = p.learn;

        const float gmin = dbToLin (-clampf (p.amountDb, 0.f, 60.f));
        const float alpha = 1.f + 4.f * clampf (p.sens, 0.f, 1.f);
        const float s = clampf (p.smooth, 0.f, 1.f);
        const float upC = 0.95f - 0.6f * s, downC = 0.8f - 0.5f * s;   // gain moves toward target by this fraction per frame
        const bool active = p.enabled;
        float dispPow[BINS], dispNz[BINS];
        double redSum = 0; int redN = 0;

        for (int c = 0; c < 2; ++c)
        {
            Chan& C = ch[c];
            float re[FFT_N], im[FFT_N];
            for (int i = 0; i < FFT_N; ++i) { re[i] = C.inRing[(wi + (size_t) i) & (FFT_N - 1)] * win[i]; im[i] = 0.f; }
            fft.run (re, im, false);

            float gTarget[BINS];
            for (int k = 0; k < BINS; ++k)
            {
                const float P = re[k] * re[k] + im[k] * im[k];
                float noise = 0.f;
                if (p.learn)
                {
                    C.profile[k] += (P - C.profile[k]) / (float) std::min (learnCount + 1, 400);
                }
                else
                {
                    // adaptive minimum tracker (always running so it is ready when switched on)
                    C.smoothPow[k] = C.trackInit ? 0.6f * C.smoothPow[k] + 0.4f * P : P;
                    if (! C.trackInit) C.track[k] = P;
                    else if (C.smoothPow[k] < C.track[k]) C.track[k] = 0.8f * C.track[k] + 0.2f * C.smoothPow[k];
                    else C.track[k] *= 1.0019f;   // ~ +3.5 dB per second at 187 frames/s
                }
                if (p.useLearned) noise = profileValid ? C.profile[k] : 0.f;
                else noise = C.track[k] * 4.0f;   // min-statistics bias compensation (measured on white noise)
                float g = 1.f;
                if (active && ! p.learn && noise > 0.f)
                    g = std::sqrt (std::max (gmin * gmin, 1.f - alpha * noise / (P + 1e-30f)));
                gTarget[k] = g;
                if (c == 0) { dispPow[k] = P; dispNz[k] = p.useLearned ? C.profile[k] : C.track[k] * 4.0f; }
            }
            C.trackInit = true;

            // smooth over time (slow to open, quick-ish to close handled by coefficients) and over frequency
            float gs[BINS];
            for (int k = 0; k < BINS; ++k)
            {
                const float coef = gTarget[k] > C.gain[k] ? upC : downC;
                C.gain[k] += (gTarget[k] - C.gain[k]) * (1.f - coef);
            }
            gs[0] = C.gain[0]; gs[BINS - 1] = C.gain[BINS - 1];
            for (int k = 1; k < BINS - 1; ++k) gs[k] = 0.25f * C.gain[k - 1] + 0.5f * C.gain[k] + 0.25f * C.gain[k + 1];

            for (int k = 0; k < BINS; ++k)
            {
                const float g = active ? gs[k] : 1.f;
                re[k] *= g; im[k] *= g;
                if (k > 0 && k < FFT_N / 2) { re[FFT_N - k] *= g; im[FFT_N - k] *= g; }
            }
            if (active && c == 0)
                for (int k = 4; k < BINS; ++k) { if (k * sr / FFT_N > 12000.0) break; redSum += linToDb (gs[k]); ++redN; }

            fft.run (re, im, true);
            const float scale = 0.5f / (float) FFT_N;
            for (int i = 0; i < FFT_N; ++i) C.ola[i] += re[i] * win[i] * scale;
            std::memcpy (C.emit, C.ola, sizeof (float) * HOP);
            std::memmove (C.ola, C.ola + HOP, sizeof (float) * (FFT_N - HOP));
            std::fill (C.ola + (FFT_N - HOP), C.ola + FFT_N, 0.f);
        }
        if (p.learn) { ++learnCount; profileValid = true; }

        // editor display (channel 0)
        const float off = 20.f * std::log10 ((float) FFT_N / PI);
        for (int b = 0; b < DISP; ++b)
        {
            const int k0 = bandEdge[b], k1 = std::max (bandEdge[b + 1], k0 + 1);
            double sp = 0, nz = 0; int n = 0;
            for (int k = k0; k < std::min (k1, BINS); ++k) { sp += dispPow[k]; nz += dispNz[k]; ++n; }
            if (n == 0) n = 1;
            const float dS = 10.f * std::log10 ((float) (sp / n) + 1e-20f) - off, dN = 10.f * std::log10 ((float) (nz / n) + 1e-20f) - off;
            dispSpec[b].store (0.6f * dispSpec[b].load() + 0.4f * dS);
            dispNoise[b].store (0.8f * dispNoise[b].load() + 0.2f * dN);
        }
        reductionSmooth = 0.7f * reductionSmooth + 0.3f * (redN > 0 ? (float) (redSum / redN) : 0.f);
        reductionDb.store (reductionSmooth);
    }

    FFT fft;
    Chan ch[2];
    float win[FFT_N] {};
    int bandEdge[DISP + 1] {};
    double sr = 44100;
    size_t wi = 0; int pos = 0, emitIdx = HOP, learnCount = 0;
    bool prevLearn = false, profileValid = false;
    float reductionSmooth = 0.f;
};

// ---------------------------------------------------------------- gate / expander
struct Gate
{
    struct Params
    {
        bool enabled = false, expander = false, listen = false;
        float threshold = -45.f, ratio = 4.f, range = 40.f, attackMs = 0.5f, holdMs = 50.f, releaseMs = 150.f, hysteresis = 3.f, keyHp = 20.f, keyLp = 20000.f;
    };
    float keyL = 0.f, keyR = 0.f;   // key-filtered signal (for Listen)
    float gainDb = 0.f;             // current gain (<= 0), for meters

    void prepare (double rate) { sr = rate; detC = coefFromMs (10.f, sr); reset(); lastHp = lastLp = -1.f; }
    void reset() { hpL.reset(); hpR.reset(); lpL.reset(); lpR.reset(); env = 0.f; open = false; holdCnt = 0; gainDb = 0.f; }
    void resetGain() { gainDb = 0.f; open = false; holdCnt = 0; }
    void setParams (const Params& p)
    {
        P = p;
        atkC = coefFromMs (std::max (0.02f, p.attackMs), sr); relC = coefFromMs (std::max (1.f, p.releaseMs), sr);
        holdN = (int) (0.001 * p.holdMs * sr);
        if (p.keyHp != lastHp) { hpL.set (Biquad::HP, p.keyHp, 0.7071, sr); hpR = hpL; hpR.reset(); lastHp = p.keyHp; }
        if (p.keyLp != lastLp) { lpL.set (Biquad::LP, p.keyLp, 0.7071, sr); lpR = lpL; lpR.reset(); lastLp = p.keyLp; }
        useHp = p.keyHp > 25.f; useLp = p.keyLp < 19000.f;
    }
    void process (float& l, float& r)
    {
        keyL = l; keyR = r;
        if (useHp) { keyL = hpL.process (keyL); keyR = hpR.process (keyR); }
        if (useLp) { keyL = lpL.process (keyL); keyR = lpR.process (keyR); }
        const float pk = std::max (std::fabs (keyL), std::fabs (keyR));
        env = pk > env ? pk : pk + detC * (env - pk);
        const float lvl = linToDb (env);
        float target = 0.f;
        if (! P.expander)
        {
            if (! open) { if (lvl > P.threshold) { open = true; holdCnt = holdN; } }
            else
            {
                if (lvl > P.threshold - P.hysteresis) holdCnt = holdN;
                else if (--holdCnt <= 0) open = false;
            }
            target = open ? 0.f : -P.range;
        }
        else
        {
            if (lvl > P.threshold) holdCnt = holdN; else if (holdCnt > 0) --holdCnt;
            if (holdCnt > 0 || lvl > P.threshold) target = 0.f;
            else target = -std::min (P.range, (P.threshold - lvl) * (std::max (P.ratio, 1.f) - 1.f));
        }
        const float c = target > gainDb ? atkC : relC;
        gainDb = target + c * (gainDb - target);
        const float g = dbToLin (gainDb);
        l *= g; r *= g;
    }
private:
    Params P; double sr = 44100;
    Biquad hpL, hpR, lpL, lpR;
    float env = 0.f, detC = 0.f, atkC = 0.f, relC = 0.f, lastHp = -1.f, lastLp = -1.f;
    int holdN = 0, holdCnt = 0; bool open = false, useHp = false, useLp = false;
};

// ---------------------------------------------------------------- de-breath
// Heuristic: a breath is quiet and noisy, with more high-band than low-band energy; voiced speech is not.
struct DeBreath
{
    struct Params { bool enabled = false; float amountDb = 9.f, threshold = -40.f; };
    float gainDb = 0.f;

    void prepare (double rate)
    {
        sr = rate;
        lo.set (Biquad::LP, 900.0, 0.7071, sr); hi.set (Biquad::HP, 3000.0, 0.7071, sr);
        eFast = coefFromMs (8.f, sr); relC = coefFromMs (25.f, sr); atkC = coefFromMs (12.f, sr); lvlRel = coefFromMs (30.f, sr);
        reset();
    }
    void reset() { lo.reset(); hi.reset(); envLo = envHi = lvl = 0.f; gainDb = 0.f; }
    void resetGain() { gainDb = 0.f; }
    void setParams (const Params& p) { P = p; }
    void process (float& l, float& r)
    {
        const float m = 0.5f * (l + r), a = std::fabs (m);
        const float fl = std::fabs (lo.process (m)), fh = std::fabs (hi.process (m));
        envLo += (1.f - eFast) * (fl - envLo); envHi += (1.f - eFast) * (fh - envHi);
        lvl += (1.f - lvlRel) * (a - lvl);   // mean-absolute level, ~30 ms
        const float ratio = envHi / (envLo + 1e-7f);
        const float sRatio = clampf ((ratio - 0.4f) / 0.6f, 0.f, 1.f);
        const float sLevel = clampf ((P.threshold + 3.f - linToDb (lvl)) / 6.f, 0.f, 1.f);
        const float target = -P.amountDb * sRatio * sLevel;
        const float c = target < gainDb ? atkC : relC;
        gainDb = target + c * (gainDb - target);
        const float g = dbToLin (gainDb);
        l *= g; r *= g;
    }
private:
    Params P; double sr = 44100; Biquad lo, hi;
    float envLo = 0.f, envHi = 0.f, lvl = 0.f, eFast = 0.f, relC = 0.f, atkC = 0.f, lvlRel = 0.f;
};

// ---------------------------------------------------------------- de-esser
struct DeEss
{
    struct Params { bool enabled = false, wideband = false, listen = false; float freq = 6500.f, width = 1.5f, threshold = -28.f, range = 10.f; };
    float bandL = 0.f, bandR = 0.f;   // detector band (for Listen)
    float gainDb = 0.f;

    void prepare (double rate) { sr = rate; atkC = coefFromMs (0.4f, sr); relC = coefFromMs (30.f, sr); detRel = coefFromMs (12.f, sr); reset(); lastF = lastQ = -1.f; }
    void reset() { bpL.reset(); bpR.reset(); env = 0.f; gainDb = 0.f; }
    void resetGain() { gainDb = 0.f; }
    void setParams (const Params& p)
    {
        P = p;
        if (p.freq != lastF || p.width != lastQ) { bpL.set (Biquad::BP, p.freq, p.width, sr); bpR = bpL; bpR.reset(); lastF = p.freq; lastQ = p.width; }
    }
    void process (float& l, float& r)
    {
        bandL = bpL.process (l); bandR = bpR.process (r);
        const float pk = std::max (std::fabs (bandL), std::fabs (bandR));
        env = pk > env ? pk : pk + detRel * (env - pk);
        const float over = linToDb (env) - P.threshold;
        const float target = over > 0.f ? -std::min (P.range, over * 0.875f) : 0.f;
        const float c = target < gainDb ? atkC : relC;
        gainDb = target + c * (gainDb - target);
        const float g = dbToLin (gainDb);
        if (P.wideband) { l *= g; r *= g; }
        else { l -= (1.f - g) * bandL; r -= (1.f - g) * bandR; }
    }
private:
    Params P; double sr = 44100; Biquad bpL, bpR;
    float env = 0.f, atkC = 0.f, relC = 0.f, detRel = 0.f, lastF = -1.f, lastQ = -1.f;
};

// ---------------------------------------------------------------- chain
struct Params
{
    Denoise::Params dn; Gate::Params gate; DeBreath::Params db; DeEss::Params ds;
    float outputDb = 0.f;
};
struct Meters { float gate = 0.f, breath = 0.f, deess = 0.f, denoise = 0.f; };   // gain reduction, dB (<= 0)

class Engine
{
public:
    void prepare (double rate)
    {
        sr = rate; dn.prepare (rate); gate.prepare (rate); br.prepare (rate); ds.prepare (rate);
        outGain = 1.f; outC = coefFromMs (20.f, rate);
    }
    void reset() { dn.reset(); gate.reset(); br.reset(); ds.reset(); }
    Denoise dn; Gate gate; DeBreath br; DeEss ds;
    Meters meters;

    // l and r may alias the same buffer-free mono pair: pass stereo=false to process l only.
    void process (float* l, float* r, int n, bool stereo, const Params& p)
    {
        gate.setParams (p.gate); br.setParams (p.db); ds.setParams (p.ds);
        if (! p.gate.enabled) gate.resetGain();
        if (! p.db.enabled) br.resetGain();
        if (! p.ds.enabled) ds.resetGain();
        const float target = dbToLin (p.outputDb);
        float mg = 0.f, mb = 0.f, md = 0.f;
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = stereo ? r[i] : a;
            float x, y;
            dn.processSample (a, b, x, y, p.dn); a = x; b = y;
            if (p.gate.enabled) { gate.process (a, b); mg = std::min (mg, gate.gainDb); }
            if (p.db.enabled)   { br.process (a, b);   mb = std::min (mb, br.gainDb); }
            if (p.ds.enabled)   { ds.process (a, b);   md = std::min (md, ds.gainDb); }
            if (p.gate.enabled && p.gate.listen) { a = gate.keyL; b = gate.keyR; }
            else if (p.ds.enabled && p.ds.listen) { a = ds.bandL; b = ds.bandR; }
            outGain = target + outC * (outGain - target);
            l[i] = a * outGain; if (stereo) r[i] = b * outGain;
        }
        meters.gate = mg; meters.breath = mb; meters.deess = md; meters.denoise = p.dn.enabled ? dn.reductionDb.load() : 0.f;
    }
private:
    double sr = 44100; float outGain = 1.f, outC = 0.f;
};
} // namespace gd
