#pragma once
// Eight-lane step sequencer locked to the host's beat position (or an internal clock).
#include "PadEngine.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace sm
{
constexpr int kMaxSteps = 32;

// Step velocities 0..127 (0 = off). Atomic so the editor can edit while the audio thread reads.
struct Pattern
{
    std::atomic<uint8_t> vel[kNumPads][kMaxSteps] {};
    std::atomic<int> length { 16 };

    void clear();
    void copyFrom(const Pattern& o);
    // One string per lane: 'X' = 127, 'x' = 100, 'o' = 70, '-' = 40, '.' = off.
    void setLane(int lane, const std::string& s);
    std::string laneString(int lane) const;
    bool isEmpty() const;
};

enum class StepRate : int { Eighth = 0, Sixteenth, ThirtySecond, SixteenthTriplet };
double stepBeats(StepRate r);

class Sequencer
{
public:
    struct Trigger { int offset; int pad; uint8_t velocity; int step; };

    void prepare(double sampleRate) { sr = sampleRate; reset(); }
    void reset() { lastEnd = -1.0; internalPpq = 0.0; }

    // ppqStart: beat position at the block start (host), bpm: tempo. Fills `out` (cleared first).
    // swing: 0..1 delays every second step by up to half a step.
    void process(double ppqStart, double bpm, int numSamples, const Pattern& pattern, StepRate rate,
                 float swing, std::vector<Trigger>& out, const bool* laneMute = nullptr);
    // Internal clock (standalone or when the host is stopped and Play is on).
    void processInternal(double bpm, int numSamples, const Pattern& pattern, StepRate rate,
                         float swing, std::vector<Trigger>& out, const bool* laneMute = nullptr);

    int currentStep() const { return curStep.load(); }
    void stop() { curStep.store(-1); lastEnd = -1.0; }

private:
    double sr = 48000.0, lastEnd = -1.0, internalPpq = 0.0;
    std::atomic<int> curStep { -1 };
};

// Writes the pattern as a Standard MIDI File (pads on notes 36..43), `bars` repeats.
std::vector<uint8_t> patternToMidiFile(const Pattern& p, StepRate rate, float swing, int repeats = 1);

// Pattern generator for the "Generate" button: role-aware densities for a few styles.
enum class PatternStyle : int { Trap = 0, House, TwoStep, BoomBap, Breaks, Sparse, Random, Count };
const char* patternStyleName(PatternStyle s);
// laneCategories[i] says what each pad holds, so kicks get kick patterns and so on.
void generatePattern(Pattern& p, PatternStyle style, const Category* laneCategories, uint32_t seed,
                     const bool* lockedLanes = nullptr, int onlyLane = -1);
} // namespace sm
