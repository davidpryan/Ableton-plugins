#include "Presets.h"
#include <algorithm>

namespace lw {
namespace {
struct P {
    const char* name;
    int root, steps, rate; float shuffle;
    int onBank, offBank, onGroove, offGroove, onVel, offVel; float onLen, offLen;
    int shape; float onVary, offVary, range; int minor, line; float movement, slide, accent;
};
// rate: 5 = 1/8, 7 = 1/16
const P kPresets[] = {
    // name                root st rt shf  bA bB onG ofG  onV ofV  onL  offL  shp  onVar offVar rng  min line  move  slide acc
    { "First Steps",        36, 16, 7, 50, 0, 0, 20, 10, 100, 84, 0.70f, 0.50f, 0,  0.0f, 0.0f, 1.0f, 2,   1, 0.45f, 0.08f, 0.20f },
    { "Root Cellar",        33, 16, 7, 50, 0, 0, 14,  0, 104, 80, 0.90f, 0.50f, 0,  0.0f, 0.0f, 1.0f, 2,   4, 0.10f, 0.00f, 0.15f },
    { "Eighth Engine",      36, 16, 5, 50, 0, 0, 63,  0, 100, 80, 0.60f, 0.50f, 6,  0.0f, 0.0f, 1.0f, 2,   7, 0.20f, 0.00f, 0.25f },
    { "Night Drive",        33, 32, 7, 50, 0, 0, 32,  8, 102, 80, 0.55f, 0.40f, 1,  0.2f, 0.2f, 1.0f, 3,  12, 0.35f, 0.06f, 0.20f },
    { "Floor Pulse",        36, 16, 7, 50, 0, 0,  0, 24, 100, 96, 0.60f, 0.70f, 4,  0.0f, 0.2f, 1.0f, 2,  15, 0.40f, 0.05f, 0.20f },
    { "Offbeat Bounce",     38, 16, 7, 54, 0, 1,  2, 20,  96,104, 0.50f, 1.00f, 1,  0.0f, 0.3f, 1.0f, 1,  21, 0.45f, 0.10f, 0.25f },
    { "Octave Kicker",      36, 16, 7, 50, 0, 0, 34, 20, 104, 92, 0.45f, 0.45f, 0,  0.0f, 0.2f, 1.0f, 2,  33, 0.70f, 0.00f, 0.30f },
    { "Funk Pocket",        40, 32, 7, 58, 1, 1, 24, 28, 100, 82, 0.35f, 0.30f, 2,  0.2f, 0.3f, 1.0f, 2,  47, 0.60f, 0.12f, 0.45f },
    { "Slap Happy",         38, 16, 7, 55, 1, 0, 30, 26, 108, 88, 0.30f, 0.25f, 5,  0.3f, 0.3f, 1.2f, 2,  58, 0.65f, 0.08f, 0.50f },
    { "Acid Trail",         33, 16, 7, 50, 0, 1, 48, 30, 100, 92, 0.55f, 0.55f, 7,  0.2f, 0.2f, 1.2f, 4,  66, 0.60f, 0.45f, 0.40f },
    { "Rubber Slide",       36, 32, 7, 56, 1, 0, 22, 18,  98, 86, 0.90f, 0.80f, 1,  0.1f, 0.2f, 1.0f, 3,  71, 0.55f, 0.50f, 0.20f },
    { "Warehouse",          31, 16, 7, 50, 0, 0, 28, 14, 110, 84, 0.50f, 0.35f, 2,  0.2f, 0.4f, 0.8f, 4,  88, 0.25f, 0.05f, 0.30f },
    { "Deep Water",         29, 32, 7, 57, 1, 0, 12, 12,  94, 70, 1.60f, 0.80f, 0,  0.1f, 0.2f, 1.0f, 3,  93, 0.40f, 0.15f, 0.10f },
    { "Dub Weight",         31, 32, 7, 52, 1, 1,  8, 10, 100, 82, 2.40f, 1.20f, 3,  0.2f, 0.2f, 0.8f, 3, 104, 0.35f, 0.10f, 0.10f },
    { "Broken Stairs",      36, 48, 7, 50, 1, 1, 22, 24, 100, 88, 0.50f, 0.50f, 8,  0.4f, 0.4f, 1.0f, 3, 111, 0.55f, 0.10f, 0.25f },
    { "Garage Skip",        36, 16, 7, 66, 1, 1, 16, 22, 100, 90, 0.45f, 0.35f, 4,  0.2f, 0.3f, 1.0f, 3, 125, 0.45f, 0.10f, 0.30f },
    { "Two Step Stroll",    41, 32, 7, 62, 1, 0, 18, 20,  96, 80, 0.80f, 0.45f, 1,  0.2f, 0.2f, 1.0f, 2, 137, 0.55f, 0.15f, 0.20f },
    { "Disco Legs",         38, 16, 7, 50, 0, 0, 30, 34,  96,104, 0.45f, 0.55f, 0,  0.0f, 0.1f, 1.0f, 1, 142, 0.75f, 0.05f, 0.25f },
    { "Sunny Walk",         36, 16, 5, 58, 0, 0, 63,  6, 100, 76, 0.90f, 0.40f, 0,  0.0f, 0.2f, 1.4f, 0, 159, 0.85f, 0.00f, 0.15f },
    { "Country Mile",       43, 16, 5, 50, 0, 0, 36,  0, 100, 80, 0.70f, 0.40f, 0,  0.0f, 0.0f, 1.0f, 0, 163, 0.50f, 0.00f, 0.10f },
    { "Half Time Hulk",     29, 32, 7, 50, 0, 1,  6,  8, 112, 92, 3.00f, 1.00f, 9,  0.2f, 0.3f, 1.0f, 4, 177, 0.30f, 0.35f, 0.20f },
    { "Triplet Tumble",     36, 24, 8, 50, 0, 1, 40, 36, 100, 84, 0.60f, 0.60f, 2,  0.2f, 0.2f, 1.0f, 2, 181, 0.50f, 0.10f, 0.25f },
    { "Gallop",             40, 16, 7, 50, 0, 1, 63, 30, 102, 80, 0.45f, 0.40f, 0,  0.0f, 0.0f, 0.8f, 3, 195, 0.20f, 0.00f, 0.30f },
    { "Long Shadows",       33, 64, 5, 50, 1, 0, 16,  4,  96, 72, 1.80f, 0.90f, 6,  0.3f, 0.2f, 1.2f, 3, 207, 0.50f, 0.20f, 0.08f },
    { "Wide Intervals",     36, 32, 7, 50, 0, 0, 24, 16, 100, 84, 0.60f, 0.50f, 1,  0.2f, 0.2f, 1.8f, 2, 214, 0.80f, 0.15f, 0.25f },
    { "Sixteen Wheels",     31, 16, 7, 50, 0, 0, 63, 63, 100, 74, 0.55f, 0.45f, 0,  0.0f, 0.0f, 1.0f, 2, 229, 0.30f, 0.05f, 0.35f },
    { "Ninety Eights",      36, 32, 7, 60, 1, 1, 20, 14, 104, 78, 0.65f, 0.35f, 10, 0.3f, 0.3f, 1.0f, 2, 236, 0.45f, 0.08f, 0.30f },
    { "Drop Anchor",        26, 16, 5, 50, 0, 0, 24,  0, 112, 80, 1.50f, 0.50f, 0,  0.0f, 0.0f, 0.6f, 4, 248, 0.15f, 0.25f, 0.15f },
    { "Question and Answer",36, 64, 7, 53, 1, 0, 18, 16, 100, 84, 0.70f, 0.50f, 0,  0.6f, 0.6f, 1.0f, 2, 251, 0.55f, 0.10f, 0.20f },
    { "Elevator Up",        36, 32, 7, 50, 0, 0, 16, 10, 100, 82, 0.60f, 0.50f, 6,  0.8f, 0.8f, 1.4f, 1, 263, 0.65f, 0.10f, 0.25f },
};
constexpr int kNum = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
}

int numPresets() { return kNum; }
const char* presetName (int i) { return kPresets[std::max (0, std::min (kNum - 1, i))].name; }

Settings presetSettings (int index, int slot) {
    const P& p = kPresets[std::max (0, std::min (kNum - 1, index))];
    Settings s;
    s.root = p.root; s.steps = p.steps; s.rate = p.rate; s.shuffle = p.shuffle; s.shift = 0;
    s.onBank = p.onBank; s.offBank = p.offBank; // 16-step patterns only use the first half of a groove, so the busy-ness is nudged up.
    s.onGroove = p.onGroove >= 12 ? std::min (63, p.onGroove + 10) : p.onGroove;
    s.offGroove = p.offGroove >= 8 ? std::min (63, p.offGroove + 6) : p.offGroove;
    s.onVel = p.onVel; s.offVel = p.offVel; s.onLen = p.onLen; s.offLen = p.offLen;
    s.shape = p.shape; s.onVary = p.onVary; s.offVary = p.offVary; s.range = p.range;
    s.minorness = p.minor; s.line = p.line; s.movement = p.movement; s.slide = p.slide; s.accent = p.accent;
    if (slot > 0) {
        static const int busier[8] = { 0, -10, -4, 6, 12, 18, 4, 24 };
        const int k = slot % 8;
        s.onGroove = std::max (0, std::min (63, s.onGroove + busier[k] / 2));
        s.offGroove = std::max (0, std::min (63, s.offGroove + busier[k]));
        s.line = 1 + (s.line + 97 * k) % 999;
        if (k >= 4) s.movement = std::min (1.f, s.movement + 0.15f);
        if (k == 6) s.minorness = std::min (4, s.minorness + 1);
    }
    return s;
}
}
