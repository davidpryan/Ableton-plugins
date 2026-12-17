// Standalone engine test: g++ -std=c++17 -I../Source engine_test.cpp -o engine_test && ./engine_test
#include "TuningEngine.h"
#include <cstdio>
using namespace tuninglab;

static int fails = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
static bool near (double a, double b, double e = 1e-6) { return std::abs (a - b) <= e; }

struct Rec { int s; Ev e; int ch, d1, d2; };

int main()
{
    auto& P = getScalePresets();
    for (auto& s : P)
    {
        CHECK (! s.degrees.empty() && s.degrees[0] == 0.0 && s.period > 0);
        for (size_t i = 1; i < s.degrees.size(); ++i) CHECK (s.degrees[i] > s.degrees[i - 1]);
        CHECK (s.degrees.back() < s.period);
    }
    // 12-TET is the identity
    MapParams m;
    for (int n = 0; n < 128; ++n) CHECK (near (mapNote (P[0], n, m), n));
    // Tonic key is untouched; reference and fine offsets in cents
    m.refCents = 100; CHECK (near (mapNote (P[0], 60, m), 61.0)); m.refCents = 0;
    m.fineCents = -25; CHECK (near (mapNote (P[0], 69, m), 68.75)); m.fineCents = 0;
    // 24-EDO linear: 24 keys per octave, each 50 cents
    const Scale* e24 = nullptr; for (auto& s : P) if (s.name.rfind ("24-EDO", 0) == 0) e24 = &s;
    CHECK (e24 && e24->size() == 24);
    CHECK (near (mapNote (*e24, 61, m), 60.5)); CHECK (near (mapNote (*e24, 84, m), 72.0)); CHECK (near (mapNote (*e24, 59, m), 59.5));
    // Maqam Rast on C, Snap: E (+400) -> 350, B (+1100) -> 1050, G stays
    const Scale* rast = nullptr; for (auto& s : P) if (s.name == "Maqam Rast") rast = &s;
    CHECK (rast);
    CHECK (near (mapNote (*rast, 64, m), 63.5)); CHECK (near (mapNote (*rast, 71, m), 70.5)); CHECK (near (mapNote (*rast, 67, m), 67.0));
    CHECK (near (mapNote (*rast, 76, m), 75.5));   // next octave
    // Linear mapping of a 7-note scale: key 7 above the tonic is an octave up
    m.mapping = MapLinear; CHECK (near (mapNote (*rast, 67, m), 60 + 12 + 0.0)); m.mapping = MapAuto;
    // Tonic transposition: tonic D anchors at 62
    m.tonic = 2; CHECK (near (mapNote (*rast, 62 + 4, m), 62 + 3.5)); m.tonic = 0;
    // Bohlen-Pierce: 13 steps span a 3:1 tritave
    const Scale* bp = nullptr; for (auto& s : P) if (s.name.rfind ("Bohlen", 0) == 0) bp = &s;
    CHECK (bp && near (mapNote (*bp, 60 + 13, m), 60 + ratioToCents (3.0) / 100.0));

    // Scala parser
    Scale sc;
    CHECK (parseScala ("! test.scl\n!\nJust major\n 7\n!\n 9/8\n 5/4\n 4/3\n 3/2\n 5/3\n 15/8\n 2/1\n", sc));
    CHECK (sc.name == "Just major" && sc.size() == 7 && near (sc.period, 1200.0) && near (sc.degrees[2], ratioToCents (1.25)));
    CHECK (parseScala ("19 equal\r\n19\r\n 63.157 cents\r\n 126.3\r\n", sc) == false);   // count mismatch
    CHECK (parseScala ("Quarter\n2\n 350.0\n 1200.0\n", sc) && sc.size() == 2 && near (sc.degrees[1], 350.0));
    CHECK (parseScala ("Int ratio\n1\n 2\n", sc) && sc.size() == 1 && near (sc.period, 1200.0));
    CHECK (! parseScala ("bad\n1\n abc\n", sc));
    CHECK (! parseScala ("", sc));
    CHECK (! parseScala ("neg\n2\n -5.0\n 1200.0\n", sc));

    // MPE retuner
    Retuner r; std::vector<Rec> out;
    auto emit = [&] (int s, Ev e, int ch, int a, int b) { out.push_back ({ s, e, ch, a, b }); };
    m = MapParams();
    r.noteOn (5, 1, 64, 100, *rast, m, emit);   // E -> 63.5 : base 64 (round half up) bend -0.5
    CHECK (out.size() == 2 && out[0].e == Ev::Bend && out[1].e == Ev::NoteOn && out[0].ch == 2 && out[1].ch == 2 && out[0].s == 5);
    CHECK (out[1].d1 == 64 && out[1].d2 == 100);
    CHECK (std::abs (out[0].d1 - (8192 + (int) std::lround (-0.5 / 48 * 8192))) <= 1);
    out.clear();
    r.noteOn (0, 1, 60, 90, P[0], m, emit);
    CHECK (out[1].ch == 3 && out[0].d1 == 8192);
    out.clear();
    r.noteOff (9, 1, 64, 0, emit); CHECK (out.size() == 1 && out[0].e == Ev::NoteOff && out[0].ch == 2 && out[0].d1 == 64);
    out.clear();
    r.setWheel (3, 2.0, emit); CHECK (out.size() == 1 && out[0].ch == 3 && out[0].d1 > 8192); r.setWheel (3, 0.0, emit);
    out.clear(); r.allNotesOff (0, emit); CHECK (out.size() == 1);
    // Voice stealing: 16 notes on 15 channels steals the oldest, all outputs use channels 2..16
    r.reset(); out.clear();
    for (int i = 0; i < 16; ++i) r.noteOn (0, 1, 40 + i, 80, P[0], m, emit);
    int offs = 0; for (auto& e : out) { CHECK (e.ch >= 2 && e.ch <= 16); if (e.e == Ev::NoteOff) { ++offs; CHECK (e.d1 == 40); } }
    CHECK (offs == 1);
    // Re-triggering the same key doesn't leak voices
    r.reset(); out.clear(); r.noteOn (0, 1, 60, 80, P[0], m, emit); r.noteOn (1, 1, 60, 80, P[0], m, emit);
    int active = 0; for (auto& v : r.voices()) active += v.active; CHECK (active == 1);
    // Config message block
    out.clear(); r.sendConfig (0, emit); CHECK (out.size() == 17 * 6 && out[2].d2 == 15);

    // Preview synth: 440 Hz at note 69, stays finite
    PreviewSynth ps; ps.prepare (48000); ps.noteOn (69, 69.0, 1.f);
    std::vector<float> L (48000), R (48000);
    ps.render (L.data(), R.data(), 48000, 1.f);
    int zc = 0; bool fin = true; for (int i = 1; i < 48000; ++i) { if (L[(size_t) i - 1] <= 0 && L[(size_t) i] > 0) ++zc; fin = fin && std::isfinite (L[(size_t) i]); }
    CHECK (fin && zc >= 438 && zc <= 442);

    std::printf (fails ? "%d FAILURES\n" : "all tests passed\n", fails);
    return fails ? 1 : 0;
}
