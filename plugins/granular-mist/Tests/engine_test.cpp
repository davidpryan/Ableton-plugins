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

    // =============================================================== 1.1 (wave 2)
    std::printf ("16. 1.1 features switched off leave the sound unchanged\n");
    for (int mode = 0; mode < NumModes; ++mode)
    {
        auto p = base (mode); p.blur = 0.4f; p.resonance = 0.3f; p.recycle = 0.5f;
        auto q = p;
        q.binMix = 0.9f; q.binChar = 0.1f; q.binMotion = 0.9f; q.binFeedback = 0.8f;      // binFx stays Off
        q.spSource = SpLive; q.spSpeed = -1.5f; q.spStart = 0.4f; q.spLength = 0.2f; q.spScatter = 0.6f; q.spCross = 0.7f;   // spPlay off
        q.fragSteps = 5; q.fragDiv = 2; q.fragOrder = FragShuffle; q.fragSlices = 3; q.fragRange = 0.9f; q.fragPitch = FPRandom;  // fragOn off
        q.fragProb = 0.3f; q.fragGate = 0.2f; q.playing = true; q.ppq = 3.7;
        MistEngine a, b; a.prepare (sr, 512); b.prepare (sr, 512);
        auto in = noise (1.5, sr, 0.3f, 11);
        auto ra = render (a, in, p, 512), rb = render (b, in, q, 512);
        double diff = 0; for (size_t i = 0; i < ra.L.size(); ++i) diff = std::max (diff, (double) std::abs (ra.L[i] - rb.L[i]) + std::abs (ra.R[i] - rb.R[i]));
        CHECK (diff == 0.0, "mode %d: disabled 1.1 controls changed the output (max diff %g)", mode, diff);
    }

    std::printf ("17. every bin effect is silent from silence, finite, and changes the sound\n");
    for (int fx = 1; fx < NumBinFx; ++fx)
    {
        auto p = base (Spectral); p.blur = 0; p.binFx = fx; p.binMix = 1.0f; p.binChar = 0.5f; p.binMotion = 0.5f; p.binFeedback = 0.7f;
        { MistEngine e; e.prepare (sr, 512); auto r = render (e, std::vector<float> ((size_t) sr, 0.0f), p, 512);
          CHECK (rms (r.L) < 1e-6, "bin fx %d produced output from silence", fx); }
        MistEngine e, ref; e.prepare (sr, 512); ref.prepare (sr, 512);
        auto in = noise (2.0, sr, 0.3f, 3);
        auto r = render (e, in, p, 512);
        auto p0 = p; p0.binFx = BinOff;
        auto r0 = render (ref, in, p0, 512);
        double d = 0, n0 = 0; for (size_t i = (size_t) sr / 2; i < in.size(); ++i) { double x = r.L[i] - r0.L[i]; d += x * x; n0 += (double) r0.L[i] * r0.L[i]; }
        const double changeDb = 10.0 * std::log10 (std::max (1e-20, d) / std::max (1e-20, n0));
        std::printf ("   fx %d: level ratio %.2f, change %.1f dB\n", fx, rms (r.L, (size_t) sr / 2) / std::max (1e-9, rms (r0.L, (size_t) sr / 2)), changeDb);
        CHECK (finiteAndBounded (r, 2.0f), "bin fx %d not finite / bounded", fx);
        CHECK (rms (r.L, (size_t) sr / 2) > 0.02, "bin fx %d silenced the signal", fx);
        CHECK (changeDb > -20.0, "bin fx %d barely changed the sound (%.1f dB)", fx, changeDb);
    }

    std::printf ("18. spectral delay delays a burst by the Character time\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Spectral); p.blur = 0; p.binFx = BinDelay; p.binMix = 1.0f; p.binChar = (0.5f - 0.02f) / 1.48f; p.binMotion = 0; p.binFeedback = 0;
        std::vector<float> in ((size_t) (sr * 2.0), 0.0f);
        auto burst = noise (0.05, sr, 0.5f, 5);
        std::copy (burst.begin(), burst.end(), in.begin() + (size_t) (sr * 0.2));
        auto r = render (e, in, p, 512);
        const size_t lat = fftSize;
        auto at = [&] (double t0, double t1) { return rms (r.L, lat + (size_t) (sr * t0), lat + (size_t) (sr * t1)); };
        const double early = at (0.15, 0.3), delayed = at (0.65, 0.8);
        std::printf ("   rms at the burst %.4f, 0.5 s later %.4f\n", early, delayed);
        CHECK (delayed > 5.0 * early && delayed > 0.01, "spectral delay did not move the burst by 0.5 s");
    }

    std::printf ("19. comb carves regular teeth in the spectrum\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Spectral); p.blur = 0; p.binFx = BinComb; p.binMix = 1.0f; p.binMotion = 0;
        p.binChar = (float) (std::log (8.0) / std::log (32.0));          // 16 bins between teeth
        auto in = noise (3.0, sr, 0.3f, 9);
        auto r = render (e, in, p, 512);
        const double toothHz = 16.0 * sr / fftSize;
        double peaks = 0, troughs = 0;
        for (int k = 1; k < 30; ++k) { peaks += tone (r.L, (size_t) sr, r.L.size(), sr, k * toothHz); troughs += tone (r.L, (size_t) sr, r.L.size(), sr, (k + 0.5) * toothHz); }
        std::printf ("   teeth %.5f vs gaps %.5f\n", peaks, troughs);
        CHECK (peaks > 4.0 * troughs, "comb teeth not found");
    }

    std::printf ("20. robot turns noise into a buzz at the hop rate\n");
    {
        auto ac = [&] (const std::vector<float>& v, size_t lag) {
            double a = 0, b = 0; for (size_t i = (size_t) sr; i + lag < v.size(); ++i) { a += (double) v[i] * v[i + lag]; b += (double) v[i] * v[i]; }
            return a / std::max (1e-20, b); };
        auto p = base (Spectral); p.blur = 0; p.binFx = BinRobot; p.binMix = 1.0f; p.binChar = 0;
        MistEngine e, ref; e.prepare (sr, 512); ref.prepare (sr, 512);
        auto in = noise (3.0, sr, 0.08f, 4);      // quiet, so the pulse peaks stay below the wet safety saturation
        auto r = render (e, in, p, 512);
        auto p0 = p; p0.binFx = BinOff;
        auto r0 = render (ref, in, p0, 512);
        const size_t hop = fftSize / 4;
        std::printf ("   autocorrelation at one hop: robot %.2f, dry %.2f\n", ac (r.L, hop), ac (r0.L, hop));
        CHECK (ac (r.L, hop) > 0.5 && std::abs (ac (r0.L, hop)) < 0.2, "robot output is not periodic at the hop rate");
    }

    std::printf ("21. spectral sampler: live capture plays back after the input stops\n");
    {
        MistEngine e; e.prepare (sr, 512);
        auto p = base (Spectral); p.blur = 0; p.spSource = SpLive;
        auto tone440 = sine (sr, 440.0, 1.0, 0.4f);
        p.spCapture = true;
        render (e, tone440, p, 512);
        p.spCapture = false;
        render (e, std::vector<float> (2048, 0.0f), p, 512);
        CHECK (e.getSpState() == SpReady, "capture did not leave a spectral sample (state %d)", e.getSpState());
        const float secs = e.getSpFill() * maxSpFrames * (fftSize / 4) / (float) sr;
        std::printf ("   captured %.2f s\n", secs);
        CHECK (secs > 0.9f && secs < 1.1f, "captured length %.2f s, expected about 1 s", secs);
        p.spPlay = true;
        auto r = render (e, std::vector<float> ((size_t) sr * 2, 0.0f), p, 512);
        const double t440 = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 440.0), t500 = tone (r.L, (size_t) sr / 2, r.L.size(), sr, 500.0);
        std::printf ("   silent input: 440 Hz %.4f vs 500 Hz %.4f\n", t440, t500);
        CHECK (t440 > 0.02 && t440 > 10.0 * t500, "captured 440 Hz not played back");
        CHECK (finiteAndBounded (r, 2.0f), "sampler output not finite");

        // switching to another mode and back keeps the sample
        p.mode = Cloud; render (e, std::vector<float> ((size_t) sr / 2, 0.0f), p, 512);
        p.mode = Spectral; render (e, std::vector<float> (4096, 0.0f), p, 512);
        CHECK (e.getSpState() == SpReady, "spectral sample lost after a mode switch");

        // speed 0 holds one moment and the input is ignored while playing
        p.spSpeed = 0;
        auto r2 = render (e, noise (1.0, sr, 0.3f, 2), p, 512);
        const double h440 = tone (r2.L, (size_t) sr / 2, r2.L.size(), sr, 440.0);
        CHECK (h440 > 0.02, "speed 0 did not hold the sample");
    }

    std::printf ("22. spectral sampler: file analysis keeps the pitch at a different sample rate and time-stretches\n");
    {
        auto smp = std::make_shared<SampleData>(); smp->sampleRate = 44100.0;
        for (int i = 0; i < 44100; ++i)          // 0.5 s of 440 Hz then 0.5 s of 880 Hz
        {
            const double f = i < 22050 ? 440.0 : 880.0;
            const float v = 0.4f * (float) std::sin (2.0 * 3.14159265358979 * f * i / 44100.0);
            smp->L.push_back (v); smp->R.push_back (v);
        }
        MistEngine e; e.prepare (sr, 512); e.setSample (smp);
        auto p = base (Spectral); p.blur = 0; p.spSource = SpFile;
        render (e, std::vector<float> ((size_t) sr / 2, 0.0f), p, 512);       // let the analysis run
        CHECK (e.getSpState() == SpReady, "file analysis did not finish (state %d)", e.getSpState());
        const float secs = e.getSpFill() * maxSpFrames * (fftSize / 4) / (float) sr;
        CHECK (secs > 0.95f && secs < 1.1f, "analysed length %.2f s, expected 1 s", secs);
        p.spPlay = true; p.spSpeed = 0.5f;
        MistParams q = p;
        auto r = render (e, std::vector<float> ((size_t) (sr * 2.0), 0.0f), q, 512);
        const size_t lat = fftSize;
        auto band = [&] (double t0, double t1, double hz) { return tone (r.L, lat + (size_t) (sr * t0), lat + (size_t) (sr * t1), sr, hz); };
        std::printf ("   0.2-0.8 s: 440 %.4f / 880 %.4f;  1.2-1.8 s: 440 %.4f / 880 %.4f\n",
                     band (0.2, 0.8, 440), band (0.2, 0.8, 880), band (1.2, 1.8, 440), band (1.2, 1.8, 880));
        CHECK (band (0.2, 0.8, 440) > 5.0 * band (0.2, 0.8, 880), "half speed: first second should still be 440 Hz");
        CHECK (band (1.2, 1.8, 880) > 5.0 * band (1.2, 1.8, 440), "half speed: second second should be 880 Hz");
        CHECK (band (0.2, 0.8, 440) > 10.0 * band (0.2, 0.8, 470), "file pitch is off (sample-rate conversion)");

        // cross-synthesis with a silent input is (nearly) silent
        q.spCross = 1.0f;
        auto rc = render (e, std::vector<float> ((size_t) sr, 0.0f), q, 512);
        CHECK (rms (rc.L, (size_t) sr / 2) < 1e-3, "cross 100%% with silent input should be silent (rms %g)", rms (rc.L, (size_t) sr / 2));
        // a different source with no file loaded reports empty
        MistEngine e2; e2.prepare (sr, 512);
        render (e2, std::vector<float> (4096, 0.0f), p, 512);
        CHECK (e2.getSpState() == SpEmpty, "file source without a file should be empty");
    }

    std::printf ("23. fragment sequencer follows the host position and visits slices in order\n");
    {
        const double bpm = 120.0, divQ = syncDivQuarters[4];   // 1/16
        for (int order : { (int) FragForward, (int) FragBackward, (int) FragShuffle, (int) FragPingPong })
        {
            MistEngine e; e.prepare (sr, 64);
            auto p = base (Cloud); p.fragOn = true; p.fragOrder = order; p.fragSteps = 8; p.fragSlices = 8; p.fragDiv = 4; p.bpm = bpm; p.playing = true;
            std::vector<int> slices, steps;
            std::vector<float> l (64, 0.1f), out (64);
            const double qPerBlock = 64.0 * bpm / 60.0 / sr;
            int lastStep = -1;
            for (int b = 0; b < 2400; ++b)
            {
                p.ppq = 1.0 + b * qPerBlock;
                e.process (l.data(), l.data(), out.data(), out.data(), 64, p);
                const int st = e.getFragStep();
                if (st != lastStep) { lastStep = st; steps.push_back (st); slices.push_back (e.getFragSlice());
                    const int expect = (int) std::floor ((p.ppq + 63.0 * bpm / 60.0 / sr) / divQ) % 8;
                    CHECK (st == expect, "order %d: step %d, host position says %d", order, st, expect); }
            }
            CHECK (slices.size() >= 16, "order %d: too few steps (%d)", order, (int) slices.size());
            const int s0 = steps[1];
            bool ok = true;
            for (size_t i = 1; i + 8 < slices.size() && i < 9; ++i)
            {
                const int s = (s0 + (int) i - 1) % 8, sl = slices[i];
                if (order == FragForward && sl != s) ok = false;
                if (order == FragBackward && sl != 7 - s) ok = false;
                if (order == FragPingPong && sl != (s % 14 < 8 ? s % 14 : 14 - s % 14)) ok = false;
            }
            if (order == FragShuffle)
            {
                // one full cycle from step 0 visits every slice exactly once
                size_t z = 1; while (z < steps.size() && steps[z] != 0) ++z;
                std::vector<int> seen (8, 0);
                for (size_t i = z; i < z + 8 && i < slices.size(); ++i) seen[(size_t) slices[i]]++;
                for (int c : seen) if (c != 1) ok = false;
            }
            CHECK (ok, "order %d visited slices in the wrong order", order);
        }
    }

    std::printf ("23b. fragment swing moves every second step later\n");
    {
        const double bpm = 120.0, divQ = syncDivQuarters[4];
        MistEngine e; e.prepare (sr, 64);
        auto p = base (Cloud); p.fragOn = true; p.fragSteps = 16; p.fragDiv = 4; p.fragSwing = 1.0f; p.bpm = bpm; p.playing = true;
        std::vector<float> l (64, 0.1f), out (64);
        const double qPerBlock = 64.0 * bpm / 60.0 / sr;
        int last = -1; std::vector<double> starts;
        for (int b = 0; b < 1500; ++b)
        {
            p.ppq = b * qPerBlock;
            e.process (l.data(), l.data(), out.data(), out.data(), 64, p);
            const int st = e.getFragStep();
            if (st != last) { last = st; starts.push_back (p.ppq / divQ); }
        }
        bool ok = starts.size() > 8;
        for (size_t i = 1; i + 1 < starts.size() && i < 12; ++i)
        {
            const double inPair = std::fmod (starts[i], 2.0);
            const double expect = (i % 2 == 1) ? 1.5 : 0.0;       // odd steps start 1.5 steps into the pair
            if (std::abs (inPair - expect) > 0.1 && std::abs (inPair - expect - 2.0) > 0.1 && std::abs (inPair - expect + 2.0) > 0.1) ok = false;
        }
        CHECK (ok, "swing did not move the odd steps to 1.5 steps");
    }

    std::printf ("24. fragment sequencer: sample slices play their own part of the file\n");
    {
        auto smp = std::make_shared<SampleData>(); smp->sampleRate = sr;
        const double fr[4] = { 300, 500, 700, 900 };
        for (int seg = 0; seg < 4; ++seg)
            for (int i = 0; i < (int) sr / 2; ++i) { float v = 0.4f * (float) std::sin (2.0 * 3.14159265358979 * fr[seg] * i / sr); smp->L.push_back (v); smp->R.push_back (v); }
        MistEngine e; e.prepare (sr, 64); e.setSample (smp);
        auto p = base (Cloud); p.source = 1; p.fragOn = true; p.fragOrder = FragForward; p.fragSlices = 4; p.fragSteps = 4; p.fragRange = 1.0f;
        p.fragDiv = 8; p.position = 0; p.spray = 0; p.grainSizeMs = 60; p.density = 60; p.timingJitter = 0; p.stereoSpread = 0; p.bpm = 120; p.playing = false;
        std::vector<float> zero (64, 0.0f), oL (64), oR (64), out;
        std::vector<int> sl;
        for (int b = 0; b < (int) (sr * 4 / 64); ++b) { e.process (zero.data(), zero.data(), oL.data(), oR.data(), 64, p); out.insert (out.end(), oL.begin(), oL.end()); sl.push_back (e.getFragSlice()); }
        int good = 0, total = 0;
        for (size_t b0 = 0; b0 + 200 < sl.size(); ++b0)
        {
            if (b0 > 0 && sl[b0] == sl[b0 - 1]) continue;      // step starts
            const int s = sl[b0]; if (s < 0) continue;
            const size_t a = (b0 + 30) * 64, z = (b0 + 300) * 64;  // inside the 0.5 s step
            if (z > out.size()) break;
            double best = 0; int bi = -1;
            for (int k = 0; k < 4; ++k) { double t = tone (out, a, z, sr, fr[k]); if (t > best) { best = t; bi = k; } }
            ++total; if (bi == s) ++good;
        }
        std::printf ("   %d of %d steps played the right slice\n", good, total);
        CHECK (total >= 6 && good == total, "fragments did not map to their slices (%d of %d)", good, total);
    }

    std::printf ("25. fragment gate and chance\n");
    {
        MistEngine e; e.prepare (sr, 64);
        auto p = base (Cloud); p.fragOn = true; p.fragDiv = 8; p.fragGate = 0.25f; p.fragProb = 1; p.grainSizeMs = 10; p.density = 200; p.spray = 0; p.bpm = 120; p.position = 0.1f;
        auto in = noise (4.0, sr, 0.3f, 8);
        auto r = render (e, in, p, 64);
        const size_t step = (size_t) (sr * 0.5);
        double on = 0, off = 0;
        for (int s = 1; s < 7; ++s) { on += rms (r.L, s * step + step / 50, s * step + step / 5); off += rms (r.L, s * step + step * 3 / 10, s * step + step * 9 / 10); }
        std::printf ("   gate open rms %.4f, closed %.5f\n", on / 6, off / 6);
        CHECK (on > 20.0 * off, "gate did not silence the end of each step");
        MistEngine e2; e2.prepare (sr, 64);
        p.fragProb = 0; p.fragGate = 1;
        auto r2 = render (e2, in, p, 64);
        CHECK (rms (r2.L, (size_t) sr / 2) < 1e-6, "chance 0 should play no grains");
    }

    std::printf ("26. 1.1 stress: random settings stay finite\n");
    {
        std::mt19937 g (99); std::uniform_real_distribution<float> u (0.0f, 1.0f);
        auto smp = std::make_shared<SampleData>(); smp->sampleRate = 22050;
        { auto nz = noise (2.0, 22050, 0.5f, 6); smp->L = nz; smp->R = nz; }
        for (double rate : { 44100.0, 96000.0 })
        {
            MistEngine e; e.prepare (rate, 300); e.setSample (smp);
            auto in = noise (6.0, rate, 0.5f, 12);
            auto r = render (e, in, base (Spectral), 300, [&] (MistParams& q, int b)
            {
                if (b % 25 != 0) return;
                q.mode = u (g) < 0.6f ? Spectral : Cloud; q.freeze = u (g) < 0.2f; q.blur = u (g); q.specShift = u (g) < 0.5f ? 0.0f : -24 + 48 * u (g);
                q.binFx = (int) (u (g) * NumBinFx) % NumBinFx; q.binMix = u (g); q.binChar = u (g); q.binMotion = u (g); q.binFeedback = 0.9f * u (g);
                q.spCapture = u (g) < 0.5f; q.spSource = u (g) < 0.5f ? SpLive : SpFile; q.spPlay = u (g) < 0.6f; q.spSpeed = -2 + 4 * u (g);
                q.spStart = u (g); q.spLength = u (g); q.spScatter = u (g); q.spCross = u (g);
                q.source = u (g) < 0.5f; q.fragOn = u (g) < 0.7f; q.fragSteps = 2 + (int) (14 * u (g)); q.fragSlices = 2 + (int) (14 * u (g));
                q.fragDiv = (int) (u (g) * numSyncDivs) % numSyncDivs; q.fragOrder = (int) (u (g) * NumFragOrders) % NumFragOrders;
                q.fragPitch = (int) (u (g) * NumFragPitch) % NumFragPitch; q.fragRange = u (g); q.fragProb = u (g); q.fragGate = u (g); q.fragPitchDepth = u (g);
                q.playing = u (g) < 0.5f; q.ppq = 100 * u (g); q.bpm = 60 + 140 * u (g); q.resonance = u (g); q.tilt = -1 + 2 * u (g);
            });
            CHECK (finiteAndBounded (r, 6.0f), "1.1 stress failed at %g Hz", rate);
        }
    }

    if (failures == 0) std::printf ("\nAll Granular Mist engine tests passed.\n");
    else std::printf ("\n%d check(s) failed.\n", failures);
    return failures == 0 ? 0 : 1;
}
