#include "Presets.h"

namespace hm {

// Choice parameters use their index: mode 0 Pitch / 1 Beatbox / 2 Both; range 0 low / 1 mid / 2 high;
// key 0 = C .. 11 = B; scale 0 Chromatic, 1 Major, 2 Minor, 3 Dorian, 4 Mixolydian, 5 Harmonic minor,
// 6 Major pent, 7 Minor pent, 8 Blues; chord 0 single, 1 octaves, 2 power, 3 triad, 4 seventh;
// previewWave 0 saw, 1 square, 2 triangle, 3 sine.
const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Hum a melody", "Any voice, any key. Every note you hum comes out as it is sung.",
          { { "mode", 0 }, { "range", 1 }, { "scale", 0 }, { "stability", 0.5f }, { "minNote", 45 }, { "release", 60 },
            { "previewWave", 0 }, { "previewTone", 0.45f } } },
        { "Melody in C major", "Scale lock on: off-key notes snap to C major. Change the key to match your song.",
          { { "mode", 0 }, { "key", 0 }, { "scale", 1 }, { "stability", 0.55f } } },
        { "Bassline hum", "Low voice, one octave down, minor scale, punchy square bass.",
          { { "mode", 0 }, { "range", 0 }, { "octave", -1 }, { "scale", 2 }, { "key", 9 }, { "stability", 0.6f },
            { "minNote", 40 }, { "release", 50 }, { "previewWave", 1 }, { "previewTone", 0.25f }, { "previewGlide", 0.05f } } },
        { "Whistle lead", "Whistling sits about two octaves up, so this drops it back down and adds bends.",
          { { "mode", 0 }, { "range", 2 }, { "octave", -2 }, { "bend", 1 }, { "bendRange", 2 }, { "stability", 0.6f },
            { "previewWave", 3 }, { "previewGlide", 0.15f } } },
        { "Expressive lead", "Pitch bend follows your slides and vibrato; your level drives CC 11 (expression).",
          { { "mode", 0 }, { "bend", 1 }, { "bendRange", 2 }, { "cc", 1 }, { "ccNum", 11 }, { "stability", 0.7f },
            { "previewWave", 0 }, { "previewTone", 0.55f }, { "previewGlide", 0.2f } } },
        { "Chords from a hum", "Hum the top line of a progression and get diatonic triads in C major.",
          { { "mode", 0 }, { "scale", 1 }, { "chord", 3 }, { "stability", 0.8f }, { "minNote", 80 }, { "release", 120 },
            { "retrigger", 0 }, { "previewWave", 2 }, { "previewTone", 0.6f }, { "previewGlide", 0 } } },
        { "Safe pentatonic", "A minor pentatonic: nothing you hum can land on a wrong note.",
          { { "mode", 0 }, { "key", 9 }, { "scale", 7 }, { "stability", 0.6f } } },
        { "Fast riffs", "Short notes and quick changes for rhythmic riffs and arps.",
          { { "mode", 0 }, { "minNote", 22 }, { "release", 30 }, { "stability", 0.3f }, { "previewWave", 1 },
            { "previewTone", 0.5f }, { "previewGlide", 0 } } },
        { "Synth-pop octaves", "Major pentatonic with octave doubling for bright, glassy hooks.",
          { { "mode", 0 }, { "scale", 6 }, { "chord", 1 }, { "stability", 0.6f }, { "previewWave", 3 }, { "previewGlide", 0.05f } } },
        { "Beatbox kit", "Kick, snare and hat from your mouth on GM drum notes (36, 38, 42). Train each pad for best results.",
          { { "mode", 1 }, { "beatSens", 0.6f }, { "kickNote", 36 }, { "snareNote", 38 }, { "hatNote", 42 }, { "percNote", 39 },
            { "beatLen", 80 } } },
        { "Beatbox (Push / Drum Rack)", "Same kit mapped to the bottom row of an Ableton Drum Rack (C1, C#1, D1, D#1).",
          { { "mode", 1 }, { "kickNote", 36 }, { "snareNote", 37 }, { "hatNote", 38 }, { "percNote", 39 } } },
        { "Beatbox and melody", "Sing notes and beatbox in one take: pitched sounds become notes, noisy ones become drums.",
          { { "mode", 2 }, { "beatSens", 0.5f }, { "stability", 0.55f } } },
    };
    return p;
}

} // namespace hm
