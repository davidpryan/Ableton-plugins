// Standalone DSP checks (no JUCE needed):  g++ -O2 -std=c++17 -I../Source/DSP engine_test.cpp ../Source/DSP/BloomEngine.cpp
#include "BloomEngine.h"
#include <cstdio>
#include <chrono>
#include <random>
using namespace bloom;

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok:   "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Run { std::vector<float> l, r; };
static Run render (BloomEngine& e, EngineParams p, const std::vector<float>& inL, const std::vector<float>& inR, int block = 256)
{
    Run o; o.l.resize (inL.size()); o.r.resize (inL.size());
    for (size_t i = 0; i < inL.size(); i += block)
    {
        const int n = (int) std::min<size_t> (block, inL.size() - i);
        e.process (inL.data() + i, inR.data() + i, nullptr, nullptr, o.l.data() + i, o.r.data() + i, n, p);
    }
    return o;
}
static float rms (const std::vector<float>& v, size_t a, size_t b)
{ double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += v[i] * v[i]; return (float) std::sqrt (s / std::max<size_t> (1, b - a)); }
static bool finite (const Run& r) { for (float x : r.l) if (! std::isfinite (x) || std::fabs (x) > 8.f) return false; for (float x : r.r) if (! std::isfinite (x) || std::fabs (x) > 8.f) return false; return true; }

// RT60 estimate from the Schroeder backwards-integrated energy decay curve (T20 extrapolated)
static float rt60 (const std::vector<float>& h, double sr)
{
    std::vector<double> edc (h.size()); double a = 0;
    for (size_t i = h.size(); i-- > 0;) { a += (double) h[i] * h[i]; edc[i] = a; }
    auto db = [&] (size_t i) { return 10.0 * std::log10 (edc[i] / edc[0] + 1e-30); };
    size_t i5 = 0, i25 = 0;
    for (size_t i = 0; i < h.size(); ++i) { if (!i5 && db (i) < -5) i5 = i; if (!i25 && db (i) < -25) { i25 = i; break; } }
    if (!i25) return -1;
    return (float) ((double) (i25 - i5) / sr * 3.0);
}

int main()
{
    const double sr = 48000; const int N = (int) (sr * 14);
    const char* names[] = { "Shimmer", "Vintage", "Natural", "Space", "Convolution", "Reverse" };
    std::vector<float> imp ((size_t) N, 0.f); imp[100] = 1.0f;
    std::vector<float> zero ((size_t) N, 0.f);

    // IR for convolution tests
    std::vector<float> irL, irR; generateIR (0, sr, 1.0f, 1.0f, irL, irR);
    auto pack = ConvPack::build (irL, irR);

    for (int m = 0; m < 6; ++m)
    {
        std::printf ("== %s ==\n", names[m]);
        BloomEngine e; e.prepare (sr, 512);
        EngineParams p; p.mode = m; p.mix = 1.0f; p.decay = 3.0f; p.size = 0.5f; p.predelayMs = 0; p.shim1 = 0.0f; p.hiDampHz = 12000; p.swellMs = 500;
        if (m == Convolution) e.setConvolution (pack);
        auto o = render (e, p, imp, imp);
        CHECK (finite (o), "output finite and bounded");
        const float peak = std::max (rms (o.l, 0, N), 1e-9f);
        if (m != Reverse && m != Convolution)
        {
            const float t = rt60 (o.l, sr);
            std::printf ("  measured RT60 (decay=3.0s): %.2f s, wet rms %.5f\n", t, peak);
            CHECK (t > 1.2f && t < 6.0f, "RT60 within sane range of requested decay");
        }
        if (m == Convolution)
        {
            // compare against brute-force convolution of the first 1.5 s
            double maxErr = 0, maxRef = 0;
            for (int i = 0; i < 72000; ++i)
            {
                double ref = (i >= 100 && i - 100 < (int) irL.size()) ? irL[(size_t) (i - 100)] : 0.0;
                maxErr = std::max (maxErr, std::fabs (ref - o.l[(size_t) i])); maxRef = std::max (maxRef, std::fabs (ref));
            }
            CHECK (maxErr < 1e-3 * maxRef + 1e-5, "partitioned convolution matches direct convolution (err %.2e, ref %.3f)", maxErr, maxRef);
        }
        // energy / loudness against noise, mix 0.35
        std::mt19937 g (1); std::normal_distribution<float> nd (0, 0.1f);
        std::vector<float> nz ((size_t) (sr * 6)); for (auto& v : nz) v = nd (g);
        BloomEngine e2; e2.prepare (sr, 512); p.mix = 1.0f; if (m == Convolution) e2.setConvolution (pack);
        auto on = render (e2, p, nz, nz);
        const float gain = rms (on.l, (size_t) (sr * 3), (size_t) (sr * 6)) / rms (nz, (size_t) (sr * 3), (size_t) (sr * 6));
        std::printf ("  wet/dry level on noise: %.2f (%.1f dB)\n", gain, 20 * std::log10 (gain + 1e-9f));
        CHECK (finite (on) && gain > 0.1f && gain < 4.0f, "reasonable gain staging");
        // stereo decorrelation
        double cc = 0, ll = 0, rr = 0; for (size_t i = (size_t) (sr * 3); i < nz.size(); ++i) { cc += on.l[i] * on.r[i]; ll += on.l[i] * on.l[i]; rr += on.r[i] * on.r[i]; }
        std::printf ("  L/R correlation: %.2f\n", cc / std::sqrt (ll * rr + 1e-20));
    }

    std::printf ("== Freeze (all FDN modes) ==\n");
    for (int m : { 0, 2, 3 })
    {
        BloomEngine e; e.prepare (sr, 512);
        EngineParams p; p.mode = m; p.mix = 1.0f; p.decay = 2.0f; p.hiDampHz = 8000; p.shim1 = 0.5f;
        std::vector<float> burst ((size_t) (sr * 12), 0.f); std::mt19937 g (3); std::normal_distribution<float> nd (0, 0.2f);
        for (int i = 0; i < 24000; ++i) burst[(size_t) i] = nd (g);
        EngineParams pf = p;
        auto a = render (e, p, std::vector<float> (burst.begin(), burst.begin() + 36000), std::vector<float> (burst.begin(), burst.begin() + 36000));
        pf.freeze = true;
        std::vector<float> rest (burst.begin() + 36000, burst.end());
        auto b = render (e, pf, rest, rest);
        const float r1 = rms (b.l, (size_t) (sr * 1), (size_t) (sr * 2)), r2 = rms (b.l, (size_t) (sr * 9), (size_t) (sr * 10));
        std::printf ("  %s frozen level 1-2s: %.4f, 9-10s: %.4f\n", names[m], r1, r2);
        CHECK (finite (b) && r2 > 0.5f * r1 && r2 < 2.5f * r1, "%s freeze holds a stable level", names[m]);
    }

    std::printf ("== Shimmer pitch ==\n");
    {
        BloomEngine e; e.prepare (sr, 512);
        EngineParams p; p.mode = Shimmer; p.mix = 1.0f; p.decay = 6.0f; p.shim1 = 0.8f; p.pitch1 = 12; p.shimToneHz = 16000; p.hiDampHz = 20000;
        std::vector<float> s ((size_t) (sr * 6), 0.f);
        for (int i = 0; i < (int) (sr * 1.0); ++i) s[(size_t) i] = 0.3f * std::sin (kTwoPi * 440.0f * (float) i / (float) sr);
        auto o = render (e, p, s, s);
        // DFT energy at 440, 880, 1760 in 3..5 s
        auto bin = [&] (float f) { double re = 0, im = 0; for (size_t i = (size_t) (sr * 2.5); i < (size_t) (sr * 4.5); ++i) { re += o.l[i] * std::cos (kTwoPi * f * i / sr); im += o.l[i] * std::sin (kTwoPi * f * i / sr); } return std::sqrt (re * re + im * im); };
        double b440 = 0, b880 = 0, b1760 = 0, bOff = 0;
        for (float d = -6; d <= 6; d += 1) { b440 = std::max (b440, bin (440 + d)); b880 = std::max (b880, bin (880 + d)); b1760 = std::max (b1760, bin (1760 + d)); }
        bOff = bin (660);
        std::printf ("  spectrum 440:%.1f 880:%.1f 1760:%.1f (660 ref:%.1f)\n", b440, b880, b1760, bOff);
        CHECK (b880 > 3 * bOff, "octave-up component present in tail");
    }

    std::printf ("== CPU (48k, 20 instances worth) ==\n");
    for (int m = 0; m < 6; ++m)
    {
        BloomEngine e; e.prepare (sr, 512);
        EngineParams p; p.mode = m; p.mix = 0.5f; p.shim1 = 0.5f; p.shim2 = 0.3f; p.decay = 5; p.swellMs = 500;
        if (m == Convolution) e.setConvolution (pack);
        std::mt19937 g (5); std::normal_distribution<float> nd (0, 0.1f);
        std::vector<float> in ((size_t) (sr * 4)); for (auto& v : in) v = nd (g);
        auto t0 = std::chrono::steady_clock::now();
        auto o = render (e, p, in, in, 128);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  %-12s %.1f%% of one core per instance (%.0f instances at 100%%)\n", names[m], 100.0 * sec / 4.0, 4.0 / sec);
        CHECK (finite (o), "%s finite on noise", names[m]);
    }

    std::printf ("== Mode switching / automation stress ==\n");
    {
        BloomEngine e; e.prepare (sr, 512); e.setConvolution (pack);
        std::mt19937 g (9); std::normal_distribution<float> nd (0, 0.2f); std::uniform_real_distribution<float> u (0, 1);
        bool ok = true;
        for (int blk = 0; blk < 3000; ++blk)
        {
            EngineParams p; p.mode = (blk / 40) % 6; p.mix = u (g); p.decay = 0.1f + 30 * u (g); p.size = u (g); p.shim1 = u (g); p.shim2 = u (g);
            p.freeze = (blk % 97) < 5; p.kill = (blk % 211) < 4; p.bloom = u (g); p.gravity = u (g) * 2 - 1; p.duck = u (g); p.age = u (g);
            p.vintType = blk % 4; p.roomType = (blk / 7) % 4; p.pitch1 = (float) (int) (u (g) * 36 - 12); p.width = u (g) * 2; p.predelayMs = u (g) * 500;
            p.swellSync = (blk % 50) < 25; p.bpm = 90 + 60 * u (g); p.playing = true; p.ppq = blk * 0.37; p.lowCutHz = 20 + 500 * u (g); p.highCutHz = 20000 - 10000 * u (g);
            std::vector<float> in (128); for (auto& v : in) v = nd (g);
            std::vector<float> o1 (128), o2 (128);
            e.process (in.data(), in.data(), nullptr, nullptr, o1.data(), o2.data(), 128, p);
            for (int i = 0; i < 128; ++i) if (!std::isfinite (o1[(size_t) i]) || std::fabs (o1[(size_t) i]) > 10.f) ok = false;
        }
        CHECK (ok, "no NaN / runaway under random automation, mode changes, freeze, kill");
    }
    std::printf ("== Kill silences the tail in every mode ==\n");
    for (int m = 0; m < 6; ++m)
    {
        BloomEngine e; e.prepare (sr, 512);
        if (m == Convolution) e.setConvolution (pack);
        EngineParams p; p.mode = m; p.mix = 1.0f; p.decay = 8.0f; p.predelayMs = 0; p.shim1 = 0; p.swellMs = 300;
        std::mt19937 g (3); std::normal_distribution<float> nd (0, 0.2f);
        const size_t L = (size_t) (sr * 1.5);
        std::vector<float> in (L, 0.f); for (size_t i = 0; i < (size_t) (sr * 0.5); ++i) in[i] = nd (g);
        auto a = render (e, p, in, in);                       // 0.5 s of noise, then 1 s of tail
        const float tail = rms (a.l, (size_t) (sr * 1.0), L);
        p.kill = true;
        std::vector<float> z ((size_t) (sr * 0.5), 0.f);
        auto k = render (e, p, z, z);                         // hold Kill for 0.5 s of silence
        const float killed = rms (k.l, (size_t) (sr * 0.25), z.size());
        CHECK (killed < tail * 0.05f + 1e-6f, "%s: kill drops tail %.5f -> %.6f", names[m], tail, killed);
    }
    std::printf ("\n%s (%d failures)\n", failures ? "FAILED" : "ALL PASSED", failures);
    return failures ? 1 : 0;
}
