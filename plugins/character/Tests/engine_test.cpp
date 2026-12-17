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


// ------------------------------------------------------------------ wave 2: colour stage
static EngineParams colourBase(int type)
{
    auto p = base();
    p.band[0].driveDb = 0; p.band[0].style = S_Smooth; // near-transparent band so the colour unit is what we hear
    p.colour.type = type;
    return p;
}

static void testColourLatency()
{
    for (int t = 0; t < kNumColourTypes; ++t)
        for (int pre = 0; pre < 2; ++pre)
        {
            CharacterEngine e;
            auto p = colourBase(t); p.colour.pre = pre == 1; p.colour.driveDb = -12; p.colour.destroy.crush = 0; p.colour.inflator.effect = 0;
            p.colour.console.crosstalk = 0; p.colour.console.variance = 0;
            e.setParams(p); e.prepare(48000, 256);
            const int expected = Oversampler::latencyFor(2) + (t == CT_Tape ? (int) std::lround(0.004 * 48000) : 0);
            CHECK(e.getLatency() == expected, "colour %s reports latency %d expected %d", colourTypeNames()[(size_t) t].c_str(), e.getLatency(), expected);
            // a 1 kHz tone at low level must come out at the reported latency, at about the same level, for any mix
            for (float mix : { 1.0f, 0.5f })
            {
                CharacterEngine e2; p.mix = mix; e2.setParams(p); e2.prepare(48000, 256);
                auto l = sine(1000, 48000, 24000, 0.05f), r = l;
                run(e2, l, r);
                const double a = goertzel(l, 12000, 9600, 1000, 48000);
                CHECK(std::abs(gainToDb((float) (a / 0.05))) < 1.5, "colour %s pre %d mix %.1f: 1 kHz level %.2f dB", colourTypeNames()[(size_t) t].c_str(), pre, mix, gainToDb((float) (a / 0.05)));
                // alignment: on noise, the output correlates best with the input shifted by the latency
                CharacterEngine e3; e3.setParams(p); e3.prepare(48000, 256);
                std::mt19937 rng(7); std::normal_distribution<float> nd(0, 0.03f);
                l.assign(24000, 0.0f); for (auto& v : l) v = nd(rng);
                r = l; const auto in = l;
                run(e3, l, r);
                double best = -1; int bestLag = -1;
                for (int lag = 0; lag < 400; ++lag)
                {
                    double c = 0;
                    for (int i = 12000; i < 14000; ++i) c += (double) l[(size_t) i] * in[(size_t) (i - lag)];
                    if (c > best) { best = c; bestLag = lag; }
                }
                CHECK(std::abs(bestLag - expected) <= 2, "colour %s pre %d mix %.1f: aligned at %d, latency %d", colourTypeNames()[(size_t) t].c_str(), pre, mix, bestLag, expected);
            }
        }
}

static void testColourHarmonicsAndSafety()
{
    for (int t = 1; t < kNumColourTypes; ++t)
    {
        for (double fs : { 44100.0, 96000.0 })
            for (int q = 0; q < 4; ++q)
            {
                CharacterEngine e;
                auto p = colourBase(t); p.colour.driveDb = 18; p.qualityLog2 = q;
                p.colour.tape.wow = 0.5f; p.colour.tape.flutter = 0.5f; p.colour.destroy.bits = 6; p.colour.destroy.rateHz = 8000;
                e.setParams(p); e.prepare(fs, 256);
                auto l = sine(200, fs, (size_t) fs, 0.5f), r = sine(300, fs, (size_t) fs, 0.5f);
                run(e, l, r);
                bool finite = true; float pk = 0;
                for (size_t i = 0; i < l.size(); ++i) { finite &= std::isfinite(l[i]) && std::isfinite(r[i]); pk = std::max(pk, std::max(std::abs(l[i]), std::abs(r[i]))); }
                const size_t st = (size_t) (fs * 0.5), n = (size_t) (fs * 0.4);
                const double f1 = goertzel(l, st, n, 200, fs);
                double h = 0; for (int k = 2; k <= 5; ++k) h += std::pow(goertzel(l, st, n, 200.0 * k, fs), 2);
                const double thd = std::sqrt(h) / std::max(f1, 1e-9);
                CHECK(finite, "colour %s fs %.0f q %d not finite", colourTypeNames()[(size_t) t].c_str(), fs, q);
                CHECK(pk < 4.0f, "colour %s fs %.0f q %d peak %.2f", colourTypeNames()[(size_t) t].c_str(), fs, q, pk);
                CHECK(thd > 0.01, "colour %s fs %.0f q %d THD %.4f too low", colourTypeNames()[(size_t) t].c_str(), fs, q, thd);
                CHECK(f1 > 0.05, "colour %s fs %.0f q %d fundamental %.3f", colourTypeNames()[(size_t) t].c_str(), fs, q, f1);
                if (fs == 44100.0 && q == 2) std::printf("  %-9s THD %6.2f%%  fund %.3f  peak %.2f\n", colourTypeNames()[(size_t) t].c_str(), thd * 100, f1, pk);
            }
    }
    // silence in, silence out (noise controls at zero)
    for (int t = 1; t < kNumColourTypes; ++t)
    {
        CharacterEngine e;
        auto p = colourBase(t); p.colour.driveDb = 24; p.colour.destroy.starve = 1; p.colour.destroy.bits = 4;
        e.setParams(p); e.prepare(48000, 256);
        std::vector<float> l(48000, 0.0f), r = l;
        run(e, l, r);
        CHECK(rms(l, 24000, 24000) < 1e-4, "colour %s makes noise on silence (%g)", colourTypeNames()[(size_t) t].c_str(), rms(l, 24000, 24000));
    }
}

static double levelAt(CharacterEngine& e, double f, float amp, double fs = 48000)
{
    auto l = sine(f, fs, (size_t) fs, amp), r = l;
    run(e, l, r);
    return goertzel(l, (size_t) (fs * 0.5), (size_t) (fs * 0.4), f, fs) / amp;
}

static void testTapeVoicing()
{
    auto make = [](int machine, int speed)
    {
        auto p = colourBase(CT_Tape); p.colour.driveDb = -12; p.colour.tape.machine = machine; p.colour.tape.speed = speed;
        return p;
    };
    // head bump: the studio machine at 15 ips lifts ~70 Hz relative to 1 kHz
    {
        CharacterEngine a, b; a.setParams(make(0, 2)); a.prepare(48000, 256); b.setParams(make(0, 2)); b.prepare(48000, 256);
        const double bump = gainToDb((float) levelAt(a, 70, 0.05f)), mid = gainToDb((float) levelAt(b, 1000, 0.05f));
        CHECK(bump - mid > 0.8, "tape head bump %.2f dB vs 1 kHz %.2f dB", bump, mid);
    }
    // gap loss: 3.75 ips is much darker than 30 ips at 10 kHz
    {
        CharacterEngine a, b; a.setParams(make(0, 0)); a.prepare(48000, 256); b.setParams(make(0, 3)); b.prepare(48000, 256);
        const double slow = gainToDb((float) levelAt(a, 10000, 0.05f)), fast = gainToDb((float) levelAt(b, 10000, 0.05f));
        CHECK(fast - slow > 3.0, "tape speed: 10 kHz at 30 ips %.2f dB vs 3.75 ips %.2f dB", fast, slow);
    }
    // the cassette is darker than the studio machine
    {
        CharacterEngine a, b; a.setParams(make(3, 2)); a.prepare(48000, 256); b.setParams(make(0, 2)); b.prepare(48000, 256);
        const double cas = gainToDb((float) levelAt(a, 12000, 0.05f)), stu = gainToDb((float) levelAt(b, 12000, 0.05f));
        CHECK(stu - cas > 3.0, "cassette 12 kHz %.2f dB vs studio %.2f dB", cas, stu);
    }
    // under-biasing distorts more than over-biasing
    {
        auto pu = make(0, 2), po = make(0, 2);
        pu.colour.driveDb = po.colour.driveDb = 6; pu.colour.tape.bias = -1; po.colour.tape.bias = 1;
        double thd[2];
        for (int i = 0; i < 2; ++i)
        {
            CharacterEngine e; e.setParams(i == 0 ? pu : po); e.prepare(48000, 256);
            auto l = sine(200, 48000, 48000, 0.5f), r = l; run(e, l, r);
            const double f1 = goertzel(l, 24000, 19200, 200, 48000);
            double h = 0; for (int k = 2; k <= 5; ++k) h += std::pow(goertzel(l, 24000, 19200, 200.0 * k, 48000), 2);
            thd[i] = std::sqrt(h) / f1;
        }
        CHECK(thd[0] > thd[1] * 1.2, "tape under-bias THD %.4f vs over-bias %.4f", thd[0], thd[1]);
    }
    // wow moves the pitch: zero-crossing intervals of a 1 kHz tone spread out
    {
        double spread[2];
        for (int i = 0; i < 2; ++i)
        {
            auto p = make(0, 2); p.colour.tape.wow = i == 0 ? 0.0f : 1.0f;
            CharacterEngine e; e.setParams(p); e.prepare(48000, 256);
            auto l = sine(1000, 48000, 96000, 0.05f), r = l; run(e, l, r);
            std::vector<double> zc;
            for (size_t k = 9600; k + 1 < l.size(); ++k)
                if (l[k] <= 0 && l[k + 1] > 0) zc.push_back((double) k + l[k] / (l[k] - l[k + 1]));
            double mn = 1e9, mx = 0;
            for (size_t k = 1; k < zc.size(); ++k) { const double d = zc[k] - zc[k - 1]; mn = std::min(mn, d); mx = std::max(mx, d); }
            spread[i] = mx - mn;
        }
        CHECK(spread[1] > 0.1 && spread[1] > spread[0] * 5, "wow period spread %.3f vs %.3f samples", spread[1], spread[0]);
    }
    // noise adds hiss, zero noise stays silent
    {
        auto p = make(3, 0); p.colour.tape.noise = 1.0f;
        CharacterEngine e; e.setParams(p); e.prepare(48000, 256);
        std::vector<float> l(48000, 0.0f), r = l; run(e, l, r);
        const double n = rms(l, 24000, 24000);
        CHECK(n > 1e-4 && n < 0.02, "cassette hiss level %g", n);
    }
}

static void testTubeConsoleInflatorDestroy()
{
    // tubes: strong second harmonic from the asymmetric triode
    {
        auto p = colourBase(CT_Tube); p.colour.driveDb = 6;
        CharacterEngine e; e.setParams(p); e.prepare(48000, 256);
        auto l = sine(200, 48000, 48000, 0.5f), r = l; run(e, l, r);
        const double f1 = goertzel(l, 24000, 19200, 200, 48000), h2 = goertzel(l, 24000, 19200, 400, 48000);
        CHECK(h2 / f1 > 0.01, "tube 2nd harmonic %.4f", h2 / f1);
    }
    // console crosstalk leaks a left-only signal into the right channel, rising with frequency
    {
        auto p = colourBase(CT_Console); p.colour.console.crosstalk = 1.0f; p.colour.driveDb = -6;
        CharacterEngine e; e.setParams(p); e.prepare(48000, 256);
        auto l = sine(5000, 48000, 48000, 0.3f); std::vector<float> r(l.size(), 0.0f); run(e, l, r);
        const double leak = goertzel(r, 24000, 19200, 5000, 48000) / 0.3;
        CHECK(leak > 0.003 && leak < 0.05, "console crosstalk leak %.5f", leak);
        p.colour.console.crosstalk = 0;
        CharacterEngine e2; e2.setParams(p); e2.prepare(48000, 256);
        auto l2 = sine(5000, 48000, 48000, 0.3f); std::vector<float> r2(l2.size(), 0.0f); run(e2, l2, r2);
        CHECK(rms(r2, 24000, 24000) < 1e-5, "console crosstalk off still leaks %g", rms(r2, 24000, 24000));
    }
    // console models differ: the E desk's slew limiting and the N desk's iron give different spectra
    {
        double h3[2];
        for (int m = 0; m < 2; ++m)
        {
            auto p = colourBase(CT_Console); p.colour.console.model = m == 0 ? 0 : 1; p.colour.driveDb = 18;
            CharacterEngine e; e.setParams(p); e.prepare(48000, 256);
            auto l = sine(100, 48000, 48000, 0.5f), r = l; run(e, l, r);
            h3[m] = goertzel(l, 24000, 19200, 300, 48000);
        }
        CHECK(std::abs(gainToDb((float) h3[0]) - gainToDb((float) h3[1])) > 1.0, "console N and E sound the same (%g %g)", h3[0], h3[1]);
    }
    // inflator at 0 % effect is transparent, with or without the band split; at 100 % it is louder at low level
    for (int split = 0; split < 2; ++split)
    {
        auto p = colourBase(CT_Inflator); p.colour.inflator.effect = 0; p.colour.inflator.split = split == 1;
        CharacterEngine e; e.setParams(p); e.prepare(48000, 256);
        CharacterEngine ref; ref.setParams(colourBase(CT_Off)); ref.prepare(48000, 256);
        const double g0 = levelAt(e, 1000, 0.25f) / levelAt(ref, 1000, 0.25f);
        CHECK(std::abs(gainToDb((float) g0)) < 0.1, "inflator off (split %d) changes level by %.2f dB", split, gainToDb((float) g0));
        p.colour.inflator.effect = 1;
        CharacterEngine e2; e2.setParams(p); e2.prepare(48000, 256);
        const double g1 = levelAt(e2, 1000, 0.1f);
        CHECK(gainToDb((float) g1) > 2.0, "inflator 100 %% (split %d) only %.2f dB louder", split, gainToDb((float) g1));
    }
    // destroy: sample-rate reduction folds a 1 kHz tone into an image near rate - 1 kHz
    {
        auto p = colourBase(CT_Destroy); p.colour.destroy.crush = 0; p.colour.destroy.rateHz = 3000; p.colour.driveDb = -6;
        CharacterEngine e; e.setParams(p); e.prepare(48000, 256);
        auto l = sine(1000, 48000, 48000, 0.3f), r = l; run(e, l, r);
        const double img = goertzel(l, 24000, 19200, 2000, 48000);
        CHECK(img > 0.02, "destroy rate reduction image %.4f", img);
        // bit reduction to 3 bits raises the error floor
        p.colour.destroy.rateHz = 48000; p.colour.destroy.bits = 3;
        CharacterEngine e2; e2.setParams(p); e2.prepare(48000, 256);
        auto l2 = sine(1000, 48000, 48000, 0.3f), r2 = l2; run(e2, l2, r2);
        const double f1 = goertzel(l2, 24000, 19200, 1000, 48000);
        double h = 0; for (int k = 2; k <= 9; ++k) h += std::pow(goertzel(l2, 24000, 19200, 1000.0 * k, 48000), 2);
        CHECK(std::sqrt(h) / f1 > 0.03, "destroy 3-bit distortion %.4f", std::sqrt(h) / f1);
    }
}

static void testColourSwitchingIsSmooth()
{
    CharacterEngine e;
    auto p = colourBase(CT_Off); p.colour.driveDb = 0;
    e.setParams(p); e.prepare(48000, 128);
    auto l = sine(150, 48000, 48000 * 4, 0.3f), r = l;
    float maxStep = 0; bool finite = true; int maxAt = 0;
    float prev = 0;
    int k = 0;
    for (size_t i = 0; i < l.size(); i += 128)
    {
        if (i % 9600 == 0)
        {
            p.colour.type = (k++ * 2 + 1) % kNumColourTypes; // walk through every type, including off and tape
            p.colour.pre = (k & 2) != 0;
            e.setParams(p);
        }
        e.process(l.data() + i, r.data() + i, 128);
        for (size_t j = i; j < i + 128; ++j)
        {
            finite &= std::isfinite(l[j]);
            if (j > 4800 && std::abs(l[j] - prev) > maxStep) { maxStep = std::abs(l[j] - prev); maxAt = (int) j; }
            prev = l[j];
        }
    }
    CHECK(finite, "switching colour types produced non-finite output");
    CHECK(maxStep < 0.03f, "switching colour types clicks: largest step %.3f at %d", maxStep, maxAt);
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
    std::printf("colour latency and alignment\n"); testColourLatency();
    std::printf("colour units\n"); testColourHarmonicsAndSafety();
    std::printf("tape voicing\n"); testTapeVoicing();
    std::printf("tube, console, inflator, destroy\n"); testTubeConsoleInflatorDestroy();
    std::printf("colour switching\n"); testColourSwitchingIsSmooth();
    if (failures) { std::printf("%d FAILURES\n", failures); return 1; }
    std::printf("ALL PASSED\n");
    return 0;
}
