// JUCE-free tests for the Tonewheel engine. Build: g++ -std=c++17 -O2 -ISource Tests/engine_test.cpp
#include "TonewheelEngine.h"
#include "FactoryPresets.h"
#include <cstdio>

using namespace tw;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static Params clean()
{
    Params p; p.click = 0; p.drive = 0; p.rotary = false; p.vib = VibOff; p.perc = PercOff;
    for (int& d : p.draw) d = 0;
    return p;
}

static double rms (const std::vector<float>& x, size_t from, size_t to)
{
    to = std::min (to, x.size()); double a = 0;
    for (size_t i = from; i < to; ++i) a += (double) x[i] * x[i];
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
    Organ o; double fs; Params p = clean();
    explicit Rig (double rate = 48000) : fs (rate) { o.prepare (rate); }
    std::vector<float> run (int samples, std::vector<float>* right = nullptr)
    {
        std::vector<float> L ((size_t) samples), R ((size_t) samples);
        for (int pos = 0; pos < samples; pos += 256)
        {
            const int n = std::min (256, samples - pos);
            o.setParams (p);
            o.process (L.data() + pos, R.data() + pos, n);
        }
        if (right) *right = R;
        return L;
    }
};

static void testPitch()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Rig r (fs); r.p.draw[2] = 8; r.o.noteOn (69);
        auto x = r.run ((int) fs);
        CHECK (std::fabs (estimateFreq (x, fs, (size_t) fs / 4) - 440.0) < 1.0, "8' A4 at %g Hz", fs);
    }
    { Rig r; r.p.draw[0] = 8; r.o.noteOn (69); auto x = r.run (48000);
      CHECK (std::fabs (estimateFreq (x, 48000, 12000) - 220.0) < 1.0, "16' gives A3"); }
    { Rig r; r.p.draw[3] = 8; r.o.noteOn (69); auto x = r.run (48000);
      CHECK (std::fabs (estimateFreq (x, 48000, 12000) - 880.0) < 2.0, "4' gives A5"); }
    { Rig r; r.p.draw[4] = 8; r.o.noteOn (60); auto x = r.run (48000);   // 2 2/3' = 3rd harmonic of C4
      CHECK (std::fabs (estimateFreq (x, 48000, 12000) - 3.0 * 261.6256) < 3.0, "2 2/3' gives 3rd harmonic"); }
    { Rig r; r.p.draw[2] = 8; r.o.noteOn (127); auto x = r.run (48000);   // foldback keeps it below 7.04 kHz
      const double f = estimateFreq (x, 48000, 12000);
      CHECK (f > 3000 && f <= 7100, "treble foldback %f", f); }
}

static void testSilenceAndRelease()
{
    { Rig r; r.o.noteOn (60); auto x = r.run (4800); CHECK (rms (x, 0, x.size()) < 1e-6, "all drawbars at 0 is silent"); }
    Rig r; r.p.draw[2] = 8; r.o.noteOn (60); r.run (9600); r.o.noteOff (60);
    auto x = r.run (4800);
    CHECK (rms (x, 2400, 4800) < 1e-6, "note releases to silence within 50 ms");
}

static void testDrawbarLevels()
{
    auto level = [] (int v) { Rig r; r.p.draw[2] = v; r.o.noteOn (60); auto x = r.run (24000); return rms (x, 12000, 24000); };
    const double l8 = level (8), l5 = level (5);
    CHECK (std::fabs (20 * std::log10 (l5 / l8) - (-9.0)) < 0.2, "3 dB per drawbar step: %f", 20 * std::log10 (l5 / l8));
}

static void testPercussion()
{
    Rig r; r.p.draw[2] = 8; r.p.perc = Perc2nd; r.o.noteOn (60);
    auto x = r.run (96000);
    const double early = rms (x, 2400, 7200), late = rms (x, 72000, 96000);
    CHECK (early > late * 1.3, "percussion decays: early %f late %f", early, late);
    // single trigger: a second legato note does not retrigger it
    Rig q; q.p.draw[2] = 8; q.p.perc = Perc2nd; q.o.noteOn (60); q.run (48000);
    q.o.noteOn (64); auto y = q.run (4800);
    Rig s; s.p.draw[2] = 8; s.p.perc = Perc2nd; s.o.noteOn (60); s.run (48000);
    s.o.noteOff (60); s.run (4800); s.o.noteOn (64); auto z = s.run (4800);
    CHECK (rms (z, 480, 4800) > rms (y, 480, 4800) * 0.9, "fresh trigger is not quieter than legato");
}

static void testKeyClick()
{
    auto first = [] (float c) { Rig r; r.p.draw[2] = 8; r.p.click = c; r.o.noteOn (60); auto x = r.run (480); return rms (x, 0, 240); };
    CHECK (first (1.f) > first (0.f) * 1.1, "key click adds energy at note-on");
}

static void testRotary()
{
    auto envRange = [] (bool rotary, int speed, std::vector<float>* R = nullptr)
    {
        Rig r; r.p.draw[2] = 8; r.p.rotary = rotary; r.p.speed = speed; r.o.noteOn (96);   // C7, in the horn band
        std::vector<float> rr; auto x = r.run (48000 * 8, &rr); if (R) *R = rr;
        double lo = 1e9, hi = 0;
        for (size_t s = 48000 * 7; s + 480 <= x.size(); s += 480)
        { const double v = rms (x, s, s + 480); lo = std::min (lo, v); hi = std::max (hi, v); }
        return hi / std::max (lo, 1e-9);
    };
    std::vector<float> R;
    const double on = envRange (true, Fast, &R), off = envRange (false, Fast);
    CHECK (off < 1.02, "rotary off is steady (%f)", off);
    CHECK (on > 1.2, "rotary on modulates amplitude (%f)", on);
    Rig r; r.p.draw[2] = 8; r.p.rotary = true; r.p.speed = Fast; r.p.width = 1.f; r.o.noteOn (96);
    std::vector<float> rr; auto l = r.run (48000, &rr);
    double diff = 0; for (size_t i = 24000; i < l.size(); ++i) diff += std::fabs (l[i] - rr[i]);
    CHECK (diff > 1.0, "rotary is stereo (%f)", diff);

    // chorale -> tremolo ramp
    Rig q; q.p.draw[2] = 8; q.p.rotary = true; q.p.speed = Slow; q.o.noteOn (60); q.run (48000 * 4);
    const float slow = q.o.hornHz.load();
    q.p.speed = Fast; q.run (4800);
    const float mid = q.o.hornHz.load();
    q.run (48000 * 6);
    const float fast = q.o.hornHz.load();
    CHECK (std::fabs (slow - 0.8) < 0.05, "slow horn %f", slow);
    CHECK (mid > slow && mid < fast, "horn accelerates gradually (%f %f %f)", slow, mid, fast);
    CHECK (std::fabs (fast - 6.7) < 0.15, "fast horn %f", fast);
    q.p.speed = Stop; q.run (48000 * 15);
    CHECK (q.o.hornHz.load() < 0.05f, "rotor stops %f", q.o.hornHz.load());
}

static void testVibrato()
{
    Rig r; r.p.draw[2] = 8; r.p.vib = V3; r.o.noteOn (69);
    auto x = r.run (48000);
    CHECK (rms (x, 24000, 48000) > 1e-4, "vibrato passes signal");
    Rig c; c.p.draw[2] = 8; c.p.vib = C3; c.o.noteOn (69);
    auto y = c.run (48000);
    CHECK (rms (y, 24000, 48000) > 1e-4, "chorus passes signal");
}

static void testRobustness()
{
    Rig r; for (int& d : r.p.draw) d = 8;
    r.p.perc = Perc3rd; r.p.vib = C3; r.p.click = 1.f; r.p.drive = 1.f; r.p.rotary = true; r.p.speed = Fast; r.p.outDb = 12.f;
    for (int n = 24; n < 108; n += 3) r.o.noteOn (n);
    std::vector<float> R; auto x = r.run (48000 * 2, &R);
    bool ok = true; float pk = 0;
    for (size_t i = 0; i < x.size(); ++i) { ok = ok && std::isfinite (x[i]) && std::isfinite (R[i]); pk = std::max (pk, std::fabs (x[i])); }
    CHECK (ok, "no NaN/Inf with everything on");
    CHECK (pk < 40.f, "bounded output %f", pk);
    r.o.allNotesOff(); auto t = r.run (48000);
    CHECK (rms (t, 24000, 48000) < 1e-3, "allNotesOff silences (%f)", rms (t, 24000, 48000));
    // short and odd block sizes
    Rig b; b.p.draw[2] = 8; b.p.rotary = true; b.o.noteOn (60);
    std::vector<float> l (7), rr (7);
    for (int i = 0; i < 2000; ++i) { b.o.setParams (b.p); b.o.process (l.data(), rr.data(), 1 + i % 7); }
    CHECK (std::isfinite (l[0]), "tiny blocks ok");
}

static void testPresets()
{
    const auto& all = getFactoryPresets();
    CHECK (all.size() >= 20, "at least 20 presets (%zu)", all.size());
    for (const auto& pr : all)
    {
        Rig r;
        for (int i = 0; i < 9; ++i) { CHECK (pr.draw[i] >= 0 && pr.draw[i] <= 8, "%s drawbar range", pr.name); r.p.draw[i] = pr.draw[i]; }
        r.p.perc = pr.perc; r.p.percSlow = pr.percSlow; r.p.percSoft = pr.percSoft; r.p.vib = pr.vib; r.p.click = pr.click;
        r.p.drive = pr.drive; r.p.rotary = pr.rotary; r.p.speed = pr.speed; r.p.width = pr.width; r.p.rotMix = pr.rotMix; r.p.outDb = pr.output;
        r.o.noteOn (60); r.o.noteOn (64); r.o.noteOn (67);
        auto x = r.run (48000);
        const double v = rms (x, 24000, 48000);
        CHECK (v > 0.005 && v < 2.0, "preset '%s' level %f", pr.name, v);
    }
}

int main()
{
    testPitch(); testSilenceAndRelease(); testDrawbarLevels(); testPercussion(); testKeyClick();
    testRotary(); testVibrato(); testRobustness(); testPresets();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
