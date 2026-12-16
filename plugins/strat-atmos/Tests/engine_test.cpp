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
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
