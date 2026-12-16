#pragma once
#include <string>
#include <utility>
#include <vector>

namespace tide
{
struct Preset
{
    std::string name;
    std::vector<std::pair<std::string, float>> values; // parameter id -> real value (choices: index). Everything else resets to default.
};

inline std::string tid (int track, const char* what) { return "t" + std::to_string (track) + "_" + what; }

// choice indices
enum { kBars1 = 0, kBars2, kBars4, kBars8 };
enum { kQOff = 0, kQBeat, kQBar, kQLoop };
enum { kGuideOff = 0, kGuideCountIn, kGuideAlways };
enum { kHalf = 0, kNormal, kDouble };
// fx indices follow FxType in Fx.h: 0 Off 1 LP 2 HP 3 LoFi 4 Delay 5 Phaser 6 Tremolo 7 Vowel 8 Reverb 9 Roll

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> presets = []
    {
        std::vector<Preset> p;
        auto trk = [] (Preset& pr, int t, int fx, float amt, float rate, int speed = kNormal, float pan = 0.f, bool rev = false, float levelDb = 0.f)
        {
            pr.values.push_back ({ tid (t, "fx"), (float) fx });
            pr.values.push_back ({ tid (t, "fxamt"), amt });
            pr.values.push_back ({ tid (t, "fxrate"), rate });
            pr.values.push_back ({ tid (t, "speed"), (float) speed });
            pr.values.push_back ({ tid (t, "pan"), pan });
            pr.values.push_back ({ tid (t, "rev"), rev ? 1.f : 0.f });
            pr.values.push_back ({ tid (t, "level"), levelDb });
        };
        auto g = [] (Preset& pr, const char* id, float v) { pr.values.push_back ({ id, v }); };

        p.push_back ({ "Init", {} });

        { Preset s { "Sketchpad - 2 Bars", {} }; g (s, "bars", kBars2); g (s, "guide", kGuideCountIn); g (s, "countin", 1); p.push_back (s); }

        { Preset s { "Four Bar Builder", {} }; g (s, "bars", kBars4); g (s, "guide", kGuideCountIn); g (s, "countin", 1); g (s, "afterrec", 0);
          trk (s, 1, 0, 0.5f, 0.5f, kNormal, -0.2f); trk (s, 2, 0, 0.5f, 0.5f, kNormal, 0.2f); trk (s, 3, 8, 0.25f, 0.4f, kNormal, -0.5f); trk (s, 4, 0, 0.5f, 0.5f, kNormal, 0.5f); trk (s, 5, 0, 0.5f, 0.5f); p.push_back (s); }

        { Preset s { "Beatbox Station", {} }; g (s, "bars", kBars1); g (s, "quant", kQBeat); g (s, "guide", kGuideAlways); g (s, "gpattern", 3); g (s, "gvol", 0.6f);
          g (s, "infx", 2); g (s, "infxamt", 0.12f); g (s, "monitor", 1); trk (s, 1, 0, 0.5f, 0.5f); trk (s, 2, 6, 0.4f, 0.5f, kNormal, 0.3f); p.push_back (s); }

        { Preset s { "Vocal Stack", {} }; g (s, "bars", kBars4); g (s, "guide", kGuideCountIn); g (s, "countin", 1);
          g (s, "infx", 8); g (s, "infxamt", 0.22f); g (s, "infxrate", 0.4f); g (s, "feedback", 0.9f);
          trk (s, 1, 0, 0.5f, 0.5f, kNormal, -0.4f); trk (s, 2, 0, 0.5f, 0.5f, kNormal, 0.4f, false, -2.f); trk (s, 3, 7, 0.55f, 0.3f, kNormal, -0.7f, false, -4.f);
          trk (s, 4, 7, 0.55f, 0.7f, kNormal, 0.7f, false, -4.f); trk (s, 5, 8, 0.6f, 0.85f, kNormal, 0.f, false, -6.f); p.push_back (s); }

        { Preset s { "Dream Layers", {} }; g (s, "bars", kBars4); g (s, "afterrec", 1); g (s, "quant", kQBar);
          trk (s, 1, 8, 0.7f, 0.9f, kNormal, -0.3f); trk (s, 2, 4, 0.45f, 0.35f, kHalf, 0.3f, false, -3.f); trk (s, 3, 5, 0.5f, 0.2f, kNormal, -0.6f, false, -5.f);
          trk (s, 4, 8, 0.5f, 0.7f, kHalf, 0.6f, true, -5.f); trk (s, 5, 1, 0.45f, 0.3f, kNormal, 0.f, false, -6.f); p.push_back (s); }

        { Preset s { "Half-Time Drift", {} }; g (s, "bars", kBars2);
          trk (s, 1, 0, 0.5f, 0.5f, kHalf, -0.2f); trk (s, 2, 1, 0.4f, 0.3f, kNormal, 0.2f); trk (s, 3, 4, 0.4f, 0.55f, kNormal, 0.5f, true, -3.f); trk (s, 4, 0, 0.5f, 0.5f, kHalf, -0.5f); p.push_back (s); }

        { Preset s { "Tape Memory", {} }; g (s, "bars", kBars2); g (s, "feedback", 0.82f); g (s, "infx", 3); g (s, "infxamt", 0.25f); g (s, "infxrate", 0.15f);
          for (int t = 1; t <= 5; ++t) trk (s, t, 1, 0.3f + 0.05f * (float) t, 0.2f, kNormal, 0.f, false, -1.f); p.push_back (s); }

        { Preset s { "Trap Roll Loops", {} }; g (s, "bars", kBars2); g (s, "guide", kGuideAlways); g (s, "gpattern", 4); g (s, "gvol", 0.55f);
          g (s, "infx", 9); g (s, "infxamt", 0.8f); g (s, "infxrate", 0.65f); trk (s, 1, 0, 0.5f, 0.5f); trk (s, 2, 2, 0.35f, 0.3f, kDouble, 0.4f, false, -4.f); trk (s, 3, 6, 0.6f, 0.6f, kNormal, -0.4f); p.push_back (s); }

        { Preset s { "Dub Echoes", {} }; g (s, "bars", kBars2); g (s, "guide", kGuideAlways); g (s, "gpattern", 6); g (s, "gvol", 0.5f);
          for (int t = 1; t <= 4; ++t) trk (s, t, 4, 0.5f, 0.3f + 0.15f * (float) t, kNormal, t % 2 ? -0.5f : 0.5f, false, -1.f); p.push_back (s); }

        { Preset s { "Underwater Loops", {} }; g (s, "bars", kBars4);
          trk (s, 1, 1, 0.75f, 0.35f, kNormal, -0.3f); trk (s, 2, 5, 0.65f, 0.15f, kHalf, 0.3f); trk (s, 3, 8, 0.7f, 0.9f, kNormal, 0.f, false, -3.f); trk (s, 4, 1, 0.6f, 0.2f, kNormal, 0.6f, true, -4.f); p.push_back (s); }

        { Preset s { "Fading Memories (70% feedback)", {} }; g (s, "bars", kBars2); g (s, "feedback", 0.7f); g (s, "afterrec", 0);
          trk (s, 1, 8, 0.4f, 0.6f); p.push_back (s); }

        { Preset s { "Reverse Pad Bed", {} }; g (s, "bars", kBars4); g (s, "afterrec", 1);
          trk (s, 1, 8, 0.8f, 0.95f, kNormal, -0.3f, true, -2.f); trk (s, 2, 8, 0.8f, 0.95f, kHalf, 0.3f, true, -2.f); trk (s, 3, 5, 0.4f, 0.1f, kNormal, 0.f, false, -6.f); p.push_back (s); }

        { Preset s { "Single Track Jam", {} }; g (s, "mode", 1); g (s, "bars", kBars2); g (s, "quant", kQBar); g (s, "guide", kGuideAlways); g (s, "gpattern", 5); g (s, "gvol", 0.5f);
          for (int t = 1; t <= 5; ++t) trk (s, t, 0, 0.5f, 0.5f); p.push_back (s); }

        { Preset s { "Glitch Gate", {} }; g (s, "bars", kBars1); g (s, "quant", kQBeat);
          trk (s, 1, 6, 1.f, 0.55f); trk (s, 2, 9, 0.9f, 0.8f, kNormal, 0.4f); trk (s, 3, 3, 0.6f, 0.6f, kDouble, -0.4f, false, -4.f); trk (s, 4, 6, 0.8f, 0.8f, kNormal, 0.6f, true); p.push_back (s); }

        { Preset s { "Wide Choir", {} }; g (s, "bars", kBars4); g (s, "infx", 8); g (s, "infxamt", 0.3f); g (s, "infxrate", 0.5f);
          trk (s, 1, 7, 0.5f, 0.1f, kNormal, -0.9f, false, -2.f); trk (s, 2, 7, 0.5f, 0.35f, kNormal, 0.9f, false, -2.f); trk (s, 3, 7, 0.5f, 0.6f, kNormal, -0.5f, false, -3.f);
          trk (s, 4, 7, 0.5f, 0.85f, kNormal, 0.5f, false, -3.f); trk (s, 5, 8, 0.45f, 0.9f, kNormal, 0.f, false, -5.f); p.push_back (s); }

        { Preset s { "Lo-Fi Crush Loops", {} }; g (s, "bars", kBars2);
          trk (s, 1, 3, 0.45f, 0.35f); trk (s, 2, 3, 0.7f, 0.5f, kNormal, 0.3f, false, -3.f); trk (s, 3, 1, 0.5f, 0.2f, kNormal, -0.3f); p.push_back (s); }

        { Preset s { "Live Guitar", {} }; g (s, "bars", kBars4); g (s, "guide", kGuideAlways); g (s, "gpattern", 1); g (s, "gvol", 0.45f); g (s, "quant", kQBar);
          trk (s, 1, 4, 0.3f, 0.5f); trk (s, 2, 5, 0.3f, 0.2f, kNormal, 0.3f); trk (s, 3, 8, 0.4f, 0.8f, kNormal, -0.3f); p.push_back (s); }

        { Preset s { "Octave Choir", {} }; g (s, "bars", kBars4); g (s, "infx", 8); g (s, "infxamt", 0.25f);
          trk (s, 1, 16, 0.6f, 0.0f, kNormal, -0.6f, false, -3.f); trk (s, 2, 16, 0.6f, 1.0f, kNormal, 0.6f, false, -3.f); trk (s, 3, 12, 0.5f, 0.4f, kNormal, 0.f, false, -4.f); p.push_back (s); }

        { Preset s { "Resample Machine", {} }; g (s, "bars", kBars2); g (s, "afterrec", 1);
          trk (s, 1, 15, 0.6f, 0.3f); trk (s, 2, 12, 0.5f, 0.4f, kNormal, 0.4f); trk (s, 5, 11, 0.5f, 0.5f, kNormal, 0.f, false, -2.f); s.values.push_back ({ "t5_src", 4.f }); p.push_back (s); }

        { Preset s { "Pure Loops (input muted)", {} }; g (s, "monitor", 0); g (s, "bars", kBars2); p.push_back (s); }
        return p;
    }();
    return presets;
}
} // namespace tide
