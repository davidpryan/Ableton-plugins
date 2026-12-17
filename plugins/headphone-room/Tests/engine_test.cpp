// JUCE-free tests for the Headphone Room engine.
#include "HeadphoneRoom.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
#define NEAR(a, b, tol) do { ++checks; const double va = (a), vb = (b); if (! (std::fabs (va - vb) <= (tol))) { ++failures; std::printf ("FAIL line %d: %s = %g, expected %g +/- %g\n", __LINE__, #a, va, vb, (double) (tol)); } } while (0)

static const double TWO_PI = 6.283185307179586;

// RMS in dB of a buffer region
static double rmsDb (const std::vector<float>& v, size_t from, size_t to)
{
    double e = 0; for (size_t i = from; i < to; ++i) e += (double) v[i] * v[i];
    return 10.0 * std::log10 (std::max (1e-20, e / (double) (to - from)));
}

struct Out { std::vector<float> L, R; };

// Runs the engine on a generated stereo signal in 256-sample blocks.
template <class Gen> static Out run (const hr::Settings& s, double sr, int n, Gen gen)
{
    hr::Engine e; e.prepare (sr, 256);
    Out o; o.L.resize ((size_t) n); o.R.resize ((size_t) n);
    for (int i = 0; i < n; ++i) gen (i, o.L[(size_t) i], o.R[(size_t) i]);
    for (int i = 0; i < n; i += 256) e.process (o.L.data() + i, o.R.data() + i, std::min (256, n - i), s);
    return o;
}

static hr::Settings plain()
{
    hr::Settings s; s.mode = hr::Mode::Off; s.corr = {}; s.autoHeadroom = false; return s;
}

int main()
{
    const double SR = 48000.0;

    // 1. Everything off: bit-transparent apart from float rounding
    {
        std::mt19937 rng (1); std::uniform_real_distribution<float> d (-0.5f, 0.5f);
        std::vector<float> ref (4800);
        for (auto& v : ref) v = d (rng);
        auto o = run (plain(), SR, 4800, [&] (int i, float& l, float& r) { l = ref[(size_t) i]; r = -ref[(size_t) i]; });
        double err = 0; for (int i = 0; i < 4800; ++i) err = std::max (err, (double) std::fabs (o.L[(size_t) i] - ref[(size_t) i]) + std::fabs (o.R[(size_t) i] + ref[(size_t) i]));
        CHECK (err < 1e-6);
    }

    // 2. Correction curve: inverse of the profile at 100 %, half at 50 %
    {
        hr::CorrectionSettings c; c.profile = 1;   // closed-back: +5 dB peak at 8.5 kHz in the profile
        const double dev = hr::profileDb (1, 8500.0, SR);
        CHECK (dev > 4.0);
        NEAR (hr::correctionDb (c, 8500.0, SR), -dev, 0.05);
        // profile + correction = flat everywhere at 100 %
        for (double f : { 30.0, 100.0, 1000.0, 3000.0, 8500.0, 15000.0 }) NEAR (hr::profileDb (1, f, SR) + hr::correctionDb (c, f, SR), 0.0, 0.05);
        c.amount = 0.5f;
        NEAR (hr::correctionDb (c, 8500.0, SR), -0.5 * dev, 0.3);
        // flat profile + flat target = 0 dB
        hr::CorrectionSettings flat;
        for (double f : { 20.0, 1000.0, 19000.0 }) NEAR (hr::correctionDb (flat, f, SR), 0.0, 1e-6);
        // tone controls do what they say
        flat.bassDb = 4.f; NEAR (hr::correctionDb (flat, 30.0, SR), 4.0, 0.3);
        flat.bassDb = 0.f; flat.airDb = -3.f; NEAR (hr::correctionDb (flat, 18000.0, SR), -3.0, 0.4);
        // targets tilt the right way
        hr::CorrectionSettings warm; warm.target = 1;
        CHECK (hr::correctionDb (warm, 50.0, SR) > 2.0 && hr::correctionDb (warm, 15000.0, SR) < -1.0);
        // every profile is fully inverted at 100 %
        for (int p = 0; p < (int) hr::profiles().size(); ++p)
        {
            hr::CorrectionSettings cp; cp.profile = p;
            double worst = 0;
            for (int k = 0; k <= 60; ++k) { const double f = 20.0 * std::pow (1000.0, k / 60.0); worst = std::max (worst, std::fabs (hr::profileDb (p, f, SR) + hr::correctionDb (cp, f, SR))); }
            CHECK (worst < 0.1);
        }
    }

    // 3. Correction processing matches the computed curve (sine at 8.5 kHz and at 60 Hz)
    for (double f : { 60.0, 8500.0 })
    {
        hr::Settings s = plain(); s.corr.profile = 3;   // bass-heavy consumer
        auto o = run (s, SR, 48000, [&] (int i, float& l, float& r) { l = r = 0.25f * (float) std::sin (TWO_PI * f * i / SR); });
        const double inDb = 20.0 * std::log10 (0.25 / std::sqrt (2.0));
        NEAR (rmsDb (o.L, 24000, 48000) - inDb, hr::correctionDb (s.corr, f, SR), 0.3);
    }

    // 4. Auto headroom: the peak boost is taken off the output gain
    {
        hr::CorrectionSettings c; c.profile = 6;   // earbuds: correction boosts the bass by ~6 dB
        const double boost = hr::maxBoostDb (c, SR);
        CHECK (boost > 4.0);
        hr::Settings s = plain(); s.corr = c; s.autoHeadroom = true;
        auto o = run (s, SR, 48000, [&] (int i, float& l, float& r) { l = r = 0.25f * (float) std::sin (TWO_PI * 1000.0 * i / SR); });
        const double inDb = 20.0 * std::log10 (0.25 / std::sqrt (2.0));
        NEAR (rmsDb (o.L, 24000, 48000) - inDb, hr::correctionDb (c, 1000.0, SR) - boost, 0.3);
    }

    // 5. Crossfeed: hard-left bass reaches the right ear at the feed gain, treble barely does;
    //    a centred signal keeps its level at low and high frequencies.
    {
        hr::Settings s = plain(); s.mode = hr::Mode::Crossfeed; s.xfeedAmount = 0.6f; s.xfeedCutoff = 700.f;
        const double g = hr::Crossfeed::feedGain (0.6f);
        auto lo = run (s, SR, 48000, [&] (int i, float& l, float& r) { l = 0.3f * (float) std::sin (TWO_PI * 60.0 * i / SR); r = 0; });
        NEAR (rmsDb (lo.R, 24000, 48000) - rmsDb (lo.L, 24000, 48000), 20.0 * std::log10 (g / (1.0 - g)), 0.7);
        auto hi = run (s, SR, 48000, [&] (int i, float& l, float& r) { l = 0.3f * (float) std::sin (TWO_PI * 8000.0 * i / SR); r = 0; });
        CHECK (rmsDb (hi.R, 24000, 48000) - rmsDb (hi.L, 24000, 48000) < -30.0);
        for (double f : { 60.0, 200.0, 2000.0, 8000.0 })
        {
            auto m = run (s, SR, 48000, [&] (int i, float& l, float& r) { l = r = 0.3f * (float) std::sin (TWO_PI * f * i / SR); });
            NEAR (rmsDb (m.L, 24000, 48000), 20.0 * std::log10 (0.3 / std::sqrt (2.0)), 1.5);
        }
        // the cross path is delayed by the interaural time: impulse on L arrives later on R
        auto imp = run (s, SR, 4800, [&] (int i, float& l, float& r) { l = i == 100 ? 1.f : 0.f; r = 0; });
        int peakR = 0; for (int i = 0; i < 4800; ++i) if (std::fabs (imp.R[(size_t) i]) > std::fabs (imp.R[(size_t) peakR])) peakR = i;
        CHECK (peakR > 100 + (int) (hr::Crossfeed::kItdSeconds * SR) - 1);
        CHECK (std::fabs (imp.L[100]) > 0.5f);
    }

    // 6. Geometry: speakers in the room at the requested angle, reflections after the direct sound
    {
        auto g = hr::makeGeometry (1, 30.f, 1.4f);
        const double dx = g.speaker[1].x - g.listener.x, dy = g.speaker[1].y - g.listener.y;
        NEAR (std::atan2 (dx, dy) * 180.0 / hr::kPi, 30.0, 0.01);
        NEAR (g.distance, 1.4, 1e-4);
        for (int s = 0; s < 2; ++s)
            for (int w = 0; w < 6; ++w)
            {
                const auto& im = g.image[s][w];
                const double ri = std::hypot (std::hypot (im.x - g.listener.x, im.y - g.listener.y), im.z - g.listener.z);
                CHECK (ri > g.distance);
            }
        // distance is clamped so speakers stay inside a small room
        auto small = hr::makeGeometry (0, 30.f, 10.f);
        CHECK (small.speaker[1].y < small.room.depth - 0.29 && small.speaker[1].x < small.room.width - 0.29);
        // Woodworth ITD for a source at 90 degrees is about 0.66 ms
        NEAR (hr::woodworthItd (hr::kPi / 2) * 1000.0, 0.656, 0.01);
    }

    // 7. Speaker room: a left-only click reaches the left ear first, by the ITD of a 30 degree source
    {
        hr::Settings s = plain(); s.mode = hr::Mode::Room; s.room = { 5, 30.f, 1.4f, 0.f };   // anechoic, dry
        auto imp = run (s, SR, 9600, [&] (int i, float& l, float& r) { l = i == 1000 ? 1.f : 0.f; r = 0; });
        auto first = [] (const std::vector<float>& v) { for (size_t i = 0; i < v.size(); ++i) if (std::fabs (v[i]) > 0.02f) return (int) i; return -1; };
        const int fl = first (imp.L), fr = first (imp.R);
        CHECK (fl == 1000);   // no added latency
        const double itd = hr::woodworthItd (30.0 * hr::kPi / 180.0) * SR;
        NEAR (fr - fl, itd, 2.0);
        // the far ear is quieter and darker
        double eL = 0, eR = 0; for (int i = 0; i < 9600; ++i) { eL += imp.L[(size_t) i] * imp.L[(size_t) i]; eR += imp.R[(size_t) i] * imp.R[(size_t) i]; }
        CHECK (eR < eL * 0.7);
    }

    // 8. Speaker room: centred mono keeps its level when dry, and both ears get the same energy
    {
        hr::Settings s = plain(); s.mode = hr::Mode::Room; s.room = { 5, 30.f, 1.4f, 0.f };
        auto m = run (s, SR, 48000, [&] (int i, float& l, float& r) { l = r = 0.3f * (float) std::sin (TWO_PI * 200.0 * i / SR); });
        NEAR (rmsDb (m.L, 24000, 48000), 20.0 * std::log10 (0.3 / std::sqrt (2.0)), 1.0);
        NEAR (rmsDb (m.L, 24000, 48000), rmsDb (m.R, 24000, 48000), 0.05);
        // with the room on, loudness stays in a sensible window for every room
        for (int room = 0; room < (int) hr::rooms().size(); ++room)
        {
            s.room = { room, 30.f, 1.4f, 0.6f };
            std::mt19937 rng (7); std::normal_distribution<float> nd (0.f, 0.1f);
            auto o = run (s, SR, 96000, [&] (int, float& l, float& r) { l = r = nd (rng); });
            const double d = rmsDb (o.L, 48000, 96000) - 20.0 * std::log10 (0.1);
            CHECK (d > -6.0 && d < 4.0);
        }
    }

    // 9. Speaker room: reflections and a decaying tail appear only when Room mix is up
    {
        hr::Settings s = plain(); s.mode = hr::Mode::Room;
        auto energyAfter = [&] (float mix, int room, size_t a, size_t b)
        {
            s.room = { room, 30.f, 1.4f, mix };
            auto o = run (s, SR, 96000, [&] (int i, float& l, float& r) { l = r = i == 100 ? 1.f : 0.f; });
            return rmsDb (o.L, a, b);
        };
        CHECK (energyAfter (0.f, 2, 2400, 9600) < -120.0);            // dry: nothing after 50 ms
        const double early = energyAfter (0.8f, 2, 2400, 9600);
        const double late = energyAfter (0.8f, 2, 38400, 48000);
        CHECK (early > -80.0);
        CHECK (late < early - 10.0);                                 // tail decays
        // bigger rooms ring longer
        CHECK (energyAfter (0.8f, 4, 38400, 48000) > energyAfter (0.8f, 0, 38400, 48000) + 10.0);
    }

    // 10. Parameter changes cross-fade without jumps, and stay stable for every mode and rate
    {
        for (double sr : { 44100.0, 96000.0, 192000.0 })
        {
            hr::Engine e; e.prepare (sr, 512);
            std::mt19937 rng (3); std::uniform_real_distribution<float> d (-1.f, 1.f);
            std::vector<float> L (512), R (512);
            float peak = 0; bool finite = true;
            for (int b = 0; b < (int) (sr * 3 / 512); ++b)
            {
                hr::Settings s; s.mode = (hr::Mode) ((b / 40) % 3); s.corr.profile = (b / 25) % 8; s.corr.target = (b / 33) % 4;
                s.room = { (b / 30) % 6, 15.f + (float) (b % 30), 0.6f + 0.02f * (float) (b % 100), 0.7f };
                s.xfeedAmount = (float) (b % 10) / 10.f;
                for (int i = 0; i < 512; ++i) { L[(size_t) i] = d (rng); R[(size_t) i] = d (rng); }
                e.process (L.data(), R.data(), 512, s);
                for (int i = 0; i < 512; ++i) { finite = finite && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]); peak = std::max (peak, std::max (std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i]))); }
            }
            CHECK (finite);
            CHECK (peak < 8.f);
        }
        // a slow sweep of the speaker angle on a sine produces no clicks (sample-to-sample jumps)
        hr::Engine e; e.prepare (SR, 256);
        std::vector<float> L (256), R (256);
        double maxStep = 0; float prev = 0; long long t = 0;
        for (int b = 0; b < 400; ++b)
        {
            hr::Settings s = plain(); s.mode = hr::Mode::Room; s.room = { 1, 20.f + 0.05f * (float) b, 1.4f, 0.4f };
            for (int i = 0; i < 256; ++i, ++t) L[(size_t) i] = R[(size_t) i] = 0.5f * (float) std::sin (TWO_PI * 100.0 * (double) t / SR);
            e.process (L.data(), R.data(), 256, s);
            for (int i = 0; i < 256; ++i) { if (b > 20) maxStep = std::max (maxStep, (double) std::fabs (L[(size_t) i] - prev)); prev = L[(size_t) i]; }
        }
        CHECK (maxStep < 0.05);   // a 100 Hz sine at 0.5 moves at most ~0.0065 per sample; allow room for the reverb
    }

    // 11. Mono and swap utilities
    {
        hr::Settings s = plain(); s.swap = true;
        auto o = run (s, SR, 256, [] (int, float& l, float& r) { l = 1.f; r = 0.f; });
        CHECK (o.L[10] == 0.f && o.R[10] == 1.f);
        s.swap = false; s.mono = true;
        o = run (s, SR, 256, [] (int, float& l, float& r) { l = 1.f; r = 0.f; });
        NEAR (o.L[10], 0.5, 1e-6); NEAR (o.R[10], 0.5, 1e-6);
    }

    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
