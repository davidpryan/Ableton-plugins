// JUCE-free tests for the Limiter and Meters engine. Exit code 0 = all passed.
#include "Meters.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double PI = 3.14159265358979323846;

static std::vector<float> sine (double sr, double f, double amp, double secs, double phase = 0.0)
{
    std::vector<float> v ((size_t) (sr * secs));
    for (size_t i = 0; i < v.size(); ++i) v[i] = (float) (amp * std::sin (2.0 * PI * f * (double) i / sr + phase));
    return v;
}

// true peak of a buffer measured with 16x oversampling (independent of the limiter's own detector settings)
static float truePeakOf (const std::vector<float>& x, int from = 0)
{
    lm::TruePeak tp; tp.setFactor (16);
    float h[16] {}; float mx = 0.f;
    for (size_t i = (size_t) from; i < x.size(); ++i)
    {
        std::memmove (h, h + 1, sizeof (float) * 15); h[15] = x[i];
        if (i > (size_t) from + 16) mx = std::max (mx, std::max (std::fabs (h[7]), tp.intervalPeak (h)));
    }
    return mx;
}

static void runChain (lm::LimiterChain& c, std::vector<float>& l, std::vector<float>* r, const lm::LimParams& p, bool bypass = false)
{
    const int blk = 480;
    for (size_t i = 0; i < l.size(); i += blk)
    {
        const int n = (int) std::min<size_t> (blk, l.size() - i);
        c.process (l.data() + i, r ? r->data() + i : nullptr, n, p, bypass);
    }
}

static std::vector<float> noiseBursts (double sr, double secs, unsigned seed, double loud = 1.0)
{
    std::mt19937 g (seed); std::uniform_real_distribution<float> u (-1.f, 1.f);
    std::vector<float> v ((size_t) (sr * secs));
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double t = (double) i / sr;
        const double env = 0.15 + 0.85 * (std::fmod (t, 0.5) < 0.05 ? 1.0 : 0.25);
        v[i] = (float) (loud * env * (0.6 * u (g) + 0.7 * std::sin (2.0 * PI * 80.0 * t) + 0.4 * std::sin (2.0 * PI * 3000.0 * t + 1.0)));
    }
    return v;
}

static void testCeiling()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int style = 0; style < 8; ++style)
            for (int os : { 1, 4, 16 })
                for (int ms = 0; ms < 2; ++ms)
                {
                    lm::LimiterChain c; c.prepare (sr);
                    lm::LimParams p; p.gainDb = 14.f; p.ceilingDb = -1.f; p.style = style; p.oversample = os; p.midSide = ms == 1;
                    p.truePeak = (os > 1);
                    auto l = noiseBursts (sr, 2.0, 1u + (unsigned) style), r = noiseBursts (sr, 2.0, 77u + (unsigned) style, 0.8);
                    runChain (c, l, &r, p);
                    const int skip = (int) (0.3 * sr);
                    const float tpL = lm::linToDb (truePeakOf (l, skip)), tpR = lm::linToDb (truePeakOf (r, skip));
                    const float lim = -1.f + (os > 1 ? 0.25f : 0.f);
                    const float lim2 = os > 1 ? lim : 0.6f;       // sample-peak mode may exceed in true-peak terms
                    CHECK (tpL <= lim2 && tpR <= lim2, "sr %.0f style %d os %d ms %d: true peak %.3f / %.3f dB", sr, style, os, ms, tpL, tpR);
                    float sp = 0.f; for (size_t i = (size_t) skip; i < l.size(); ++i) sp = std::max (sp, std::max (std::fabs (l[i]), std::fabs (r[i])));
                    CHECK (lm::linToDb (sp) <= -1.f + 0.05f, "sample peak %.3f", lm::linToDb (sp));
                }
}

static void testIntersample()
{
    // sine at fs/4 with 45 degrees phase: sample peak 0.707, true peak 1.0
    const double sr = 48000.0;
    lm::LimiterChain c; c.prepare (sr);
    lm::LimParams p; p.gainDb = 0.f; p.ceilingDb = -3.f; p.oversample = 4; p.truePeak = true;
    auto l = sine (sr, sr / 4.0, 1.0, 1.0, PI / 4.0), r = l;
    runChain (c, l, &r, p);
    const float tp = lm::linToDb (truePeakOf (l, 24000));
    CHECK (tp <= -3.0f + 0.15f, "inter-sample true peak %.3f dB (expected <= -2.85)", tp);
    CHECK (tp >= -3.5f, "limiter should not over-reduce: %.3f dB", tp);
}

static void testLatencyConstant()
{
    const double sr = 48000.0;
    for (float la : { 0.1f, 1.f, 5.f })
    {
        lm::LimiterChain c; c.prepare (sr);
        lm::LimParams p; p.lookaheadMs = la; p.ceilingDb = 0.f; p.gainDb = 0.f; p.style = 1;
        std::vector<float> l (8000, 0.f); l[100] = 0.25f;
        std::vector<float> r = l;
        runChain (c, l, &r, p);
        size_t pk = 0; for (size_t i = 0; i < l.size(); ++i) if (std::fabs (l[i]) > std::fabs (l[pk])) pk = i;
        CHECK ((int) pk == 100 + c.latency(), "lookahead %.1f: impulse at %zu expected %d", la, pk, 100 + c.latency());
        CHECK (std::fabs (l[pk] - 0.25f) < 1e-4f, "impulse level %f", l[pk]);
    }
}

static void testTransparentBelowCeiling()
{
    const double sr = 48000.0;
    lm::LimiterChain c; c.prepare (sr);
    lm::LimParams p; p.ceilingDb = -1.f;
    auto l = sine (sr, 440.0, 0.3, 1.0), r = sine (sr, 660.0, 0.2, 1.0);
    auto l0 = l, r0 = r;
    runChain (c, l, &r, p);
    double err = 0; const int lat = c.latency();
    for (size_t i = (size_t) lat + 100; i < l.size(); ++i) err = std::max (err, (double) std::fabs (l[i] - l0[i - (size_t) lat]));
    CHECK (err < 1e-5, "signal below ceiling altered, max error %g", err);
}

static void testSteadyState()
{
    // sine amplitude 1.0 with ceiling -6 dB: output amplitude should settle at ~ -6 dB
    const double sr = 48000.0;
    lm::LimiterChain c; c.prepare (sr);
    lm::LimParams p; p.ceilingDb = -6.f; p.style = 3;
    auto l = sine (sr, 1000.0, 1.0, 2.0), r = l;
    runChain (c, l, &r, p);
    float pk = 0; for (size_t i = 48000; i < l.size(); ++i) pk = std::max (pk, std::fabs (l[i]));
    CHECK (std::fabs (lm::linToDb (pk) + 6.f) < 0.3f, "steady-state peak %.3f dB", lm::linToDb (pk));
}

static void testReleaseRecovers()
{
    const double sr = 48000.0;
    lm::LimiterChain c; c.prepare (sr);
    lm::LimParams p; p.ceilingDb = -1.f; p.releaseMs = 50.f; p.autoRelease = false; p.style = 3;
    auto l = sine (sr, 200.0, 1.0, 0.3);
    auto quiet = sine (sr, 200.0, 0.2, 1.5);
    l.insert (l.end(), quiet.begin(), quiet.end());
    auto r = l; auto l0 = l;
    runChain (c, l, &r, p);
    const size_t t = (size_t) (1.5 * sr), lat = (size_t) c.latency();
    double err = 0; for (size_t i = t; i < t + 2000; ++i) err = std::max (err, (double) std::fabs (l[i] - l0[i - lat]));
    CHECK (err < 1e-3, "gain did not recover after a 50 ms release, error %g", err);
    float minDuring = 1.f; for (size_t i = 5000; i < 14000; ++i) minDuring = std::min (minDuring, std::fabs (l[i]));
    (void) minDuring;
}

static void testRobust()
{
    const double sr = 48000.0;
    lm::LimiterChain c; c.prepare (sr);
    lm::LimParams p; p.gainDb = 36.f; p.ceilingDb = -30.f; p.style = 4; p.ditherBits = 16; p.ditherShape = 3; p.midSide = true;
    std::mt19937 g (5); std::uniform_real_distribution<float> u (-1.f, 1.f);
    std::vector<float> l (96000), r (96000);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = i < 20000 ? 0.f : u (g) * (i % 20000 < 100 ? 1000.f : 1e-30f); r[i] = u (g) * 1e-35f; }
    runChain (c, l, &r, p);
    bool ok = true; for (size_t i = 0; i < l.size(); ++i) if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) ok = false;
    CHECK (ok, "non-finite output");
    // parameters changed every block
    for (int b = 0; b < 200; ++b)
    {
        p.lookaheadMs = (float) (b % 51) * 0.1f; p.attack = (float) (b % 7) / 6.f; p.oversample = 1 << (b % 6); p.style = b % 8; p.releaseMs = 1.f + (float) (b * 17 % 900);
        std::vector<float> a (333), a2 (333);
        for (auto& v : a) v = u (g) * 3.f;
        a2 = a;
        c.process (a.data(), a2.data(), 333, p, false);
        for (auto v : a) if (! std::isfinite (v)) ok = false;
    }
    CHECK (ok, "non-finite output under parameter changes");
    c.reset();
}

static void testModes()
{
    const double sr = 48000.0;
    // delta + processed = delayed gained input
    lm::LimParams p; p.gainDb = 6.f; p.ceilingDb = -3.f; p.oversample = 16; p.truePeak = true;
    lm::LimiterChain a, b; a.prepare (sr); b.prepare (sr);
    auto x = noiseBursts (sr, 1.0, 9u); auto xr = x;
    auto y = x, yr = xr; auto d = x, dr = xr;
    runChain (a, y, &yr, p);
    auto pd = p; pd.delta = true; runChain (b, d, &dr, pd);
    // when the guard is idle, delayed gained input = y + d
    double err = 0; const int lat = a.latency();
    for (size_t i = (size_t) lat + 10; i < x.size(); ++i) err = std::max (err, (double) std::fabs (y[i] + d[i] - x[i - (size_t) lat] * lm::dbToLin (6.f)));
    CHECK (err < 2e-3, "delta mismatch %g", err);

    // unity gain: quiet signal comes back at its original level
    lm::LimiterChain u; u.prepare (sr);
    lm::LimParams pu; pu.gainDb = 12.f; pu.ceilingDb = 0.f; pu.unity = true;
    auto s = sine (sr, 500.0, 0.1, 0.5), sr2 = s, s0 = s;
    runChain (u, s, &sr2, pu);
    float pk = 0; for (size_t i = 12000; i < s.size(); ++i) pk = std::max (pk, std::fabs (s[i]));
    CHECK (std::fabs (pk - 0.1f) < 0.003f, "unity level %f", pk);

    // bypass = delayed dry
    lm::LimiterChain by; by.prepare (sr);
    auto z = x, zr = xr; runChain (by, z, &zr, p, true);
    double e2 = 0; for (size_t i = (size_t) lat + 1; i < x.size(); ++i) e2 = std::max (e2, (double) std::fabs (z[i] - x[i - (size_t) by.latency()]));
    CHECK (e2 < 1e-7, "bypass is not the delayed input: %g", e2);

    // limiter off: no gain reduction
    lm::LimiterChain off; off.prepare (sr);
    auto po = p; po.limiterOn = false; auto w = x, wr = xr; runChain (off, w, &wr, po);
    double e3 = 0; for (size_t i = (size_t) lat + 10; i < x.size(); ++i) e3 = std::max (e3, (double) std::fabs (w[i] - x[i - (size_t) lat] * lm::dbToLin (6.f)));
    CHECK (e3 < 1e-4, "limiter-off changed the signal: %g", e3);

    // mono (r == nullptr) works and meets the ceiling
    lm::LimiterChain mo; mo.prepare (sr);
    auto m = x; lm::LimParams pm; pm.gainDb = 12.f; pm.ceilingDb = -2.f; runChain (mo, m, nullptr, pm);
    CHECK (lm::linToDb (truePeakOf (m, 20000)) <= -2.f + 0.2f, "mono ceiling %.2f", lm::linToDb (truePeakOf (m, 20000)));
}

static void testDither()
{
    const double sr = 48000.0;
    for (int shape = 0; shape < 4; ++shape)
    {
        lm::LimiterChain c; c.prepare (sr);
        lm::LimParams p; p.ceilingDb = 0.f; p.ditherBits = 16; p.ditherShape = shape;
        auto l = sine (sr, 1234.0, 0.25, 0.5), r = l;
        runChain (c, l, &r, p);
        const float q = std::ldexp (1.f, -15);
        double maxOff = 0; for (size_t i = 5000; i < l.size(); ++i) { const double k = l[i] / q; maxOff = std::max (maxOff, std::fabs (k - std::round (k))); }
        CHECK (maxOff < 1e-3, "shape %d: output not on the 16-bit grid (%g)", shape, maxOff);
        double noise = 0; auto ref = sine (sr, 1234.0, 0.25, 0.5);
        for (size_t i = 5000; i < l.size() - 5000; ++i) { const double e = l[i] - ref[i - (size_t) c.latency()]; noise += e * e; }
        noise = std::sqrt (noise / (double) (l.size() - 10000));
        CHECK (noise < 4.0 * q && noise > 0.2 * q, "shape %d: dither noise rms %g LSB", shape, noise / q);
    }
}

static lm::LoudnessMeter feed (double sr, const std::vector<float>& l, const std::vector<float>& r)
{
    lm::LoudnessMeter m; m.prepare (sr);
    for (size_t i = 0; i < l.size(); i += 512) { const int n = (int) std::min<size_t> (512, l.size() - i); m.process (l.data() + i, r.data() + i, n); }
    return m;
}

static void testLoudness()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        auto s = sine (sr, 997.0, std::pow (10.0, -23.0 / 20.0), 20.0);
        auto m = feed (sr, s, s);
        CHECK (std::fabs (m.integrated() + 23.f) < 0.15f, "sr %.0f: -23 dBFS stereo sine reads %.2f LUFS", sr, m.integrated());
        CHECK (std::fabs (m.momentary() + 23.f) < 0.15f, "momentary %.2f", m.momentary());
        CHECK (std::fabs (m.shortTerm() + 23.f) < 0.15f, "short-term %.2f", m.shortTerm());
        CHECK (m.range() < 0.5f, "LRA of a steady tone %.2f", m.range());
    }
    // one channel only: -3 dB
    {
        const double sr = 48000.0; auto s = sine (sr, 997.0, std::pow (10.0, -23.0 / 20.0), 10.0); std::vector<float> z (s.size(), 0.f);
        auto m = feed (sr, s, z);
        CHECK (std::fabs (m.integrated() + 26.01f) < 0.2f, "single channel %.2f", m.integrated());
    }
    // mono input (r == nullptr) is one channel, not dual mono
    {
        const double sr = 48000.0; auto s = sine (sr, 997.0, std::pow (10.0, -23.0 / 20.0), 10.0);
        lm::LoudnessMeter m; m.prepare (sr);
        for (size_t i = 0; i < s.size(); i += 512) m.process (s.data() + i, nullptr, (int) std::min<size_t> (512, s.size() - i));
        CHECK (std::fabs (m.integrated() + 26.01f) < 0.2f, "mono input %.2f", m.integrated());
    }
    // switching oversampling at run time keeps the ceiling (detector rebuilt on the audio thread)
    {
        const double sr = 48000.0; lm::LimiterChain c; c.prepare (sr);
        auto l = sine (sr, 9000.0, 0.9, 2.0), r = l;
        lm::LimParams p; p.gainDb = 10.f; p.ceilingDb = -1.f; p.truePeak = false;
        for (size_t i = 0; i < l.size(); i += 256)
        {
            p.oversample = (i / 4096) % 2 ? 8 : 4;
            c.process (l.data() + i, r.data() + i, (int) std::min<size_t> (256, l.size() - i), p, false);
        }
        float pk = 0; for (size_t i = 4000; i < l.size(); ++i) pk = std::max (pk, std::fabs (l[i]));
        CHECK (lm::linToDb (pk) <= -1.f + 0.05f, "os switching sample peak %.2f", lm::linToDb (pk));
    }
    // gating: loud part then very quiet tail must not drag the integrated value down
    {
        const double sr = 48000.0;
        auto a = sine (sr, 997.0, std::pow (10.0, -23.0 / 20.0), 20.0), b = sine (sr, 997.0, std::pow (10.0, -60.0 / 20.0), 20.0);
        a.insert (a.end(), b.begin(), b.end());
        auto m = feed (sr, a, a);
        CHECK (std::fabs (m.integrated() + 23.f) < 0.2f, "relative gate failed: %.2f", m.integrated());
        // below the absolute gate
        auto q = sine (sr, 997.0, std::pow (10.0, -80.0 / 20.0), 10.0);
        auto mq = feed (sr, q, q);
        CHECK (mq.integrated() <= lm::kSilenceDb + 1.f, "absolute gate failed: %.2f", mq.integrated());
    }
    // loudness range: 20 s at -30 and 20 s at -20 -> about 10 LU (EBU Tech 3342 style)
    {
        const double sr = 48000.0;
        auto a = sine (sr, 997.0, std::pow (10.0, -30.0 / 20.0), 20.0), b = sine (sr, 997.0, std::pow (10.0, -20.0 / 20.0), 20.0);
        a.insert (a.end(), b.begin(), b.end());
        auto m = feed (sr, a, a);
        CHECK (std::fabs (m.range() - 10.f) < 1.0f, "LRA %.2f expected 10", m.range());
        CHECK (std::fabs (m.maxShortTerm() + 20.f) < 0.2f, "max short-term %.2f", m.maxShortTerm());
    }
    // true peak meter finds the inter-sample peak a sample-peak meter misses
    {
        const double sr = 48000.0; auto s = sine (sr, sr / 4.0, 1.0, 1.0, PI / 4.0);
        auto m = feed (sr, s, s);
        CHECK (m.samplePeakDb() < -2.9f && m.samplePeakDb() > -3.2f, "sample peak %.2f", m.samplePeakDb());
        CHECK (m.truePeakDb() > -0.4f && m.truePeakDb() < 0.2f, "true peak %.2f", m.truePeakDb());
    }
}

static void testStereo()
{
    const double sr = 48000.0;
    auto s = sine (sr, 1000.0, 0.5, 2.0);
    { lm::StereoMeter m; m.prepare (sr); m.process (s.data(), s.data(), (int) s.size()); CHECK (m.correlation() > 0.99f, "identical corr %.2f", m.correlation()); CHECK (std::fabs (m.monoLossDb()) < 0.1f, "mono loss %.2f", m.monoLossDb()); CHECK (m.widthPct() < 1.f, "width %.1f", m.widthPct()); }
    { auto inv = s; for (auto& v : inv) v = -v; lm::StereoMeter m; m.prepare (sr); m.process (s.data(), inv.data(), (int) s.size()); CHECK (m.correlation() < -0.99f, "inverted corr %.2f", m.correlation()); CHECK (m.monoLossDb() < -20.f, "inverted mono loss %.2f", m.monoLossDb()); }
    { auto q = sine (sr, 1000.0, 0.5, 2.0, PI / 2); lm::StereoMeter m; m.prepare (sr); m.process (s.data(), q.data(), (int) s.size()); CHECK (std::fabs (m.correlation()) < 0.05f, "quadrature corr %.2f", m.correlation()); CHECK (std::fabs (m.monoLossDb() + 3.f) < 0.3f, "quadrature mono loss %.2f", m.monoLossDb()); }
    { // wide bass vs mono bass
      auto bass = sine (sr, 60.0, 0.5, 2.0); auto inv = bass; for (auto& v : inv) v = -v;
      lm::StereoMeter w; w.prepare (sr); w.process (bass.data(), inv.data(), (int) bass.size());
      lm::StereoMeter mo; mo.prepare (sr); mo.process (bass.data(), bass.data(), (int) bass.size());
      CHECK (w.lowSideDb() > 0.f && w.lowCorrelation() < -0.9f, "wide bass side %.1f corr %.2f", w.lowSideDb(), w.lowCorrelation());
      CHECK (mo.lowSideDb() < -40.f && mo.lowCorrelation() > 0.99f, "mono bass side %.1f corr %.2f", mo.lowSideDb(), mo.lowCorrelation());
      CHECK (mo.hasLow(), "hasLow"); }
}

static void testSpectrum()
{
    const double sr = 48000.0; auto s = sine (sr, 1000.0, 1.0, 1.0);
    lm::Spectrum sp; sp.push (s.data(), s.data(), (int) s.size());
    int best = 0; for (int k = 1; k < lm::Spectrum::kBinsOut; ++k) if (sp.levels()[k] > sp.levels()[best]) best = k;
    const double f = best * sr / lm::Spectrum::kFft;
    CHECK (std::fabs (f - 1000.0) < 20.0, "spectrum peak at %.1f Hz", f);
    CHECK (sp.levels()[best] > -3.f && sp.levels()[best] < 1.f, "spectrum level %.2f dB", sp.levels()[best]);
}

static void testMixCheck()
{
    lm::Measurements m; m.seconds = 120; m.integrated = -14.2f; m.truePeakDb = -1.4f; m.samplePeakDb = -1.6f; m.plr = 12.8f; m.lra = 6.f;
    m.correlation = 0.6f; m.monoLossDb = -1.2f; m.lowSideDb = -20.f; m.lowCorrelation = 0.98f; m.hasLow = true;
    auto p = lm::evaluateMix (m, -14.f, -1.f, 0.f, false);
    for (auto& q : p) CHECK (q.status == lm::Status::Pass, "%s should pass: %s", q.title.c_str(), q.tip.c_str());
    m.truePeakDb = 0.5f; m.integrated = -8.f; m.plr = 4.f; m.correlation = -0.5f; m.lowSideDb = -2.f; m.lowCorrelation = 0.1f;
    p = lm::evaluateMix (m, -14.f, -1.f, 0.f, false);
    for (auto& q : p) CHECK (q.status == lm::Status::Fail, "%s should fail", q.title.c_str());
    CHECK (p[1].tip.find ("Lower the Gain") != std::string::npos, "tip: %s", p[1].tip.c_str());
    lm::Measurements e; auto w = lm::evaluateMix (e, -14.f, -1.f, 0.f, false);
    for (auto& q : w) CHECK (q.status == lm::Status::Waiting, "%s should wait", q.title.c_str());
    CHECK (lm::targets().size() == 12, "targets");
}

static void testStreamPreview()
{
    const auto& pl = lm::streamPlatforms();
    CHECK (pl.size() == 7, "platforms");
    // loud master (-9 LUFS, -0.3 dBTP): turned down everywhere that normalises
    for (size_t i = 0; i < 6; ++i)
    {
        auto r = lm::streamPreview (pl[i], -9.f, -0.3f);
        CHECK (r.valid && std::fabs (r.gainDb - (pl[i].lufs + 9.f)) < 1e-4f, "%s loud gain %.2f", pl[i].name, r.gainDb);
        CHECK (std::fabs (r.lufsAfter - pl[i].lufs) < 1e-4f, "%s lufs after %.2f", pl[i].name, r.lufsAfter);
        CHECK (r.tpAfter < -0.3f, "%s tp after", pl[i].name);
    }
    CHECK (lm::streamPreview (pl[6], -9.f, -0.3f).gainDb == 0.f, "SoundCloud leaves the master alone");
    // quiet master (-20 LUFS, -10 dBTP): turned up by up/down services, left alone by down-only ones
    { auto r = lm::streamPreview (pl[0], -20.f, -10.f); CHECK (std::fabs (r.gainDb - 6.f) < 1e-4f && ! r.peakLimited, "Spotify up %.2f", r.gainDb); }
    { auto r = lm::streamPreview (pl[2], -20.f, -10.f); CHECK (r.gainDb == 0.f && std::fabs (r.lufsAfter + 20.f) < 1e-4f, "YouTube leaves quiet masters"); }
    // quiet but peaky: turn-up stops at the platform's peak limit
    { auto r = lm::streamPreview (pl[0], -20.f, -4.f); CHECK (r.peakLimited && std::fabs (r.gainDb - 3.f) < 1e-4f && std::fabs (r.tpAfter + 1.f) < 1e-4f, "peak limited %.2f / %.2f", r.gainDb, r.tpAfter); }
    CHECK (! lm::streamPreview (pl[0], -120.f, -120.f).valid, "silence invalid");
}

int main()
{
    testCeiling(); testIntersample(); testLatencyConstant(); testTransparentBelowCeiling(); testSteadyState(); testReleaseRecovers();
    testRobust(); testModes(); testDither(); testLoudness(); testStereo(); testSpectrum(); testMixCheck(); testStreamPreview();
    if (failures == 0) std::printf ("all tests passed\n");
    return failures == 0 ? 0 : 1;
}
