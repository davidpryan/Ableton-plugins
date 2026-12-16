// Song Coach - the "coach" half of the engine (JUCE-free): key tracking, diatonic chord table, harmonic
// function, plain-English explanations, next-chord suggestions, progression report and the lesson texts.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Theory.h"

namespace sc {

// ---------------------------------------------------------------------------------------------
// Key tracker: a decaying pitch-class histogram fed from played notes (or an imported MIDI file).
class KeyTracker {
public:
    void reset() { h_.fill(0.f); }
    void noteOn(int note, int velocity);                         // adds a short burst of weight
    void hold(uint64_t lo, uint64_t hi, double seconds);          // adds weight for notes currently held (bit n of lo/hi = note n)
    void decay(double seconds);                                   // exponential decay, half life about 20 s
    void addWeighted(int pitchClass, float weight);               // for file analysis
    KeyGuess guess() const { return detectKey(h_); }
    const std::array<float, 12>& histogram() const { return h_; }
    void setHistogram(const std::array<float, 12>& h) { h_ = h; }
private:
    std::array<float, 12> h_ {};
};

// Audio key detection: feeds mono audio, finds spectral peaks every 4096 samples, folds them into pitch classes
// and adds them to a KeyTracker. Works for chords, bass and melodies; drums and noise mostly cancel out.
class ChromaAnalyzer {
public:
    ChromaAnalyzer();
    void prepare(double sampleRate);
    void reset();
    void process(const float* mono, int numSamples, KeyTracker& into);
    float level() const { return level_; }                   // rms of the last analysed window
    static constexpr int kSize = 8192, kHop = 4096;
private:
    void analyse(KeyTracker&);
    double sr_ = 44100.0;
    std::vector<float> ring_, window_, re_, im_;
    int fill_ = 0, sinceHop_ = 0;
    float level_ = 0.f;
};

// ---------------------------------------------------------------------------------------------
// Harmonic function of a chord root relative to the key.
enum class Function { Tonic = 0, Subdominant = 1, Dominant = 2, Colour = 3 };
Function functionOf(int rootOffset, int type, bool minorKey);
const char* functionName(Function);          // "Tonic", "Subdominant", "Dominant", "Colour"
const char* functionShort(Function);         // "T", "S", "D", "C"

struct DiatonicChord {
    int degree = 0;
    int rootOffset = 0;                      // semitones above the key root
    int type = 0;                            // chord type index (Theory.h)
    std::vector<int> intervals;              // from the root
    std::string roman, name;                 // "vi", "Am"
    Function fn = Function::Tonic;
};
// The seven chords of the key as triads (kind 0), 7ths (kind 1), 9ths (kind 2) and so on.
std::vector<DiatonicChord> keyChords(int keyRoot, int scaleIdx, int kind);

// Name of a chord given as (offset above the key root, type), e.g. "Am7".
std::string chordLabel(int keyRoot, int rootOffset, int type, bool flats);

// ---------------------------------------------------------------------------------------------
// Explanations
std::string explainChord(int keyRoot, int scaleIdx, int rootOffset, int type);
// Why the move `from -> to` works (cadence names, root motion).
std::string explainMove(int fromOffset, int fromType, int toOffset, int toType, bool minorKey);

struct Suggestion {
    int rootOffset = 0, type = 0;
    std::string roman, name, reason;
    int score = 0;
};
// Suggestions for what to play after the chord (offset, type). Best first.
std::vector<Suggestion> suggestChords(int keyRoot, int scaleIdx, int fromOffset, int fromType, int maxCount = 6);

// One line per observation about a progression: key fit, borrowed chords, cadence, repetition.
std::vector<std::string> progressionReport(int keyRoot, int scaleIdx, const std::vector<std::pair<int, int>>& chords);

// ---------------------------------------------------------------------------------------------
struct Lesson { const char* title; const char* body; };
int numLessons();
const Lesson& lesson(int idx);

} // namespace sc
