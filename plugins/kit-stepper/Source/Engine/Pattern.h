// Patterns, the 4 x 8 pattern bank, pattern tools and MIDI file export. Pure C++.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ks
{
constexpr int kChannels = 10;
constexpr int kMaxSteps = 64;
constexpr int kBanks = 4;
constexpr int kPatternsPerBank = 8;
constexpr int kPatterns = kBanks * kPatternsPerBank;

// A step cell: low two bits = strength (0 off, 1 soft, 2 medium, 3 hard), bit 2 = flam.
enum : uint8_t { kOff = 0, kSoft = 1, kMedium = 2, kHard = 3, kFlam = 4 };
inline int strengthOf(uint8_t c) { return c & 3; }
inline bool flamOf(uint8_t c) { return (c & kFlam) != 0; }
inline int velocityFor(int strength) { return strength >= 3 ? 127 : (strength == 2 ? 90 : (strength == 1 ? 48 : 0)); }

constexpr int kNumResolutions = 9;
const char* resolutionName(int i);
double resolutionQuarters(int i);      // step length in quarter notes
constexpr int kDefaultResolution = 4;  // 1/16

struct Pattern
{
    int length = 16;
    int resolution = kDefaultResolution;
    bool shuffle = false;
    std::array<std::array<uint8_t, kMaxSteps>, kChannels> cells {};

    bool isEmpty() const;
    bool operator==(const Pattern& o) const;
};

using Bank = std::array<Pattern, kPatterns>;

std::string patternName(int index); // "A1" .. "D8"
std::string encodeBank(const Bank&);
bool decodeBank(const std::string&, Bank&);

// Delay of step number `k` (counted from the start of the song) behind the straight grid, in quarters.
double shuffleDelay(long long k, double stepQuarters, bool shuffle, double amount);

// ---- tools; they only touch steps inside the pattern length ----
void clearPattern(Pattern&);
void clearChannel(Pattern&, int channel);
void shiftChannel(Pattern&, int channel, int by);
void shiftPattern(Pattern&, int by);
void randomizeChannel(Pattern&, int channel, uint32_t seed);
void randomizePattern(Pattern&, uint32_t seed);
void alterPattern(Pattern&, uint32_t seed); // same hits per channel, moved around
void doublePattern(Pattern&);               // repeat the pattern into twice the length

struct ExportSettings
{
    std::array<int, kChannels> note {};
    std::array<bool, kChannels> audible {};
    double shuffleAmount = 0.0;
    double flamMs = 25.0;
    double bpm = 120.0;
    int midiChannel = 1;
};
std::vector<uint8_t> exportMidiFile(const Pattern&, const ExportSettings&);
} // namespace ks
