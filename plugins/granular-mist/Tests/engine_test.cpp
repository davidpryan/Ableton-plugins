// Standalone DSP tests for the Granular Mist engine (no JUCE). Exit code 0 = all passed.
#include "MistEngine.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <random>
#include <vector>

using namespace mist;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

struct Run
{
    std::vector<float> L, R;
};

static MistParams base (int mode)
{
    MistParams p; p.mode = mode; p.mix = 1.0f; p.reverb = 0.0f; p.width = 1.0f; p.lowCutHz = 20.0f; p.highCutHz = 20000.0f;
    return p;
}

// Renders `in` (mono, copied to both channels) through the engine in blocks of `block`.
static Run render (MistEngine& e, const std::vector<float>& in, const MistParams& p, int block,
                   const std::function<void (MistParams&, int)>& perBlock = nullptr)
{
    Run r; r.L.resize (in.size()); r.R.resize (in.size());
    std::vector<float> l (in), rr (in);
    MistParams q = p;
    int blockIndex = 0;
    for (size_t pos = 0; pos < in.size(); pos += (size_t) block, ++blockIndex)
    {
        int n = (int) std::min ((size_t) block, in.size() - pos);
        if (perBlock) perBlock (q, blockIndex);
        e.process (l.data() + pos, rr.data() + pos, r.L.data() + pos, r.R.data() + pos, n, q);
    }
    return r;
}

static double rms (const std::vector<float>& v, size_t a = 0, size_t b = 0)
{
    if (b == 0 || b > v.size()) b = v.size();
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return b > a ? std::sqrt (s / (double) (b - a)) : 0.0;
}
static bool finiteAndBounded (const Run& r, float limit)
{
    for (size_t i = 0; i < r.L.size(); ++i)
        if (! std::isfinite (r.L[i]) || ! std::isfinite (r.R[i]) || std::abs (r.L[i]) > limit || std::abs (r.R[i]) > limit) return false;
    return true;
}
static std::vector<float> sine (double sr, double hz, double sec, float amp = 0.5f)
{
    std::vector<float> v ((size_t) (sr * sec));
    for (size_t i = 0; i < v.size(); ++i) v[i] = amp * (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / sr);
    return v;
}
static std::vector<float> noise (double sec, double sr, float amp = 0.3f, unsigned seed = 1)
{
    std::mt19937 g (seed); std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    std::vector<float> v ((size_t) (sr * sec)); for (auto& x : v) x = amp * d (g); return v;
}
// Goertzel power at a frequency, normalised.
static double tone (const std::vector<float>& v, size_t a, size_t b, double sr, double hz)
{
    double w = 2.0 * 3.14159265358979 * hz / sr, c = 2.0 * std::cos (w), s1 = 0, s2 = 0;
    for (size_t i = a; i < b; ++i) { double s = v[i] + c * s1 - s2; s2 = s1; s1 = s; }
    double pw = s1 * s1 + s2 * s2 - c * s1 * s2;
    return std::sqrt (std::max (0.0, pw)) / (double) (b - a);
}

int main()
{
    const double sr = 48000.0;

    std::printf ("1. silence stays silent in every mode\n");
    for (int mode = 0; mode < NumModes; ++mode)
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (mode); p.reverb = 0.5f;
        auto r = render (e, std::vector<float> ((size_t) sr * 2, 0.0f), p, 512);
        CHECK (rms (r.L) < 1e-6 && rms (r.R) < 1e-6, "mode %d produced output from silence (rms %g)", mode, rms (r.L));
    }

    std::printf ("2. mix 0 passes the dry signal, delayed by the reported latency\n");
    for (int mode = 0; mode < NumModes; ++mode)
    {
        MistEngine e; e.prepare (sr, 256);
        auto p = base (mode); p.mix = 0.0f;
        auto in = noise (1.0, sr);
        auto r = render (e, in, p, 256);
        const int lat = MistEngine::latencyForMode (mode);
        double err = 0;
        for (size_t i = (size_t) lat + 100; i < in.size(); ++i) err = std::max (err, (double) std::abs (r.L[i] - in[i - (size_t) lat]));
        CHECK (err < 1e-4, "mode %d dry path mismatch %g", mode, err);
    }

    std::printf ("3. neutral spectral settings reconstruct the input\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Spectral); p.blur = 0; p.specShift = 0; p.resonance = 0; p.tilt = 0; p.specGate = 0;
        auto in = noise (1.0, sr, 0.25f);
        auto r = render (e, in, p, 333);
        double err = 0, ref = 0; const size_t lat = fftSize;
        for (size_t i = lat * 3; i < in.size(); ++i) { double d = r.L[i] - in[i - lat]; err += d * d; ref += (double) in[i - lat] * in[i - lat]; }
        double snr = 10.0 * std::log10 (ref / std::max (1e-20, err));
        std::printf ("   reconstruction SNR %.1f dB\n", snr);
        CHECK (snr > 60.0, "spectral reconstruction SNR only %.1f dB", snr);
    }

    std::printf ("4. cloud loudness stays near the input level across sizes and densities\n");
    for (float size : { 20.0f, 120.0f, 400.0f })
        for (float dens : { 5.0f, 30.0f, 150.0f })
        {
            MistEngine e; e.prepare (sr, 512);
            auto p = base (Cloud); p.grainSizeMs = size; p.density = dens; p.spray = 0.2f;
            auto in = noise (3.0, sr, 0.3f, 7);
            auto r = render (e, in, p, 512);
            double ratio = rms (r.L, (size_t) sr, in.size()) / rms (in);
            std::printf ("   size %5.0f ms density %5.0f/s -> level ratio %.2f, grains %d\n", size, dens, ratio, e.getActiveGrainCount());
            CHECK (ratio > 0.15 && ratio < 2.5, "cloud level ratio %.2f out of range (size %g density %g)", ratio, size, dens);
            CHECK (e.getActiveGrainCount() <= maxGrains, "grain cap exceeded");
        }

    std::printf ("5. cloud pitch +12 doubles the frequency\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Cloud); p.pitch = 12.0f; p.grainSizeMs = 80; p.density = 40; p.spray = 0.0f; p.position = 0.05f; p.stereoSpread = 0; p.timingJitter = 0;
        auto in = sine (sr, 440.0, 3.0);
        auto r = render (e, in, p, 512);
        double t880 = tone (r.L, (size_t) sr, r.L.size(), sr, 880.0), t440 = tone (r.L, (size_t) sr, r.L.size(), sr, 440.0);
        std::printf ("   880 Hz %.4f vs 440 Hz %.4f\n", t880, t440);
        CHECK (t880 > 4.0 * t440, "pitch shift did not move energy to 880 Hz");
    }

    std::printf ("6. cloud freeze keeps playing after the input stops\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Cloud); p.position = 0.1f; p.spray = 0.1f;
        auto in = noise (4.0, sr, 0.3f); for (size_t i = (size_t) (2 * sr); i < in.size(); ++i) in[i] = 0;
        auto r = render (e, in, p, 512, [&] (MistParams& q, int b) { q.freeze = b * 512 >= (int) (1.8 * sr); });
        double tail = rms (r.L, (size_t) (3 * sr), in.size());
        CHECK (tail > 0.02, "frozen cloud went silent (rms %g)", tail);
        MistEngine e2; e2.prepare (sr, 512); auto p2 = p; p2.freeze = false;
        auto r2 = render (e2, in, p2, 512);
        CHECK (rms (r2.L, (size_t) (3 * sr), in.size()) < 1e-3, "unfrozen cloud should decay");
    }

    std::printf ("7. sample mode plays a loaded file with silent input\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto s = std::make_shared<SampleData>(); s->sampleRate = 44100; s->L = sine (44100, 330.0, 2.0); s->R = s->L;
        e.setSample (s);
        CHECK (e.hasSample(), "sample not accepted");
        auto p = base (Cloud); p.source = 1; p.scan = 0.5f;
        auto r = render (e, std::vector<float> ((size_t) (sr * 2), 0.0f), p, 512);
        CHECK (rms (r.L, (size_t) (sr / 2)) > 0.05, "sample mode silent");
        double t330 = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 330.0), t300 = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 300.0);
        CHECK (t330 > 4.0 * t300, "sample not resampled to the host rate");
        e.setSample (nullptr);
        CHECK (e.takeRetiredSample() != nullptr, "retired sample not handed back");
        CHECK (! e.hasSample(), "sample not cleared");
    }

    std::printf ("8. echo: first repeat lands at the delay time and recycle repeats it\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Echo); p.echoTimeMs = 300; p.echoPitch = 0; p.echoReverse = false; p.spliceMs = 60; p.recycle = 0.5f; p.echoSpread = 0;
        std::vector<float> in ((size_t) (sr * 2), 0.0f);
        for (size_t i = 0; i < 480; ++i) in[i] = 0.8f * (float) std::sin (i * 0.3);
        auto r = render (e, in, p, 512);
        double before = rms (r.L, 0, (size_t) (0.2 * sr)), first = rms (r.L, (size_t) (0.25 * sr), (size_t) (0.45 * sr)), second = rms (r.L, (size_t) (0.55 * sr), (size_t) (0.75 * sr));
        std::printf ("   before %.4f first %.4f second %.4f\n", before, first, second);
        CHECK (first > 10 * before, "no echo near the delay time");
        CHECK (second > 0.05 * first && second < first, "recycle did not produce a decaying second repeat");
    }

    std::printf ("9. echo with recycle 1, +12 and reverse stays bounded for 20 s\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Echo); p.recycle = 1.0f; p.echoPitch = 12; p.echoReverse = true; p.echoPitch2 = -12; p.echoPitch2Mix = 1.0f;
        auto in = noise (20.0, sr, 0.5f);
        auto r = render (e, in, p, 512);
        CHECK (finiteAndBounded (r, 4.0f), "echo blew up");
    }

    std::printf ("10. spectral freeze holds a tone after the input stops\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Spectral); p.blur = 0; p.freezeFadeMs = 50; p.drift = 0.1f;
        auto in = sine (sr, 1000.0, 3.0); for (size_t i = (size_t) (1.5 * sr); i < in.size(); ++i) in[i] = 0;
        auto r = render (e, in, p, 512, [&] (MistParams& q, int b) { q.freeze = b * 512 >= (int) sr; });
        double t = tone (r.L, (size_t) (2.2 * sr), r.L.size(), sr, 1000.0), o = tone (r.L, (size_t) (2.2 * sr), r.L.size(), sr, 1500.0);
        std::printf ("   frozen 1 kHz %.4f vs 1.5 kHz %.4f\n", t, o);
        CHECK (t > 0.05 && t > 10 * o, "frozen spectrum lost the tone");
    }

    std::printf ("11. spectral shift +12 moves a tone up an octave\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Spectral); p.blur = 0; p.specShift = 12;
        auto in = sine (sr, 500.0, 2.0);
        auto r = render (e, in, p, 512);
        double up = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 1000.0), orig = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 500.0);
        std::printf ("   1 kHz %.4f vs 500 Hz %.4f\n", up, orig);
        CHECK (up > 5 * orig, "spectral shift failed");
    }

    std::printf ("12. resonator emphasises the chord harmonics\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Spectral); p.blur = 0; p.resonance = 1.0f; p.resRoot = 57; p.resChord = ChordSingle; p.resSharpness = 0.8f; // A3 = 220 Hz
        auto in = noise (2.0, sr, 0.3f);
        auto r = render (e, in, p, 512);
        double on = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 660.0), off = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 770.0);
        std::printf ("   harmonic %.5f vs between %.5f\n", on, off);
        CHECK (on > 3 * off, "resonator did not emphasise harmonics");
    }

    std::printf ("13. automation stress at several rates and block sizes\n");
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 1, 32, 333, 2048 })
        {
            MistEngine e; e.prepare (rate, block);
            std::mt19937 g (block); std::uniform_real_distribution<float> u (0.0f, 1.0f);
            auto in = noise (block == 1 ? 1.0 : 3.0, rate, 0.5f);
            auto r = render (e, in, base (Cloud), block, [&] (MistParams& q, int)
            {
                if (u (g) < 0.1f) q.mode = (int) (u (g) * 3) % 3;
                q.grainSizeMs = 5 + 495 * u (g); q.density = 0.5f + 199.5f * u (g); q.pitch = -24 + 48 * u (g);
                q.pitchScatter = 24 * u (g); q.reverseProb = u (g); q.window = (int) (u (g) * NumWindows) % NumWindows;
                q.position = u (g); q.spray = u (g); q.feedback = 0.95f * u (g); q.grainFilter = (int) (u (g) * 4) % 4;
                q.grainCutoffHz = 40 + 17000 * u (g); q.grainResonance = u (g); q.grainDrive = u (g); q.pitchQuant = (int) (u (g) * NumQuant) % NumQuant;
                q.echoTimeMs = 10 + 1990 * u (g); q.spliceMs = 10 + 490 * u (g); q.echoPitch = -24 + 48 * u (g); q.recycle = u (g);
                q.echoReverse = u (g) < 0.5f; q.echoJitter = u (g); q.echoDrift = u (g); q.echoPitch2Mix = u (g);
                q.blur = u (g); q.specShift = -24 + 48 * u (g); q.resonance = u (g); q.resRoot = 24 + (int) (72 * u (g)); q.resChord = (int) (u (g) * NumChords) % NumChords;
                q.tilt = -1 + 2 * u (g); q.specGate = u (g); q.freeze = u (g) < 0.2f; q.drift = u (g);
                q.mix = u (g); q.reverb = u (g); q.reverbSize = u (g); q.reverbDecay = 0.3f + 19.7f * u (g); q.width = 2 * u (g);
                q.lowCutHz = 20 + 1980 * u (g); q.highCutHz = 500 + 19500 * u (g); q.duck = u (g);
                q.densitySync = u (g) < 0.3f; q.echoSync = u (g) < 0.3f; q.bpm = 60 + 120 * u (g);
            });
            CHECK (finiteAndBounded (r, 6.0f), "stress failed at %g Hz block %d", rate, block);
        }

    std::printf ("14. mode switches are click-free (no big jumps)\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto in = sine (sr, 220.0, 4.0, 0.3f);
        auto p = base (Cloud); p.mix = 0.5f;
        auto r = render (e, in, p, 512, [&] (MistParams& q, int b) { q.mode = (b / 60) % 3; });
        float maxJump = 0;
        for (size_t i = 1; i < r.L.size(); ++i) maxJump = std::max (maxJump, std::abs (r.L[i] - r.L[i - 1]));
        std::printf ("   max sample-to-sample jump %.3f\n", maxJump);
        CHECK (maxJump < 0.5f, "mode switch produced a jump of %.3f", maxJump);
    }

    std::printf ("15. reset clears all state\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Echo); p.recycle = 0.9f;
        render (e, noise (1.0, sr), p, 512);
        e.reset();
        auto r = render (e, std::vector<float> ((size_t) sr, 0.0f), p, 512);
        CHECK (rms (r.L) < 1e-6, "reset left a tail");
    }

    if (failures == 0) std::printf ("\nAll Granular Mist engine tests passed.\n");
    else std::printf ("\n%d check(s) failed.\n", failures);
    return failures == 0 ? 0 : 1;
}
