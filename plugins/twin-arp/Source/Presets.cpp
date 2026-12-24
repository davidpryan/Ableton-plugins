#include "Presets.h"
#include "Params.h"
#include "Engine/TwinEngine.h"
#include <cstring>

namespace {
// One arpeggiator. rate: index into rates::names. dir: 0 up, 1 down, 2 up+down, 3 random, 4 as played.
// velocity: one character per step ('X' hard, 'x' medium, 'o' soft, '.' silent); empty = as played.
// rows: the pattern, row 1 (lowest note) first, per step 'f' full, 'm' two thirds, 's' one third, '.' off.
struct Arp {
    int rate, dir = 0, octaves = 1, transpose = 0;
    float gate = 0.6f, shuffle = 0.f;
    int shift = 0, steps = 0;                 // steps > 0 turns Fixed Steps on (or sets the pattern length)
    bool repeat = false;
    const char* velocity = "";
    const char* rows[4] = { nullptr, nullptr, nullptr, nullptr };
};

struct Preset {
    const char* name;
    int split;                                // 0 = both arps share the keyboard, else B starts at this note
    Arp a;
    bool bOn = true;
    Arp b {};
    float tone = 0.55f, decay = 0.4f;
};

const Preset presets[] = {
    { "Two Lanterns",     0,  { 16 }, true, { 14, 1, 1, 12, 0.9f } },
    { "Call And Climb",   0,  { 16, 0, 2 }, true, { 16, 1, 2, 12, 0.3f, 0.f, 2 } },
    { "Low Road, High Road", 60, { 14, 4, 1, 0, 0.55f, 0.f, 0, 0, true }, true, { 16, 2, 2, 0, 0.5f } },
    { "Bass And Sparks",  60, { 14, 0, 1, -12, 0.45f, 0.f, 0, 8, false, "XxoxXxox" }, true, { 16, 3, 3, 0, 0.35f }, 0.5f, 0.3f },
    { "Three Against Two", 0, { 15 }, true, { 14, 1, 2, 12, 0.5f } },
    { "Five And Seven",   0,  { 16, 0, 2, 0, 0.55f, 0.f, 0, 5 }, true, { 16, 1, 2, 12, 0.45f, 0.f, 0, 7 } },
    { "Mirror Stairs",    0,  { 16, 0, 2 }, true, { 16, 1, 2, 0, 0.6f } },
    { "Octave Shadow",    0,  { 16, 2 }, true, { 16, 2, 1, 12, 0.6f, 0.f, -1 } },
    { "Slow Tide Fast Foam", 0, { 9, 2, 2, -12, 1.f }, true, { 18, 3, 3, 12, 0.5f }, 0.45f, 0.7f },
    { "Loose Swing",      60, { 14, 0, 1, 0, 0.5f, 0.6f }, true, { 16, 2, 2, 0, 0.45f, 0.6f }, 0.5f, 0.45f },
    { "Chord Pulse",      0,  { 14, 0, 1, 0, 0.9f, 0.f, 0, 8, false, "XoxoXoxx", { "m.m.m.mm", "m.m.m.mm", "m.m.m.mm", "......m." } },
                          false },
    { "Offbeat Keys",     60, { 14, 0, 1, -12, 0.8f, 0.f, 0, 8, false, "", { "f..s.f..", "........", "........", "........" } },
                          true,  { 16, 0, 1, 0, 1.f, 0.f, 0, 16, false, "",
                                   { "..s...s...s...s.", "..s...s...s...s.", "..s...s...s...s.", "..s...s...s...ss" } } },
    { "Broken Waltz",     0,  { 14, 0, 1, 0, 1.f, 0.f, 0, 6, false, "Xooxoo", { "f.....", "..m.m.", "..m.m.", "....m." } },
                          false, {}, 0.45f, 0.6f },
    { "Tied Glass",       0,  { 14, 0, 2, 0, 1.f, 0.f, 0, 8, false, "", { "ffff....", "....ffff", "..ffff..", "......ff" } },
                          true,  { 16, 2, 2, 12, 0.3f, 0.f, 0, 0, false, "" }, 0.6f, 0.8f },
    { "Tresillo Pair",    60, { 16, 0, 1, -12, 0.9f, 0.f, 0, 8, false, "X..X..X." },
                          true,  { 16, 0, 2, 0, 0.5f, 0.f, 0, 16, false, "",
                                   { "m..m..m...m..m..", ".m..m...m..m..m.", "..m...m...m...m.", "...m......m....." } } },
    { "Gate Runner",      0,  { 16, 0, 3, 0, 0.3f, 0.f, 0, 16, false, "X.oxX.oxX.oXX.ox" }, false, {}, 0.7f, 0.2f },
    { "Echo Steps",       0,  { 14, 0, 2, 0, 0.5f }, true, { 14, 0, 2, 12, 0.3f, 1.f, -1, 0, false, "" } },
    { "Twin Rain",        0,  { 16, 3, 3, 0, 0.35f }, true, { 17, 3, 3, 12, 0.35f }, 0.8f, 0.3f },
    { "Glass Cascade",    0,  { 18, 1, 4, 0, 0.8f }, true, { 14, 0, 1, -12, 1.f }, 0.65f, 0.25f },
    { "Night Drive",      55, { 16, 0, 1, -12, 0.5f, 0.f, 0, 16, false, "XxxxXxxxXxxxXxoX" }, true,
                              { 10, 2, 2, 0, 1.f }, 0.4f, 0.35f },
    { "Question, Answer", 0,  { 16, 0, 2, 0, 0.6f, 0.f, 0, 16, false, "XxxxxxxX........" },
                          true,  { 16, 1, 2, 12, 0.6f, 0.f, 0, 16, false, "........XxxxxxxX" } },
    { "Pad Breathing",    0,  { 7, 0, 2, 0, 1.f }, true, { 9, 1, 2, 12, 2.f }, 0.35f, 1.f },
    { "Doubled Dots",     0,  { 16, 0, 2, 0, 0.45f, 0.f, 0, 0, true }, true, { 12, 2, 1, 12, 0.6f } },
    { "Plain Single Arp", 0,  { 16 }, false },
};
constexpr int kNum = (int) (sizeof(presets) / sizeof(presets[0]));

void set(juce::AudioProcessorValueTreeState& s, const juce::String& id, float value) {
    if (auto* p = s.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(value));
}

void apply(juce::AudioProcessorValueTreeState& s, int index, const Arp& a, bool on, int low, int high) {
    auto id = [index](const char* n) { return ids::arp(index, n); };
    bool pattern = a.rows[0] != nullptr;
    const int steps = a.steps > 0 ? a.steps : 8;
    const int velocityLength = (int) std::strlen(a.velocity);
    set(s, id(ids::on), on ? 1.f : 0.f);
    set(s, id(ids::low), (float) low);
    set(s, id(ids::high), (float) high);
    set(s, id(ids::rate), (float) a.rate);
    set(s, id(ids::direction), (float) a.dir);
    set(s, id(ids::octaves), (float) a.octaves);
    set(s, id(ids::repeat), a.repeat ? 1.f : 0.f);
    set(s, id(ids::hold), 0.f);
    set(s, id(ids::stepsOn), a.steps > 0 ? 1.f : 0.f);
    set(s, id(ids::steps), (float) steps);
    set(s, id(ids::patternOn), pattern ? 1.f : 0.f);
    set(s, id(ids::velocityOn), velocityLength > 0 ? 1.f : 0.f);
    set(s, id(ids::shift), (float) a.shift);
    set(s, id(ids::transpose), (float) a.transpose);
    set(s, id(ids::gate), a.gate);
    set(s, id(ids::shuffle), a.shuffle);
    for (int i = 0; i < twin::kSteps; ++i) {
        const char v = velocityLength > 0 ? a.velocity[i % velocityLength] : 'x';
        set(s, ids::velocity(index, i), v == 'X' ? 124.f : v == 'o' ? 62.f : v == '.' ? 0.f : 100.f);
        int cells = 0;
        for (int row = 0; row < twin::kRows; ++row) {
            if (a.rows[row] == nullptr || i >= (int) std::strlen(a.rows[row])) continue;
            const char c = a.rows[row][i];
            cells = twin::withCell(cells, row, c == 'f' ? 3 : c == 'm' ? 2 : c == 's' ? 1 : 0);
        }
        if (!pattern) cells = i % 2 == 0 ? 2 : 0;      // a starting point if Pattern gets switched on
        set(s, ids::cells(index, i), (float) cells);
    }
}
}

int factory::size() { return kNum; }
juce::String factory::name(int i) { return i >= 0 && i < kNum ? presets[i].name : ""; }

void factory::load(juce::AudioProcessorValueTreeState& s, int index) {
    if (index < 0 || index >= kNum) return;
    const auto& p = presets[index];
    apply(s, 0, p.a, true, 0, p.split > 0 ? p.split - 1 : 127);
    apply(s, 1, p.b, p.bOn, p.split, 127);
    set(s, ids::synthTone, p.tone);
    set(s, ids::synthDecay, p.decay);
}
