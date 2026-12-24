#include "Presets.h"
#include <algorithm>
#include <sstream>
#include <string>

namespace {
// rates: 3 = 3/16, 5 = 1/8, 7 = 1/16, 8 = 1/16T, 9 = 1/32
const FactoryPreset kPresets[] = {
    { "Init", "Start", 0, 2, 7, 50, { 25, 30, 10, 20, 0, 15, 30 }, "0 . . 0 2 . 4 . 0 . . 6_ 0 . 2 ." },

    { "Cellar Door", "Bass", 9, 2, 7, 50, { 20, 25, 30, 15, 0, 20, 40 }, "0_! . 0_ . . 0_? 2_ . 0_ . . 4_ . 3_ 2_ ." },
    { "Rubber Boots", "Bass", 4, 3, 7, 56, { 30, 30, 25, 10, 10, 25, 35 }, "0_ ~ . 0 . 0_ . 2_ 3_ . 0_! . 6_ . 4_ ." },
    { "Coal Barge", "Bass", 2, 4, 5, 50, { 15, 25, 20, 30, 0, 30, 20 }, "0_! ~ 0_ . 1_ ~ 0_ ." },
    { "Night Shift", "Bass", 7, 10, 7, 54, { 35, 35, 35, 20, -20, 30, 45 }, "0_ 0_? 0 . 0_ . 2_! . 0_ 0_? . 3_ . 0_ 4_ ." },
    { "Rust Spring", "Bass", 5, 7, 7, 50, { 45, 20, 15, 35, 15, 35, 50 }, "0_! . 6__ 0_ . 0_ . 2_ . . 0_ . 5_ . 4_ 6__" },

    { "Tin Sparrow", "Lead", 0, 1, 7, 50, { 30, 40, 15, 25, 0, 25, 30 }, "4 . 5 4 2 . 0 . 1 2 ~ . 4 . 7 ." },
    { "Paper Lantern", "Lead", 2, 9, 5, 58, { 25, 35, 20, 20, 0, 30, 25 }, "0 2 3 ~ 4 ~ 2 . 5 4 2 ~ 0 ~ . ." },
    { "Glass Stairs", "Lead", 4, 5, 7, 50, { 20, 45, 30, 30, 10, 20, 35 }, "0 . 2 . 3 . 4 . 6 . 4 . 7' ~ ~ ." },
    { "Blue Kettle", "Lead", 9, 11, 7, 62, { 40, 30, 10, 15, 0, 35, 45 }, "0 . . 2 3! . 4 . . 3 2 . 0 . 6_ ." },
    { "Far Signal", "Lead", 11, 2, 3, 50, { 20, 30, 40, 40, -10, 40, 20 }, "4' ~ 2' . 0' . 1' 4 ~ . 6 ." },

    { "Clock Shop", "Sequence", 0, 2, 7, 50, { 10, 20, 35, 50, 0, 10, 40 }, "0 4 7 4 2' 4 7 4 0 4 6 4 1' 4 6 4" },
    { "Mirror Pool", "Sequence", 7, 1, 7, 50, { 15, 30, 25, 45, 0, 15, 30 }, "0 2 4 7 4 2 0 2 1 3 5 8 5 3 1 3" },
    { "Swarm", "Sequence", 2, 8, 9, 50, { 35, 40, 40, 40, 0, 20, 45 }, "0! 2 4 0' 2 4 0' 2' 6_ 2 4 6 2 4 6 2'" },
    { "Three Against", "Sequence", 5, 6, 3, 50, { 20, 25, 20, 35, 10, 20, 35 }, "0! 4 2 0! 4 2 0! 5 3 0! 6 4" },
    { "Triplet Rain", "Sequence", 9, 10, 8, 50, { 25, 35, 30, 30, -15, 20, 30 }, "4' 2' 0' 4 2 0 3' 1' 6 3 1 6_" },

    { "Side Door Stabs", "Chords", 0, 3, 7, 56, { 35, 10, 5, 20, 0, 30, 40 }, ". . 0,2,4! . . . 0,2,4? . . . 3,5,7 . . 2,4,6 . ." },
    { "Harbour Lights", "Chords", 5, 1, 5, 50, { 20, 15, 15, 40, 0, 35, 20 }, "0,2,4,6 ~ ~ . 3,5,7 ~ . . 1,3,5,7 ~ ~ . 4,6,8 ~ . ." },
    { "Morning Pulse", "Chords", 2, 2, 5, 50, { 30, 10, 10, 30, 10, 40, 35 }, "0,4 0,4? 0,4 . 6_,3 6_,3? . 6_,3" },

    { "Hot Gravel", "Acid", 9, 4, 7, 50, { 30, 35, 45, 25, 0, 45, 55 }, "0_! 0_ 0 . 1_ 0_! ~ . 0_ 2 . 0_! 0 . 1 ." },
    { "Wet Wire", "Acid", 4, 11, 7, 54, { 25, 40, 50, 30, 0, 50, 50 }, "0_ . 0_! 3_ ~ 0_ . 4_ 0_? . 0! . 3_ 4_! . 0_" },

    { "Knock Knock", "Percussion", 0, 0, 7, 56, { 45, 0, 0, 40, 15, 0, 55 }, "0__! . . 0__ . . 2__! . . 0__ . 0__ 2__! . . ." },
    { "Loose Change", "Percussion", 0, 0, 7, 50, { 50, 0, 0, 35, 20, 0, 60 }, "0__! 6__? 6__? . 2__! . 6__? 0__ . 0__ 6__? . 2__! . 6__? 6__?" },

    { "Wild Card", "Experiment", 0, 2, 7, 50, { 70, 75, 60, 70, 25, 55, 60 }, "0 . 2 . 4 . 7 . 4 . 2 . 0 . . ." },
    { "Slow Melt", "Experiment", 3, 5, 5, 50, { 25, 30, 25, 30, -30, 70, 20 }, "0 1 2 3 4 5 6 7 8 7 6 5 4 3 2 1" },
};
constexpr int kCount = (int) (sizeof(kPresets) / sizeof(kPresets[0]));

int degreeToPitch(int degree, int root, int scale) {
    int p = 48 + root;                       // degree 0 = the root in the octave below middle C
    const int dir = degree < 0 ? -1 : 1;
    for (int k = 0; k < std::abs(degree); ++k)
        do p += dir; while (!rm::inScale(p, root, scale));
    return p;
}
}

int numFactoryPresets() { return kCount; }
const FactoryPreset& factoryPreset(int i) { return kPresets[std::clamp(i, 0, kCount - 1)]; }

rm::Pattern makePattern(const FactoryPreset& f) {
    rm::Pattern p;
    p.rate = f.rate;
    p.shuffle = f.shuffle;
    p.mutate = true;
    const int step = rm::rateTicks(f.rate);
    std::istringstream in(f.riff);
    std::string token;
    int i = 0, firstOfLast = 0, lastCount = 0;
    for (; in >> token && i < rm::kMaxSteps; ++i) {
        if (token == "~") {
            for (int k = 0; k < lastCount; ++k) p.notes.note[(size_t) (firstOfLast + k)].length += step;
            continue;
        }
        if (token == ".") { lastCount = 0; continue; }
        firstOfLast = p.notes.n;
        lastCount = 0;
        std::istringstream chord(token);
        std::string part;
        while (std::getline(chord, part, ',')) {
            int octave = 0, velocity = 96;
            while (!part.empty() && (part.back() == '\'' || part.back() == '_' || part.back() == '!' || part.back() == '?')) {
                if (part.back() == '\'') ++octave;
                else if (part.back() == '_') --octave;
                else velocity = part.back() == '!' ? 120 : 62;
                part.pop_back();
            }
            rm::Note n;
            n.start = i * step;
            n.length = step * 4 / 5;
            n.pitch = degreeToPitch(std::stoi(part), f.root, f.scale) + 12 * octave;
            n.velocity = velocity;
            if (p.notes.add(n)) ++lastCount;
        }
    }
    p.steps = std::max(1, i);
    rm::tidy(p.notes, rm::loopTicks(p));
    return p;
}
