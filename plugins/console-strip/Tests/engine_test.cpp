// JUCE-free tests for the Console Strip engine. Exit code 0 = all passed.
#include "ConsoleEngine.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double SR = 48000.0;

static std::vector<float> sine (double hz, float amp, int n, double fs = SR)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = amp * (float) std::sin (2 * cs::kPi * hz * i / fs);
    return v;
}
static float rms (const std::vector<float>& v, int a, int b)
{
    double s = 0; b = std::min (b, (int) v.size());
    for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i];
    return (float) std::sqrt (s / std::max (1, b - a));
}
static bool finite (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x) || std::fabs (x) > 16.f) return false; return true; }

// Run a mono signal through a stereo strip (same signal both sides), return left.
static std::vector<float> run (cs::Strip& s, const cs::Params& p, std::vector<float> in, int block = 256)
{
    std::vector<float> r = in;
    for (size_t i = 0; i < in.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, in.size() - i);
        s.process (in.data() + i, r.data() + i, n, p);
    }
    return in;
}
static float gainAt (const cs::Params& p, double hz)
{
    cs::Strip s; s.prepare (SR);
    auto out = run (s, p, sine (hz, 0.1f, 48000));
    return cs::gainToDb (rms (out, 24000, 48000) / rms (sine (hz, 0.1f, 48000), 24000, 48000));
}

static cs::Params neutral()
{
    cs::Params p; p.eqOn = false; p.pulOn = false; p.compOn = false; p.gateOn = false; p.driveOn = false; return p;
}

static void testNeutralIsTransparent()
{
    cs::Params p; // defaults: EQ on but flat, everything else off
    cs::Strip s; s.prepare (SR);
    auto in = sine (1000, 0.5f, 9600);
    auto out = run (s, p, in);
    float maxErr = 0; for (size_t i = 0; i < in.size(); ++i) maxErr = std::max (maxErr, std::fabs (in[i] - out[i]));
    CHECK (maxErr < 1e-4f, "flat strip should be transparent, err %g", maxErr);
}

static void testBritishEq()
{
    cs::Params p = neutral(); p.eqOn = true;
    p.lmfGain = 12.f; p.lmfFreq = 1000.f; p.lmfQ = 1.f;
    const float atF = gainAt (p, 1000), far = gainAt (p, 100);
    CHECK (std::fabs (atF - 12.f) < 0.5f, "LMF bell +12 at 1 kHz, got %f", atF);
    CHECK (std::fabs (far) < 1.0f, "LMF bell should leave 100 Hz alone, got %f", far);

    cs::Params h = neutral(); h.eqOn = true; h.hpf = 120.f;
    const float below = gainAt (h, 40), above = gainAt (h, 1000);
    CHECK (below < -24.f, "18 dB/oct HPF at 120 Hz should cut 40 Hz hard, got %f", below);
    CHECK (std::fabs (above) < 0.3f, "HPF passband flat, got %f", above);

    cs::Params sh = neutral(); sh.eqOn = true; sh.hfGain = 10.f; sh.hfFreq = 4000.f;
    CHECK (gainAt (sh, 14000) > 8.f, "HF shelf boost");
    CHECK (std::fabs (gainAt (sh, 200)) < 0.5f, "HF shelf leaves lows");

    // Black (proportional Q) is narrower than Brown at high gain
    cs::Params br = neutral(); br.eqOn = true; br.hmfGain = 15.f; br.hmfFreq = 2000.f; br.hmfQ = 0.7f;
    cs::Params bl = br; bl.eqType = 1;
    const float brownSide = gainAt (br, 700), blackSide = gainAt (bl, 700);
    CHECK (blackSide < brownSide - 1.f, "Black should be narrower at +15 dB: brown %f black %f", brownSide, blackSide);
}

static void testPultec()
{
    cs::Params p = neutral(); p.pulOn = true; p.pulLowFreq = 2; p.pulLowBoost = 6.f;
    const float boostOnly30 = gainAt (p, 30), boostOnly200 = gainAt (p, 200);
    CHECK (boostOnly30 > 5.f, "Pultec low boost at 30 Hz: %f", boostOnly30);
    p.pulLowAtten = 5.f;
    const float trick30 = gainAt (p, 30), trick200 = gainAt (p, 200);
    CHECK (trick30 > 1.5f, "boost+atten should keep a low lift: %f", trick30);
    CHECK (trick200 < boostOnly200 - 1.5f && trick200 < 0.5f, "boost+atten should dip above: %f vs %f", trick200, boostOnly200);

    cs::Params h = neutral(); h.pulOn = true; h.pulHighFreq = 4; h.pulHighBoost = 6.f; // 10 kHz
    CHECK (gainAt (h, 10000) > 8.f, "Pultec high boost");
    cs::Params a = neutral(); a.pulOn = true; a.pulAttenSel = 0; a.pulHighAtten = 8.f; // 5 kHz shelf
    CHECK (gainAt (a, 15000) < -8.f, "Pultec high atten");
}

static void testCompressorStatic()
{
    for (int type = 0; type < 3; ++type)
    {
        cs::Params p = neutral(); p.compOn = true; p.compType = type; p.compThr = -20.f; p.compRatio = 4.f;
        p.compAtk = 5.f; p.compRel = 100.f;
        const float g = gainAt (p, 1000); // 0.1 amp sine = -20 dBFS peak, -23 RMS: should be near threshold
        cs::Strip s; s.prepare (SR);
        auto in = sine (1000, 1.0f, 96000); // 0 dBFS peak, 20 dB over
        auto out = run (s, p, in);
        const float red = cs::gainToDb (rms (out, 72000, 96000) / rms (in, 72000, 96000));
        CHECK (red < -9.f && red > -20.f, "type %d: 20 dB over at 4:1 should reduce ~15 dB, got %f", type, red);
        CHECK (g > -3.f, "type %d: at threshold reduction should be small, got %f", type, g);
        CHECK (finite (out), "type %d non-finite", type);
    }
}

static void testCompressorTimes()
{
    cs::Params p = neutral(); p.compOn = true; p.compThr = -30.f; p.compRatio = 10.f; p.compAtk = 1.f; p.compRel = 100.f;
    cs::Strip s; s.prepare (SR);
    std::vector<float> in = sine (500, 0.8f, 96000);
    for (size_t i = 48000; i < in.size(); ++i) in[i] *= 0.01f;   // drop 38 dB
    auto out = run (s, p, in);
    // right after the drop the gain is still reduced; 500 ms later it has recovered
    const float justAfter = rms (out, 48000, 48480) / rms (in, 48000, 48480);
    const float later = rms (out, 72000, 76800) / rms (in, 72000, 76800);
    CHECK (justAfter < later * 0.5f, "release should take time: %f -> %f", justAfter, later);
    CHECK (later > 0.8f, "should recover after 500 ms: %f", later);
}

static void testParallelMix()
{
    cs::Params p = neutral(); p.compOn = true; p.compThr = -40.f; p.compRatio = 20.f; p.compMix = 0.f;
    CHECK (std::fabs (gainAt (p, 1000)) < 0.1f, "mix 0 = dry");
}

static void testGate()
{
    cs::Params p = neutral(); p.gateOn = true; p.gateThr = -40.f; p.gateRange = -60.f; p.gateAtk = 0.5f; p.gateHold = 10.f; p.gateRel = 50.f;
    cs::Strip s; s.prepare (SR);
    auto in = sine (200, 0.5f, 48000);
    for (size_t i = 24000; i < in.size(); ++i) in[i] *= 0.001f;   // -66 dBFS: below threshold
    auto out = run (s, p, in);
    const float loud = rms (out, 12000, 24000) / rms (in, 12000, 24000);
    const float quiet = rms (out, 40000, 48000) / rms (in, 40000, 48000);
    CHECK (loud > 0.95f, "open gate passes: %f", loud);
    CHECK (cs::gainToDb (quiet) < -50.f, "closed gate attenuates by range: %f dB", cs::gainToDb (quiet));

    cs::Params e = p; e.gateMode = 1; e.gateRange = -80.f;
    cs::Strip s2; s2.prepare (SR);
    auto out2 = run (s2, e, in);
    const float q2 = cs::gainToDb (rms (out2, 40000, 48000) / rms (in, 40000, 48000));
    CHECK (q2 < -10.f && q2 > -50.f, "expander 1:2 should reduce ~26 dB, got %f", q2);
}

static void testDrive()
{
    cs::Params p = neutral(); p.driveOn = true; p.drive = 0.8f;
    for (int t = 0; t < 3; ++t)
    {
        p.driveType = t;
        cs::Strip s; s.prepare (SR);
        auto in = sine (1000, 0.7f, 48000);
        auto out = run (s, p, in);
        CHECK (finite (out), "drive %d non-finite", t);
        // harmonic content: correlate against the fundamental and measure the residual
        double c = 0, sn = 0;
        for (int i = 24000; i < 48000; ++i) { c += out[(size_t) i] * std::cos (2 * cs::kPi * 1000 * i / SR); sn += out[(size_t) i] * std::sin (2 * cs::kPi * 1000 * i / SR); }
        const double fundAmp = 2 * std::sqrt (c * c + sn * sn) / 24000;
        const double tot = rms (out, 24000, 48000), fundRms = fundAmp / std::sqrt (2.0);
        const double thd = std::sqrt (std::max (0.0, tot * tot - fundRms * fundRms)) / fundRms;
        CHECK (thd > 0.02, "drive %d should add harmonics, thd %f", t, thd);
        CHECK (rms (out, 24000, 48000) > 0.1f, "drive %d level", t);
    }
}

static void testHalfband()
{
    cs::Halfband h; h.setup (0.04);
    // round trip passes the band
    auto in = sine (1000, 0.5f, 9600);
    std::vector<float> out (in.size());
    for (size_t i = 0; i < in.size(); ++i) { float a, b; h.up (in[i], a, b); out[i] = 0; (void) a; (void) b; }
    cs::Halfband u, d; u.setup (0.04); d.setup (0.04);
    for (size_t i = 0; i < in.size(); ++i) { float a, b; u.up (in[i], a, b); out[i] = d.down (a, b); }
    const float g = rms (out, 4800, 9600) / rms (in, 4800, 9600);
    CHECK (std::fabs (cs::gainToDb (g)) < 0.05f, "half-band round trip gain %f dB", cs::gainToDb (g));
    // image rejection: upsample 5 kHz at 48k; the image sits at 43 kHz in the 96 kHz stream
    std::vector<float> up;
    auto t = sine (5000, 0.5f, 9600);
    cs::Halfband u2; u2.setup (0.04);
    for (float x : t) { float a, b; u2.up (x, a, b); up.push_back (a); up.push_back (b); }
    auto mag = [&] (double hz) { double c = 0, s = 0; for (size_t i = 4800; i < up.size(); ++i) { c += up[i] * std::cos (2 * cs::kPi * hz * (double) i / 96000.0); s += up[i] * std::sin (2 * cs::kPi * hz * (double) i / 96000.0); } return std::sqrt (c * c + s * s); };
    const double rej = 20 * std::log10 (mag (43000) / mag (5000));
    CHECK (rej < -70.0, "half-band image rejection %f dB", rej);
}

static void testSectionToggleNoClicks()
{
    cs::Params p = neutral(); p.eqOn = true; p.lmfGain = 15.f; p.lmfFreq = 1000.f;
    cs::Strip s; s.prepare (SR);
    std::vector<float> in = sine (1000, 0.3f, 9600), r = in;
    s.process (in.data(), r.data(), 4800, p);
    cs::Params q = p; q.eqOn = false;
    s.process (in.data() + 4800, r.data() + 4800, 4800, q);
    float maxStep = 0;
    for (size_t i = 4790; i < 5800; ++i) maxStep = std::max (maxStep, std::fabs (in[i] - in[i - 1]));
    CHECK (maxStep < 0.6f, "bypass should crossfade, step %f", maxStep);
}

static void testMonoAndBlockSizes()
{
    cs::Params p = cs::Params(); p.compOn = true; p.gateOn = true; p.driveOn = true; p.pulOn = true; p.pulLowBoost = 4.f;
    cs::Strip s; s.prepare (44100.0);
    std::vector<float> v = sine (220, 0.5f, 20000, 44100.0);
    const int sizes[] = { 1, 7, 32, 33, 512, 1000 };
    size_t pos = 0; int k = 0;
    while (pos < v.size()) { const int n = (int) std::min ((size_t) sizes[k++ % 6], v.size() - pos); s.process (v.data() + pos, nullptr, n, p); pos += (size_t) n; }
    CHECK (finite (v), "mono / odd block sizes non-finite");
    CHECK (rms (v, 10000, 20000) > 0.05f, "mono output present");
}

static void testExtremesStayFinite()
{
    cs::Params p; p.gateOn = p.pulOn = p.compOn = p.driveOn = true;
    p.inputDb = 24.f; p.hpf = 350.f; p.lpf = 3000.f; p.lfGain = 15; p.lmfGain = -15; p.hmfGain = 15; p.hfGain = 15; p.hfBell = true;
    p.pulLowBoost = 10; p.pulLowAtten = 10; p.pulHighBoost = 10; p.pulHighBw = 0; p.pulHighAtten = 10; p.pulAttenSel = 2;
    p.compType = 1; p.compRatio = 20; p.compAtk = 0.02f; p.compMakeup = 24; p.drive = 1.f; p.driveType = 1; p.outputDb = 12;
    for (double fs : { 44100.0, 96000.0, 192000.0 })
    {
        cs::Strip s; s.prepare (fs);
        std::vector<float> L ((size_t) fs / 2), R;
        uint32_t seed = 1;
        for (auto& x : L) { seed = seed * 1664525u + 1013904223u; x = ((float) (seed >> 8) / 16777216.f * 2.f - 1.f); }
        R = L;
        s.process (L.data(), R.data(), (int) L.size(), p);
        bool ok = true; for (float x : L) ok = ok && std::isfinite (x);
        CHECK (ok, "extreme settings non-finite at %g", fs);
    }
}

static void testParamTableAndPresets()
{
    const auto& specs = cs::paramSpecs();
    CHECK ((int) specs.size() == cs::NumParams, "table size %d vs %d", (int) specs.size(), (int) cs::NumParams);
    std::set<std::string> ids;
    for (auto& s : specs)
    {
        CHECK (ids.insert (s.id).second, "duplicate id %s", s.id);
        CHECK (s.def >= s.min && s.def <= s.max, "default out of range: %s", s.id);
        if (s.centre > 0) CHECK (s.centre > s.min && s.centre < s.max, "centre out of range: %s", s.id);
    }
    float v[cs::NumParams]; cs::defaultValues (v);
    const cs::Params d = cs::paramsFromValues (v), ref;
    CHECK (d.compThr == ref.compThr && d.hmfFreq == ref.hmfFreq && d.pulHighFreq == ref.pulHighFreq && d.eqOn == ref.eqOn,
           "table defaults should match Params defaults");

    const auto& pr = cs::getFactoryPresets();
    CHECK (pr.size() >= 30, "expected 30+ presets, got %d", (int) pr.size());
    std::set<std::string> names;
    for (auto& p : pr)
    {
        CHECK (names.insert (p.name).second, "duplicate preset %s", p.name);
        float pv[cs::NumParams]; cs::defaultValues (pv);
        for (auto& kv : p.values)
        {
            const int k = cs::findParam (kv.first);
            CHECK (k >= 0, "preset %s: unknown id %s", p.name, kv.first);
            if (k < 0) continue;
            CHECK (kv.second >= specs[(size_t) k].min && kv.second <= specs[(size_t) k].max, "preset %s: %s=%f out of range", p.name, kv.first, kv.second);
            pv[k] = kv.second;
        }
        // every preset renders finite audio
        cs::Strip s; s.prepare (SR);
        auto out = run (s, cs::paramsFromValues (pv), sine (110, 0.5f, 24000));
        CHECK (finite (out), "preset %s non-finite", p.name);
        CHECK (rms (out, 12000, 24000) > 0.01f, "preset %s silent", p.name);
    }
}

int main()
{
    testNeutralIsTransparent();
    testBritishEq();
    testPultec();
    testCompressorStatic();
    testCompressorTimes();
    testParallelMix();
    testGate();
    testDrive();
    testHalfband();
    testSectionToggleNoClicks();
    testMonoAndBlockSizes();
    testExtremesStayFinite();
    testParamTableAndPresets();
    if (failures == 0) std::printf ("All Console Strip engine tests passed.\n");
    return failures == 0 ? 0 : 1;
}
