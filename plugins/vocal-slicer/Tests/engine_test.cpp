// Standalone engine tests (no JUCE): g++ -std=c++17 -O2 -I../Source/Engine engine_test.cpp
#include "SliceModel.h"
#include "SliceVoice.h"
#include "DemoVocal.h"
#include <cstdio>
#include <cstdlib>

static int fails = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++fails; std::printf ("FAIL %s:%d  %s  ", __FILE__, __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static float estimateF0 (const std::vector<float>& x, double sr, int from, int len)
{
    float bestv = -1; int bl = 0;
    for (int L = (int) (sr / 900); L < (int) (sr / 60); ++L)
    {
        float v = vs::nccf (x.data(), (int) x.size(), from, len, L);
        if (v > bestv + 1e-4f && (bl == 0 || v > 0.9f * bestv || v > bestv)) { if (v > bestv) { bestv = v; bl = L; } }
    }
    // prefer smallest lag within 90 % of best
    for (int L = (int) (sr / 900); L < bl; ++L) if (vs::nccf (x.data(), (int) x.size(), from, len, L) >= 0.9f * bestv) { bl = L; break; }
    return (float) (sr / bl);
}

static std::vector<float> renderVoice (std::shared_ptr<const vs::Model> m, int slice, float ratio, vs::VoiceParams p, int samples)
{
    vs::SliceVoice v; v.prepare (m->audio->sr);
    v.start (m, slice, 60, 1.f, ratio, p, 1);
    std::vector<float> L ((size_t) samples, 0.f), R ((size_t) samples, 0.f);
    const int blk = 128;
    for (int i = 0; i < samples; i += blk) v.render (L.data() + i, R.data() + i, std::min (blk, samples - i));
    return L;
}

int main()
{
    auto demo = vs::makeDemoVocal();
    const double sr = demo->sr;
    std::printf ("demo: %d samples, %zu pitch frames\n", demo->size(), demo->period.size());

    // --- onsets: 8 syllables expected
    auto on = vs::detectOnsets (demo->mono, sr, 0.5f);
    std::printf ("onsets (sens .5): %zu\n", on.size());
    CHECK (on.size() >= 7 && on.size() <= 10, "got %zu onsets", on.size());
    for (int s = 0; s < 8; ++s)
    {
        const int expect = (int) (sr * (0.1 + s * 0.58));
        int best = 1 << 30; for (int o : on) best = std::min (best, std::abs (o - expect));
        CHECK (best < (int) (sr * 0.04), "syllable %d: nearest onset %d samples away", s, best);
    }
    auto lo = vs::detectOnsets (demo->mono, sr, 0.0f), hi = vs::detectOnsets (demo->mono, sr, 1.0f);
    CHECK (hi.size() >= lo.size(), "sensitivity monotonic %zu vs %zu", hi.size(), lo.size());

    // --- pitch track
    auto m = std::make_shared<vs::Model>();
    m->audio = demo; m->slices = vs::slicesFromMarkers (on, demo->size());
    int voiced = 0; for (float p : demo->period) voiced += p > 0;
    CHECK (voiced > (int) demo->period.size() / 3, "voiced frames %d / %zu", voiced, demo->period.size());
    for (int s = 0; s < 8 && s < (int) m->slices.size(); ++s)
    {
        static const float notes[] = { 62, 65, 69, 67, 64, 69, 72, 65 };
        const float hz = vs::slicePitchHz (*demo, m->slices[(size_t) s]), want = 440.f * std::pow (2.f, (notes[s] - 69.f) / 12.f);
        CHECK (hz > 0 && std::abs (hz / want - 1.f) < 0.04f, "slice %d pitch %.1f want %.1f", s, hz, want);
    }

    // --- direct playback reproduces the slice
    vs::VoiceParams p; p.attack = 0.0005f; p.velAmount = 0.f; p.release = 0.02f; p.sustain = 1.f;
    const auto& s0 = m->slices[0];
    auto out = renderVoice (m, 0, 1.f, p, (s0.end - s0.start) + 4000);
    double e = 0, eo = 0; for (int i = s0.start + 2000; i < s0.start + 6000 && i < s0.end; ++i) { e += demo->mono[(size_t) i] * demo->mono[(size_t) i]; eo += out[(size_t) (i - s0.start)] * out[(size_t) (i - s0.start)]; }
    CHECK (std::abs (std::sqrt (eo / e) - 1.0) < 0.1, "direct gain %.3f", std::sqrt (eo / e));
    for (float x : out) CHECK (std::isfinite (x), "non-finite");

    // --- PSOLA pitch up / down keeps the slice duration and shifts f0
    int sl = 2;                                      // a clean voiced vowel
    const auto& S = m->slices[(size_t) sl];
    float f0 = vs::slicePitchHz (*demo, S);
    for (float semis : { 7.f, -7.f, 12.f })
    {
        const float ratio = std::pow (2.f, semis / 12.f);
        vs::VoiceParams q = p; q.formantLock = true;
        auto o = renderVoice (m, sl, ratio, q, (S.end - S.start) + 6000);
        int mid = (S.end - S.start) / 2 - 1500;
        float est = estimateF0 (o, sr, mid, 3000);
        CHECK (std::abs (est / (f0 * ratio) - 1.f) < 0.06f, "PSOLA %+.0f st: f0 %.1f want %.1f", semis, est, f0 * ratio);
        double eo2 = 0; int last = 0; for (size_t i = 0; i < o.size(); ++i) { eo2 += o[i] * o[i]; if (std::abs (o[i]) > 0.01f) last = (int) i; }
        CHECK (std::abs (last - (S.end - S.start)) < 0.15 * (S.end - S.start) + 2000, "PSOLA duration %d vs %d", last, S.end - S.start);
        CHECK (std::isfinite ((float) eo2) && eo2 > 1e-3, "energy %.4f", eo2);
    }

    // --- file at 44.1 kHz played in a 48 kHz host keeps its pitch
    {
        vs::VoiceParams q = p; q.formantLock = true;
        vs::SliceVoice v; v.prepare (48000.0); v.start (m, sl, 60, 1.f, std::pow (2.f, 5.f / 12.f), q, 1);
        std::vector<float> L (60000, 0.f), R (60000, 0.f);
        for (int i = 0; i < 60000; i += 128) v.render (L.data() + i, R.data() + i, std::min (128, 60000 - i));
        float est = estimateF0 (L, 48000.0, 6000, 3000);
        CHECK (std::abs (est / (f0 * std::pow (2.f, 5.f / 12.f)) - 1.f) < 0.06f, "48k host: f0 %.1f", est);
        auto d2 = renderVoice (m, sl, 1.f, p, 100);
        (void) d2;
    }

    // --- varispeed: ratio 2 halves duration and doubles pitch
    {
        vs::VoiceParams q = p; q.formantLock = false;
        auto o = renderVoice (m, sl, 2.f, q, (S.end - S.start) + 4000);
        int last = 0; for (size_t i = 0; i < o.size(); ++i) if (std::abs (o[i]) > 0.01f) last = (int) i;
        CHECK (std::abs (last - (S.end - S.start) / 2) < 0.15 * (S.end - S.start) / 2 + 1500, "varispeed duration %d vs %d", last, (S.end - S.start) / 2);
    }

    // --- reverse plays and terminates; one-shot voice ends by itself
    {
        vs::VoiceParams q = p; q.reverse = true;
        vs::SliceVoice v; v.prepare (sr); v.start (m, sl, 60, 1.f, 1.f, q, 1);
        std::vector<float> L (256), R (256); int blocks = 0;
        while (v.isActive() && blocks++ < 4000) { std::fill (L.begin(), L.end(), 0.f); std::fill (R.begin(), R.end(), 0.f); v.render (L.data(), R.data(), 256); }
        CHECK (! v.isActive(), "reverse voice never ended");
    }

    // --- stress: random pitch ratios, no NaN, voices terminate
    {
        uint32_t r = 7; auto rn = [&r] { r = r * 1664525u + 1013904223u; return (r >> 8) / 16777216.f; };
        for (int t = 0; t < 40; ++t)
        {
            vs::VoiceParams q = p; q.formantLock = rn() > 0.3f; q.reverse = rn() > 0.7f; q.formantRatio = std::pow (2.f, (rn() - 0.5f) * 1.5f);
            auto o = renderVoice (m, (int) (rn() * (m->slices.size() - 1)), std::pow (2.f, (rn() - 0.5f) * 4.f), q, 30000);
            for (float x : o) { CHECK (std::isfinite (x) && std::abs (x) < 8.f, "bad sample %f", x); if (! (std::isfinite (x) && std::abs (x) < 8.f)) break; }
        }
    }

    // --- beat slicing & marker helpers
    auto bm = vs::beatMarkers (demo->mono, sr, 8);
    CHECK (bm.size() == 8 && bm[0] == 0, "beat markers");
    auto sls = vs::slicesFromMarkers (bm, demo->size());
    CHECK (sls.size() == 8 && sls.back().end == demo->size(), "slices from markers");

    std::printf (fails ? "%d FAILURES\n" : "all engine tests passed\n", fails);
    return fails ? 1 : 0;
}
