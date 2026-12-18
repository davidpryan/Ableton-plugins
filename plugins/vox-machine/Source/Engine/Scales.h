// Shared with Ghost Voice (plugins/ghost-voice/Source/dsp), namespace renamed to vm::dsp.
#pragma once
#include <array>
#include <cmath>

namespace vm::dsp
{
struct Scale
{
    int numNotes;
    std::array<int, 12> semis; // ascending offsets from the key, first numNotes valid
};

// Order must match gv::scaleNames() in Parameters.h
inline const std::array<Scale, 11>& scaleTable()
{
    static const std::array<Scale, 11> t { {
        { 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } }, // Chromatic
        { 7,  { 0, 2, 4, 5, 7, 9, 11 } },                 // Major
        { 7,  { 0, 2, 3, 5, 7, 8, 10 } },                 // Natural minor
        { 7,  { 0, 2, 3, 5, 7, 8, 11 } },                 // Harmonic minor
        { 7,  { 0, 2, 3, 5, 7, 9, 10 } },                 // Dorian
        { 7,  { 0, 1, 3, 5, 7, 8, 10 } },                 // Phrygian
        { 7,  { 0, 2, 4, 6, 7, 9, 11 } },                 // Lydian
        { 7,  { 0, 2, 4, 5, 7, 9, 10 } },                 // Mixolydian
        { 5,  { 0, 2, 4, 7, 9 } },                        // Major pentatonic
        { 5,  { 0, 3, 5, 7, 10 } },                       // Minor pentatonic
        { 6,  { 0, 3, 5, 6, 7, 10 } },                    // Blues
    } };
    return t;
}

inline float hzToMidi (float hz) { return 69.0f + 12.0f * std::log2 (hz / 440.0f); }
inline float midiToHz (float m)  { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }

// Absolute MIDI note of scale degree 'degree' (can be negative / beyond one octave).
inline int degreeToMidi (int degree, int key, const Scale& s)
{
    int oct = (degree >= 0) ? degree / s.numNotes : -((-degree + s.numNotes - 1) / s.numNotes);
    int idx = degree - oct * s.numNotes;
    return key + 12 * oct + s.semis[(size_t) idx];
}

// Nearest scale degree (index, not MIDI) to a continuous MIDI pitch.
inline int nearestDegree (float midi, int key, const Scale& s)
{
    // Estimate then search neighbours
    float rel = midi - (float) key;
    int approx = (int) std::floor (rel / 12.0f * (float) s.numNotes);
    int best = approx;
    float bestDist = 1.0e9f;
    for (int d = approx - 2; d <= approx + 3; ++d)
    {
        float dist = std::abs ((float) degreeToMidi (d, key, s) - midi);
        if (dist < bestDist) { bestDist = dist; best = d; }
    }
    return best;
}

inline float quantizeToScale (float midi, int key, const Scale& s)
{
    return (float) degreeToMidi (nearestDegree (midi, key, s), key, s);
}
} // namespace vm::dsp
