// JUCE-free tests for the Chip Synth engine. Build: g++ -std=c++17 -O2 -ISource Tests/engine_test.cpp
#include "ChipEngine.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <functional>

using namespace cs;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static Params defaults() { float v[NumParams]; defaultValues (v); return paramsFromValues (v); }

static double rms (const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > x.size()) to = x.size();
    double a = 0; for (size_t i = from; i < to; ++i) a += (double) x[i] * x[i];
    return std::sqrt (a / (double) std::max<size_t> (1, to - from));
}

static double estimateFreq (const std::vector<float>& x, double fs, size_t from)
{
    double first = -1, last = -1; int n = 0;
    for (size_t i = from + 1; i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0) first = t; else ++n;
            last = t;
        }
    return n > 0 ? fs * n / (last - first) : 0;
}

struct Rig
{
    Synth s; double fs; Params p; Transport t;
    explicit Rig (double rate = 48000) : fs (rate) { s.prepare (rate); p = defaults(); s.setParams (p); }
    void set() { s.setParams (p); }
    std::vector<float> run (int samples, int block = 256)
    {
        std::vector<float> out; out.reserve ((size_t) samples);
        std::vector<float> l ((size_t) block);
        for (int done = 0; done < samples; done += block)
        {
            const int n = std::min (block, samples - done);
            s.beginBlock (t);
            s.process (l.data(), nullptr, n);
            out.insert (out.end(), l.begin(), l.begin() + n);
            t.ppq += (double) n / fs * t.bpm / 60.0;
        }
        return out;
    }
};

static bool allFinite (const std::vector<float>& y) { for (auto x : y) if (! std::isfinite (x)) return false; return true; }

static void testPitch()
{
    for (int wave : { 0, 1 })
        for (int note : { 45, 60, 81 })
        {
            Rig r; r.p.wave = wave; r.p.sustain = 1.f; r.set();
            r.s.noteOn (note, 1.f);
            auto y = r.run (48000);
            const double want = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            const double got = estimateFreq (y, 48000, 24000);
            CHECK (std::fabs (got - want) / want < 0.01, "wave %d note %d: want %.2f got %.2f", wave, note, want, got);
        }
}

static void testTuneAndSlide()
{
    Rig r; r.p.tune = 12; r.p.sustain = 1.f; r.set();
    r.s.noteOn (57, 1.f);
    auto y = r.run (48000);
    CHECK (std::fabs (estimateFreq (y, 48000, 24000) - 440.0) < 4.0, "tune +12 st");
    Rig q; q.p.slide = 12; q.p.slideMs = 500; q.p.sustain = 1.f; q.set();
    q.s.noteOn (57, 1.f);
    auto a = q.run (4800);          // first 100 ms: still sliding down from +12
    auto b = q.run (48000);         // after the slide
    const double fa = estimateFreq (a, 48000, 0), fb = estimateFreq (b, 48000, 24000);
    CHECK (fa > fb * 1.2, "slide starts high (%f vs %f)", fa, fb);
    CHECK (std::fabs (fb - 220.0) < 3.0, "slide lands on the note (%f)", fb);
}

static void testEnvelope()
{
    Rig r; r.p.attackMs = 50; r.p.decayMs = 100; r.p.sustain = 0.4f; r.p.releaseMs = 100; r.set();
    r.s.noteOn (60, 1.f);
    auto y = r.run (24000);
    const double early = rms (y, 0, 480), late = rms (y, 12000, 24000);
    CHECK (early < late * 1.5 || early < rms (y, 2400, 4800), "attack ramps up (%f)", early);
    CHECK (late > 0.05, "sustains (%f)", late);
    r.s.noteOff (60);
    auto z = r.run (24000);
    CHECK (rms (z, 20000, 24000) < 1e-4, "releases to silence (%f)", rms (z, 20000, 24000));
    CHECK (r.s.voicesActive.load() == 0, "voice freed");
}

static void testDutyAndAuthentic()
{
    Rig r; r.p.duty = 0.25f; r.p.sustain = 1.f; r.p.authentic = true; r.p.attackMs = 0.5f; r.set();
    r.s.noteOn (48, 1.f);
    auto y = r.run (24000);
    // at 25% duty (pre-DC-block) the high part is a quarter of the cycle
    int hi = 0, n = 0; double mean = 0;
    for (size_t i = 12000; i < y.size(); ++i) mean += y[i], ++n;
    mean /= n; for (size_t i = 12000; i < y.size(); ++i) if (y[i] > mean) ++hi;
    CHECK (std::fabs ((double) hi / n - 0.25) < 0.05, "25%% duty high fraction %.3f", (double) hi / n);
    // snapDuty
    CHECK (snapDuty (0.13f) == 0.125f && snapDuty (0.3f) == 0.25f && snapDuty (0.5f) == 0.5f && snapDuty (0.9f) == 0.75f, "snapDuty");
}

static void testNoise()
{
    for (int wave : { 2, 3 })
    {
        Rig r; r.p.wave = wave; r.p.sustain = 1.f; r.set();
        r.s.noteOn (60, 1.f);
        auto y = r.run (48000);
        CHECK (allFinite (y) && rms (y, 24000) > 0.05, "noise %d sounds (%f)", wave, rms (y, 24000));
    }
    // Short mode repeats (93-step loop): the stream has a short period, long mode does not.
    auto period = [] (int tap)
    {
        uint16_t l = 1; std::vector<int> seq;
        for (int i = 0; i < 40000; ++i) { const unsigned b = (l ^ (l >> tap)) & 1u; l = (uint16_t) ((l >> 1) | (b << 14)); seq.push_back (l & 1u); }
        for (int per = 1; per < 20000; ++per)
        {
            bool ok = true; for (int i = 0; i + per < 20000 && ok; ++i) ok = seq[(size_t) i + 2000] == seq[(size_t) i + 2000 + (size_t) per];
            if (ok) return per;
        }
        return 0;
    };
    CHECK (period (6) == 93, "short LFSR period %d", period (6));
    CHECK (period (1) > 20000 || period (1) == 0 || period (1) == 32767, "long LFSR period %d", period (1));
}

static void testPolyAndMono()
{
    Rig r; r.p.voices = 2; r.p.sustain = 1.f; r.set();   // 4 voices
    for (int n : { 60, 64, 67, 72, 76 }) r.s.noteOn (n, 1.f);
    r.run (2000);
    CHECK (r.s.voicesActive.load() == 4, "4-voice limit, got %d", r.s.voicesActive.load());
    r.s.allNotesOff();
    auto y = r.run (24000);
    CHECK (r.s.voicesActive.load() == 0 && rms (y, 20000) < 1e-4, "all notes off");

    Rig m; m.p.voices = 0; m.p.sustain = 1.f; m.set();
    m.s.noteOn (60, 1.f); m.s.noteOn (67, 1.f);
    m.run (4000);
    CHECK (m.s.voicesActive.load() == 1, "mono has one voice");
    m.s.noteOff (67);   // falls back to 60
    auto y2 = m.run (48000);
    CHECK (std::fabs (estimateFreq (y2, 48000, 24000) - 261.63) < 3.0, "mono returns to held note (%f)", estimateFreq (y2, 48000, 24000));
}

static void testGlide()
{
    Rig r; r.p.voices = 0; r.p.glideMs = 300; r.p.sustain = 1.f; r.set();
    r.s.noteOn (48, 1.f); r.run (24000);
    r.s.noteOn (60, 1.f);
    auto a = r.run (2400);
    auto b = r.run (48000);
    const double fa = estimateFreq (a, 48000, 0), fb = estimateFreq (b, 48000, 24000);
    CHECK (fa < fb * 0.85 && fa > 130.0, "glide is still rising after 50 ms (%f -> %f)", fa, fb);
    CHECK (std::fabs (fb - 261.63) < 3.0, "glide arrives (%f)", fb);
}

static void testVibrato()
{
    Rig r; r.p.vibCents = 0; r.p.sustain = 1.f; r.set();
    Rig v; v.p.vibCents = 100; v.p.vibRate = 6; v.p.vibDelayMs = 0; v.p.sustain = 1.f; v.set();
    r.s.noteOn (60, 1.f); v.s.noteOn (60, 1.f);
    auto a = r.run (48000), b = v.run (48000);
    // frequency spread across 0.1 s windows
    auto spread = [] (const std::vector<float>& y)
    {
        double lo = 1e9, hi = 0;
        for (size_t w = 12000; w + 4800 <= y.size(); w += 2400)
        {
            std::vector<float> seg (y.begin() + (long) w, y.begin() + (long) w + 4800);
            const double f = estimateFreq (seg, 48000, 0); lo = std::min (lo, f); hi = std::max (hi, f);
        }
        return hi - lo;
    };
    CHECK (spread (b) > spread (a) + 3.0, "vibrato moves the pitch (%f vs %f)", spread (b), spread (a));
}

static void testCrush()
{
    Rig r; r.p.wave = 1; r.p.sustain = 1.f; r.p.bits = 3; r.set();
    r.s.noteOn (48, 1.f);
    auto y = r.run (48000);
    std::vector<float> uniq;
    for (size_t i = 24000; i < y.size(); i += 7)
    {
        bool f = false; for (auto u : uniq) if (std::fabs (u - y[i]) < 1e-3f) { f = true; break; }
        if (! f) uniq.push_back (y[i]);
        if (uniq.size() > 40) break;
    }
    CHECK (uniq.size() <= 20, "3-bit output has few levels (%zu)", uniq.size());
    Rig q; q.p.sustain = 1.f; q.p.crushHz = 4000; q.set();
    q.s.noteOn (72, 1.f);
    auto z = q.run (24000);
    CHECK (allFinite (z) && rms (z, 12000) > 0.02, "sample-rate reduction runs");
}

static void testArp()
{
    for (int mode = 0; mode < 6; ++mode)
    {
        Rig r; r.p.arpOn = true; r.p.arpMode = mode; r.p.arpHz = 20; r.p.sustain = 1.f; r.p.arpOct = 2; r.set();
        for (int n : { 48, 52, 55 }) r.s.noteOn (n, 1.f);
        auto y = r.run (48000);
        CHECK (allFinite (y) && rms (y, 12000) > 0.02, "arp mode %d sounds (%f)", mode, rms (y, 12000));
        CHECK (r.s.arpStep.load() >= -1, "arp step");
        for (int n : { 48, 52, 55 }) r.s.noteOff (n);
        auto z = r.run (24000);
        CHECK (rms (z, 20000) < 1e-4, "arp mode %d stops (%f)", mode, rms (z, 20000));
    }
    // Up arp visits notes in ascending order: count step changes through the pitch (single voice)
    Rig r; r.p.arpOn = true; r.p.arpMode = 0; r.p.arpHz = 10; r.p.voices = 0; r.p.sustain = 1.f; r.p.arpGate = 1.f; r.set();
    for (int n : { 60, 64, 67 }) r.s.noteOn (n, 1.f);
    std::vector<double> fr;
    for (int k = 0; k < 6; ++k)
    {
        auto seg = r.run (4800);
        std::vector<float> mid (seg.begin() + 1200, seg.end() - 200);
        fr.push_back (estimateFreq (mid, 48000, 0));
    }
    CHECK (fr[0] < fr[1] && fr[1] < fr[2] && fr[3] < fr[4] && fr[3] < fr[5], "up arp ascends: %.0f %.0f %.0f %.0f", fr[0], fr[1], fr[2], fr[3]);
    // host sync: 1/8 at 120 bpm is 4 steps per second
    Rig h; h.p.arpOn = true; h.p.arpRate = 4; h.p.sustain = 1.f; h.p.arpGate = 0.5f; h.p.voices = 0; h.set();
    h.t.playing = true; h.t.bpm = 120; h.t.ppq = 0.0;
    h.s.noteOn (60, 1.f);
    auto y = h.run (48000);
    int onsets = 0; bool low = true;
    for (size_t i = 0; i + 200 < y.size(); i += 200)
    {
        double a = 0; for (size_t k = 0; k < 200; ++k) a += std::fabs (y[i + k]);
        a /= 200; if (low && a > 0.05) { ++onsets; low = false; } else if (a < 0.01) low = true;
    }
    CHECK (onsets >= 3 && onsets <= 5, "synced arp runs at 4 steps/s (%d onsets)", onsets);
}

static void testExtremes()
{
    for (int wave = 0; wave < 4; ++wave)
        for (int voices = 0; voices < 4; ++voices)
        {
            Rig r; r.p.wave = wave; r.p.voices = voices; r.p.attackMs = 0.5f; r.p.decayMs = 5; r.p.sustain = 1.f; r.p.releaseMs = 2;
            r.p.slide = 24; r.p.slideMs = 5; r.p.vibCents = 100; r.p.vibRate = 14; r.p.vibDelayMs = 0; r.p.sub = 1.f; r.p.pwmDepth = 1.f;
            r.p.bits = 2; r.p.crushHz = 2000; r.p.toneHz = 800; r.p.glideMs = 5; r.p.volumeDb = 6; r.p.arpOn = (wave & 1) != 0; r.p.arpHz = 80;
            r.set();
            for (int n = 0; n < 127; n += 5) r.s.noteOn (n, 1.f);
            auto y = r.run (48000, 64);
            float mx = 0; for (auto x : y) mx = std::max (mx, std::fabs (x));
            CHECK (allFinite (y) && mx <= 2.f, "extremes wave %d voices %d (peak %f)", wave, voices, mx);
            for (int n = 0; n < 127; n += 5) r.s.noteOff (n);
            r.run (9600);
        }
}

static void testOddBlocksAndSampleRates()
{
    for (double fs : { 22050.0, 44100.0, 96000.0, 192000.0 })
        for (int block : { 1, 7, 33, 509 })
        {
            Rig r (fs); r.p.sustain = 1.f; r.set();
            r.s.noteOn (60, 1.f); r.s.noteOn (72, 1.f);
            auto y = r.run ((int) (fs * 0.2), block);
            CHECK (allFinite (y) && rms (y, y.size() / 2) > 0.02, "fs %.0f block %d", fs, block);
        }
}

static void testPresets()
{
    const auto& all = getFactoryPresets();
    CHECK (all.size() >= 30, "at least 30 presets (%zu)", all.size());
    const auto& specs = paramSpecs();
    for (const auto& pr : all)
    {
        float v[NumParams]; defaultValues (v);
        for (auto& kv : pr.values)
        {
            const int k = findParam (kv.first);
            CHECK (k >= 0, "%s: unknown parameter %s", pr.name, kv.first);
            if (k < 0) continue;
            CHECK (kv.second >= specs[(size_t) k].min && kv.second <= specs[(size_t) k].max, "%s: %s out of range", pr.name, kv.first);
            v[k] = kv.second;
        }
        Rig r; r.p = paramsFromValues (v); r.set();
        r.t.playing = true;
        for (int n : { 48, 52, 55 }) r.s.noteOn (n, 0.9f);
        auto y = r.run (48000);
        float mx = 0; for (auto x : y) mx = std::max (mx, std::fabs (x));
        CHECK (allFinite (y) && mx <= 2.f, "%s: finite, peak %f", pr.name, mx);
        CHECK (rms (y) > 1e-3, "%s: makes sound (%f)", pr.name, rms (y));
    }
}

int main()
{
    const std::pair<const char*, std::function<void()>> tests[] = {
        { "pitch", testPitch }, { "tune and slide", testTuneAndSlide }, { "envelope", testEnvelope }, { "duty / authentic", testDutyAndAuthentic },
        { "noise", testNoise }, { "poly and mono", testPolyAndMono }, { "glide", testGlide }, { "vibrato", testVibrato },
        { "crush", testCrush }, { "arp", testArp }, { "extremes", testExtremes }, { "odd blocks / rates", testOddBlocksAndSampleRates },
        { "presets", testPresets },
    };
    for (auto& t : tests) { std::printf ("%s\n", t.first); t.second(); }
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
