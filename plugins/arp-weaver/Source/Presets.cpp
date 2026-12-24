#include "Presets.h"
#include "Params.h"

namespace {
struct Preset {
    const char* name;
    int rate, steps, shuffle;
    int pattern, warpOct; float warpLen;
    int shape; float density; int shift, weftOct; float weftLen;
    int ratchet = 2; float ratchetAmt = 0.f; int jump = 4; float jumpAmt = 0.f;
    float humanize = 0.f;
    int wave = 0; float tone = 0.55f, decay = 0.4f;
};

// rate: 2 1/4, 3 3/16, 4 1/4T, 5 1/8, 6 1/8T, 7 1/16, 8 1/16T, 9 1/32.   length above 4 = hold
// ratchet: 0 mute, 1 mute/x2, 2 x2, 3 x2/x3, 4 x3, 5 x3/x4, 6 x4.   jump: 0 -2, 1 -2/-1, 2 -1, 3 -1/+1, 4 +1, 5 +1/+2, 6 +2
const Preset presets[] = {
    { "First Thread",       7, 16, 50,  1,  0, 0.8f,  0, 0.55f, 0, 0, 0.7f },
    { "Loom Pulse",         7, 16, 50,  3, -1, 0.6f,  2, 0.70f, 0, 0, 0.5f },
    { "Twill",              7, 32, 50, 18, -1, 0.9f,  8, 0.60f, 0, 0, 0.6f },
    { "Herringbone",        7, 16, 50, 34, -1, 0.7f, 12, 0.75f, 0, 1, 0.5f, 2, 0.f, 4, 0.f, 0.f, 1, 0.5f, 0.25f },
    { "Slow Tapestry",      5, 32, 50, 17, -1, 4.1f,  4, 0.45f, 0, 0, 1.6f, 2, 0.f, 4, 0.f, 0.1f, 2, 0.45f, 0.8f },
    { "Silk Rain",          7, 64, 50,  2,  0, 2.0f, 34, 0.90f, 0, 1, 0.4f, 2, 0.f, 5, 0.2f, 0.15f, 2, 0.8f, 0.35f },
    { "Night Shuttle",      7, 16, 62, 22, -1, 0.5f, 16, 0.65f, 0, 0, 0.45f, 2, 0.1f, 4, 0.f, 0.f, 1, 0.4f, 0.3f },
    { "Dusty Spindle",      5, 16, 66, 36,  0, 0.7f, 14, 0.60f, 0, 0, 0.8f, 2, 0.f, 4, 0.f, 0.35f, 2, 0.45f, 0.5f },
    { "Bass And Lace",      7, 32, 50, 11, -2, 1.0f, 28, 0.40f, 0, 1, 0.35f, 2, 0.f, 4, 0.f, 0.f, 0, 0.4f, 0.4f },
    { "Ratchet Braid",      7, 16, 50,  7, -1, 0.6f,  5, 0.70f, 0, 0, 0.6f, 3, 0.3f, 4, 0.1f },
    { "Broken Weave",       7, 32, 50, 37, -1, 0.5f, 33, 0.80f, 3, 0, 0.5f, 0, 0.3f, 3, 0.25f, 0.f, 1, 0.55f, 0.2f },
    { "Offbeat Stitch",     7, 16, 50,  4, -1, 0.5f,  1, 0.40f, 2, 0, 0.4f },
    { "Triplet Yarn",       8, 24, 50, 29, -1, 0.7f, 10, 0.85f, 0, 0, 0.6f, 2, 0.f, 4, 0.f, 0.f, 2, 0.7f, 0.35f },
    { "Dotted Lattice",     3, 16, 50, 24,  0, 1.4f,  6, 0.65f, 0, 1, 0.9f, 2, 0.f, 4, 0.f, 0.f, 2, 0.6f, 0.6f },
    { "Clockwork Hem",      7, 14, 50, 15, -1, 0.3f, 21, 1.00f, 0, 0, 0.3f, 2, 0.f, 4, 0.f, 0.f, 1, 0.7f, 0.12f },
    { "Five Twelve",        7, 20, 50,  6, -1, 0.8f, 19, 0.55f, 0, 0, 0.5f },
    { "Chord Carpet",       5, 16, 50, 48, -1, 0.9f,  0, 0.35f, 0, 1, 0.6f, 2, 0.f, 4, 0.f, 0.f, 2, 0.6f, 0.6f },
    { "Stab And Answer",    7, 32, 54, 52, -1, 0.35f, 36, 0.55f, 0, 0, 0.5f, 2, 0.f, 4, 0.f, 0.f, 0, 0.65f, 0.2f },
    { "Glass Staircase",    7, 32, 50,  1, -1, 4.1f, 29, 1.00f, 0, 0, 0.5f, 2, 0.f, 4, 0.f, 0.f, 2, 0.9f, 0.45f },
    { "Octave Sparks",      7, 16, 50, 13, -1, 0.6f,  2, 0.75f, 0, 0, 0.4f, 2, 0.f, 5, 0.45f, 0.f, 1, 0.65f, 0.18f },
    { "Weft Only Drift",    6, 48, 50,  0,  0, 0.8f, 37, 0.70f, 0, 0, 1.2f, 2, 0.f, 4, 0.f, 0.25f, 2, 0.5f, 0.7f },
    { "Warp Only Groove",   7, 16, 58, 40, -1, 0.5f,  0, 0.00f, 0, 0, 0.5f, 1, 0.15f, 4, 0.f, 0.f, 0, 0.45f, 0.25f },
    { "Acid Selvedge",      7, 16, 56, 14, -2, 1.1f, 26, 0.60f, 1, -1, 0.9f, 2, 0.1f, 3, 0.3f, 0.f, 0, 0.35f, 0.5f },
    { "Hummingbird",        9, 64, 50,  2,  0, 1.0f, 31, 1.00f, 0, 1, 0.7f, 2, 0.f, 4, 0.f, 0.f, 2, 0.75f, 0.15f },
    { "Lullaby Spool",      5, 16, 54,  3, -1, 2.0f,  3, 0.30f, 0, 1, 1.0f, 2, 0.f, 4, 0.f, 0.3f, 2, 0.4f, 0.8f },
    { "Four Bar Quilt",     7, 64, 50, 21, -1, 0.8f, 39, 0.65f, -2, 0, 0.6f, 4, 0.12f, 4, 0.15f },
};
constexpr int kNum = (int) (sizeof(presets) / sizeof(presets[0]));

void set(juce::AudioProcessorValueTreeState& s, const char* id, float value) {
    if (auto* p = s.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(value));
}
}

int factory::size() { return kNum; }
juce::String factory::name(int i) { return i >= 0 && i < kNum ? presets[i].name : ""; }

void factory::load(juce::AudioProcessorValueTreeState& s, int index) {
    if (index < 0 || index >= kNum) return;
    const auto& p = presets[index];
    // start from the defaults for everything a preset may change
    for (auto* id : { ids::arpOn, ids::hold, ids::playMode, ids::warpOn, ids::warpVelMode, ids::warpVelOffset, ids::warpVel,
                      ids::weftOn, ids::weftVelMode, ids::weftVelOffset, ids::weftVel, ids::ratchetWeftOnly, ids::ratchetSeed,
                      ids::jumpWeftOnly, ids::jumpSeed })
        if (auto* param = s.getParameter(id)) param->setValueNotifyingHost(param->getDefaultValue());
    set(s, ids::rate, (float) p.rate);
    set(s, ids::steps, (float) p.steps);
    set(s, ids::shuffle, (float) p.shuffle);
    set(s, ids::warpPattern, (float) p.pattern);
    set(s, ids::warpOct, (float) p.warpOct);
    set(s, ids::warpLength, p.warpLen);
    set(s, ids::shape, (float) p.shape);
    set(s, ids::density, p.density);
    set(s, ids::shift, (float) p.shift);
    set(s, ids::weftOct, (float) p.weftOct);
    set(s, ids::weftLength, p.weftLen);
    set(s, ids::ratchetType, (float) p.ratchet);
    set(s, ids::ratchetAmount, p.ratchetAmt);
    set(s, ids::jumpType, (float) p.jump);
    set(s, ids::jumpAmount, p.jumpAmt);
    set(s, ids::humanize, p.humanize);
    set(s, ids::synthWave, (float) p.wave);
    set(s, ids::synthTone, p.tone);
    set(s, ids::synthDecay, p.decay);
}
