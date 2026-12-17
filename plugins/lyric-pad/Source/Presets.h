#pragma once
#include "Lyric.h"
#include <vector>

namespace lp
{
// A tune is written as note tokens "<name><octave>/<beats>" in order, e.g. "C4/1 E4/0.5 r/2" (r = rest). Names: C C# Db D ... B.
inline std::vector<Note> parseTune (const std::string& s)
{
    std::vector<Note> v;
    double t = 0;
    size_t pos = 0;
    while (pos < s.size())
    {
        while (pos < s.size() && s[pos] == ' ') ++pos;
        size_t e = s.find (' ', pos); if (e == std::string::npos) e = s.size();
        const std::string tok = s.substr (pos, e - pos);
        pos = e;
        const auto slash = tok.find ('/');
        if (tok.empty() || slash == std::string::npos) continue;
        const double len = std::atof (tok.c_str() + slash + 1);
        if (len <= 0) continue;
        if (tok[0] == 'r') { t += len; continue; }
        static const int base[] = { 9, 11, 0, 2, 4, 5, 7 };          // A B C D E F G
        const char c = tok[0];
        if (c < 'A' || c > 'G') continue;
        int pc = base[c - 'A'], k = 1;
        if (k < (int) slash && tok[(size_t) k] == '#') { ++pc; ++k; }
        else if (k < (int) slash && tok[(size_t) k] == 'b') { --pc; ++k; }
        const int oct = std::atoi (tok.substr ((size_t) k, slash - (size_t) k).c_str());
        const int midi = 12 * (oct + 1) + pc;
        if (midi >= 0 && midi < 128) v.push_back ({ midi, t, len, 100 });
        t += len;
    }
    return v;
}

// bpb beats per bar, gap = rest (beats) that splits phrases, rhyme 0 perfect / 1 + near / 2 everything.
struct Preset { const char* name; const char* category; int bpb; float gap; int rhyme; const char* lyrics; const char* tune; };

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init: Empty Pad", "Start", 4, 1.5f, 1, "", "" },

        { "Demo: Twinkle Fit", "Demo", 4, 1.5f, 1,
          "Twinkle twinkle little star\nHow I wonder what you are",
          "C4/1 C4/1 G4/1 G4/1 A4/1 A4/1 G4/2 r/2 F4/1 F4/1 E4/1 E4/1 D4/1 D4/1 C4/2" },

        { "Demo: Fix the Stress", "Demo", 4, 2.0f, 1,
          "# These lines put the stress on the wrong beats. Rewrite them (try starting with a stressed word) until the chips go green.\n"
          "I walk beside the water's edge\nAnd count the stars along the ledge\nA distant bell begins to ring\nAnd all the sleeping rivers sing",
          "E4/1 G4/1 A4/1 G4/1 E4/1 D4/1 C4/1 D4/1 r/4 E4/1 G4/1 A4/1 G4/1 E4/1 D4/1 C4/1 D4/1 r/4 "
          "G4/1 A4/1 B4/1 A4/1 G4/1 E4/1 D4/1 E4/1 r/4 G4/1 A4/1 B4/1 A4/1 G4/1 E4/1 D4/1 C4/1" },

        { "Pop 4/4: Verse Couplets", "Pop", 4, 2.0f, 1,
          "[Verse]\nSilver rivers, golden morning\nEvery window, every warning\nStars are falling on the water\nCarry me across, my daughter",
          "E4/1 G4/1 A4/1 G4/1 E4/1 D4/1 C4/1 D4/1 r/4 E4/1 G4/1 A4/1 G4/1 E4/1 D4/1 C4/1 D4/1 r/4 "
          "G4/1 A4/1 B4/1 A4/1 G4/1 E4/1 D4/1 E4/1 r/4 G4/1 A4/1 B4/1 A4/1 G4/1 E4/1 D4/1 C4/1" },

        { "Pop 4/4: Chorus Hook", "Pop", 4, 2.0f, 1,
          "[Chorus]\nHold me close until the morning\nLight the sky and give no warning\nEvery heartbeat sings of thunder\nFalling stars and summer wonder",
          "G4/1 A4/1 C5/1 A4/1 G4/1 E4/1 D4/1 E4/1 r/4 G4/1 A4/1 C5/1 A4/1 G4/1 E4/1 D4/1 E4/1 r/4 "
          "A4/1 B4/1 D5/1 B4/1 A4/1 G4/1 E4/1 G4/1 r/4 A4/1 B4/1 D5/1 B4/1 A4/1 G4/1 E4/1 C4/1" },

        { "Waltz 3/4: Lantern Ballad", "Folk", 3, 1.5f, 1,
          "[Verse]\nSlowly the lantern is burning\nSoftly the evening is turning\nCarry the memory over\nOver the hills and the clover",
          "E4/1 G4/1 G4/1 A4/1 G4/1 E4/1 D4/1 E4/2 r/3 E4/1 G4/1 G4/1 A4/1 G4/1 E4/1 D4/1 E4/2 r/3 "
          "D4/1 F4/1 F4/1 G4/1 F4/1 D4/1 C4/1 D4/2 r/3 D4/1 F4/1 F4/1 G4/1 A4/1 B4/1 C5/1 C5/2" },

        { "Folk: Pickup and Iambs", "Folk", 4, 2.0f, 1,
          "I walk beside the water's edge\nAnd count the stars along the ledge\nA distant bell begins to ring\nAnd all the sleeping rivers sing",
          "r/3 G3/1 C4/1 E4/1 G4/1 E4/1 C4/1 D4/1 E4/2 r/3 G3/1 C4/1 E4/1 G4/1 E4/1 C4/1 D4/1 E4/2 r/3 "
          "A3/1 D4/1 F4/1 A4/1 F4/1 D4/1 E4/1 F4/2 r/3 A3/1 D4/1 F4/1 A4/1 F4/1 D4/1 E4/1 D4/2" },

        { "Hip-Hop: 16-Bar Bounce", "Hip-Hop", 4, 1.0f, 2,
          "Early in the morning, I am up before the sun\nPockets full of dreaming, got a long way to run\nEvery little step is gonna count when I am done\nNobody can stop me, I have only just begun",
          "A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 C4/0.5 A3/0.5 G3/0.5 A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 E4/1 r/2 "
          "A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 C4/0.5 A3/0.5 G3/0.5 A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 E4/1 r/2 "
          "A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 C4/0.5 A3/0.5 G3/0.5 A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 E4/1 r/2 "
          "A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 C4/0.5 A3/0.5 G3/0.5 A3/0.5 A3/0.5 C4/0.5 A3/0.5 D4/0.5 E4/1" },

        { "R&B: Off-Beat Hook", "R&B", 4, 1.5f, 1,
          "Tell me what you want tonight\nI will give you all I got\nDon't you ever let me go\nBaby, keep me in the glow",
          "r/0.5 E4/0.5 G4/0.5 A4/1 G4/0.5 E4/1 D4/0.5 E4/1.5 r/2 "
          "r/0.5 E4/0.5 G4/0.5 A4/1 G4/0.5 E4/1 D4/0.5 E4/1.5 r/2 "
          "r/0.5 G4/0.5 A4/0.5 B4/1 A4/0.5 G4/1 E4/0.5 D4/1.5 r/2 "
          "r/0.5 G4/0.5 A4/0.5 B4/1 A4/0.5 G4/1 E4/0.5 E4/1.5" },
    };
    return p;
}
}
