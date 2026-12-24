#include "Presets.h"
#include "Params.h"

namespace {
struct Preset {
    const char* name;
    int repeats, rate, ms;          // rate -1 = free time in ms
    int velocity, curve, pitch, scale;
    bool fixedLength; float gate;
    const char* mutes;              // one character per step from the played note: . mutes; missing steps play
    int wave; float tone, decay;
};

// rate: 0 1/2, 2 1/4, 4 1/8., 5 1/8, 6 1/8T, 8 1/16, 9 1/16T, 10 1/32, 11 1/32T, 12 1/64
const Preset presets[] = {
    { "First Footprints",     4,  4, 250,  75, 1,   0, 0, false, 0.50f, "",                 0, 0.55f, 0.40f },
    { "Quarter Canyon",       6,  2, 250,  78, 1,   0, 0, false, 0.50f, "",                 2, 0.50f, 0.50f },
    { "Dotted Wake",          5,  4, 250,  74, 1,   0, 0, false, 0.50f, "",                 0, 0.55f, 0.35f },
    { "Slapback",             1, -1,  95,  80, 1,   0, 0, false, 0.50f, "",                 1, 0.55f, 0.25f },
    { "Double Knock",         2,  8, 250,  85, 1,   0, 0, true , 0.40f, "",                 1, 0.45f, 0.20f },
    { "Octave Ladder",        3,  5, 250,  82, 1,  12, 0, true , 0.60f, "",                 2, 0.60f, 0.40f },
    { "Sinking Octaves",      3,  5, 250,  85, 1, -12, 0, false, 0.50f, "",                 0, 0.45f, 0.50f },
    { "Fifth Stair",          4,  8, 250,  80, 1,   7, 1, true , 0.60f, "",                 0, 0.60f, 0.35f },
    { "Thirds in Key",        6,  8, 250,  86, 1,   4, 1, true , 0.70f, "",                 2, 0.65f, 0.40f },
    { "Minor Cascade",        8,  8, 250,  86, 1,  -2, 2, true , 0.60f, "",                 0, 0.55f, 0.30f },
    { "Pentatonic Rain",     12,  9, 250,  88, 1,   3, 7, true , 0.45f, "o.oooooooooooo",   2, 0.75f, 0.25f },
    { "Blue Trapdoor",        7,  6, 250,  84, 1,  -3, 8, true , 0.55f, "",                 1, 0.45f, 0.30f },
    { "Swell Into It",        6,  5, 250, 130, 1,   0, 0, true , 0.50f, "",                 0, 0.50f, 0.35f },
    { "Offbeat Ghosts",       8,  8, 250,  82, 1,   0, 0, true , 0.40f, ".o.o.o.o.o",       1, 0.50f, 0.20f },
    { "Three Against Four",   9,  8, 250,  85, 1,   0, 0, true , 0.60f, "o..o..o..o",       0, 0.55f, 0.30f },
    { "Morse Trail",         14, 10, 250,  95, 0,   0, 0, true , 0.50f, "oo.o..oo.o..o.o",  1, 0.60f, 0.15f },
    { "Ratchet",              7, 11, 250,  92, 1,   0, 0, true , 0.50f, "",                 1, 0.55f, 0.10f },
    { "Bouncing Ball",       16, -1,  62,  86, 1,   0, 0, true , 0.35f, "",                 2, 0.60f, 0.15f },
    { "Strum Down",           5, -1,  28,  94, 1,   5, 6, false, 0.50f, "",                 0, 0.50f, 0.60f },
    { "Instant Stack",        2, -1,   0,  85, 1,   7, 0, false, 0.50f, "",                 0, 0.50f, 0.50f },
    { "Slow Tide",            8,  0, 250,  82, 0,   0, 0, false, 0.50f, "",                 2, 0.40f, 0.85f },
    { "Answer Only",          2,  2, 250,  90, 1,   5, 2, false, 0.50f, ".o",               2, 0.60f, 0.50f },
    { "Skyward Blur",        16, 12, 250,  90, 0,   1, 4, true , 0.90f, "",                 2, 0.70f, 0.20f },
    { "Fading Staircase",    10,  5, 250,  90, 0,  -1, 1, true , 0.70f, "",                 0, 0.45f, 0.40f },
};
constexpr int kNum = (int) (sizeof(presets) / sizeof(presets[0]));

void set(juce::AudioProcessorValueTreeState& s, const juce::String& id, float value) {
    if (auto* p = s.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(value));
}
}

int factory::size() { return kNum; }
juce::String factory::name(int i) { return i >= 0 && i < kNum ? presets[i].name : ""; }

void factory::load(juce::AudioProcessorValueTreeState& s, int index) {
    if (index < 0 || index >= kNum) return;
    const auto& p = presets[index];
    set(s, ids::echoOn, 1.f);
    set(s, ids::sync, p.rate >= 0 ? 1.f : 0.f);
    set(s, ids::rate, (float) (p.rate >= 0 ? p.rate : rates::kDefault));
    set(s, ids::freeMs, (float) p.ms);
    set(s, ids::repeats, (float) p.repeats);
    set(s, ids::velocity, (float) p.velocity);
    set(s, ids::curve, (float) p.curve);
    set(s, ids::pitch, (float) p.pitch);
    set(s, ids::scale, (float) p.scale);
    set(s, ids::lengthMode, p.fixedLength ? 1.f : 0.f);
    set(s, ids::gate, p.gate);
    const juce::String mutes(p.mutes);
    for (int i = 0; i <= 16; ++i)
        set(s, ids::step(i), i < mutes.length() && mutes[i] == '.' ? 0.f : 1.f);
    set(s, ids::synthWave, (float) p.wave);
    set(s, ids::synthTone, p.tone);
    set(s, ids::synthDecay, p.decay);
}
