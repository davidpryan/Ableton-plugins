// JUCE-free tests for the Filter Lab engine. Exit code 0 = all passed.
#include "FilterEngine.h"
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double SR = 48000.0;
using namespace filterlab;

static Params base()
{
    Params p; p.mix = 1.f; p.res = 0.f; p.cutoff = 1000.f; p.slope24 = 0; p.drive = 0.f; p.voice = VoiceOff;
    return p;
}

// RMS of a sine of frequency f after the filter has settled.
static float sineGain (const Params& p, float f, float amp = 0.25f)
{
    Engine e; e.prepare (SR);
    const int n = 48000;
    std::vector<float> L ((size_t) n), R ((size_t) n);
    for (int i = 0; i < n; ++i) L[(size_t) i] = R[(size_t) i] = amp * std::sin (2.0 * kPi * f * i / SR);
    for (int i = 0; i < n; i += 256) e.process (L.data() + i, R.data() + i, std::min (256, n - i), true, p);
    double a = 0, b = 0;
    for (int i = n / 2; i < n; ++i) { a += (double) L[(size_t) i] * L[(size_t) i]; b += (double) amp * amp * 0.5; }
    return (float) std::sqrt (a / b);
}
static float db (float x) { return 20.f * std::log10 (std::max (x, 1e-9f)); }

static void testModes()
{
    auto p = base();
    p.mode = LowPass;
    CHECK (std::fabs (db (sineGain (p, 100.f))) < 0.5f, "LP passband %f", db (sineGain (p, 100.f)));
    CHECK (db (sineGain (p, 8000.f)) < -30.f, "LP stopband %f", db (sineGain (p, 8000.f)));
    p.slope24 = 1;
    CHECK (db (sineGain (p, 8000.f)) < -55.f, "LP 24dB stopband %f", db (sineGain (p, 8000.f)));
    p.slope24 = 0; p.mode = HighPass;
    CHECK (db (sineGain (p, 100.f)) < -15.f, "HP stopband %f", db (sineGain (p, 100.f)));
    CHECK (std::fabs (db (sineGain (p, 8000.f))) < 0.5f, "HP passband");
    p.mode = BandPass;
    CHECK (db (sineGain (p, 1000.f)) > -1.f, "BP centre %f", db (sineGain (p, 1000.f)));
    CHECK (db (sineGain (p, 100.f)) < -15.f && db (sineGain (p, 10000.f)) < -15.f, "BP sides");
    p.mode = Notch;
    CHECK (db (sineGain (p, 1000.f)) < -30.f, "Notch centre %f", db (sineGain (p, 1000.f)));
    CHECK (std::fabs (db (sineGain (p, 100.f))) < 1.f, "Notch passband");
    p.mode = Peak; p.res = 0.8f;
    CHECK (db (sineGain (p, 1000.f)) > 6.f, "Peak boost %f", db (sineGain (p, 1000.f)));
    CHECK (std::fabs (db (sineGain (p, 100.f))) < 1.f, "Peak flat away from centre");
}

static void testResonance()
{
    auto p = base(); p.mode = LowPass;
    const float flat = sineGain (p, 1000.f);
    p.res = 0.9f;
    CHECK (sineGain (p, 1000.f) > flat * 4.f, "resonance should boost the cutoff");
}

static void testMagnitudeMatchesAudio()
{
    auto p = base(); p.mode = LowPass; p.res = 0.6f; p.slope24 = 0;
    for (float f : { 300.f, 1000.f, 3000.f })
    {
        const float a = db (sineGain (p, f)), m = db (magnitudeAt (LowPass, false, 1000.f, 0.6f, f, SR));
        CHECK (std::fabs (a - m) < 0.6f, "display %f vs audio %f at %f Hz", m, a, f);
    }
}

static void testDriveAndMix()
{
    auto p = base(); p.mode = LowPass; p.cutoff = 20000.f; p.drive = 1.f;
    // a loud sine gets clipped to a flatter wave: peak below 0.6 for a 1.0 input
    Engine e; e.prepare (SR);
    std::vector<float> L (4800), R (4800);
    for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = std::sin (2.0 * kPi * 200.0 * (double) i / SR);
    e.process (L.data(), R.data(), 4800, true, p);
    float pk = 0; for (auto v : L) pk = std::max (pk, std::fabs (v));
    CHECK (pk < 0.6f && pk > 0.3f, "drive peak %f", pk);
    // mix 0 is a transparent bypass
    p.mix = 0.f; p.cutoff = 100.f;
    for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = 0.5f * std::sin (2.0 * kPi * 5000.0 * (double) i / SR);
    auto ref = L;
    Engine e2; e2.prepare (SR); e2.process (L.data(), R.data(), 4800, true, p);
    for (size_t i = 0; i < L.size(); ++i) CHECK (std::fabs (L[i] - ref[i]) < 1e-6f, "mix 0 changed sample %zu", i);
}

// Cutoff opens when a loud signal arrives (envelope follower).
static void testEnvelope()
{
    auto p = base(); p.mode = LowPass; p.cutoff = 200.f; p.envAmt = 1.f; p.envSensDb = 12.f; p.envAttackMs = 1.f; p.envReleaseMs = 100.f;
    Engine e; e.prepare (SR);
    std::vector<float> L (4800, 0.f), R (4800, 0.f);
    e.process (L.data(), R.data(), 4800, true, p);
    const float quiet = e.getCutoff();
    for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = 0.9f * std::sin (2.0 * kPi * 100.0 * (double) i / SR);
    e.process (L.data(), R.data(), 4800, true, p);
    CHECK (e.getCutoff() > quiet * 8.f, "cutoff %f vs quiet %f", e.getCutoff(), quiet);
    p.envAmt = -1.f;
    Engine e2; e2.prepare (SR); p.cutoff = 8000.f;
    std::vector<float> A (4800), B (4800);
    for (size_t i = 0; i < A.size(); ++i) A[i] = B[i] = 0.9f * std::sin (2.0 * kPi * 100.0 * (double) i / SR);
    e2.process (A.data(), B.data(), 4800, true, p);
    CHECK (e2.getCutoff() < 8000.f / 8.f, "negative envelope closes the filter: %f", e2.getCutoff());
}

static void testLfo()
{
    auto p = base(); p.cutoff = 1000.f; p.lfoAmt = 0.5f; p.lfoRate = 2.f; p.lfoShape = Square;
    Engine e; e.prepare (SR);
    std::vector<float> L (4800, 0.f), R (4800, 0.f);
    float lo = 1e9f, hi = 0.f;
    for (int b = 0; b < 40; ++b) { e.process (L.data(), R.data(), 4800, true, p); lo = std::min (lo, e.getCutoff()); hi = std::max (hi, e.getCutoff()); }
    CHECK (hi / lo > 60.f && hi / lo < 68.f, "square LFO swings +-3 octaves: %f..%f", lo, hi);
    // sample and hold produces several distinct values over time
    p.lfoShape = SampleHold; p.lfoRate = 10.f;
    Engine e2; e2.prepare (SR);
    std::vector<float> seen;
    for (int b = 0; b < 40; ++b) { e2.process (L.data(), R.data(), 4800, true, p); seen.push_back (e2.getCutoff()); }
    std::sort (seen.begin(), seen.end());
    CHECK (seen.back() / seen.front() > 1.5f, "S&H varies: %f..%f", seen.front(), seen.back());
}

static void testSequencer()
{
    auto p = base(); p.cutoff = 200.f; p.seqAmt = 1.f; p.seqDiv = 2; p.seqSteps = 4; p.seqGlide = 0.f; p.bpm = 120.0;
    p.steps[0] = 0.f; p.steps[1] = 1.f; p.steps[2] = 0.f; p.steps[3] = 0.5f;
    Engine e; e.prepare (SR);
    std::vector<float> L (480, 0.f), R (480, 0.f);
    float c[4] = {};
    // 1/4 note at 120 bpm = 0.5 s; sample 100 ms into each step (host-synced position)
    for (int s = 0; s < 4; ++s)
    {
        for (int b = 0; b < 10; ++b)
        {
            p.ppq = s * 1.0 + b * 480.0 / SR * 2.0;
            e.process (L.data(), R.data(), 480, true, p);
        }
        c[s] = e.getCutoff();
        CHECK (e.getStep() == s, "step index %d expected %d", e.getStep(), s);
    }
    CHECK (c[1] > c[0] * 30.f, "step 1 opens the filter: %f vs %f", c[1], c[0]);
    CHECK (std::fabs (c[0] - c[2]) < 5.f, "steps 0 and 2 equal");
    CHECK (c[3] > c[0] * 5.f && c[3] < c[1] * 0.5f, "step 3 half: %f", c[3]);
    // free-running clock advances the step without host position
    p.ppq = -1.0; Engine e2; e2.prepare (SR);
    int last = -1, changes = 0;
    for (int b = 0; b < 200; ++b) { e2.process (L.data(), R.data(), 480, true, p); if (e2.getStep() != last) { last = e2.getStep(); ++changes; } }
    CHECK (changes >= 3, "free-run steps changed %d times", changes);
}

static void testVoices()
{
    for (int v = Radio; v < NumVoices; ++v)
    {
        auto p = base(); p.cutoff = 20000.f; p.voice = v; p.voiceAmt = 1.f;
        const float lo = db (sineGain (p, 60.f)), mid = db (sineGain (p, 1500.f)), hi = db (sineGain (p, 15000.f));
        CHECK (mid > lo + 12.f, "voice %d low cut: %f vs %f", v, lo, mid);
        CHECK (mid > hi + 12.f, "voice %d high cut: %f vs %f", v, hi, mid);
    }
}

static void testStability()
{
    unsigned seed = 7;
    auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; };
    Engine e; e.prepare (SR);
    std::vector<float> L (512), R (512);
    for (int b = 0; b < 400; ++b)
    {
        Params p;
        p.mode = (int) (rnd() * NumModes) % NumModes; p.slope24 = rnd() > 0.5f;
        p.cutoff = 20.f * std::pow (1000.f, rnd()); p.res = rnd(); p.drive = rnd();
        p.envAmt = rnd() * 2 - 1; p.lfoAmt = rnd(); p.lfoShape = (int) (rnd() * NumShapes) % NumShapes; p.lfoSync = rnd() > 0.5f;
        p.seqAmt = rnd() * 2 - 1; p.seqDiv = (int) (rnd() * NumDivs) % NumDivs; p.voice = (int) (rnd() * NumVoices) % NumVoices;
        p.mix = rnd(); p.bpm = 40 + rnd() * 200; p.ppq = rnd() > 0.5f ? b * 2.0 : -1.0;
        for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = (rnd() * 2 - 1) * (rnd() > 0.9f ? 1.f : 0.3f);
        e.process (L.data(), R.data(), 512, true, p);
        for (size_t i = 0; i < L.size(); ++i)
            if (! std::isfinite (L[i]) || ! std::isfinite (R[i]) || std::fabs (L[i]) > 50.f) { CHECK (false, "unstable at block %d", b); return; }
    }
}

int main()
{
    testModes(); testResonance(); testMagnitudeMatchesAudio(); testDriveAndMix();
    testEnvelope(); testLfo(); testSequencer(); testVoices(); testStability();
    if (failures == 0) std::printf("All Filter Lab engine tests passed.\n");
    return failures == 0 ? 0 : 1;
}
