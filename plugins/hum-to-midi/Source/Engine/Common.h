// Hum to MIDI - shared engine types (JUCE-free so the engine can be unit tested on its own).
#pragma once
#include <algorithm>
#include <array>
#include <initializer_list>
#include <cmath>
#include <cstdint>
#include <vector>

namespace hm {

// A MIDI event produced by the engine, timestamped by its sample offset in the current block.
struct Event {
    enum Type : uint8_t { NoteOn, NoteOff, PitchBend, CC };
    Type type = NoteOn;
    int offset = 0;        // sample index inside the block
    int channel = 1;       // 1..16
    int data1 = 0;         // note number / CC number / unused for bend
    int data2 = 0;         // velocity / CC value / bend 0..16383
    int drum = -1;         // beatbox class for drum notes (used by the preview synth), -1 = pitched
};

using EventList = std::vector<Event>;

enum class Scale : int {
    Chromatic = 0, Major, Minor, Dorian, Mixolydian, HarmonicMinor, MajorPentatonic, MinorPentatonic, Blues,
    NumScales
};

inline const char* scaleName(int s)
{
    static const char* n[] = { "Chromatic", "Major", "Minor", "Dorian", "Mixolydian", "Harmonic minor",
                               "Major pentatonic", "Minor pentatonic", "Blues" };
    return (s >= 0 && s < (int) Scale::NumScales) ? n[s] : "?";
}

// 12-bit mask of the pitch classes in a scale, relative to its root.
inline uint16_t scaleMask(Scale s)
{
    auto m = [](std::initializer_list<int> iv) { uint16_t r = 0; for (int i : iv) r |= (uint16_t) (1u << i); return r; };
    switch (s) {
        case Scale::Chromatic:       return 0x0fff;
        case Scale::Major:           return m({ 0, 2, 4, 5, 7, 9, 11 });
        case Scale::Minor:           return m({ 0, 2, 3, 5, 7, 8, 10 });
        case Scale::Dorian:          return m({ 0, 2, 3, 5, 7, 9, 10 });
        case Scale::Mixolydian:      return m({ 0, 2, 4, 5, 7, 9, 10 });
        case Scale::HarmonicMinor:   return m({ 0, 2, 3, 5, 7, 8, 11 });
        case Scale::MajorPentatonic: return m({ 0, 2, 4, 7, 9 });
        case Scale::MinorPentatonic: return m({ 0, 3, 5, 7, 10 });
        case Scale::Blues:           return m({ 0, 3, 5, 6, 7, 10 });
        default:                     return 0x0fff;
    }
}

inline bool inScale(int note, int key, Scale s)
{
    const int pc = ((note - key) % 12 + 12) % 12;
    return (scaleMask(s) >> pc) & 1u;
}

// Nearest MIDI note to a fractional pitch that lies in the scale. Ties go down.
inline int quantizeToScale(float midi, int key, Scale s)
{
    const int base = (int) std::floor(midi + 0.5f);
    int best = base;
    float bestD = 1e9f;
    for (int d = -6; d <= 6; ++d) {
        const int n = base + d;
        if (!inScale(n, key, s)) continue;
        const float dist = std::abs(midi - (float) n);
        if (dist < bestD - 1e-4f) { bestD = dist; best = n; }
    }
    return best;
}

// The note `steps` scale degrees above `note` (note is assumed to be in the scale).
inline int scaleStep(int note, int steps, int key, Scale s)
{
    int n = note;
    for (int i = 0; i < steps; ++i) {
        ++n;
        int guard = 0;
        while (!inScale(n, key, s) && guard++ < 12) ++n;
    }
    return n;
}

inline float freqToMidi(float hz) { return 69.0f + 12.0f * std::log2(hz / 440.0f); }
inline float midiToFreq(float m) { return 440.0f * std::pow(2.0f, (m - 69.0f) / 12.0f); }
inline float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1e-9f)); }

inline const char* noteName(int note)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((note % 12) + 12) % 12];
}

} // namespace hm
