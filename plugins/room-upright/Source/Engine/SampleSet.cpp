#include "SampleSet.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>

namespace ru
{
namespace
{
std::vector<std::string> tokens(const std::string& s)
{
    std::vector<std::string> out;
    std::string cur;
    for (char ch : s)
    {
        const unsigned char c = (unsigned char) ch;
        if (std::isalnum(c) || c == '#')
            cur += (char) std::tolower(c);
        else if (c == '-' )
        {
            // keep a minus only when it starts an octave number (e.g. "c-1")
            const bool noteStart = (cur.size() == 1 && cur[0] >= 'a' && cur[0] <= 'g')
                || (cur.size() == 2 && cur[0] >= 'a' && cur[0] <= 'g' && (cur[1] == '#' || cur[1] == 's' || cur[1] == 'b'));
            if (noteStart)
                cur += '-';
            else { if (!cur.empty()) out.push_back(cur); cur.clear(); }
        }
        else { if (!cur.empty()) out.push_back(cur); cur.clear(); }
    }
    if (!cur.empty()) out.push_back(cur);
    // split a token like "c4v3" or "c#4vel2" into note and velocity parts
    std::vector<std::string> split;
    for (auto& t : out)
    {
        size_t p = t.find('v', 1);
        if (p != std::string::npos && p + 1 < t.size() && std::isdigit((unsigned char) t[p - 1]))
        {
            split.push_back(t.substr(0, p));
            split.push_back(t.substr(p));
        }
        else split.push_back(t);
    }
    return split;
}

bool allDigits(const std::string& s, size_t from = 0)
{
    if (from >= s.size()) return false;
    for (size_t i = from; i < s.size(); ++i) if (!std::isdigit((unsigned char) s[i])) return false;
    return true;
}

// "c4", "f#2", "db5", "cs3", "a-1", "bb0"
bool parseNote(const std::string& t, int& midi)
{
    if (t.size() < 2 || t.size() > 4) return false;
    static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 }; // a b c d e f g
    const char n = t[0];
    if (n < 'a' || n > 'g') return false;
    int semis = base[n - 'a'];
    size_t i = 1;
    if (i < t.size() && (t[i] == '#' || t[i] == 's')) { ++semis; ++i; }
    else if (i + 1 < t.size() && t[i] == 'b' && (std::isdigit((unsigned char) t[i + 1]) || t[i + 1] == '-')) { --semis; ++i; }
    bool neg = false;
    if (i < t.size() && t[i] == '-') { neg = true; ++i; }
    if (!allDigits(t, i) || t.size() - i != 1) return false;
    const int oct = (t[i] - '0') * (neg ? -1 : 1);
    midi = (oct + 1) * 12 + semis;
    return midi >= 0 && midi <= 127;
}

int dynamicRank(const std::string& t)
{
    static const char* marks[] = { "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" };
    for (int i = 0; i < 8; ++i) if (t == marks[i]) return i + 1;
    return 0;
}
} // namespace

SampleNameInfo parseSampleName(const std::string& fileName)
{
    std::string base = fileName;
    const size_t slash = base.find_last_of("/\\");
    if (slash != std::string::npos) base = base.substr(slash + 1);
    const size_t dot = base.find_last_of('.');
    if (dot != std::string::npos && dot > 0) base = base.substr(0, dot);

    SampleNameInfo info;
    int numberNote = -1;
    for (const auto& t : tokens(base))
    {
        int midi = 0;
        if (t == "rel" || t == "release" || t == "rls") { info.release = true; continue; }
        if (!info.ok && parseNote(t, midi)) { info.ok = true; info.root = midi; continue; }
        if (t.size() >= 2 && t[0] == 'v' && allDigits(t, 1)) { info.layer = 100 + std::atoi(t.c_str() + 1); continue; }
        if (t.size() >= 4 && t.compare(0, 3, "vel") == 0 && allDigits(t, 3)) { info.layer = 100 + std::atoi(t.c_str() + 3); continue; }
        if (const int r = dynamicRank(t)) { info.layer = r; continue; }
        if (numberNote < 0 && allDigits(t) && t.size() <= 3)
        {
            const int v = std::atoi(t.c_str());
            if (v >= 0 && v <= 127) numberNote = v;
        }
    }
    if (!info.ok && numberNote >= 0) { info.ok = true; info.root = numberNote; }
    return info;
}

int SampleSet::build()
{
    std::set<int> tags;
    for (const auto& z : zones) if (!z.release && z.frames() > 0) tags.insert(z.layer);
    std::vector<int> sorted(tags.begin(), tags.end());
    numLayers = (int) sorted.size();
    for (auto& z : zones)
    {
        if (z.release) { z.layer = 0; continue; }
        z.layer = (int) (std::lower_bound(sorted.begin(), sorted.end(), z.layer) - sorted.begin());
    }

    map.assign((size_t) numLayers, {});
    int playable = 0;
    for (int L = 0; L < numLayers; ++L)
        for (int n = 0; n < 128; ++n)
        {
            int best = -1, bestDist = 1 << 20;
            for (size_t i = 0; i < zones.size(); ++i)
            {
                const auto& z = zones[i];
                if (z.release || z.layer != L || z.frames() == 0) continue;
                // prefer samples at or below the note (pitching up sounds more natural for short ranges)
                const int d = std::abs(z.root - n) * 2 + (z.root > n ? 1 : 0);
                if (d < bestDist) { bestDist = d; best = (int) i; }
            }
            map[(size_t) L][(size_t) n] = best;
        }
    for (int n = 0; n < 128; ++n)
    {
        int best = -1, bestDist = 1 << 20;
        for (size_t i = 0; i < zones.size(); ++i)
        {
            const auto& z = zones[i];
            if (!z.release || z.frames() == 0) continue;
            const int d = std::abs(z.root - n);
            if (d < bestDist) { bestDist = d; best = (int) i; }
        }
        relMap[(size_t) n] = best;
    }
    for (const auto& z : zones) if (!z.release && z.frames() > 0) ++playable;
    return playable;
}

int SampleSet::zoneFor(int note, float velocity) const
{
    if (numLayers == 0 || note < 0 || note > 127) return -1;
    int L = (int) (std::min(0.9999f, std::max(0.0f, velocity)) * (float) numLayers);
    L = std::min(numLayers - 1, std::max(0, L));
    return map[(size_t) L][(size_t) note];
}

int SampleSet::releaseZoneFor(int note) const
{
    if (note < 0 || note > 127) return -1;
    return relMap[(size_t) note];
}
} // namespace ru
