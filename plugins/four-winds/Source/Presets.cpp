// Factory content, written for Four Winds.
#include "Presets.h"
#include <initializer_list>

namespace fw {
namespace {

enum Rate { Half, DotQuarter, Quarter, DotEighth, QuarterT, Eighth, EighthT, Sixteenth, Shuffle, SixteenthT, ThirtySecond };
enum Scale { Major, Minor, Lydian, Mixolydian, Dorian, Phrygian, Locrian, HarmonicMinor, MelodicMinor,
             MajorPent, MinorPent, HemiPent, DimHW, DimWH, WholeTone, Blues };

// One line: rate, pattern steps, hits, velocity, note length, pitch vary, range up / down, offset.
struct L {
    Line v;
    L(int rate, int steps, int hits, int vel, float len, float pitch = 0.f, int up = 0, int down = 0, int offset = 0) {
        v.rate = rate; v.steps = steps; v.density = hits; v.velocity = vel; v.length = len;
        v.pitchVary = pitch; v.high = up; v.low = down; v.offset = offset;
    }
    L shift(int s) const { L c = *this; c.v.shift = s; return c; }
    L pat(float amount, float bias = 0.f) const { L c = *this; c.v.patVary = amount; c.v.bias = bias; return c; }
    L human(float vel, float len = 0.f) const { L c = *this; c.v.velVary = vel; c.v.lenVary = len; return c; }
    L spread(float s) const { L c = *this; c.v.spread = s; return c; }
};
L silent() { L l(Sixteenth, 16, 4, 100, 0.8f); l.v.on = false; return l; }

FactoryPreset make(const char* name, const char* cat, int base, int scale, int global, std::initializer_list<L> lines,
                   bool evolve = true, int output = 0, int variation = 1) {
    FactoryPreset p { name, cat, {} };
    Settings& s = p.settings;
    s.base = base; s.scale = scale; s.globalSteps = global; s.evolve = evolve; s.output = output; s.variation = variation;
    int i = 0;
    for (const auto& l : lines) if (i < kLines) s.line[(size_t) i++] = l.v;
    for (; i < kLines; ++i) s.line[(size_t) i] = silent().v;
    return p;
}

} // namespace

const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> all = {
        make("Init", "Start", 60, Minor, 16, { L(Quarter, 4, 4, 100, 0.8f), silent(), silent(), silent() }, false),
        make("Four Quarters of the Sky", "Start", 48, MinorPent, 32, {
            L(Quarter, 8, 3, 110, 0.9f, 0.3f, 7, 0),
            L(Eighth, 16, 5, 88, 0.7f, 0.7f, 12, 0, 12).human(0.2f),
            L(Sixteenth, 16, 7, 70, 0.5f, 0.8f, 12, 5, 24).pat(0.15f).human(0.3f),
            L(Half, 4, 2, 76, 1.f, 0.6f, 7, 5, 7) }),

        make("Porch Lantern", "Melodies", 60, MajorPent, 32, {
            L(Eighth, 16, 7, 100, 0.85f, 0.85f, 12, 5).human(0.15f).spread(0.3f),
            L(Quarter, 8, 3, 72, 1.f, 0.6f, 7, 7, -12) }, false, 0, 14),
        make("Paper Kite", "Melodies", 67, Dorian, 32, {
            L(Sixteenth, 16, 9, 96, 0.6f, 0.9f, 10, 4).pat(0.25f).human(0.2f, 0.2f).spread(0.25f) }, true, 3, 5),
        make("Question and Answer", "Melodies", 64, Minor, 32, {
            L(Eighth, 16, 6, 104, 0.8f, 0.8f, 12, 0).spread(0.3f),
            L(Eighth, 16, 5, 92, 0.8f, 0.8f, 7, 12).shift(4) }, false, 4, 27),
        make("Glass Ladder", "Melodies", 72, Lydian, 24, {
            L(EighthT, 12, 7, 90, 0.9f, 0.95f, 14, 0).human(0.25f),
            L(DotEighth, 8, 3, 66, 1.4f, 0.7f, 12, 0, -12) }, true, 0, 8),
        make("Night Market", "Melodies", 62, HarmonicMinor, 32, {
            L(Shuffle, 16, 8, 98, 0.55f, 0.85f, 12, 3).pat(0.2f, 0.3f).human(0.2f),
            L(Quarter, 8, 2, 80, 0.9f, 0.5f, 7, 0, -12) }, true, 0, 41),

        make("Low Tide Bass", "Bass", 36, Minor, 16, {
            L(Sixteenth, 16, 7, 108, 0.55f, 0.35f, 12, 0).human(0.15f).spread(0.9f) }, false, 3, 3),
        make("Two Boots", "Bass", 33, Blues, 32, {
            L(Eighth, 16, 9, 106, 0.6f, 0.55f, 10, 2).spread(0.35f),
            L(Sixteenth, 16, 3, 78, 0.3f, 0.3f, 12, 0, 12).shift(3) }, true, 4, 12),
        make("Rubber Stairs", "Bass", 31, Dorian, 24, {
            L(Sixteenth, 12, 5, 112, 0.7f, 0.7f, 12, 0).pat(0.3f).human(0.25f, 0.3f).spread(0.75f) }, true, 3, 9),

        make("Slow Harbour", "Chords", 48, Major, 32, {
            L(Half, 4, 2, 82, 2.f, 0.3f, 5, 0),
            L(Half, 4, 2, 70, 2.f, 0.6f, 4, 0, 7),
            L(Half, 4, 2, 68, 2.f, 0.6f, 4, 0, 16),
            L(Half, 4, 1, 60, 1.8f, 0.7f, 5, 0, 23).shift(2) }, true, 0, 6),
        make("Offbeat Organ", "Chords", 55, Mixolydian, 16, {
            L(Eighth, 8, 4, 92, 0.35f).shift(2),
            L(Eighth, 8, 4, 84, 0.35f, 0.3f, 3, 0, 4).shift(2),
            L(Eighth, 8, 4, 80, 0.35f, 0.3f, 3, 0, 7).shift(2),
            L(Quarter, 4, 4, 100, 0.7f, 0.25f, 7, 0, -12) }, false),
        make("Rain Chords", "Chords", 57, Minor, 32, {
            L(DotEighth, 16, 5, 74, 1.6f, 0.8f, 7, 0).human(0.25f),
            L(DotQuarter, 8, 3, 66, 1.6f, 0.8f, 7, 0, 7),
            L(Quarter, 8, 3, 58, 1.5f, 0.8f, 7, 0, 15).pat(0.2f) }, true, 0, 19),

        make("Clockwork Garden", "Polyrhythm", 60, MajorPent, 32, {
            L(Sixteenth, 3, 1, 100, 0.5f, 0.6f, 7, 0),
            L(Sixteenth, 5, 2, 86, 0.5f, 0.6f, 7, 0, 7),
            L(Sixteenth, 7, 3, 76, 0.5f, 0.6f, 7, 0, 12),
            L(Quarter, 4, 4, 96, 0.6f, 0.f, 0, 0, -24) }, false, 0, 2),
        make("Three Against Two", "Polyrhythm", 50, Dorian, 32, {
            L(EighthT, 12, 5, 100, 0.7f, 0.6f, 12, 0, 12),
            L(Eighth, 8, 5, 88, 0.6f, 0.4f, 7, 0),
            L(QuarterT, 6, 4, 72, 0.9f, 0.8f, 10, 0, 19) }, true, 0, 33),
        make("Gamelan Yard", "Polyrhythm", 57, HemiPent, 32, {
            L(Sixteenth, 16, 5, 96, 0.9f, 0.9f, 12, 0, 12),
            L(Sixteenth, 12, 5, 82, 0.9f, 0.9f, 12, 0, 24).shift(1),
            L(Eighth, 9, 4, 90, 1.2f, 0.7f, 7, 0),
            L(Half, 4, 2, 110, 1.5f, 0.f, 0, 0, -12) }, false, 0, 11),

        make("Kit Sketch", "Drum racks", 36, Minor, 16, {
            L(Quarter, 4, 4, 115, 0.3f),                       // pitches suit a drum rack from C1
            L(Eighth, 8, 2, 105, 0.3f, 0.f, 0, 0, 2).shift(4),
            L(Sixteenth, 16, 11, 76, 0.2f, 0.f, 0, 0, 6).pat(0.3f).human(0.35f),
            L(Sixteenth, 16, 3, 88, 0.2f, 0.f, 0, 0, 10).pat(0.4f, 0.2f).shift(3) }),
        make("Hand Drums", "Drum racks", 36, Minor, 24, {
            L(Sixteenth, 12, 5, 108, 0.3f, 0.4f, 2, 0).human(0.3f),
            L(Sixteenth, 8, 3, 90, 0.3f, 0.5f, 3, 0, 4).human(0.3f),
            L(EighthT, 12, 4, 78, 0.2f, 0.5f, 3, 0, 8).pat(0.3f) }, true, 0, 22),

        make("Weather Balloon", "Ambient", 60, Lydian, 32, {
            L(Half, 8, 3, 66, 1.9f, 0.9f, 14, 5).pat(0.4f).human(0.3f, 0.4f),
            L(DotQuarter, 8, 3, 54, 1.9f, 0.9f, 12, 0, 12).pat(0.4f),
            L(Quarter, 16, 3, 44, 2.f, 0.9f, 12, 0, 24).pat(0.5f) }, true, 0, 51),
        make("Lighthouse", "Ambient", 45, Phrygian, 32, {
            L(Half, 4, 1, 90, 2.f),
            L(DotEighth, 16, 4, 56, 1.8f, 0.9f, 12, 0, 24).pat(0.35f).human(0.3f) }, true, 0, 7),
        make("Snowfield", "Ambient", 72, WholeTone, 32, {
            L(Quarter, 7, 3, 52, 1.6f, 1.f, 12, 7).human(0.35f),
            L(QuarterT, 11, 4, 44, 1.6f, 1.f, 12, 0, -12).human(0.35f) }, true, 0, 16),

        make("Static Swarm", "Wild", 60, DimHW, 32, {
            L(ThirtySecond, 32, 11, 90, 0.5f, 1.f, 19, 7).pat(0.6f).human(0.4f, 0.5f).spread(0.55f),
            L(SixteenthT, 24, 7, 72, 0.4f, 1.f, 12, 12, -12).pat(0.5f, -0.3f) }, true, 0, 77),
        make("Broken Arcade", "Wild", 48, DimWH, 24, {
            L(Sixteenth, 16, 9, 104, 0.45f, 1.f, 24, 0).pat(0.5f).spread(0.85f),
            L(ThirtySecond, 16, 5, 80, 0.4f, 0.8f, 12, 0, 24).pat(0.7f) }, true, 3, 64),
        make("Hailstorm", "Wild", 65, Blues, 16, {
            L(SixteenthT, 24, 13, 86, 0.6f, 1.f, 12, 12).human(0.5f),
            L(Sixteenth, 16, 3, 118, 0.5f, 0.6f, 7, 0, -24) }, true, 0, 90),
    };
    return all;
}

} // namespace fw
