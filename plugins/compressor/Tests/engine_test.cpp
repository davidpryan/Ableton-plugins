// JUCE-free tests for the Compressor engine. Build: see CMakeLists.txt (COMP_BUILD_TESTS).
#include "DSP/Engine.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>

using namespace cmp;
static int g_fail = 0, g_checks = 0;
#define CHECK(cond, ...) do { ++g_checks; if (! (cond)) { ++g_fail; std::printf ("FAIL %s:%d  %s  ", __FILE__, __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;
struct Params
{
    float v[kNumParams];
    Params() { fillDefaults (v); v[cpEnable] = 0; v[mbEnable] = 0; v[trEnable] = 0; v[ckEnable] = 0; }
    float& operator[] (int i) { return v[i]; }
};
static std::vector<float> sine (double f, double amp, int n)
{
    std::vector<float> s ((size_t) n);
    for (int i = 0; i < n; ++i) s[(size_t) i] = (float) (amp * std::sin (2 * dsp::kPi * f * i / SR));
    return s;
}
static float peakOf (const std::vector<float>& x, int from = 0, int to = -1)
{
    if (to < 0) to = (int) x.size();
    float p = 0; for (int i = from; i < to; ++i) p = std::max (p, std::fabs (x[(size_t) i])); return p;
}
static double rmsOf (const std::vector<float>& x, int from, int to)
{
    double s = 0; for (int i = from; i < to; ++i) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, to - from));
}
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }

static void run (Engine& e, Params& p, std::vector<float>& L, std::vector<float>& R, int block = 256,
                 const std::vector<float>* scL = nullptr, const std::vector<float>* scR = nullptr)
{
    e.setParams (p.v);
    const int n = (int) L.size();
    for (int pos = 0; pos < n; pos += block)
    {
        const int c = std::min (block, n - pos);
        e.process (L.data() + pos, R.data() + pos, c, scL ? scL->data() + pos : nullptr, scR ? scR->data() + pos : (scL ? scL->data() + pos : nullptr));
    }
}
static Engine* make (Params& p) { auto* e = new Engine; e->prepare (SR); e->setParams (p.v); return e; }
static double goertzel (const std::vector<float>& x, double f, int from, int to)
{
    const double w = 2 * dsp::kPi * f / SR, c = 2 * std::cos (w); double s1 = 0, s2 = 0;
    for (int i = from; i < to; ++i) { const double s = x[(size_t) i] + c * s1 - s2; s2 = s1; s1 = s; }
    return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) * 2.0 / (to - from);
}

static void testParams()
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = kParamDefs[i];
        CHECK (d.def >= d.mn && d.def <= d.mx, "default out of range: %s", d.id);
        CHECK (std::strlen (d.id) < 30, "id too long %s", d.id);
        for (int j = i + 1; j < kNumParams; ++j) CHECK (std::strcmp (d.id, kParamDefs[j].id) != 0, "duplicate id %s", d.id);
        if (d.kind == K_CHOICE) CHECK ((int) splitChoices (d.choices).size() == (int) d.mx + 1, "choice count %s", d.id);
        if (d.centre != 0.f) CHECK (d.centre > d.mn && d.centre < d.mx, "centre %s", d.id);
    }
    CHECK (bandParam (7, BF_Sc) == kNumParams - 1 - 0 || bandParam (7, BF_Sc) < kNumParams, "band index");
    CHECK (indexOfId ("mb8Sc") == bandParam (7, BF_Sc), "mb8Sc index");
}


static double lin (double d) { return std::pow (10.0, d / 20.0); }

static void testStaticCurve()
{
    Params p; p[cpEnable] = 1; p[cpThresh] = -20; p[cpRatio] = 4; p[cpKnee] = 0; p[cpAttack] = 0.5f; p[cpRelease] = 50; p[cpStyle] = S_Clean;
    p[cpDetect] = 1;
    std::unique_ptr<Engine> e (make (p));
    auto L = sine (1000, lin (-6), 48000), R = L;
    run (*e, p, L, R);
    const double outDb = db (peakOf (L, 30000, 48000));
    // -6 dBFS peak, 14 dB over threshold at 4:1 -> 10.5 dB of reduction
    CHECK (std::fabs (outDb - (-6 - 10.5)) < 0.7, "steady-state level %.2f dB (expected -16.5)", outDb);
    // below threshold -> untouched
    e.reset (make (p));
    auto L2 = sine (1000, lin (-30), 24000), R2 = L2; auto ref = L2;
    run (*e, p, L2, R2);
    CHECK (std::fabs (db (peakOf (L2, 12000, 24000)) - db (peakOf (ref, 12000, 24000))) < 0.1, "below threshold must not change");
    // gain computer shape
    CHECK (std::fabs (Engine::gainComputer (-20.f, -20.f, 4.f, 0.f)) < 1e-6f, "at threshold");
    CHECK (std::fabs (Engine::gainComputer (0.f, -20.f, 4.f, 0.f) + 15.f) < 1e-4f, "0 dB in: -15 dB");
    const float k = Engine::gainComputer (-20.f, -20.f, 4.f, 10.f);
    CHECK (k < 0.f && k > -1.f, "soft knee at threshold is partial: %.3f", k);
}

static void testTiming()
{
    Params p; p[cpEnable] = 1; p[cpThresh] = -30; p[cpRatio] = 100; p[cpKnee] = 0; p[cpAttack] = 20; p[cpRelease] = 200; p[cpDetect] = 1;
    std::unique_ptr<Engine> e (make (p));
    const int n = 48000;
    auto L = sine (1000, lin (-10), n), R = L;
    for (int i = 0; i < n / 2; ++i) { L[(size_t) i] *= 0.01f; R[(size_t) i] *= 0.01f; }   // quiet first half, loud second
    std::vector<float> envIn (n);
    for (int i = 0; i < n; ++i) envIn[(size_t) i] = std::fabs (L[(size_t) i]);
    run (*e, p, L, R);
    // gain at +5 ms vs +100 ms after the step: attack must take effect gradually
    auto gainAt = [&] (int pos) { double a = 0, b = 0; for (int i = pos; i < pos + 48; ++i) { a += std::fabs (L[(size_t) i]); b += envIn[(size_t) i]; } return db (a / b); };
    const double gEarly = gainAt (n / 2 + 100), gLate = gainAt (n / 2 + 4800);
    CHECK (gEarly > gLate + 3.0, "attack should be gradual: early %.1f dB, late %.1f dB", gEarly, gLate);
    CHECK (gLate < -12.0, "late gain should be deep: %.1f", gLate);
}

static int firstPeakIndex (const std::vector<float>& x)
{
    int bi = 0; float bm = 0;
    for (size_t i = 0; i < x.size(); ++i) if (std::fabs (x[i]) > bm) { bm = std::fabs (x[i]); bi = (int) i; }
    return bi;
}

static void testLookaheadLatency()
{
    Params p; p[cpEnable] = 1; p[cpThresh] = 0; p[cpLookahead] = 5; p[cpRatio] = 1;
    std::unique_ptr<Engine> e (make (p)); e->setParams (p.v);
    const int lat = e->latencySamples();
    CHECK (lat == 240, "lookahead 5 ms @48k = 240 samples (got %d)", lat);
    std::vector<float> L (4096, 0.f), R = L; L[100] = 1.f; R[100] = 1.f;
    run (*e, p, L, R, 128);
    CHECK (firstPeakIndex (L) == 100 + lat, "impulse at %d expected %d", firstPeakIndex (L), 100 + lat);
    // dry/wet mix aligned with latency: mix 0% must also be delayed by latency
    p[cpMix] = 0; e.reset (make (p));
    std::vector<float> L2 (4096, 0.f), R2 = L2; L2[100] = 1.f;
    run (*e, p, L2, R2, 128);
    CHECK (firstPeakIndex (L2) == 100 + lat, "mix 0 alignment");
    // lookahead avoids overshoot on a sudden loud burst
    Params q; q[cpEnable] = 1; q[cpThresh] = -20; q[cpRatio] = 100; q[cpKnee] = 0; q[cpAttack] = 5; q[cpRelease] = 100; q[cpDetect] = 1; q[cpLookahead] = 0;
    auto burst = sine (1000, 1.0, 9600); for (int i = 0; i < 4800; ++i) burst[(size_t) i] *= 0.01f;
    auto b1 = burst, b1r = burst; std::unique_ptr<Engine> e1 (make (q)); run (*e1, q, b1, b1r);
    q[cpLookahead] = 10; auto b2 = burst, b2r = burst; std::unique_ptr<Engine> e2 (make (q)); run (*e2, q, b2, b2r);
    const float p1 = peakOf (b1, 4800, 5100), p2 = peakOf (b2, 4800, 5100 + 480);
    CHECK (p2 < p1 * 0.5f, "lookahead should catch the burst start: %.3f vs %.3f", p2, p1);
}

static void testStyles()
{
    // every style must reduce a loud sine and stay finite
    for (int s = 0; s < 8; ++s)
    {
        Params p; p[cpEnable] = 1; p[cpStyle] = (float) s; p[cpThresh] = -30; p[cpRatio] = 8; p[opPeak] = 70; p[cpAttack] = 5; p[cpRelease] = 100;
        std::unique_ptr<Engine> e (make (p));
        auto L = sine (440, 0.7, 48000), R = L;
        run (*e, p, L, R);
        const float pk = peakOf (L, 40000, 48000);
        CHECK (std::isfinite (pk) && pk < 0.7f, "style %d should reduce level (peak %.3f)", s, pk);
        CHECK (pk > 0.005f, "style %d should not mute (peak %.4f)", s, pk);
    }
    // bus ratios step 2:1 / 4:1 / 10:1
    float levels[3];
    for (int r = 0; r < 3; ++r)
    {
        Params p; p[cpEnable] = 1; p[cpStyle] = S_Bus; p[cpThresh] = -30; p[busRatio] = (float) r; p[busAttack] = 1; p[busRelease] = 1;
        std::unique_ptr<Engine> e (make (p));
        auto L = sine (1000, 0.5, 48000), R = L; run (*e, p, L, R);
        levels[r] = peakOf (L, 40000, 48000);
    }
    CHECK (levels[0] > levels[1] && levels[1] > levels[2], "bus ratio steps: %.3f %.3f %.3f", levels[0], levels[1], levels[2]);
    // opto: limit mode compresses harder; more peak reduction compresses more
    auto optoLevel = [&] (float peak, bool limit)
    {
        Params p; p[cpEnable] = 1; p[cpStyle] = S_Opto; p[opPeak] = peak; p[opLimit] = limit ? 1.f : 0.f;
        std::unique_ptr<Engine> e (make (p));
        auto L = sine (1000, 0.5, 96000), R = L; run (*e, p, L, R);
        return peakOf (L, 80000, 96000);
    };
    CHECK (optoLevel (80, true) < optoLevel (80, false), "limit < compress");
    CHECK (optoLevel (80, false) < optoLevel (30, false), "peak reduction raises GR");
    // opto release is program dependent: longer compression -> slower recovery
    auto recovery = [&] (int loudMs)
    {
        Params p; p[cpEnable] = 1; p[cpStyle] = S_Opto; p[opPeak] = 70;
        std::unique_ptr<Engine> e (make (p));
        const int loud = (int) (loudMs * 48.0), tail = 48000;
        auto L = sine (1000, 0.5, loud + tail);
        for (int i = loud; i < loud + tail; ++i) L[(size_t) i] *= 0.02f;
        auto R = L; auto ref = L; run (*e, p, L, R);
        const int a = loud + 24000;   // 500 ms after the loud part stopped
        return db (rmsOf (L, a, a + 2400)) - db (rmsOf (ref, a, a + 2400));
    };
    CHECK (recovery (100) > recovery (4000) + 1.0, "short compression recovers faster (%.1f vs %.1f dB)", recovery (100), recovery (4000));
    // auto gain raises the output of a compressed signal
    Params p; p[cpEnable] = 1; p[cpThresh] = -30; p[cpRatio] = 6;
    std::unique_ptr<Engine> e1 (make (p)), e2;
    auto A = sine (1000, 0.3, 48000), Ar = A; run (*e1, p, A, Ar);
    p[cpAutoGain] = 1; e2.reset (make (p)); auto B = sine (1000, 0.3, 48000), Br = B; run (*e2, p, B, Br);
    CHECK (peakOf (B, 40000, 48000) > peakOf (A, 40000, 48000) * 1.3f, "auto gain");
    // sidechain high-pass keeps lows from triggering the compressor
    Params h; h[cpEnable] = 1; h[cpThresh] = -30; h[cpRatio] = 10; h[cpScHp] = 400;
    std::unique_ptr<Engine> e3 (make (h)); auto lo = sine (60, 0.5, 48000), lor = lo; run (*e3, h, lo, lor);
    CHECK (peakOf (lo, 40000, 48000) > 0.4f, "HP sidechain: 60 Hz passes uncompressed (%.3f)", peakOf (lo, 40000, 48000));
    // range limits reduction
    Params rg; rg[cpEnable] = 1; rg[cpThresh] = -40; rg[cpRatio] = 100; rg[cpRange] = 6; rg[cpKnee] = 0;
    std::unique_ptr<Engine> e4 (make (rg)); auto rr = sine (1000, 0.5, 48000), rrr = rr; run (*e4, rg, rr, rrr);
    CHECK (std::fabs (db (peakOf (rr, 40000, 48000)) - (db (0.5) - 6.0)) < 0.7, "range 6 dB: %.2f", db (peakOf (rr, 40000, 48000)));
    // mix 0 => untouched
    Params m; m[cpEnable] = 1; m[cpThresh] = -40; m[cpRatio] = 20; m[cpMix] = 0;
    std::unique_ptr<Engine> e5 (make (m)); auto mm = sine (1000, 0.5, 24000), mmr = mm; auto mref = mm; run (*e5, m, mm, mmr);
    float md = 0; for (size_t i = 12000; i < mm.size(); ++i) md = std::max (md, std::fabs (mm[i] - mref[i]));
    CHECK (md < 1e-4f, "comp mix 0 diff %.6f", md);
}

static void testExternalSidechain()
{
    Params p; p[cpEnable] = 1; p[cpThresh] = -30; p[cpRatio] = 10; p[cpScExt] = 1; p[cpKnee] = 0; p[cpAttack] = 1; p[cpRelease] = 100;
    std::unique_ptr<Engine> e (make (p));
    auto L = sine (440, lin (-40), 48000), R = L, ref = L;     // main below threshold on its own
    auto sc = sine (100, 0.8, 48000);
    run (*e, p, L, R, 256, &sc, &sc);
    CHECK (peakOf (L, 40000, 48000) < peakOf (ref, 40000, 48000) * 0.6f, "external sidechain should duck the main signal");
    // no sidechain connected -> falls back to the internal detector (no crash, finite)
    std::unique_ptr<Engine> e2 (make (p)); auto L2 = ref, R2 = ref; run (*e2, p, L2, R2);
    CHECK (std::isfinite (peakOf (L2)), "no sidechain fallback");
}

static void testMultiband()
{
    // 1) crossover network is magnitude-flat for every band count
    for (int nb = 2; nb <= 8; ++nb)
    {
        Params p; p[mbEnable] = 1; p[mbBands] = (float) nb;
        for (int b = 0; b < 8; ++b) { p[bandParam (b, BF_Ratio)] = 1; p[bandParam (b, BF_Thr)] = 0; }
        for (double f : { 60.0, 300.0, 1200.0, 4000.0, 9000.0, 15000.0 })
        {
            std::unique_ptr<Engine> e (make (p));
            auto L = sine (f, 0.3, 24000), R = L; run (*e, p, L, R);
            const double d = db (rmsOf (L, 12000, 24000)) - db (0.3 / std::sqrt (2.0));
            CHECK (std::fabs (d) < 0.35, "bands %d @ %.0f Hz flat within 0.35 dB (got %.3f)", nb, f, d);
        }
    }
    // 1b) dynamic phase: unity gain is a bit-exact pass-through (no crossover phase shift), gain changes still work
    {
        Params p; p[mbEnable] = 1; p[mbBands] = 8; p[mbPhase] = 1;
        for (int b = 0; b < 8; ++b) p[bandParam (b, BF_Ratio)] = 1;
        std::unique_ptr<Engine> e (make (p));
        std::mt19937 rng (5); std::uniform_real_distribution<float> d (-0.5f, 0.5f);
        std::vector<float> L (8000), R (8000); for (auto& v : L) v = d (rng); for (auto& v : R) v = d (rng);
        auto L0 = L; run (*e, p, L, R);
        float md = 0; for (size_t i = 0; i < L.size(); ++i) md = std::max (md, std::fabs (L[i] - L0[i]));
        CHECK (md < 1e-5f, "dynamic phase unity pass-through diff %g", md);
        p[bandParam (1, BF_Gain)] = 12; p[mb2Rel] = 5; e.reset (make (p));
        auto h = sine (300, 0.1, 48000), Rh = h; run (*e, p, h, Rh);
        CHECK (db (rmsOf (h, 40000, 48000)) > db (0.1 / std::sqrt (2.0)) + 8.0, "dynamic phase band gain applies (%.1f dB)", db (rmsOf (h, 40000, 48000)));
    }
    // 2) band compression is confined to its band
    {
        Params p; p[mbEnable] = 1; p[mbBands] = 3;
        for (int b = 1; b < 3; ++b) p[bandParam (b, BF_Ratio)] = 1;
        p[bandParam (0, BF_Thr)] = -40; p[bandParam (0, BF_Ratio)] = 10; p[bandParam (0, BF_Att)] = 1; p[mbKnee] = 0;
        std::unique_ptr<Engine> e (make (p));
        auto lo = sine (50, 0.5, 48000), hi = sine (6000, 0.5, 48000);
        std::vector<float> mixv (48000); for (int i = 0; i < 48000; ++i) mixv[(size_t) i] = lo[(size_t) i] + hi[(size_t) i];
        auto R = mixv; run (*e, p, mixv, R);
        const double gLo = goertzel (mixv, 50, 30000, 48000), gHi = goertzel (mixv, 6000, 30000, 48000);
        CHECK (gHi > 0.45, "high band untouched (%.3f)", gHi);
        CHECK (gLo < 0.25, "low band reduced (%.3f)", gLo);
    }
    // 3) band gain, solo and bypass
    {
        Params p; p[mbEnable] = 1; p[mbBands] = 2; p[mbX1] = 1000;
        p[bandParam (1, BF_Gain)] = 12; p[bandParam (0, BF_Ratio)] = 1; p[bandParam (1, BF_Ratio)] = 1;
        std::unique_ptr<Engine> e (make (p));
        auto h = sine (8000, 0.1, 48000), R = h; run (*e, p, h, R);
        CHECK (std::fabs (db (rmsOf (h, 36000, 48000)) - db (0.1 / std::sqrt (2.0)) - 12.0) < 0.5, "band gain +12 dB");
        p[bandParam (1, BF_Gain)] = 0; p[bandParam (0, BF_Solo)] = 1; e.reset (make (p));
        auto h2 = sine (8000, 0.1, 24000), R2 = h2; run (*e, p, h2, R2);
        CHECK (rmsOf (h2, 12000, 24000) < 0.005, "soloing the low band mutes the 8 kHz tone");
    }
    // 4) expander lowers quiet signals, upward compression raises them, both leave loud signals alone
    {
        Params p; p[mbEnable] = 1; p[mbBands] = 2; p[mbX1] = 100; p[mbKnee] = 0;
        p[bandParam (1, BF_Thr)] = -30; p[bandParam (1, BF_Ratio)] = 4; p[bandParam (1, BF_Mode)] = 1;
        p[bandParam (1, BF_Att)] = 1; p[bandParam (1, BF_Rel)] = 20;
        std::unique_ptr<Engine> e (make (p));
        auto q = sine (3000, lin (-45), 24000), R = q, ref = q; run (*e, p, q, R);
        CHECK (db (rmsOf (q, 12000, 24000)) < db (rmsOf (ref, 12000, 24000)) - 10.0, "expander reduces quiet content");
        p[bandParam (1, BF_Mode)] = 2; p[bandParam (1, BF_Range)] = 20; e.reset (make (p));
        auto q2 = sine (3000, lin (-45), 24000), R2 = q2; run (*e, p, q2, R2);
        CHECK (db (rmsOf (q2, 12000, 24000)) > db (rmsOf (ref, 12000, 24000)) + 6.0, "upward raises quiet content");
        auto big = sine (3000, 0.5, 24000), R3 = big, bref = big; e.reset (make (p)); run (*e, p, big, R3);
        CHECK (std::fabs (db (rmsOf (big, 12000, 24000)) - db (rmsOf (bref, 12000, 24000))) < 0.5, "loud signals untouched by upward");
    }
    // 5) per-band external sidechain
    {
        Params p; p[mbEnable] = 1; p[mbBands] = 2; p[mbX1] = 1000; p[mbKnee] = 0;
        p[bandParam (1, BF_Thr)] = -30; p[bandParam (1, BF_Ratio)] = 10; p[bandParam (1, BF_Sc)] = 1; p[bandParam (1, BF_Att)] = 1;
        std::unique_ptr<Engine> e (make (p));
        auto L = sine (5000, lin (-40), 48000), R = L, ref = L; auto sc = sine (5000, 0.8, 48000);
        run (*e, p, L, R, 256, &sc, &sc);
        CHECK (rmsOf (L, 40000, 48000) < rmsOf (ref, 40000, 48000) * 0.6, "band sidechain ducks band");
    }
}

static void testTransient()
{
    // decaying hits: attack boost raises the first peak relative to the tail, sustain boost raises the tail
    auto hits = [] ()
    {
        std::vector<float> x (48000, 0.f);
        for (int h = 0; h < 4; ++h)
            for (int i = 0; i < 9000; ++i)
                x[(size_t) (h * 12000 + i)] = (float) (0.6 * std::exp (-i / 1800.0) * std::sin (2 * dsp::kPi * 200 * i / SR));
        return x;
    };
    auto measure = [&] (float atk, float sus, double& peakDb, double& tailDb)
    {
        Params p; p[trEnable] = 1; p[trAttack] = atk; p[trSustain] = sus;
        std::unique_ptr<Engine> e (make (p));
        auto L = hits(), R = L; run (*e, p, L, R);
        peakDb = db (peakOf (L, 24000, 24000 + 1200));
        tailDb = db (rmsOf (L, 24000 + 4000, 24000 + 6000));
    };
    double p0, t0, p1, t1, p2, t2, p3, t3;
    measure (0, 0, p0, t0); measure (100, 0, p1, t1); measure (-100, 0, p2, t2); measure (0, 100, p3, t3);
    CHECK (std::fabs (p0 - db (0.6)) < 1.0, "neutral settings leave the peak alone (%.2f)", p0);
    CHECK (p1 > p0 + 3.0, "attack +100 boosts the transient (%.1f vs %.1f)", p1, p0);
    CHECK (p2 < p0 - 3.0, "attack -100 reduces the transient (%.1f vs %.1f)", p2, p0);
    CHECK (t3 > t0 + 3.0, "sustain +100 raises the tail (%.1f vs %.1f)", t3, t0);
    // silence in -> silence out (the sustain boost must not lift the noise floor)
    Params p; p[trEnable] = 1; p[trSustain] = 100; std::unique_ptr<Engine> e (make (p));
    std::vector<float> z (24000, 1e-6f), zr = z; run (*e, p, z, zr);
    CHECK (peakOf (z, 12000) < 1e-4f, "no noise floor lift");
}

static void testClipper()
{
    for (int shape = 0; shape < 6; ++shape)
        for (int osI = 0; osI < 4; ++osI)
        {
            Params p; p[ckEnable] = 1; p[ckDrive] = 12; p[ckCeiling] = -6; p[ckShape] = (float) shape; p[ckOS] = (float) osI; p[ckKnee] = 80;
            std::unique_ptr<Engine> e (make (p));
            auto L = sine (997, 0.7, 24000), R = L; run (*e, p, L, R);
            const float pk = peakOf (L, 6000, 24000);
            CHECK (std::isfinite (pk) && pk <= (float) lin (-6.0) * 1.12f, "shape %d os %d peak %.3f over ceiling %.3f", shape, osI, pk, lin (-6.0));
            CHECK (pk > 0.2f, "shape %d os %d shouldn't mute (%.3f)", shape, osI, pk);
        }
    {   // hard clip with oversampling off hits the ceiling exactly
        Params p; p[ckEnable] = 1; p[ckDrive] = 12; p[ckCeiling] = -6; p[ckShape] = 0; p[ckOS] = 0; std::unique_ptr<Engine> e (make (p));
        auto L = sine (997, 0.7, 24000), R = L; run (*e, p, L, R);
        CHECK (std::fabs (peakOf (L, 6000) - (float) lin (-6.0)) < 1e-3f, "hard clip ceiling %.4f", peakOf (L, 6000));
    }
    // oversampling lowers aliasing: 9.7 kHz tone, 3rd harmonic 29.1k aliases to 18.9k
    auto alias = [&] (int osI)
    {
        Params p; p[ckEnable] = 1; p[ckDrive] = 14; p[ckCeiling] = -6; p[ckShape] = 0; p[ckOS] = (float) osI; std::unique_ptr<Engine> e (make (p));
        auto L = sine (9700, 0.8, 48000), R = L; run (*e, p, L, R);
        return db (goertzel (L, 18900, 12000, 48000));
    };
    const double a0 = alias (0), a2 = alias (2), a3 = alias (3);
    CHECK (a2 < a0 - 15.0 && a3 < a0 - 15.0, "aliasing off %.1f dB, 4x %.1f dB, 8x %.1f dB", a0, a2, a3);
    // latency reporting and alignment for each factor
    for (int osI = 1; osI < 4; ++osI)
    {
        Params p; p[ckEnable] = 1; p[ckOS] = (float) osI; p[ckDrive] = 0; p[ckCeiling] = 0; p[ckShape] = 0; p[ckMix] = 100;
        std::unique_ptr<Engine> e (make (p)); const int lat = e->latencySamples();
        CHECK (lat == dsp::Oversampler::latencyFor (osI), "latency %d", lat);
        std::vector<float> L (2048, 0.f), R = L; L[300] = 0.5f; run (*e, p, L, R, 100);
        CHECK (firstPeakIndex (L) == 300 + lat, "os %d impulse at %d expected %d", osI, firstPeakIndex (L), 300 + lat);
        CHECK (std::fabs (L[(size_t) (300 + lat)] - 0.5f) < 0.05f, "os %d impulse amplitude %.3f", osI, L[(size_t) (300 + lat)]);
    }
    // clip mix 0 returns the aligned dry signal
    Params p; p[ckEnable] = 1; p[ckDrive] = 24; p[ckMix] = 0; p[ckOS] = 1; std::unique_ptr<Engine> e (make (p));
    std::vector<float> L (4096, 0.f), R = L; L[500] = 0.9f; run (*e, p, L, R, 64);
    CHECK (firstPeakIndex (L) == 500 + e->latencySamples() && std::fabs (L[(size_t) (500 + e->latencySamples())] - 0.9f) < 1e-5f, "clip mix 0");
}

// ---------------------------------------------------------------- wave 2 models
static float steadyPeak (Params& p, double amp, double f = 1000, int n = 48000, int from = 40000)
{
    std::unique_ptr<Engine> e (make (p));
    auto L = sine (f, amp, n), R = L; run (*e, p, L, R);
    return peakOf (L, from, n);
}
static double harmonicRatio (Params& p, double amp)
{
    std::unique_ptr<Engine> e (make (p));
    auto L = sine (500, amp, 48000), R = L; run (*e, p, L, R);
    const double f0 = goertzel (L, 500, 24000, 48000);
    return (goertzel (L, 1000, 24000, 48000) + goertzel (L, 1500, 24000, 48000)) / std::max (f0, 1e-9);
}

static void testModels()
{
    // every model reduces a loud sine, stays finite, does not mute
    for (int m = 1; m <= 4; ++m)
    {
        Params p; p[cpEnable] = 1; p[cpModel] = (float) m; p[cpThresh] = -30; p[cpRatio] = 8; p[fetInput] = 24; p[vmThresh] = -30;
        const float pk = steadyPeak (p, 0.7);
        CHECK (std::isfinite (pk) && pk < 0.6f && pk > 0.005f, "model %d should reduce level (peak %.3f)", m, pk);
    }
    // the model choice is ignored while cpModel is Style, and lookahead latency only applies to the classic styles
    {
        Params p; p[cpEnable] = 1; p[cpLookahead] = 5; std::unique_ptr<Engine> e (make (p));
        CHECK (e->latencySamples() == 240, "style latency %d", e->latencySamples());
        p[cpModel] = M_Fet; e->setParams (p.v);
        CHECK (e->latencySamples() == 0, "FET reports no lookahead latency (%d)", e->latencySamples());
    }

    // ---- FET
    auto fet = [] (float ratioIdx, float input, float atk = 3, float rel = 5)
    {
        Params p; p[cpEnable] = 1; p[cpModel] = M_Fet; p[fetRatio] = ratioIdx; p[fetInput] = input; p[fetAttack] = atk; p[fetRelease] = rel; p[cpChar] = 0;
        return p;
    };
    {
        Params a = fet (0, 24), b = fet (3, 24);
        CHECK (steadyPeak (b, 0.5) < steadyPeak (a, 0.5) * 0.8f, "FET 20:1 compresses harder than 4:1");
        Params c = fet (0, 0), d = fet (0, 30);
        CHECK (steadyPeak (d, 0.5) < steadyPeak (c, 0.5) * 0.7f, "FET more input = more reduction (level compensated)");
        // static gain at 4:1 below threshold is unity (Output 0, level compensated)
        Params u = fet (0, 0);
        CHECK (std::fabs (db (steadyPeak (u, 0.05)) - db (0.05)) < 0.3, "FET below threshold is unity: %.2f dB", db (steadyPeak (u, 0.05)));
        // all-buttons: over-compression, output falls as input rises well above threshold
        Params ab = fet (4, 24), r20 = fet (3, 24);
        const double abLo = db (steadyPeak (ab, 0.3)), abHi = db (steadyPeak (ab, 0.9));
        const double rLo = db (steadyPeak (r20, 0.3)), rHi = db (steadyPeak (r20, 0.9));
        CHECK (abHi < abLo + 0.1 && rHi > rLo, "FET all-buttons slope %.2f -> %.2f, 20:1 %.2f -> %.2f", abLo, abHi, rLo, rHi);
    }
    {
        // attack 7 (20 us) clamps a step faster than attack 1 (800 us)
        auto firstMs = [&] (float atk)
        {
            Params p = fet (3, 30, atk, 5);
            std::unique_ptr<Engine> e (make (p));
            std::vector<float> L (4800, 0.f); for (size_t i = 2400; i < L.size(); ++i) L[i] = (i % 2 ? 0.5f : -0.5f) * 0.f + 0.5f * (float) std::sin (2 * dsp::kPi * 3000 * i / SR);
            auto R = L; run (*e, p, L, R);
            return peakOf (L, 2400, 2448);   // first millisecond after the step
        };
        CHECK (firstMs (7) < firstMs (1) * 0.85f, "FET attack 7 faster than 1 (%.3f vs %.3f)", firstMs (7), firstMs (1));
        // release 7 (50 ms) recovers faster than release 1 (1.1 s)
        auto rec = [&] (float rel)
        {
            Params p = fet (1, 30, 3, rel);
            std::unique_ptr<Engine> e (make (p));
            auto L = sine (1000, 0.5, 48000); for (size_t i = 24000; i < L.size(); ++i) L[i] *= 0.05f;
            auto R = L, ref = L; run (*e, p, L, R);
            return db (rmsOf (L, 33600, 36000)) - db (rmsOf (ref, 33600, 36000));
        };
        CHECK (rec (7) > rec (1) + 3.0, "FET release 7 recovers faster (%.1f vs %.1f dB)", rec (7), rec (1));
    }
    {
        Params clean = fet (1, 24), dirty = fet (1, 24); dirty[cpChar] = 100;
        CHECK (harmonicRatio (dirty, 0.5) > harmonicRatio (clean, 0.5) * 2.0 + 1e-4, "FET character adds harmonics (%.5f vs %.5f)", harmonicRatio (dirty, 0.5), harmonicRatio (clean, 0.5));
    }

    // ---- Vari-mu: the ratio rises with level
    {
        auto slope = [] (float a, float b) { return ((b + Engine::variMuCurve (b)) - (a + Engine::variMuCurve (a))) / (b - a); };
        const float s0 = slope (-2.f, 2.f), s1 = slope (8.f, 12.f), s2 = slope (25.f, 30.f);
        CHECK (s0 > s1 && s1 > s2 && s0 < 1.f && s2 > 0.1f, "vari-mu slopes %.2f %.2f %.2f", s0, s1, s2);
        CHECK (Engine::variMuCurve (-30.f) > -0.05f, "vari-mu leaves low levels alone");
        Params a; a[cpEnable] = 1; a[cpModel] = M_VariMu; a[vmThresh] = -10; a[vmDrive] = 0;
        Params b = a; b[vmThresh] = -30;
        CHECK (steadyPeak (b, 0.5, 1000, 96000, 80000) < steadyPeak (a, 0.5, 1000, 96000, 80000) * 0.7f, "vari-mu lower threshold = more reduction");
        // time 1 (0.3 s) recovers faster than time 4 (5 s)
        auto rec = [&] (float t)
        {
            Params p = b; p[vmTime] = t;
            std::unique_ptr<Engine> e (make (p));
            auto L = sine (1000, 0.5, 96000); for (size_t i = 48000; i < L.size(); ++i) L[i] *= 0.03f;
            auto R = L, ref = L; run (*e, p, L, R);
            return db (rmsOf (L, 72000, 76800)) - db (rmsOf (ref, 72000, 76800));
        };
        CHECK (rec (0) > rec (3) + 3.0, "vari-mu time 1 recovers faster (%.1f vs %.1f dB)", rec (0), rec (3));
        Params clean = b, tube = b; tube[vmDrive] = 100;
        CHECK (harmonicRatio (tube, 0.5) > harmonicRatio (clean, 0.5) * 2.0 + 1e-4, "vari-mu drive adds harmonics");
    }

    // ---- OTT
    {
        Params p; p[cpEnable] = 1; p[cpModel] = M_Ott; p[ottDepth] = 0;
        std::unique_ptr<Engine> e (make (p));
        std::mt19937 rng (5); std::uniform_real_distribution<float> d (-0.5f, 0.5f);
        std::vector<float> L (9000), R (9000); for (auto& v : L) v = d (rng); for (auto& v : R) v = d (rng);
        auto L0 = L; run (*e, p, L, R);
        CHECK (std::fabs (db (rmsOf (L, 1000, 9000)) - db (rmsOf (L0, 1000, 9000))) < 0.1, "OTT depth 0 keeps the level of noise");
        for (double f : { 40.0, 300.0, 2500.0, 12000.0 })
        {
            std::unique_ptr<Engine> eq (make (p)); auto S = sine (f, 0.3, 24000), Sr = S, S0 = S; run (*eq, p, S, Sr);
            CHECK (std::fabs (db (rmsOf (S, 12000, 24000)) - db (rmsOf (S0, 12000, 24000))) < 0.1, "OTT depth 0 is flat at %.0f Hz", f);
        }

        Params o; o[cpEnable] = 1; o[cpModel] = M_Ott; o[ottDepth] = 100; o[ottLow] = 0; o[ottMid] = 0; o[ottHigh] = 0;
        const double quiet = db (steadyPeak (o, lin (-55))), loud = db (steadyPeak (o, lin (-3)));
        CHECK (quiet > -55 + 8, "OTT lifts quiet material: %.1f dB", quiet);
        CHECK (loud < -3 - 8, "OTT pushes loud material down: %.1f dB", loud);
        Params noUp = o; noUp[ottUp] = 0;
        CHECK (std::fabs (db (steadyPeak (noUp, lin (-55))) + 55) < 0.5, "OTT upward 0 leaves quiet material");
        Params noDown = o; noDown[ottDown] = 0;
        CHECK (std::fabs (db (steadyPeak (noDown, lin (-3))) + 3) < 0.5, "OTT downward 0 leaves loud material");
        Params low = o; low[ottUp] = 0; low[ottDown] = 0; low[ottLow] = 6;
        CHECK (std::fabs (db (steadyPeak (low, lin (-20), 25)) - (-14)) < 1.0, "OTT low band gain: %.2f", db (steadyPeak (low, lin (-20), 25)));
        CHECK (std::fabs (db (steadyPeak (low, lin (-20), 6000)) - (-20)) < 0.7, "OTT low band gain leaves highs");
        // meters
        Params mm = o; std::unique_ptr<Engine> em (make (mm));
        auto Lm = sine (1000, 0.7, 24000), Rm = Lm; run (*em, mm, Lm, Rm);
        const Meters m = em->takeMeters();
        CHECK (m.ottGr[1] < -6.f && m.compGr > 6.f, "OTT meters mid %.1f gr %.1f", m.ottGr[1], m.compGr);
    }

    // ---- Drum punch
    {
        // decaying 'hits' every 250 ms
        std::vector<float> hits (48000);
        for (size_t i = 0; i < hits.size(); ++i) { const double t = (double) (i % 12000) / SR; hits[i] = (float) (0.7 * std::exp (-t * 18.0) * std::sin (2 * dsp::kPi * 120 * t)); }
        auto proc = [&] (float punch, float body, float crush)
        {
            Params p; p[cpEnable] = 1; p[cpModel] = M_DrumPunch; p[cpThresh] = -24; p[cpRatio] = 4; p[cpAttack] = 10; p[cpRelease] = 100;
            p[dpPunch] = punch; p[dpBody] = body; p[dpCrush] = crush;
            std::unique_ptr<Engine> e (make (p)); auto L = hits, R = hits; run (*e, p, L, R); return L;
        };
        const auto base = proc (0, 0, 0), pun = proc (100, 0, 0), bod = proc (0, 100, 0), cr = proc (0, 0, 100);
        // attack window: first 3 ms of the last hit; tail: 120-200 ms into it
        const int h = 36000;
        CHECK (peakOf (pun, h, h + 144) > peakOf (base, h, h + 144) * 1.25f, "punch lifts the attack (%.3f vs %.3f)", peakOf (pun, h, h + 144), peakOf (base, h, h + 144));
        CHECK (rmsOf (bod, h + 5760, h + 9600) > rmsOf (base, h + 5760, h + 9600) * 1.3, "body lifts the tail");
        CHECK (rmsOf (cr, h + 5760, h + 9600) > rmsOf (base, h + 5760, h + 9600) * 1.5, "crush adds a squashed parallel layer");
        Params p; p[cpEnable] = 1; p[cpModel] = M_DrumPunch; p[cpThresh] = -24; p[cpRatio] = 4;
        CHECK (steadyPeak (p, 0.5) < 0.4f, "drum punch compresses a steady tone");
    }
}

static void testGlobal()
{
    // everything off: transparent (M/S round trip, gain ramps neutral)
    for (int ms = 0; ms < 2; ++ms)
    {
        Params p; p[msMode] = (float) ms; std::unique_ptr<Engine> e (make (p));
        std::mt19937 rng (3); std::uniform_real_distribution<float> d (-0.5f, 0.5f);
        std::vector<float> L (5000), R (5000); for (auto& v : L) v = d (rng); for (auto& v : R) v = d (rng);
        auto L0 = L, R0 = R; run (*e, p, L, R, 333);
        float md = 0; for (size_t i = 0; i < L.size(); ++i) md = std::max ({ md, std::fabs (L[i] - L0[i]), std::fabs (R[i] - R0[i]) });
        CHECK (md < 1e-5f, "transparent ms=%d diff %.7f", ms, md);
    }
    // mid/side: compressor reacts to the mid only, side signal passes
    {
        Params p; p[msMode] = 1; p[cpEnable] = 1; p[cpThresh] = -40; p[cpRatio] = 20; p[cpLink] = 0; p[cpKnee] = 0;
        std::unique_ptr<Engine> e (make (p));
        auto L = sine (440, 0.5, 48000), R = L;
        for (size_t i = 0; i < R.size(); ++i) R[i] = -R[i] * 0.0f + 0.0f;      // L only => mid and side both 0.25
        run (*e, p, L, R);
        CHECK (std::isfinite (peakOf (L)) && peakOf (L, 40000) < 0.45f, "M/S compression active");
    }
    // bypass: output equals the delayed input
    {
        Params p; p[cpEnable] = 1; p[cpThresh] = -60; p[cpRatio] = 100; p[cpLookahead] = 2; p[bypass] = 1; p[outGain] = 12;
        std::unique_ptr<Engine> e (make (p));
        auto L = sine (1000, 0.5, 24000), R = L, ref = L; run (*e, p, L, R);
        const int lat = e->latencySamples(); float md = 0;
        for (size_t i = 6000; i < L.size(); ++i) md = std::max (md, std::fabs (L[i] - ref[i - (size_t) lat]));
        CHECK (md < 1e-4f, "bypass is a delayed copy (diff %.6f)", md);
    }
    // in/out gain
    {
        Params p; p[inGain] = 6; p[outGain] = -12; std::unique_ptr<Engine> e (make (p));
        auto L = sine (1000, 0.5, 24000), R = L; run (*e, p, L, R);
        CHECK (std::fabs (db (peakOf (L, 12000)) - (db (0.5) - 6.0)) < 0.1, "in/out gain %.2f", db (peakOf (L, 12000)));
    }
    // meters report something sensible
    {
        Params p; p[cpEnable] = 1; p[cpThresh] = -30; p[cpRatio] = 10; std::unique_ptr<Engine> e (make (p));
        auto L = sine (1000, 0.5, 24000), R = L; run (*e, p, L, R);
        const Meters m = e->takeMeters();
        CHECK (m.compGr > 6.f && m.inPk[0] > 0.45f && m.outPk[0] < m.inPk[0], "meters gr %.1f in %.2f out %.2f", m.compGr, m.inPk[0], m.outPk[0]);
    }
}

static void testBlockSizeIndependence()
{
    Params p;
    p[trEnable] = 1; p[trAttack] = 40; p[cpEnable] = 1; p[cpThresh] = -24; p[cpRatio] = 5; p[cpLookahead] = 1;
    p[mbEnable] = 1; p[mbBands] = 4; p[bandParam (1, BF_Thr)] = -30; p[bandParam (1, BF_Ratio)] = 4;
    p[ckEnable] = 1; p[ckDrive] = 6; p[ckOS] = 2;
    std::mt19937 rng (11); std::uniform_real_distribution<float> d (-0.7f, 0.7f);
    std::vector<float> in (20000); for (size_t i = 0; i < in.size(); ++i) in[i] = d (rng) * (float) std::sin (i * 0.001);
    auto runWith = [&] (int block)
    {
        std::unique_ptr<Engine> e (make (p)); auto L = in, R = in; run (*e, p, L, R, block); return L;
    };
    for (int model = 0; model <= 4; ++model)
    {
        p[cpModel] = (float) model; p[dpPunch] = 70; p[dpCrush] = 30; p[ottDepth] = 80;
        const auto a = runWith (512), b = runWith (1), c = runWith (333), d2 = runWith (1500);
        float m1 = 0, m2 = 0, m3 = 0;
        for (size_t i = 0; i < a.size(); ++i) { m1 = std::max (m1, std::fabs (a[i] - b[i])); m2 = std::max (m2, std::fabs (a[i] - c[i])); m3 = std::max (m3, std::fabs (a[i] - d2[i])); }
        CHECK (m1 < 1e-4f && m2 < 1e-4f && m3 < 1e-4f, "block size independence (model %d): %g %g %g", model, m1, m2, m3);
    }
}

// Automating comp mix / clip mix / clip drive / transient output in steps must not produce sample jumps (zipper).
static void testAutomationSmoothing()
{
    auto maxStep = [] (int which)
    {
        Params p; p[cpEnable] = 1; p[cpThresh] = -40; p[cpRatio] = 20; p[ckEnable] = 1; p[trEnable] = 1;
        std::unique_ptr<Engine> e (make (p));
        auto L = sine (100, 0.5, 48000), R = L;
        float prev = 0, mx = 0;
        for (int pos = 0, blk = 0; pos < (int) L.size(); pos += 64, ++blk)
        {
            const bool hi = (blk / 40) % 2 == 1;
            if (which == 0) p[cpMix] = hi ? 0.f : 100.f;
            if (which == 1) { p[ckDrive] = hi ? 24.f : 0.f; p[ckMix] = hi ? 100.f : 0.f; }
            if (which == 2) p[trOut] = hi ? 12.f : -12.f;
            e->setParams (p.v);
            e->process (L.data() + pos, R.data() + pos, 64, nullptr, nullptr);
            for (int i = pos; i < pos + 64; ++i) { if (pos > 4800) mx = std::max (mx, std::fabs (L[(size_t) i] - prev)); prev = L[(size_t) i]; }
        }
        return mx;
    };
    for (int w = 0; w < 3; ++w)
    {
        const float st = maxStep (w);
        CHECK (st < 0.05f, "automation %d produces a %.3f sample jump (zipper)", w, st);
    }
}

static void testFuzz()
{
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (0.f, 1.f);
    for (int round = 0; round < 40; ++round)
    {
        Params p;
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& d = kParamDefs[i];
            float v = d.mn + u (rng) * (d.mx - d.mn);
            if (d.kind == K_BOOL) v = u (rng) > 0.5f ? 1.f : 0.f;
            if (d.kind == K_CHOICE || d.kind == K_INT) v = std::floor (v + 0.5f);
            p[i] = v;
        }
        p[bypass] = 0; p[cpScListen] = 0;
        std::unique_ptr<Engine> e (make (p));
        std::vector<float> L (9600), R (9600);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = (u (rng) * 2.f - 1.f) * 0.8f; R[i] = (u (rng) * 2.f - 1.f) * 0.8f; }
        auto sc = L; for (auto& v : sc) v *= 0.8f;
        run (*e, p, L, R, 64 + round * 7, &sc, &sc);
        bool ok = true; for (size_t i = 0; i < L.size(); ++i) if (! std::isfinite (L[i]) || ! std::isfinite (R[i]) || std::fabs (L[i]) > 500.f || std::fabs (R[i]) > 500.f) ok = false;
        CHECK (ok, "fuzz round %d produced non-finite or runaway output", round);
    }
}

int main()
{
    testParams(); testStaticCurve(); testTiming(); testLookaheadLatency(); testStyles(); testExternalSidechain();
    testMultiband(); testTransient(); testClipper(); testModels(); testGlobal(); testBlockSizeIndependence(); testAutomationSmoothing(); testFuzz();
    std::printf ("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
