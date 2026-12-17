// Transcribe Lab - note names, chord types, key finding (JUCE-free).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace tl
{
inline const char* pcName (int pc, bool flats)
{
    static const char* s[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* f[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    pc = ((pc % 12) + 12) % 12;
    return flats ? f[pc] : s[pc];
}

inline std::string midiName (int midi, bool flats)   // middle C = C4 here (the note readout uses scientific pitch)
{
    return std::string (pcName (midi, flats)) + std::to_string (midi / 12 - 1);
}

// Chord types. Order is used in tests and the chart; only append.
struct ChordType { const char* symbol; int count; int iv[4]; float bias; };
inline const std::vector<ChordType>& chordTypes()
{
    static const std::vector<ChordType> t = {
        { "",     3, { 0, 4, 7 },      1.00f },
        { "m",    3, { 0, 3, 7 },      1.00f },
        { "7",    4, { 0, 4, 7, 10 },  0.965f },
        { "maj7", 4, { 0, 4, 7, 11 },  0.96f },
        { "m7",   4, { 0, 3, 7, 10 },  0.965f },
        { "sus4", 3, { 0, 5, 7 },      0.955f },
        { "sus2", 3, { 0, 2, 7 },      0.95f },
        { "dim",  3, { 0, 3, 6 },      0.95f },
        { "aug",  3, { 0, 4, 8 },      0.94f },
        { "m7b5", 4, { 0, 3, 6, 10 },  0.95f },
        { "5",    2, { 0, 7 },         0.93f },
    };
    return t;
}
inline int numChordTypes() { return (int) chordTypes().size(); }
inline bool chordHasPc (int root, int type, int pc)
{
    const auto& t = chordTypes()[(size_t) type];
    for (int i = 0; i < t.count; ++i) if ((root + t.iv[i]) % 12 == ((pc % 12) + 12) % 12) return true;
    return false;
}

// Major keys with flats: F Bb Eb Ab Db Gb. Minor keys with flats: D G C F Bb Eb.
inline bool keyUsesFlats (int root, bool minor)
{
    const int rel = minor ? (root + 3) % 12 : root;
    return rel == 5 || rel == 10 || rel == 3 || rel == 8 || rel == 1 || rel == 6;
}

inline std::string chordName (int root, int type, int bass, bool flats)
{
    if (root < 0) return "N.C.";
    std::string s = std::string (pcName (root, flats)) + chordTypes()[(size_t) type].symbol;
    if (bass >= 0 && bass != root) s += std::string ("/") + pcName (bass, flats);
    return s;
}

// Roman numeral of a chord in a key ("bVII", "ii", "V7").
inline std::string romanNumeral (int root, int type, int keyRoot, bool keyMinor)
{
    if (root < 0) return "";
    static const char* up[] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
    static const char* minorUp[] = { "I", "bII", "II", "III", "#III", "IV", "#IV", "V", "VI", "#VI", "VII", "#VII" };
    const int off = ((root - keyRoot) % 12 + 12) % 12;
    std::string r = keyMinor ? minorUp[off] : up[off];
    const auto& t = chordTypes()[(size_t) type];
    const bool lower = t.count >= 3 && t.iv[1] == 3;              // minor 3rd: m, m7, dim, m7b5
    if (lower) for (auto& c : r) c = (char) std::tolower ((unsigned char) c);
    std::string suf = t.symbol;
    if (type == 1) suf = "";
    else if (type == 4) suf = "7";
    else if (type == 7) suf = "o";
    else if (type == 9) suf = "o7";
    else if (type == 8) suf = "+";
    return r + suf;
}

struct KeyGuess { int root = 0; bool minor = false; float confidence = 0.f; bool valid = false; int root2 = 0; bool minor2 = false; };

// Krumhansl-Kessler profiles: correlation of a 12-bin chroma with every key (0-11 major, 12-23 minor).
inline std::array<float, 24> keyCorrelations (const std::array<float, 12>& h)
{
    static const float maj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float mnr[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    std::array<float, 24> out {};
    for (int m = 0; m < 2; ++m)
        for (int root = 0; root < 12; ++root)
        {
            const float* prof = m ? mnr : maj;
            float mx = 0, my = 0;
            for (int i = 0; i < 12; ++i) { mx += h[(size_t) ((i + root) % 12)]; my += prof[i]; }
            mx /= 12; my /= 12;
            float sxy = 0, sxx = 0, syy = 0;
            for (int i = 0; i < 12; ++i)
            {
                const float x = h[(size_t) ((i + root) % 12)] - mx, y = prof[i] - my;
                sxy += x * y; sxx += x * x; syy += y * y;
            }
            out[(size_t) (m * 12 + root)] = sxx > 0 && syy > 0 ? sxy / std::sqrt (sxx * syy) : 0.f;
        }
    return out;
}

// Picks the best of 24 key scores. minScore decides validity.
inline KeyGuess pickKey (const std::array<float, 24>& sc, float minScore, float spread)
{
    KeyGuess g;
    float best = -1e9f, second = -1e9f; int bi = 0, si = 0;
    for (int i = 0; i < 24; ++i)
    {
        if (sc[(size_t) i] > best) { second = best; si = bi; best = sc[(size_t) i]; bi = i; }
        else if (sc[(size_t) i] > second) { second = sc[(size_t) i]; si = i; }
    }
    g.root = bi % 12; g.minor = bi >= 12; g.root2 = si % 12; g.minor2 = si >= 12;
    g.valid = best > minScore;
    g.confidence = std::fmax (0.f, std::fmin (1.f, (best - second) * spread + 0.5f * best / (minScore > 0 ? minScore * 4 : 1)));
    return g;
}

inline KeyGuess detectKey (const std::array<float, 12>& h)
{
    float tot = 0; for (float v : h) tot += v;
    if (tot <= 1e-9f) return {};
    return pickKey (keyCorrelations (h), 0.2f, 5.f);
}

// 0 major-ish, 1 minor, 2 diminished, 3 neither (aug), 4 either (sus, power chord).
inline int chordQuality (int type)
{
    switch (type) { case 1: case 4: return 1; case 7: case 9: return 2; case 8: return 3; case 5: case 6: case 10: return 4; default: return 0; }
}

// How well a chord fits a key: 1 diatonic, plus a bonus for the tonic and the dominant.
inline float chordKeyFit (int root, int type, int keyRoot, bool minor)
{
    if (root < 0) return 0;
    const int off = ((root - keyRoot) % 12 + 12) % 12, q = chordQuality (type);
    // Allowed qualities per degree (bit 0 major, bit 1 minor, bit 2 dim).
    static const int majorKey[12] = { 1, 0, 2, 0, 2, 1, 0, 1, 0, 2, 0, 4 };
    static const int minorKey[12] = { 2, 0, 4, 1, 0, 2, 0, 3, 1, 0, 1, 4 };   // V may be major (harmonic minor)
    const int allowed = minor ? minorKey[off] : majorKey[off];
    bool ok = q == 4 ? allowed != 0 : q == 3 ? false : (allowed & (1 << q)) != 0;
    if (! ok) return 0;
    float f = 1.f;
    if (off == 0) f += 0.7f;
    else if (off == 7) f += 0.3f;
    return f;
}

inline std::string keyName (const KeyGuess& k)
{
    if (! k.valid) return "-";
    return std::string (pcName (k.root, keyUsesFlats (k.root, k.minor))) + (k.minor ? " minor" : " major");
}
} // namespace tl
