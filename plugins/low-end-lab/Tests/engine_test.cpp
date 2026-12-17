// Standalone engine tests: g++ -std=c++17 -O2 Tests/engine_test.cpp -o engine_test && ./engine_test
#include "../Source/LowEndEngine.h"
#include <cstdio>
#include <cstdlib>
using namespace lowend;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)
static double rms (const std::vector<float>& v, size_t a = 0) { double s = 0; for (size_t i = a; i < v.size(); ++i) s += v[i] * v[i]; return std::sqrt (s / (v.size() - a)); }

int main()
{
    const double sr = 48000; const int N = 48000;
    const float twoPi = 6.28318530718f;
    // 1) mono below: an out-of-phase 60 Hz tone becomes mono, a 2 kHz out-of-phase tone is untouched
    {
        LowEndEngine e; e.prepare (sr); Params p; p.monoFreq = 150.f; p.monoAmt = 1.f;
        std::vector<float> l (N), r (N), l2, r2;
        for (int i = 0; i < N; ++i) { float s = 0.5f * std::sin (twoPi * 60.f * i / (float) sr); l[i] = s; r[i] = -s; }
        l2 = l; r2 = r; e.process (l2.data(), r2.data(), N, true, p);
        std::vector<float> side (N); for (int i = 0; i < N; ++i) side[i] = 0.5f * (l2[i] - r2[i]);
        CHECK (rms (side, 24000) < 0.02, "60 Hz side content should be removed by mono-below");
        LowEndEngine e2; e2.prepare (sr);
        for (int i = 0; i < N; ++i) { float s = 0.5f * std::sin (twoPi * 2000.f * i / (float) sr); l[i] = s; r[i] = -s; }
        l2 = l; r2 = r; e2.process (l2.data(), r2.data(), N, true, p);
        for (int i = 0; i < N; ++i) side[i] = 0.5f * (l2[i] - r2[i]);
        CHECK (rms (side, 24000) > 0.3, "2 kHz side content should be preserved");
        Params off = p; off.monoAmt = 0.f; LowEndEngine e3; e3.prepare (sr);
        for (int i = 0; i < N; ++i) { float s = 0.5f * std::sin (twoPi * 60.f * i / (float) sr); l[i] = s; r[i] = -s; }
        l2 = l; r2 = r; e3.process (l2.data(), r2.data(), N, true, off);
        for (int i = 0; i < N; ++i) side[i] = 0.5f * (l2[i] - r2[i]);
        CHECK (rms (side, 24000) > 0.3, "amount 0 should leave the side content alone");
    }
    // 2) harmonics add energy above the fundamental, and stay finite
    {
        LowEndEngine e; e.prepare (sr); Params p; p.harmMix = 0.8f; p.harmDrive = 0.8f; p.harmFreq = 80.f; p.monoAmt = 0.f;
        std::vector<float> l (N), r (N);
        for (int i = 0; i < N; ++i) l[i] = r[i] = 0.6f * std::sin (twoPi * 50.f * i / (float) sr);
        auto dry = l; { LowEndEngine e0; e0.prepare (sr); Params q = p; q.harmMix = 0.f; auto r0 = dry; e0.process (dry.data(), r0.data(), N, true, q); }
        e.process (l.data(), r.data(), N, true, p);
        std::vector<float> diff (N); bool fin = true;
        for (int i = 0; i < N; ++i) { diff[i] = l[i] - dry[i]; fin = fin && std::isfinite (l[i]); }
        CHECK (fin, "harmonics output finite");
        CHECK (rms (diff, 24000) > 0.01, "harmonics should add energy");
        // fundamental should not be changed much: correlate diff with 50 Hz sine
        double cs = 0, sn = 0; for (int i = 24000; i < N; ++i) { cs += diff[i] * std::cos (twoPi * 50.f * i / (float) sr); sn += diff[i] * std::sin (twoPi * 50.f * i / (float) sr); }
        double fund = 2.0 * std::sqrt (cs * cs + sn * sn) / (N - 24000);
        CHECK (fund < 0.05, "added content should not be at the fundamental");
    }
    // 3) rumble: a kick-like burst leaves a tail, ducking reduces it, always finite
    {
        Params p; p.rumbleMix = 0.8f; p.rumbleDecay = 2.f; p.rumbleFreq = 100.f; p.rumbleDuck = 0.f; p.monoAmt = 0.f;
        std::vector<float> l (N * 2, 0.f), r;
        for (int i = 0; i < 4800; ++i) l[i] = 0.9f * std::sin (twoPi * 55.f * i / (float) sr) * std::exp (-i / 1500.f);
        r = l; auto dry = l;
        LowEndEngine e; e.prepare (sr); e.process (l.data(), r.data(), N * 2, true, p);
        bool fin = true; for (float v : l) fin = fin && std::isfinite (v);
        CHECK (fin, "rumble output finite");
        std::vector<float> tail (l.begin() + 12000, l.begin() + 36000);
        CHECK (rms (tail) > 0.005, "rumble should leave a tail after the kick");
        CHECK (rms (std::vector<float> (l.begin() + 80000, l.end())) < rms (tail), "rumble tail should decay");
        // sustained input with full duck vs none
        std::vector<float> a (N), b (N), ar, br;
        for (int i = 0; i < N; ++i) a[i] = b[i] = 0.5f * std::sin (twoPi * 55.f * i / (float) sr);
        ar = a; br = b;
        Params d = p; d.rumbleDuck = 1.f; LowEndEngine e1, e2; e1.prepare (sr); e2.prepare (sr);
        e1.process (a.data(), ar.data(), N, true, p); e2.process (b.data(), br.data(), N, true, d);
        CHECK (rms (b, 24000) < rms (a, 24000), "ducking should reduce the rumble");
    }
    // 4) pitch tracker
    for (float f : { 38.f, 45.f, 55.f, 82.4f, 110.f, 150.f })
    {
        PitchTracker t; t.prepare (sr);
        for (int i = 0; i < 24000; ++i) t.push (0.5f * std::sin (twoPi * f * i / (float) sr) + 0.15f * std::sin (twoPi * 2 * f * i / (float) sr));
        float hz = t.analyse();
        char m[64]; std::snprintf (m, sizeof m, "pitch %.1f Hz detected as %.2f", f, hz);
        CHECK (std::fabs (hz - f) < f * 0.015f, m);
    }
    { PitchTracker t; t.prepare (sr); for (int i = 0; i < 24000; ++i) t.push (0.f); CHECK (t.analyse() == 0.f, "silence has no pitch");
      for (int i = 0; i < 24000; ++i) t.push (((std::rand() % 2000) - 1000) / 2000.f);
      (void) t.analyse(); }
    // 5) mono layout / extreme params never produce NaN
    {
        LowEndEngine e; e.prepare (44100); Params p; p.monoFreq = 300; p.harmMix = 1; p.harmDrive = 1; p.rumbleMix = 1; p.rumbleDecay = 8; p.rumbleDuck = 0;
        std::vector<float> l (44100); for (size_t i = 0; i < l.size(); ++i) l[i] = ((std::rand() % 2000) - 1000) / 1000.f;
        e.process (l.data(), nullptr, (int) l.size(), false, p);
        bool fin = true; float mx = 0; for (float v : l) { fin = fin && std::isfinite (v); mx = std::max (mx, std::fabs (v)); }
        CHECK (fin && mx < 20.f, "extreme settings stay finite and bounded");
    }
    std::printf (fails ? "%d FAILED\n" : "all engine tests passed\n", fails);
    return fails ? 1 : 0;
}
