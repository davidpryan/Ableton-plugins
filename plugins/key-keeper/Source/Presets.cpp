#include "Presets.h"
#include "Params.h"
#include "Engine/KeyEngine.h"
#include <initializer_list>

namespace factory {
namespace {
using kk::bits;
// Scales by index in kk::kScales; -1 uses the preset's own notes.
struct Spec {
    const char* name;
    int key, scale, correct, chords, notes, inversion, voicing, octUp, octDown, colour;
    float added;
    uint16_t custom;
};
constexpr uint16_t kMajor = bits(0, 2, 4, 5, 7, 9, 11);
const Spec specs[] = {
    //  name                  key sc  fix ch  n inv vo  up dn col  added custom
    { "Stay In C",             0,  0,  0, 0, 3, 0, 0,  0, 0, 0,  0.85f, kMajor },
    { "Black Keys Off",        9,  1,  0, 0, 3, 0, 0,  0, 0, 0,  0.85f, kMajor },
    { "Wrong Notes Mute",      0,  0,  3, 0, 3, 0, 0,  0, 0, 0,  0.85f, kMajor },
    { "One Finger Triads",     0,  0,  0, 1, 3, 0, 0,  0, 0, 0,  0.85f, kMajor },
    { "Minor Triads",          9,  1,  0, 1, 3, 0, 0,  0, 0, 0,  0.85f, kMajor },
    { "Porch Sevenths",        7,  0,  0, 1, 4, 0, 0,  0, 0, 0,  0.80f, kMajor },
    { "Late Night Ninths",     3,  0,  0, 1, 4, 0, 1,  0, 0, 1,  0.70f, kMajor },
    { "Dorian Keys",           2,  4,  0, 1, 4, 0, 0,  0, 0, 0,  0.75f, kMajor },
    { "Lydian Glass",          5,  6,  0, 1, 3, 0, 1,  1, 0, 1,  0.65f, kMajor },
    { "Wide Pads",             0,  0,  0, 1, 4, 0, 3,  0, 0, 0,  0.75f, kMajor },
    { "Cinema Low End",        2,  1,  0, 1, 3, 0, 1,  0, 1, 0,  0.90f, kMajor },
    { "Drop Two Comping",     10,  0,  0, 1, 4, 0, 2,  0, 0, 0,  0.80f, kMajor },
    { "First Inversion",       0,  0,  0, 1, 3, 1, 0,  0, 0, 0,  0.85f, kMajor },
    { "Five Note Wash",        4,  1,  0, 1, 5, 0, 1,  0, 0, 0,  0.60f, kMajor },
    { "Harmonic Drama",        9,  2,  0, 1, 3, 0, 0,  1, 0, 0,  0.85f, kMajor },
    { "Desert Fifths",         4,  9,  0, 1, 3, 0, 1,  0, 1, 0,  0.80f, kMajor },
    { "Pentatonic Stacks",     0, 12,  0, 1, 3, 0, 0,  0, 0, 0,  0.80f, kMajor },
    { "Blues Lead Guard",      4, 14,  0, 0, 3, 0, 0,  0, 0, 0,  0.85f, kMajor },
    { "Hirajoshi Garden",      4, 16,  0, 1, 3, 0, 1,  0, 0, 0,  0.70f, kMajor },
    { "Whole Tone Dream",      0, 18,  0, 1, 3, 0, 1,  1, 0, 0,  0.65f, kMajor },
    { "Power Fifths (custom)", 0, -1,  0, 1, 3, 0, 0,  0, 0, 0,  0.95f, bits(0, 7) },
    { "Drone Root (custom)",   2, -1,  0, 1, 3, 0, 1,  0, 1, 0,  0.80f, bits(0) },
    { "Quartal Haze (custom)", 0, -1,  0, 1, 3, 0, 0,  0, 0, 0,  0.75f, bits(0, 2, 5, 7, 10) },
    { "Octave Doubler",        0,  0,  0, 1, 1, 0, 0,  1, 1, 0,  0.80f, kMajor },
};
constexpr int num = (int) (sizeof(specs) / sizeof(specs[0]));
}

int size() { return num; }
juce::String name(int i) { return i >= 0 && i < num ? specs[i].name : ""; }

void load(juce::AudioProcessorValueTreeState& s, int i) {
    if (i < 0 || i >= num) return;
    const auto& p = specs[i];
    auto set = [&](const juce::String& id, float v) {
        if (auto* param = s.getParameter(id)) {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->convertTo0to1(v));
            param->endChangeGesture();
        }
    };
    set(ids::on, 1);
    set(ids::key, (float) p.key);
    set(ids::scale, (float) (p.scale < 0 ? kk::kCustom : p.scale));
    for (int b = 0; b < 12; ++b) set(ids::custom(b), (float) ((p.custom >> b) & 1));
    set(ids::correct, (float) p.correct);
    set(ids::chords, (float) p.chords);
    set(ids::notes, (float) p.notes);
    set(ids::inversion, (float) p.inversion);
    set(ids::voicing, (float) p.voicing);
    set(ids::octUp, (float) p.octUp);
    set(ids::octDown, (float) p.octDown);
    set(ids::colour, (float) p.colour);
    set(ids::added, p.added);
    for (auto* id : { ids::alter, ids::sus, ids::reach }) set(id, 0);
}
}
