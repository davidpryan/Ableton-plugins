// JUCE-free tests for the Acoustic Body engine. Build with -DAB_BUILD_TESTS=ON -DAB_TESTS_ONLY=ON.
#include "BodyEngine.h"
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace acousticbody;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Pink
{
    std::mt19937 rng { 1234 }; std::uniform_real_distribution<float> u { -1.f, 1.f };
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    float next()
    {
        const float w = u (rng);
        b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f; b2 = 0.96900f * b2 + w * 0.1538520f;
        b3 = 0.86650f * b3 + w * 0.3104856f; b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
        const float o = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f; b6 = w * 0.115926f;
        return o * 0.11f;
    }
};

static Params plain()
{
    Params p; p.room = 0; p.di = 0; p.mix = 1; p.setup = 0; return p;
}

static double rms (const std::vector<float>& v, size_t from = 0)
{
    double s = 0; for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, v.size() - from));
}

// Runs a mono-in stereo-out render in blocks of 256.
static void render (Engine& e, const Params& p, const std::vector<float>& in, std::vector<float>& L, std::vector<float>& R)
{
    L = in; R = in;
    for (size_t s = 0; s < in.size(); s += 256)
    {
        const int n = (int) std::min<size_t> (256, in.size() - s);
        e.process (L.data() + s, R.data() + s, L.data() + s, R.data() + s, n, true, p);
    }
}

static void testFiniteEverywhere()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int body = 0; body < NumBodies; ++body)
            for (int setup = 0; setup < NumSetups; ++setup)
            {
                Engine e; e.prepare (fs);
                Params p; p.body = body; p.setup = setup; p.room = 0.6f; p.roomSize = 1.f; p.bodyAmt = 1.5f; p.ring = 1.f; p.size = -1.f;
                p.mic[0] = { 0.5f, 5.f, 2 }; p.mic[1] = { 1.f, 100.f, 3 };
                std::vector<float> in ((size_t) (fs * 0.5));
                Pink pk; for (size_t i = 0; i < in.size(); ++i) in[i] = (i % 9000 < 40 ? 0.9f : 0.f) + pk.next();
                std::vector<float> L, R; render (e, p, in, L, R);
                float peak = 0; bool fin = true;
                for (size_t i = 0; i < L.size(); ++i) { fin = fin && std::isfinite (L[i]) && std::isfinite (R[i]); peak = std::max ({ peak, std::abs (L[i]), std::abs (R[i]) }); }
                CHECK (fin, "non-finite output fs=%g body=%d setup=%d", fs, body, setup);
                CHECK (peak < 8.f, "output peak %g too hot fs=%g body=%d setup=%d", peak, fs, body, setup);
            }
}

static void testDryAtMixZero()
{
    Engine e; e.prepare (48000);
    Params p; p.mix = 0; p.room = 0.5f;
    std::vector<float> in (4800); Pink pk; for (auto& v : in) v = pk.next();
    std::vector<float> L, R; render (e, p, in, L, R);
    double err = 0; for (size_t i = 0; i < in.size(); ++i) err = std::max (err, (double) std::abs (L[i] - in[i]) + std::abs (R[i] - in[i]));
    CHECK (err < 1e-6, "mix 0 should pass the dry signal (err %g)", err);
}

static void testResponseMatchesRender()
{
    const double fs = 48000;
    for (int body : { 0, 3, 6 })
        for (float pos : { 0.1f, 0.5f, 0.8f })
        {
            Params p = plain(); p.body = body; p.mic[0].pos = pos; p.mic[0].distCm = 15.f; p.mic[0].type = 1;
            Design d; makeDesign (p, fs, d);
            for (double f : { 82.0, 110.0, 196.0, 330.0, 700.0, 1500.0, 4000.0 })
            {
                Engine e; e.prepare (fs);
                std::vector<float> in ((size_t) fs * 3);
                for (size_t i = 0; i < in.size(); ++i) in[i] = 0.1f * (float) std::sin (2 * kPi * f * (double) i / fs);
                std::vector<float> L, R; render (e, p, in, L, R);
                const double measured = 20 * std::log10 (rms (L, in.size() / 2) / (0.1 / std::sqrt (2.0)));
                const double predicted = responseDb (d, fs, 0, f, e.allpasses());
                CHECK (std::abs (measured - predicted) < 0.75, "response body=%d pos=%.2f f=%g measured %.2f dB predicted %.2f dB", body, pos, f, measured, predicted);
            }
        }
}

static void testPlacementMatters()
{
    const double fs = 48000;
    Params p = plain();
    p.mic[0] = { 0.5f, 8.f, 0 };    // close at the sound hole
    p.mic[1] = { 0.05f, 8.f, 0 };   // close at the 12th fret
    Design d; makeDesign (p, fs, d);
    const double a0 = d.freq[0];
    const double boomHole = responseDb (d, fs, 0, a0), boomNeck = responseDb (d, fs, 1, a0);
    CHECK (boomHole > boomNeck + 3.0, "sound hole should be boomier at A0 (%.1f vs %.1f dB)", boomHole, boomNeck);
    const double hiHole = responseDb (d, fs, 0, 6000), hiNeck = responseDb (d, fs, 1, 6000);
    CHECK (hiNeck > hiHole + 1.0, "12th fret should be brighter at 6 kHz (%.1f vs %.1f dB)", hiNeck, hiHole);

    // distance flattens placement differences
    Params q = p; q.mic[0].distCm = 100.f; q.mic[1].distCm = 100.f;
    Design dq; makeDesign (q, fs, dq);
    const double spreadFar = std::abs (responseDb (dq, fs, 0, a0) - responseDb (dq, fs, 1, a0));
    CHECK (spreadFar < (boomHole - boomNeck) * 0.6, "far mics should differ less (%.1f dB)", spreadFar);

    // bodies differ
    Params r = plain(); r.body = 1; Design d1; makeDesign (r, fs, d1);
    r.body = 3; Design d3; makeDesign (r, fs, d3);
    CHECK (d1.freq[0] < d3.freq[0], "jumbo air mode should sit below parlor");
}

static void testLevelMatched()
{
    const double fs = 48000;
    Pink pk; std::vector<float> in ((size_t) fs * 2); for (auto& v : in) v = pk.next();
    // Reference: the neutral path (no body, omni at a metre). Every mic and body should land near it.
    double inRms;
    {
        Params p = plain(); p.bodyAmt = 0; p.piezo = 0; p.lowCut = 20; p.mic[0] = { 0.5f, 100.f, 4 };
        Engine e; e.prepare (fs); std::vector<float> L, R; render (e, p, in, L, R);
        inRms = rms (L, in.size() / 4);
    }
    double lo = 1e9, hi = -1e9;
    for (int body = 0; body < NumBodies; ++body)
        for (float pos : { 0.0f, 0.5f, 1.0f })
            for (float dist : { 5.f, 30.f, 100.f })
                for (int type = 0; type < NumMicTypes; ++type)
                {
                    Params p = plain(); p.body = body; p.mic[0] = { pos, dist, type }; p.piezo = 0; p.lowCut = 20;
                    Engine e; e.prepare (fs);
                    std::vector<float> L, R; render (e, p, in, L, R);
                    const double db = 20 * std::log10 (rms (L, in.size() / 4) / inRms);
                    lo = std::min (lo, db); hi = std::max (hi, db);
                    CHECK (std::abs (db) < 4.0, "level %.1f dB body=%d pos=%.1f dist=%.0f type=%d", db, body, pos, dist, type);
                }
    std::printf ("  level range across bodies, positions, distances and mics: %.1f .. %.1f dB\n", lo, hi);
}

static void testStereoAndMono()
{
    const double fs = 48000;
    Pink pk; std::vector<float> in ((size_t) fs); for (auto& v : in) v = pk.next();
    Params p = plain(); p.setup = 0;
    { Engine e; e.prepare (fs); std::vector<float> L, R; render (e, p, in, L, R);
      double diff = 0; for (size_t i = 0; i < L.size(); ++i) diff = std::max (diff, (double) std::abs (L[i] - R[i]));
      CHECK (diff < 1e-6, "single mic should be mono (diff %g)", diff); }
    p.setup = 2; p.width = 1.f;
    { Engine e; e.prepare (fs); std::vector<float> L, R; render (e, p, in, L, R);
      double sLR = 0, sLL = 0, sRR = 0;
      for (size_t i = in.size() / 4; i < L.size(); ++i) { sLR += (double) L[i] * R[i]; sLL += (double) L[i] * L[i]; sRR += (double) R[i] * R[i]; }
      const double corr = sLR / std::sqrt (sLL * sRR);
      CHECK (corr < 0.97 && corr > 0.2, "stereo pair correlation %.3f should be wide but not out of phase", corr);
      std::printf ("  stereo pair L/R correlation: %.3f\n", corr); }
    p.width = 0.f;
    { Engine e; e.prepare (fs); std::vector<float> L, R; render (e, p, in, L, R);
      double diff = 0; for (size_t i = 4800; i < L.size(); ++i) diff = std::max (diff, (double) std::abs (L[i] - R[i]));
      CHECK (diff < 1e-5, "width 0 should collapse the pair (diff %g)", diff); }
}

static void testTailDecays()
{
    const double fs = 44100;
    Engine e; e.prepare (fs);
    Params p; p.room = 1.f; p.roomSize = 1.f; p.ring = 1.f; p.body = 6; p.setup = 2;
    Pink pk; std::vector<float> in ((size_t) fs * 6, 0.f); for (size_t i = 0; i < (size_t) fs; ++i) in[i] = pk.next();
    std::vector<float> L, R; render (e, p, in, L, R);
    float tail = 0; for (size_t i = in.size() - 4410; i < in.size(); ++i) tail = std::max ({ tail, std::abs (L[i]), std::abs (R[i]) });
    CHECK (tail < 1e-5f, "tail should die out after 5 s (peak %g)", tail);
}

static void testSmoothAutomation()
{
    // A slow sine while sweeping position, distance, body and setup: no jumps larger than the sine's own slope allows.
    const double fs = 48000, f = 220;
    Engine e; e.prepare (fs);
    Params p = plain();
    float prevL = 0, maxStep = 0, maxRef = 0;
    std::vector<float> L (64), R (64);
    for (int blk = 0; blk < (int) (fs * 4 / 64); ++blk)
    {
        const float t = (float) blk / (float) (fs * 4 / 64);
        p.mic[0].pos = t; p.mic[0].distCm = 5.f + 95.f * t; p.mic[1].pos = 1.f - t;
        p.body = (blk / 600) % NumBodies; p.setup = (blk / 900) % NumSetups; p.size = std::sin (t * 9.f);
        for (int i = 0; i < 64; ++i) L[(size_t) i] = R[(size_t) i] = 0.25f * (float) std::sin (2 * kPi * f * (double) (blk * 64 + i) / fs);
        e.process (L.data(), R.data(), L.data(), R.data(), 64, true, p);
        for (int i = 0; i < 64; ++i)
        {
            if (blk > 100) maxStep = std::max (maxStep, std::abs (L[(size_t) i] - prevL));
            maxRef = std::max (maxRef, std::abs (L[(size_t) i]));
            prevL = L[(size_t) i];
        }
    }
    // a sine of amplitude A at 220 Hz changes at most A * 2 pi f / fs per sample
    const float slopeLimit = maxRef * (float) (2 * kPi * f / fs);
    CHECK (maxStep < slopeLimit * 3.f, "automation produced a jump of %g (limit %g)", maxStep, slopeLimit * 3.f);
}

int main()
{
    testFiniteEverywhere();
    testDryAtMixZero();
    testResponseMatchesRender();
    testPlacementMatters();
    testLevelMatched();
    testStereoAndMono();
    testTailDecays();
    testSmoothAutomation();
    if (failures == 0) std::printf ("All Acoustic Body engine tests passed\n");
    return failures == 0 ? 0 : 1;
}
