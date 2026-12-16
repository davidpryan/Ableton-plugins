#include "dsp/fx/Reverb.h"
#include <bit>

namespace tessera::fx
{

namespace
{
    // Base line lengths in ms at size = 1 (mutually non-harmonic)
    constexpr float kBaseMs[8] = { 29.7f, 37.1f, 41.9f, 47.3f, 53.9f, 61.1f, 67.7f, 74.3f };
    constexpr float kApMsL[4] = { 2.96f, 2.23f, 7.90f, 5.77f };
    constexpr float kApMsR[4] = { 3.15f, 2.36f, 8.27f, 6.12f };
    constexpr float kHad = 0.35355339f;   // 1 / sqrt (8)

    inline float sgn (int r, int c) noexcept { return (std::popcount ((unsigned) (r & c)) & 1) ? -1.0f : 1.0f; }

    /** In-place orthonormal 8x8 Hadamard transform. */
    inline void hadamard (float* x) noexcept
    {
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h * 2)
                for (int j = i; j < i + h; ++j) { const float a = x[j], b = x[j + h]; x[j] = a + b; x[j + h] = a - b; }
        for (int i = 0; i < 8; ++i) x[i] *= kHad;
    }
}

void ReverbEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& l : line) l.prepare ((int) (0.2 * sr));
    for (auto& p : pre) p.prepare ((int) (0.26 * sr));
    for (int i = 0; i < 4; ++i)
    {
        diffuse[0][i].prepare ((int) (kApMsL[i] * 0.001 * sr), 0.62f);
        diffuse[1][i].prepare ((int) (kApMsR[i] * 0.001 * sr), 0.62f);
    }
    const double blockRate = sr / kSub;
    size.setup (blockRate, 250.0f); decay.setup (blockRate, 80.0f); damp.setup (blockRate, 50.0f);
    lowHz.setup (blockRate, 50.0f); modAmt.setup (blockRate, 50.0f); freeze.setup (blockRate, 120.0f);
    preMs.setup (sr, 80.0f); width.setup (sr, 30.0f); mix.setup (sr, 20.0f);
    reset();
}

void ReverbEffect::reset()
{
    for (auto& l : line) l.clear();
    for (auto& p : pre) p.clear();
    for (auto& a : diffuse) for (auto& s : a) s.clear();
    lowCut.reset();
    for (int i = 0; i < N; ++i) { lp[i] = 0.0f; modPhase[i] = (float) i / N; curLen[i] = lenEnd[i] = 0.0f; }
    primed = false;
}

void ReverbEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    const float dec = std::max (0.1f, pv (v, PID::fxReverbDecay));
    size.set (std::clamp (pv (v, PID::fxReverbSize), 0.0f, 1.0f)); decay.set (dec);
    preMs.set (pv (v, PID::fxReverbPre)); damp.set (std::clamp (pv (v, PID::fxReverbDamp), 0.0f, 1.0f));
    lowHz.set (std::log2 (pv (v, PID::fxReverbLow))); width.set (pv (v, PID::fxReverbWidth));
    modAmt.set (pv (v, PID::fxReverbMod)); freeze.set (pvBool (v, PID::fxReverbFreeze) ? 1.0f : 0.0f);
    mix.set (pv (v, PID::fxReverbMix));
    if (! primed)
    {
        size.snap (size.t); decay.snap (decay.t); preMs.snap (preMs.t); damp.snap (damp.t); lowHz.snap (lowHz.t);
        width.snap (width.t); modAmt.snap (modAmt.t); freeze.snap (freeze.t); mix.snap (mix.t);
        for (int i = 0; i < N; ++i) lenEnd[i] = curLen[i] = (0.3f + 1.5f * size.v) * kBaseMs[i] * 0.001f * (float) sr;
        primed = true;
    }
    tail.store (pvBool (v, PID::fxReverbFreeze) ? 30.0 : dec * 1.5);

    float len0[N], gain[N], inGain = 1.0f, dampC = 1.0f;
    float pL[N], pR[N];     // injection / output sign rows
    for (int i = 0; i < N; ++i) { pL[i] = sgn (1, i); pR[i] = sgn (2, i); }
    const float lenToSamp = 0.001f * (float) sr;

    for (int i = 0; i < n; ++i)
    {
        if ((i % kSub) == 0)
        {
            const float sz = size.next(), dm = damp.next(), fr = freeze.next(), mdAmt = modAmt.next(), d = decay.next();
            inGain = 1.0f - fr;
            const float openC = 1.0f;
            const float fc = 18000.0f * std::pow (0.07f, dm);               // damping cutoff 18 kHz .. 1.3 kHz
            dampC = onePoleCoef (sr, fc) * (1.0f - fr) + openC * fr;
            const float scale = 0.3f + 1.5f * sz;
            for (int k = 0; k < N; ++k)
            {
                const float target = scale * kBaseMs[k] * lenToSamp;
                curLen[k] += 0.04f * (target - curLen[k]);
                modPhase[k] = wrap01 (modPhase[k] + (0.07f + 0.043f * (float) k) * kSub / (float) sr);
                len0[k] = lenEnd[k];
                lenEnd[k] = curLen[k] + mdAmt * 0.0007f * (float) sr * std::sin (kTwoPi * modPhase[k]);
                // per-pass gain so the loop decays 60 dB in `decay` seconds
                const float g = std::exp (-6.9078f * (curLen[k] / (float) sr) / d);
                gain[k] = g * (1.0f - fr) + 0.99998f * fr;
            }
            lowCut.setHighpass (sr, std::exp2 (lowHz.next()), 0.7071);
        }
        const float t = (float) (i % kSub) / (float) kSub;

        // pre-delay and input diffusion
        const float xl = io[0][i], xr = io[1][i];
        const float pd = preMs.next() * lenToSamp;
        float in[2] = { xl, xr };
        for (int c = 0; c < 2; ++c)
        {
            float s = pd < 2.0f ? in[c] : pre[c].read (pd);
            pre[c].write (in[c]);
            for (auto& a : diffuse[c]) s = a.process (s);
            in[c] = s * inGain;
        }

        float y[N], z[N];
        for (int k = 0; k < N; ++k)
        {
            const float raw = line[k].read (len0[k] + t * (lenEnd[k] - len0[k]));
            lp[k] += dampC * (raw - lp[k]);
            if (std::fabs (lp[k]) < 1e-20f) lp[k] = 0.0f;
            y[k] = lp[k];
            z[k] = y[k];
        }
        hadamard (z);
        float oL = 0, oR = 0;
        for (int k = 0; k < N; ++k)
        {
            line[k].write (z[k] * gain[k] + 0.35f * (pL[k] * in[0] + pR[k] * in[1]));
            oL += sgn (3, k) * y[k];
            oR += sgn (5, k) * y[k];
        }
        oL *= 0.5f; oR *= 0.5f;

        // wet post: low cut then mid/side width
        oL = lowCut.process (0, oL);
        oR = lowCut.process (1, oR);
        const float w = width.next(), mid = 0.5f * (oL + oR), side = 0.5f * (oL - oR) * w;
        oL = mid + side; oR = mid - side;

        float dg, wg;
        djMix (mix.next(), dg, wg);
        io[0][i] = xl * dg + oL * wg;
        io[1][i] = xr * dg + oR * wg;
    }
}

} // namespace tessera::fx
