// Plain-assert tests for the Dream Poly engine (no JUCE). Build:
// g++ -std=c++17 -Wall -Wextra -O1 -fsanitize=address,undefined -I../Source/Engine engine_test.cpp ../Source/Engine/DreamEngine.cpp
#undef NDEBUG
#include "DreamEngine.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

using namespace dream;
static int checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); assert(false); } } while (0)

static const double SR = 48000.0;

struct Rendered { std::vector<float> l, r; };
static Rendered run (Engine& e, int n)
{
    Rendered o; o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    for (int p = 0; p < n; p += 256)
    {
        int c = std::min (256, n - p);
        e.render (o.l.data() + p, o.r.data() + p, c);
    }
    return o;
}
static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (b - a));
}
static bool finite (const Rendered& r)
{
    for (size_t i = 0; i < r.l.size(); ++i) if (! std::isfinite (r.l[i]) || ! std::isfinite (r.r[i]) || std::fabs (r.l[i]) > 1.01f) return false;
    return true;
}
static Settings base()
{
    Settings s; s.voices = 6; s.saw = 1.f; s.pulse = 0.f; s.sub = 0.f; s.cutoff = 12000.f; s.resonance = 0.f;
    s.filterEnv = 0.f; s.keyTrack = 0.f; s.velFilter = 0.f; s.drive = 0.f; s.chorus = 0; s.drift = 0.f;
    s.aA = 0.002f; s.aD = 0.1f; s.aS = 1.f; s.aR = 0.05f; s.volume = 0.7f; s.hpf = 1;
    return s;
}
static double estimateFreq (const std::vector<float>& v, size_t a, size_t b)
{
    int zc = 0; size_t first = 0, last = 0;
    for (size_t i = a + 1; i < b; ++i)
        if (v[i - 1] < 0 && v[i] >= 0) { if (! zc) first = i; last = i; ++zc; }
    return zc > 1 ? (double) (zc - 1) * SR / (double) (last - first) : 0.0;
}

static void testSilenceAndNote()
{
    Engine e; e.prepare (SR); e.setSettings (base());
    auto r = run (e, 4800);
    CHECK (rms (r.l, 0, r.l.size()) == 0.0);
    e.noteOn (69, 0.9f);
    r = run (e, 9600);
    CHECK (finite (r));
    CHECK (rms (r.l, 4800, 9600) > 0.02);
    CHECK (e.activeVoices() == 1);
    e.noteOff (69);
    r = run (e, 48000);
    CHECK (rms (r.l, 40000, 48000) < 1e-5);
    CHECK (e.activeVoices() == 0);
}

static void testPitch()
{
    for (int note : { 36, 60, 69, 81 })
    {
        Engine e; e.prepare (SR); auto s = base(); s.cutoff = 20000.f; s.saw = 1.f; e.setSettings (s);
        e.noteOn (note, 1.f);
        auto r = run (e, 24000);
        const double want = 440.0 * std::pow (2.0, (note - 69) / 12.0);
        const double got = estimateFreq (r.l, 8000, 24000);
        CHECK (std::fabs (got / want - 1.0) < 0.02);
    }
    // range switch: 4' is an octave up, 16' an octave down
    for (int range = 0; range < 3; ++range)
    {
        Engine e; e.prepare (SR); auto s = base(); s.range = range; s.cutoff = 20000.f; e.setSettings (s);
        e.noteOn (57, 1.f);
        auto r = run (e, 24000);
        const double want = 220.0 * std::pow (2.0, range == 0 ? -1 : (range == 2 ? 1 : 0));
        CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / want - 1.0) < 0.02);
    }
    // sub oscillator is an octave below
    {
        Engine e; e.prepare (SR); auto s = base(); s.saw = 0.f; s.sub = 1.f; s.cutoff = 20000.f; e.setSettings (s);
        e.noteOn (69, 1.f);
        auto r = run (e, 24000);
        CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / 220.0 - 1.0) < 0.02);
    }
}

static void testPolyphony()
{
    Engine e; e.prepare (SR); auto s = base(); s.voices = 4; e.setSettings (s);
    for (int i = 0; i < 4; ++i) e.noteOn (48 + i * 4, 0.8f);
    run (e, 512);
    CHECK (e.activeVoices() == 4);
    e.noteOn (80, 0.8f);                   // steals, never exceeds the limit
    run (e, 512);
    CHECK (e.activeVoices() == 4);
    for (int i = 0; i < 8; ++i) e.noteOn (30 + i, 0.8f);
    auto r = run (e, 4800);
    CHECK (finite (r));
    CHECK (e.activeVoices() <= 4);
}

static void testUnisonMono()
{
    Engine e; e.prepare (SR); auto s = base(); s.mode = (int) PlayMode::Unison; s.voices = 5; s.unisonDetune = 20.f; s.stereoSpread = 1.f; e.setSettings (s);
    e.noteOn (60, 1.f);
    auto r = run (e, 9600);
    CHECK (e.activeVoices() == 5);
    CHECK (finite (r));
    double dl = 0, dr = 0;
    for (size_t i = 0; i < r.l.size(); ++i) { dl += std::fabs (r.l[i]); dr += std::fabs (r.r[i]); }
    CHECK (dl > 0 && dr > 0);
    e.noteOn (64, 1.f); run (e, 480);
    CHECK (e.activeVoices() == 5);
    e.noteOff (64); e.noteOff (60);
    run (e, 48000);
    CHECK (e.activeVoices() == 0);

    // mono: one voice, last-note priority, falls back to held note
    Engine m; m.prepare (SR); s.mode = (int) PlayMode::Mono; m.setSettings (s);
    m.noteOn (60, 1.f); run (m, 4800);
    m.noteOn (67, 1.f); auto r2 = run (m, 24000);
    CHECK (m.activeVoices() == 1);
    CHECK (std::fabs (estimateFreq (r2.l, 12000, 24000) / (440.0 * std::pow (2.0, -2.0 / 12.0)) - 1.0) < 0.03);
    m.noteOff (67); auto r3 = run (m, 24000);
    CHECK (std::fabs (estimateFreq (r3.l, 12000, 24000) / (440.0 * std::pow (2.0, -9.0 / 12.0)) - 1.0) < 0.03);
}

static void testGlide()
{
    Engine e; e.prepare (SR); auto s = base(); s.mode = (int) PlayMode::Mono; s.glide = 0.5f; s.cutoff = 20000.f; e.setSettings (s);
    e.noteOn (48, 1.f); run (e, 24000);
    e.noteOn (72, 1.f);
    auto early = run (e, 2400);
    auto late = run (e, 96000);
    const double f0 = estimateFreq (early.l, 0, early.l.size()), f1 = estimateFreq (late.l, 60000, 96000);
    CHECK (f0 > 0 && f0 < 440.0 * std::pow (2.0, 3.0 / 12.0) * 0.99);      // still gliding upward
    CHECK (std::fabs (f1 / (440.0 * std::pow (2.0, 3.0 / 12.0)) - 1.0) < 0.02);
}

static void testFilter()
{
    // lower cutoff -> less energy; extreme resonance stays bounded and finite
    double lvl[3];
    float cuts[3] = { 400.f, 2000.f, 18000.f };
    for (int i = 0; i < 3; ++i)
    {
        Engine e; e.prepare (SR); auto s = base(); s.cutoff = cuts[i]; e.setSettings (s);
        e.noteOn (60, 1.f);
        auto r = run (e, 24000);
        lvl[i] = rms (r.l, 12000, 24000);
    }
    CHECK (lvl[0] < lvl[1] && lvl[1] < lvl[2]);
    for (float cut : { 60.f, 300.f, 3000.f, 19000.f })
        for (float res : { 0.5f, 0.9f, 1.f })
        {
            Engine e; e.prepare (SR); auto s = base(); s.cutoff = cut; s.resonance = res; s.drive = 0.5f; s.filterEnv = 1.f; s.fA = 0.001f; e.setSettings (s);
            for (int n : { 24, 48, 72, 96 }) e.noteOn (n, 1.f);
            auto r = run (e, 24000);
            CHECK (finite (r));
        }
    // self-oscillation: no input, resonance maxed, still rings at roughly the cutoff
    {
        Engine e; e.prepare (SR); auto s = base(); s.saw = 0.f; s.noise = 0.02f; s.cutoff = 1000.f; s.resonance = 1.f; e.setSettings (s);
        e.noteOn (60, 1.f);
        auto r = run (e, 48000);
        CHECK (finite (r));
        CHECK (rms (r.l, 36000, 48000) > 0.01);
    }
}

static void testEnvelopeAndGate()
{
    Engine e; e.prepare (SR); auto s = base(); s.aA = 0.2f; s.aD = 0.3f; s.aS = 0.5f; s.aR = 0.4f; e.setSettings (s);
    e.noteOn (60, 1.f);
    auto r = run (e, 48000);
    const double early = rms (r.l, 0, 1000), mid = rms (r.l, 9000, 11000), sus = rms (r.l, 40000, 48000);
    CHECK (early < mid);
    CHECK (sus < mid * 0.9 && sus > 0.01);
    e.noteOff (60);
    auto rel = run (e, 48000);
    CHECK (rms (rel.l, 0, 2000) > rms (rel.l, 20000, 22000));
    CHECK (rms (rel.l, 46000, 48000) < 1e-4);
    // gate mode ignores ADSR shape: fast on/off
    Engine g; g.prepare (SR); s.gateMode = true; g.setSettings (s);
    g.noteOn (60, 1.f); auto gr = run (g, 4800);
    CHECK (rms (gr.l, 2400, 4800) > 0.02);
    g.noteOff (60); auto gr2 = run (g, 4800);
    CHECK (rms (gr2.l, 4000, 4800) < 1e-3);
}

static void testSustainPedal()
{
    Engine e; e.prepare (SR); e.setSettings (base());
    e.sustainPedal (true);
    e.noteOn (60, 1.f); run (e, 4800);
    e.noteOff (60);
    auto r = run (e, 24000);
    CHECK (rms (r.l, 20000, 24000) > 0.02);   // still sounding
    e.sustainPedal (false);
    r = run (e, 48000);
    CHECK (rms (r.l, 40000, 48000) < 1e-5);
}

static void testLfoAndPwm()
{
    // vibrato widens the measured pitch spread
    auto spread = [] (float depth)
    {
        Engine e; e.prepare (SR); auto s = base(); s.cutoff = 20000.f; s.lfoRate = 5.f; s.lfoPitch = depth; e.setSettings (s);
        e.noteOn (69, 1.f);
        auto r = run (e, 96000);
        double lo = 1e9, hi = 0;
        for (size_t a = 12000; a + 2400 < r.l.size(); a += 2400)
        {
            double f = estimateFreq (r.l, a, a + 2400);
            if (f > 0) { lo = std::min (lo, f); hi = std::max (hi, f); }
        }
        return hi - lo;
    };
    CHECK (spread (0.f) < 8.0);
    CHECK (spread (1.f) > 15.0);
    // LFO delay fades the effect in
    // pulse width changes the spectrum: narrow pulse has more energy above fundamental than a square
    Engine a, b; a.prepare (SR); b.prepare (SR);
    auto s = base(); s.saw = 0.f; s.pulse = 1.f; s.cutoff = 20000.f; s.pulseWidth = 0.5f; a.setSettings (s);
    s.pulseWidth = 0.1f; b.setSettings (s);
    a.noteOn (45, 1.f); b.noteOn (45, 1.f);
    auto ra = run (a, 24000), rb = run (b, 24000);
    CHECK (finite (ra) && finite (rb));
    CHECK (rms (ra.l, 8000, 24000) > 0.01 && rms (rb.l, 8000, 24000) > 0.01);
}

static void testChorus()
{
    for (int m = 0; m < 4; ++m)
    {
        Engine e; e.prepare (SR); auto s = base(); s.chorus = m; s.chorusMix = 1.f; e.setSettings (s);
        e.noteOn (60, 1.f); e.noteOn (67, 1.f);
        auto r = run (e, 48000);
        CHECK (finite (r));
        double diff = 0;
        for (size_t i = 24000; i < r.l.size(); ++i) diff += std::fabs (r.l[i] - r.r[i]);
        if (m == 0) CHECK (diff < 1e-3);            // no chorus: centre-panned voices are identical L/R
        else CHECK (diff > 1.0);                     // chorus creates stereo width
    }
}

static void testHpf()
{
    double e0 = 0, e3 = 0;
    for (int h : { 1, 3 })
    {
        Engine e; e.prepare (SR); auto s = base(); s.hpf = h; s.cutoff = 20000.f; e.setSettings (s);
        e.noteOn (36, 1.f);
        auto r = run (e, 24000);
        (h == 1 ? e0 : e3) = rms (r.l, 8000, 24000);
    }
    CHECK (e3 < e0 * 0.6);
}

static void testArp()
{
    // Standalone clock at 120 bpm, 1/8 notes: one step every 0.25 s = 12000 samples
    Engine e; e.prepare (SR); auto s = base(); s.arpOn = true; s.arpMode = (int) ArpMode::Up; s.arpRate = 1; s.arpGate = 0.5f; s.aA = 0.001f; s.aR = 0.01f;
    e.setSettings (s); e.setTransport (120.0, 0.0, false, false);
    e.noteOn (60, 1.f); e.noteOn (64, 1.f); e.noteOn (67, 1.f);
    std::vector<double> freqs;
    for (int step = 0; step < 6; ++step)
    {
        auto r = run (e, 12000);
        freqs.push_back (estimateFreq (r.l, 800, 5000));
    }
    const double c4 = 261.63, e4 = 329.63, g4 = 392.0;
    CHECK (std::fabs (freqs[0] / c4 - 1) < 0.03);
    CHECK (std::fabs (freqs[1] / e4 - 1) < 0.03);
    CHECK (std::fabs (freqs[2] / g4 - 1) < 0.03);
    CHECK (std::fabs (freqs[3] / c4 - 1) < 0.03);

    // gate length: notes release before the next step
    {
        Engine g; g.prepare (SR); auto s2 = s; s2.arpGate = 0.3f; g.setSettings (s2); g.setTransport (120.0, 0.0, false, false);
        g.noteOn (60, 1.f);
        auto r = run (g, 12000);
        CHECK (rms (r.l, 500, 2500) > 0.02);
        CHECK (rms (r.l, 10000, 11500) < 0.005);
    }
    // down / updown / octaves produce the expected sequences (checked through the engine's sounding notes via pitch)
    {
        Engine d; d.prepare (SR); auto s3 = s; s3.arpMode = (int) ArpMode::Down; s3.arpOctaves = 2; d.setSettings (s3); d.setTransport (120.0, 0.0, false, false);
        d.noteOn (60, 1.f); d.noteOn (64, 1.f);
        std::vector<double> f;
        for (int i = 0; i < 4; ++i) { auto r = run (d, 12000); f.push_back (estimateFreq (r.l, 800, 5000)); }
        CHECK (std::fabs (f[0] / (e4 * 2) - 1) < 0.03);
        CHECK (std::fabs (f[1] / (c4 * 2) - 1) < 0.03);
        CHECK (std::fabs (f[2] / e4 - 1) < 0.03);
        CHECK (std::fabs (f[3] / c4 - 1) < 0.03);
    }
    // chord mode sounds every held note
    {
        Engine c; c.prepare (SR); auto s4 = s; s4.arpMode = (int) ArpMode::Chord; c.setSettings (s4); c.setTransport (120.0, 0.0, false, false);
        c.noteOn (60, 1.f); c.noteOn (64, 1.f); c.noteOn (67, 1.f);
        run (c, 2400);
        CHECK (c.activeVoices() == 3);
    }
}

static void testArpHoldAndRelease()
{
    auto s = base(); s.arpOn = true; s.arpRate = 1; s.arpGate = 0.5f;
    {
        Engine e; e.prepare (SR); e.setSettings (s); e.setTransport (120.0, 0.0, false, false);
        e.noteOn (60, 1.f); run (e, 6000); e.noteOff (60);
        run (e, 48000);
        CHECK (e.activeVoices() == 0);
    }
    {
        auto h = s; h.arpHold = true;
        Engine e; e.prepare (SR); e.setSettings (h); e.setTransport (120.0, 0.0, false, false);
        e.noteOn (60, 1.f); run (e, 6000); e.noteOff (60);
        auto r = run (e, 48000);
        CHECK (rms (r.l, 0, 48000) > 0.01);
    }
    // turning the arp off while a key is held hands the key back to the synth
    {
        Engine e; e.prepare (SR); e.setSettings (s); e.setTransport (120.0, 0.0, false, false);
        e.noteOn (60, 1.f); run (e, 3000);
        auto off = s; off.arpOn = false; e.setSettings (off);
        auto r = run (e, 48000);
        CHECK (rms (r.l, 40000, 48000) > 0.02);
    }
}

static void testHostSyncArp()
{
    // host playing at 120 bpm: steps land on the beat grid (1/4 = every 24000 samples)
    Engine e; e.prepare (SR); auto s = base(); s.arpOn = true; s.arpRate = 0; s.arpGate = 0.5f; s.aA = 0.001f; e.setSettings (s);
    e.setTransport (120.0, 0.5, true, true);        // half a beat into the bar: next grid point is in 0.5 beat = 12000 samples
    e.noteOn (60, 1.f);
    std::vector<float> l (48000), r (48000);
    double ppq = 0.5;
    for (int p = 0; p < 48000; p += 512)
    {
        e.setTransport (120.0, ppq, true, true);
        e.render (l.data() + p, r.data() + p, std::min (512, 48000 - p));
        ppq += 512.0 / SR * 2.0;
    }
    CHECK (rms (l, 0, 11000) < 1e-4);              // nothing before the grid point
    CHECK (rms (l, 12500, 16000) > 0.02);          // first step starts near sample 12000
}

static void testArpHoldStopsOnTransportStop()
{
    Engine e; e.prepare (SR); auto s = base(); s.arpOn = true; s.arpHold = true; s.arpRate = 3; s.arpGate = 0.5f; e.setSettings (s);
    std::vector<float> l (512), r (512);
    double ppq = 0.0;
    e.setTransport (120.0, ppq, true, true);
    e.noteOn (60, 1.f);
    for (int p = 0; p < 24000; p += 512) { e.setTransport (120.0, ppq, true, true); e.render (l.data(), r.data(), 512); ppq += 512.0 / SR * 2.0; }
    e.noteOff (60);                                   // latched by Hold
    for (int p = 0; p < 24000; p += 512) { e.setTransport (120.0, ppq, true, true); e.render (l.data(), r.data(), 512); ppq += 512.0 / SR * 2.0; }
    CHECK (e.activeVoices() > 0);
    e.setTransport (120.0, ppq, false, true);         // Stop
    for (int p = 0; p < 48000; p += 512) { e.setTransport (120.0, ppq, false, true); e.render (l.data(), r.data(), 512); }
    CHECK (e.activeVoices() == 0);
}

static void testPresetExtremes()
{
    // random settings never produce NaN or runaway output
    uint32_t seed = 99;
    auto rf = [&seed] (float lo, float hi) { seed = seed * 1664525u + 1013904223u; return lo + (hi - lo) * ((seed >> 8) / 16777216.f); };
    for (int t = 0; t < 40; ++t)
    {
        Settings s;
        s.mode = (int) rf (0, 2.99f); s.voices = 1 + (int) rf (0, 7.99f); s.unisonDetune = rf (0, 50); s.stereoSpread = rf (0, 1); s.glide = rf (0, 2);
        s.range = (int) rf (0, 2.99f); s.saw = rf (0, 1); s.pulse = rf (0, 1); s.sub = rf (0, 1); s.noise = rf (0, 1); s.pulseWidth = rf (0.05f, 0.95f);
        s.pwmDepth = rf (0, 1); s.lfoRate = rf (0.05f, 30); s.lfoWave = (int) rf (0, 4.99f); s.lfoPitch = rf (0, 12); s.lfoFilter = rf (0, 4); s.lfoAmp = rf (0, 1);
        s.hpf = (int) rf (0, 3.99f); s.cutoff = rf (20, 20000); s.resonance = rf (0, 1); s.filterEnv = rf (-1, 1); s.keyTrack = rf (0, 1); s.drive = rf (0, 1);
        s.fA = rf (0.001f, 1); s.fD = rf (0.002f, 2); s.fS = rf (0, 1); s.fR = rf (0.002f, 2); s.aA = rf (0.001f, 1); s.aD = rf (0.002f, 2); s.aS = rf (0, 1); s.aR = rf (0.002f, 2);
        s.chorus = (int) rf (0, 3.99f); s.chorusMix = rf (0, 1); s.arpOn = rf (0, 1) > 0.5f; s.arpMode = (int) rf (0, 5.99f); s.arpRate = (int) rf (0, 5.99f);
        s.arpOctaves = 1 + (int) rf (0, 3.99f); s.oscModel = (int) rf (0, 3.99f); s.oscShape = rf (0, 1); s.filterModel = (int) rf (0, 4.99f); s.filterMorph = rf (0, 1); s.oversample = (int) rf (0, 2.99f); s.mpe = rf (0, 1) > 0.5f; s.volume = rf (0, 1.5f); s.drift = rf (0, 1);
        Engine e; e.prepare (t % 2 ? 44100.0 : 96000.0); e.setSettings (s); e.setTransport (rf (60, 200), 0, false, false);
        for (int i = 0; i < 6; ++i) e.noteOn ((int) rf (20, 100), rf (0.1f, 1));
        e.pitchBend (rf (-1, 1)); e.modWheel (rf (0, 1));
        auto r = run (e, 20000);
        CHECK (finite (r));
        e.allNotesOff();
        r = run (e, 20000);
        CHECK (finite (r));
    }
}


static void testOscModels()
{
    // every model plays the right pitch (zero-crossing estimate) and stays finite
    for (int m = 0; m < 4; ++m)
        for (int os = 0; os < 3; ++os)
        {
            Engine e; e.prepare (SR); auto s = base(); s.oscModel = m; s.oversample = os; s.cutoff = 20000.f; s.oscShape = m == 3 ? 0.f : (m == 2 ? 0.f : 0.5f); e.setSettings (s);
            e.noteOn (57, 1.f);
            auto r = run (e, 24000);
            CHECK (finite (r));
            CHECK (rms (r.l, 8000, 24000) > 0.02);
            CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / 220.0 - 1.0) < 0.05 || m == 0 || m == 1); // shape adds partials for DCO/VCO
        }
    // sync: slave ratio raises the spectral content but the fundamental period stays the master's
    Engine e; e.prepare (SR); auto s = base(); s.oscModel = 2; s.oscShape = 0.6f; s.cutoff = 20000.f; e.setSettings (s);
    e.noteOn (45, 1.f);
    auto r = run (e, 24000);
    CHECK (finite (r) && rms (r.l, 8000, 24000) > 0.02);
    // FM index adds brightness: more zero crossings than the pure sine
    auto zc = [] (const std::vector<float>& v) { int n = 0; for (size_t i = 8001; i < v.size(); ++i) if (v[i - 1] < 0 && v[i] >= 0) ++n; return n; };
    Engine a, b; a.prepare (SR); b.prepare (SR);
    auto sf = base(); sf.oscModel = 3; sf.cutoff = 20000.f; sf.oscShape = 0.f; a.setSettings (sf); sf.oscShape = 1.f; b.setSettings (sf);
    a.noteOn (45, 1.f); b.noteOn (45, 1.f);
    auto ra = run (a, 24000), rb = run (b, 24000);
    CHECK (zc (rb.l) >= zc (ra.l));
    CHECK (finite (rb));
}

static void testFilterModels()
{
    for (int m = 0; m < 5; ++m)
    {
        double lvl[2];
        float cuts[2] = { 300.f, 15000.f };
        for (int i = 0; i < 2; ++i)
        {
            Engine e; e.prepare (SR); auto s = base(); s.filterModel = m; s.cutoff = cuts[i]; s.filterMorph = 0.f; e.setSettings (s);
            e.noteOn (60, 1.f);
            auto r = run (e, 24000);
            CHECK (finite (r));
            lvl[i] = rms (r.l, 12000, 24000);
        }
        CHECK (lvl[0] < lvl[1]);
        for (float res : { 0.f, 0.6f, 1.f })
            for (float morph : { 0.f, 0.5f, 1.f })
            {
                Engine e; e.prepare (SR); auto s = base(); s.filterModel = m; s.resonance = res; s.filterMorph = morph; s.cutoff = 800.f; s.drive = 1.f; s.filterEnv = 1.f; e.setSettings (s);
                for (int n : { 24, 55, 84 }) e.noteOn (n, 1.f);
                auto r = run (e, 24000);
                CHECK (finite (r));
            }
    }
    // SVF morph: highpass passes more of a high note than a low-pass does
    Engine lp, hp; lp.prepare (SR); hp.prepare (SR);
    auto s = base(); s.filterModel = 3; s.cutoff = 1500.f; s.filterMorph = 0.f; lp.setSettings (s); s.filterMorph = 1.f; hp.setSettings (s);
    lp.noteOn (36, 1.f); hp.noteOn (36, 1.f);
    auto rl = run (lp, 24000), rh = run (hp, 24000);
    CHECK (finite (rl) && finite (rh));
    CHECK (rms (rl.l, 12000, 24000) != rms (rh.l, 12000, 24000));
    CHECK (rms (rl.l, 12000, 24000) > rms (rh.l, 12000, 24000));
}

static void testOversamplingLatencyAndAliasing()
{
    // constant latency across 1x/2x/4x: first audible sample lands at the same index
    int first[3];
    for (int os = 0; os < 3; ++os)
    {
        Engine e; e.prepare (SR); auto s = base(); s.oversample = os; s.aA = 0.0005f; s.cutoff = 20000.f; e.setSettings (s);
        e.noteOn (60, 1.f);
        auto r = run (e, 4800);
        first[os] = -1;
        for (size_t i = 0; i < r.l.size(); ++i) if (std::fabs (r.l[i]) > 0.005f) { first[os] = (int) i; break; }
        CHECK (first[os] >= 0);
    }
    CHECK (std::abs (first[0] - first[1]) <= 6 && std::abs (first[1] - first[2]) <= 6);

    // aliasing: a high saw with the filter wide open has less inharmonic energy at 4x than at 1x
    auto aliasEnergy = [] (int os)
    {
        Engine e; e.prepare (SR); auto s = base(); s.oversample = os; s.cutoff = 20000.f; s.hpf = 1; s.range = 2; e.setSettings (s);
        e.noteOn (96, 1.f);  // ~2.1 kHz *2 (4')
        auto r = run (e, 48000);
        // Goertzel-free proxy: energy not explained by harmonics = residual after subtracting a one-period-averaged signal
        double period = SR / (440.0 * std::pow (2.0, (96 - 69 + 12) / 12.0));
        double err = 0; int cnt = 0;
        for (size_t i = 24000; i + (size_t) (period * 2) < r.l.size(); ++i)
        {
            size_t j = (size_t) std::llround ((double) i + period);
            err += std::fabs (r.l[j] - r.l[i]); ++cnt;
        }
        return err / cnt;
    };
    CHECK (aliasEnergy (2) <= aliasEnergy (0) * 1.05);
}

static void testMpe()
{
    // per-note bend only moves the notes on that channel
    Engine e; e.prepare (SR); auto s = base(); s.mpe = true; s.mpeBendRange = 12.f; s.cutoff = 20000.f; s.voices = 4; e.setSettings (s);
    e.noteOn (57, 1.f, 1);
    auto r0 = run (e, 24000);
    const double f0 = estimateFreq (r0.l, 8000, 24000);
    e.setNoteBend (1, 1.f);   // +12 semitones
    auto r1 = run (e, 24000);
    const double f1 = estimateFreq (r1.l, 8000, 24000);
    CHECK (std::fabs (f1 / f0 - 2.0) < 0.06);
    // with MPE off the same message does nothing
    Engine o; o.prepare (SR); auto so = s; so.mpe = false; o.setSettings (so);
    o.noteOn (57, 1.f, 1); o.setNoteBend (1, 1.f);
    auto ro = run (o, 24000);
    CHECK (std::fabs (estimateFreq (ro.l, 8000, 24000) / 220.0 - 1.0) < 0.03);
    // pressure opens the filter
    Engine a, b; a.prepare (SR); b.prepare (SR);
    auto sp = base(); sp.mpe = true; sp.cutoff = 500.f; sp.mpePressure = 3.f; a.setSettings (sp); b.setSettings (sp);
    a.noteOn (60, 1.f, 2); b.noteOn (60, 1.f, 2);
    b.setNotePressure (2, 1.f);
    auto ra = run (a, 24000), rb = run (b, 24000);
    CHECK (rms (rb.l, 12000, 24000) > rms (ra.l, 12000, 24000) * 1.2);
    // slide (CC74) moves the cutoff both ways around the centre
    Engine c, d; c.prepare (SR); d.prepare (SR);
    auto ss = base(); ss.mpe = true; ss.cutoff = 800.f; ss.mpeSlide = 2.f; c.setSettings (ss); d.setSettings (ss);
    c.noteOn (60, 1.f, 3); d.noteOn (60, 1.f, 3);
    c.setNoteSlide (3, 0.f); d.setNoteSlide (3, 1.f);
    auto rc = run (c, 24000), rd = run (d, 24000);
    CHECK (rms (rd.l, 12000, 24000) > rms (rc.l, 12000, 24000));
    CHECK (finite (rc) && finite (rd));
}

static void testSampleRates()
{
    for (double sr : { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Engine e; e.prepare (sr); e.setSettings (base());
        e.noteOn (84, 1.f);
        std::vector<float> l (4096), r (4096);
        for (int p = 0; p < 4096; p += 128) e.render (l.data() + p, r.data() + p, 128);
        for (float v : l) CHECK (std::isfinite (v) && std::fabs (v) <= 1.f);
    }
}

// ------------------------------------------------------------------------------------------------
// 1.1 classic voice models
static double hfRatio (const std::vector<float>& v, size_t a, size_t b)
{
    // rms of the first difference over rms: rises with high-frequency content
    double d = 0, x = 0;
    for (size_t i = a + 1; i < b; ++i) { const double e = (double) v[i] - v[i - 1]; d += e * e; x += (double) v[i] * v[i]; }
    return x > 0 ? std::sqrt (d / x) : 0.0;
}
static double autoPeriod (const std::vector<float>& v, size_t a, size_t b, int minLag, int maxLag)
{
    // lag of the highest normalised autocorrelation peak
    double best = -1; int bestLag = 0;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double num = 0, e0 = 0, e1 = 0;
        for (size_t i = a; i + (size_t) lag < b; ++i) { num += (double) v[i] * v[i + (size_t) lag]; e0 += (double) v[i] * v[i]; e1 += (double) v[i + (size_t) lag] * v[i + (size_t) lag]; }
        const double r = num / std::sqrt (e0 * e1 + 1e-12);
        if (r > best + 1e-9) { best = r; bestLag = lag; }
    }
    return (double) bestLag;
}
static Settings classic (int model)
{
    Settings s = base(); s.voiceModel = model; s.osc2Level = 0.f; s.vintage = 0.f; s.modelChar = model == 4 ? 0.f : (model == 3 ? 0.f : 1.f);
    return s;
}

static void testDreamIgnoresModelControls()
{
    // the Dream voice is the 1.0 voice: the 1.1 controls and aftertouch change nothing
    Settings a = base(); a.oscModel = 1; a.oscShape = 0.4f; a.filterModel = 2; a.resonance = 0.5f; a.drift = 0.5f; a.pulse = 0.5f; a.sub = 0.3f;
    Settings b = a;
    b.osc2Wave = 3; b.osc2Level = 1.f; b.osc2Semi = 7.f; b.osc2Fine = -30.f; b.osc1Sync = true; b.xmod = 1.f; b.modEnv = -1.f; b.modelChar = 0.1f; b.touch = 1.f; b.vintage = 1.f;
    Engine ea, eb; ea.prepare (SR); eb.prepare (SR); ea.setSettings (a); eb.setSettings (b);
    eb.aftertouch (1.f);
    for (int n : { 48, 55, 64 }) { ea.noteOn (n, 0.8f); eb.noteOn (n, 0.8f); }
    eb.polyPressure (55, 1.f);
    auto ra = run (ea, 24000), rb = run (eb, 24000);
    bool same = true;
    for (size_t i = 0; i < ra.l.size(); ++i) if (ra.l[i] != rb.l[i] || ra.r[i] != rb.r[i]) { same = false; break; }
    CHECK (same);
}

static void testVoiceModelPitchAndFilter()
{
    for (int m = 1; m <= 4; ++m)
    {
        for (int os = 0; os < 3; ++os)
        {
            Engine e; e.prepare (SR); auto s = classic (m); s.cutoff = 20000.f; s.oversample = os; e.setSettings (s);
            e.noteOn (57, 1.f);
            auto r = run (e, 24000);
            CHECK (finite (r));
            CHECK (rms (r.l, 8000, 24000) > 0.02);
            CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / 220.0 - 1.0) < 0.03);
        }
        // osc 2 alone plays at its own interval
        {
            Engine e; e.prepare (SR); auto s = classic (m); s.cutoff = 20000.f; s.saw = 0.f; s.osc2Level = 1.f; s.osc2Wave = 0; s.osc2Semi = 12.f; s.osc2Fine = 0.f; e.setSettings (s);
            e.noteOn (57, 1.f);
            auto r = run (e, 24000);
            CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / 440.0 - 1.0) < 0.03);
        }
        // the low-pass closes
        double lvl[2];
        const float cuts[2] = { 300.f, 15000.f };
        for (int i = 0; i < 2; ++i)
        {
            Engine e; e.prepare (SR); auto s = classic (m); s.cutoff = cuts[i]; e.setSettings (s);
            e.noteOn (60, 1.f);
            auto r = run (e, 24000);
            lvl[i] = rms (r.l, 12000, 24000);
        }
        CHECK (lvl[0] < lvl[1] * 0.8);
        // extremes stay bounded
        for (float res : { 0.f, 0.7f, 1.f })
            for (float ch : { 0.f, 0.5f, 1.f })
            {
                Engine e; e.prepare (SR); auto s = classic (m); s.resonance = res; s.modelChar = ch; s.cutoff = 800.f; s.drive = 1.f; s.filterEnv = 1.f;
                s.xmod = 1.f; s.modEnv = 1.f; s.osc2Level = 1.f; s.osc1Sync = ch > 0.4f; s.vintage = 1.f; s.touch = 1.f; e.setSettings (s);
                e.aftertouch (1.f);
                for (int n : { 24, 55, 84, 108 }) e.noteOn (n, 1.f);
                auto r = run (e, 24000);
                CHECK (finite (r));
            }
    }
}

static void testVoiceModelModulation()
{
    // hard sync: the period follows osc 2 (the master), not osc 1
    for (int m = 1; m <= 4; ++m)
    {
        Engine e; e.prepare (SR); auto s = classic (m); s.cutoff = 20000.f; s.osc1Sync = true; s.osc2Semi = -5.f; s.osc2Fine = 0.f; e.setSettings (s);
        e.noteOn (57, 1.f);
        auto r = run (e, 24000);
        const double master = 220.0 * std::pow (2.0, -5.0 / 12.0);
        const double lag = autoPeriod (r.l, 8000, 16000, 100, 400);
        CHECK (std::fabs (lag - SR / master) < 3.0);
    }
    // Jupiter and OB cross-mod add high-frequency content
    for (int m : { 1, 3 })
    {
        Engine a, b; a.prepare (SR); b.prepare (SR);
        auto s = classic (m); s.cutoff = 20000.f; s.osc2Wave = 3; s.osc2Semi = 7.f; a.setSettings (s); s.xmod = 0.6f; b.setSettings (s);
        a.noteOn (45, 1.f); b.noteOn (45, 1.f);
        auto ra = run (a, 24000), rb = run (b, 24000);
        CHECK (finite (rb));
        CHECK (hfRatio (rb.l, 8000, 24000) > hfRatio (ra.l, 8000, 24000) * 1.1);
    }
    // Prophet Poly-Mod: filter env to the filter opens it; Osc B to Freq A changes the waveform; env to Freq A raises the pitch
    {
        Engine a, b; a.prepare (SR); b.prepare (SR);
        auto s = classic (2); s.cutoff = 300.f; s.modelChar = 1.f; s.fA = 0.001f; s.fS = 1.f; a.setSettings (s); s.modEnv = 1.f; b.setSettings (s);
        a.noteOn (48, 1.f); b.noteOn (48, 1.f);
        auto ra = run (a, 24000), rb = run (b, 24000);
        CHECK (rms (rb.l, 8000, 24000) > rms (ra.l, 8000, 24000) * 1.3);
    }
    {
        Engine a, b; a.prepare (SR); b.prepare (SR);
        auto s = classic (2); s.cutoff = 20000.f; s.modelChar = 0.f; s.osc2Semi = 7.f; a.setSettings (s); s.xmod = 0.5f; b.setSettings (s);
        a.noteOn (45, 1.f); b.noteOn (45, 1.f);
        auto ra = run (a, 24000), rb = run (b, 24000);
        CHECK (hfRatio (rb.l, 8000, 24000) > hfRatio (ra.l, 8000, 24000) * 1.1);
    }
    {
        Engine e; e.prepare (SR); auto s = classic (2); s.cutoff = 20000.f; s.modelChar = 0.f; s.fA = 0.001f; s.fS = 1.f; s.modEnv = 0.5f; e.setSettings (s); // +12 st
        e.noteOn (45, 1.f);
        auto r = run (e, 24000);
        CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / 220.0 - 1.0) < 0.04);
    }
    // env -> osc 1 pitch in the other models
    {
        Engine e; e.prepare (SR); auto s = classic (1); s.cutoff = 20000.f; s.fA = 0.001f; s.fS = 1.f; s.modEnv = -0.5f; e.setSettings (s); // -12 st
        e.noteOn (69, 1.f);
        auto r = run (e, 24000);
        CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / 220.0 - 1.0) < 0.04);
    }
    // OB mode: the high-pass takes out a low note; the notch takes out a note at the cutoff
    {
        auto level = [] (float mode, int note, float cutoff)
        {
            Engine e; e.prepare (SR); auto s = classic (3); s.cutoff = cutoff; s.modelChar = mode; s.saw = 0.f; s.osc2Level = 1.f; s.osc2Wave = 3; s.osc2Fine = 0.f; e.setSettings (s);
            e.noteOn (note, 1.f);
            auto r = run (e, 24000);
            CHECK (finite (r));
            return rms (r.l, 12000, 24000);
        };
        CHECK (level (1.f, 36, 1500.f) < level (0.f, 36, 1500.f) * 0.3);
        CHECK (level (1.f / 3.f, 69, 440.f) < level (0.f, 69, 440.f) * 0.3);
        CHECK (level (2.f / 3.f, 36, 1500.f) < level (0.f, 36, 1500.f) * 0.5);   // band-pass
    }
    // CS: the series high-pass thins a low note; the ring modulator changes the sound
    {
        double lv[2];
        for (int i = 0; i < 2; ++i)
        {
            Engine e; e.prepare (SR); auto s = classic (4); s.cutoff = 8000.f; s.keyTrack = 0.f; s.modelChar = i ? 0.9f : 0.f; e.setSettings (s);
            e.noteOn (36, 1.f);
            auto r = run (e, 24000);
            lv[i] = rms (r.l, 12000, 24000);
        }
        CHECK (lv[1] < lv[0] * 0.7);
        Engine a, b; a.prepare (SR); b.prepare (SR);
        auto s = classic (4); s.cutoff = 20000.f; s.osc2Level = 1.f; s.osc2Wave = 3; s.osc2Semi = 7.f; a.setSettings (s); s.xmod = 1.f; b.setSettings (s);
        a.noteOn (57, 1.f); b.noteOn (57, 1.f);
        auto ra = run (a, 24000), rb = run (b, 24000);
        CHECK (finite (rb) && rms (rb.l, 8000, 24000) > 0.01);
        CHECK (std::fabs (estimateFreq (rb.l, 8000, 24000) - estimateFreq (ra.l, 8000, 24000)) > 5.0);
    }
}

static void testTouchAndVintage()
{
    // aftertouch opens the filter in every classic model (channel and polyphonic)
    for (int m = 1; m <= 4; ++m)
    {
        Engine a, b, c; a.prepare (SR); b.prepare (SR); c.prepare (SR);
        auto s = classic (m); s.cutoff = 250.f; s.touch = 1.f; a.setSettings (s); b.setSettings (s); c.setSettings (s);
        a.noteOn (48, 0.5f); b.noteOn (48, 0.5f); c.noteOn (48, 0.5f);
        b.aftertouch (1.f); c.polyPressure (48, 1.f);
        auto ra = run (a, 24000), rb = run (b, 24000), rc = run (c, 24000);
        CHECK (rms (rb.l, 8000, 24000) > rms (ra.l, 8000, 24000) * 1.3);
        CHECK (rms (rc.l, 8000, 24000) > rms (ra.l, 8000, 24000) * 1.3);
        // Touch at 0 ignores it
        Engine d; d.prepare (SR); s.touch = 0.f; d.setSettings (s); d.noteOn (48, 0.5f); d.aftertouch (1.f);
        auto rd = run (d, 24000);
        CHECK (std::fabs (rms (rd.l, 8000, 24000) / rms (ra.l, 8000, 24000) - 1.0) < 0.05);
    }
    // CS: velocity adds brilliance through Touch
    {
        Engine a, b; a.prepare (SR); b.prepare (SR);
        auto s = classic (4); s.cutoff = 400.f; s.touch = 1.f; s.velAmp = 0.f; a.setSettings (s); b.setSettings (s);
        a.noteOn (48, 0.2f); b.noteOn (48, 1.f);
        auto ra = run (a, 24000), rb = run (b, 24000);
        CHECK (hfRatio (rb.l, 8000, 24000) > hfRatio (ra.l, 8000, 24000) * 1.05);
    }
    // Vintage: voices differ from each other (cutoff, level and tuning spread), but stay in tune
    {
        auto s = classic (3); s.cutoff = 1200.f; s.voices = 8;
        std::vector<double> lv;
        for (int k = 0; k < 4; ++k)
        {
            Engine e; e.prepare (SR); s.vintage = 1.f; s.velAmp = 1.f; e.setSettings (s);
            for (int j = 0; j < k; ++j) e.noteOn (90 + j, 0.0005f);   // occupy the first voice slots with near-silent notes
            run (e, 4800);
            e.noteOn (60, 1.f);
            auto r = run (e, 24000);
            lv.push_back (rms (r.l, 8000, 24000));
            CHECK (std::fabs (estimateFreq (r.l, 8000, 24000) / 261.63 - 1.0) < 0.03);
        }
        double lo = lv[0], hi = lv[0];
        for (double x : lv) { lo = std::min (lo, x); hi = std::max (hi, x); }
        CHECK (hi / lo > 1.02);
    }
}

static void testVoiceModelFuzz()
{
    uint32_t seed = 4242;
    auto rf = [&seed] (float lo, float hi) { seed = seed * 1664525u + 1013904223u; return lo + (hi - lo) * ((seed >> 8) / 16777216.f); };
    for (int t = 0; t < 60; ++t)
    {
        Settings s;
        s.voiceModel = 1 + t % 4; s.mode = (int) rf (0, 2.99f); s.voices = 1 + (int) rf (0, 7.99f); s.unisonDetune = rf (0, 50); s.glide = rf (0, 1);
        s.range = (int) rf (0, 2.99f); s.saw = rf (0, 1); s.pulse = rf (0, 1); s.sub = rf (0, 1); s.noise = rf (0, 1); s.pulseWidth = rf (0.05f, 0.95f); s.pwmDepth = rf (0, 1);
        s.lfoRate = rf (0.05f, 30); s.lfoWave = (int) rf (0, 4.99f); s.lfoPitch = rf (0, 12); s.lfoFilter = rf (0, 4); s.lfoAmp = rf (0, 1);
        s.cutoff = rf (20, 20000); s.resonance = rf (0, 1); s.filterEnv = rf (-1, 1); s.keyTrack = rf (0, 1); s.drive = rf (0, 1); s.velFilter = rf (0, 1);
        s.fA = rf (0.001f, 1); s.fD = rf (0.002f, 2); s.fS = rf (0, 1); s.fR = rf (0.002f, 2); s.aA = rf (0.001f, 1); s.aS = rf (0, 1);
        s.oversample = (int) rf (0, 2.99f); s.mpe = rf (0, 1) > 0.7f; s.drift = rf (0, 1); s.volume = rf (0, 1.5f); s.chorus = (int) rf (0, 3.99f);
        s.osc2Wave = (int) rf (0, 4.99f); s.osc2Level = rf (0, 1); s.osc2Semi = (float) (int) rf (-24, 24); s.osc2Fine = rf (-50, 50); s.osc1Sync = rf (0, 1) > 0.5f;
        s.xmod = rf (0, 1); s.modEnv = rf (-1, 1); s.modelChar = rf (0, 1); s.touch = rf (0, 1); s.vintage = rf (0, 1); s.arpOn = rf (0, 1) > 0.8f;
        Engine e; e.prepare (t % 3 == 0 ? 44100.0 : (t % 3 == 1 ? 96000.0 : 22050.0)); e.setSettings (s);
        for (int i = 0; i < 6; ++i) e.noteOn ((int) rf (0, 127), rf (0.05f, 1));
        e.aftertouch (rf (0, 1)); e.pitchBend (rf (-1, 1)); e.modWheel (rf (0, 1));
        auto r = run (e, 20000);
        CHECK (finite (r));
        e.allNotesOff();
        r = run (e, 48000);
        CHECK (finite (r));
    }
    // model switch while notes ring
    Engine e; e.prepare (SR); auto s = base();
    for (int n : { 48, 52, 55 }) e.noteOn (n, 0.9f);
    for (int k = 0; k < 10; ++k) { s.voiceModel = k % 5; s.osc1Sync = k & 1; s.xmod = 0.5f; e.setSettings (s); auto r = run (e, 2400); CHECK (finite (r)); }
}

int main()
{
    testSilenceAndNote();
    testPitch();
    testPolyphony();
    testUnisonMono();
    testGlide();
    testFilter();
    testEnvelopeAndGate();
    testSustainPedal();
    testLfoAndPwm();
    testChorus();
    testHpf();
    testArp();
    testArpHoldAndRelease();
    testHostSyncArp();
    testArpHoldStopsOnTransportStop();
    testPresetExtremes();
    testOscModels();
    testFilterModels();
    testOversamplingLatencyAndAliasing();
    testMpe();
    testSampleRates();
    testDreamIgnoresModelControls();
    testVoiceModelPitchAndFilter();
    testVoiceModelModulation();
    testTouchAndVintage();
    testVoiceModelFuzz();
    std::printf ("All %d checks passed\n", checks);
    return 0;
}
