// Glass Keys - engine tests (no JUCE).
#include "../Source/DSP/FmEngine.h"
#include "../Source/Presets.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace gk;
static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Result { float peak = 0, rms = 0, diffRms = 0; bool finite = true; int tailVoices = 0; };

static Result renderNote (const Patch& p, int note, float vel, double holdSec, double totalSec, double sr = 48000.0)
{
    Engine e; e.prepare (sr);
    std::vector<float> L (256), R (256);
    Result r; double sum = 0, dsum = 0; long n = 0; float prev = 0;
    const long total = (long) (totalSec * sr), hold = (long) (holdSec * sr);
    long pos = 0; bool on = false, off = false;
    while (pos < total)
    {
        if (!on) { e.noteOn (note, vel, p); on = true; }
        if (!off && pos >= hold) { e.noteOff (note); off = true; }
        e.render (p, L.data(), R.data(), 256);
        for (int i = 0; i < 256; ++i)
        {
            const float x = std::fabs (L[(size_t) i]) > std::fabs (R[(size_t) i]) ? L[(size_t) i] : R[(size_t) i];
            if (!std::isfinite (x) || !std::isfinite (R[(size_t) i])) r.finite = false;
            r.peak = std::max (r.peak, std::fabs (x));
            sum += x * x; dsum += (x - prev) * (x - prev); prev = x; ++n;
        }
        pos += 256;
    }
    r.rms = (float) std::sqrt (sum / (double) n); r.diffRms = (float) std::sqrt (dsum / (double) n);
    r.tailVoices = e.activeVoices();
    return r;
}

int main()
{
    const auto& presets = factoryPresets();
    std::printf ("%zu factory presets, %d parameters\n", presets.size(), kNumParams);
    CHECK (presets.size() >= 30, "need at least 30 presets");

    // 1. every preset: finite, audible, bounded, and every voice eventually dies
    for (const auto& pr : presets)
        for (int note : { 36, 60, 96 })
        {
            const auto r = renderNote (pr.patch, note, 0.8f, 1.0, 3.0);
            CHECK (r.finite, "%s note %d not finite", pr.name.c_str(), note);
            CHECK (r.peak > 0.005f, "%s note %d silent (peak %g)", pr.name.c_str(), note, (double) r.peak);
            CHECK (r.peak < 1.6f, "%s note %d too loud (peak %g)", pr.name.c_str(), note, (double) r.peak);
        }
    for (const auto& pr : presets)
    {
        const auto r = renderNote (pr.patch, 60, 0.8f, 0.5, 40.0, 24000.0);
        CHECK (r.tailVoices == 0, "%s voice never finished after release", pr.name.c_str());
    }

    // 2. brightness macro raises high-frequency content
    {
        Patch lo = presets[0].patch, hi = presets[0].patch;
        lo.g (Bright) = 0.1f; hi.g (Bright) = 0.9f;
        const auto a = renderNote (lo, 60, 0.8f, 1.0, 1.5), b = renderNote (hi, 60, 0.8f, 1.0, 1.5);
        std::printf ("brightness: diff/rms low %.3f high %.3f\n", (double) (a.diffRms / a.rms), (double) (b.diffRms / b.rms));
        CHECK (b.diffRms / b.rms > a.diffRms / a.rms * 1.2f, "Brightness macro does not brighten");
    }
    // 3. decay macro lengthens tails
    {
        Patch s = presets[0].patch, l = presets[0].patch;
        s.g (Decay) = 0.1f; l.g (Decay) = 0.9f;
        const auto a = renderNote (s, 60, 0.8f, 0.2, 3.0), b = renderNote (l, 60, 0.8f, 0.2, 3.0);
        CHECK (b.rms > a.rms * 1.5f, "Decay macro does not lengthen tails (%g vs %g)", (double) a.rms, (double) b.rms);
    }
    // 4. velocity changes level
    {
        const auto a = renderNote (presets[8].patch, 60, 0.3f, 0.5, 1.0), b = renderNote (presets[8].patch, 60, 1.0f, 0.5, 1.0);
        CHECK (b.rms > a.rms, "velocity has no effect");
    }
    // 5. algorithm sanity: every algorithm and every waveform stays finite and audible
    for (int a = 0; a < kNumAlgos; ++a)
        for (int w = 0; w < 8; ++w)
        {
            Patch p = presets.back().patch;
            p.g (Algo) = (float) a; p.g (Feedback) = 0.8f;
            for (int o = 0; o < 4; ++o) { p.op (o, OLevel) = 0.9f; p.op (o, OWave) = (float) w; p.op (o, OS) = 0.8f; }
            const auto r = renderNote (p, 60, 1.f, 0.5, 1.0);
            CHECK (r.finite && r.peak > 0.01f && r.peak < 2.5f, "algo %d wave %d bad (peak %g)", a, w, (double) r.peak);
        }
    // 6. polyphony cap and stealing
    {
        Engine e; e.prepare (48000); Patch p = presets[25].patch; std::vector<float> L (512), R (512);
        for (int n = 0; n < 24; ++n) e.noteOn (40 + n, 0.8f, p);
        e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == kMaxVoices, "expected %d voices, got %d", kMaxVoices, e.activeVoices());
        e.allNotesOff (true);
        CHECK (e.activeVoices() == 0, "panic did not clear voices");
    }
    // 7. mono legato keeps one voice
    {
        Engine e; e.prepare (48000); Patch p = presets.back().patch; p.g (Mono) = 1.f; p.g (Glide) = 0.05f;
        std::vector<float> L (512), R (512);
        e.noteOn (60, 0.8f, p); e.noteOn (64, 0.8f, p); e.noteOn (67, 0.8f, p);
        e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 1, "mono mode should use one voice, got %d", e.activeVoices());
        e.noteOff (67); e.noteOff (64); e.noteOff (60);
        for (int i = 0; i < 200; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 0, "mono voice did not release");
    }
    // 8. sustain pedal holds notes
    {
        Engine e; e.prepare (48000); Patch p = presets[23].patch; std::vector<float> L (512), R (512);
        e.sustain (true); e.noteOn (60, 0.8f, p); e.noteOff (60);
        for (int i = 0; i < 200; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 1, "sustain pedal should hold the note");
        e.sustain (false);
        for (int i = 0; i < 400; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 0, "note should end after pedal release");
    }
    // 8b. notes held when Mono is switched on still get released (no stuck voices)
    {
        Engine e; e.prepare (48000); Patch p = presets[23].patch; p.g (Mono) = 0.f; std::vector<float> L (512), R (512);
        e.noteOn (60, 0.8f, p); e.noteOn (64, 0.8f, p); e.noteOn (67, 0.8f, p);
        e.render (p, L.data(), R.data(), 512);
        p.g (Mono) = 1.f;
        e.noteOn (72, 0.8f, p);
        e.noteOff (60); e.noteOff (64); e.noteOff (67); e.noteOff (72);
        for (int i = 0; i < 400; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 0, "voices stuck after switching to mono: %d", e.activeVoices());
    }
    // 8c. mono legato note played while the pedal holds a released note survives pedal-up
    {
        Engine e; e.prepare (48000); Patch p = presets[23].patch; p.g (Mono) = 1.f; std::vector<float> L (512), R (512);
        e.sustain (true); e.noteOn (60, 0.8f, p); e.noteOff (60);
        e.render (p, L.data(), R.data(), 512);
        e.noteOn (62, 0.8f, p);                 // key held
        e.sustain (false);
        for (int i = 0; i < 200; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 1, "held mono note was cut by pedal release");
    }
    // 9. random parameter stress with random notes at odd block sizes
    {
        std::mt19937 rng (7); std::uniform_real_distribution<float> u (0.f, 1.f);
        Engine e; e.prepare (44100); std::vector<float> L (1024), R (1024);
        bool ok = true; float peak = 0.f;
        for (int iter = 0; iter < 400; ++iter)
        {
            Patch p;
            for (int i = 0; i < kNumParams; ++i) { const auto& s = specs()[(size_t) i]; p.v[(size_t) i] = s.kind == ParamSpec::Float ? s.lo + u (rng) * (s.hi - s.lo) : (float) (int) std::lround (s.lo + u (rng) * (s.hi - s.lo)); }
            for (int k = 0; k < 4; ++k) e.noteOn (24 + (int) (u (rng) * 90), u (rng), p);
            if (u (rng) < 0.3f) e.pitchBend (u (rng) * 2 - 1);
            const int n = 1 + (int) (u (rng) * 1000);
            e.render (p, L.data(), R.data(), n);
            for (int i = 0; i < n; ++i) { if (!std::isfinite (L[(size_t) i]) || !std::isfinite (R[(size_t) i])) ok = false; peak = std::max (peak, std::fabs (L[(size_t) i])); }
            if (u (rng) < 0.3f) e.allNotesOff();
        }
        CHECK (ok, "random stress produced NaN/inf");
        CHECK (peak < 40.f, "random stress peak %g", (double) peak);
    }
    // 10. CPU: 16 voices of a dense patch must run well faster than real time
    {
        Engine e; e.prepare (48000); Patch p = presets[0].patch; p.g (FltType) = 2.f; std::vector<float> L (512), R (512);
        for (int n = 0; n < 16; ++n) e.noteOn (48 + n, 0.8f, p);
        for (int op = 0; op < 4; ++op) { p.op (op, OS) = 1.f; p.op (op, OLevel) = 0.8f; }
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 48000 / 512 * 5; ++i) e.render (p, L.data(), R.data(), 512);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 16 voices, 5 s of audio in %.3f s (%.1f%% of one core)\n", sec, sec / 5.0 * 100.0);
        CHECK (sec < 4.0, "16 voices too slow: %g s for 5 s of audio", sec);
    }
    // 10b. band-limited saw/square: a high note must carry far less alias energy than a naive wave
    {
        Patch p = presets.back().patch;
        p.g (Algo) = 9.f; p.op (0, OWave) = 6.f; p.op (0, OLevel) = 0.5f; p.op (0, OS) = 1.f; p.op (1, OLevel) = 0.f;
        for (int w : { 6, 7 })
        {
            p.op (0, OWave) = (float) w;
            Engine e; e.prepare (48000); std::vector<float> L (4096), R (4096);
            e.noteOn (100, 1.f, p); // ~2.6 kHz fundamental: harmonics above 24 kHz must be absent
            e.render (p, L.data(), R.data(), 4096); e.render (p, L.data(), R.data(), 4096);
            // energy at non-harmonic bins via DFT of the second block: sum power at frequencies midway between harmonics
            const double f0 = 440.0 * std::pow (2.0, (100 - 69) / 12.0);
            double harm = 0, between = 0;
            for (int h = 1; h <= 8; ++h)
                for (int mid = 0; mid < 2; ++mid)
                {
                    const double f = f0 * (h + (mid ? 0.5 : 0.0)); double re = 0, im = 0;
                    for (int i = 0; i < 4096; ++i) { const double ph = 6.283185307179586 * f * i / 48000.0; re += L[(size_t) i] * std::cos (ph); im += L[(size_t) i] * std::sin (ph); }
                    (mid ? between : harm) += re * re + im * im;
                }
            CHECK (between < harm * 1e-3, "wave %d leaks energy between harmonics (%g vs %g)", w, between, harm);
            float pk = 0; for (float x : L) pk = std::max (pk, std::fabs (x));
            std::printf ("wave %d peak %.3f\n", w, (double) pk); CHECK (pk > 0.05f && pk < 1.2f, "wave %d level off (%g)", w, (double) pk);
        }
    }
    // 10c. pitch envelope: first moments are higher in pitch than the settled tail
    {
        Patch p = presets.back().patch; p.g (Algo) = 9.f; p.op (1, OLevel) = 0.f; p.op (0, OS) = 1.f;
        auto zc = [&] (const Patch& pp, int skipBlocks)
        {
            Engine e; e.prepare (48000); std::vector<float> L (2400), R (2400);
            e.noteOn (60, 1.f, pp);
            for (int i = 0; i < skipBlocks; ++i) e.render (pp, L.data(), R.data(), 2400);
            e.render (pp, L.data(), R.data(), 2400);
            int z = 0; for (int i = 1; i < 2400; ++i) if ((L[(size_t) i - 1] < 0) != (L[(size_t) i] < 0)) ++z;
            return z;
        };
        const int base = zc (p, 0);
        p.g (PEnvAmt) = 12.f; p.g (PEnvTime) = 0.5f;
        const int early = zc (p, 0), late = zc (p, 30);
        std::printf ("pitch env zero crossings: base %d early %d late %d\n", base, early, late);
        CHECK (early > base * 1.5f, "pitch envelope did not raise initial pitch");
        CHECK (std::abs (late - base) <= base / 8 + 2, "pitch envelope did not settle");
    }
    // 11. parameter table integrity
    {
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& s = specs()[(size_t) i];
            CHECK (!s.id.empty() && !s.name.empty(), "param %d has no id/name", i);
            CHECK (s.def >= s.lo && s.def <= s.hi, "param %s default out of range", s.id.c_str());
            for (int j = i + 1; j < kNumParams; ++j) CHECK (s.id != specs()[(size_t) j].id, "duplicate id %s", s.id.c_str());
        }
        for (const auto& pr : presets)
            for (int i = 0; i < kNumParams; ++i)
            { const auto& s = specs()[(size_t) i]; CHECK (pr.patch.v[(size_t) i] >= s.lo - 1e-4f && pr.patch.v[(size_t) i] <= s.hi + 1e-4f, "preset %s param %s out of range (%g)", pr.name.c_str(), s.id.c_str(), (double) pr.patch.v[(size_t) i]); }
    }
    if (failures) { std::printf ("%d FAILURES\n", failures); return 1; }
    std::printf ("All engine tests passed\n");
    return 0;
}
