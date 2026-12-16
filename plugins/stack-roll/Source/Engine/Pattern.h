#pragma once
// JUCE-free pattern data model shared by the engine, the processor and the UI.
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace stackroll
{
constexpr int kMaxTracks = 4;
constexpr int kTicksPerQuarter = 24;                 // 1/16 note = 6 ticks, 1/32 = 3 ticks
constexpr int kTicksPerBar = kTicksPerQuarter * 4;   // 4/4 only
constexpr int kMaxBars = 8;

struct Note
{
    int track = 0;   // 0..3
    int start = 0;   // ticks from pattern start
    int len = 6;     // ticks
    int pitch = 60;  // MIDI note number
    bool operator== (const Note& o) const { return track == o.track && start == o.start && len == o.len && pitch == o.pitch; }
};

class Pattern
{
public:
    int bars = 2;
    std::vector<Note> notes;

    int lengthTicks() const { return bars * kTicksPerBar; }

    // Adds a note, clipped to the pattern, and removes same-track same-pitch notes it would overlap.
    // Returns the index of the new note.
    int addNote (Note n)
    {
        n.track = std::clamp (n.track, 0, kMaxTracks - 1);
        n.pitch = std::clamp (n.pitch, 0, 127);
        n.start = std::clamp (n.start, 0, lengthTicks() - 1);
        n.len = std::clamp (n.len, 1, lengthTicks() - n.start);
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& o)
                     { return o.track == n.track && o.pitch == n.pitch && o.start < n.start + n.len && n.start < o.start + o.len; }),
                     notes.end());
        notes.push_back (n);
        return (int) notes.size() - 1;
    }

    int findNote (int track, int pitch, int tick) const
    {
        for (int i = (int) notes.size() - 1; i >= 0; --i)
        {
            const auto& n = notes[(size_t) i];
            if (n.track == track && n.pitch == pitch && tick >= n.start && tick < n.start + n.len)
                return i;
        }
        return -1;
    }

    void setBars (int newBars)
    {
        bars = std::clamp (newBars, 1, kMaxBars);
        const int L = lengthTicks();
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return n.start >= L; }), notes.end());
        for (auto& n : notes) n.len = std::min (n.len, L - n.start);
    }

    void clearTrack (int track)
    {
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return n.track == track; }), notes.end());
    }

    // "track,start,len,pitch;..."
    std::string serialise() const
    {
        std::ostringstream o;
        for (const auto& n : notes) o << n.track << ',' << n.start << ',' << n.len << ',' << n.pitch << ';';
        return o.str();
    }

    void parse (const std::string& s)
    {
        notes.clear();
        std::istringstream in (s);
        std::string item;
        while (std::getline (in, item, ';'))
        {
            Note n; int f[4] = { 0, 0, 1, 60 }; int idx = 0; std::istringstream is (item); std::string tok;
            while (idx < 4 && std::getline (is, tok, ',')) f[idx++] = std::atoi (tok.c_str());
            if (idx < 4) continue;
            n.track = f[0]; n.start = f[1]; n.len = f[2]; n.pitch = f[3];
            if (n.track < 0 || n.track >= kMaxTracks || n.start < 0 || n.start >= lengthTicks()) continue;
            addNote (n);
        }
    }
};
} // namespace stackroll
