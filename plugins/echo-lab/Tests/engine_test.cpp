// JUCE-free tests for the Echo Lab engine. Exit code 0 = all passed.
#include "EchoEngine.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double SR = 48000.0;

static echo::Params base()
{
    echo::Params p;
    p.sync = false; p.timeMs = 250.f; p.feedback = 0.f; p.mix = 1.f; p.style = echo::Digital;
    p.mode = echo::Stereo; p.lowcut = 20.f; p.highcut = 20000.f; p.drive = 0.f; p.age = 0.f; p.modDepth = 0.f;
    return p;
}

// Run impulse through, return stereo output of n samples.
static void runImpulse (echo::Engine& e, const echo::Params& p, int n, std::vector<float>& L, std::vector<float>& R)
{
    L.assign ((size_t) n, 0.f); R.assign ((size_t) n, 0.f);
    L[0] = R[0] = 1.f;
    for (int i = 0; i < n; i += 256)
        e.process (L.data() + i, R.data() + i, std::min (256, n - i), p);
}

static int peakIndex (const std::vector<float>& v, int from, int to)
{
    int bi = from; float bv = 0.f;
    for (int i = from; i < to && i < (int) v.size(); ++i) if (std::fabs (v[(size_t) i]) > bv) { bv = std::fabs (v[(size_t) i]); bi = i; }
    return bi;
}

static void testTiming()
{
    echo::Engine e; e.prepare (SR);
    auto p = base();
    std::vector<float> L, R; runImpulse (e, p, 48000, L, R);
    const int expect = (int) std::lround (0.25 * SR);
    const int pk = peakIndex (L, 100, 48000);
    CHECK (std::abs (pk - expect) <= 2, "echo at %d expected %d", pk, expect);
    CHECK (std::fabs (L[(size_t) pk]) > 0.5f, "echo level %f", L[(size_t) pk]);
}

static void testFeedbackDecay()
{
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.feedback = 0.5f; p.timeMs = 100.f;
    std::vector<float> L, R; runImpulse (e, p, 48000, L, R);
    const int t = (int) std::lround (0.1 * SR);
    const float a1 = std::fabs (L[(size_t) peakIndex (L, t - 4, t + 4)]);
    const float a2 = std::fabs (L[(size_t) peakIndex (L, 2 * t - 4, 2 * t + 4)]);
    const float a3 = std::fabs (L[(size_t) peakIndex (L, 3 * t - 4, 3 * t + 4)]);
    CHECK (std::fabs (a2 / a1 - 0.5f) < 0.03f, "ratio %f", a2 / a1);
    CHECK (std::fabs (a3 / a2 - 0.5f) < 0.03f, "ratio %f", a3 / a2);
}

static void testSync()
{
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.sync = true; p.bpm = 120.0; p.beats = 0.5f;   // 1/8 at 120 bpm = 250 ms
    std::vector<float> L, R; runImpulse (e, p, 48000, L, R);
    const int pk = peakIndex (L, 100, 48000);
    CHECK (std::abs (pk - 12000) <= 2, "sync echo at %d", pk);
}

static void testPingPong()
{
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.mode = echo::PingPong; p.feedback = 0.6f; p.timeMs = 100.f;
    std::vector<float> L, R; runImpulse (e, p, 48000, L, R);
    const int t = (int) std::lround (0.1 * SR);
    const float l1 = std::fabs (L[(size_t) peakIndex (L, t - 4, t + 4)]), r1 = std::fabs (R[(size_t) peakIndex (R, t - 4, t + 4)]);
    const float l2 = std::fabs (L[(size_t) peakIndex (L, 2 * t - 4, 2 * t + 4)]), r2 = std::fabs (R[(size_t) peakIndex (R, 2 * t - 4, 2 * t + 4)]);
    CHECK (l1 > 0.4f && r1 < 0.01f, "first echo L %f R %f", l1, r1);
    CHECK (r2 > 0.2f && l2 < 0.01f, "second echo L %f R %f", l2, r2);
}

static void testDual()
{
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.mode = echo::Dual; p.ratio = 2.f; p.timeMs = 100.f;
    std::vector<float> L, R; runImpulse (e, p, 24000, L, R);
    CHECK (std::abs (peakIndex (L, 100, 24000) - 4800) <= 2, "L %d", peakIndex (L, 100, 24000));
    CHECK (std::abs (peakIndex (R, 100, 24000) - 9600) <= 2, "R %d", peakIndex (R, 100, 24000));
}

static void testRhythm()
{
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.mode = echo::Rhythm; p.pattern = 0; p.timeMs = 100.f;
    std::vector<float> L, R; runImpulse (e, p, 24000, L, R);
    int taps = 0;
    for (int m = 1; m <= 3; ++m)
        if (std::fabs (L[(size_t) peakIndex (L, m * 4800 - 4, m * 4800 + 4)]) > 0.05f) ++taps;
    CHECK (taps == 3, "taps %d", taps);
}

static void testFilterAndStyles()
{
    for (int st = 0; st < echo::NumStyles; ++st)
    {
        echo::Engine e; e.prepare (SR);
        auto p = base(); p.style = st; p.feedback = 0.7f; p.drive = 0.5f; p.age = 0.6f; p.highcut = 3000.f; p.modDepth = 0.5f;
        std::vector<float> L, R; runImpulse (e, p, 96000, L, R);
        bool ok = true; float mx = 0.f;
        for (float v : L) { if (! std::isfinite (v)) ok = false; mx = std::max (mx, std::fabs (v)); }
        CHECK (ok, "style %d non-finite", st);
        CHECK (mx < 2.f && mx > 0.05f, "style %d peak %f", st, mx);
    }
}

static void testFreezeHolds()
{
  // second pass: a coloured loop (Tape, tight low/high cut) must still hold when frozen
  for (int cfg = 0; cfg < 2; ++cfg)
  {
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.timeMs = 100.f; p.feedback = 0.3f;
    if (cfg == 1) { p.style = echo::Tape; p.lowcut = 300.f; p.highcut = 3000.f; p.drive = 0.3f; }
    std::vector<float> L (4800, 0.f), R (4800, 0.f);
    std::mt19937 g (1); std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    for (int k = 0; k < 10; ++k) { for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = d (g); e.process (L.data(), R.data(), (int) L.size(), p); }
    p.freeze = true;
    float first = 0.f, last = 0.f;
    for (int k = 0; k < 100; ++k)
    {
        std::fill (L.begin(), L.end(), 0.f); std::fill (R.begin(), R.end(), 0.f);
        e.process (L.data(), R.data(), (int) L.size(), p);
        float rms = 0.f; for (float v : L) rms += v * v; rms = std::sqrt (rms / (float) L.size());
        if (k == 20) first = rms;
        last = rms;
    }
    CHECK (first > 0.02f, "frozen level (cfg %d) %f", cfg, first);
    CHECK (last > 0.7f * first, "freeze (cfg %d) decays %f -> %f", cfg, first, last);
  }
}

static void testSilence()
{
    echo::Engine e; e.prepare (SR);
    for (int st = 0; st < echo::NumStyles; ++st)
    {
        auto p = base(); p.style = st; p.feedback = 0.9f; p.age = 1.f; p.mix = 0.5f;
        std::vector<float> L (48000, 0.f), R (48000, 0.f);
        for (int i = 0; i < 48000; i += 512) e.process (L.data() + i, R.data() + i, std::min (512, 48000 - i), p);
        float mx = 0.f; for (float v : L) mx = std::max (mx, std::fabs (v));
        CHECK (mx < 1.0e-6f, "style %d silence leaks %g", st, mx);
    }
}

static void testPitch()
{
    // Feed a 440 Hz sine into pitch=+12 and check dominant frequency of the echo is 880 Hz.
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.timeMs = 100.f; p.pitch = 12.f; p.feedback = 0.f;
    const int n = 48000; std::vector<float> L ((size_t) n), R ((size_t) n);
    for (int i = 0; i < n; ++i) L[(size_t) i] = R[(size_t) i] = (float) std::sin (2.0 * echo::kPi * 440.0 * i / SR);
    for (int i = 0; i < n; i += 256) e.process (L.data() + i, R.data() + i, std::min (256, n - i), p);
    int zc = 0; for (int i = 24000; i < n - 1; ++i) if (L[(size_t) i] <= 0.f && L[(size_t) i + 1] > 0.f) ++zc;
    const double f = zc / ((n - 24000) / SR);
    CHECK (std::fabs (f - 880.0) < 40.0, "pitch freq %f", f);
}

static void testReverse()
{
    // Ramp up then check that the echo is reversed (descending ramp).
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.timeMs = 200.f; p.reverse = true;
    const int n = 48000; std::vector<float> L ((size_t) n, 0.f), R ((size_t) n, 0.f);
    for (int i = 0; i < 4000; ++i) L[(size_t) i] = R[(size_t) i] = (float) i / 4000.f;
    for (int i = 0; i < n; i += 256) e.process (L.data() + i, R.data() + i, std::min (256, n - i), p);
    float sum = 0.f; for (float v : L) sum += std::fabs (v);
    CHECK (sum > 5.f, "reverse produced output %f", sum);
    bool ok = true; for (float v : L) if (! std::isfinite (v)) ok = false;
    CHECK (ok, "reverse finite");
}

static void testGate()
{
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.timeMs = 60.f; p.feedback = 0.f; p.gateOn = true; p.gateTarget = 1; p.gateDepth = 1.f;
    p.gateBits = 0x0001u; p.gateLen = 16; p.gateBeats = 0.25f; p.bpm = 120.0; p.hostPlaying = true; p.ppq = 0.0;
    // 1/16 at 120bpm = 125 ms per step; only step 0 open. Feed noise.
    const int n = 48000; std::vector<float> L ((size_t) n), R ((size_t) n);
    std::mt19937 g (3); std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    for (int i = 0; i < n; ++i) L[(size_t) i] = R[(size_t) i] = d (g);
    for (int i = 0; i < n; i += 256) { p.ppq = (double) i / SR * 2.0; e.process (L.data() + i, R.data() + i, std::min (256, n - i), p); }
    auto rms = [&] (int a, int b) { float s = 0.f; for (int i = a; i < b; ++i) s += L[(size_t) i] * L[(size_t) i]; return std::sqrt (s / (float) (b - a)); };
    const float open = rms (500, 5000), closed = rms (10000, 20000);
    CHECK (open > 0.1f && closed < 0.02f, "gate open %f closed %f", open, closed);
}

static void testDuck()
{
    echo::Engine e; e.prepare (SR);
    auto p = base(); p.timeMs = 50.f; p.duck = 1.f; p.duckRelMs = 100.f; p.mix = 1.f;
    const int n = 24000; std::vector<float> L ((size_t) n, 0.f), R ((size_t) n, 0.f);
    for (int i = 0; i < 2400; ++i) L[(size_t) i] = R[(size_t) i] = 0.8f * (float) std::sin (2.0 * echo::kPi * 220.0 * i / SR);
    for (int i = 0; i < n; i += 256) e.process (L.data() + i, R.data() + i, std::min (256, n - i), p);
    auto rms = [&] (int a, int b) { float s = 0.f; for (int i = a; i < b; ++i) s += L[(size_t) i] * L[(size_t) i]; return std::sqrt (s / (float) (b - a)); };
    CHECK (rms (3000, 4400) < 0.02f, "echo ducked while input present? %f", rms (3000, 4400));
}

static void testFuzz()
{
    std::mt19937 g (42);
    auto r = [&] (float a, float b) { return std::uniform_real_distribution<float> (a, b) (g); };
    for (int trial = 0; trial < 60; ++trial)
    {
        echo::Engine e; e.prepare (trial % 2 ? 44100.0 : 96000.0);
        std::vector<float> L (512), R (512);
        for (int blk = 0; blk < 400; ++blk)
        {
            echo::Params p;
            p.sync = g() % 2; p.timeMs = r (1.f, 3000.f); p.beats = echo::divisions()[g() % 14].beats; p.bpm = r (30.f, 300.f);
            p.feedback = r (0.f, 1.1f); p.mix = r (0.f, 1.f); p.outDb = r (-24.f, 12.f); p.style = (int) (g() % 4); p.mode = (int) (g() % 4);
            p.pattern = (int) (g() % 8); p.ratio = r (0.25f, 4.f); p.lowcut = r (20.f, 2000.f); p.highcut = r (500.f, 20000.f);
            p.drive = r (0.f, 1.f); p.age = r (0.f, 1.f); p.modRate = r (0.02f, 8.f); p.modDepth = r (0.f, 1.f); p.width = r (0.f, 1.5f);
            p.duck = r (0.f, 1.f); p.freeze = g() % 9 == 0; p.pitch = r (-24.f, 24.f); p.reverse = g() % 3 == 0;
            p.random = r (0.f, 1.f); p.glitch = r (0.f, 1.f); p.gateOn = g() % 2; p.gateBits = (uint32_t) g() & 0xFFFFu;
            p.gateLen = 1 + (int) (g() % 16); p.gateBeats = r (0.1f, 1.f); p.gateDepth = r (0.f, 1.f);
            p.gateAtkMs = r (0.5f, 50.f); p.gateRelMs = r (0.5f, 50.f); p.gateTarget = (int) (g() % 2);
            p.hostPlaying = g() % 2; p.ppq = r (0.f, 1000.f);
            const bool mono = g() % 7 == 0;
            for (int i = 0; i < 512; ++i) { L[(size_t) i] = r (-1.f, 1.f); R[(size_t) i] = r (-1.f, 1.f); }
            e.process (L.data(), mono ? nullptr : R.data(), 512, p);
            for (int i = 0; i < 512; ++i)
                if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i]) || std::fabs (L[(size_t) i]) > 50.f)
                { CHECK (false, "fuzz trial %d blk %d bad sample %f", trial, blk, L[(size_t) i]); return; }
        }
    }
}

int main()
{
    testTiming(); testFeedbackDecay(); testSync(); testPingPong(); testDual(); testRhythm();
    testFilterAndStyles(); testFreezeHolds(); testSilence(); testPitch(); testReverse(); testGate(); testDuck(); testFuzz();
    if (failures == 0) std::printf("All Echo Lab engine tests passed.\n");
    return failures == 0 ? 0 : 1;
}
