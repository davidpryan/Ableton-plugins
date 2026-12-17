// JUCE-free tests for the Align engine.
#include "AlignEngine.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
#define NEAR(a, b, tol) do { ++checks; const double va = (a), vb = (b); if (! (std::fabs (va - vb) <= (tol))) { ++failures; std::printf ("FAIL line %d: %s = %g, expected %g +/- %g\n", __LINE__, #a, va, vb, (double) (tol)); } } while (0)

static const double SR = 48000.0;

// A drum-ish reference: decaying noise hits plus a low tom tone, every 250 ms.
static std::vector<float> drums (int n, unsigned seed)
{
    std::mt19937 rng (seed); std::normal_distribution<float> g (0.f, 1.f);
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = std::fmod (i / SR, 0.25);
        const double env = std::exp (-t * 30.0);
        x[(size_t) i] = (float) (0.3 * env * g (rng) + 0.5 * env * std::sin (al::kTwoPi * 110.0 * t));
    }
    return x;
}

// main = gain * polarity * ref delayed by lag samples (fractional), plus a little room noise
static std::vector<float> delayed (const std::vector<float>& ref, double lag, float gain, unsigned seed, float noise = 0.005f)
{
    std::mt19937 rng (seed); std::normal_distribution<float> g (0.f, 1.f);
    std::vector<float> m (ref.size());
    for (size_t i = 0; i < ref.size(); ++i) m[i] = gain * al::interpAt (ref.data(), (int) ref.size(), (double) i - lag) + noise * g (rng);
    return m;
}

// "Syllables" for the timing tests: band-coloured noise bursts of random length with gaps.
// The envelope and colour follow the plan; each call uses its own noise, like a second take.
struct Syl { double start, len; int colour; };
static std::vector<Syl> plan (double seconds, unsigned seed)
{
    std::mt19937 rng (seed); std::uniform_real_distribution<double> u (0.0, 1.0);
    std::vector<Syl> p; double t = 0.1;
    while (t < seconds - 0.4) { const double len = 0.08 + 0.22 * u (rng); p.push_back ({ t, len, (int) (u (rng) * 3) }); t += len + 0.04 + 0.15 * u (rng); }
    return p;
}
// offsetAt(t) moves the performance later by that many seconds at time t
template <class F> static std::vector<float> sing (const std::vector<Syl>& p, double seconds, unsigned seed, F offsetAt)
{
    std::mt19937 rng (seed); std::normal_distribution<float> g (0.f, 1.f);
    const int n = (int) (seconds * SR);
    std::vector<float> x ((size_t) n, 0.f);
    al::Biquad bp[3]; bp[0].setBandpass (SR, 300, 1.0); bp[1].setBandpass (SR, 1200, 1.0); bp[2].setBandpass (SR, 4000, 1.0);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR - offsetAt (i / SR);
        const float noise = g (rng);
        float y[3] = { bp[0].process (noise), bp[1].process (noise), bp[2].process (noise) };
        float v = 0;
        for (auto& s : p)
            if (t >= s.start && t < s.start + s.len)
            {
                const double ph = (t - s.start) / s.len;
                const double env = std::min (1.0, ph * 12.0) * std::min (1.0, (1.0 - ph) * 5.0);
                v = (float) (env * 2.0 * y[s.colour]);
            }
        x[(size_t) i] = v;
    }
    return x;
}

int main()
{
    // --- Delay: integer and fractional delays of a sine
    {
        al::Delay d; d.prepare (4096);
        const double f = 1000.0, del = 37.25;
        double err = 0, errI = 0;
        for (int i = 0; i < 20000; ++i)
        {
            d.push ((float) std::sin (al::kTwoPi * f * i / SR));
            if (i > 1000)
            {
                const double want = std::sin (al::kTwoPi * f * (i - del - al::kPad) / SR);
                err = std::max (err, std::abs (d.read (del) - want));
                const double wantI = std::sin (al::kTwoPi * f * (i - 12 - al::kPad) / SR);
                errI = std::max (errI, std::abs (d.readInt (12) - wantI));
            }
        }
        CHECK (err < 0.003);
        CHECK (errI < 1e-6);
        // 15 kHz still passes at near unity through a half-sample delay
        al::Delay d2; d2.prepare (4096);
        double peak = 0;
        for (int i = 0; i < 20000; ++i) { d2.push ((float) std::sin (al::kTwoPi * 15000.0 * i / SR)); if (i > 1000) peak = std::max (peak, (double) std::abs (d2.read (10.5))); }
        NEAR (peak, 1.0, 0.06);
    }

    // --- Allpass: unity magnitude, phase -180 degrees at the centre frequency
    {
        al::Biquad ap; ap.setAllpass (SR, 500.0, 0.7);
        double pin = 0, pout = 0;
        for (int i = 0; i < 48000; ++i) { const float x = (float) std::sin (al::kTwoPi * 2000.0 * i / SR); const float y = ap.process (x); if (i > 4800) { pin += x * x; pout += y * y; } }
        NEAR (pout / pin, 1.0, 0.01);
        NEAR (std::abs (al::allpassPhaseDeg (SR, 500.0, 0.7, 500.0)), 180.0, 1.0);
        NEAR (al::allpassPhaseDeg (SR, 500.0, 0.7, 5.0), 0.0, 5.0);
    }

    const int n = (int) (1.5 * SR);
    const auto ref = drums (n, 1);

    // --- Phase analysis: a far mic 4.3 ms late (about 1.5 m), polarity flipped, quieter
    {
        const double lag = 206.4;
        const auto m = delayed (ref, lag, -0.5f, 2);
        const auto r = al::analysePhase (m.data(), ref.data(), n, SR, al::kPhaseLookSec);
        CHECK (r.valid);
        NEAR (r.lag, lag, 0.25);
        CHECK (r.flip);
        CHECK (! r.outOfRange);
        CHECK (r.corrAligned > 0.95f);
        CHECK (r.corrRaw < r.corrAligned - 0.3f);
        CHECK (r.peak > 0.5f);
        std::printf ("phase: lag %.3f (want %.1f), corr raw %.3f -> aligned %.3f, peak %.2f\n", r.lag, lag, r.corrRaw, r.corrAligned, r.peak);
    }
    // --- the main arriving EARLIER than the reference (negative lag), sub-sample
    {
        const double lag = -48.7;
        const auto m = delayed (ref, lag, 0.8f, 3);
        const auto r = al::analysePhase (m.data(), ref.data(), n, SR, al::kPhaseLookSec);
        NEAR (r.lag, lag, 0.25);
        CHECK (! r.flip);
        CHECK (r.corrAligned > 0.95f);
    }
    // --- out of range is reported
    {
        const auto m = delayed (ref, 0.04 * SR, 1.f, 4);
        const auto r = al::analysePhase (m.data(), ref.data(), n, SR, al::kPhaseLookSec);
        CHECK (! r.valid || r.outOfRange || r.corrAligned < 0.5f);
    }
    // --- a phase-rotated close mic (bottom snare through a 250 Hz allpass): the search finds an allpass
    {
        std::vector<float> m (ref.size());
        al::Biquad ap; ap.setAllpass (SR, 250.0, 0.8);
        for (size_t i = 0; i < ref.size(); ++i) m[i] = ap.process (ref[i]);
        const auto r = al::analysePhase (m.data(), ref.data(), n, SR, al::kPhaseLookSec);
        CHECK (r.valid);
        CHECK (r.apUse);
        CHECK (r.corrFinal > r.corrAligned + 0.03f);
        std::printf ("allpass: found %.0f Hz Q %.1f, corr %.3f -> %.3f\n", r.apFreq, r.apQ, r.corrAligned, r.corrFinal);
    }
    // --- silence is not analysed
    {
        std::vector<float> z ((size_t) n, 0.f);
        CHECK (! al::analysePhase (z.data(), ref.data(), n, SR, al::kPhaseLookSec).valid);
    }

    // --- Timing: a double 40 ms late for 3 s, then 25 ms early
    {
        const double secs = 7.0;
        const auto p = plan (secs, 7);
        const auto lead = sing (p, secs, 11, [] (double) { return 0.0; });
        auto off = [] (double t) { return t < 3.5 ? 0.040 : -0.025; };
        const auto dbl = sing (p, secs, 12, off);
        al::TimingAligner ta; ta.prepare (SR); ta.setParams (80.f, 1.f, 30.f);
        al::Delay dl; dl.prepare ((int) (0.5 * SR));
        std::vector<float> out (lead.size());
        double sumA = 0, sumB = 0; int cntA = 0, cntB = 0;
        for (size_t i = 0; i < lead.size(); ++i)
        {
            const double d = ta.push (dbl[i], lead[i]);
            dl.push (dbl[i]);
            out[i] = dl.read (d);
            const double t = (double) i / SR - al::kTimingLookSec;   // output time
            if (t > 1.5 && t < 3.4) { sumA += ta.appliedOffsetMs(); ++cntA; }
            if (t > 5.0 && t < 6.6) { sumB += ta.appliedOffsetMs(); ++cntB; }
        }
        const double avgA = sumA / cntA, avgB = sumB / cntB;
        std::printf ("timing: applied %.1f ms (want 40), %.1f ms (want -25)\n", avgA, avgB);
        NEAR (avgA, 40.0, 6.0);
        NEAR (avgB, -25.0, 6.0);

        // envelope correlation with the (latency-delayed) lead improves after alignment
        auto envCorr = [&] (const std::vector<float>& x, int shift)
        {
            std::vector<float> a, b; float ea = 0, eb = 0;
            const int L = ta.latency() + al::kPad;
            for (size_t i = (size_t) L + 48000; i < lead.size(); ++i)
            {
                ea = std::max (std::abs (x[i - (size_t) shift]), ea * 0.998f);
                eb = std::max (std::abs (lead[i - (size_t) L]), eb * 0.998f);
                if (i % 48 == 0) { a.push_back (ea); b.push_back (eb); }
            }
            float ma = 0, mb = 0; for (size_t i = 0; i < a.size(); ++i) { ma += a[i]; mb += b[i]; }
            ma /= a.size(); mb /= b.size();
            for (size_t i = 0; i < a.size(); ++i) { a[i] -= ma; b[i] -= mb; }
            return al::correlation (a.data(), b.data(), (int) a.size());
        };
        const float before = envCorr (dbl, ta.latency() + al::kPad), after = envCorr (out, 0);
        std::printf ("timing: envelope correlation %.3f -> %.3f\n", before, after);
        CHECK (after > before + 0.1f);
        CHECK (after > 0.8f);
    }
    // --- Strength 50% applies half the correction; silence holds at zero offset
    {
        const double secs = 4.0;
        const auto p = plan (secs, 21);
        const auto lead = sing (p, secs, 31, [] (double) { return 0.0; });
        const auto dbl = sing (p, secs, 32, [] (double) { return 0.030; });
        al::TimingAligner ta; ta.prepare (SR); ta.setParams (60.f, 0.5f, 30.f);
        double sum = 0; int cnt = 0;
        for (size_t i = 0; i < lead.size(); ++i)
        {
            ta.push (dbl[i], lead[i]);
            const double t = (double) i / SR - al::kTimingLookSec;
            if (t > 2.0 && t < 3.5) { sum += ta.appliedOffsetMs(); ++cnt; }
        }
        NEAR (sum / cnt, 15.0, 4.0);

        al::TimingAligner z; z.prepare (SR); z.setParams (60.f, 1.f, 30.f);
        for (int i = 0; i < 96000; ++i) z.push (0.f, 0.f);
        NEAR (z.appliedOffsetMs(), 0.0, 1e-6);
    }

    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
