#include "Presets.h"
#include "Params.h"

namespace {
struct Preset {
    const char* name;
    int mode, insert, octaves, shift, rate;
    float gate, shuffle;
    const char* pattern;           // one character per step: x on, X accent, . rest; its length is the pattern length
    int fixedVel = 0;              // 0 = as played
    bool skipRests = false;
    int wave = 0; float tone = 0.55f, decay = 0.4f;
};

// mode: 0 up, 1 down, 2 up+down, 3 random, 4 as played.  insert: 0 off, 1 low, 2 high, 3 3-1, 4 4-2.
// rate: 1 1/4, 3 1/8., 4 1/8, 5 1/8T, 6 1/16., 7 1/16, 8 1/16T, 9 1/32, 11 1/64
const Preset presets[] = {
    { "Start Line",        0, 0, 1,  0, 7, 0.60f, 0.00f, "xxxxxxxxxxxxxxxx" },
    { "Two Floors Up",     0, 0, 2,  0, 7, 0.55f, 0.00f, "XxxxXxxxXxxxXxxx" },
    { "Stairwell Down",    1, 0, 3,  0, 7, 0.50f, 0.00f, "Xxxxxxxx", 0, false, 2, 0.7f, 0.45f },
    { "There and Back",    2, 0, 2,  0, 4, 0.75f, 0.00f, "xxxxxxxx", 0, false, 2, 0.6f, 0.55f },
    { "Dice Sprint",       3, 0, 3,  0, 7, 0.40f, 0.00f, "XxxXxxXxxXxxXxxx", 0, false, 1, 0.5f, 0.25f },
    { "Your Own Order",    4, 0, 1,  0, 4, 0.60f, 0.00f, "XxxxXxxx" },
    { "Low Anchor",        0, 1, 2, -1, 7, 0.45f, 0.00f, "XxxxXxxxXxxxXxxx", 0, false, 1, 0.4f, 0.3f },
    { "High Beacon",       0, 2, 1,  0, 7, 0.50f, 0.00f, "XxxxxxXxxxxxXxxx" },
    { "Three Up One Back", 0, 3, 2,  0, 8, 0.55f, 0.00f, "XxxXxxXxxXxx", 0, false, 2, 0.7f, 0.35f },
    { "Four Up Two Back",  0, 4, 3,  0, 7, 0.60f, 0.00f, "XxxxXxxx" },
    { "Offbeat Hop",       0, 0, 2,  0, 7, 0.40f, 0.00f, "..Xx..Xx..Xx..Xx", 0, true, 1, 0.6f, 0.25f },
    { "Tresillo Run",      2, 0, 2,  0, 7, 0.70f, 0.00f, "X..x..x.X..x..x.", 104, false, 0, 0.55f, 0.5f },
    { "Lazy Swing",        0, 0, 2,  0, 4, 0.55f, 0.66f, "XxXxXxXx", 0, false, 2, 0.5f, 0.55f },
    { "Shuffled Sixteens", 2, 0, 1,  0, 7, 0.45f, 0.50f, "XxxxXxx.XxxxXx.x" },
    { "Glide Bass",        4, 0, 1, -2, 4, 1.00f, 0.00f, "XxxXxxXx", 100, false, 1, 0.3f, 0.7f },
    { "Acid Corridor",     0, 1, 2, -2, 7, 1.00f, 0.00f, "Xx.xXx.xxX.xXxx.", 0, true, 0, 0.35f, 0.6f },
    { "Music Box",         0, 0, 3,  1, 4, 0.30f, 0.00f, "xxxxxxxx", 80, false, 2, 0.9f, 0.5f },
    { "Slow Lanterns",     2, 0, 3,  0, 1, 0.90f, 0.00f, "xxxx", 72, false, 2, 0.45f, 0.9f },
    { "Triplet Fountain",  0, 0, 4, -1, 8, 0.60f, 0.00f, "XxxXxxXxxXxx", 0, false, 2, 0.75f, 0.35f },
    { "Blur",              3, 0, 4,  0, 11, 0.70f, 0.00f, "xxxxxxxxxxxxxxxx", 70, false, 2, 0.65f, 0.15f },
    { "Morse Signal",      0, 2, 1,  1, 9, 0.50f, 0.00f, "X.xx.X..xx.X.x..", 0, false, 1, 0.5f, 0.15f },
    { "Five Against Four", 0, 0, 2,  0, 7, 0.55f, 0.00f, "Xxx.x" },
    { "Seven League",      1, 3, 2,  0, 4, 0.65f, 0.00f, "Xx.xX.x" },
    { "Pumping Eighths",   0, 1, 1, -1, 4, 0.35f, 0.00f, "XX.X", 112, true, 0, 0.45f, 0.3f },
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
    const int len = juce::jlimit(1, 16, (int) juce::String(p.pattern).length());
    set(s, ids::mode, (float) p.mode);
    set(s, ids::insert, (float) p.insert);
    set(s, ids::octaves, (float) p.octaves);
    set(s, ids::octShift, (float) p.shift);
    set(s, ids::sync, 1.f);
    set(s, ids::rate, (float) p.rate);
    set(s, ids::freeHz, 8.f);
    set(s, ids::gate, p.gate);
    set(s, ids::shuffle, p.shuffle);
    set(s, ids::patLen, (float) len);
    for (int i = 0; i < 16; ++i)
        set(s, ids::step(i), i >= len ? 1.f : p.pattern[i] == 'X' ? 2.f : p.pattern[i] == '.' ? 0.f : 1.f);
    set(s, ids::velMode, p.fixedVel > 0 ? 1.f : 0.f);
    set(s, ids::velocity, (float) (p.fixedVel > 0 ? p.fixedVel : 100));
    set(s, ids::accent, 24.f);
    set(s, ids::repeatSingle, 1.f);
    set(s, ids::rests, p.skipRests ? 1.f : 0.f);
    set(s, ids::synthWave, (float) p.wave);
    set(s, ids::synthTone, p.tone);
    set(s, ids::synthDecay, p.decay);
}
