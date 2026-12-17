// Engine tests for Mix and Master Assistant. Plain C++, returns non-zero on failure.
#include <cstdio>
#include <memory>
#include <cmath>
#include <vector>
#include "Engine/MasterEngine.h"
#include "Engine/Assistant.h"
#include "Presets.h"

using namespace mma;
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
    double e = 0; size_t c = 0;
    for (size_t i = start; i < start + n && i < x.size(); ++i) { e += (double) x[i] * x[i]; ++c; }
    return std::sqrt(e / (double) std::max<size_t>(1, c));
}
static double peakAbs(const std::vector<float>& x, size_t start = 0)
{
    double p = 0; for (size_t i = start; i < x.size(); ++i) p = std::max(p, (double) std::abs(x[i]));
    return p;
}
static bool allFinite(const std::vector<float>& x) { for (float v : x) if (!isFiniteBits(v)) return false; return true; }
static std::vector<float> sine(double f, double fs, size_t n, float amp)
{
    std::vector<float> s(n);
    for (size_t i = 0; i < n; ++i) s[i] = amp * (float) std::sin(2 * kPi * f * (double) i / fs);
    return s;
}
// pink-ish noise (Paul Kellet's filter)
static std::vector<float> pink(size_t n, float amp, uint32_t seed = 1)
{
    Rng r; r.s = seed;
    std::vector<float> s(n);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = r.next();
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        s[i] = amp * (float) ((b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362) * 0.11);
        b6 = w * 0.115926;
    }
    return s;
}
static std::vector<float> white(size_t n, float amp, uint32_t seed = 7)
{
    Rng r; r.s = seed; std::vector<float> s(n); for (auto& v : s) v = amp * r.next(); return s;
}
static std::vector<float> lowpassed(std::vector<float> x, double hz, double fs, int order = 4)
{
    for (int k = 0; k < order / 2; ++k) { Biquad b; b.lowpass(hz, 0.7071, fs); for (auto& v : x) v = b.process(v); }
    return x;
}
static std::vector<float> highpassed(std::vector<float> x, double hz, double fs, int order = 4)
{
    for (int k = 0; k < order / 2; ++k) { Biquad b; b.highpass(hz, 0.7071, fs); for (auto& v : x) v = b.process(v); }
    return x;
}

static std::vector<float> neutral()
{
    auto v = defaultValues();
    v[P_LIM_ON] = 0; v[P_EQ_ON] = 1;
    return v;
}
static void run(MasterEngine& e, std::vector<float>& l, std::vector<float>& r, int block = 256)
{
    for (size_t i = 0; i < l.size(); i += (size_t) block)
    {
        const int n = (int) std::min<size_t>((size_t) block, l.size() - i);
        e.process(l.data() + i, r.data() + i, n);
    }
}
static MasterEngine* make(const std::vector<float>& v, double fs = 48000, int block = 512)
{
    auto* e = new MasterEngine();
    e->setParams(EngineParams::fromValues(v.data()));
    e->prepare(fs, block);
    return e;
}

// ---------------------------------------------------------------------------------------------
static void testLatencyAndNull()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto v = neutral();
        std::unique_ptr<MasterEngine> e(make(v, fs));
        std::vector<float> l((size_t) (fs * 0.5), 0.0f), r;
        l[1000] = 0.5f;
        r = l;
        run(*e, l, r);
        size_t at = 0; float pk = 0;
        for (size_t i = 0; i < l.size(); ++i) if (std::abs(l[i]) > pk) { pk = std::abs(l[i]); at = i; }
        CHECK((int) at - 1000 == e->getLatency(), "fs %.0f: impulse at %d, latency reported %d", fs, (int) at - 1000, e->getLatency());
        CHECK(std::abs(pk - 0.5f) < 1e-3, "fs %.0f: neutral chain changes the level (%.4f)", fs, pk);
    }
    // resonance suppressor at zero depth reconstructs the input exactly (one frame late)
    auto v = neutral(); v[P_RES_ON] = 1; v[P_RES_DEPTH] = 0;
    std::unique_ptr<MasterEngine> e(make(v));
    auto x = pink(96000, 0.3f), l = x, r = x;
    run(*e, l, r);
    const int lat = e->getLatency();
    double err = 0;
    for (size_t i = 30000; i < l.size(); ++i) err = std::max(err, (double) std::abs(l[i] - x[i - (size_t) lat]));
    CHECK(err < 1e-4, "STFT at zero depth does not reconstruct: %.6f", err);
}

static void testResonance()
{
    const double fs = 48000;
    // flat spectrum: nothing to remove
    std::vector<float> P(513, -40.0f), out(513);
    std::vector<double> sc;
    ResonanceParams rp; rp.depth = 1;
    ResonanceSuppressor::computeTargetReduction(P.data(), 513, fs / 1024, rp, out.data(), sc);
    float mn = 0; for (float g : out) mn = std::min(mn, g);
    CHECK(mn > -0.01f, "flat spectrum gets reduced by %.2f dB", mn);
    // a peak is pulled down
    P[64] = -10.0f;
    ResonanceSuppressor::computeTargetReduction(P.data(), 513, fs / 1024, rp, out.data(), sc);
    CHECK(out[64] < -15.0f, "peak only reduced by %.1f dB", out[64]);
    // outside the band: untouched
    rp.loHz = 5000;
    ResonanceSuppressor::computeTargetReduction(P.data(), 513, fs / 1024, rp, out.data(), sc);
    CHECK(out[64] > -0.01f, "peak below the low limit still reduced (%.2f)", out[64]);

    // in the engine: a ringing tone in noise drops, the noise around it barely changes
    auto v = neutral(); v[P_RES_ON] = 1; v[P_RES_DEPTH] = 60; v[P_RES_LO] = 200; v[P_RES_HI] = 16000;
    std::unique_ptr<MasterEngine> e(make(v));
    auto n = pink(fs * 3, 0.15f), s = sine(3000, fs, (size_t) fs * 3, 0.2f);
    std::vector<float> x(n.size());
    for (size_t i = 0; i < x.size(); ++i) x[i] = n[i] + s[i];
    auto l = x, r = x;
    run(*e, l, r);
    const size_t st = (size_t) fs, len = (size_t) fs;
    const double toneIn = goertzel(x, st, len, 3000, fs), toneOut = goertzel(l, st + (size_t) e->getLatency(), len, 3000, fs);
    CHECK(20 * std::log10(toneOut / toneIn) < -6, "resonance only reduced by %.1f dB", 20 * std::log10(toneOut / toneIn));
    // plain noise (no resonance) passes almost untouched
    auto band = [&](const std::vector<float>& y, size_t from) { Biquad a, b; a.bandpass(870, 1.2, fs); b.bandpass(870, 1.2, fs);
        double e2 = 0; for (size_t i = 0; i < from + len; ++i) { const float q = b.process(a.process(y[i])); if (i >= from) e2 += q * q; } return std::sqrt(e2); };
    std::unique_ptr<MasterEngine> e2(make(v));
    auto nl = n, nr = n;
    run(*e2, nl, nr);
    const double noiseIn = band(n, st), noiseOut = band(nl, st + (size_t) e2->getLatency());
    CHECK(std::abs(20 * std::log10(noiseOut / noiseIn)) < 1, "noise floor changed by %.1f dB", 20 * std::log10(noiseOut / noiseIn));
    CHECK(e->res.averageReductionDb() < -0.01f, "no reduction reported");

    // delta: only what was removed (mostly the tone)
    v[P_RES_DELTA] = 1;
    std::unique_ptr<MasterEngine> d(make(v));
    auto dl = x, dr = x;
    run(*d, dl, dr);
    const double dTone = goertzel(dl, st + (size_t) d->getLatency(), len, 3000, fs), dNoise = goertzel(dl, st + (size_t) d->getLatency(), len, 1200, fs);
    CHECK(dTone > 4 * dNoise, "delta does not isolate the removed resonance (%.4f vs %.4f)", dTone, dNoise);

    // mid-only leaves a pure side signal alone
    v[P_RES_DELTA] = 0; v[P_RES_MODE] = RES_Mid;
    std::unique_ptr<MasterEngine> m(make(v));
    auto ml = x, mr = x;
    for (auto& q : mr) q = -q; // pure side
    auto ml0 = ml;
    run(*m, ml, mr);
    double err = 0; const int lat = m->getLatency();
    for (size_t i = 30000; i < ml.size(); ++i) err = std::max(err, (double) std::abs(ml[i] - ml0[i - (size_t) lat]));
    CHECK(err < 1e-3, "mid mode changed a side-only signal (%.5f)", err);
}

static void testAutoEq()
{
    float lv[AutoEq::kBands], g[AutoEq::kBands];
    AutoEqParams p; p.recover = 1; p.tame = 1; p.loHz = 20; p.hiHz = 20000;
    for (int i = 0; i < AutoEq::kBands; ++i) lv[i] = -20.0f - 3.0f * i * 0.5f; // a straight slope
    AutoEq::computeGains(lv, p, g);
    float mx = 0; for (float v : g) mx = std::max(mx, std::abs(v));
    CHECK(mx < 0.05f, "straight balance gets EQ'd (%.2f dB)", mx);
    lv[8] += 8; // bump
    lv[13] -= 8; // dip
    AutoEq::computeGains(lv, p, g);
    CHECK(g[8] < -3, "bump not tamed (%.2f)", g[8]);
    CHECK(g[13] > 2, "dip not recovered (%.2f)", g[13]);
    p.recover = 0;
    AutoEq::computeGains(lv, p, g);
    CHECK(g[13] <= 0.01f, "recover 0 still boosts (%.2f)", g[13]);

    // live: pink noise with a 6 dB bump at 1 kHz gets flatter
    const double fs = 48000;
    auto v = neutral(); v[P_AEQ_ON] = 1; v[P_AEQ_TAME] = 100; v[P_AEQ_RECOVER] = 0; v[P_AEQ_SPEED] = 0.3f;
    std::unique_ptr<MasterEngine> e(make(v));
    auto x = pink(fs * 6, 0.2f);
    Biquad bump; bump.peak(1000, 1.5, 8, fs);
    for (auto& s : x) s = bump.process(s);
    auto l = x, r = x;
    run(*e, l, r);
    const int b1k = 12; // 31.5 * 2^(12/2) = 2016? find nearest to 1 kHz
    (void) b1k;
    int k1 = 0; for (int i = 0; i < AutoEq::kBands; ++i) if (std::abs(std::log2(AutoEq::bandHz(i) / 1000.0)) < std::abs(std::log2(AutoEq::bandHz(k1) / 1000.0))) k1 = i;
    CHECK(e->aeq.gainDb[k1].load() < -2.0f, "auto EQ did not cut the 1 kHz bump (%.2f dB)", e->aeq.gainDb[k1].load());
    CHECK(allFinite(l), "auto EQ output not finite");
}

static void testEq()
{
    const double fs = 48000;
    auto v = neutral();
    v[eqParam(2, EQ_GAIN)] = 6; v[eqParam(2, EQ_FREQ)] = 1000; v[eqParam(0, EQ_GAIN)] = -4; v[eqParam(5, EQ_GAIN)] = 3;
    const auto p = EngineParams::fromValues(v.data());
    for (double f : { 60.0, 300.0, 1000.0, 3000.0, 12000.0 })
    {
        std::unique_ptr<MasterEngine> e(make(v));
        auto l = sine(f, fs, (size_t) fs, 0.1f), r = l;
        run(*e, l, r);
        const double got = 20 * std::log10(goertzel(l, 24000, 12000, f, fs) / 0.1);
        const double want = ParamEq::responseDb(p.eq, f, fs);
        CHECK(std::abs(got - want) < 0.25, "EQ at %.0f Hz: %.2f dB, response says %.2f", f, got, want);
    }
    CHECK(std::abs(ParamEq::responseDb(p.eq, 1000, fs) - 6) < 0.6, "mid band peak gain wrong");
    // high-pass
    v = neutral(); v[P_EQ_HP] = 100;
    const auto p2 = EngineParams::fromValues(v.data());
    CHECK(ParamEq::responseDb(p2.eq, 25, fs) < -40, "high-pass too gentle");
    CHECK(std::abs(ParamEq::responseDb(p2.eq, 1000, fs)) < 0.1, "high-pass affects the mids");
}

static void testMultiband()
{
    const double fs = 48000;
    // ratio 1 and width 100: flat magnitude
    auto v = neutral(); v[P_MB_ON] = 1; v[P_IMG_ON] = 1;
    for (int b = 0; b < kMbBands; ++b) { v[mbParam(b, MB_RATIO)] = 1; v[mbParam(b, MB_THRESH)] = 0; }
    for (double f : { 50.0, 120.0, 400.0, 1000.0, 3000.0, 6000.0, 12000.0 })
    {
        std::unique_ptr<MasterEngine> e(make(v));
        auto l = sine(f, fs, (size_t) fs, 0.1f), r = l;
        run(*e, l, r);
        const double db = 20 * std::log10(goertzel(l, 24000, 12000, f, fs) / 0.1);
        CHECK(std::abs(db) < 0.1, "multiband not flat at %.0f Hz (%.3f dB)", f, db);
    }
    // compression follows the static curve
    v = neutral(); v[P_MB_ON] = 1;
    v[mbParam(2, MB_THRESH)] = -30; v[mbParam(2, MB_RATIO)] = 4;
    {
        std::unique_ptr<MasterEngine> e(make(v));
        auto l = sine(2500, fs, (size_t) fs, 0.5f), r = l;
        run(*e, l, r);
        const double db = 20 * std::log10(goertzel(l, 30000, 12000, 2500, fs) / 0.5);
        const double want = MultibandImager::staticCurveDb((float) (20 * std::log10(0.5)), -30, 4);
        CHECK(db < -8.0 && db > want - 1.0, "band compression %.1f dB, curve says %.1f", db, want);
    }
    // imager: width 0 -> mono, width 200 -> side doubled
    v = neutral(); v[P_IMG_ON] = 1;
    for (int b = 0; b < kMbBands; ++b) v[mbParam(b, MB_WIDTH)] = 0;
    {
        std::unique_ptr<MasterEngine> e(make(v));
        auto l = pink(48000, 0.2f, 3), r = pink(48000, 0.2f, 9);
        run(*e, l, r);
        double diff = 0; for (size_t i = 10000; i < l.size(); ++i) diff = std::max(diff, (double) std::abs(l[i] - r[i]));
        CHECK(diff < 1e-4, "width 0 is not mono (%.5f)", diff);
    }
    for (int b = 0; b < kMbBands; ++b) v[mbParam(b, MB_WIDTH)] = 200;
    {
        std::unique_ptr<MasterEngine> e(make(v));
        auto l = sine(1000, fs, 48000, 0.2f), r = sine(1000, fs, 48000, 0.1f);
        run(*e, l, r);
        // in: mid 0.15, side 0.05 -> out side 0.1: L = 0.25, R = 0.05
        CHECK(std::abs(goertzel(l, 24000, 12000, 1000, fs) - 0.25) < 0.01 && std::abs(goertzel(r, 24000, 12000, 1000, fs) - 0.05) < 0.01, "width 200 %% does not double the side");
    }
}

static void testLimiter()
{
    const double fs = 48000;
    auto v = neutral(); v[P_LIM_ON] = 1; v[P_LIM_GAIN] = 15; v[P_LIM_CEILING] = -1;
    std::unique_ptr<MasterEngine> e(make(v));
    auto l = pink(fs * 4, 0.3f, 11), r = pink(fs * 4, 0.3f, 12);
    run(*e, l, r);
    const float tp = e->outTruePeak.load();
    CHECK(tp <= -0.9f, "true peak %.2f dBTP above the -1 dBTP ceiling", tp);
    CHECK(e->outIntegrated.load() > -16, "limiter gain did not raise loudness (%.1f LUFS)", e->outIntegrated.load());
    CHECK(e->limiterGr.load() < -0.5f, "no gain reduction reported");
}

static void testLoudnessMeter()
{
    const double fs = 48000;
    auto v = neutral();
    std::unique_ptr<MasterEngine> e(make(v));
    auto l = sine(1000, fs, (size_t) fs * 5, 0.1f), r = l;
    run(*e, l, r);
    // 1 kHz sine at -20 dBFS peak in both channels: -20 - 3.01 + 3.01 - 0.691 + K-weighting at 1 kHz (~+0.7) = about -20 LUFS
    const float lufs = e->outIntegrated.load();
    CHECK(std::abs(lufs - (-20.0f)) < 0.8f, "integrated loudness %.2f, expected about -20", lufs);
}

static void testAnalyzer()
{
    const double fs = 48000;
    // pink noise: roughly flat in third octaves (100 Hz .. 10 kHz)
    auto pl = pink(fs * 6, 0.2f, 5), pr = pink(fs * 6, 0.2f, 6);
    auto s = analyseBuffer(pl.data(), pr.data(), (int) pl.size(), fs);
    CHECK(s.valid, "analysis not valid");
    double mn = 1e9, mx = -1e9;
    for (int b = 5; b <= 26; ++b) { mn = std::min(mn, (double) s.bandDb[b]); mx = std::max(mx, (double) s.bandDb[b]); }
    CHECK(mx - mn < 4.0, "pink noise not flat in third octaves (spread %.1f dB)", mx - mn);
    CHECK(s.width[1] > 0.7f, "uncorrelated noise should be wide (%.2f)", s.width[1]);
    // white noise rises ~3 dB per octave
    auto wl = white(fs * 4, 0.2f), wr = white(fs * 4, 0.2f, 99);
    auto ws = analyseBuffer(wl.data(), wr.data(), (int) wl.size(), fs);
    const double slope = (ws.bandDb[26] - ws.bandDb[11]) / 5.0;
    CHECK(slope > 2.3 && slope < 3.7, "white noise slope %.2f dB/oct", slope);
    // mono material has no width
    auto ms = analyseBuffer(pl.data(), pl.data(), (int) pl.size(), fs);
    CHECK(ms.width[2] < 0.01f && ms.lowMonoCorrelation > 0.99f, "mono material reported as wide");
    // resonant peaks
    auto tl = pl;
    for (size_t i = 0; i < tl.size(); ++i) tl[i] += 0.1f * (float) (std::sin(2 * kPi * 2500 * i / fs) + std::sin(2 * kPi * 5200 * i / fs) + std::sin(2 * kPi * 900 * i / fs));
    auto ts = analyseBuffer(tl.data(), tl.data(), (int) tl.size(), fs);
    std::printf("  peakiness: pink %.2f, with tones %.2f, white %.2f\n", s.peakiness, ts.peakiness, ws.peakiness);
    CHECK(ts.peakiness > s.peakiness + 1.0f, "resonances not detected (%.2f vs %.2f)", ts.peakiness, s.peakiness);
    // onsets: a click every 250 ms
    std::vector<float> c((size_t) fs * 6, 0.0f);
    auto cn = white(c.size(), 0.002f);
    for (size_t i = 0; i < c.size(); ++i) { c[i] = cn[i]; if (i % 12000 < 400) c[i] += 0.5f * (float) std::exp(-(double) (i % 12000) / 80.0) * cn[(i * 7) % cn.size()] * 300.0f; }
    auto cs = analyseBuffer(c.data(), c.data(), (int) c.size(), fs);
    CHECK(cs.onsetsPerSec > 2.5f && cs.onsetsPerSec < 5.5f, "onset rate %.2f, expected about 4", cs.onsetsPerSec);
    // loudness of a -20 dBFS sine
    auto sl = sine(1000, fs, (size_t) fs * 4, 0.1f);
    auto ss = analyseBuffer(sl.data(), sl.data(), (int) sl.size(), fs);
    CHECK(std::abs(ss.lufs + 20.0f) < 0.8f, "analysis loudness %.2f", ss.lufs);
}

static float valueOf(const Suggestion& s, int idx, float def = -999)
{
    float v = def;
    for (const auto& kv : s.values) if (kv.first == idx) v = kv.second;
    return v;
}

static void testAssistantMaster()
{
    const double fs = 48000;
    auto cur = defaultValues();
    cur[P_GENRE] = 0; cur[P_TARGET] = -14; cur[P_AMOUNT] = 100;
    // bass-heavy, quiet, narrow-in-the-highs mix
    auto l = pink(fs * 8, 0.05f, 21), r = pink(fs * 8, 0.05f, 22);
    auto lb = lowpassed(pink(fs * 8, 0.25f, 23), 120, fs);
    for (size_t i = 0; i < l.size(); ++i) { const float m = 0.5f * (l[i] + r[i]); l[i] = 0.8f * m + 0.2f * l[i] + lb[i]; r[i] = 0.8f * m + 0.2f * r[i] + lb[i]; }
    auto h = analyseBuffer(l.data(), r.data(), (int) l.size(), fs);
    auto s = suggest(h, cur, nullptr);
    CHECK(!s.notes.empty() && !s.headline.empty(), "no notes");
    CHECK(valueOf(s, eqParam(0, EQ_GAIN)) < -1.5f, "bass-heavy mix: low shelf %.1f, expected a cut", valueOf(s, eqParam(0, EQ_GAIN)));
    const float g = valueOf(s, P_LIM_GAIN);
    CHECK(std::abs(g - std::clamp(-14.0f - h.lufs, 0.0f, 18.0f)) < 0.2f, "limiter gain %.1f for a %.1f LUFS mix", g, h.lufs);
    CHECK(valueOf(s, P_LIM_ON) == 1, "limiter not on in master mode");
    // amount 0 changes nothing tonal
    cur[P_AMOUNT] = 0;
    auto s0 = suggest(h, cur, nullptr);
    for (int b = 0; b < kEqBands; ++b) CHECK(std::abs(valueOf(s0, eqParam(b, EQ_GAIN), 0)) < 0.01f, "amount 0 still moves EQ band %d", b);
    for (const auto& n : s.notes) std::printf("  note: %s\n", n.c_str());

    // reference: a brighter reference asks for more top end
    cur[P_AMOUNT] = 100; cur[P_GENRE] = (float) genreNames().size() - 1;
    auto bright = highpassed(pink(fs * 6, 0.2f, 31), 3000, fs, 2);
    auto refL = pink(fs * 6, 0.1f, 32);
    for (size_t i = 0; i < refL.size(); ++i) refL[i] += bright[i];
    auto ref = analyseBuffer(refL.data(), refL.data(), (int) refL.size(), fs);
    auto plain = pink(fs * 6, 0.1f, 33);
    auto hp = analyseBuffer(plain.data(), plain.data(), (int) plain.size(), fs);
    auto sr = suggest(hp, cur, &ref);
    CHECK(valueOf(sr, eqParam(5, EQ_GAIN)) > 1.5f, "darker than the reference but no high shelf boost (%.1f)", valueOf(sr, eqParam(5, EQ_GAIN)));
    auto none = suggest(hp, cur, nullptr);
    CHECK(none.values.empty(), "reference target without a reference should not change anything");
}

static void testAssistantMix()
{
    const double fs = 48000;
    auto cur = defaultValues();
    cur[P_MODE] = MODE_Mix; cur[P_AMOUNT] = 100;
    // bass: low-passed noise with a note-like envelope
    auto b = lowpassed(pink(fs * 6, 0.4f, 41), 180, fs, 4);
    b = highpassed(b, 35, fs, 2);
    auto bs = analyseBuffer(b.data(), b.data(), (int) b.size(), fs);
    float conf = 0;
    const int t = detectTrackType(bs, conf);
    CHECK(t == T_Bass, "bass detected as %s", trackTypeName(t));
    auto s = suggest(bs, cur, nullptr);
    CHECK(valueOf(s, P_LIM_ON) == 0, "mix mode should not switch on the limiter for bass");
    CHECK(valueOf(s, mbParam(0, MB_WIDTH)) == 0, "bass low band not made mono");
    // a stereo full mix
    auto fl = pink(fs * 6, 0.2f, 51), fr = pink(fs * 6, 0.2f, 52);
    for (size_t i = 0; i < fl.size(); ++i) { const float m = 0.5f * (fl[i] + fr[i]); fl[i] = 0.6f * m + 0.4f * fl[i]; fr[i] = 0.6f * m + 0.4f * fr[i]; }
    auto fsx = analyseBuffer(fl.data(), fr.data(), (int) fl.size(), fs);
    const int tf = detectTrackType(fsx, conf);
    CHECK(tf == T_FullMix, "full mix detected as %s", trackTypeName(tf));
    // vocal-ish: band-limited noise with formant peaks and syllable gating
    auto vo = highpassed(lowpassed(pink(fs * 6, 0.3f, 61), 6000, fs, 4), 180, fs, 4);
    Biquad f1, f2; f1.peak(700, 3, 6, fs); f2.peak(2500, 3, 6, fs);
    for (size_t i = 0; i < vo.size(); ++i) { vo[i] = f2.process(f1.process(vo[i])); vo[i] *= (i / 9600) % 3 == 2 ? 0.05f : 1.0f; }
    auto vs = analyseBuffer(vo.data(), vo.data(), (int) vo.size(), fs);
    const int tv = detectTrackType(vs, conf);
    std::printf("  vocal-like test signal detected as %s (%.0f %%)\n", trackTypeName(tv), conf * 100);
    CHECK(tv == T_Vocal || tv == T_Synth || tv == T_ElectricGuitar || tv == T_AcousticGuitar, "vocal-like signal detected as %s", trackTypeName(tv));
}

static void testLearnThroughEngine()
{
    const double fs = 48000;
    auto v = neutral();
    std::unique_ptr<MasterEngine> e(make(v));
    e->startLearning();
    auto l = pink(fs * 3, 0.2f, 71), r = pink(fs * 3, 0.2f, 72);
    run(*e, l, r);
    CHECK(e->learnState() == MasterEngine::L_Running, "not learning");
    CHECK(std::abs(e->learnSeconds() - 3.0) < 0.05, "learn time %.2f", e->learnSeconds());
    e->stopLearning();
    std::vector<float> a(256, 0.0f), b(256, 0.0f);
    e->process(a.data(), b.data(), 256);
    CHECK(e->learnState() == MasterEngine::L_Done, "learn did not finish");
    CHECK(e->learnedStats().valid && e->learnedStats().lufs > -40, "learned stats invalid");
    e->acknowledgeLearned();
    CHECK(e->learnState() == MasterEngine::L_Idle, "learn not acknowledged");
}

static void testBlockSizesAndMono()
{
    auto v = defaultValues();
    v[P_RES_ON] = 1; v[P_AEQ_ON] = 1; v[P_MB_ON] = 1; v[P_IMG_ON] = 1; v[P_LIM_GAIN] = 6;
    std::unique_ptr<MasterEngine> a(make(v, 48000, 512)), b(make(v, 48000, 512));
    auto x = pink(96000, 0.3f, 81), y = pink(96000, 0.3f, 82);
    auto la = x, ra = y, lb = x, rb = y;
    run(*a, la, ra, 512);
    size_t i = 0; int k = 0; const int sizes[] = { 1, 7, 64, 513, 1100, 3, 128 };
    while (i < lb.size()) { const int n = (int) std::min<size_t>((size_t) sizes[k++ % 7], lb.size() - i); b->process(lb.data() + i, rb.data() + i, n); i += (size_t) n; }
    double err = 0; for (size_t j = 0; j < la.size(); ++j) err = std::max(err, (double) std::abs(la[j] - lb[j]));
    CHECK(err < 1e-3, "output depends on the block size (%.5f)", err);

    std::unique_ptr<MasterEngine> m(make(v));
    auto mx = pink(48000, 0.3f);
    for (size_t j = 0; j < mx.size(); j += 256) { const int nn = (int) std::min<size_t>(256, mx.size() - j); m->process(mx.data() + j, mx.data() + j, nn); }
    CHECK(allFinite(mx) && rms(mx, 20000, 20000) > 1e-3, "mono in/out path broken");
}

static void testPresetsAndFuzz()
{
    for (const auto& pr : factoryPresets())
        for (const auto& kv : pr.values) CHECK(paramIndex(kv.first) >= 0, "preset %s: unknown parameter %s", pr.name.c_str(), kv.first.c_str());
    for (const auto& pr : factoryPresets())
    {
        std::unique_ptr<MasterEngine> e(make(presetValues(pr)));
        auto l = pink(96000, 0.3f, 91), r = pink(96000, 0.3f, 92);
        run(*e, l, r, 512);
        CHECK(allFinite(l) && allFinite(r), "preset %s not finite", pr.name.c_str());
        CHECK(peakAbs(l) < 1.2, "preset %s too hot: %.2f", pr.name.c_str(), peakAbs(l));
        CHECK(rms(l, 0, l.size()) > 1e-3, "preset %s silent", pr.name.c_str());
    }
    Rng rng; rng.s = 4242;
    const auto& defs = paramDefs();
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int trial = 0; trial < 5; ++trial)
        {
            std::vector<float> v(defs.size());
            for (size_t i = 0; i < defs.size(); ++i)
            {
                const float u = 0.5f + 0.5f * rng.next();
                v[i] = defs[i].kind == ParamKind::Float ? defs[i].min + u * (defs[i].max - defs[i].min) : std::round(defs[i].min + u * (defs[i].max - defs[i].min));
            }
            std::unique_ptr<MasterEngine> e(make(v, fs));
            auto l = pink((size_t) (fs * 0.7), 1.0f, (uint32_t) trial + 1), r = white((size_t) (fs * 0.7), 0.8f, (uint32_t) trial + 9);
            run(*e, l, r, 300);
            CHECK(allFinite(l) && allFinite(r) && peakAbs(l) < 30, "fuzz trial %d at %.0f Hz out of range (%.2f)", trial, fs, peakAbs(l));
        }
}

// Jumping an EQ band gain / frequency between blocks must glide, not step (no zipper on automation).
static void testEqSmoothing()
{
    const double fs = 48000;
    auto run = [&](bool jumpFreq)
    {
        ParamEq eq; eq.prepare(fs);
        EqParams p; p.gain[2] = 0; p.freq[2] = 600; p.q[2] = 1.0f;
        auto l = sine(600, fs, 128 * 188, 0.5f), r = l;
        float prev = 0, mx = 0;
        for (size_t pos = 0, blk = 0; pos < l.size(); pos += 128, ++blk)
        {
            const bool hi = (blk / 20) % 2 == 1;
            if (jumpFreq) { p.gain[2] = 12; p.freq[2] = hi ? 3000.f : 600.f; }
            else p.gain[2] = hi ? 12.f : 0.f;
            eq.process(l.data() + pos, r.data() + pos, 128, p);
            for (size_t i = pos; i < pos + 128; ++i) { if (pos > 2400) mx = std::max(mx, std::abs(l[i] - prev)); prev = l[i]; }
        }
        return mx;
    };
    // a 600 Hz sine at 0.5 (+12 dB -> 2.0) moves at most ~0.16 per sample; a coefficient step jumps far more
    const float g = run(false), f = run(true);
    CHECK(g < 0.25f, "EQ gain automation steps by %.3f per sample", g);
    CHECK(f < 0.25f, "EQ frequency automation steps by %.3f per sample", f);
}

int main()
{
    testEqSmoothing();
    testLatencyAndNull();
    testResonance();
    testAutoEq();
    testEq();
    testMultiband();
    testLimiter();
    testLoudnessMeter();
    testAnalyzer();
    testAssistantMaster();
    testAssistantMix();
    testLearnThroughEngine();
    testBlockSizesAndMono();
    testPresetsAndFuzz();
    if (failures == 0) std::printf("All Mix and Master Assistant engine tests passed.\n");
    else std::printf("%d failure(s).\n", failures);
    return failures == 0 ? 0 : 1;
}
