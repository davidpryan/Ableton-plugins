// JUCE-free tests for the Width Kit engine.
#include "WidthEngine.h"
#include <cstdio>
#include <cstdlib>

using namespace widthkit;
static int failures = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } } while (0)

static const double SR = 48000.0;

static float rms (const std::vector<float>& v, size_t from = 0)
{ double s = 0; for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i]; return (float) std::sqrt (s / (double) (v.size() - from)); }

static void run (Engine& e, std::vector<float>& l, std::vector<float>& r, const Params& p)
{ const int blk = 256; for (size_t i = 0; i < l.size(); i += blk) e.process (l.data() + i, r.data() + i, (int) std::min<size_t> (blk, l.size() - i), p); }

static void sine (std::vector<float>& v, float f, float a = 0.5f) { for (size_t i = 0; i < v.size(); ++i) v[i] = a * std::sin (2.f * kPi * f * (float) i / (float) SR); }

int main()
{
    const size_t N = 48000;
    Engine e; e.prepare (SR);

    { // neutral settings are transparent (sum of the three bands is allpass: magnitude flat)
        std::vector<float> l (N), r (N); sine (l, 1000.f); r = l; auto in = l;
        run (e, l, r, Params{});
        CHECK (std::fabs (rms (l, 4800) - rms (in, 4800)) < 0.01f, "neutral keeps level");
        CHECK (std::fabs (rms (l, 4800) - rms (r, 4800)) < 1e-4f, "neutral keeps mono");
    }
    { // width 0 on all bands collapses to mono
        e.prepare (SR); Params p; p.widthLo = p.widthMid = p.widthHi = 0.f;
        std::vector<float> l (N), r (N); sine (l, 700.f); for (size_t i = 0; i < N; ++i) r[i] = 0.5f * std::sin (2.f * kPi * 1300.f * (float) i / (float) SR);
        run (e, l, r, p);
        double d = 0; for (size_t i = 2000; i < N; ++i) d = std::max (d, (double) std::fabs (l[i] - r[i]));
        CHECK (d < 1e-3, "width 0 is mono");
    }
    { // side gain -inf-ish removes side; mid gain scales mono
        e.prepare (SR); Params p; p.midDb = -6.0206f;
        std::vector<float> l (N), r (N); sine (l, 500.f); r = l; auto in = l;
        run (e, l, r, p);
        CHECK (std::fabs (rms (l, 4800) / rms (in, 4800) - 0.5f) < 0.02f, "mid -6 dB halves a mono signal");
    }
    { // Haas on a mono source decorrelates the channels and keeps the left untouched
        e.prepare (SR); Params p; p.widener = Haas; p.amount = 1.f; p.haasMs = 10.f; p.haasSide = 1;
        std::vector<float> l (N), r (N); for (size_t i = 0; i < N; ++i) l[i] = ((float) std::rand() / RAND_MAX - 0.5f) * 0.5f; r = l; auto in = l;
        run (e, l, r, p);
        // right = left delayed by 480 samples (after the smoother has settled)
        double err = 0; for (size_t i = 24000; i < N; ++i) err += std::fabs (r[i] - l[i - 480]);
        CHECK (err / (double) (N - 24000) < 1e-2, "Haas delays the right channel by the set time");
        CHECK (e.getCorrelation() < 0.5f, "Haas lowers correlation of a noise source");
    }
    { // micro-pitch detunes the channels in opposite directions: output stays finite, level stays near unity, correlation drops
        e.prepare (SR); Params p; p.widener = MicroPitch; p.amount = 1.f; p.detuneCents = 12.f;
        std::vector<float> l (N * 2), r (N * 2); for (auto& v : l) v = ((float) std::rand() / RAND_MAX - 0.5f) * 0.6f; r = l; const float inRms = rms (l, 24000);
        run (e, l, r, p);
        bool finite = true; for (float v : l) finite = finite && std::isfinite (v); for (float v : r) finite = finite && std::isfinite (v);
        CHECK (finite, "micro-pitch finite");
        const float lv = rms (l, 24000);
        CHECK (lv > 0.8f * inRms && lv < 1.2f * inRms, "micro-pitch keeps level near unity");
        CHECK (e.getCorrelation() < 0.95f, "micro-pitch decorrelates a mono signal");
        CHECK (std::fabs (rms (l, 24000) - rms (r, 24000)) < 0.03f, "micro-pitch is balanced");
    }
    { // mono below: a stereo-opposite 60 Hz tone collapses, a 4 kHz one survives
        e.prepare (SR); Params p; p.monoBelow = 150.f;
        std::vector<float> l (N), r (N), l2, r2; sine (l, 60.f); for (size_t i = 0; i < N; ++i) r[i] = -l[i];
        run (e, l, r, p);
        CHECK (rms (l, 9600) < 0.03f, "low side content is monoed");
        e.prepare (SR);
        l2.resize (N); r2.resize (N); sine (l2, 4000.f); for (size_t i = 0; i < N; ++i) r2[i] = -l2[i];
        run (e, l2, r2, p);
        CHECK (rms (l2, 9600) > 0.30f, "high side content is preserved");
    }
    { // mono switch
        e.prepare (SR); Params p; p.mono = true;
        std::vector<float> l (N), r (N); sine (l, 800.f); for (size_t i = 0; i < N; ++i) r[i] = -l[i];
        run (e, l, r, p);
        CHECK (rms (l, 9600) < 1e-3f, "mono switch sums L and R");
    }
    { // widening: width 2 raises side energy
        e.prepare (SR); Params p; p.widthLo = p.widthMid = p.widthHi = 2.f;
        std::vector<float> l (N), r (N); sine (l, 1000.f, 0.3f); sine (r, 1000.f, 0.1f);
        auto sideIn = rms (l) - rms (r); (void) sideIn;
        std::vector<float> s0 (N); for (size_t i = 0; i < N; ++i) s0[i] = (l[i] - r[i]) * 0.5f;
        run (e, l, r, p);
        std::vector<float> s1 (N); for (size_t i = 0; i < N; ++i) s1[i] = (l[i] - r[i]) * 0.5f;
        CHECK (rms (s1, 9600) > 1.8f * rms (s0, 9600), "width 2 doubles the side signal");
    }

    if (failures == 0) std::printf ("All Width Kit engine tests passed\n");
    return failures == 0 ? 0 : 1;
}
