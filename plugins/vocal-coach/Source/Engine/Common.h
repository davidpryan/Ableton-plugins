// Vocal Coach - shared helpers (JUCE-free so the engine can be unit tested on its own).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace vc {

inline float freqToMidi(float hz) { return 69.0f + 12.0f * std::log2(hz / 440.0f); }
inline float midiToFreq(float m) { return 440.0f * std::pow(2.0f, (m - 69.0f) / 12.0f); }
inline float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1e-9f)); }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }

inline const char* noteName(int note)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((note % 12) + 12) % 12];
}
// "A4" style label (MIDI 69 = A4).
inline std::string noteLabel(int note) { return std::string(noteName(note)) + std::to_string(note / 12 - 1); }

// Signed pitch error in semitones. With octaveTolerant, singing the target an octave (or two) away counts as right,
// so a low voice can follow a high reference and the other way round.
inline float pitchError(float sungMidi, float targetMidi, bool octaveTolerant)
{
    float e = sungMidi - targetMidi;
    if (octaveTolerant) e -= 12.f * std::round(e / 12.f);
    return e;
}

} // namespace vc
