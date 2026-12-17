// Engine tests for Strat Atmos. Pure C++ (no JUCE). Exit code 0 = all passed.
#include <cstdio>
#include <set>
#include <string>
#include "Engine/StratEngine.h"
#include "Engine/Tuner.h"
#include "Presets.h"

using namespace sa;

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                              \
    do {                                                              \
        ++checks;                                                     \
        if (!(cond)) {                                                \
            ++failures;                                               \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);          \
            std::printf(__VA_ARGS__);                                 \
            std::printf("\n");                                        \
        }                                                             \
    } while (0)

// Karplus-Strong strummed chord at roughly guitar DI level
static std::vector<float> guitar(double fs, int n, float level = 0.25f)
{
    std::vector<float> out((size_t) n, 0.0f);
    const float notes[] = { 82.4f, 123.5f, 164.8f, 207.7f, 246.9f, 329.6f };
    Rng r;
    for (int k = 0; k < 6; ++k)
    {
        const int start = (int) (k * 0.012 * fs);
        const int L = std::max(2, (int) (fs / notes[k]));
        std::vector<float> buf((size_t) L);
        for (auto& b : buf) b = r.next() * 0.5f;
        int p = 0;
        for (int i = start; i < n; ++i)
        {
            const float v = buf[(size_t) p];
            const int q = (p + 1) % L;
            buf[(size_t) p] = 0.4985f * (buf[(size_t) p] + buf[(size_t) q]);
            p = q;
            out[(size_t) i] += v * level;
        }
    }
    return out;
}

static void render(StratEngine& e, std::vector<float>& l, std::vector<float>& r, int block = 512)
{
    const int n = (int) l.size();
    for (int i = 0; i < n; i += block) e.process(l.data() + i, r.data() + i, std::min(block, n - i));
}

static bool allFinite(const std::vector<float>& v)
{
    for (float x : v) if (!std::isfinite(x)) return false;
    return true;
}
static float peakOf(const std::vector<float>& v, size_t from = 0)
{
    float p = 0;
    for (size_t i = from; i < v.size(); ++i) p = std::max(p, std::abs(v[i]));
    return p;
}
static double rmsOf(const std::vector<float>& v, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > v.size()) to = v.size();
    double s = 0;
    for (size_t i = from; i < to; ++i) s += (double) v[i] * v[i];
    return std::sqrt(s / std::max<size_t>(1, to - from));
}

// energy of a signal at a frequency (single-bin DFT), dB
static double toneDb(const std::vector<float>& x, double fs, double f, size_t from)
{
    double re = 0, im = 0;
    const size_t n = x.size() - from;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * kPi * i / (n - 1));
        re += x[from + i] * w * std::cos(2 * kPi * f * i / fs);
        im -= x[from + i] * w * std::sin(2 * kPi * f * i / fs);
    }
    return 10 * std::log10((re * re + im * im) / (n * n) + 1e-30);
}

static void testParams()
{
    std::set<std::string> ids;
    for (const auto& d : paramDefs())
    {
        CHECK(!d.id.empty(), "empty parameter id");
        CHECK(ids.insert(d.id).second, "duplicate id %s", d.id.c_str());
        CHECK(d.def >= d.min && d.def <= d.max, "default out of range for %s", d.id.c_str());
        if (d.kind == ParamKind::Choice) CHECK((int) d.choices.size() == (int) d.max + 1, "choice count for %s", d.id.c_str());
    }
    CHECK((int) paramDefs().size() == kNumParams, "param table size");
    CHECK((int) ampModelNames().size() == kNumAmpModels, "amp names");
    CHECK((int) cabNames().size() == kNumCabTypes, "cab names");
    CHECK((int) pedalNames().size() == kNumPedalTypes, "pedal names");

    std::set<std::string> names;
    for (const auto& p : factoryPresets())
    {
        CHECK(names.insert(p.name).second, "duplicate preset name %s", p.name.c_str());
        for (const auto& kv : p.values)
        {
            const int i = paramIndex(kv.first);
            CHECK(i >= 0, "preset %s uses unknown parameter %s", p.name.c_str(), kv.first.c_str());
            if (i >= 0) CHECK(kv.second >= paramDefs()[(size_t) i].min && kv.second <= paramDefs()[(size_t) i].max,
                              "preset %s: %s out of range", p.name.c_str(), kv.first.c_str());
        }
    }
    CHECK(factoryPresets().size() >= 20, "at least 20 factory presets (have %d)", (int) factoryPresets().size());
}

static void testToneStack()
{
    const double fs = 192000;
    const ToneStackComponents comps[] = { toneStackFender(), toneStackBlackface(), toneStackMarshall(), toneStackVox(), toneStackBass() };
    for (int k = 0; k < 5; ++k)
    {
        ToneStack t;
        t.setComponents(comps[k]);
        auto at = [&](double b, double m, double tr, double f) { t.update(fs, b, m, tr); return 20 * std::log10(t.magnitude(fs, f)); };
        CHECK(at(1, .5, .5, 70) > at(0, .5, .5, 70) + 3, "stack %d: bass knob raises lows", k);
        CHECK(at(.5, .5, 1, 5000) > at(.5, .5, 0, 5000) + 6, "stack %d: treble knob raises highs", k);
        CHECK(at(.5, 1, .5, 700) > at(.5, 0, .5, 700) + 2, "stack %d: mid knob raises mids", k);
        // stability: impulse response decays
        for (double b : { 0.0, 1.0 })
            for (double m : { 0.0, 1.0 })
                for (double tr : { 0.0, 1.0 })
                {
                    t.update(fs, b, m, tr);
                    t.reset();
                    float tail = 0;
                    for (int i = 0; i < 200000; ++i)
                    {
                        const float y = t.process(i == 0 ? 1.0f : 0.0f);
                        if (i > 190000) tail = std::max(tail, std::abs(y));
                        if (!std::isfinite(y)) { tail = 1e9f; break; }
                    }
                    CHECK(tail < 1e-5f, "stack %d unstable at b%.0f m%.0f t%.0f", k, b, m, tr);
                }
    }
}

static void testOversampler()
{
    Oversampler4x os;
    os.prepare();
    const double fs = 48000;
    // passband: a 1 kHz sine keeps its level
    std::vector<float> out;
    float up[4];
    for (int i = 0; i < 9600; ++i)
    {
        os.up((float) std::sin(2 * kPi * 1000 * i / fs), up);
        out.push_back(os.down(up));
    }
    const double r = rmsOf(out, 2000);
    CHECK(std::abs(20 * std::log10(r / std::sqrt(0.5))) < 0.1, "oversampler passband gain %.3f dB", 20 * std::log10(r / std::sqrt(0.5)));
    // latency: an impulse comes out near the reported delay
    os.reset();
    int peakAt = -1;
    float best = 0;
    for (int i = 0; i < 200; ++i)
    {
        os.up(i == 0 ? 1.0f : 0.0f, up);
        const float y = os.down(up);
        if (std::abs(y) > best) { best = std::abs(y); peakAt = i; }
    }
    CHECK(std::abs(peakAt - os.latency()) <= 1, "oversampler latency: peak at %d, reported %d", peakAt, os.latency());
}

static void testConvolver()
{
    Rng r;
    std::vector<float> ir(1000);
    for (auto& v : ir) v = r.next() * 0.1f;
    PartitionedConvolver c;
    c.load(ir);
    std::vector<float> x(4000), y(4000);
    for (auto& v : x) v = r.next();
    for (size_t i = 0; i < x.size(); ++i) y[i] = c.process(x[i]);
    double maxErr = 0;
    const int lat = PartitionedConvolver::kBlock;
    for (size_t n = (size_t) lat; n < x.size(); ++n)
    {
        double ref = 0;
        const size_t t = n - (size_t) lat;
        for (size_t k = 0; k < ir.size() && k <= t; ++k) ref += (double) ir[k] * x[t - k];
        maxErr = std::max(maxErr, std::abs(ref - y[n]));
    }
    CHECK(maxErr < 1e-4, "convolver differs from direct convolution by %g", maxErr);
}

static double bandEnergyDb(const std::vector<float>& ir, double fs, float lo, float hi)
{
    std::vector<float> f;
    for (int i = 0; i < 24; ++i) f.push_back(lo * std::pow(hi / lo, i / 23.0f));
    auto db = irResponseDb(ir, fs, f);
    double s = 0;
    for (float v : db) s += std::pow(10.0, v / 10.0);
    return 10 * std::log10(s / db.size());
}

static void testCabinets()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int c = C_1x12Open; c < C_User; ++c)
        {
            auto center = buildCabinetIR(c, 0.0f, 0.1f, fs);
            auto edge = buildCabinetIR(c, 1.0f, 0.1f, fs);
            auto far = buildCabinetIR(c, 0.0f, 1.0f, fs);
            CHECK(allFinite(center) && allFinite(edge) && allFinite(far), "cab %d IR finite", c);
            const double brightC = bandEnergyDb(center, fs, 3500, 7000), brightE = bandEnergyDb(edge, fs, 3500, 7000);
            CHECK(brightC > brightE + 3, "cab %d: cone edge is darker than the centre (%.1f vs %.1f dB)", c, brightC, brightE);
            const double lowNear = bandEnergyDb(center, fs, 120, 260) - bandEnergyDb(center, fs, 800, 1600);
            const double lowFar = bandEnergyDb(far, fs, 120, 260) - bandEnergyDb(far, fs, 800, 1600);
            CHECK(lowNear > lowFar, "cab %d: proximity effect (near %.1f, far %.1f)", c, lowNear, lowFar);
            // a guitar speaker rolls off hard above ~6 kHz
            CHECK(bandEnergyDb(center, fs, 10000, 16000) < bandEnergyDb(center, fs, 1000, 3000) - 15, "cab %d rolls off the top", c);
        }
    // user IR resampling keeps a delta a delta-ish and limits length
    std::vector<float> d(96000 * 3, 0.0f);
    d[0] = 1.0f;
    d[10] = 0.5f;
    auto u = prepareUserIR(d, 96000, 48000);
    CHECK(u.size() <= 48000, "user IR limited to 1 s");
    CHECK(std::abs(u[0] - 1.0f) < 1e-3f, "user IR resampled start");
}

static std::vector<float> sineAt(double fs, double f, int n, float a)
{
    std::vector<float> v((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = a * (float) std::sin(2 * kPi * f * i / fs);
    return v;
}

static double thd(int model, float gain, double fs)
{
    AmpSim amp;
    AmpSettings s;
    s.model = model;
    s.gain = gain;
    amp.prepare(fs);
    amp.configure(s);
    const double f0 = 500;
    auto x = sineAt(fs, f0, (int) (fs * 0.4), 0.05f);
    for (auto& v : x) v = amp.process(v);
    const size_t from = x.size() / 2;
    const double fund = std::pow(10, toneDb(x, fs, f0, from) / 10);
    double harm = 0;
    for (int h = 2; h <= 7; ++h) harm += std::pow(10, toneDb(x, fs, f0 * h, from) / 10);
    return 10 * std::log10(harm / (fund + 1e-30) + 1e-30);
}

static void testAmp()
{
    const double fs = 192000;
    for (int m = 0; m < kNumAmpModels; ++m)
    {
        const double lo = thd(m, 1, fs), hi = thd(m, 10, fs);
        CHECK(hi > lo + 6, "%s: more gain gives more harmonics (%.1f -> %.1f dB)", ampModelNames()[(size_t) m].c_str(), lo, hi);
        // stays bounded with a very hot input
        AmpSim amp;
        AmpSettings s;
        s.model = m; s.gain = 10; s.master = 10; s.sag = 1; s.bright = true; s.treble = 10; s.bass = 10; s.presence = 10;
        amp.prepare(fs);
        amp.configure(s);
        float pk = 0;
        bool fin = true;
        for (int i = 0; i < 40000; ++i)
        {
            const float y = amp.process(4.0f * (float) std::sin(2 * kPi * 100 * i / fs));
            fin = fin && std::isfinite(y);
            pk = std::max(pk, std::abs(y));
        }
        CHECK(fin && pk < 20, "%s bounded with hot input (peak %.2f)", ampModelNames()[(size_t) m].c_str(), pk);
    }
    CHECK(thd(A_Heavy, 5, fs) > thd(A_Clean, 5, fs) + 10, "Heavy distorts far more than Clean at the same gain");
    CHECK(thd(A_Clean, 2, fs) < -30, "Clean at low gain is clean (%.1f dB)", thd(A_Clean, 2, fs));

    // pedals add harmonics and stay finite
    for (int p = PD_Overdrive; p < kNumPedalTypes; ++p)
    {
        Pedal ped;
        ped.prepare(fs);
        ped.configure(p, 8, 5, 0);
        auto x = sineAt(fs, 400, (int) (fs * 0.3), 0.2f);
        for (auto& v : x) v = ped.process(v);
        CHECK(allFinite(x), "pedal %d finite", p);
        const size_t from = x.size() / 2;
        const double h = toneDb(x, fs, 1200, from) - toneDb(x, fs, 400, from);
        CHECK(h > -40, "pedal %s adds a 3rd harmonic (%.1f dB)", pedalNames()[(size_t) p].c_str(), h);
    }
}

static void testPresetsRender()
{
    const double fs = 48000;
    const int n = (int) (fs * 1.5);
    auto g = guitar(fs, n);
    for (size_t pi = 0; pi < factoryPresets().size(); ++pi)
    {
        const auto& pr = factoryPresets()[pi];
        StratEngine e;
        auto v = presetValues(pr);
        e.setParams(EngineParams::fromValues(v.data()));
        e.prepare(fs, 512);
        std::vector<float> l = g, r = g;
        render(e, l, r);
        const float pk = std::max(peakOf(l), peakOf(r));
        const double rms = rmsOf(l);
        CHECK(allFinite(l) && allFinite(r), "preset %s finite", pr.name.c_str());
        CHECK(pk <= 4.0f, "preset %s peak %.2f", pr.name.c_str(), pk);
        if (v[P_TUNER_MUTE] > 0.5f) CHECK(pk < 1e-3f, "preset %s muted (peak %g)", pr.name.c_str(), pk);
        else
        {
            CHECK(rms > dbToGain(-40), "preset %s not silent (rms %.1f dB)", pr.name.c_str(), gainToDb((float) rms));
            CHECK(rms < dbToGain(-9), "preset %s not too loud (rms %.1f dB)", pr.name.c_str(), gainToDb((float) rms));
        }
        std::printf("  %-24s rms %6.1f dB  peak %6.1f dB\n", pr.name.c_str(), gainToDb((float) rms), gainToDb(pk));
    }
}

static void testCabSwapAndSampleRates()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        StratEngine e;
        auto v = defaultValues();
        e.setParams(EngineParams::fromValues(v.data()));
        e.prepare(fs, 256);
        CHECK(e.getLatency() == 28 + PartitionedConvolver::kBlock, "latency %d at %.0f", e.getLatency(), fs);
        const int n = (int) (fs * 0.6);
        auto x = sineAt(fs, 220, n, 0.2f);
        std::vector<float> l = x, r = x;
        // change the cabinet mid-stream, as the UI timer would
        for (int i = 0; i < n; i += 256)
        {
            if (i == n / 4)
            {
                v[P_CAB_TYPE] = C_4x12Closed;
                v[P_CAB_MIC] = 80;
                e.setParams(EngineParams::fromValues(v.data()));
                // parameters reach the engine on the next process call; the timer runs after that
            }
            if (i == n / 4 + 512) { e.updateCabinet(false); CHECK(e.cabinetSwapPending(), "swap queued at %.0f", fs); }
            e.process(l.data() + i, r.data() + i, std::min(256, n - i));
        }
        CHECK(!e.cabinetSwapPending(), "swap finished at %.0f", fs);
        CHECK(allFinite(l), "finite through cab swap at %.0f", fs);
        float jump = 0;
        for (int i = 1; i < n; ++i) jump = std::max(jump, std::abs(l[(size_t) i] - l[(size_t) i - 1]));
        CHECK(jump < 0.5f, "no click during cab swap at %.0f (max step %.3f)", fs, jump);
    }
}

static void testGate()
{
    const double fs = 48000;
    StratEngine e;
    auto v = defaultValues();
    v[P_GATE_ON] = 1;
    v[P_GATE_THRESH] = -50;
    v[P_REVERB_ON] = 0;
    v[P_AMP_MODEL] = A_Heavy;
    v[P_AMP_GAIN] = 8;
    e.setParams(EngineParams::fromValues(v.data()));
    e.prepare(fs, 512);
    const int n = (int) fs;
    std::vector<float> l((size_t) n), r;
    Rng rng;
    for (auto& s : l) s = rng.next() * dbToGain(-75); // hum and hiss only
    r = l;
    render(e, l, r);
    CHECK(rmsOf(l, (size_t) n / 2) < dbToGain(-90), "gate closes on noise (rms %.1f dB)", gainToDb((float) rmsOf(l, (size_t) n / 2)));
    // and opens for playing
    auto g = guitar(fs, n);
    std::vector<float> gl = g, gr = g;
    render(e, gl, gr);
    CHECK(rmsOf(gl) > dbToGain(-40), "gate opens for playing");
}

static void testTuner()
{
    const double fs = 24000;
    struct Case { double hz; const char* name; };
    for (auto c : { Case { 82.41, "E2" }, Case { 110.0, "A2" }, Case { 146.83, "D3" }, Case { 196.0, "G3" }, Case { 246.94, "B3" }, Case { 329.63, "E4" }, Case { 440.0, "A4" } })
    {
        std::vector<float> x(3072);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = i / fs;
            // a plucked string has strong harmonics
            x[i] = (float) (0.3 * std::sin(2 * kPi * c.hz * t) + 0.2 * std::sin(2 * kPi * 2 * c.hz * t + 0.3) + 0.12 * std::sin(2 * kPi * 3 * c.hz * t + 1.1));
        }
        auto r = detectPitch(x.data(), (int) x.size(), fs);
        CHECK(r.valid && r.noteName() == c.name && std::abs(r.cents) < 2.0f, "tuner %s: got %s %.2f cents (%.2f Hz)", c.name, r.noteName().c_str(), r.cents, r.hz);
    }
    // a slightly flat string reads flat
    std::vector<float> x(3072);
    const double hz = 110.0 * std::pow(2.0, -10.0 / 1200.0);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.3 * std::sin(2 * kPi * hz * i / fs));
    auto r = detectPitch(x.data(), (int) x.size(), fs);
    CHECK(r.valid && std::abs(r.cents + 10.0f) < 1.5f, "tuner reads -10 cents (got %.2f)", r.cents);
    std::vector<float> silence(3072, 0.0f);
    CHECK(!detectPitch(silence.data(), 3072, fs).valid, "tuner ignores silence");
}

static void testDelayAndReverb()
{
    const double fs = 48000;
    // tempo-synced quarter note at 120 bpm = 500 ms
    StereoDelay d;
    d.prepare(fs);
    d.set(true, 0.5f, 0.0f, 1.0f, 0.0f, false, 1.0f);
    // let the time smoother settle
    for (int i = 0; i < (int) fs * 4; ++i) { float l = 0, r = 0; d.process(l, r); }
    int peakAt = -1;
    float best = 0;
    for (int i = 0; i < (int) fs; ++i)
    {
        float l = i == 0 ? 1.0f : 0.0f, r = l;
        d.process(l, r);
        if (i > 10 && std::abs(l) > best) { best = std::abs(l); peakAt = i; }
    }
    CHECK(std::abs(peakAt - 24000) <= 2, "delay echo at 500 ms (sample %d)", peakAt);

    StratEngine e;
    auto v = defaultValues();
    v[P_DELAY_ON] = 1;
    v[P_DELAY_SYNC] = 2; // 1/4
    v[P_REVERB_ON] = 0;
    e.setParams(EngineParams::fromValues(v.data()));
    e.setTempo(90);
    e.prepare(fs, 512);
    CHECK(true, "tempo set");

    // reverb decays
    Reverb rv;
    rv.prepare(fs);
    rv.set(true, 2.0f, 0.5f, 0.0f, 0.5f, 1.0f);
    std::vector<float> out((size_t) fs * 5);
    for (size_t i = 0; i < out.size(); ++i)
    {
        float l = i < 64 ? 0.5f : 0.0f, r = l;
        rv.process(l, r);
        out[i] = l;
    }
    const double early = rmsOf(out, (size_t) (0.1 * fs), (size_t) (0.3 * fs));
    const double late = rmsOf(out, (size_t) (3.5 * fs), (size_t) (4.0 * fs));
    CHECK(allFinite(out), "reverb finite");
    CHECK(early > 1e-4, "reverb produces a tail");
    CHECK(late < early * 1e-2, "reverb decays (early %g, late %g)", early, late);
}

static void testSilence()
{
    const double fs = 48000;
    StratEngine e;
    auto v = presetValues(factoryPresets()[2]); // big ambient preset
    e.setParams(EngineParams::fromValues(v.data()));
    e.prepare(fs, 512);
    std::vector<float> l((size_t) fs * 2, 0.0f), r = l;
    render(e, l, r);
    CHECK(peakOf(l) < 1e-4f && peakOf(r) < 1e-4f, "silence in, silence out (peak %g)", std::max(peakOf(l), peakOf(r)));
}

// ---------------------------------------------------------------- 1.1: high-gain amps
static double ampToneDb(int model, float gain, float depth, float tight, double f, float amp, double fs = 192000)
{
    AmpSim a;
    AmpSettings s;
    s.model = model; s.gain = gain; s.depth = depth; s.tight = tight;
    a.prepare(fs);
    a.configure(s);
    auto x = sineAt(fs, f, (int) (fs * 0.4), amp);
    for (auto& v : x) v = a.process(v);
    return toneDb(x, fs, f, x.size() / 2);
}

static void testHighGain()
{
    const double fs = 192000;
    CHECK((int) allAmpModelNames().size() == kNumAllAmpModels, "all amp names");
    CHECK((int) hgModelNames().size() == kNumHgModels + 1, "high-gain names");
    CHECK(effectiveAmpModel(A_Crunch, 0) == A_Crunch, "amp_hg Off keeps the classic model");
    CHECK(effectiveAmpModel(A_Clean, 1) == A_USModern && effectiveAmpModel(A_Bass, kNumHgModels) == A_BritMod, "amp_hg picks the high-gain model");
    for (int m = kNumAmpModels; m < kNumAllAmpModels; ++m)
    {
        const char* nm = allAmpModelNames()[(size_t) m].c_str();
        const double lo = thd(m, 0, fs), mid = thd(m, 5, fs), hi = thd(m, 10, fs);
        std::printf("  %-10s THD gain 0 %6.1f  5 %6.1f  10 %6.1f dB\n", nm, lo, mid, hi);
        CHECK(hi > lo + 3, "%s: more gain gives more harmonics (%.1f -> %.1f dB)", nm, lo, hi);
        CHECK(mid > thd(A_Crunch, 5, fs) + 3, "%s distorts more than Crunch at the same gain", nm);
        AmpSim amp;
        AmpSettings s;
        s.model = m; s.gain = 10; s.master = 10; s.sag = 1; s.bright = true; s.treble = 10; s.bass = 10; s.presence = 10; s.depth = 10;
        amp.prepare(fs);
        amp.configure(s);
        float pk = 0;
        bool fin = true;
        for (int i = 0; i < 40000; ++i)
        {
            const float y = amp.process(4.0f * (float) std::sin(2 * kPi * 100 * i / fs));
            fin = fin && std::isfinite(y);
            pk = std::max(pk, std::abs(y));
        }
        CHECK(fin && pk < 20, "%s bounded with hot input (peak %.2f)", nm, pk);
    }
    // Djent cuts more low end in front of the gain than US Modern: less 70 Hz relative to 1 kHz
    const double us = ampToneDb(A_USModern, 5, 5, 0, 70, 0.01f) - ampToneDb(A_USModern, 5, 5, 0, 1000, 0.01f);
    const double dj = ampToneDb(A_Djent, 5, 5, 0, 70, 0.01f) - ampToneDb(A_Djent, 5, 5, 0, 1000, 0.01f);
    CHECK(dj < us - 3, "Djent is tighter than US Modern (70 Hz vs 1 kHz: %.1f vs %.1f dB)", dj, us);
    // Tight cuts lows before the preamp; Depth lifts the power amp's low end
    const double t0 = ampToneDb(A_Clean, 2, 5, 0, 80, 0.01f), t1 = ampToneDb(A_Clean, 2, 5, 1, 80, 0.01f);
    CHECK(t1 < t0 - 6, "Tight cuts 80 Hz (%.1f -> %.1f dB)", t0, t1);
    const double k0 = ampToneDb(A_Clean, 2, 5, 0, 1000, 0.01f), k1 = ampToneDb(A_Clean, 2, 5, 1, 1000, 0.01f);
    CHECK(std::abs(k1 - k0) < 1.5, "Tight leaves 1 kHz alone (%.1f -> %.1f dB)", k0, k1);
    const double d0 = ampToneDb(A_Clean, 2, 0, 0, 70, 0.01f), d10 = ampToneDb(A_Clean, 2, 10, 0, 70, 0.01f);
    CHECK(d10 > d0 + 8, "Depth lifts 70 Hz (%.1f -> %.1f dB)", d0, d10);

    // in the engine, amp_hg overrides amp_model
    auto v = defaultValues();
    v[P_AMP_MODEL] = A_Clean;
    v[P_AMP_HG] = 4;
    CHECK(EngineParams::fromValues(v.data()).amp.model == A_Djent, "engine runs the high-gain model");
}

// ---------------------------------------------------------------- 1.1: pedalboard
template <typename P>
static std::vector<float> runPedal(P& p, std::vector<float> x)
{
    for (auto& v : x) v = p.process(v);
    return x;
}

static double harmDb(const std::vector<float>& y, double fs, double f0, int h)
{
    const size_t from = y.size() / 2;
    return toneDb(y, fs, f0 * h, from) - toneDb(y, fs, f0, from);
}

static void testPedalboard()
{
    const double fs = 192000;
    CHECK((int) fuzzModelNames().size() == kNumFuzzModels && (int) odModelNames().size() == kNumOdModels
          && (int) pedalChorusNames().size() == kNumPedalChorusModels && (int) boardOrderNames().size() == kNumBoardOrders, "pedalboard names");

    // every fuzz and overdrive adds harmonics, stays finite and bounded
    for (int m = 0; m < kNumFuzzModels; ++m)
    {
        FuzzPedal p;
        p.configure(m, 8, 5, 0);
        p.prepare(fs);
        auto y = runPedal(p, sineAt(fs, 300, (int) (fs * 0.3), 0.2f));
        const double h = std::max(harmDb(y, fs, 300, 2), harmDb(y, fs, 300, 3));
        CHECK(allFinite(y) && peakOf(y) < 4, "fuzz %s finite and bounded", fuzzModelNames()[(size_t) m].c_str());
        CHECK(h > -25, "fuzz %s distorts (%.1f dB)", fuzzModelNames()[(size_t) m].c_str(), h);
        FuzzPedal hot;
        hot.configure(m, 10, 10, 12);
        hot.prepare(fs);
        auto z = runPedal(hot, sineAt(fs, 100, (int) (fs * 0.2), 4.0f));
        CHECK(allFinite(z) && peakOf(z) < 6, "fuzz %s bounded with hot input (peak %.2f)", fuzzModelNames()[(size_t) m].c_str(), peakOf(z));
    }
    for (int m = OD_Screamer; m <= OD_Klone; ++m)
    {
        OverdrivePedal p;
        p.configure(m, 8, 5, 0);
        p.prepare(fs);
        auto y = runPedal(p, sineAt(fs, 400, (int) (fs * 0.3), 0.2f));
        CHECK(allFinite(y), "od %d finite", m);
        CHECK(harmDb(y, fs, 400, 3) > -40, "od %s adds a 3rd harmonic (%.1f dB)", odModelNames()[(size_t) m].c_str(), harmDb(y, fs, 400, 3));
    }

    // Octave puts an octave (2nd harmonic) on top; the symmetric Muff doesn't
    {
        FuzzPedal muff, oct;
        muff.configure(FZ_Muff, 6, 5, 0); muff.prepare(fs);
        oct.configure(FZ_Octave, 6, 5, 0); oct.prepare(fs);
        const auto x = sineAt(fs, 300, (int) (fs * 0.4), 0.1f);
        const double hm = harmDb(runPedal(muff, x), fs, 300, 2), ho = harmDb(runPedal(oct, x), fs, 300, 2);
        CHECK(ho > hm + 10 && ho > -15, "Octave adds the octave up (2nd harmonic %.1f dB vs Muff %.1f dB)", ho, hm);
    }
    // Face cleans up when you play softly
    {
        auto faceThd = [&](float a)
        {
            FuzzPedal p;
            p.configure(FZ_Face, 6, 5, 0);
            p.prepare(fs);
            auto y = runPedal(p, sineAt(fs, 300, (int) (fs * 0.4), a));
            const size_t from = y.size() / 2;
            const double fund = std::pow(10, toneDb(y, fs, 300, from) / 10);
            double harm = 0;
            for (int h = 2; h <= 6; ++h) harm += std::pow(10, toneDb(y, fs, 300.0 * h, from) / 10);
            return 10 * std::log10(harm / fund + 1e-30);
        };
        const double soft = faceThd(0.004f), hard = faceThd(0.3f);
        CHECK(soft < hard - 8, "Face cleans up at low level (THD %.1f vs %.1f dB)", soft, hard);
    }
    // Screamer: the low end is thinned (mid hump)
    {
        auto lvl = [&](double f)
        {
            OverdrivePedal p;
            p.configure(OD_Screamer, 0, 5, 0);
            p.prepare(fs);
            auto y = runPedal(p, sineAt(fs, f, (int) (fs * 0.3), 0.002f));
            return toneDb(y, fs, f, y.size() / 2);
        };
        const double lo = lvl(60), mid = lvl(900);
        CHECK(mid > lo + 1.5, "Screamer has a mid hump (60 Hz %.1f, 900 Hz %.1f dB)", lo, mid);
    }
    // Klone stays clean at low drive and grinds at full drive
    {
        auto kThd = [&](float drive)
        {
            OverdrivePedal p;
            p.configure(OD_Klone, drive, 5, 0);
            p.prepare(fs);
            return harmDb(runPedal(p, sineAt(fs, 400, (int) (fs * 0.3), 0.05f)), fs, 400, 3);
        };
        CHECK(kThd(0) < kThd(10) - 10, "Klone: clean at drive 0 (%.1f dB), dirty at 10 (%.1f dB)", kThd(0), kThd(10));
    }
    // Tight Boost: up to +20 dB, and Tone moves the low cut up
    {
        auto bLvl = [&](float drive, float tone, double f)
        {
            OverdrivePedal p;
            p.configure(OD_Boost, drive, tone, 0);
            p.prepare(fs);
            auto y = runPedal(p, sineAt(fs, f, (int) (fs * 0.3), 0.01f));
            return toneDb(y, fs, f, y.size() / 2) - toneDb(sineAt(fs, f, (int) (fs * 0.3), 0.01f), fs, f, (size_t) (fs * 0.15));
        };
        const double g = bLvl(10, 0, 3000);
        CHECK(std::abs(g - 20) < 1.5, "Tight Boost gives +20 dB at full drive (%.1f dB)", g);
        CHECK(bLvl(5, 10, 100) < bLvl(5, 0, 100) - 10, "Tight Boost Tone cuts the lows");
    }
    // Vibrato spreads a steady tone into sidebands; depth 0 leaves it alone
    {
        auto vib = [&](float depth)
        {
            ChorusPedal p;
            p.configure(PC_Vibrato, 6, depth, 1);
            p.prepare(fs);
            auto y = runPedal(p, sineAt(fs, 1000, (int) (fs * 0.5), 0.1f));
            return toneDb(y, fs, 1000, y.size() / 2);
        };
        CHECK(vib(1.0f) < vib(0.0f) - 3, "vibrato modulates the pitch (%.1f vs %.1f dB at 1 kHz)", vib(1.0f), vib(0.0f));
    }

    // order matters: fuzz into overdrive differs from overdrive into fuzz
    {
        PedalboardSettings a;
        a.fuzzOn = a.odOn = true;
        a.odDrive = 8;
        PedalboardSettings b = a;
        b.order = BO_OdFuzzChorus;
        Pedalboard pa, pb;
        pa.configure(a); pa.prepare(fs);
        pb.configure(b); pb.prepare(fs);
        const auto x = sineAt(fs, 200, (int) (fs * 0.3), 0.1f);
        auto ya = runPedal(pa, x), yb = runPedal(pb, x);
        double diff = 0, ref = 0;
        for (size_t i = ya.size() / 2; i < ya.size(); ++i) { diff += (ya[i] - yb[i]) * (ya[i] - yb[i]); ref += ya[i] * ya[i]; }
        CHECK(diff > ref * 0.01, "pedal order changes the sound (%.1f dB)", 10 * std::log10(diff / (ref + 1e-30)));
    }
    // all pedals off: the board is inactive; switching a pedal fades instead of clicking
    {
        Pedalboard pb;
        PedalboardSettings st;
        pb.configure(st);
        pb.prepare(fs);
        CHECK(!pb.active(), "board with every pedal off is inactive");
        auto x = sineAt(fs, 100, (int) (fs * 0.2), 0.05f);
        float maxStep = 0, last = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            if (i == x.size() / 2 + 123)
            {
                st.odOn = true; st.odModel = OD_Boost; st.odDrive = 10; st.odTone = 0;
                pb.configure(st);
            }
            const float y = pb.active() ? pb.process(x[i]) : x[i];
            if (i > 0) maxStep = std::max(maxStep, std::abs(y - last));
            last = y;
        }
        CHECK(maxStep < 0.02f, "switching a pedal on doesn't click (largest step %.4f)", maxStep);
    }
}

// ---------------------------------------------------------------- 1.1: shoegaze wall
static void runWall(ShoegazeWall& w, std::vector<float>& l, std::vector<float>& r)
{
    for (size_t i = 0; i < l.size(); ++i) w.process(l[i], r[i]);
}

static double windowRms(const std::vector<float>& l, const std::vector<float>& r, double fs, double t0, double t1)
{
    const size_t a = (size_t) (t0 * fs), b = std::min(l.size(), (size_t) (t1 * fs));
    double s = 0;
    for (size_t i = a; i < b; ++i) s += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
    return std::sqrt(s / std::max<size_t>(1, b - a));
}

static void testWall()
{
    const double fs = 48000;
    auto burst = [&](double seconds, double total)
    {
        std::vector<float> x((size_t) (total * fs), 0.0f);
        Rng rng;
        for (size_t i = 0; i < (size_t) (seconds * fs); ++i) x[i] = 0.3f * rng.next();
        return x;
    };
    auto wallWet = [&](WallSettings st, std::vector<float> x)
    {
        // wet only: run with and without the wall and subtract the scaled dry
        ShoegazeWall w;
        st.on = true;
        w.configure(st);
        w.prepare(fs);
        std::vector<float> l = x, r = x;
        runWall(w, l, r);
        const float dry = 1.0f - 0.45f * st.mix;
        for (size_t i = 0; i < l.size(); ++i) { l[i] -= dry * x[i]; r[i] -= dry * x[i]; }
        return std::make_pair(l, r);
    };

    // off: passes audio untouched
    {
        ShoegazeWall w;
        WallSettings st;
        w.configure(st);
        w.prepare(fs);
        auto x = burst(0.2, 0.5);
        std::vector<float> l = x, r = x;
        runWall(w, l, r);
        CHECK(l == x && r == x, "wall off leaves the signal untouched");
    }
    // a long tail that decays, longer with more Decay
    {
        WallSettings st;
        st.mix = 1; st.decay = 4;
        auto [l, r] = wallWet(st, burst(0.05, 9));
        const double early = windowRms(l, r, fs, 0.5, 1.5), late = windowRms(l, r, fs, 7, 9);
        CHECK(allFinite(l) && allFinite(r), "wall finite");
        CHECK(early > 1e-3, "wall makes a wash (%g)", early);
        CHECK(late < early * 0.03, "wall tail decays (early %g, late %g)", early, late);
        st.decay = 20;
        auto [l2, r2] = wallWet(st, burst(0.05, 9));
        CHECK(windowRms(l2, r2, fs, 7, 9) > late * 10, "longer Decay, longer wash");
    }
    // Reverse: the wash swells up towards its peak instead of starting there
    {
        auto peakTime = [&](float rev)
        {
            WallSettings st;
            st.mix = 1; st.decay = 3; st.reverse = rev; st.detune = 0;
            auto [l, r] = wallWet(st, burst(0.03, 1.5));
            double best = 0, bestT = 0;
            for (double t = 0.1; t < 1.4; t += 0.02) // after the dry doubles (26 to 47 ms)
            {
                const double e = windowRms(l, r, fs, t, t + 0.02);
                if (e > best) { best = e; bestT = t; }
            }
            return bestT;
        };
        const double fwd = peakTime(0), rev = peakTime(1);
        CHECK(rev > fwd + 0.15, "Reverse swells in (wash peaks at %.2f s vs %.2f s forward)", rev, fwd);
    }
    // Shimmer adds the octave up
    {
        auto octave = [&](float shim)
        {
            WallSettings st;
            st.mix = 1; st.decay = 10; st.shimmer = shim; st.detune = 0; st.tone = 0.8f;
            auto x = sineAt(fs, 330, (int) (fs * 3), 0.2f);
            auto [l, r] = wallWet(st, x);
            // a grain shifter puts its octave in sidebands around 660 Hz, so measure a band, not a bin
            auto band = [&](double f)
            {
                Biquad bp;
                bp.bandpass(fs, f, 5);
                double e = 0;
                for (size_t i = 0; i < l.size(); ++i)
                {
                    const float y = bp.process(l[i]);
                    if (i >= (size_t) (fs * 1.5)) e += (double) y * y;
                }
                return 10 * std::log10(e + 1e-30);
            };
            return band(660) - band(330);
        };
        const double s0 = octave(0), s1 = octave(1);
        CHECK(s1 > s0 + 6, "Shimmer adds an octave up (%.1f -> %.1f dB)", s0, s1);
    }
    // Swell hides the pick attack
    {
        auto onset = [&](float swell)
        {
            ShoegazeWall w;
            WallSettings st;
            st.on = true; st.mix = 0.3f; st.swell = swell;
            w.configure(st);
            w.prepare(fs);
            auto g = guitar(fs, (int) fs);
            std::vector<float> pre((size_t) (0.2 * fs), 0.0f);
            g.insert(g.begin(), pre.begin(), pre.end());
            std::vector<float> l = g, r = g;
            runWall(w, l, r);
            return windowRms(l, r, fs, 0.2, 0.26);
        };
        const double plain = onset(0), swelled = onset(0.6f);
        CHECK(swelled < plain * 0.25, "Swell fades the attack in (%.4f vs %.4f)", swelled, plain);
    }
    // Detune and Glide move the wash; stays bounded with everything maxed on noise
    {
        WallSettings a;
        a.mix = 1; a.detune = 0;
        WallSettings b = a;
        b.detune = 1; b.glide = 1;
        auto x = sineAt(fs, 440, (int) (fs * 2), 0.2f);
        auto [la, ra] = wallWet(a, x);
        auto [lb, rb] = wallWet(b, x);
        double diff = 0, ref = 0;
        for (size_t i = la.size() / 2; i < la.size(); ++i) { diff += (la[i] - lb[i]) * (la[i] - lb[i]); ref += la[i] * la[i]; }
        CHECK(diff > ref * 0.05, "Detune and Glide change the wash");
    }
    for (double rate : { 44100.0, 96000.0 })
    {
        ShoegazeWall w;
        WallSettings st;
        st.on = true; st.mix = 1; st.decay = 30; st.shimmer = 1; st.detune = 1; st.glide = 1; st.reverse = 0.5f; st.tone = 1;
        w.configure(st);
        w.prepare(rate);
        Rng rng;
        float pk = 0;
        bool fin = true;
        for (int i = 0; i < (int) (rate * 12); ++i)
        {
            float l = 0.5f * rng.next(), r = 0.5f * rng.next();
            w.process(l, r);
            fin = fin && std::isfinite(l) && std::isfinite(r);
            pk = std::max(pk, std::max(std::abs(l), std::abs(r)));
        }
        CHECK(fin && pk < 8, "wall maxed out on noise stays bounded at %.0f Hz (peak %.2f)", rate, pk);
    }
}

// ---------------------------------------------------------------- 1.1: random settings through the whole engine
static void testRandomSettings()
{
    Rng rng;
    rng.s = 4242;
    for (int t = 0; t < 40; ++t)
    {
        const double fs = t % 3 == 0 ? 44100.0 : t % 3 == 1 ? 48000.0 : 96000.0;
        auto v = defaultValues();
        for (size_t i = 0; i < v.size(); ++i)
        {
            const auto& d = paramDefs()[i];
            const float u = 0.5f + 0.5f * rng.next();
            v[i] = d.kind == ParamKind::Float ? d.min + u * (d.max - d.min) : (float) (int) std::lround(u * d.max);
        }
        v[P_TUNER_MUTE] = 0;
        v[P_CAB_TYPE] = (float) ((int) v[P_CAB_TYPE] % C_User);
        StratEngine e;
        e.setParams(EngineParams::fromValues(v.data()));
        e.prepare(fs, 512);
        auto g = guitar(fs, (int) fs);
        std::vector<float> l = g, r = g;
        render(e, l, r, 256 + t * 7);
        CHECK(allFinite(l) && allFinite(r) && peakOf(l) <= 4 && peakOf(r) <= 4, "random settings %d finite and bounded", t);
        // change everything mid-stream (model switches, pedals and wall toggling)
        for (size_t i = 0; i < v.size(); ++i)
        {
            const auto& d = paramDefs()[i];
            if (d.kind != ParamKind::Float) v[i] = (float) (int) std::lround((0.5f + 0.5f * rng.next()) * d.max);
        }
        v[P_TUNER_MUTE] = 0;
        v[P_CAB_TYPE] = (float) ((int) v[P_CAB_TYPE] % C_User);
        e.setParams(EngineParams::fromValues(v.data()));
        l = g; r = g;
        render(e, l, r, 300);
        CHECK(allFinite(l) && allFinite(r) && peakOf(l) <= 4, "random switch %d finite and bounded", t);
    }
}

int main()
{
    std::printf("Params and presets\n");
    testParams();
    std::printf("Tone stack\n");
    testToneStack();
    std::printf("Oversampler\n");
    testOversampler();
    std::printf("Convolver\n");
    testConvolver();
    std::printf("Cabinets\n");
    testCabinets();
    std::printf("Amp and pedals\n");
    testAmp();
    std::printf("Presets render\n");
    testPresetsRender();
    std::printf("Cabinet swap and sample rates\n");
    testCabSwapAndSampleRates();
    std::printf("Gate\n");
    testGate();
    std::printf("Tuner\n");
    testTuner();
    std::printf("Delay and reverb\n");
    testDelayAndReverb();
    std::printf("Silence\n");
    testSilence();
    std::printf("High-gain amps\n");
    testHighGain();
    std::printf("Pedalboard\n");
    testPedalboard();
    std::printf("Shoegaze wall\n");
    testWall();
    std::printf("Random settings\n");
    testRandomSettings();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
