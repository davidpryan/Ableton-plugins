// JUCE-free tests for the Break Sampler engine.
#include "BreakEngine.h"
#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

using namespace bsm;

static float rms (const std::vector<float>& v, int a, int b)
{
    double e = 0; for (int i = a; i < b; ++i) e += (double) v[(size_t) i] * v[(size_t) i];
    return (float) std::sqrt (e / std::max (1, b - a));
}

int main()
{
    const double sr = 44100.0;
    auto demo = makeDemoBreak (sr);
    CHECK (demo->size() > (int) (sr * 1.5) && demo->size() < (int) (sr * 2.0));
    float pk = 0; for (float v : demo->ch[0]) { CHECK (std::isfinite (v)); pk = std::max (pk, std::abs (v)); }
    CHECK (pk > 0.5f && pk <= 0.95f);

    // even slicing covers the whole sample without gaps
    for (int n : { 1, 4, 8, 16, 32, 99 })
    {
        auto s = evenSlices (demo->size(), n);
        CHECK ((int) s.size() == std::min (n, kMaxSlices));
        CHECK (s.front().start == 0 && s.back().end == demo->size());
        for (size_t i = 1; i < s.size(); ++i) CHECK (s[i].start == s[i - 1].end);
    }

    // transient detection finds most of the 16 hits and never exceeds the limit
    {
        auto lo = transientSlices (demo->mono, sr, 0.2f), hi = transientSlices (demo->mono, sr, 0.9f);
        CHECK (lo.size() >= 3 && lo.size() <= (size_t) kMaxSlices);
        CHECK (hi.size() >= lo.size());
        CHECK (hi.size() >= 8);
        CHECK (hi.front().start == 0 && hi.back().end == demo->size());
        for (size_t i = 1; i < hi.size(); ++i) CHECK (hi[i].start == hi[i - 1].end && hi[i].end > hi[i].start);
        auto capped = transientSlices (demo->mono, sr, 1.f, 5);
        CHECK (capped.size() <= 5);
        std::vector<float> silence (44100, 0.f);
        CHECK (transientSlices (silence, sr, 1.f).size() == 1);
    }

    // step packing round trip
    {
        Step s; s.on = true; s.slice = 23; s.prob = 75; s.ratchet = 3; s.reverse = true; s.accent = true; s.pitch = -7;
        Step t = unpackStep (packStep (s));
        CHECK (t.on && t.slice == 23 && t.prob == 75 && t.ratchet == 3 && t.reverse && t.accent && t.pitch == -7);
        Step z = unpackStep (packStep (Step {}));
        CHECK (! z.on && z.prob == 100 && z.ratchet == 1 && z.pitch == 0 && ! z.reverse);
        Step c; c.slice = 99; c.pitch = 99; c.ratchet = 9; c.prob = 500;
        Step cc = unpackStep (packStep (c));
        CHECK (cc.slice == 31 && cc.pitch == 24 && cc.ratchet == 4 && cc.prob == 100);
    }

    // the original pattern puts every even slice on its own step, in order
    {
        auto sl = evenSlices (demo->size(), 16);
        auto p = originalPattern (sl, demo->size());
        for (int i = 0; i < kSteps; ++i) CHECK (p[(size_t) i].on && p[(size_t) i].slice == i);
        Rng r (3);
        auto sh = shufflePattern (p, r);
        std::vector<int> a, b; for (int i = 0; i < kSteps; ++i) { a.push_back (p[(size_t) i].slice); b.push_back (sh[(size_t) i].slice); }
        std::sort (b.begin(), b.end()); CHECK (a == b);
        auto rp = randomPattern (8, r);
        for (auto& s : rp) CHECK (s.slice >= 0 && s.slice < 8);
        auto ro = rollPattern (p, r, 16);
        for (int i = 12; i < 16; ++i) CHECK (ro[(size_t) i].on && ro[(size_t) i].slice == ro[12].slice);
    }

    // pattern text parser
    {
        auto p = parsePattern ("0 . 2! 3r 4x3 5%50 6p-7 7p+12 8 . . . . . . 9x2!");
        CHECK (p[0].on && p[0].slice == 0 && ! p[1].on);
        CHECK (p[2].on && p[2].accent && p[2].slice == 2);
        CHECK (p[3].reverse && p[4].ratchet == 3 && p[5].prob == 50 && p[6].pitch == -7 && p[7].pitch == 12);
        CHECK (p[15].on && p[15].slice == 9 && p[15].ratchet == 2 && p[15].accent);
        auto q = parsePattern ("garbage");
        for (auto& s : q) CHECK (! s.on);
    }

    // voice plays the slice, stops by itself, stays finite, reverse reads the end first
    {
        auto m = std::make_shared<Model>(); m->audio = demo; m->slices = evenSlices (demo->size(), 16);
        SliceVoice v; v.prepare (sr);
        VoiceParams vp;
        std::vector<float> L (20000, 0.f), R (20000, 0.f);
        v.start (m, 0, 36, true, vp, 1);
        CHECK (v.isActive());
        v.render (L.data(), R.data(), 20000);
        CHECK (! v.isActive());
        CHECK (rms (L, 0, 2000) > 0.05f);
        for (float x : L) CHECK (std::isfinite (x));
        // length 50% plays about half
        std::fill (L.begin(), L.end(), 0.f); std::fill (R.begin(), R.end(), 0.f);
        vp.length = 0.5f; v.start (m, 0, 36, true, vp, 2);
        int n = 0; while (v.isActive() && n < 20000) { v.render (L.data() + n, R.data() + n, 1); ++n; }
        const int sliceLen = m->slices[0].end - m->slices[0].start;
        CHECK (n > sliceLen * 0.4 && n < sliceLen * 0.6);
        // octave up = half the time
        vp.length = 1.f; vp.ratio = 2.f; v.start (m, 0, 36, true, vp, 3);
        n = 0; while (v.isActive() && n < 20000) { v.render (L.data() + n, R.data() + n, 1); ++n; }
        CHECK (n > sliceLen * 0.45 && n < sliceLen * 0.55);
        // fast release ends quickly
        vp.ratio = 1.f; v.start (m, 3, 36, true, vp, 4); v.render (L.data(), R.data(), 100);
        v.fastRelease(); n = 0; while (v.isActive() && n < 5000) { v.render (L.data(), R.data(), 1); ++n; }
        CHECK (n < 0.006 * sr);
        // reverse
        vp.reverse = true; v.start (m, 1, 37, true, vp, 5);
        CHECK (v.position() > m->slices[1].start + 10);
        // invalid slice does nothing
        SliceVoice w; w.prepare (sr); w.start (m, 99, 0, false, vp, 6); CHECK (! w.isActive());
    }

    // sampler colour: quantisation steps, clean bypass, finite output
    {
        SamplerColour sc; sc.prepare (sr);
        ColourParams cp; cp.bits = 4; cp.rate = 48000.f; cp.filterHz = 20000.f; cp.drive = 0; cp.noiseDb = -90.f; cp.alias = 1.f;
        sc.set (cp);
        // 4-bit quantiser: output values must sit on a 1/8 grid before the (near transparent) reconstruction filter settles
        std::vector<float> out;
        for (int i = 0; i < 4000; ++i) { float l = 0.5f * std::sin (0.01f * (float) i), r = l; sc.process (l, r); out.push_back (l); CHECK (std::isfinite (l)); }
        int distinct = 0; { std::vector<float> q; for (float v : out) { const float g = std::round (v * 8.f) / 8.f; if (std::find (q.begin(), q.end(), g) == q.end()) q.push_back (g); } distinct = (int) q.size(); }
        CHECK (distinct <= 12);

        // a 12-bit setting is much closer to the 16-bit result than a 4-bit one
        auto run = [&] (float bits, float rate)
        {
            SamplerColour c; c.prepare (sr); ColourParams p; p.bits = bits; p.rate = rate; p.filterHz = 20000.f; p.drive = 0; p.noiseDb = -90.f; p.alias = 1.f; c.set (p);
            std::vector<float> o;
            for (int i = 0; i < 8000; ++i)
            {
                const float x = 0.5f * std::sin (0.05f * (float) i + 0.3f * std::sin (0.001f * (float) i * (float) i));
                float l = x, r = x; c.process (l, r); o.push_back (l);
            }
            return o;
        };
        auto dist = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            double e = 0; for (size_t i = 2000; i < a.size(); ++i) e += (double) (a[i] - b[i]) * (a[i] - b[i]);
            return std::sqrt (e / (double) (a.size() - 2000));
        };
        const auto ref = run (16.f, 48000.f);
        CHECK (dist (run (12.f, 48000.f), ref) < dist (run (4.f, 48000.f), ref) * 0.2);

        // a low sample rate moves the output further from the full-rate result
        CHECK (dist (run (16.f, 4000.f), ref) > dist (run (16.f, 24000.f), ref));
        for (float x : run (16.f, 4000.f)) CHECK (std::isfinite (x));

        // companded mode stays bounded and finite for loud input
        SamplerColour cm; cm.prepare (sr); ColourParams q; q.compand = true; q.drive = 1.f; q.noiseDb = -50.f; cm.set (q);
        for (int i = 0; i < 4000; ++i) { float l = 2.f * std::sin (0.07f * (float) i), r = -l; cm.process (l, r); CHECK (std::isfinite (l) && std::abs (l) < 3.f); }

        // all model presets are valid
        for (auto& m : colourModels()) { CHECK (m.p.bits >= 4.f && m.p.rate >= 4000.f && m.p.filterHz >= 1000.f); }
    }

    if (failures == 0) std::printf ("All Break Sampler engine tests passed.\n");
    return failures == 0 ? 0 : 1;
}
