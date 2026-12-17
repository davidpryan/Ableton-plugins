// JUCE-free music theory for Keys and Frets Tutor: scales and modes, spelling, circle of fifths,
// chord naming, Roman numerals, key finding and the fretboard tunings.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace kft
{
inline int mod12 (int x) { return ((x % 12) + 12) % 12; }

struct ScaleDef { const char* name; std::vector<int> steps; };

inline const std::vector<ScaleDef>& scales()
{
    static const std::vector<ScaleDef> s = {
        { "Major (Ionian)",     { 0, 2, 4, 5, 7, 9, 11 } },
        { "Dorian",             { 0, 2, 3, 5, 7, 9, 10 } },
        { "Phrygian",           { 0, 1, 3, 5, 7, 8, 10 } },
        { "Lydian",             { 0, 2, 4, 6, 7, 9, 11 } },
        { "Mixolydian",         { 0, 2, 4, 5, 7, 9, 10 } },
        { "Natural Minor",      { 0, 2, 3, 5, 7, 8, 10 } },
        { "Locrian",            { 0, 1, 3, 5, 6, 8, 10 } },
        { "Harmonic Minor",     { 0, 2, 3, 5, 7, 8, 11 } },
        { "Melodic Minor",      { 0, 2, 3, 5, 7, 9, 11 } },
        { "Phrygian Dominant",  { 0, 1, 4, 5, 7, 8, 10 } },
        { "Major Pentatonic",   { 0, 2, 4, 7, 9 } },
        { "Minor Pentatonic",   { 0, 3, 5, 7, 10 } },
        { "Blues",              { 0, 3, 5, 6, 7, 10 } },
        { "Whole Tone",         { 0, 2, 4, 6, 8, 10 } },
        { "Diminished (W-H)",   { 0, 2, 3, 5, 6, 8, 9, 11 } },
    };
    return s;
}
inline int numScales() { return (int) scales().size(); }
inline bool isMinorish (int scale)   // minor third above the root
{
    const auto& st = scales()[(size_t) scale].steps;
    return std::find (st.begin(), st.end(), 3) != st.end();
}

// ---- note names ----
inline const int naturalPc[7] = { 0, 2, 4, 5, 7, 9, 11 };
inline char letterChar (int l) { return "CDEFGAB"[((l % 7) + 7) % 7]; }

inline std::string accString (int a) { return a > 0 ? std::string ((size_t) a, '#') : std::string ((size_t) -a, 'b'); }

struct Spelled { int letter, acc; };
inline Spelled spellPc (int pc, bool flats)
{
    static const int sl[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }, sa[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
    static const int fl[12] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 }, fa[12] = { 0, -1, 0, -1, 0, 0, -1, 0, -1, 0, -1, 0 };
    pc = mod12 (pc);
    return flats ? Spelled { fl[pc], fa[pc] } : Spelled { sl[pc], sa[pc] };
}
inline std::string spellName (Spelled s) { return std::string (1, letterChar (s.letter)) + accString (s.acc); }
inline std::string noteName (int pc, bool flats) { return spellName (spellPc (pc, flats)); }
inline std::string noteNameBoth (int pc)   // "F#/Gb" for black keys
{
    auto a = noteName (pc, false), b = noteName (pc, true);
    return a == b ? a : a + "/" + b;
}
inline std::string midiName (int midi, bool flats = false) { return noteName (midi, flats) + std::to_string (midi / 12 - 1); }

// Which spelling suits a key: F, Bb, Eb, Ab, Db major and D, G, C, F, Bb, Eb minor use flats.
inline bool keyPrefersFlats (int rootPc, bool minor)
{
    rootPc = mod12 (rootPc);
    if (! minor) return rootPc == 5 || rootPc == 10 || rootPc == 3 || rootPc == 8 || rootPc == 1;
    return rootPc == 2 || rootPc == 7 || rootPc == 0 || rootPc == 5 || rootPc == 10 || rootPc == 3;
}

// Spelled scale notes (heptatonic scales use each letter once).
inline std::vector<std::string> spellScale (int root, int scale)
{
    const auto& st = scales()[(size_t) scale].steps;
    const bool flats = keyPrefersFlats (root, isMinorish (scale));
    std::vector<std::string> out;
    if (st.size() == 7)
    {
        const int rl = spellPc (root, flats).letter;
        for (size_t i = 0; i < 7; ++i)
        {
            const int l = (rl + (int) i) % 7, pc = mod12 (root + st[i]);
            int d = mod12 (pc - naturalPc[l]); if (d > 6) d -= 12;
            out.push_back (spellName ({ l, d }));
        }
    }
    else for (int s : st) out.push_back (noteName (root + s, flats));
    return out;
}
inline std::vector<int> scalePcs (int root, int scale)
{
    std::vector<int> v;
    for (int s : scales()[(size_t) scale].steps) v.push_back (mod12 (root + s));
    return v;
}
inline bool inScale (int pc, int root, int scale)
{
    for (int s : scales()[(size_t) scale].steps) if (mod12 (root + s) == mod12 (pc)) return true;
    return false;
}
inline int degreeOf (int pc, int root, int scale)   // 0-based degree or -1
{
    const auto& st = scales()[(size_t) scale].steps;
    for (size_t i = 0; i < st.size(); ++i) if (mod12 (root + st[i]) == mod12 (pc)) return (int) i;
    return -1;
}

// ---- circle of fifths ----
// Position p = 0..11 clockwise from C: major tonic pc = 7p mod 12. Signed key signature: +sharps / -flats.
inline int circleMajorPc (int pos) { return mod12 (pos * 7); }
inline int circlePosOfMajor (int pc) { return mod12 (pc * 7); }
inline int circleMinorPc (int pos) { return mod12 (circleMajorPc (pos) + 9); }
inline int signedAccidentals (int pos) { pos = mod12 (pos); return pos <= 6 ? pos : pos - 12; }   // F#/Gb counts as 6 sharps
inline std::string circleMajorLabel (int pos)
{
    static const char* n[12] = { "C", "G", "D", "A", "E", "B", "F#/Gb", "Db", "Ab", "Eb", "Bb", "F" };
    return n[mod12 (pos)];
}
inline std::string circleMinorLabel (int pos)
{
    static const char* n[12] = { "Am", "Em", "Bm", "F#m", "C#m", "G#m", "D#m/Ebm", "Bbm", "Fm", "Cm", "Gm", "Dm" };
    return n[mod12 (pos)];
}
inline std::string keySigText (int signedAcc)
{
    static const char* sh[7] = { "F#", "C#", "G#", "D#", "A#", "E#", "B#" };
    static const char* fl[7] = { "Bb", "Eb", "Ab", "Db", "Gb", "Cb", "Fb" };
    if (signedAcc == 0) return "no sharps or flats";
    std::string s = std::to_string (std::abs (signedAcc)) + (signedAcc > 0 ? (signedAcc == 1 ? " sharp: " : " sharps: ") : (signedAcc == -1 ? " flat: " : " flats: "));
    for (int i = 0; i < std::abs (signedAcc); ++i) s += std::string (i ? " " : "") + (signedAcc > 0 ? sh[i] : fl[i]);
    return s;
}
// Letter indices (C=0..B=6) altered by a key signature, in order.
inline int sigLetter (bool sharp, int i)
{
    static const int sh[7] = { 3, 0, 4, 1, 5, 2, 6 }, fl[7] = { 6, 2, 5, 1, 4, 0, 3 };
    return sharp ? sh[i] : fl[i];
}
inline int sigAlteration (int signedAcc, int letter)   // +1, -1 or 0
{
    for (int i = 0; i < std::abs (signedAcc); ++i)
        if (sigLetter (signedAcc > 0, i) == letter) return signedAcc > 0 ? 1 : -1;
    return 0;
}

// ---- chords ----
struct ChordType { const char* suffix; std::vector<int> iv; };
inline const std::vector<ChordType>& chordTypes()
{
    static const std::vector<ChordType> c = {
        { "", { 0, 4, 7 } }, { "m", { 0, 3, 7 } }, { "dim", { 0, 3, 6 } }, { "aug", { 0, 4, 8 } },
        { "7", { 0, 4, 7, 10 } }, { "maj7", { 0, 4, 7, 11 } }, { "m7", { 0, 3, 7, 10 } }, { "m7b5", { 0, 3, 6, 10 } },
        { "dim7", { 0, 3, 6, 9 } }, { "mMaj7", { 0, 3, 7, 11 } }, { "6", { 0, 4, 7, 9 } }, { "m6", { 0, 3, 7, 9 } },
        { "sus2", { 0, 2, 7 } }, { "sus4", { 0, 5, 7 } }, { "add9", { 0, 2, 4, 7 } }, { "9", { 0, 2, 4, 7, 10 } },
        { "5", { 0, 7 } },
    };
    return c;
}
struct ChordInfo { bool valid = false; int root = 0, bass = 0, type = 0; };
inline ChordInfo detectChord (const std::vector<int>& midis)
{
    ChordInfo r;
    if (midis.size() < 2) return r;
    int bass = 999; unsigned mask = 0;
    for (int m : midis) { bass = std::min (bass, m); mask |= 1u << mod12 (m); }
    if ((mask & (mask - 1)) == 0) return r;     // fewer than two distinct pitch classes
    int bestScore = -1;
    for (int root = 0; root < 12; ++root)
    {
        if (! (mask & (1u << root))) continue;
        unsigned rel = 0;
        for (int pc = 0; pc < 12; ++pc) if (mask & (1u << pc)) rel |= 1u << mod12 (pc - root);
        for (size_t t = 0; t < chordTypes().size(); ++t)
        {
            unsigned tm = 0; for (int i : chordTypes()[t].iv) tm |= 1u << i;
            if (tm != rel) continue;
            const int score = (root == mod12 (bass) ? 10 : 0);   // earlier types win ties
            if (score > bestScore) { bestScore = score; r = { true, root, mod12 (bass), (int) t }; }
        }
    }
    return r;
}
inline std::string chordName (const ChordInfo& c, bool flats)
{
    if (! c.valid) return "";
    std::string s = noteName (c.root, flats) + chordTypes()[(size_t) c.type].suffix;
    if (c.bass != c.root) s += "/" + noteName (c.bass, flats);
    return s;
}
// Roman numeral of a chord in a 7-note key ("" if the root is not a scale degree).
inline std::string romanNumeral (const ChordInfo& c, int keyRoot, int scale)
{
    if (! c.valid || scales()[(size_t) scale].steps.size() != 7) return "";
    const int d = degreeOf (c.root, keyRoot, scale);
    if (d < 0) return "";
    static const char* rn[7] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    std::string s = rn[d];
    const std::string suf = chordTypes()[(size_t) c.type].suffix;
    const bool minorQ = (! suf.empty() && suf[0] == 'm' && suf.rfind ("maj", 0) != 0);
    const bool lower = minorQ || suf.rfind ("dim", 0) == 0;
    if (lower) for (auto& ch : s) ch = (char) std::tolower ((unsigned char) ch);
    if (suf == "dim") s += "o"; else if (suf == "aug") s += "+"; else if (suf == "m7b5") s += "7b5";
    else if (suf == "dim7") s += "o7";
    else if (minorQ) { if (suf != "m") s += suf.substr (1); }
    else s += suf;
    return s;
}

// ---- key finder (Krumhansl-Schmuckler on a decaying pitch-class histogram) ----
struct KeyGuess { bool valid = false; int root = 0; bool minor = false; double r = 0; };
struct KeyFinder
{
    std::array<double, 12> h {};
    double total = 0;
    void noteOn (int midi) { for (auto& x : h) x *= 0.96; h[(size_t) mod12 (midi)] += 1.0; total = total * 0.96 + 1.0; }
    void reset() { h.fill (0.0); total = 0; }
    KeyGuess detect() const
    {
        KeyGuess g;
        if (total < 5.0) return g;
        static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double min[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        double mh = 0; for (double x : h) mh += x; mh /= 12;
        double best = -2;
        for (int mi = 0; mi < 2; ++mi)
        {
            const double* p = mi ? min : maj;
            double mp = 0; for (int i = 0; i < 12; ++i) mp += p[i]; mp /= 12;
            for (int root = 0; root < 12; ++root)
            {
                double num = 0, dh = 0, dp = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const double a = h[(size_t) mod12 (root + i)] - mh, b = p[i] - mp;
                    num += a * b; dh += a * a; dp += b * b;
                }
                const double r = dh > 0 && dp > 0 ? num / std::sqrt (dh * dp) : 0;
                if (r > best) { best = r; g = { true, root, mi == 1, r }; }
            }
        }
        return g;
    }
};

// ---- fretboard tunings, string 1 (thinnest, drawn on top) first ----
struct Tuning { const char* name; std::vector<int> strings; };
inline const std::vector<Tuning>& tunings()
{
    static const std::vector<Tuning> t = {
        { "Guitar (EADGBE)",   { 64, 59, 55, 50, 45, 40 } },
        { "Guitar Drop D",     { 64, 59, 55, 50, 45, 38 } },
        { "Guitar DADGAD",     { 62, 57, 55, 50, 45, 38 } },
        { "Guitar Open G",     { 62, 59, 55, 50, 43, 38 } },
        { "Bass (EADG)",       { 43, 38, 33, 28 } },
        { "Ukulele (GCEA)",    { 69, 64, 60, 67 } },
    };
    return t;
}
constexpr int NumFrets = 15;
inline int fretPitch (int tuning, int string, int fret) { return tunings()[(size_t) tuning].strings[(size_t) string] + fret; }
}
