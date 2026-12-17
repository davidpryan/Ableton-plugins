// JUCE-free tests for the FX X-Ray analysis engine.
#include "XRay.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
#define NEAR(a, b, tol) do { ++checks; const double va = (a), vb = (b); if (! (std::fabs (va - vb) <= (tol))) { ++failures; std::printf ("FAIL line %d: %s = %g, expected %g +/- %g\n", __LINE__, #a, va, vb, (double) (tol)); } } while (0)

static const double SR = 48000.0;
static const double TWO_PI = 6.283185307179586;

template <class F> static xr::Stats run (double seconds, F gen)
{
    xr::Side s; s.prepare (SR);
    const int n = (int) (seconds * SR);
    for (int i = 0; i < n; ++i) { float l, r; gen (i, l, r); s.push (l, r); }
    return s.stats();
}
static int peakBand (const xr::Stats& s) { return (int) (std::max_element (s.band, s.band + xr::kBands) - s.band); }

int main()
{
    // spectrum: a 1 kHz sine lands in the right band at about 0 dBFS
    {
        auto st = run (1.0, [] (int i, float& l, float& r) { l = r = (float) std::sin (TWO_PI * 1000.0 * i / SR); });
        const int pb = peakBand (st);
        CHECK (std::fabs (std::log2 (xr::bandFreq (pb) / 1000.f)) < 0.1);
        NEAR (st.band[pb], 0.0, 2.0);
        CHECK (st.band[pb] - st.band[pb - 20] > 40.f);
        CHECK (st.band[pb] - st.band[std::min (pb + 20, xr::kBands - 1)] > 40.f);
    }
    // spectrum: 60 Hz and 12 kHz
    {
        auto lo = run (1.0, [] (int i, float& l, float& r) { l = r = 0.5f * (float) std::sin (TWO_PI * 60.0 * i / SR); });
        CHECK (std::fabs (std::log2 (xr::bandFreq (peakBand (lo)) / 60.f)) < 0.2);
        auto hi = run (1.0, [] (int i, float& l, float& r) { l = r = 0.5f * (float) std::sin (TWO_PI * 12000.0 * i / SR); });
        CHECK (std::fabs (std::log2 (xr::bandFreq (peakBand (hi)) / 12000.f)) < 0.1);
    }
    // level: sine amplitude 1 is -3.01 dB RMS, 0 dB peak, 3 dB crest
    {
        auto st = run (2.0, [] (int i, float& l, float& r) { l = r = (float) std::sin (TWO_PI * 440.0 * i / SR); });
        NEAR (st.rms, -3.01, 0.15); NEAR (st.peak, 0.0, 0.3); NEAR (st.crest, 3.0, 0.5);
        CHECK (st.valid);
        auto q = run (2.0, [] (int i, float& l, float& r) { l = r = 0.1f * (float) std::sin (TWO_PI * 440.0 * i / SR); });
        NEAR (q.rms, -23.01, 0.15);
        auto silent = run (0.5, [] (int, float& l, float& r) { l = r = 0.f; });
        CHECK (! silent.valid);
    }
    // stereo: identical = +1, inverted = -1, independent noise near 0
    {
        std::mt19937 rng (1); std::uniform_real_distribution<float> d (-1.f, 1.f);
        auto same = run (1.0, [&] (int, float& l, float& r) { l = r = d (rng); });
        NEAR (same.corr, 1.0, 0.01); NEAR (same.width, 0.0, 0.5);
        auto inv = run (1.0, [&] (int, float& l, float& r) { l = d (rng); r = -l; });
        NEAR (inv.corr, -1.0, 0.01); NEAR (inv.width, 100.0, 0.5);
        auto ind = run (3.0, [&] (int, float& l, float& r) { l = d (rng); r = d (rng); });
        NEAR (ind.corr, 0.0, 0.1); NEAR (ind.width, 50.0, 6.0);
        auto left = run (1.0, [&] (int i, float& l, float& r) { l = 0.5f * (float) std::sin (TWO_PI * 200.0 * i / SR); r = 0.5f * l; });
        NEAR (left.balance, 6.02, 0.3);
    }
    // goniometer: mono signal sits on the mid axis (side = 0)
    {
        auto st = run (0.5, [] (int i, float& l, float& r) { l = r = 0.8f * (float) std::sin (TWO_PI * 300.0 * i / SR); });
        float maxSide = 0.f, maxMid = 0.f;
        for (int i = 0; i < xr::kGonio; ++i) { maxSide = std::max (maxSide, std::fabs (st.gonio[i * 2])); maxMid = std::max (maxMid, std::fabs (st.gonio[i * 2 + 1])); }
        CHECK (maxSide < 1e-6f); CHECK (maxMid > 0.2f);
    }
    // transients: a drum-like click train has far more punch than a steady sine
    {
        auto sine = run (3.0, [] (int i, float& l, float& r) { l = r = 0.5f * (float) std::sin (TWO_PI * 200.0 * i / SR); });
        auto clicks = run (3.0, [] (int i, float& l, float& r)
        {
            const int p = i % (int) (SR * 0.25); const float e = std::exp (-(float) p / (0.03f * (float) SR));
            l = r = 0.9f * e * (float) std::sin (TWO_PI * 90.0 * p / SR);
        });
        CHECK (clicks.punch > sine.punch * 3.f);
        CHECK (clicks.punch > 1.0f);
        CHECK (clicks.crest > sine.crest + 3.f);
        // the same clicks with a slow, compressed-feeling attack are less punchy
        auto soft = run (3.0, [] (int i, float& l, float& r)
        {
            const int p = i % (int) (SR * 0.25); const float t = (float) p / (float) SR;
            const float e = std::min (1.f, t / 0.02f) * std::exp (-t / 0.1f);
            l = r = 0.9f * e * (float) std::sin (TWO_PI * 90.0 * p / SR);
        });
        CHECK (soft.punch < clicks.punch);
    }
    // gain staging
    {
        CHECK (xr::gainState (-60.f, -50.f) == xr::GainState::Quiet || xr::gainState (-60.f, -50.f) == xr::GainState::Quiet);
        CHECK (xr::gainState (-90.f, -80.f) == xr::GainState::Silent);
        CHECK (xr::gainState (-18.f, -6.f) == xr::GainState::Healthy);
        CHECK (xr::gainState (-8.f, -2.f) == xr::GainState::Hot);
        CHECK (xr::gainState (-12.f, 0.f) == xr::GainState::Clipping);
        NEAR (xr::gainToReference (-24.f), 6.0, 1e-4);
        NEAR (xr::gainToReference (-10.f), -8.0, 1e-4);
    }
    // time calculator
    {
        int n = 0; auto rows = xr::noteRows (n);
        CHECK (n == 7);
        NEAR (xr::noteMs (120.0, rows[2].beats, 0), 500.0, 1e-9);
        NEAR (xr::noteMs (120.0, rows[2].beats, 1), 750.0, 1e-9);
        NEAR (xr::noteMs (120.0, rows[2].beats, 2), 333.3333, 1e-3);
        NEAR (xr::noteMs (120.0, rows[4].beats, 0), 125.0, 1e-9);
        NEAR (xr::noteMs (90.0, rows[3].beats, 0), 333.3333, 1e-3);
        NEAR (xr::barMs (120.0), 2000.0, 1e-9);
        NEAR (xr::msToHz (500.0), 2.0, 1e-9);
        CHECK (xr::fmtMs (500.0) == "500 ms"); CHECK (xr::fmtMs (2000.0) == "2.00 s"); CHECK (xr::fmtMs (31.25) == "31.2 ms" || xr::fmtMs (31.25) == "31.3 ms");
    }
    // verdicts
    {
        std::mt19937 rng (7); std::uniform_real_distribution<float> d (-1.f, 1.f);
        auto before = run (2.0, [&] (int i, float& l, float& r) { l = r = 0.3f * (float) std::sin (TWO_PI * 100.0 * i / SR) + 0.3f * (float) std::sin (TWO_PI * 5000.0 * i / SR); });
        auto same = xr::verdicts (before, before);
        CHECK (same.size() == 1 && same[0].find ("very close") != std::string::npos);
        // After = louder, bass removed, widened
        auto after = run (2.0, [&] (int i, float& l, float& r) { l = 0.5f * (float) std::sin (TWO_PI * 5000.0 * i / SR); r = -l; (void) d; });
        auto v = xr::verdicts (before, after);
        std::string all; for (auto& s : v) all += s + "\n";
        CHECK (all.find ("lows") != std::string::npos && all.find ("weaker") != std::string::npos);
        CHECK (all.find ("Phase warning") != std::string::npos);
        auto louder = run (2.0, [&] (int i, float& l, float& r) { l = r = 0.9f * (float) std::sin (TWO_PI * 100.0 * i / SR) + 0.9f * (float) std::sin (TWO_PI * 5000.0 * i / SR); });
        auto vl = xr::verdicts (before, louder);
        CHECK (vl[0].find ("louder") != std::string::npos);
        xr::Stats none;
        CHECK (xr::verdicts (none, none)[0].find ("No signal") != std::string::npos);
        CHECK (xr::verdicts (none, before)[0].find ("Capture") != std::string::npos);
    }
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
