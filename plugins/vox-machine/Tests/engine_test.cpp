// Vox Machine engine tests (no JUCE). Exit code 0 = all passed.
#include "Engine/Lpc.h"
#include "Engine/VoxEngine.h"
#include "Presets.h"
#include <chrono>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace vm;

static int failures = 0;
#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        if (! (cond)) { ++failures; std::printf ("  FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } \
    } while (0)

static float rms (const std::vector<float>& x, size_t from = 0)
{
    double s = 0;
    for (size_t i = from; i < x.size(); ++i) s += (double) x[i] * x[i];
    return (float) std::sqrt (s / (double) std::max<size_t> (1, x.size() - from));
}

// A sung-vowel stand-in: band-limited pulse train at f0 through three formant resonators.
static std::vector<float> synthVowel (double sr, float f0, float seconds, float f1, float f2, float f3, float amp = 0.2f)
{
    const int n = (int) (seconds * sr);
    std::vector<float> x ((size_t) n);
    dsp::Biquad r1, r2, r3;
    r1.bandPass (sr, f1, 8); r2.bandPass (sr, f2, 10); r3.bandPass (sr, f3, 12);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        // sum of harmonics with -6 dB/oct rolloff (glottal-ish)
        float s = 0;
        for (int h = 1; h * f0 < 0.45 * sr && h < 60; ++h) s += std::sin ((float) (ph * h)) / (float) h;
        ph += 2.0 * 3.141592653589793 * f0 / sr;
        x[(size_t) i] = s;
    }
    for (auto& v : x) v = r1.process (v) * 1.0f + r2.process (v) * 0.5f + r3.process (v) * 0.25f;
    float peak = 0;
    for (auto v : x) peak = std::max (peak, std::fabs (v));
    for (auto& v : x) v *= amp / std::max (1.0e-6f, peak);
    return x;
}

struct Run { std::vector<float> l, r; };

static Run render (VoxEngine& e, const std::vector<float>& voice, int block = 256, const std::vector<float>* sc = nullptr)
{
    Run out;
    out.l.assign (voice.size(), 0.0f);
    out.r.assign (voice.size(), 0.0f);
    for (size_t i = 0; i < voice.size(); i += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, voice.size() - i);
        e.process (voice.data() + i, voice.data() + i, sc ? sc->data() + i : nullptr, sc ? sc->data() + i : nullptr,
                   out.l.data() + i, out.r.data() + i, n);
    }
    return out;
}

static bool allFinite (const Run& r, float limit = 1.6f)
{
    for (size_t i = 0; i < r.l.size(); ++i)
        if (! dsp::isFinite (r.l[i]) || ! dsp::isFinite (r.r[i]) || std::fabs (r.l[i]) > limit || std::fabs (r.r[i]) > limit) return false;
    return true;
}

// Energy of x in a band (4th-order band-pass), skipping the first `skip` samples.
static float bandEnergy (const std::vector<float>& x, double sr, float hz, size_t skip)
{
    dsp::Biquad a, b;
    a.bandPass (sr, hz, 4); b.bandPass (sr, hz, 4);
    double s = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const float y = b.process (a.process (x[i]));
        if (i >= skip) s += (double) y * y;
    }
    return (float) s;
}

static float centroid (const std::vector<float>& x, double sr, size_t skip)
{
    double num = 0, den = 0;
    for (float hz = 150; hz < 8000; hz *= 1.25f)
    {
        const double e = bandEnergy (x, sr, hz, skip);
        num += e * std::log2 (hz);
        den += e;
    }
    return den > 0 ? (float) std::exp2 (num / den) : 0.0f;
}

static ParamValues base (int mode)
{
    auto p = defaultParamValues();
    p[P_Mode] = (float) mode;
    p[P_Ensemble] = 0;
    p[P_Sibilance] = 0;
    p[P_Noise] = 0;
    p[P_Hold] = 0;
    p[P_VowelMix] = 0;
    return p;
}

static void testLevinson()
{
    std::printf ("LPC: Levinson recovers a known AR(2) process\n");
    // x[n] = 1.3 x[n-1] - 0.6 x[n-2] + e  =>  A(z) = 1 - 1.3 z^-1 + 0.6 z^-2
    dsp::Rng rng (7);
    std::vector<float> x (8192);
    float x1 = 0, x2 = 0;
    for (auto& v : x) { v = 1.3f * x1 - 0.6f * x2 + rng.bipolar() * 0.1f; x2 = x1; x1 = v; }
    double r[3], a[3], k[3], tmp[3];
    dsp::autocorrelate (x.data(), (int) x.size(), 2, r, 1.0e9); // huge sr => lag window ~ off
    const double err = dsp::levinson (r, 2, a, k, tmp);
    CHECK (std::fabs (a[1] + 1.3) < 0.05 && std::fabs (a[2] - 0.6) < 0.05, "a1=%f a2=%f", a[1], a[2]);
    CHECK (err > 0, "err %f", err);
}

static void testSilence()
{
    std::printf ("Silence: no voice -> no output (Vocoder, Talkbox, Choir without hold)\n");
    for (int mode = 0; mode < 3; ++mode)
    {
        VoxEngine e;
        e.prepare (48000, 512);
        e.setParams (base (mode));
        e.noteOn (60, 0.8f);
        std::vector<float> zero (48000, 0.0f);
        auto out = render (e, zero);
        CHECK (rms (out.l) < 1.0e-4f && allFinite (out), "mode %d rms %g", mode, rms (out.l));
    }
    std::printf ("Silence: voice but no MIDI note -> no output\n");
    for (int mode = 0; mode < 3; ++mode)
    {
        VoxEngine e;
        e.prepare (48000, 512);
        e.setParams (base (mode));
        auto v = synthVowel (48000, 140, 1.0f, 700, 1200, 2600);
        auto out = render (e, v);
        CHECK (rms (out.l) < 1.0e-4f, "mode %d rms %g", mode, rms (out.l));
    }
}

static void testLevelsAndFormants()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int mode = 0; mode < 3; ++mode)
        {
            std::printf ("Voicing: %s at %.0f Hz keeps the voice's level and formants\n", kModeNames[mode], sr);
            VoxEngine e;
            e.prepare (sr, 512);
            e.setParams (base (mode));
            e.noteOn (48, 1.0f);
            e.noteOn (55, 1.0f);
            auto v = synthVowel (sr, 140, 1.5f, 700, 1200, 2600);
            auto out = render (e, v, 333);
            const size_t skip = (size_t) (0.3 * sr);
            const float inR = rms (v, skip), outR = rms (out.l, skip);
            const float db = dsp::gainToDb (outR / inR);
            CHECK (allFinite (out), "non-finite or over-range output");
            std::printf ("  level %+.1f dB\n", db);
            CHECK (db > -12.0f && db < 6.0f, "level %+.1f dB (in %.4f out %.4f)", db, inR, outR);
            // the first formant region must be louder than the valley between F2 and F3
            const float f1 = bandEnergy (out.l, sr, 700, skip), valley = bandEnergy (out.l, sr, 1900, skip);
            CHECK (f1 > valley * 2.0f, "F1/valley ratio %.2f", f1 / std::max (1e-12f, valley));
            // and the output spectrum should resemble the input's envelope (log-band correlation)
            std::vector<double> a, b;
            for (float hz = 200; hz < 5000; hz *= 1.3f)
            {
                a.push_back (std::log10 (bandEnergy (v, sr, hz, skip) + 1e-12));
                b.push_back (std::log10 (bandEnergy (out.l, sr, hz, skip) + 1e-12));
            }
            double ma = 0, mb = 0;
            for (size_t i = 0; i < a.size(); ++i) { ma += a[i]; mb += b[i]; }
            ma /= (double) a.size(); mb /= (double) b.size();
            double sab = 0, saa = 0, sbb = 0;
            for (size_t i = 0; i < a.size(); ++i) { sab += (a[i] - ma) * (b[i] - mb); saa += (a[i] - ma) * (a[i] - ma); sbb += (b[i] - mb) * (b[i] - mb); }
            const double corr = sab / std::sqrt (saa * sbb + 1e-20);
            CHECK (corr > 0.6, "envelope correlation %.2f", corr);
        }
}

static void testFormantShift()
{
    for (int mode = 0; mode < 2; ++mode)
    {
        std::printf ("Formant: +7 st raises the spectral centroid, -7 st lowers it (%s)\n", kModeNames[mode]);
        float c[3];
        const float shifts[3] = { -7, 0, 7 };
        for (int s = 0; s < 3; ++s)
        {
            VoxEngine e;
            e.prepare (48000, 512);
            auto p = base (mode);
            p[P_Formant] = shifts[s];
            e.setParams (p);
            e.noteOn (48, 1.0f);
            auto v = synthVowel (48000, 140, 1.0f, 700, 1200, 2600);
            auto out = render (e, v);
            c[s] = centroid (out.l, 48000, 12000);
        }
        CHECK (c[0] < c[1] && c[1] < c[2], "centroids %.0f %.0f %.0f", c[0], c[1], c[2]);
    }
}

static void testFollow()
{
    std::printf ("Follow voice: tracks a sung A3 and builds the chord in A minor\n");
    VoxEngine e;
    e.prepare (48000, 512);
    auto p = base (ModeVocoder);
    p[P_Carrier] = CarrierFollow;
    p[P_Key] = 9;
    p[P_Scale] = 2;
    p[P_Chord] = 3;
    e.setParams (p);
    auto v = synthVowel (48000, 220.0f, 0.8f, 700, 1200, 2600);
    auto out = render (e, v);
    int notes[8];
    const int c = e.heldNotes (notes, 8);
    std::set<int> got (notes, notes + c);
    CHECK (got == std::set<int> ({ 57, 60, 64 }), "got %d notes: %d %d %d", c, c > 0 ? notes[0] : -1, c > 1 ? notes[1] : -1, c > 2 ? notes[2] : -1);
    CHECK (std::fabs (e.trackedMidi() - 57.0f) < 0.3f, "tracked %.2f", e.trackedMidi());
    CHECK (rms (out.l, 12000) > 0.005f, "follow output too quiet %.5f", rms (out.l, 12000));

    std::printf ("Follow voice: releases when the voice stops\n");
    std::vector<float> zero (24000, 0.0f);
    auto tail = render (e, zero);
    CHECK (e.heldNotes (notes, 8) == 0, "notes still held");
    CHECK (rms (std::vector<float> (tail.l.end() - 4800, tail.l.end())) < 1e-4f, "tail not silent");
}

static void testSidechain()
{
    std::printf ("Sidechain carrier: a sidechained saw is voiced; no sidechain is silent\n");
    VoxEngine e;
    e.prepare (48000, 512);
    auto p = base (ModeTalkbox);
    p[P_Carrier] = CarrierSidechain;
    e.setParams (p);
    auto v = synthVowel (48000, 140, 1.0f, 700, 1200, 2600);
    std::vector<float> saw (v.size());
    double ph = 0;
    for (auto& s : saw) { s = (float) (2.0 * ph - 1.0) * 0.3f; ph += 110.0 / 48000.0; if (ph >= 1) ph -= 1; }
    auto out = render (e, v, 256, &saw);
    CHECK (rms (out.l, 12000) > 0.01f && allFinite (out), "sidechain output %.5f", rms (out.l, 12000));
    VoxEngine e2;
    e2.prepare (48000, 512);
    e2.setParams (p);
    auto out2 = render (e2, v);
    CHECK (rms (out2.l) < 1e-4f, "no-sidechain output %.6f", rms (out2.l));
}

static void testChoirHold()
{
    std::printf ("Choir: Vowel Hold sings with no voice; without Hold it is silent\n");
    for (int hold = 0; hold < 2; ++hold)
    {
        VoxEngine e;
        e.prepare (48000, 512);
        auto p = base (ModeChoir);
        p[P_Hold] = (float) hold;
        p[P_VowelMix] = 0.3f;
        e.setParams (p);
        e.noteOn (57, 1.0f);
        std::vector<float> zero (48000, 0.0f);
        auto out = render (e, zero);
        const float r = rms (out.l, 12000);
        if (hold) CHECK (r > 0.02f && r < 0.5f && allFinite (out), "hold rms %.4f", r);
        else CHECK (r < 1e-4f, "no-hold rms %.6f", r);
    }
}

static void testFreeze()
{
    std::printf ("Freeze: the vocoder keeps the last vowel after the voice stops\n");
    VoxEngine e;
    e.prepare (48000, 512);
    auto p = base (ModeVocoder);
    e.setParams (p);
    e.noteOn (48, 1.0f);
    auto v = synthVowel (48000, 140, 0.5f, 700, 1200, 2600);
    render (e, v);
    p[P_Freeze] = 1;
    e.setParams (p);
    std::vector<float> zero (24000, 0.0f);
    auto out = render (e, zero);
    CHECK (rms (out.l, 4800) > 0.01f, "frozen output %.5f", rms (out.l, 4800));
}

static void testFuzz()
{
    std::printf ("Fuzz: random parameters, block sizes and sample rates stay finite and bounded\n");
    dsp::Rng rng (42);
    const auto& table = paramTable();
    for (double sr : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        VoxEngine e;
        e.prepare (sr, 4096);
        auto v = synthVowel (sr, 180, 0.4f, 600, 1500, 2500, 0.9f);
        std::vector<float> loud (v.size());
        for (size_t i = 0; i < v.size(); ++i) loud[i] = rng.bipolar() * 0.9f + v[i];
        for (int it = 0; it < 14; ++it)
        {
            ParamValues p {};
            for (size_t i = 0; i < NumParams; ++i)
            {
                const auto& t = table[i];
                float x = t.min + rng.unipolar() * (t.max - t.min);
                if (t.type != PType::Float) x = std::round (x);
                p[i] = x;
            }
            p[P_Output] = std::min (p[P_Output], 12.0f);
            e.setParams (p);
            for (int k = 0; k < 4; ++k) e.noteOn (36 + (int) (rng.unipolar() * 60), rng.unipolar());
            e.setPitchBend (rng.bipolar() * 2.0f);
            const int block = 1 + (int) (rng.unipolar() * 2000);
            auto out = render (e, it % 2 ? loud : v, block, &loud);
            CHECK (allFinite (out, 1.51f), "sr %.0f iteration %d", sr, it);
            if (it % 5 == 4) e.allNotesOff();
        }
    }
}

static void testNanRecovery()
{
    std::printf ("Safety: NaN/Inf input is muted and the engine recovers\n");
    VoxEngine e;
    e.prepare (48000, 512);
    e.setParams (base (ModeTalkbox));
    e.noteOn (48, 1.0f);
    auto v = synthVowel (48000, 140, 0.5f, 700, 1200, 2600);
    for (size_t i = 4000; i < 4100; ++i) v[i] = (i & 1) ? std::nanf ("") : INFINITY;
    auto out = render (e, v);
    CHECK (allFinite (out), "non-finite output after bad input");
    e.noteOn (48, 1.0f);
    auto v2 = synthVowel (48000, 140, 0.5f, 700, 1200, 2600);
    auto out2 = render (e, v2);
    CHECK (allFinite (out2) && rms (out2.l, 9600) > 0.01f, "did not recover (%.5f)", rms (out2.l, 9600));
}

static void testPresets()
{
    std::printf ("Presets: count, unique names, values in range, every preset renders\n");
    const auto& ps = factoryPresets();
    CHECK (ps.size() >= 30, "only %zu presets", ps.size());
    std::set<std::string> names;
    const auto& table = paramTable();
    for (const auto& p : ps)
    {
        CHECK (names.insert (p.name).second, "duplicate name %s", p.name.c_str());
        for (size_t i = 0; i < NumParams; ++i)
            CHECK (p.values[i] >= table[i].min && p.values[i] <= table[i].max, "%s: %s = %f", p.name.c_str(), table[i].id, p.values[i]);
        VoxEngine e;
        e.prepare (48000, 512);
        e.setParams (p.values);
        e.noteOn (55, 0.9f);
        e.noteOn (62, 0.9f);
        auto v = synthVowel (48000, 196, 0.6f, 650, 1100, 2500);
        auto out = render (e, v, 480, &v);
        CHECK (allFinite (out, 1.51f), "%s not finite/bounded", p.name.c_str());
        const float r = rms (out.l, 9600);
        CHECK (r > 0.003f, "%s is silent (%.5f)", p.name.c_str(), r);
    }
}

static void testCpu()
{
    std::printf ("CPU: worst case (40 bands / Choir, 8 notes x 8 unison x 3 layers) at 48 kHz\n");
    for (int mode = 0; mode < 3; ++mode)
    {
        VoxEngine e;
        e.prepare (48000, 512);
        auto p = defaultParamValues();
        p[P_Mode] = (float) mode;
        p[P_Bands] = 40;
        p[P_Voices] = 8;
        p[P_Stack] = 3;
        p[P_Ensemble] = 1;
        e.setParams (p);
        for (int k = 0; k < 8; ++k) e.noteOn (48 + k * 3, 1.0f);
        auto v = synthVowel (48000, 140, 5.0f, 700, 1200, 2600);
        const auto t0 = std::chrono::steady_clock::now();
        render (e, v, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double rt = 5.0 / secs;
        std::printf ("  %s: %.1fx real time\n", kModeNames[mode], rt);
        CHECK (rt > 3.0, "%s too slow: %.2fx real time", kModeNames[mode], rt);
    }
}

int main()
{
    testLevinson();
    testSilence();
    testLevelsAndFormants();
    testFormantShift();
    testFollow();
    testSidechain();
    testChoirHold();
    testFreeze();
    testFuzz();
    testNanRecovery();
    testPresets();
    testCpu();
    if (failures == 0) std::printf ("All Vox Machine engine tests passed\n");
    else std::printf ("%d check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
