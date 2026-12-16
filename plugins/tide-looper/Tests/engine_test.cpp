// JUCE-free tests for the Tide Looper engine, FX bank and rhythm guide.
#include "LooperEngine.h"
#include "Fx.h"
#include <cstdio>
#include <cstdlib>

using namespace tide;
static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static const double SR = 48000.0;

struct Rig
{
    LooperEngine e; EngineSettings s; Transport tp; float oL[kTracks], oR[kTracks];
    Rig() { e.prepare (SR, 12.0); tp.hostPlaying = true; tp.ppq = 0; tp.bpm = 120; tp.beatsPerBar = 4; s.bars = 1; s.quant = Quant::Bar; e.setSettings (s); }
    // run n samples feeding f(i)
    template <class F> void run (int n, F f, float* sumL = nullptr)
    {
        int done = 0;
        while (done < n)
        {
            const int b = std::min (256, n - done);
            Transport t = tp; t.ppq = tp.ppq + (double) done * tp.bpm / (60.0 * SR);
            e.beginBlock (t);
            for (int i = 0; i < b; ++i) { const float x = f (done + i); e.tick (x, x, x, x, oL, oR); if (sumL) sumL[done + i] = oL[0]; }
            e.endBlock(); done += b;
        }
        tp.ppq += (double) n * tp.bpm / (60.0 * SR);
    }
};

static float ramp (int i) { return std::sin (2.f * kPi * 220.f * (float) i / (float) SR) * 0.5f; }

int main()
{
    const int bar = (int) (4 * 0.5 * SR); // 1 bar @120 = 2 s
    {   // record one bar, quantised to the bar line, then it must replay the same material
        Rig r;
        r.e.command (0, Cmd::RecDub);
        CHECK (r.e.pending (0) == Pending::Rec);
        r.s.afterRecOverdub = false; r.e.setSettings (r.s);
        // beat 0 is already a bar boundary -> starts immediately at sample 0
        std::vector<float> out ((size_t) (3 * bar));
        auto sig = [] (int i) { return ramp (i); };
        r.run (3 * bar, sig, out.data());
        CHECK (r.e.state (0) == TState::Playing);
        CHECK (r.e.loopLength (0) == bar);
        // second cycle should equal recorded input (modulo seam fade of 2 ms) and the fade
        int bad = 0;
        for (int i = 200; i < bar - 200; ++i)
            if (std::fabs (out[(size_t) (bar + i)] - ramp (i)) > 5e-3f) ++bad;
        CHECK (bad == 0);
        // third cycle identical to second (loop is stable)
        bad = 0;
        for (int i = 0; i < bar; ++i) if (std::fabs (out[(size_t) (bar + i)] - out[(size_t) (2 * bar + i)]) > 1e-4f) ++bad;
        CHECK (bad == 0);
    }
    {   // quantise waits for the next bar
        Rig r; r.s.afterRecOverdub = false; r.e.setSettings (r.s);
        r.run (bar / 4, [] (int) { return 0.f; });          // half a beat... into the bar
        r.e.command (0, Cmd::RecDub);
        CHECK (r.e.pending (0) == Pending::Rec);
        r.run (bar / 2, [] (int) { return 0.f; });
        CHECK (r.e.state (0) == TState::Empty);
        r.run (bar / 4 + 10, [] (int) { return 0.1f; });
        CHECK (r.e.state (0) == TState::Recording);
        r.e.command (0, Cmd::RecDub); // cancel check: pressing while recording ends it
        CHECK (r.e.state (0) == TState::Playing);
    }
    {   // overdub, undo, redo, clear
        Rig r; r.s.afterRecOverdub = false; r.e.setSettings (r.s);
        r.e.command (0, Cmd::RecDub);
        r.run (bar, [] (int) { return 0.25f; });
        CHECK (r.e.state (0) == TState::Playing);
        r.e.command (0, Cmd::RecDub);                       // arm overdub (next bar)
        CHECK (r.e.pending (0) == Pending::Dub);
        float s[3 * 96000]; // 1 bar = 96000 samples
        r.run (bar * 3, [] (int) { return 0.25f; }, s);
        CHECK (r.e.state (0) == TState::Overdubbing);
        // after one full overdub cycle the loop contains 0.5
        CHECK (std::fabs (s[bar * 2 - 100] - 0.5f) < 1e-3f);
        r.e.command (0, Cmd::RecDub);                       // back to play
        CHECK (r.e.state (0) == TState::Playing);
        r.e.undo();
        r.run (bar, [] (int) { return 0.f; }, s);
        CHECK (std::fabs (s[bar / 2] - 0.25f) < 1e-3f);
        r.e.redo();
        r.run (bar, [] (int) { return 0.f; }, s);
        CHECK (s[bar / 2] > 0.7f); // three overdub passes were stacked
        r.e.command (0, Cmd::Clear);
        CHECK (r.e.state (0) == TState::Empty);
        r.run (1024, [] (int) { return 0.f; }, s);
        CHECK (std::fabs (s[500]) < 1e-9f);
    }
    {   // undo of the first recording empties the track
        Rig r; r.s.afterRecOverdub = false; r.e.setSettings (r.s);
        r.e.command (1, Cmd::RecDub);
        r.run (bar + 10, [] (int) { return 0.3f; });
        CHECK (r.e.state (1) == TState::Playing);
        r.e.undo();
        CHECK (r.e.state (1) == TState::Empty);
        r.e.redo();
        CHECK (r.e.state (1) == TState::Playing);
    }
    {   // half speed plays the loop over two cycles; reverse flips direction
        Rig r; r.s.afterRecOverdub = false; r.e.setSettings (r.s);
        r.e.command (0, Cmd::RecDub);
        std::vector<float> o ((size_t) (3 * bar));
        r.run (bar, [bar] (int i) { return (float) i / (float) bar; });
        r.s.reverse[0] = true; r.e.setSettings (r.s);
        r.run (3 * bar, [] (int) { return 0.f; }, o.data());
        // reverse: starts near 1.0 and falls
        CHECK (o[(size_t) (bar / 100)] > 0.9f);
        CHECK (o[(size_t) (bar / 2)] < 0.55f && o[(size_t) (bar / 2)] > 0.45f);
        r.s.reverse[0] = false; r.s.speedIndex[0] = 0; r.e.setSettings (r.s);
        std::vector<float> h ((size_t) (2 * bar));
        r.run (2 * bar, [] (int) { return 0.f; }, h.data());
        // half speed: the ramp advances at half the rate (slope 0.5/bar per sample), away from the wrap point
        auto slope = [&] (int at) { return (h[(size_t) (at + 1000)] - h[(size_t) at]) / 1000.f; };
        const float want = 0.5f / (float) bar;
        CHECK (std::fabs (slope (bar / 2) - want) < 0.1f * want || std::fabs (slope (3 * bar / 2) - want) < 0.1f * want);
    }
    {   // single mode stops other tracks when another starts
        Rig r; r.s.afterRecOverdub = false; r.s.singleMode = true; r.e.setSettings (r.s);
        r.e.command (0, Cmd::RecDub); r.run (bar + 1, [] (int) { return 0.1f; });
        r.e.command (1, Cmd::RecDub); r.run (bar * 2, [] (int) { return 0.1f; });
        CHECK (r.e.state (1) == TState::Playing);
        CHECK (r.e.state (0) == TState::Stopped);
    }
    {   // count-in delays the first recording by one bar
        Rig r; r.s.afterRecOverdub = false; r.s.countIn = true; r.e.setSettings (r.s);
        r.e.command (0, Cmd::RecDub);
        r.run (bar / 2, [] (int) { return 0.f; });
        CHECK (r.e.isCountingIn());
        r.run (bar, [] (int) { return 0.f; });
        CHECK (r.e.state (0) == TState::Recording);
    }
    {   // no quantisation: instant start; stop/clear, tempo change keeps loop locked to the beat clock
        Rig r; r.s.afterRecOverdub = false; r.s.quant = Quant::Off; r.e.setSettings (r.s);
        r.run (777, [] (int) { return 0.f; });
        r.e.command (2, Cmd::RecDub);
        CHECK (r.e.state (2) == TState::Recording);
        r.e.command (2, Cmd::Stop);
        CHECK (r.e.state (2) == TState::Empty);
    }
    {   // host stopped: internal clock still runs
        Rig r; r.tp.hostPlaying = false; r.s.afterRecOverdub = false; r.e.setSettings (r.s);
        r.e.command (0, Cmd::RecDub);
        r.run (bar + 5, [] (int) { return 0.2f; });
        CHECK (r.e.state (0) == TState::Playing);
    }
    {   // FX bank: finite, bounded output for every type at extremes
        FxUnit fx; fx.prepare (SR);
        for (int t = 0; t < FxCount; ++t)
            for (float a : { 0.f, 0.5f, 1.f })
                for (float rt : { 0.f, 0.5f, 1.f })
                {
                    fx.set (t, a, rt, 120.0);
                    float peak = 0.f;
                    for (int i = 0; i < 48000; ++i)
                    {
                        float l = ramp (i), rr = ramp (i + 7);
                        fx.process (l, rr, (double) i * 120.0 / (60.0 * SR));
                        if (! std::isfinite (l) || ! std::isfinite (rr)) { CHECK (false); break; }
                        peak = std::max (peak, std::max (std::fabs (l), std::fabs (rr)));
                    }
                    CHECK (peak < 6.f);
                    if (t == FxOff) CHECK (peak > 0.4f);
                }
    }
    {   // input routing: right-only source records the right channel; resample records other tracks
        LooperEngine e; e.prepare (SR, 12.0); EngineSettings st; st.bars = 1; st.afterRecOverdub = false; st.source[0] = 2; e.setSettings (st);
        Transport tp; tp.hostPlaying = true; tp.bpm = 120; float oL[kTracks], oR[kTracks];
        e.command (0, Cmd::RecDub);
        double ppq = 0; float last = 0;
        for (int b = 0; b < 2 * bar / 100; ++b)
        {
            Transport t = tp; t.ppq = ppq; e.beginBlock (t);
            for (int i = 0; i < 100; ++i) { e.tick (0.8f, 0.2f, 0.8f, 0.2f, oL, oR); if (b * 100 + i == bar + bar / 2) last = oL[0]; }
            e.endBlock(); ppq += 100 * 2.0 / SR;
        }
        CHECK (std::fabs (last - 0.2f) < 1e-3f);
        st.source[1] = 4; st.afterRecOverdub = false; e.setSettings (st);
        e.command (1, Cmd::RecDub);
        float l1 = 0;
        for (int b = 0; b < 3 * bar / 100; ++b)
        {
            Transport t = tp; t.ppq = ppq; e.beginBlock (t);
            for (int i = 0; i < 100; ++i) { e.tick (0.f, 0.f, 0.f, 0.f, oL, oR); if (b * 100 + i == 2 * bar + bar / 2) l1 = oL[1]; }
            e.endBlock(); ppq += 100 * 2.0 / SR;
        }
        CHECK (e.state (1) == TState::Playing);
        CHECK (std::fabs (l1 - 0.2f) < 1e-3f);
    }
    {   // session state: a finished loop survives snapshot -> import (also across a sample-rate change)
        Rig r; r.s.afterRecOverdub = false; r.e.setSettings (r.s);
        r.e.command (0, Cmd::RecDub);
        r.run (bar + 10, [] (int i) { return ramp (i); });
        CHECK (r.e.state (0) == TState::Playing);
        LoopData d;
        CHECK (r.e.snapshotLoop (0, d));
        CHECK ((int) d.l.size() == bar && d.playing && d.loopBeats == 4.0);
        LoopData none; CHECK (! r.e.snapshotLoop (1, none));

        LooperEngine e2; e2.prepare (44100.0, 12.0);
        CHECK (e2.importLoop (0, d));
        CHECK (e2.state (0) == TState::Stopped);
        CHECK (std::abs (e2.loopLength (0) - (int) (bar * 44100.0 / SR)) <= 1);
        EngineSettings st; st.bars = 1; e2.setSettings (st);
        Transport tp; tp.hostPlaying = false; tp.bpm = 120; float oL[kTracks], oR[kTracks];
        e2.beginBlock (tp); for (int i = 0; i < 64; ++i) e2.tick (0, 0, 0, 0, oL, oR); e2.endBlock();
        CHECK (e2.state (0) == TState::Stopped);          // host stopped: waits
        tp.hostPlaying = true; tp.ppq = 0.0;
        float peak = 0.f;
        e2.beginBlock (tp); for (int i = 0; i < 4410; ++i) { e2.tick (0, 0, 0, 0, oL, oR); peak = std::max (peak, std::fabs (oL[0])); } e2.endBlock();
        CHECK (e2.state (0) == TState::Playing);          // resumes with the host transport
        CHECK (peak > 0.3f);
    }
    {   // changing the FX type fades instead of jumping
        FxUnit fx; fx.prepare (SR);
        fx.set (FxDistortion, 1.f, 1.f, 120.0);
        float l = 0.5f, rr = 0.5f, prev = 0.f, jump = 0.f;
        for (int i = 0; i < 4800; ++i) { l = rr = 0.5f; fx.process (l, rr, 0.0); prev = l; }
        fx.set (FxOff, 1.f, 1.f, 120.0);
        for (int i = 0; i < 4800; ++i) { l = rr = 0.5f; fx.process (l, rr, 0.0); jump = std::max (jump, std::fabs (l - prev)); prev = l; }
        CHECK (jump < 0.01f);
        CHECK (std::fabs (l - 0.5f) < 1e-6f);
    }
    {   // rhythm guide makes sound on the beat
        RhythmGuide g; g.prepare (SR); float peak = 0.f;
        for (int p = 0; p < RhythmGuide::numPatterns(); ++p)
        {
            peak = 0.f;
            for (int i = 0; i < 96000; ++i) peak = std::max (peak, std::fabs (g.process ((double) i * 2.0 / SR, p, 4.0, true)));
            CHECK (peak > 0.05f && peak < 3.f);
        }
        float silent = 0.f;
        for (int i = 0; i < 4800; ++i) silent = std::max (silent, std::fabs (g.process (1000.0 + (double) i * 2.0 / SR, 2, 4.0, false)));
    }
    std::printf (failures ? "%d FAILED\n" : "all engine tests passed\n", failures);
    return failures ? 1 : 0;
}
