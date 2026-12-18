#include "Talkbox.h"

namespace vm::dsp
{
static void hann (std::vector<float>& w, int n)
{
    w.resize ((size_t) n);
    for (int i = 0; i < n; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * ((float) i + 0.5f) / (float) n);
}

// ============================================================ Whitener

void Whitener::prepare (double sampleRate)
{
    sr = sampleRate;
    win = std::max (256, (int) std::lround (0.021 * sr));
    hop = std::max (32, win / 8);
    ring.assign ((size_t) win, 0.0f);
    frame.assign ((size_t) win, 0.0f);
    hann (window, win);
    // symmetric mean-square average: a whitened harmonic carrier is a peaky pulse train, so a
    // fast-attack follower would normalise to its peaks instead of its power
    rmsAtk = onePoleCoef (20.0f, sr);
    rmsRel = onePoleCoef (20.0f, sr);
    reset();
}

void Whitener::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    aCur.fill (0.0f); aStep.fill (0.0f); histL.fill (0.0f); histR.fill (0.0f);
    aCur[0] = 1.0f;
    rmsL = rmsR = 0;
    pos = 0;
    hopCount = 0;
}

void Whitener::analyse()
{
    for (int i = 0; i < win; ++i)
        frame[(size_t) i] = ring[(size_t) ((pos + i) % win)] * window[(size_t) i];
    double r[kOrder + 1], a[kOrder + 1], k[kOrder + 1], tmp[kOrder + 1];
    autocorrelate (frame.data(), win, kOrder, r, sr);
    const double err = levinson (r, kOrder, a, k, tmp);
    for (int i = 1; i <= kOrder; ++i)
    {
        const float target = err > 0.0 ? (float) a[i] : 0.0f;
        aStep[(size_t) i] = (target - aCur[(size_t) i]) / (float) hop;
    }
}

void Whitener::process (float* left, float* right, int numSamples)
{
    for (int n = 0; n < numSamples; ++n)
    {
        const float xl = left[n], xr = right[n];
        ring[(size_t) pos] = 0.5f * (xl + xr);
        if (++pos >= win) pos = 0;
        if (++hopCount >= hop) { hopCount = 0; analyse(); }

        float el = xl, er = xr;
        for (int i = 1; i <= kOrder; ++i)
        {
            aCur[(size_t) i] += aStep[(size_t) i];
            el += aCur[(size_t) i] * histL[(size_t) i];
            er += aCur[(size_t) i] * histR[(size_t) i];
        }
        for (int i = kOrder; i > 1; --i) { histL[(size_t) i] = histL[(size_t) i - 1]; histR[(size_t) i] = histR[(size_t) i - 1]; }
        histL[1] = xl;
        histR[1] = xr;

        const float pl = el * el, pr = er * er;
        rmsL = pl + (rmsL - pl) * (pl > rmsL ? rmsAtk : rmsRel);
        rmsR = pr + (rmsR - pr) * (pr > rmsR ? rmsAtk : rmsRel);
        rmsL = flushDenorm (rmsL);
        rmsR = flushDenorm (rmsR);
        left[n] = clampf (el / (std::sqrt (rmsL) + 1.0e-4f), -8.0f, 8.0f);
        right[n] = clampf (er / (std::sqrt (rmsR) + 1.0e-4f), -8.0f, 8.0f);
    }
}

// ============================================================ Talkbox

void Talkbox::prepare (double sampleRate)
{
    sr = sampleRate;
    order = std::max (12, std::min (kMaxOrder, (int) std::lround (0.0005 * sr)));
    win = std::max (512, (int) std::lround (0.032 * sr));
    hop = std::max (48, win / 8);
    ringSize = 1;
    while (ringSize < 3 * win + 8) ringSize <<= 1;
    ring.assign ((size_t) ringSize, 0.0f);
    frame.assign ((size_t) win, 0.0f);
    hann (window, win);
    reset();
}

void Talkbox::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    kCur.fill (0.0f); kStep.fill (0.0f); bL.fill (0.0f); bR.fill (0.0f);
    aForEnv.fill (0.0f);
    aForEnv[0] = 1.0f;
    gCur = gStep = gTarget = 0;
    preX = deL = deR = 0;
    writePos = hopCount = envCountdown = 0;
    for (auto& e : envOut) e.store (0.0f);
}

float Talkbox::envelopeHz (int i)
{
    return 90.0f * std::pow (11000.0f / 90.0f, (float) i / (float) (kEnvPoints - 1));
}

void Talkbox::analyse()
{
    if (settings.freeze)
    {
        for (int i = 1; i <= order; ++i) kStep[(size_t) i] = 0;
        gStep = 0;
        return;
    }
    // Formant shift: read the last stretch of voice faster (alpha > 1) or slower so the analysed
    // spectral envelope is scaled by alpha while the carrier keeps its own pitch.
    const float alpha = clampf (std::exp2 (settings.formantSemis / 12.0f), 0.5f, 2.0f);
    const float span = (float) win * alpha;
    const int mask = ringSize - 1;
    float wsum = 0;
    float readPos = (float) writePos - span - 2.0f;
    for (int i = 0; i < win; ++i)
    {
        const float p = readPos + (float) i * alpha;
        const float fl = std::floor (p);
        const int i0 = ((int) fl) & mask;
        const float t = p - fl;
        const float s = ring[(size_t) i0] + t * (ring[(size_t) ((i0 + 1) & mask)] - ring[(size_t) i0]);
        const float w = window[(size_t) i];
        frame[(size_t) i] = s * w;
        wsum += w * w;
    }
    autocorrelate (frame.data(), win, order, r.data(), sr);
    const double err = levinson (r.data(), order, a.data(), k.data(), tmp.data());
    const bool silent = err <= 0.0 || r[0] < 1.0e-9 * (double) win;
    gTarget = silent ? 0.0f : (float) std::sqrt (err / (double) std::max (1.0e-6f, wsum));
    for (int i = 1; i <= order; ++i)
    {
        const float target = silent ? kCur[(size_t) i] : (float) k[(size_t) i];
        kStep[(size_t) i] = (target - kCur[(size_t) i]) / (float) hop;
        if (! silent) aForEnv[(size_t) i] = (float) a[(size_t) i];
    }
    gStep = (gTarget - gCur) / (float) hop;

    if (--envCountdown <= 0)
    {
        envCountdown = 4;
        for (int e = 0; e < kEnvPoints; ++e)
        {
            const float w = kTwoPi * envelopeHz (e) / (float) sr;
            float re = 1, im = 0;
            for (int i = 1; i <= order; ++i) { re += aForEnv[(size_t) i] * std::cos (w * (float) i); im -= aForEnv[(size_t) i] * std::sin (w * (float) i); }
            const float deRe = 1.0f - 0.9f * std::cos (w), deIm = 0.9f * std::sin (w);
            const float mag = gTarget / std::sqrt ((re * re + im * im) * (deRe * deRe + deIm * deIm) + 1.0e-12f);
            envOut[(size_t) e].store (mag, std::memory_order_relaxed);
        }
    }
}

void Talkbox::process (const float* voice, const float* carL, const float* carR, float* outL, float* outR, int numSamples)
{
    const int mask = ringSize - 1;
    const int p = order;
    for (int n = 0; n < numSamples; ++n)
    {
        const float v = voice[n];
        ring[(size_t) writePos] = v - 0.9f * preX; // pre-emphasis
        preX = v;
        writePos = (writePos + 1) & mask;
        if (++hopCount >= hop) { hopCount = 0; analyse(); }

        gCur = std::max (0.0f, gCur + gStep);
        float fl = carL[n], fr = carR[n];
        for (int m = p; m >= 1; --m)
        {
            const float km = (kCur[(size_t) m] += kStep[(size_t) m]);
            fl -= km * bL[(size_t) m - 1];
            fr -= km * bR[(size_t) m - 1];
            bL[(size_t) m] = bL[(size_t) m - 1] + km * fl;
            bR[(size_t) m] = bR[(size_t) m - 1] + km * fr;
        }
        bL[0] = flushDenorm (fl);
        bR[0] = flushDenorm (fr);
        deL = flushDenorm (fl * gCur + 0.9f * deL); // de-emphasis restores the voice's tilt
        deR = flushDenorm (fr * gCur + 0.9f * deR);
        outL[n] = deL;
        outR[n] = deR;
    }
    // guard against runaway state (should never trigger: |k| < 1 keeps the lattice stable)
    if (! isFinite (deL) || ! isFinite (deR) || std::fabs (deL) > 1.0e4f) reset();
}

// ============================================================ VowelBank

namespace
{
struct VowelData { float f[5]; float db[5]; float bw[5]; };
// Alto-range choir formants (frequency Hz, level dB, bandwidth Hz) for A E I O U.
const VowelData kVowels[5] = {
    { { 800, 1150, 2800, 3500, 4950 }, { 0, -4, -20, -36, -60 }, { 80, 90, 120, 130, 140 } },
    { { 400, 1600, 2700, 3300, 4950 }, { 0, -24, -30, -35, -60 }, { 60, 80, 120, 150, 200 } },
    { { 350, 1700, 2700, 3700, 4950 }, { 0, -20, -30, -36, -60 }, { 50, 100, 120, 150, 200 } },
    { { 450, 800, 2830, 3500, 4950 }, { 0, -9, -16, -28, -55 }, { 70, 80, 100, 130, 135 } },
    { { 325, 700, 2530, 3500, 4950 }, { 0, -12, -30, -40, -64 }, { 50, 60, 170, 180, 200 } },
};
} // namespace

void VowelBank::prepare (double sampleRate)
{
    sr = sampleRate;
    lastVowel = -1;
    set (0, 0);
    reset();
}

void VowelBank::reset()
{
    for (auto& f : fl) f.reset();
    for (auto& f : fr) f.reset();
}

void VowelBank::set (float vowel04, float formantSemis)
{
    vowel04 = clampf (vowel04, 0.0f, 4.0f);
    if (std::fabs (vowel04 - lastVowel) < 1.0e-3f && std::fabs (formantSemis - lastShift) < 1.0e-3f) return;
    lastVowel = vowel04;
    lastShift = formantSemis;
    const int i0 = std::min (3, (int) vowel04);
    const float t = vowel04 - (float) i0;
    const auto& A = kVowels[i0];
    const auto& B = kVowels[i0 + 1];
    const float shift = std::exp2 (formantSemis / 12.0f);
    const float nyq = 0.5f * (float) sr;
    float power = 0;
    for (int j = 0; j < 5; ++j)
    {
        const float f = std::exp (std::log (A.f[j]) + t * (std::log (B.f[j]) - std::log (A.f[j]))) * shift;
        const float bw = (A.bw[j] + t * (B.bw[j] - A.bw[j])) * 1.5f; // a section is broader than one singer
        const float g = dbToGain (A.db[j] + t * (B.db[j] - A.db[j]));
        const float fc = std::min (f, 0.45f * (float) sr);
        fl[(size_t) j].bandPass (sr, fc, fc / bw);
        fr[(size_t) j].bandPass (sr, fc, fc / bw);
        amp[(size_t) j] = g;
        power += g * g * (0.5f * kPi * bw / nyq);
    }
    const float norm = 1.0f / std::sqrt (std::max (1.0e-9f, power));
    for (auto& g : amp) g *= norm;
}

void VowelBank::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    for (int n = 0; n < numSamples; ++n)
    {
        float l = 0, r = 0;
        for (int j = 0; j < 5; ++j)
        {
            l += fl[(size_t) j].process (inL[n]) * amp[(size_t) j];
            r += fr[(size_t) j].process (inR[n]) * amp[(size_t) j];
        }
        outL[n] = l;
        outR[n] = r;
    }
}
} // namespace vm::dsp
