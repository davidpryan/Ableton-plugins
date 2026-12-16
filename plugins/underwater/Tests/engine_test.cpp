// JUCE-free checks for Slowed.h: pitch ratio of Varispeed, reverb stability and decay.
#include "Slowed.h"
#include <cstdio>
#include <cmath>
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

static double zeroCrossHz (const std::vector<float>& v, double sr)
{
    int zc = 0; for (size_t i = 1; i < v.size(); ++i) if (v[i - 1] <= 0 && v[i] > 0) ++zc;
    return zc / (v.size() / sr);
}

int main()
{
    const double sr = 48000;
    for (float speed : { 1.0f, 0.8f, 0.6f })
    {
        uw::Varispeed vs; vs.prepare (sr);
        std::vector<float> out;
        for (int i = 0; i < (int) (sr * 2); ++i)
        {
            float y = vs.process (std::sin (6.2831853f * 400.f * (float) i / (float) sr), speed);
            if (i > (int) sr / 2) out.push_back (y);
        }
        const double hz = zeroCrossHz (out, sr);
        std::printf ("speed %.2f -> %.1f Hz (expect %.1f)\n", speed, hz, 400.0 * speed);
        CHECK (std::fabs (hz - 400.0 * speed) < 12.0, "varispeed pitch ratio");
        float pk = 0; for (float y : out) pk = std::fmax (pk, std::fabs (y));
        CHECK (pk > 0.7f && pk < 1.3f, "varispeed level");
    }
    uw::FdnReverb rv; rv.prepare (sr); rv.setParams (0.5f, 4.f, 6000.f, 0.02f);
    float l, r, e1 = 0, e2 = 0, e3 = 0; bool ok = true;
    for (int i = 0; i < (int) (sr * 12); ++i)
    {
        float x = i == 0 ? 1.f : 0.f; rv.process (x, x, l, r);
        if (! std::isfinite (l) || ! std::isfinite (r) || std::fabs (l) > 4.f) ok = false;
        const float p = l * l + r * r;
        if (i > sr * 0.5 && i < sr * 1.5) e1 += p;
        if (i > sr * 3.5 && i < sr * 4.5) e2 += p;
        if (i > sr * 10.5 && i < sr * 11.5) e3 += p;
    }
    CHECK (ok, "reverb finite and bounded");
    CHECK (e1 > 0 && e2 < e1 && e3 < e2 * 0.2f, "reverb decays monotonically");
    const double db = 10.0 * std::log10 (e2 / e1);
    std::printf ("energy drop over 3s: %.1f dB (rt60 4s => ~-45 dB expected order)\n", db);
    CHECK (db < -20.0 && db > -80.0, "reverb RT60 sane");
    std::printf (fails ? "FAILED\n" : "OK\n");
    return fails;
}
