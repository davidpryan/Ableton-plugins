// Song Coach - topline coach and counterpoint checker (JUCE-free).
// Reads the rendered notes of a section (or any notes in beats) and reports, in plain English, how well the
// melody sits on the chords and how melody and bass move against each other.
#pragma once
#include <string>
#include <vector>
#include "Song.h"

namespace sc {

enum class Sev { Good = 0, Tip = 1, Warn = 2 };

struct Finding {
    Sev sev = Sev::Tip;
    double beat = -1.0;        // position in the analysed notes, -1 for "whole line"
    std::string title, text;
};

struct ToplineStats {
    int notes = 0;
    float strongChordTone = 0.f;   // share of strong-beat notes that are chord tones
    float inKey = 0.f;             // share of notes inside the key's scale
    int largestLeap = 0;           // semitones
    int unrecoveredLeaps = 0;
    int range = 0;                 // semitones, lowest to highest
    int longestRepeat = 0;         // same pitch in a row
    float motifRepeat = 0.f;       // 0..1, how much of the line repeats a rhythm or contour
    bool endsOnChordTone = false;
};

struct ToplineReport {
    int score = 0;                 // 0..100
    ToplineStats stats;
    std::vector<Finding> findings;
};

// `notes` may hold all parts; only PartMelody is judged, and PartChords supplies the harmony.
ToplineReport coachTopline(const SongSettings&, const std::vector<Note>& notes, double totalBeats);

struct CounterpointReport {
    int issues = 0;                // Warn findings
    int pairs = 0;                 // melody/bass moments compared
    std::vector<Finding> findings;
};

// Melody against bass: parallel and hidden fifths/octaves, voice crossing, strong-beat clashes, wide gaps.
CounterpointReport checkCounterpoint(const std::vector<Note>& notes, double totalBeats);

} // namespace sc
