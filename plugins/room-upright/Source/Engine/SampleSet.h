// User multisamples: file-name parsing and key/velocity mapping. Pure C++.
#pragma once
#include <array>
#include <string>
#include <vector>

namespace ru
{
struct SampleNameInfo
{
    bool ok = false;     // a root note was found
    int root = 60;       // MIDI note (C4 = 60)
    int layer = 0;       // raw velocity tag: v-number, dynamic mark rank, or 0 if none
    bool release = false;
};

// Reads a sample file name such as "Upright_C4_v3.wav", "piano-F#2-mf", "60_pp", "rel_A3".
// Note names use C4 = MIDI 60; flats (Db, Eb) and sharps (C#, Cs) both work; a bare
// number 0..127 is taken as a MIDI note when no note name is present.
SampleNameInfo parseSampleName(const std::string& fileName);

struct SampleZone
{
    int root = 60;
    int layer = 0;   // index after sorting the raw tags (0 = softest)
    bool release = false;
    double sampleRate = 44100;
    std::vector<float> left, right; // right empty for mono files
    std::string name;
    int frames() const { return (int) left.size(); }
};

class SampleSet
{
public:
    std::string folder;
    std::vector<SampleZone> zones;
    int numLayers = 0;

    // Call once after filling zones (raw layer tags in zone.layer). Sorts tags into layers
    // and builds the per-note lookup. Returns the number of playable zones.
    int build();

    // Zone for a note and a 0..1 velocity, or -1.
    int zoneFor(int note, float velocity) const;
    // Release zone for a note, or -1.
    int releaseZoneFor(int note) const;
    bool empty() const { return numLayers == 0; }

private:
    std::vector<std::array<int, 128>> map;  // [layer][note] -> zone index
    std::array<int, 128> relMap {};
};
} // namespace ru
