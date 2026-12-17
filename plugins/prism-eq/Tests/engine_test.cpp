// JUCE-free tests for the Prism EQ engine.
#include "DSP/EqEngine.h"
#include "DSP/SmartEq.h"
#include "DSP/Registry.h"
#include "DSP/Wave2.h"
#include "DSP/MaskingMap.h"
#include <cstdio>
#include <random>
#include <functional>

using namespace prism;
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); ++fails; } } while (0)
#define NEAR(a, b, tol, msg) do { double _a = (a), _b = (b); if (std::fabs (_a - _b) > (tol)) { std::printf ("FAIL: %s  got %.4f want %.4f (tol %.3f) (%s:%d)\n", msg, _a, _b, (double) (tol), __FILE__, __LINE__); ++fails; } } while (0)

static EngineParams base()
{
    EngineParams p;
    for (auto& b : p.bands) { b = BandParams(); }
    return p;
}

// measure steady-state gain (dB) of the engine at a sine frequency
static double measure (EqEngine& e, double fs, double f, int blocks = 40, int bs = 512, double* outPhaseDelay = nullptr)
{
    std::vector<float> l (bs), r (bs);
    double ph = 0.0, inE = 0.0, outE = 0.0;
    const int total = blocks * bs;
    int cnt = 0;
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < bs; ++i) { l[(size_t) i] = r[(size_t) i] = (float) (0.5 * std::sin (ph)); ph += 2.0 * kPi * f / fs; }
        std::vector<float> il = l;
        e.process (l.data(), r.data(), bs, nullptr, nullptr);
        if (b >= blocks / 2) { for (int i = 0; i < bs; ++i) { inE += il[(size_t) i] * il[(size_t) i]; outE += l[(size_t) i] * l[(size_t) i]; } ++cnt; }
    }
    (void) total; (void) cnt; (void) outPhaseDelay;
    return 10.0 * std::log10 (outE / inE);
}

static void testBellZeroLatency()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512);
    auto p = base();
    p.bands[0].on = true; p.bands[0].type = BandType::Bell; p.bands[0].freq = 1000; p.bands[0].gainDb = 9; p.bands[0].q = 1.0;
    e.setParams (p);
    CHECK (e.getLatency() == 0, "zero latency mode has no latency");
    NEAR (measure (e, fs, 1000.0), 9.0, 0.15, "bell +9 dB centre");
    NEAR (measure (e, fs, 100.0), 0.0, 0.15, "bell far below ~0 dB");
    NEAR (measure (e, fs, 10000.0), 0.0, 0.5, "bell far above ~0 dB");
}


static void testCutsAndShelves()
{
    const double fs = 48000.0;
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::LowCut; p.bands[0].freq = 200; p.bands[0].slope = 3; p.bands[0].q = 0.7071f;
        e.setParams (p);
        NEAR (measure (e, fs, 200.0), -3.0, 0.4, "low cut corner -3 dB");
        NEAR (measure (e, fs, 100.0), -24.0 + 0.0, 1.8, "low cut 24 dB/oct one octave below (~-24..-25)");
        NEAR (measure (e, fs, 4000.0), 0.0, 0.1, "low cut passes highs");
    }
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::HighCut; p.bands[0].freq = 4000; p.bands[0].slope = 5; // 48 dB/oct
        e.setParams (p);
        NEAR (measure (e, fs, 8000.0), -48.0, 7.0, "high cut 48 dB/oct one octave above");
        NEAR (measure (e, fs, 500.0), 0.0, 0.1, "high cut passes lows");
    }
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::LowShelf; p.bands[0].freq = 200; p.bands[0].gainDb = 8; p.bands[0].q = 0.7071f;
        p.bands[1].on = true; p.bands[1].type = BandType::HighShelf; p.bands[1].freq = 5000; p.bands[1].gainDb = -6; p.bands[1].q = 0.7071f;
        e.setParams (p);
        NEAR (measure (e, fs, 30.0), 8.0, 0.4, "low shelf plateau");
        NEAR (measure (e, fs, 15000.0), -6.0, 0.6, "high shelf plateau");
        NEAR (measure (e, fs, 1000.0), 0.0, 0.5, "shelves flat in the middle");
    }
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::Notch; p.bands[0].freq = 1000; p.bands[0].q = 8;
        e.setParams (p);
        CHECK (measure (e, fs, 1000.0) < -30.0, "notch is deep");
        NEAR (measure (e, fs, 2000.0), 0.0, 0.3, "notch narrow");
    }
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::BandPass; p.bands[0].freq = 1000; p.bands[0].q = 4; p.bands[0].slope = 1;
        e.setParams (p);
        NEAR (measure (e, fs, 1000.0), 0.0, 0.2, "band pass centre 0 dB");
        CHECK (measure (e, fs, 100.0) < -20.0, "band pass rejects");
    }
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::TiltShelf; p.bands[0].freq = 1000; p.bands[0].gainDb = 6;
        e.setParams (p);
        NEAR (measure (e, fs, 1000.0), 0.0, 0.3, "tilt pivot");
        CHECK (measure (e, fs, 60.0) < -2.0 && measure (e, fs, 15000.0) > 2.0, "tilt direction (+ = brighter)");
    }
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::FlatTilt; p.bands[0].freq = 1000; p.bands[0].gainDb = 8;
        e.setParams (p);
        const double lo = measure (e, fs, 250.0), hi = measure (e, fs, 4000.0), mid = measure (e, fs, 1000.0);
        NEAR (hi - lo, 8.0, 1.0, "flat tilt spans gain over 4 octaves");
        NEAR (mid, (hi + lo) * 0.5, 0.5, "flat tilt is linear in log frequency");
    }
    {
        EqEngine e; e.prepare (fs, 512); auto p = base();
        p.bands[0].on = true; p.bands[0].type = BandType::AllPass; p.bands[0].freq = 1000; p.bands[0].q = 1;
        e.setParams (p);
        NEAR (measure (e, fs, 500.0), 0.0, 0.05, "all-pass is flat");
        NEAR (measure (e, fs, 3000.0), 0.0, 0.05, "all-pass is flat (2)");
    }
}

static void testGainScaleAndOutput()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512); auto p = base();
    p.bands[0].on = true; p.bands[0].freq = 1000; p.bands[0].gainDb = 10; p.scale = 0.5f; p.outDb = -3.f;
    e.setParams (p);
    NEAR (measure (e, fs, 1000.0, 80), 5.0 - 3.0, 0.2, "gain scale 50% + output -3 dB");
    p.autoGain = true; p.scale = 1.f; p.outDb = 0.f; e.setParams (p);
    const double g = measure (e, fs, 1000.0, 200);
    CHECK (g < 10.0 && g > 3.0, "auto gain pulls a boost down");
}

static void testNaturalPhaseHF()
{
    // At 44.1k a bell at 16k is badly cramped in the plain IIR path; natural phase (2x) should be closer to analog.
    const double fs = 44100.0;
    BandParams b; b.on = true; b.freq = 16000; b.gainDb = 12; b.q = 1.5;
    const SectionList L = designBand (b, 12);
    const double analog = listMagDb (L, 18000.0, fs, true);
    EqEngine z; z.prepare (fs, 512); auto p = base(); p.bands[0] = b; z.setParams (p);
    EqEngine n; n.prepare (fs, 512); p.phase = PhaseNatural; n.setParams (p);
    CHECK (n.getLatency() == HalfbandOs::latency, "natural phase latency");
    const double mz = measure (z, fs, 18000.0, 60), mn = measure (n, fs, 18000.0, 60);
    CHECK (std::fabs (mn - analog) < std::fabs (mz - analog), "natural phase tracks the analog bell better than plain IIR");
    NEAR (mn, analog, 1.5, "natural phase within 1.5 dB of analog at 18k");
    NEAR (measure (n, fs, 1000.0, 40), 0.0, 0.2, "natural phase passband flat");
}

static void testPlacementMS()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512); auto p = base();
    p.bands[0].on = true; p.bands[0].freq = 1000; p.bands[0].gainDb = 12; p.bands[0].place = Place::Side;
    e.setParams (p);
    // mono signal (L=R) has no side energy -> unaffected; L=-R is pure side -> boosted
    std::vector<float> l (512), r (512);
    double ph = 0, inE = 0, outE = 0;
    for (int b = 0; b < 40; ++b)
    {
        for (int i = 0; i < 512; ++i) { l[(size_t) i] = (float) (0.4 * std::sin (ph)); r[(size_t) i] = -l[(size_t) i]; ph += 2 * kPi * 1000.0 / fs; }
        e.process (l.data(), r.data(), 512, nullptr, nullptr);
        if (b > 20) for (int i = 0; i < 512; ++i) { inE += 0.16 * 0.5; outE += l[(size_t) i] * l[(size_t) i]; }
    }
    NEAR (10.0 * std::log10 (outE / inE), 12.0, 0.5, "side band boosts side-only signal");
    NEAR (measure (e, fs, 1000.0), 0.0, 0.1, "side band leaves mono untouched");
    p.bands[0].place = Place::Left; e.setParams (p);
    std::fill (l.begin(), l.end(), 0.f);
    double eL = 0, eR = 0; ph = 0;
    for (int b = 0; b < 40; ++b)
    {
        for (int i = 0; i < 512; ++i) { l[(size_t) i] = r[(size_t) i] = (float) (0.4 * std::sin (ph)); ph += 2 * kPi * 1000.0 / fs; }
        e.process (l.data(), r.data(), 512, nullptr, nullptr);
        if (b > 20) for (int i = 0; i < 512; ++i) { eL += l[(size_t) i] * l[(size_t) i]; eR += r[(size_t) i] * r[(size_t) i]; }
    }
    NEAR (10.0 * std::log10 (eL / eR), 12.0, 0.5, "left-only band");
}

static void testDynamic()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512); auto p = base();
    auto& b = p.bands[0];
    b.on = true; b.freq = 2000; b.q = 2; b.gainDb = 0; b.dyn = DynKind::Dynamic; b.thr = -30; b.range = -9; b.atk = 5; b.rel = 50;
    e.setParams (p);
    // quiet -> no change; loud -> ~ -9 dB at centre
    auto sine = [&] (double amp, int blocks)
    {
        std::vector<float> l (512), r (512); double ph = 0, ie = 0, oe = 0;
        for (int k = 0; k < blocks; ++k)
        {
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = r[(size_t) i] = (float) (amp * std::sin (ph)); ph += 2 * kPi * 2000.0 / fs; }
            auto il = l; e.process (l.data(), r.data(), 512, nullptr, nullptr);
            if (k > blocks - 6) for (int i = 0; i < 512; ++i) { ie += il[(size_t) i] * il[(size_t) i]; oe += l[(size_t) i] * l[(size_t) i]; }
        }
        return 10.0 * std::log10 (oe / ie);
    };
    NEAR (sine (0.003, 60), 0.0, 0.3, "dynamic band idle when signal below threshold");
    NEAR (sine (0.5, 80), -9.0, 1.0, "dynamic band compresses to range when above threshold");
    NEAR (sine (0.003, 80), 0.0, 0.5, "dynamic band recovers");
    // below-threshold mode
    p.bands[0].below = true; p.bands[0].range = 6; e.setParams (p);
    CHECK (sine (0.003, 100) > 4.5, "below mode boosts quiet material");
    NEAR (sine (0.5, 80), 0.0, 0.7, "below mode idle on loud material");
    // external sidechain
    EqEngine e2; e2.prepare (fs, 512); p.bands[0].below = false; p.bands[0].range = -12; p.bands[0].extSc = true; e2.setParams (p);
    std::vector<float> l (512), r (512), sl (512), sr (512);
    double ph = 0, ie = 0, oe = 0;
    for (int k = 0; k < 60; ++k)
    {
        for (int i = 0; i < 512; ++i) { l[(size_t) i] = r[(size_t) i] = (float) (0.003 * std::sin (ph)); sl[(size_t) i] = sr[(size_t) i] = (float) (0.5 * std::sin (ph * 0.7)); ph += 2 * kPi * 2000.0 / fs; }
        auto il = l; e2.process (l.data(), r.data(), 512, sl.data(), sr.data());
        if (k > 54) for (int i = 0; i < 512; ++i) { ie += il[(size_t) i] * il[(size_t) i]; oe += l[(size_t) i] * l[(size_t) i]; }
    }
    CHECK (10.0 * std::log10 (oe / ie) < -6.0, "external sidechain triggers the dynamic band");
}

static void testLinearPhase()
{
    const double fs = 48000.0;
    for (int mode : { (int) PhaseLinLow, (int) PhaseLinMed })
    {
        EqEngine e; e.prepare (fs, 512); e.setSynchronousKernels (true);
        auto p = base(); p.phase = mode;
        p.bands[0].on = true; p.bands[0].type = BandType::Bell; p.bands[0].freq = 2000; p.bands[0].gainDb = 10; p.bands[0].q = 1.2;
        p.bands[1].on = true; p.bands[1].type = BandType::LowCut; p.bands[1].freq = 80; p.bands[1].slope = 3;
        e.setParams (p);
        const int lat = e.getLatency();
        CHECK (lat == MsConvolver::latency (linearTaps (mode)), "linear latency formula");
        // impulse: symmetric around latency
        std::vector<float> l (1024, 0.f), r (1024, 0.f);
        const int total = lat + 4096;
        std::vector<float> outL;
        l[0] = r[0] = 1.f;
        for (int pos = 0; pos < total; pos += 512)
        {
            e.process (l.data(), r.data(), 512, nullptr, nullptr);
            outL.insert (outL.end(), l.begin(), l.begin() + 512);
            std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f);
        }
        int peak = 0; for (size_t i = 0; i < outL.size(); ++i) if (std::fabs (outL[i]) > std::fabs (outL[(size_t) peak])) peak = (int) i;
        CHECK (std::abs (peak - lat) <= 1, "linear impulse peaks at reported latency");
        double asym = 0, en = 0;
        for (int k = 1; k < lat - 4; ++k) { asym += std::fabs (outL[(size_t) (lat + k)] - outL[(size_t) (lat - k)]); en += std::fabs (outL[(size_t) (lat + k)]); }
        CHECK (asym < 0.02 * en + 1e-6, "linear-phase impulse response is symmetric");
        // magnitude at 2 kHz and 1 kHz with sine
        EqEngine e2; e2.prepare (fs, 512); e2.setSynchronousKernels (true); e2.setParams (p);
        NEAR (measure (e2, fs, 2000.0, 80), 10.0, 0.6, "linear bell gain");
        NEAR (measure (e2, fs, 8000.0, 60), listMagDb (designBand (p.bands[0], 10.0), 8000.0, fs, true), 0.3, "linear bell matches the analog prototype above the peak");
    }
}

static void testLinearBrickwall()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512); e.setSynchronousKernels (true);
    auto p = base(); p.phase = PhaseLinHigh;
    p.bands[0].on = true; p.bands[0].type = BandType::HighCut; p.bands[0].freq = 5000; p.bands[0].slope = kNumSlopes - 1;
    e.setParams (p);
    CHECK (measure (e, fs, 6500.0, 100) < -40.0, "brickwall rejects just above the corner");
    NEAR (measure (e, fs, 3500.0, 100), 0.0, 0.3, "brickwall passes just below");
}

static void testNoNaNsAndBypass()
{
    const double fs = 44100.0;
    std::mt19937 rng (1);
    std::uniform_real_distribution<float> d (-1.f, 1.f);
    for (int mode = 0; mode < 6; ++mode)
    {
        EqEngine e; e.prepare (fs, 512); e.setSynchronousKernels (true);
        auto p = base(); p.phase = mode;
        for (int i = 0; i < kBands; ++i)
        {
            auto& b = p.bands[i]; b.on = true; b.type = (BandType) (i % kNumTypes); b.freq = 30.f * std::pow (1.35f, (float) i); b.gainDb = (i % 2 ? 12.f : -12.f); b.q = 0.3f + i * 0.4f; b.slope = i % kNumSlopes;
            b.place = (Place) (i % 5);
            if (i % 4 == 0) { b.dyn = DynKind::Dynamic; b.range = -10; }
            if (i % 7 == 0) { b.dyn = DynKind::Spectral; b.range = -8; b.thr = -40; }
        }
        p.spacer.on = (mode == 1);
        e.setParams (p);
        std::vector<float> l (512), r (512), sl (512), sr (512);
        bool ok = true;
        for (int k = 0; k < 120; ++k)
        {
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = d (rng) * 0.5f; r[(size_t) i] = d (rng) * 0.5f; sl[(size_t) i] = d (rng) * 0.3f; sr[(size_t) i] = d (rng) * 0.3f; }
            e.process (l.data(), r.data(), 512, sl.data(), sr.data());
            for (int i = 0; i < 512; ++i) if (! std::isfinite (l[(size_t) i]) || ! std::isfinite (r[(size_t) i]) || std::fabs (l[(size_t) i]) > 200.f) ok = false;
        }
        CHECK (ok, "no NaN / explosion with every band type, slope, placement and dynamics");
    }
    // bypass returns the delayed dry signal
    EqEngine e; e.prepare (fs, 512); e.setSynchronousKernels (true);
    auto p = base(); p.phase = PhaseLinLow; p.bands[0].on = true; p.bands[0].gainDb = 12; p.bypass = true; e.setParams (p);
    const int lat = e.getLatency();
    std::vector<float> l (512), r (512), all;
    for (int i = 0; i < 512; ++i) l[(size_t) i] = r[(size_t) i] = d (rng);
    std::vector<float> src;
    for (int k = 0; k < 20; ++k)
    {
        for (int i = 0; i < 512; ++i) { l[(size_t) i] = r[(size_t) i] = d (rng); }
        src.insert (src.end(), l.begin(), l.end());
        e.process (l.data(), r.data(), 512, nullptr, nullptr);
        all.insert (all.end(), l.begin(), l.end());
    }
    double err = 0; int cnt = 0;
    for (size_t i = 5000; i < all.size(); ++i) { err += std::fabs (all[i] - src[i - (size_t) lat]); ++cnt; }
    CHECK (err / cnt < 1e-3, "bypass outputs latency-compensated dry signal");
}

static void testSolo()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512); auto p = base();
    p.bands[2].on = true; p.bands[2].freq = 1000; p.bands[2].q = 4; p.bands[2].gainDb = 6; p.solo = 2;
    e.setParams (p);
    NEAR (measure (e, fs, 1000.0), 0.0, 0.3, "solo passes the band centre");
    CHECK (measure (e, fs, 100.0) < -20.0, "solo rejects far frequencies");
}

static void testSpectralDynamics()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512); auto p = base();
    auto& b = p.bands[0]; b.on = true; b.type = BandType::Bell; b.freq = 3000; b.q = 1.0; b.gainDb = 0; b.dyn = DynKind::Spectral; b.thr = -40; b.range = -12; b.atk = 5; b.rel = 40;
    e.setParams (p);
    CHECK (e.getLatency() == SpectralStage::latency, "spectral stage adds its latency");
    // loud 3k tone gets reduced, loud 200 Hz tone untouched
    std::vector<float> l (512), r (512);
    auto run = [&] (double f, double amp)
    {
        double ph = 0, ie = 0, oe = 0;
        for (int k = 0; k < 120; ++k)
        {
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = r[(size_t) i] = (float) (amp * std::sin (ph)); ph += 2 * kPi * f / fs; }
            auto il = l; e.process (l.data(), r.data(), 512, nullptr, nullptr);
            if (k > 100) for (int i = 0; i < 512; ++i) { ie += il[(size_t) i] * il[(size_t) i]; oe += l[(size_t) i] * l[(size_t) i]; }
        }
        return 10.0 * std::log10 (oe / ie);
    };
    CHECK (run (3000.0, 0.5) < -6.0, "spectral dynamics reduces a loud tone inside the band");
    NEAR (run (200.0, 0.5), 0.0, 0.5, "spectral dynamics leaves other frequencies alone");
    NEAR (run (3000.0, 0.001), 0.0, 0.5, "spectral dynamics idle below threshold");
    // identity when idle: impulse-free check via pass-through of noise
    EqEngine e2; e2.prepare (fs, 512); auto q = base(); q.bands[0] = b; q.bands[0].thr = 0; q.bands[0].range = 0; e2.setParams (q);
    std::mt19937 rng (3); std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    std::vector<float> src, out;
    for (int k = 0; k < 30; ++k)
    {
        for (int i = 0; i < 512; ++i) l[(size_t) i] = r[(size_t) i] = d (rng);
        src.insert (src.end(), l.begin(), l.end());
        e2.process (l.data(), r.data(), 512, nullptr, nullptr);
        out.insert (out.end(), l.begin(), l.end());
    }
    double err = 0;
    for (size_t i = 6000; i < out.size(); ++i) err = std::max (err, (double) std::fabs (out[i] - src[i - SpectralStage::latency]));
    CHECK (err < 2e-3, "spectral stage is transparent when idle (perfect reconstruction)");
}

static void testSpacer()
{
    const double fs = 48000.0;
    EqEngine e; e.prepare (fs, 512); auto p = base();
    p.spacer.on = true; p.spacer.amount = 1.f; p.spacer.depth = 18.f; p.spacer.thr = -50.f; p.spacer.range = 20.f; p.spacer.atk = 5; p.spacer.rel = 60;
    e.setParams (p);
    // main: two tones (500 Hz, 4 kHz). sidechain: 500 Hz only -> only 500 Hz is ducked
    std::vector<float> l (512), r (512), sl (512), sr (512);
    double ph1 = 0, ph2 = 0, e500 = 0, e4k = 0, i500 = 0, i4k = 0;
    // use separate runs to measure bands: simple approach: filter by Goertzel
    auto goertzel = [&] (const std::vector<float>& x, double f)
    {
        double w = 2 * kPi * f / fs, c = 2 * std::cos (w), s1 = 0, s2 = 0;
        for (float v : x) { double s0 = v + c * s1 - s2; s2 = s1; s1 = s0; }
        return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / (x.size() / 2.0);
    };
    std::vector<float> outAll;
    for (int k = 0; k < 150; ++k)
    {
        for (int i = 0; i < 512; ++i)
        {
            l[(size_t) i] = r[(size_t) i] = (float) (0.2 * std::sin (ph1) + 0.2 * std::sin (ph2));
            sl[(size_t) i] = sr[(size_t) i] = (float) (0.5 * std::sin (ph1));
            ph1 += 2 * kPi * 500.0 / fs; ph2 += 2 * kPi * 4000.0 / fs;
        }
        e.process (l.data(), r.data(), 512, sl.data(), sr.data());
        if (k >= 120) outAll.insert (outAll.end(), l.begin(), l.end());
    }
    const double a500 = goertzel (outAll, 500.0), a4k = goertzel (outAll, 4000.0);
    (void) e500; (void) e4k; (void) i500; (void) i4k;
    CHECK (20 * std::log10 (a500 / 0.2) < -6.0, "spacer ducks the band where the sidechain has energy");
    NEAR (20 * std::log10 (a4k / 0.2), 0.0, 1.0, "spacer leaves other bands alone");
    float maxGr = 0; for (int b = 0; b < kSpacerBands; ++b) maxGr = std::max (maxGr, e.getSpacerGr (b));
    CHECK (maxGr > 6.f, "spacer exposes gain reduction for the UI");
    // no sidechain -> transparent
    EqEngine e2; e2.prepare (fs, 512); e2.setParams (p);
    double ie = 0, oe = 0;
    for (int k = 0; k < 60; ++k)
    {
        for (int i = 0; i < 512; ++i) { l[(size_t) i] = r[(size_t) i] = (float) (0.2 * std::sin (ph1)); ph1 += 2 * kPi * 500.0 / fs; }
        auto il = l; e2.process (l.data(), r.data(), 512, nullptr, nullptr);
        if (k > 40) for (int i = 0; i < 512; ++i) { ie += il[(size_t) i] * il[(size_t) i]; oe += l[(size_t) i] * l[(size_t) i]; }
    }
    NEAR (10 * std::log10 (oe / ie), 0.0, 0.2, "spacer without sidechain input is transparent");
}

static void testSmart()
{
    float meas[kLearnBands];
    // a "full mix" that is 8 dB too dull above 4k and has a +9 dB resonance around 300 Hz
    for (int b = 0; b < kLearnBands; ++b)
    {
        const double f = learnCenter (b);
        double v = targetDb (0, 0, f) + 5.0;
        if (f > 4000.0) v -= 8.0 * std::min (1.0, std::log2 (f / 4000.0) / 1.5);
        v += 9.0 * std::exp (-std::pow (std::log2 (f / 300.0) / 0.35, 2.0));
        meas[b] = (float) v;
    }
    SmartSettings st; st.profile = 0; st.genre = 0; st.amount = 1.f;
    double corr[kLearnBands];
    smartCorrection (meas, st, corr);
    CHECK (curveAt (corr, 10000.0) > 3.0, "smart curve boosts the dull highs");
    CHECK (curveAt (corr, 300.0) < -3.0, "smart curve cuts the resonance");
    CHECK (std::fabs (curveAt (corr, 1000.0)) < 2.5, "smart curve leaves the reference region mostly alone");
    st.amount = 0.f; smartCorrection (meas, st, corr);
    NEAR (curveAt (corr, 300.0), 0.0, 1e-9, "curve amount 0 = no correction");
    st.amount = 1.f; smartCorrection (meas, st, corr);
    // suggestions
    auto sug = suggestBands (corr, 6);
    bool foundCut = false, foundBoost = false;
    for (auto& b : sug) { if (b.type == BandType::Bell && b.gainDb < -2 && std::fabs (std::log2 (b.freq / 300.0)) < 0.6) foundCut = true; if (b.type == BandType::Bell && b.gainDb > 2 && b.freq > 4000) foundBoost = true; }
    CHECK (foundCut, "suggestions include a cut near the resonance");
    CHECK (foundBoost, "suggestions include a boost in the highs");
    // bank fit
    float g[kSmartBands];
    fitBank ([] (int i) { return smartCenter (i); }, kSmartBands, kSmartQ, [&] (double f) { return curveAt (corr, f); }, g, 12.0);
    double worst = 0, sum = 0; int n = 0;
    for (double f = 40; f < 16000; f *= 1.07)
    {
        double db = 0;
        for (int j = 0; j < kSmartBands; ++j) { BandParams b = curveSlot (j); db += listMagDb (designBand (b, g[j]), f, 48000.0, true); }
        const double e = std::fabs (db - curveAt (corr, f)); worst = std::max (worst, e); sum += e; ++n;
    }
    CHECK (sum / n < 1.0, "smart bank fit mean error < 1 dB");
    CHECK (worst < 3.0, "smart bank fit worst-case error < 3 dB");
    // match
    float src[kLearnBands], ref[kLearnBands];
    for (int b = 0; b < kLearnBands; ++b) { src[b] = (float) targetDb (0, 0, learnCenter (b)); ref[b] = src[b] + (learnCenter (b) > 3000 ? 6.f : 0.f); }
    double mc[kLearnBands]; matchCurve (src, ref, 1.f, 0.2f, mc);
    CHECK (curveAt (mc, 12000.0) - curveAt (mc, 500.0) > 3.5, "match curve lifts the highs of the source toward the reference");
    // group unmasking
    float other[kLearnBands];
    for (int b = 0; b < kLearnBands; ++b) other[b] = (float) targetDb (0, 0, learnCenter (b)) + (std::fabs (std::log2 (learnCenter (b) / 2000.0)) < 0.5 ? 12.f : 0.f);
    SmartSettings sg; sg.group = true; sg.unmask = 1.f;
    double c1[kLearnBands], c2[kLearnBands];
    for (int b = 0; b < kLearnBands; ++b) meas[b] = (float) targetDb (0, 0, learnCenter (b));
    smartCorrection (meas, sg, c1);
    smartCorrection (meas, sg, c2, { other });
    CHECK (curveAt (c2, 2000.0) < curveAt (c1, 2000.0) - 1.5, "group mode ducks where a higher-priority instance is strong");
}

static void testAnalyzerLearn()
{
    const double fs = 48000.0;
    AnalyzerCore a; a.prepare (fs);
    a.startLearn();
    std::vector<float> x (4096);
    double ph = 0;
    for (int k = 0; k < 40; ++k)
    {
        for (auto& v : x) { v = (float) (0.3 * std::sin (ph)); ph += 2 * kPi * 1000.0 / fs; }
        a.push (AnalyzerCore::Pre, x.data(), nullptr, 4096);
        a.push (AnalyzerCore::Post, x.data(), nullptr, 4096);
        a.update (4096, 0.05f);
    }
    float db[kLearnBands];
    CHECK (a.getLearned (db), "learn collected frames");
    int pk = 0; for (int b = 0; b < kLearnBands; ++b) if (db[b] > db[pk]) pk = b;
    CHECK (std::fabs (std::log2 (learnCenter (pk) / 1000.0)) < 0.2, "learned spectrum peaks at 1 kHz");
    // analyzer bin level of a 0.3-amplitude sine ~ -10.5 dBFS
    const int N = a.getFftSize(); const int bin = (int) std::round (1000.0 * N / fs);
    float best = -200; for (int k = bin - 2; k <= bin + 2; ++k) best = std::max (best, a.getSpec (AnalyzerCore::Post, k));
    NEAR (best, 20 * std::log10 (0.3), 1.6, "analyzer level calibration");
    Registry& r = Registry::get(); auto p = r.add ("Test"); CHECK (r.snapshot().size() == 1, "registry add"); r.remove (p); CHECK (r.snapshot().empty(), "registry remove");
}


// ---------------------------------------------------------------- wave 2
static double goertzelDb (const std::vector<float>& x, double fs, double f)
{
    double re = 0, im = 0; const size_t n = x.size();
    for (size_t i = 0; i < n; ++i) { const double w = 2 * kPi * f * (double) i / fs, v = x[i] * (0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) n)); re += v * std::cos (w); im -= v * std::sin (w); }
    return 20.0 * std::log10 (std::max (1e-12, 4.0 * std::sqrt (re * re + im * im) / (double) n));
}
static std::vector<float> runEngine (EqEngine& e, std::vector<float> x, int bs = 256)
{
    std::vector<float> r (x.size());
    for (size_t i = 0; i < x.size(); i += (size_t) bs)
    {
        const int n = (int) std::min<size_t> ((size_t) bs, x.size() - i);
        std::vector<float> l (x.begin() + (long) i, x.begin() + (long) i + n), rr = l;
        e.process (l.data(), rr.data(), n, nullptr, nullptr);
        std::copy (l.begin(), l.end(), r.begin() + (long) i);
    }
    return r;
}
static std::vector<float> sine (double fs, double f, double amp, int n)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2 * kPi * f * i / fs));
    return v;
}
static double rmsDb (const std::vector<float>& x, size_t a, size_t b)
{
    double e = 0; for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i];
    return 10.0 * std::log10 (std::max (1e-20, e / (double) (b - a)));
}

static void testWave2Params()
{
    float v[W2Count];
    for (int i = 0; i < W2Count; ++i) v[i] = w2Def (i).def;
    Wave2Params p; fillWave2 (v, p);
    Wave2Params d;
    CHECK (! p.airOn && ! p.tsOn && ! p.ptOn && p.chStyle == 0, "wave 2 defaults are all off");
    NEAR (p.airFreq, d.airFreq, 1e-3, "default air frequency matches"); NEAR (p.pb[2].mult, 3.0, 1e-4, "pitch band 3 defaults to the 3rd harmonic");
    // an engine with default wave 2 params is bit-transparent
    EqEngine e; e.prepare (48000.0, 256);
    auto in = sine (48000.0, 1234.0, 0.5, 4096);
    auto out = runEngine (e, in);
    double md = 0; for (size_t i = 512; i < in.size(); ++i) md = std::max (md, (double) std::fabs (in[i] - out[i]));
    CHECK (md < 1e-6, "wave 2 off leaves the signal untouched");
}

static void testAirBand()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        EqEngine e; e.prepare (fs, 256);
        auto p = base(); p.w2.airOn = true; p.w2.airFreq = 12000.f; p.w2.airGain = 6.f;
        e.setParams (p);
        auto a = runEngine (e, sine (fs, 16000.0, 0.3, 16384)), lo = runEngine (e, sine (fs, 200.0, 0.3, 16384));
        const double exp16 = airResponseDb (fs, 12000.0, 6.0, 16000.0);
        NEAR (goertzelDb (a, fs, 16000.0) - goertzelDb (sine (fs, 16000.0, 0.3, 16384), fs, 16000.0), exp16, 0.4, "air shelf matches its designed response at 16 kHz");
        CHECK (exp16 > 3.0, "air shelf lifts the top");
        NEAR (goertzelDb (lo, fs, 200.0) - goertzelDb (sine (fs, 200.0, 0.3, 16384), fs, 200.0), 0.0, 0.1, "air band leaves the lows alone");
    }
    // colour adds harmonics: a 15 kHz tone at 96 kHz gets a 45 kHz harmonic
    const double fs = 96000.0;
    auto mk = [&] (float colour)
    {
        EqEngine e; e.prepare (fs, 256);
        auto p = base(); p.w2.airOn = true; p.w2.airFreq = 8000.f; p.w2.airGain = 0.f; p.w2.airColour = colour;
        e.setParams (p);
        return goertzelDb (runEngine (e, sine (fs, 15000.0, 0.8, 32768)), fs, 45000.0);
    };
    CHECK (mk (1.f) > mk (0.f) + 20.0, "air colour generates harmonics");
}

static void testCharacterCurves()
{
    const double fs = 48000.0;
    for (int st = 1; st < kCharStyles; ++st)
    {
        EqEngine e; e.prepare (fs, 256);
        auto p = base(); p.w2.chStyle = st; p.w2.chAmount = 1.f; e.setParams (p);
        for (double f : { 60.0, 400.0, 3000.0, 12000.0 })
        {
            auto in = sine (fs, f, 0.3, 16384);
            const double got = goertzelDb (runEngine (e, in), fs, f) - goertzelDb (in, fs, f);
            NEAR (got, characterResponseDb (st, 1.0, f, fs), 0.25, "character curve matches its designed response");
        }
    }
    // amount scales the curve; zero amount is flat
    NEAR (characterResponseDb (2, 0.0, 3200.0, fs), 0.0, 1e-6, "amount 0 is flat");
    CHECK (characterResponseDb (2, 1.5, 12000.0, fs) > characterResponseDb (2, 0.5, 12000.0, fs) + 1.0, "amount scales the curve");
    // Pultec trick: boost at 60 Hz, dip above it, lift in the highs
    CHECK (characterResponseDb (1, 1.0, 60.0, fs) > 1.0 && characterResponseDb (1, 1.0, 250.0, fs) < characterResponseDb (1, 1.0, 60.0, fs) - 3.0
           && characterResponseDb (1, 1.0, 8000.0, fs) > 2.0, "Pultec curve has the low boost/cut trick and an HF lift");
    CHECK (std::string (charStyleName (3)) == "API 550", "style names");
}

static void testSplitEq()
{
    const double fs = 48000.0;
    // everything at 0 dB: perfect reconstruction
    {
        EqEngine e; e.prepare (fs, 256);
        auto p = base(); p.w2.tsOn = true; e.setParams (p);
        std::mt19937 rng (3); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
        std::vector<float> in (20000); for (auto& v : in) v = u (rng);
        auto out = runEngine (e, in);
        double md = 0; for (size_t i = 512; i < in.size(); ++i) md = std::max (md, (double) std::fabs (in[i] - out[i]));
        CHECK (md < 1e-5, "split EQ at 0 dB reconstructs the input");
    }
    // tonal EQ moves the steady tone, transient EQ does not
    auto steady = [&] (bool transient, float db)
    {
        EqEngine e; e.prepare (fs, 256);
        auto p = base(); p.w2.tsOn = true; p.w2.tsMidF = 1000.f;
        (transient ? p.w2.tsT : p.w2.tsN)[1] = db; e.setParams (p);
        auto in = sine (fs, 1000.0, 0.3, 48000);
        auto out = runEngine (e, in);
        return rmsDb (out, 24000, 48000) - rmsDb (in, 24000, 48000);
    };
    NEAR (steady (false, -6.f), -6.0, 1.0, "tonal EQ acts on a steady tone");
    CHECK (std::fabs (steady (true, 9.f)) < 0.8, "transient EQ leaves a steady tone alone");
    // transient EQ lifts the onset of a note, not its sustain
    auto burst = [&] (float db, double& onset, double& sustain)
    {
        EqEngine e; e.prepare (fs, 256);
        auto p = base(); p.w2.tsOn = true; p.w2.tsMidF = 1000.f; p.w2.tsT[1] = db; e.setParams (p);
        std::vector<float> in (48000, 0.f);
        for (size_t i = 12000; i < in.size(); ++i) in[i] = (float) (0.4 * std::sin (2 * kPi * 1000.0 * (double) i / fs));
        auto out = runEngine (e, in);
        onset = rmsDb (out, 12000, 12000 + 240) - rmsDb (in, 12000, 12000 + 240);
        sustain = rmsDb (out, 40000, 48000) - rmsDb (in, 40000, 48000);
    };
    double on0, su0, on9, su9; burst (0.f, on0, su0); burst (9.f, on9, su9);
    CHECK (on9 > on0 + 2.5, "transient EQ lifts the note onset");
    CHECK (std::fabs (su9 - su0) < 0.7, "transient EQ leaves the sustain alone");
}

static void testPitchTracking()
{
    const double fs = 48000.0;
    Wave2Stage t; t.prepare (fs);
    for (double f0 : { 82.0, 110.0, 220.0, 330.0, 440.0, 660.0 })
    {
        std::vector<float> x (24000);
        for (size_t i = 0; i < x.size(); ++i) { double v = 0; for (int h = 1; h <= 4; ++h) v += std::sin (2 * kPi * f0 * h * (double) i / fs) / h; x[i] = (float) (0.3 * v); }
        const double got = t.detectPitch (x.data(), (int) x.size(), 60.0, 1000.0);
        CHECK (std::fabs (got / f0 - 1.0) < 0.012, "YIN tracks the fundamental");
    }
    std::mt19937 rng (5); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
    std::vector<float> noise (24000); for (auto& v : noise) v = u (rng);
    CHECK (t.detectPitch (noise.data(), (int) noise.size(), 60.0, 1000.0) == 0.0, "noise has no pitch");
    // a pitch band follows the note: +9 dB at 1x lifts the fundamental, +9 dB at 2x lifts the octave
    auto lift = [&] (double f0, int band, double mult, double& fund, double& oct)
    {
        EqEngine e; e.prepare (fs, 256);
        auto p = base(); p.w2.ptOn = true; p.w2.ptSpeed = 20.f;
        p.w2.pb[band].mult = (float) mult; p.w2.pb[band].gain = 9.f; p.w2.pb[band].q = 5.f; e.setParams (p);
        std::vector<float> in (96000);
        for (size_t i = 0; i < in.size(); ++i) { double v = 0; for (int h = 1; h <= 3; ++h) v += std::sin (2 * kPi * f0 * h * (double) i / fs) / h; in[i] = (float) (0.25 * v); }
        auto out = runEngine (e, in);
        std::vector<float> a (in.begin() + 48000, in.end()), b (out.begin() + 48000, out.end());
        fund = goertzelDb (b, fs, f0) - goertzelDb (a, fs, f0); oct = goertzelDb (b, fs, 2 * f0) - goertzelDb (a, fs, 2 * f0);
    };
    double fu, oc;
    lift (220.0, 0, 1.0, fu, oc); CHECK (fu > 6.0 && oc < 3.0, "pitch band at 1x lifts the fundamental only");
    lift (220.0, 1, 2.0, fu, oc); CHECK (oc > 6.0 && fu < 3.0, "pitch band at 2x lifts the octave only");
    lift (330.0, 0, 1.0, fu, oc); CHECK (fu > 6.0, "pitch band follows a different note");
    // pitch bands off when there is no signal: silence stays silent
    EqEngine e; e.prepare (fs, 256);
    auto p = base(); p.w2.ptOn = true; p.w2.pb[0].gain = 12.f; e.setParams (p);
    auto z = runEngine (e, std::vector<float> (8192, 0.f));
    double mx = 0; for (float v : z) mx = std::max (mx, (double) std::fabs (v));
    CHECK (mx == 0.0, "silence in, silence out");
    CHECK (e.getPitchHz() == 0.f, "no pitch reported for silence");
}

static void testMaskingMap()
{
    float own[kLearnBands], mask[kLearnBands];
    for (int b = 0; b < kLearnBands; ++b) own[b] = -50.f;
    std::vector<MaskOther> none; computeMaskingMap (own, 2, none, mask);
    float mx = 0; for (float v : mask) mx = std::max (mx, v);
    CHECK (mx == 0.f, "no other instances means no masking");
    MaskOther o; for (int b = 0; b < kLearnBands; ++b) o.level[(size_t) b] = -90.f;
    int b2k = 0; for (int b = 0; b < kLearnBands; ++b) if (std::fabs (std::log2 (learnCenter (b) / 2000.0)) < std::fabs (std::log2 (learnCenter (b2k) / 2000.0))) b2k = b;
    o.level[(size_t) b2k] = -20.f; o.priority = 2;
    std::vector<MaskOther> v { o };
    computeMaskingMap (own, 2, v, mask);
    CHECK (mask[b2k] > 0.95f, "a much louder masker fully covers its band");
    CHECK (mask[b2k + 2] > mask[b2k - 2], "masking spreads further upward than downward");
    CHECK (mask[b2k + 17] == 0.f && mask[b2k - 17] == 0.f, "masking does not reach far away bands");
    // a quiet masker does not mask; priority shifts the balance
    v[0].level[(size_t) b2k] = -60.f; computeMaskingMap (own, 2, v, mask);
    CHECK (mask[b2k] < 0.5f, "a quieter masker leaves the band mostly clear");
    float low[kLearnBands]; v[0].priority = 5; computeMaskingMap (own, 2, v, mask); std::copy (mask, mask + kLearnBands, low);
    v[0].priority = 1; computeMaskingMap (own, 2, v, mask);
    CHECK (low[b2k] > mask[b2k], "a higher-priority masker masks more");
    // silent own band is never masked
    float quiet[kLearnBands]; for (auto& q : quiet) q = -120.f;
    v[0].level[(size_t) b2k] = -20.f; computeMaskingMap (quiet, 2, v, mask);
    CHECK (mask[b2k] == 0.f, "nothing to mask where this signal is silent");
    // cuts
    v[0].priority = 2; computeMaskingMap (own, 2, v, mask);
    auto cuts = suggestMaskCuts (mask, 3, 8.0);
    CHECK (! cuts.empty(), "masking map suggests a cut");
    if (! cuts.empty())
    {
        CHECK (cuts[0].gainDb < -4.0 && cuts[0].gainDb >= -8.0, "cut depth follows the masking amount");
        CHECK (std::fabs (std::log2 (cuts[0].freq / 2000.0)) < 0.7, "cut lands on the masked region");
    }
    for (auto& c : cuts) CHECK (c.type == BandType::Bell && c.on, "cuts are bells");
}

static void testWave2Stress()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int phase : { PhaseZero, PhaseNatural, PhaseLinLow })
        {
            EqEngine e; e.prepare (fs, 512);
            auto p = base(); p.phase = phase;
            p.w2.airOn = true; p.w2.airGain = 12.f; p.w2.airColour = 1.f; p.w2.chStyle = 1 + (int) fs % 7; p.w2.chAmount = 1.5f;
            p.w2.tsOn = true; for (int i = 0; i < 3; ++i) { p.w2.tsT[i] = 12.f; p.w2.tsN[i] = -12.f; }
            p.w2.ptOn = true; for (auto& b : p.w2.pb) { b.gain = 12.f; b.q = 30.f; } p.w2.pb[3].mult = 8.f;
            e.setParams (p);
            std::mt19937 rng (11); std::uniform_real_distribution<float> u (-0.9f, 0.9f);
            bool bad = false;
            for (int blk = 0; blk < 60; ++blk)
            {
                std::vector<float> l (512), r (512);
                for (int i = 0; i < 512; ++i) { const double ph = 2 * kPi * 180.0 * (blk * 512 + i) / fs; l[(size_t) i] = (blk % 7 < 4 ? (float) (0.7 * std::sin (ph) + 0.2 * std::sin (3 * ph)) : u (rng)); r[(size_t) i] = l[(size_t) i]; }
                e.process (l.data(), r.data(), 512, nullptr, nullptr);
                for (int i = 0; i < 512; ++i) if (! std::isfinite (l[(size_t) i]) || ! std::isfinite (r[(size_t) i]) || std::fabs (l[(size_t) i]) > 200.f) bad = true;
            }
            CHECK (! bad, "wave 2 stays finite and bounded with everything maxed out");
        }
}

int main()
{
    testWave2Params();
    testAirBand();
    testCharacterCurves();
    testSplitEq();
    testPitchTracking();
    testMaskingMap();
    testWave2Stress();
    testSmart();
    testAnalyzerLearn();
    testBellZeroLatency();
    testCutsAndShelves();
    testGainScaleAndOutput();
    testNaturalPhaseHF();
    testPlacementMS();
    testDynamic();
    testLinearPhase();
    testLinearBrickwall();
    testNoNaNsAndBypass();
    testSolo();
    testSpectralDynamics();
    testSpacer();
    std::printf (fails ? "%d FAILED\n" : "all tests passed\n", fails);
    return fails ? 1 : 0;
}
