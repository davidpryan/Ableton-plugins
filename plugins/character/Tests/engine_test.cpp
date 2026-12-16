// Engine tests for Character. Plain C++, returns non-zero on failure.
#include <cstdio>
#include <cmath>
#include <vector>
#include <random>
#include "Engine/CharacterEngine.h"
#include "Presets.h"

using namespace ch;
static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static double goertzel(const std::vector<float>& x, size_t start, size_t n, double freq, double fs)
{
    const double w = 2 * kPi * freq / fs, c = 2 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = start; i < start + n; ++i) { const double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; }
    const double re = s1 - s2 * std::cos(w), im = s2 * std::sin(w);
    return 2.0 * std::sqrt(re * re + im * im) / (double) n;
}
static double rms(const std::vector<float>& x, size_t start, size_t n)
{
    double e = 0; for (size_t i = start; i < start + n; ++i) e += (double) x[i] * x[i];
    return std::sqrt(e / (double) n);
}

static EngineParams base()
{
    auto v = defaultValues();
    return EngineParams::fromValues(v.data());
}

static void run(CharacterEngine& e, std::vector<float>& l, std::vector<float>& r, int block = 256)
{
    for (size_t i = 0; i < l.size(); i += (size_t) block)
    {
        const int n = (int) std::min<size_t>((size_t) block, l.size() - i);
        e.process(l.data() + i, r.data() + i, n);
    }
}

static std::vector<float> sine(double f, double fs, size_t n, float amp)
{
    std::vector<float> s(n);
    for (size_t i = 0; i < n; ++i) s[i] = amp * (float) std::sin(2 * kPi * f * (double) i / fs);
    return s;
}

static void testOversamplerLatency()
{
    for (int q = 1; q <= 3; ++q)
    {
        Oversampler o; o.init();
        float buf[8];
        int peakAt = -1; float peak = 0;
        for (int i = 0; i < 200; ++i)
        {
            o.up(q, i == 10 ? 1.0f : 0.0f, buf);
            const float y = o.down(q, buf);
            if (std::abs(y) > peak) { peak = std::abs(y); peakAt = i - 10; }
        }
        CHECK(peakAt == Oversampler::latencyFor(q), "oversampler q=%d latency measured %d expected %d", q, peakAt, Oversampler::latencyFor(q));
        CHECK(std::abs(peak - 1.0f) < 0.05f, "oversampler q=%d impulse peak %f", q, peak);
        // passband: 1 kHz sine at 48k round trip keeps level
        Oversampler o2; o2.init();
        auto s = sine(1000, 48000, 9600, 0.5f);
        std::vector<float> out(s.size());
        for (size_t i = 0; i < s.size(); ++i) { o2.up(q, s[i], buf); out[i] = o2.down(q, buf); }
        const double a = goertzel(out, 4800, 4800, 1000, 48000);
        CHECK(std::abs(a - 0.5) < 0.005, "oversampler q=%d passband level %f", q, a);
    }
}

static void testCrossoverSum()
{
    std::mt19937 rng(1);
    std::normal_distribution<float> nd(0, 0.3f);
    const float fr[3] = { 150, 1200, 6000 };
    for (int nb = 2; nb <= 4; ++nb)
    {
        Crossover x, d; x.setup(nb, fr, 96000); d.setup(nb, fr, 96000);
        double err = 0, sig = 0;
        float bands[4];
        for (int i = 0; i < 48000; ++i)
        {
            const float in = nd(rng);
            x.split(in, bands);
            float sum = 0; for (int b = 0; b < nb; ++b) sum += bands[b];
            const float ref = d.dryChain(in);
            err += (double) (sum - ref) * (sum - ref); sig += (double) ref * ref;
        }
        const double db = 10 * std::log10(err / sig + 1e-30);
        CHECK(db < -100, "crossover %d bands sum error %.1f dB", nb, db);
    }
}

static void testLatencyAndDryMix()
{
    for (int q = 0; q <= 3; ++q)
    {
        CharacterEngine e;
        auto p = base(); p.qualityLog2 = q; p.mix = 0;
        e.setParams(p); e.prepare(48000, 256);
        std::vector<float> l(4096, 0.0f), r(4096, 0.0f);
        l[100] = r[100] = 1.0f;
        run(e, l, r);
        int at = 0; float pk = 0;
        for (size_t i = 0; i < l.size(); ++i) if (std::abs(l[i]) > pk) { pk = std::abs(l[i]); at = (int) i - 100; }
        CHECK(at == e.getLatency(), "q=%d engine latency measured %d reported %d", q, at, e.getLatency());
    }
}

static void testStylesProduceHarmonics()
{
    const double fs = 48000;
    for (int s = 0; s < kNumStyles; ++s)
    {
        CharacterEngine e;
        auto p = base(); p.band[0].style = s; p.band[0].driveDb = 18;
        e.setParams(p); e.prepare(fs, 256);
        auto l = sine(500, fs, 24000, 0.5f), r = l;
        run(e, l, r);
        const double f1 = goertzel(l, 12000, 9600, 500, fs);
        double h = 0; for (int k = 2; k <= 7; ++k) h += std::pow(goertzel(l, 12000, 9600, 500.0 * k, fs), 2);
        const double thd = std::sqrt(h) / std::max(f1, 1e-9);
        float pk = 0; bool finite = true;
        for (float v : l) { pk = std::max(pk, std::abs(v)); finite &= isFiniteBits(v); }
        CHECK(finite, "style %s not finite", styleNames()[(size_t) s].c_str());
        CHECK(thd > 0.01, "style %s THD %.4f too low", styleNames()[(size_t) s].c_str(), thd);
        CHECK(pk < 4.0f, "style %s peak %.2f", styleNames()[(size_t) s].c_str(), pk);
        CHECK(f1 > 0.05, "style %s fundamental %.3f", styleNames()[(size_t) s].c_str(), f1);
        std::printf("  %-12s THD %6.2f%%  fund %.3f  peak %.2f\n", styleNames()[(size_t) s].c_str(), thd * 100, f1, pk);
    }
}

static void testMultibandTransparentAtLowLevel()
{
    const double fs = 48000;
    for (int nb = 1; nb <= 4; ++nb)
        for (double f : { 80.0, 700.0, 3000.0, 9000.0 })
        {
            CharacterEngine e;
            auto p = base(); p.numBands = nb; p.xover[0] = 200; p.xover[1] = 1500; p.xover[2] = 6000;
            for (auto& b : p.band) { b.style = S_Smooth; b.driveDb = 0; }
            e.setParams(p); e.prepare(fs, 256);
            auto l = sine(f, fs, 24000, 0.01f), r = l;
            run(e, l, r);
            const double a = goertzel(l, 12000, 9600, f, fs);
            const double db = 20 * std::log10(a / 0.01);
            CHECK(std::abs(db) < 0.3, "%d bands, %.0f Hz: level %.2f dB", nb, f, db);
        }
}

static void testSoloMute()
{
    const double fs = 48000;
    CharacterEngine e;
    auto p = base(); p.numBands = 2; p.xover[0] = 300;
    p.band[0].solo = true;
    e.setParams(p); e.prepare(fs, 256);
    auto l = sine(5000, fs, 24000, 0.3f), r = l;
    run(e, l, r);
    const double a = goertzel(l, 12000, 9600, 5000, fs);
    CHECK(a < 0.003, "solo low band still passes 5 kHz: %f", a);

    CharacterEngine e2;
    p = base(); p.numBands = 2; p.xover[0] = 300; p.band[1].mute = true;
    e2.setParams(p); e2.prepare(fs, 256);
    auto l2 = sine(80, fs, 24000, 0.3f), r2 = l2;
    run(e2, l2, r2);
    const double a2 = goertzel(l2, 12000, 9600, 80, fs);
    CHECK(a2 > 0.15, "muting the high band removed the low band: %f", a2);
}

static void testMidSide()
{
    const double fs = 48000;
    CharacterEngine e;
    auto p = base(); p.band[0].stereo = 2; p.band[0].driveDb = 30; p.band[0].style = S_Fuzz;
    e.setParams(p); e.prepare(fs, 256);
    auto l = sine(500, fs, 24000, 0.5f), r = l; // mono: side is silent, so the side-only band must stay clean
    run(e, l, r);
    const double f1 = goertzel(l, 12000, 9600, 500, fs), h3 = goertzel(l, 12000, 9600, 1500, fs);
    CHECK(std::abs(f1 - 0.5) < 0.02 && h3 < 0.002, "side-only band touched a mono signal: fund %f h3 %f", f1, h3);
    double lr = 0; for (size_t i = 12000; i < 21600; ++i) lr += std::abs(l[i] - r[i]);
    CHECK(lr < 1e-3, "mono in gave a stereo difference %f", lr);
}

static void testAutoGain()
{
    const double fs = 48000;
    for (int s : { S_Tape, S_Triode, S_Fuzz, S_Transistor })
    {
        CharacterEngine e;
        auto p = base(); p.band[0].style = s; p.band[0].driveDb = 30; p.autoGain = true;
        e.setParams(p); e.prepare(fs, 256);
        auto l = sine(300, fs, 96000, 0.25f), r = l;
        const double inR = rms(l, 0, 48000);
        run(e, l, r);
        const double outR = rms(l, 72000, 24000);
        const double db = 20 * std::log10(outR / inR);
        CHECK(std::abs(db) < 1.5, "auto gain %s off by %.2f dB", styleNames()[(size_t) s].c_str(), db);
    }
}

static void testFuzzAndPresets()
{
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(0, 1);
    const auto& defs = paramDefs();
    int runs = 0;
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int trial = 0; trial < 12; ++trial)
        {
            std::vector<float> v(defs.size());
            for (size_t i = 0; i < defs.size(); ++i)
            {
                const auto& d = defs[i];
                v[i] = d.min + u(rng) * (d.max - d.min);
                if (d.kind != ParamKind::Float) v[i] = std::round(v[i]);
            }
            if (fs > 96000) v[G_QUALITY] = std::min(v[G_QUALITY], 2.0f);
            CharacterEngine e;
            e.setParams(EngineParams::fromValues(v.data()));
            e.prepare(fs, 512);
            std::vector<float> l(8192), r(8192);
            std::normal_distribution<float> nd(0, 0.5f);
            for (size_t i = 0; i < l.size(); ++i) { l[i] = nd(rng); r[i] = (i % 2000 < 1000) ? nd(rng) * 2.0f : 0.0f; }
            // change parameters mid-stream
            for (size_t i = 0; i < l.size(); i += 333)
            {
                const int n = (int) std::min<size_t>(333, l.size() - i);
                if (i == 3996) { v[G_BANDS] = std::round(u(rng) * 3); v[G_X1] = 40 + u(rng) * 15000; v[G_QUALITY] = std::round(u(rng) * 2); e.setParams(EngineParams::fromValues(v.data())); }
                e.process(l.data() + i, r.data() + i, n);
            }
            float pk = 0; bool finite = true;
            for (size_t i = 0; i < l.size(); ++i) { finite &= isFiniteBits(l[i]) && isFiniteBits(r[i]); pk = std::max(pk, std::max(std::abs(l[i]), std::abs(r[i]))); }
            CHECK(finite, "fuzz trial %d fs %.0f produced non-finite output", trial, fs);
            CHECK(pk < 4000.0f, "fuzz trial %d fs %.0f peak %.1f", trial, fs, pk);
            ++runs;
        }
    for (const auto& pr : factoryPresets())
    {
        const auto v = presetValues(pr);
        CHECK(v.size() == defs.size(), "preset %s size", pr.name.c_str());
        for (const auto& kv : pr.values) CHECK(paramIndex(kv.first) >= 0, "preset %s unknown id %s", pr.name.c_str(), kv.first.c_str());
        CharacterEngine e;
        e.setParams(EngineParams::fromValues(v.data()));
        e.prepare(48000, 256);
        auto l = sine(220, 48000, 24000, 0.4f), r = sine(330, 48000, 24000, 0.4f);
        run(e, l, r);
        float pk = 0; bool finite = true;
        for (size_t i = 0; i < l.size(); ++i) { finite &= isFiniteBits(l[i]) && isFiniteBits(r[i]); pk = std::max(pk, std::max(std::abs(l[i]), std::abs(r[i]))); }
        CHECK(finite && pk < 8.0f && pk > 0.01f, "preset %s finite %d peak %.2f", pr.name.c_str(), (int) finite, pk);
    }
    std::printf("  %d fuzz runs, %zu presets\n", runs, factoryPresets().size());
}

static void testSilenceStaysSilent()
{
    for (int s = 0; s < kNumStyles; ++s)
    {
        CharacterEngine e;
        auto p = base(); p.band[0].style = s; p.band[0].driveDb = 36; p.band[0].feedback = 1.0f;
        e.setParams(p); e.prepare(48000, 256);
        std::vector<float> l(48000, 0.0f), r = l;
        run(e, l, r);
        CHECK(rms(l, 24000, 24000) < 1e-4, "style %s makes noise on silence (%g)", styleNames()[(size_t) s].c_str(), rms(l, 24000, 24000));
    }
}

int main()
{
    std::printf("oversampler latency\n"); testOversamplerLatency();
    std::printf("crossover sum\n"); testCrossoverSum();
    std::printf("engine latency\n"); testLatencyAndDryMix();
    std::printf("styles\n"); testStylesProduceHarmonics();
    std::printf("multiband transparency\n"); testMultibandTransparentAtLowLevel();
    std::printf("solo / mute\n"); testSoloMute();
    std::printf("mid / side\n"); testMidSide();
    std::printf("auto gain\n"); testAutoGain();
    std::printf("silence\n"); testSilenceStaysSilent();
    std::printf("fuzz and presets\n"); testFuzzAndPresets();
    if (failures) { std::printf("%d FAILURES\n", failures); return 1; }
    std::printf("ALL PASSED\n");
    return 0;
}
