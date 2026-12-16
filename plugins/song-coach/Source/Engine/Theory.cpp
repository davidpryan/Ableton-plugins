#include "Theory.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace sc {

namespace {
const ScaleDef kScales[] = {
    { "Major",            7, { 0, 2, 4, 5, 7, 9, 11 } },
    { "Natural Minor",    7, { 0, 2, 3, 5, 7, 8, 10 } },
    { "Harmonic Minor",   7, { 0, 2, 3, 5, 7, 8, 11 } },
    { "Melodic Minor",    7, { 0, 2, 3, 5, 7, 9, 11 } },
    { "Dorian",           7, { 0, 2, 3, 5, 7, 9, 10 } },
    { "Phrygian",         7, { 0, 1, 3, 5, 7, 8, 10 } },
    { "Lydian",           7, { 0, 2, 4, 6, 7, 9, 11 } },
    { "Mixolydian",       7, { 0, 2, 4, 5, 7, 9, 10 } },
    { "Locrian",          7, { 0, 1, 3, 5, 6, 8, 10 } },
    { "Major Pentatonic", 5, { 0, 2, 4, 7, 9 } },
    { "Minor Pentatonic", 5, { 0, 3, 5, 7, 10 } },
    { "Blues",            6, { 0, 3, 5, 6, 7, 10 } },
    { "Whole Tone",       6, { 0, 2, 4, 6, 8, 10 } },
    { "Harmonic Major",   7, { 0, 2, 4, 5, 7, 8, 11 } },
    { "Phrygian Dominant",7, { 0, 1, 4, 5, 7, 8, 10 } },
    { "Hungarian Minor",  7, { 0, 2, 3, 6, 7, 8, 11 } },
    { "Chromatic",       12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
};

// intervals may exceed 12 (extensions); names are for display, symbols for chord names
const ChordTypeDef kTypes[] = {
    { "Major",          "",        3, { 0, 4, 7 } },
    { "Minor",          "m",       3, { 0, 3, 7 } },
    { "Diminished",     "dim",     3, { 0, 3, 6 } },
    { "Augmented",      "aug",     3, { 0, 4, 8 } },
    { "Suspended 2nd",  "sus2",    3, { 0, 2, 7 } },
    { "Suspended 4th",  "sus4",    3, { 0, 5, 7 } },
    { "Power chord",    "5",       2, { 0, 7 } },
    { "Major 7th",      "maj7",    4, { 0, 4, 7, 11 } },
    { "Dominant 7th",   "7",       4, { 0, 4, 7, 10 } },
    { "Minor 7th",      "m7",      4, { 0, 3, 7, 10 } },
    { "Minor major 7th","m(maj7)", 4, { 0, 3, 7, 11 } },
    { "Half-diminished","m7b5",    4, { 0, 3, 6, 10 } },
    { "Diminished 7th", "dim7",    4, { 0, 3, 6, 9 } },
    { "Major 6th",      "6",       4, { 0, 4, 7, 9 } },
    { "Minor 6th",      "m6",      4, { 0, 3, 7, 9 } },
    { "Add 9",          "add9",    4, { 0, 4, 7, 14 } },
    { "Minor add 9",    "m(add9)", 4, { 0, 3, 7, 14 } },
    { "Major 9th",      "maj9",    5, { 0, 4, 7, 11, 14 } },
    { "Dominant 9th",   "9",       5, { 0, 4, 7, 10, 14 } },
    { "Minor 9th",      "m9",      5, { 0, 3, 7, 10, 14 } },
    { "6/9",            "6/9",     5, { 0, 4, 7, 9, 14 } },
    { "Major 7 #11",    "maj7#11", 5, { 0, 4, 7, 11, 18 } },
    { "7 sus 4",        "7sus4",   4, { 0, 5, 7, 10 } },
    { "7 flat 9",       "7b9",     5, { 0, 4, 7, 10, 13 } },
    { "7 sharp 9",      "7#9",     5, { 0, 4, 7, 10, 15 } },
    { "7 sharp 11",     "7#11",    5, { 0, 4, 7, 10, 18 } },
    { "Dominant 11th",  "11",      6, { 0, 4, 7, 10, 14, 17 } },
    { "Minor 11th",     "m11",     6, { 0, 3, 7, 10, 14, 17 } },
    { "Dominant 13th",  "13",      6, { 0, 4, 7, 10, 14, 21 } },
    { "Major 13th",     "maj13",   6, { 0, 4, 7, 11, 14, 21 } },
    { "7 sharp 5",      "7#5",     4, { 0, 4, 8, 10 } },
    { "9 sus 4",        "9sus4",   5, { 0, 5, 7, 10, 14 } },
};
const char* kRomanSuffix[] = { "", "", "\xC2\xB0", "+", "sus2", "sus4", "5", "maj7", "7", "7", "(maj7)", "\xC3\xB8" "7", "\xC2\xB0" "7",
                               "6", "6", "add9", "add9", "maj9", "9", "9", "6/9", "maj7#11", "7sus4", "7b9", "7#9", "7#11",
                               "11", "11", "13", "maj13", "7#5", "9sus4" };
const bool kMinorQuality[] = { false, true, true, false, false, false, false, false, false, true, true, true, true,
                               false, true, false, true, false, false, true, false, false, false, false, false, false,
                               false, true, false, false, false, false };

int mask(const ChordTypeDef& t) { int m = 0; for (int i = 0; i < t.count; ++i) m |= 1 << (t.iv[i] % 12); return m; }
int rot(int m, int by) { by = ((by % 12) + 12) % 12; return ((m >> by) | (m << (12 - by))) & 0xFFF; }

uint32_t xorshift(uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
float rand01(uint32_t& s) { return (float) (xorshift(s) & 0xFFFFFF) / 16777216.f; }
} // namespace

int numScales() { return (int) (sizeof(kScales) / sizeof(kScales[0])); }
const ScaleDef& scaleDef(int i) { return kScales[std::clamp(i, 0, numScales() - 1)]; }

std::array<int, 7> chordScale(int idx) {
    const auto& s = scaleDef(idx);
    if (s.count == 7) { std::array<int, 7> a; for (int i = 0; i < 7; ++i) a[(size_t) i] = s.steps[i]; return a; }
    if (idx == 10 || idx == 11) return chordScale(1);     // minor pentatonic / blues -> natural minor
    return chordScale(0);                                  // major pent, whole tone, chromatic -> major
}
bool scaleIsMinorish(int idx) { return chordScale(idx)[2] == 3; }

bool inScale(int pc, int root, int idx) {
    const auto& s = scaleDef(idx);
    const int rel = (((pc - root) % 12) + 12) % 12;
    for (int i = 0; i < s.count; ++i) if (s.steps[i] == rel) return true;
    return false;
}
int snapToScale(int note, int root, int idx) {
    for (int d = 0; d < 7; ++d) {
        if (note - d >= 0 && inScale((note - d) % 12, root, idx)) return note - d;
        if (note + d <= 127 && inScale((note + d) % 12, root, idx)) return note + d;
    }
    return note;
}

int numChordTypes() { return (int) (sizeof(kTypes) / sizeof(kTypes[0])); }
const ChordTypeDef& chordType(int i) { return kTypes[std::clamp(i, 0, numChordTypes() - 1)]; }

Identified identifyIntervals(const std::vector<int>& iv, int rootPc) {
    Identified r; r.rootPc = ((rootPc % 12) + 12) % 12; r.bassPc = r.rootPc;
    int m = 0; for (int v : iv) m |= 1 << (((v % 12) + 12) % 12);
    for (int t = 0; t < numChordTypes(); ++t) if (mask(kTypes[t]) == m) { r.found = true; r.type = t; return r; }
    return r;
}

Identified identifyChord(const std::vector<int>& notes) {
    Identified r;
    if (notes.size() < 2) return r;
    std::vector<int> sorted = notes; std::sort(sorted.begin(), sorted.end());
    const int bass = sorted.front() % 12;
    int m = 0; for (int n : sorted) m |= 1 << (n % 12);
    std::vector<int> cands { bass };
    for (int n : sorted) if (std::find(cands.begin(), cands.end(), n % 12) == cands.end()) cands.push_back(n % 12);
    for (int c : cands) {
        const int rel = rot(m, c);
        for (int t = 0; t < numChordTypes(); ++t)
            if (mask(kTypes[t]) == rel) { r.found = true; r.rootPc = c; r.type = t; r.bassPc = bass; r.slash = c != bass; return r; }
    }
    r.bassPc = bass; r.rootPc = bass;
    return r;
}

const char* pcName(int pc, bool flats) {
    static const char* sharp[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* flat[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    pc = ((pc % 12) + 12) % 12;
    return flats ? flat[pc] : sharp[pc];
}
bool keyUsesFlats(int root, int scale) {
    int major = scaleIsMinorish(scale) ? (root + 3) % 12 : root % 12;
    return major == 5 || major == 10 || major == 3 || major == 8 || major == 1 || major == 6;
}
std::string chordName(const Identified& id, bool flats) {
    if (!id.found) return "?";
    std::string s = pcName(id.rootPc, flats); s += chordType(id.type).symbol;
    if (id.slash) { s += "/"; s += pcName(id.bassPc, flats); }
    return s;
}
std::string chordNameFromNotes(const std::vector<int>& notes, bool flats) {
    if (notes.empty()) return "";
    if (notes.size() == 1) return pcName(notes[0] % 12, flats);
    return chordName(identifyChord(notes), flats);
}
std::string noteNameMidi(int midi, bool flats) {
    return std::string(pcName(midi % 12, flats)) + std::to_string(midi / 12 - 2);
}

std::string romanNumeral(int rootPc, int type, int keyRoot) {
    static const char* names[] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
    const int off = (((rootPc - keyRoot) % 12) + 12) % 12;
    std::string s = names[off];
    type = std::clamp(type, 0, numChordTypes() - 1);
    if (kMinorQuality[type]) for (auto& c : s) if (c != 'b' && c != '#') c = (char) std::tolower((unsigned char) c);
    return s + kRomanSuffix[type];
}

// ---------------------------------------------------------------------------------------------
int numChordKinds() { return 10; }
const char* chordKindName(int k) {
    static const char* n[] = { "Triads", "7ths", "9ths", "11ths", "13ths", "Sus2", "Sus4", "Add9", "6ths", "Power" };
    return n[std::clamp(k, 0, 9)];
}
int diatonicRootOffset(int scale, int degree) { return chordScale(scale)[(size_t) (((degree % 7) + 7) % 7)]; }

std::vector<int> diatonicIntervals(int scale, int degree, int kind) {
    const auto s = chordScale(scale);
    degree = ((degree % 7) + 7) % 7;
    auto at = [&](int k) { return s[(size_t) ((degree + k) % 7)] + 12 * ((degree + k) / 7) - s[(size_t) degree]; };
    std::vector<int> steps;
    switch (std::clamp(kind, 0, 9)) {
        case 0: steps = { 0, 2, 4 }; break;
        case 1: steps = { 0, 2, 4, 6 }; break;
        case 2: steps = { 0, 2, 4, 6, 8 }; break;
        case 3: steps = { 0, 2, 4, 6, 8, 10 }; break;
        case 4: steps = { 0, 2, 4, 6, 8, 10, 12 }; break;
        case 5: steps = { 0, 1, 4 }; break;
        case 6: steps = { 0, 3, 4 }; break;
        case 7: steps = { 0, 2, 4, 8 }; break;
        case 8: steps = { 0, 2, 4, 5 }; break;
        default: return { 0, 7, 12 };
    }
    std::vector<int> out;
    for (int k : steps) out.push_back(at(k));
    std::sort(out.begin(), out.end());
    return out;
}

KeyChord chordForKeyPc(int pc, int scale, int kind) {
    KeyChord kc;
    pc = ((pc % 12) + 12) % 12;
    static const int whiteDegree[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    if (whiteDegree[pc] >= 0) {
        kc.rootOffset = diatonicRootOffset(scale, whiteDegree[pc]);
        kc.iv = diatonicIntervals(scale, whiteDegree[pc], kind);
        return kc;
    }
    kc.rootOffset = pc;   // black keys: bII, bIII, #IV, bVI, bVII relative to the key root (kept as semitones)
    const bool ext = kind == 1 || kind == 2 || kind == 3 || kind == 4;
    switch (pc) {
        case 1: case 3: case 8:   kc.iv = ext ? (kind >= 2 ? std::vector<int>{ 0, 4, 7, 11, 14 } : std::vector<int>{ 0, 4, 7, 11 }) : std::vector<int>{ 0, 4, 7 }; break;
        case 10:                  kc.iv = ext ? (kind >= 2 ? std::vector<int>{ 0, 4, 7, 10, 14 } : std::vector<int>{ 0, 4, 7, 10 }) : std::vector<int>{ 0, 4, 7 }; break;
        default:                  kc.iv = ext ? std::vector<int>{ 0, 3, 6, 10 } : std::vector<int>{ 0, 3, 6 }; break;
    }
    return kc;
}

// ---------------------------------------------------------------------------------------------
int numSpreads() { return 5; }
const char* spreadName(int i) { static const char* n[] = { "Close", "Open", "Drop 2", "Drop 3", "Doubled" }; return n[std::clamp(i, 0, 4)]; }
int numBassModes() { return 4; }
const char* bassName(int i) { static const char* n[] = { "Off", "Root -1", "Root -2", "Root+5th" }; return n[std::clamp(i, 0, 3)]; }

std::vector<int> voiceChord(const std::vector<int>& intervals, int rootNote, const VoicingOpts& o) {
    std::vector<int> n;
    for (int v : intervals) n.push_back(rootNote + v);
    if (n.empty()) return n;
    std::sort(n.begin(), n.end());
    for (int i = 0; i < o.inversion; ++i) { n.front() += 12; std::sort(n.begin(), n.end()); }
    for (int i = 0; i < -o.inversion; ++i) { n.back() -= 12; std::sort(n.begin(), n.end()); }
    const size_t sz = n.size();
    switch (o.spread) {
        case 1: if (sz > 2) { for (size_t i = 1; i < sz; i += 2) n[i] += 12; } break;
        case 2: if (sz >= 3) n[sz - 2] -= 12; break;
        case 3: if (sz >= 4) n[sz - 3] -= 12; break;
        case 4: n.push_back(n.front() + 12); break;
        default: break;
    }
    std::sort(n.begin(), n.end());
    // bass note below the chord (based on the chord root, not the inversion)
    switch (o.bass) {
        case 1: n.insert(n.begin(), rootNote - 12); break;
        case 2: n.insert(n.begin(), rootNote - 24); break;
        case 3: n.insert(n.begin(), rootNote - 17); n.insert(n.begin(), rootNote - 24); break;
        default: break;
    }
    for (auto& x : n) x += 12 * o.octave;
    for (auto& x : n) { while (x < 0) x += 12; while (x > 127) x -= 12; }
    std::sort(n.begin(), n.end());
    n.erase(std::unique(n.begin(), n.end()), n.end());
    return n;
}

std::vector<int> voiceLead(const std::vector<int>& prev, std::vector<int> cand) {
    if (prev.empty() || cand.empty()) return cand;
    std::sort(cand.begin(), cand.end());
    auto cost = [&](const std::vector<int>& v) {
        double c = 0;
        for (int x : v) { int best = 999; for (int p : prev) best = std::min(best, std::abs(x - p)); c += best; }
        double avgV = 0, avgP = 0; for (int x : v) avgV += x; for (int p : prev) avgP += p;
        avgV /= (double) v.size(); avgP /= (double) prev.size();
        return c + 0.5 * std::abs(avgV - avgP);
    };
    std::vector<int> best = cand; double bestCost = 1e9;
    for (int shift = -12; shift <= 12; shift += 12)
        for (int inv = -3; inv <= 3; ++inv) {
            std::vector<int> v = cand;
            for (int i = 0; i < inv; ++i) { v.front() += 12; std::sort(v.begin(), v.end()); }
            for (int i = 0; i < -inv; ++i) { v.back() -= 12; std::sort(v.begin(), v.end()); }
            for (auto& x : v) x += shift;
            if (v.front() < 28 || v.back() > 100) continue;
            const double c = cost(v) + std::abs(inv) * 0.01 + std::abs(shift) * 0.001;
            if (c < bestCost) { bestCost = c; best = v; }
        }
    return best;
}

int placeRoot(int rootPc, int low) {
    const int d = (((rootPc - low) % 12) + 12) % 12;
    return low + d;
}

// ---------------------------------------------------------------------------------------------
KeyGuess detectKey(const std::array<float, 12>& h) {
    static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double min[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    KeyGuess g;
    double sum = 0; for (float v : h) sum += v;
    if (sum < 2.0) return g;
    const double mh = sum / 12.0;
    double bestR = -2; int bestRoot = 0; bool bestMinor = false;
    for (int minor = 0; minor < 2; ++minor) {
        const double* prof = minor ? min : maj;
        double pm = 0; for (int i = 0; i < 12; ++i) pm += prof[i]; pm /= 12.0;
        for (int root = 0; root < 12; ++root) {
            double num = 0, dx = 0, dy = 0;
            for (int i = 0; i < 12; ++i) {
                const double x = h[(size_t) ((root + i) % 12)] - mh, y = prof[i] - pm;
                num += x * y; dx += x * x; dy += y * y;
            }
            const double r = (dx > 0 && dy > 0) ? num / std::sqrt(dx * dy) : 0;
            if (r > bestR) { bestR = r; bestRoot = root; bestMinor = minor == 1; }
        }
    }
    g.valid = true; g.rootPc = bestRoot; g.minor = bestMinor;
    g.confidence = (float) std::clamp(bestR, 0.0, 1.0);
    return g;
}

// ---------------------------------------------------------------------------------------------
bool parseNumeral(const std::string& tok, int& off, int& type, bool minorKey) {
    size_t i = 0; int acc = 0;
    while (i < tok.size() && (tok[i] == 'b' || tok[i] == '#')) { acc += tok[i] == '#' ? 1 : -1; ++i; }
    size_t j = i;
    while (j < tok.size() && std::strchr("IViv", tok[j])) ++j;
    if (j == i) return false;
    std::string rn = tok.substr(i, j - i);
    const bool upper = std::isupper((unsigned char) rn[0]) != 0;
    for (auto& c : rn) c = (char) std::toupper((unsigned char) c);
    static const char* names[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    static const int offs[] = { 0, 2, 4, 5, 7, 9, 11 };
    int deg = -1; for (int k = 0; k < 7; ++k) if (rn == names[k]) deg = k;
    if (deg < 0) return false;
    if (minorKey && acc == 0 && upper && (deg == 2 || deg == 5 || deg == 6)) acc = -1;
    off = ((offs[deg] + acc) % 12 + 12) % 12;
    const std::string s = tok.substr(j);
    auto is = [&](const char* x) { return s == x; };
    if (s.empty()) type = upper ? 0 : 1;
    else if (is("dim") || is("\xC2\xB0")) type = 2;
    else if (is("dim7") || is("\xC2\xB0" "7")) type = 12;
    else if (is("\xC3\xB8") || is("\xC3\xB8" "7") || is("m7b5")) type = 11;
    else if (is("+") || is("aug")) type = 3;
    else if (is("7")) type = upper ? 8 : 9;
    else if (is("maj7")) type = upper ? 7 : 10;
    else if (is("9")) type = upper ? 18 : 19;
    else if (is("maj9")) type = 17;
    else if (is("add9")) type = upper ? 15 : 16;
    else if (is("6")) type = upper ? 13 : 14;
    else if (is("69") || is("6/9")) type = 20;
    else if (is("sus4")) type = 5;
    else if (is("sus2")) type = 4;
    else if (is("7sus4")) type = 22;
    else if (is("9sus4")) type = 31;
    else if (is("5")) type = 6;
    else if (is("11")) type = upper ? 26 : 27;
    else if (is("13")) type = 28;
    else if (is("maj13")) type = 29;
    else if (is("7b9")) type = 23;
    else if (is("7#9")) type = 24;
    else if (is("7#11")) type = 25;
    else if (is("maj7#11")) type = 21;
    else if (is("7#5")) type = 30;
    else return false;
    return true;
}

namespace {
struct GenreDef { const char* name; std::vector<const char*> major, minor; };
const std::vector<GenreDef>& genres() {
    static const std::vector<GenreDef> g = {
        { "Any (random walk)", {}, {} },
        { "Pop", { "I V vi IV", "vi IV I V", "I vi IV V", "I IV vi V" }, { "i VI III VII", "i VII VI VII", "i iv VII III", "i VI iv V" } },
        { "Rock", { "I IV V IV", "I bVII IV I", "I IV bVII IV", "I V IV I" }, { "i bVII bVI bVII", "i iv v i", "i bVI bVII i", "i iv bVII bIII" } },
        { "Jazz", { "ii7 V7 Imaj7 vi7", "Imaj7 vi7 ii7 V7", "iii7 vi7 ii7 V7", "Imaj7 IVmaj7 iii7 vi7 ii7 V7 Imaj7 V7" },
                  { "i7 iv7 bVII7 bIIImaj7", "i7 bVImaj7 ii\xC3\xB8 V7", "ii\xC3\xB8 V7 i7 i7", "i7 iv7 V7 i7" } },
        { "EDM", { "vi IV I V", "I V vi IV", "vi V IV V", "I vi IV V" }, { "i VI III VII", "i VII VI V", "i VI VII i", "i III VII VI" } },
        { "Lo-Fi", { "Imaj7 vi7 ii7 V7", "IVmaj7 iii7 vi7 ii7", "Imaj9 IVmaj9 iii7 vi7", "ii7 V7 Imaj7 vi7" },
                   { "i7 bVImaj7 bIIImaj7 bVII7", "i9 iv7 bVII7 bIIImaj7", "i7 v7 bVImaj7 bVII7", "iv7 bVII7 bIIImaj7 bVImaj7" } },
        { "R&B / Soul", { "Imaj7 iii7 IVmaj7 V7sus4", "IVmaj7 V7 iii7 vi7", "ii9 V9 Imaj9 vi9", "Imaj9 IVmaj9 iii7 vi7" },
                        { "i9 iv9 bVII9 bIIImaj7", "i7 bVImaj7 iv7 bVII7", "i7 iv7 bVImaj7 V7", "bVImaj7 bVII7 i7 i7" } },
        { "Cinematic", { "I V vi iii IV I IV V", "I iii vi IV", "I bVII bVI V", "I bVI bVII I" }, { "i VI iv V", "i bII i V", "i iv bVI V", "i bVII bVI V" } },
        { "Dark / Trap", { "I bIII bVI bVII", "vi bVII I V", "I bVII bVI V", "I iv I V" }, { "i bII i bVII", "i bVI v bVII", "i iv i V", "i bVI bVII v" } },
        { "Gospel", { "I IV I V7", "I I7 IV iv", "Imaj7 vi7 ii7 V7sus4", "IV iv I V7" }, { "i iv i V7", "i7 iv7 i7 V7", "i bVII bVI V7", "i VI iv V7" } },
    };
    return g;
}

struct Trans { const char* from; std::vector<std::pair<const char*, int>> to; };
const std::vector<Trans>& transMajor() {
    static const std::vector<Trans> t = {
        { "I", { {"IV",3}, {"V",3}, {"vi",3}, {"ii",2}, {"iii",1}, {"bVII",1} } },
        { "ii", { {"V",5}, {"IV",1}, {"iii",1} } },
        { "iii", { {"vi",4}, {"IV",3}, {"ii",1} } },
        { "IV", { {"V",4}, {"I",3}, {"ii",2}, {"vi",1}, {"bVII",1} } },
        { "V", { {"I",5}, {"vi",3}, {"IV",2} } },
        { "vi", { {"IV",4}, {"ii",3}, {"V",3}, {"iii",1} } },
        { "bVII", { {"IV",3}, {"I",3} } },
    };
    return t;
}
const std::vector<Trans>& transMinor() {
    static const std::vector<Trans> t = {
        { "i", { {"iv",3}, {"VI",3}, {"VII",2}, {"III",2}, {"v",1} } },
        { "iv", { {"V",3}, {"VII",2}, {"i",3}, {"VI",1} } },
        { "V", { {"i",5}, {"VI",2} } },
        { "VI", { {"VII",3}, {"iv",2}, {"III",2}, {"V",2} } },
        { "VII", { {"i",3}, {"III",3}, {"VI",2} } },
        { "III", { {"VI",3}, {"iv",2}, {"VII",3} } },
        { "v", { {"i",3}, {"VI",2} } },
    };
    return t;
}
std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out; std::string cur;
    for (char c : s) { if (c == ' ') { if (!cur.empty()) out.push_back(cur); cur.clear(); } else cur += c; }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
} // namespace

int genreProgressionCount(int genre, bool minor) {
    const auto& g = genres()[(size_t) std::clamp(genre, 0, (int) genres().size() - 1)];
    return (int) (minor ? g.minor.size() : g.major.size());
}
const char* genreProgressionString(int genre, bool minor, int idx) {
    const auto& g = genres()[(size_t) std::clamp(genre, 0, (int) genres().size() - 1)];
    const auto& l = minor ? g.minor : g.major;
    return l.empty() ? "" : l[(size_t) std::clamp(idx, 0, (int) l.size() - 1)];
}
int numGenres() { return (int) genres().size(); }
const char* genreName(int i) { return genres()[(size_t) std::clamp(i, 0, numGenres() - 1)].name; }

void generateProgression(const GenParams& gp, std::array<ProgSlot, kMaxProgSlots>& slots) {
    uint32_t rng = gp.seed * 2654435761u + 12345u; if (rng == 0) rng = 1;
    for (int i = 0; i < 4; ++i) xorshift(rng);
    const int len = std::clamp(gp.length, 1, kMaxProgSlots);
    const bool minor = scaleIsMinorish(gp.scale);
    const auto& gdefs = genres();
    const int genre = std::clamp(gp.genre, 0, numGenres() - 1);
    std::vector<std::string> tokens;
    if (genre == 0) {
        const auto& table = minor ? transMinor() : transMajor();
        std::string cur = minor ? "i" : "I";
        tokens.push_back(cur);
        while ((int) tokens.size() < len) {
            const Trans* tr = nullptr;
            for (auto& t : table) if (cur == t.from) tr = &t;
            if (!tr) { cur = minor ? "i" : "I"; tokens.push_back(cur); continue; }
            int total = 0; for (auto& p : tr->to) total += p.second;
            int pick = (int) (rand01(rng) * (float) total), acc = 0;
            for (auto& p : tr->to) { acc += p.second; if (pick < acc) { cur = p.first; break; } }
            tokens.push_back(cur);
        }
    } else {
        const auto& list = minor ? gdefs[(size_t) genre].minor : gdefs[(size_t) genre].major;
        const auto base = split(list[(size_t) (xorshift(rng) % list.size())]);
        for (int i = 0; i < len; ++i) tokens.push_back(base[(size_t) i % base.size()]);
    }
    std::array<ProgSlot, kMaxProgSlots> out = slots;
    for (int i = 0; i < len; ++i) {
        if (slots[(size_t) i].locked) continue;
        ProgSlot s; int off = 0, type = 0;
        if (!parseNumeral(tokens[(size_t) i], off, type, minor)) { off = 0; type = 0; }
        s.rootOffset = off; s.type = type; s.beats = gp.beatsPerChord; s.inversion = 0;
        const float c = std::clamp(gp.complexity, 0.f, 1.f);
        if ((type == 0 || type == 1 || type == 2) && rand01(rng) < c * 1.3f) {
            if (type == 0) type = (off == 7 || off == 10) ? 8 : 7;
            else if (type == 1) type = 9;
            else type = 11;
        }
        if (c > 0.55f && rand01(rng) < (c - 0.45f)) { if (type == 7) type = 17; else if (type == 8) type = 18; else if (type == 9) type = 19; }
        if (c > 0.7f && !minor && off == 5 && (type == 0 || type == 7) && rand01(rng) < 0.35f) type = (type == 0) ? 1 : 9; // borrowed iv
        s.type = type;
        out[(size_t) i] = s;
    }
    // secondary dominants: the chord before a (non-first) target becomes its V7
    const float c = std::clamp(gp.complexity, 0.f, 1.f);
    if (c > 0.5f)
        for (int i = 1; i < len; ++i) {
            if (out[(size_t) (i - 1)].locked || slots[(size_t) i].locked) continue;
            if (out[(size_t) i].rootOffset == 0 || out[(size_t) (i - 1)].type == 8) continue;
            if (rand01(rng) < (c - 0.4f) * 0.55f) {
                out[(size_t) (i - 1)].rootOffset = (out[(size_t) i].rootOffset + 7) % 12;
                out[(size_t) (i - 1)].type = c > 0.8f ? 18 : 8;
            }
        }
    slots = out;
}

// ---------------------------------------------------------------------------------------------
std::vector<std::string> suggestNext(int off, int type, bool minor) {
    const auto& table = minor ? transMinor() : transMajor();
    // reduce the chord to a token the tables know ("I", "ii", "V" ...)
    std::string tok = romanNumeral(off, type, 0);
    // strip extensions so "ii7" matches "ii"
    std::string base;
    for (char c : tok) { if (std::strchr("IViv", c) || c == 'b' || c == '#') base += c; else break; }
    if (minor && base.size() > 1 && base[0] == 'b' && (base == "bIII" || base == "bVI" || base == "bVII")) base.erase(0, 1);   // tables use plain III, VI, VII for the flattened degrees
    std::vector<std::string> out;
    for (auto& t : table) if (base == t.from) for (auto& p : t.to) out.push_back(p.first);
    if (out.empty()) out = minor ? std::vector<std::string>{ "i", "iv", "VI", "VII" } : std::vector<std::string>{ "I", "IV", "V", "vi" };
    return out;
}

int numChordSets() { return 13; }
const char* chordSetName(int i) {
    static const char* n[] = { "Chromatic Major", "Chromatic Minor", "Chromatic Dominant 7th", "Chromatic Major 7th", "Chromatic Minor 7th",
                               "Chromatic Sus4", "Chromatic Power 5th", "Diatonic Triads (in key)", "Diatonic 7ths (in key)",
                               "Diatonic 9ths (in key)", "Neo-Soul Colours", "Jazz Shells", "Open Colours" };
    return n[std::clamp(i, 0, 12)];
}
std::array<SetChord, 12> buildChordSet(int set, int baseKeyPc, int keyRoot, int scale) {
    std::array<SetChord, 12> out;
    auto fromIv = [](const std::vector<int>& iv, int shift) {
        SetChord c; for (size_t i = 0; i < iv.size() && i < (size_t) kMaxChordNotes; ++i) c.off[i] = iv[i] + shift, ++c.n; return c; };
    auto fromType = [&](int t) { std::vector<int> iv(chordType(t).iv, chordType(t).iv + chordType(t).count); return fromIv(iv, 0); };
    static const int cycNeo[] = { 19, 17, 18, 9 }, cycJazz[] = { 7, 9, 8, 11 }, cycOpen[] = { 4, 5, 15, 13 };
    for (int k = 0; k < 12; ++k) {
        const int pc = (baseKeyPc + k) % 12;
        SetChord c;
        switch (set) {
            case 0: c = fromType(0); break;
            case 1: c = fromType(1); break;
            case 2: c = fromType(8); break;
            case 3: c = fromType(7); break;
            case 4: c = fromType(9); break;
            case 5: c = fromType(5); break;
            case 6: c = fromType(6); break;
            case 7: case 8: case 9:
                if (inScale(pc, keyRoot, scale)) {
                    const int rel = (((pc - keyRoot) % 12) + 12) % 12;
                    const auto cs = chordScale(scale);
                    for (int d = 0; d < 7; ++d) if (cs[(size_t) d] == rel) c = fromIv(diatonicIntervals(scale, d, set - 7), 0);
                }
                break;
            case 10: c = fromType(cycNeo[k % 4]); break;
            case 11: c = fromType(cycJazz[k % 4]); break;
            default: c = fromType(cycOpen[k % 4]); break;
        }
        out[(size_t) k] = c;
    }
    return out;
}

// ---------------------------------------------------------------------------------------------
namespace {
const RhythmPreset kRhythms[] = {
    { "Sustain",        "X---------------" },
    { "Half Notes",     "X-------X-------" },
    { "Quarters",       "X---X---X---X---" },
    { "Eighths",        "x-x-x-x-x-x-x-x-" },
    { "Off-beat Stabs", "..x...x...x...x." },
    { "Reggae Skank",   "....x.......x..." },
    { "Charleston",     "X-----x-X-----x-" },
    { "Syncopated 3-3-2","X--x--x-X--x--x-" },
    { "Gallop",         "X--xX--xX--xX--x" },
    { "Heartbeat",      "X-x-----X-x-----" },
    { "Pop Piano",      "X--xx-x-X--xx-x-" },
    { "Ghost Stabs",    "xgxgxgxgxgxgxgxg" },
    { "Lo-Fi Push",     "X---g-x-X---g-x-" },
    { "Gospel Push",    "X--x-x--X--x-x-X" },
    { "Trap Bounce",    "X--x--x---X--x--" },
    { "Build 16ths",    "x-x-x-xxxxxxxxxx" },
};
} // namespace
int numRhythmPresets() { return (int) (sizeof(kRhythms) / sizeof(kRhythms[0])); }
const RhythmPreset& rhythmPreset(int i) { return kRhythms[std::clamp(i, 0, numRhythmPresets() - 1)]; }

} // namespace sc
