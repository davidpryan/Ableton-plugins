#include "Chords.h"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace pp {

bool Chord::has(int midi) const {
    for (int i = 0; i < n; ++i) if (note[(size_t) i] == midi) return true;
    return false;
}
void Chord::add(int midi, int velocity) {
    if (midi < 0 || midi > 127 || n >= kMaxNotes || has(midi)) return;
    int i = n;
    while (i > 0 && note[(size_t) i - 1] > midi) { note[(size_t) i] = note[(size_t) i - 1]; vel[(size_t) i] = vel[(size_t) i - 1]; --i; }
    note[(size_t) i] = (uint8_t) midi;
    vel[(size_t) i] = (uint8_t) std::clamp(velocity, 1, 127);
    ++n;
}
void Chord::remove(int midi) {
    for (int i = 0; i < n; ++i) if (note[(size_t) i] == midi) {
        for (int j = i; j < n - 1; ++j) { note[(size_t) j] = note[(size_t) j + 1]; vel[(size_t) j] = vel[(size_t) j + 1]; }
        --n;
        return;
    }
}
void Chord::transpose(int semitones) {
    Chord out;
    for (int i = 0; i < n; ++i) {
        int m = note[(size_t) i] + semitones;
        while (m < 0) m += 12;
        while (m > 127) m -= 12;
        out.add(m, vel[(size_t) i]);
    }
    out.root = (((root + semitones) % 12) + 12) % 12;
    out.edited = edited;
    *this = out;
}

bool parseSymbol(const std::string& text, Symbol& out) {
    size_t i = 0;
    int shift = 0;
    if (i < text.size() && (text[i] == 'b' || text[i] == '#')) shift = text[i++] == 'b' ? -1 : 1;
    std::string roman;
    while (i < text.size() && (std::tolower((unsigned char) text[i]) == 'i' || std::tolower((unsigned char) text[i]) == 'v')) roman += text[i++];
    if (roman.empty()) return false;
    const bool minor = std::islower((unsigned char) roman[0]) != 0;
    std::string up;
    for (char c : roman) up += (char) std::toupper((unsigned char) c);
    static const char* const names[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    static const int semis[] = { 0, 2, 4, 5, 7, 9, 11 };
    int deg = -1;
    for (int k = 0; k < 7; ++k) if (up == names[k]) deg = semis[k];
    if (deg < 0) return false;
    out.degree = (deg + shift + 12) % 12;

    std::string q = text.substr(i);
    int bassTone = 0;                              // 0 root, else index of a chord tone
    const auto slash = q.find('/');
    if (slash != std::string::npos) {
        const std::string b = q.substr(slash + 1);
        bassTone = b == "3" ? 1 : b == "5" ? 2 : b == "7" ? 3 : -1;
        if (bassTone < 0) return false;
        q = q.substr(0, slash);
    }
    const int third = minor ? 3 : 4;
    const std::vector<std::pair<std::string, std::vector<int>>> table = {
        { "",      { 0, third, 7 } },
        { "5",     { 0, 7, 12 } },
        { "6",     { 0, third, 7, 9 } },
        { "69",    { 0, third, 7, 9, 14 } },
        { "7",     { 0, third, 7, 10 } },
        { "maj7",  { 0, third, 7, 11 } },
        { "9",     { 0, third, 7, 10, 14 } },
        { "maj9",  { 0, third, 7, 11, 14 } },
        { "11",    { 0, third, 7, 10, 14, 17 } },
        { "13",    { 0, third, 7, 10, 14, 21 } },
        { "add9",  { 0, third, 7, 14 } },
        { "add11", { 0, third, 7, 17 } },
        { "sus2",  { 0, 2, 7 } },
        { "sus4",  { 0, 5, 7 } },
        { "7sus4", { 0, 5, 7, 10 } },
        { "9sus4", { 0, 5, 7, 10, 14 } },
        { "7b9",   { 0, 4, 7, 10, 13 } },
        { "7#9",   { 0, 4, 7, 10, 15 } },
        { "7#5",   { 0, 4, 8, 10 } },
        { "maj7#11", { 0, 4, 7, 11, 18 } },
        { "dim",   { 0, 3, 6 } },
        { "dim7",  { 0, 3, 6, 9 } },
        { "h",     { 0, 3, 6, 10 } },          // half diminished
        { "aug",   { 0, 4, 8 } },
    };
    for (const auto& [name, iv] : table)
        if (name == q) {
            out.iv = iv;
            out.bass = bassTone > 0 && bassTone < (int) iv.size() ? (out.degree + iv[(size_t) bassTone]) % 12 : out.degree;
            return true;
        }
    return false;
}

Chord buildChord(const Symbol& s, int rootPc, Style style) {
    Chord c;
    const int root = (rootPc + s.degree) % 12;
    const int bassPc = (rootPc + s.bass) % 12;
    c.root = root;
    const int base = 57 + ((root - 9 + 12) % 12);        // chord root between A2 and G#3 (MIDI 57..68)
    if (style == Close) {
        c.add(36 + bassPc, 100);
        for (int iv : s.iv) if (iv < 24) c.add(base + iv - (base + iv > 76 ? 12 : 0), 92);
    } else if (style == Open) {
        c.add(36 + bassPc, 100);
        c.add(36 + bassPc + 12, 86);
        for (size_t k = 0; k < s.iv.size(); ++k) {
            int m = base + s.iv[k];
            if (k == 1) m += 12;                          // lift the third for an open spread
            if (m > 79) m -= 12;
            c.add(m, k == 0 ? 80 : 90);
        }
    } else {                                             // Rootless: bass, then 3-5-7-9 packed near middle C
        c.add(36 + bassPc, 104);
        const bool big = s.iv.size() > 3;
        for (size_t k = 0; k < s.iv.size(); ++k) {
            if (big && (k == 0 || (k == 2 && s.iv[k] == 7 && s.iv.size() > 4))) continue;
            int m = 54 + ((root + s.iv[k] - 54) % 12 + 12) % 12;   // F#2..F3 window
            c.add(m, 88);
        }
    }
    return c;
}

const std::vector<ChordSet>& chordSets() {
    static const std::vector<ChordSet> sets = {
        // name, genre, default key, minor, style, 16 pads
        { "Front Porch", "Pop", 0, false, Close, "I V vi IV ii iii Vsus4 IVadd9 I/3 V/3 vi7 IVmaj7 ii7 III7 bVII iv" },
        { "Skyline Chorus", "Pop", 7, false, Open, "Iadd9 Vsus4 vi7 IVmaj7 ii7 iii7 V I/5 IVadd9 vi I/3 IV6 bVImaj7 bVIIadd9 iv6 V7sus4" },
        { "Bittersweet Radio", "Pop", 9, true, Close, "i bVI bIII bVII iv v V7 bVImaj7 iv7 i7 bIIImaj7 bVIIsus4 iih i/3 isus2 IV" },
        { "Sunday Service", "Soul & Gospel", 8, false, Rootless, "Imaj9 IVmaj9 iii7 vi9 ii9 V13 I69 V9sus4 III7#9 VI7b9 II9 #ivh iv6 bVII13 #idim7 I/3" },
        { "Late Bus Home", "Soul & Gospel", 5, false, Rootless, "IVmaj7 iii7 ii7 Imaj7 vi7 V9sus4 III7#5 VI7 bVIImaj7 iv9 v9 I7 II13 bIIImaj7 bVI13 #vdim7" },
        { "Velvet Booth", "Soul & Gospel", 3, true, Rootless, "i9 iv9 v7 bVImaj7 bVII13 bIIImaj9 iih V7#9 i11 iv11 bIImaj7 V7b9 IV9 i69 bVI9 bVII9sus4" },
        { "Blue Lamp", "Jazz", 0, false, Rootless, "Imaj7 ii9 V13 vi7 IVmaj7 iii7 VI7b9 II9 III7#9 bII9 iv9 bVII9 #ivh #idim7 I69 Vsus4" },
        { "Smoke Ring Minor", "Jazz", 2, true, Rootless, "i69 iih V7b9 iv9 bVImaj7 bVII9 bIIImaj7 bIImaj7#11 i9 v9 V7#9 bVI9 viih IV9 I7#9 #vdim7" },
        { "Rain on Glass", "Lo-fi", 3, false, Rootless, "Imaj9 vi9 ii11 V9sus4 IVmaj9 iii9 III7b9 v11 I7 iv9 bVII9 bIIImaj9 bVImaj7#11 II9 #iih Imaj7" },
        { "Tape Dusk", "Lo-fi", 4, true, Rootless, "i9 bVImaj9 iv11 v9 bIIImaj7 bVII13 i11 iih V7#5 bIImaj9 IV13 iv7 bVI69 bIII69 i7 bVII9sus4" },
        { "Neon Crosswalk", "Electronic", 9, true, Close, "i bVI bIII bVII iv isus2 bVIadd9 bVIIsus4 v iv7 i7 bIIImaj7 bVImaj7 bII vsus4 i5" },
        { "Warehouse Stabs", "Electronic", 5, true, Close, "i7 iv7 v7 bIIImaj7 bVImaj7 bVII7 i9 iv9 bIImaj7 v9 i11 bVII6 bIII7 II7 isus4 iv11" },
        { "Festival Lift", "Electronic", 6, false, Open, "I Vadd9 vi7 IVadd9 ii7 iii7 Isus2 IVsus2 V7sus4 vi IVmaj7 bVII bVI iv Iadd9 Vsus4" },
        { "Long Horizon", "Cinematic", 2, true, Open, "i bVI bIII bVII iv bII v V bVIadd9 ivadd9 iadd9 bIIImaj7#11 IV i/5 bVI/3 isus4" },
        { "Wide Valley", "Cinematic", 0, false, Open, "I IV V vi bVII bIII bVI iv Isus2 IVmaj7#11 II Vsus4 I/3 bII III vi/5" },
        { "Cold Orbit", "Cinematic", 1, true, Open, "iadd9 bvi biii bVImaj7#11 bII iii vi III bIIImaj7 bv I II bVII iv bi vii" },
        { "Dorian Drive", "Modal", 2, true, Close, "i7 IV7 ii7 bIIImaj7 v7 bVIImaj7 IV i9 IV9 isus4 ii bVII vih i11 bIII IVsus2" },
        { "Lydian Air", "Modal", 5, false, Open, "Imaj7#11 II iii7 vi7 Vmaj7 vii7 Iadd9 IIadd9 viiadd11 Isus2 IIsus4 V69 iii vi II7 I69" },
        { "Phrygian Dust", "Modal", 4, true, Close, "i bII bIII iv bVI bvii i7 bIImaj7 iv7 bVImaj7 vh bIImaj7#11 isus4 bIII7 i5 bII5" },
        { "Mixolydian Road", "Modal", 7, false, Close, "I bVII IV v ii vi Isus4 bVIIadd9 I7 IV/5 v7 bVIImaj7 IVadd9 I7sus4 iiih ii7" },
        { "Twelve Bar Kit", "Blues & Rock", 4, false, Close, "I7 IV7 V7 I9 IV9 V9 #ivdim7 bVI7 I6 IV6 ii7 V7#9 I7#9 bIII7 bVII7 I13" },
        { "Garage Fifths", "Blues & Rock", 9, true, Close, "i5 bIII5 iv5 v5 bVI5 bVII5 bII5 bV5 isus2 isus4 ivsus2 bIII bVI bVII IV V" },
        { "Harbour Folk", "Folk & Country", 2, false, Close, "I IV V vi ii Iadd9 IVadd9 Vsus4 I/3 I/5 V/3 bVII II7 III7 I7 iii" },
        { "Slow Ferry", "Ambient", 8, false, Open, "Imaj9 IVmaj7#11 vi11 iii7 ii9 V9sus4 Iadd9 IVadd9 Isus2 bVIImaj9 bIIImaj7 bVImaj9 iv69 vi9 I69 Vsus2" },
        { "Empty", "Custom", 0, false, Close, "" },
    };
    return sets;
}
int emptySetIndex() { return (int) chordSets().size() - 1; }

std::array<Chord, kPads> buildSet(int setIndex, int rootPc) {
    std::array<Chord, kPads> pads {};
    const auto& all = chordSets();
    const auto& set = all[(size_t) std::clamp(setIndex, 0, (int) all.size() - 1)];
    std::istringstream in(set.chords);
    std::string tok;
    for (int i = 0; i < kPads && in >> tok; ++i) {
        Symbol s;
        if (parseSymbol(tok, s)) pads[(size_t) i] = buildChord(s, rootPc, set.style);
    }
    return pads;
}

const char* pcName(int pc, bool flats) {
    static const char* const sh[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* const fl[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    const int i = ((pc % 12) + 12) % 12;
    return flats ? fl[i] : sh[i];
}
std::string noteName(int midi, bool flats) { return std::string(pcName(midi, flats)) + std::to_string(midi / 12 - 2); }

namespace {
int pcMask(const Chord& c) {
    int m = 0;
    for (int i = 0; i < c.n; ++i) m |= 1 << (c.note[(size_t) i] % 12);
    return m;
}
// Quality from the intervals above a root (bit n = n semitones present).
std::string quality(int m) {
    auto has = [m](int iv) { return (m & (1 << (iv % 12))) != 0; };
    const bool M3 = has(4), m3 = has(3) && !M3, sus4 = !M3 && !m3 && has(5), sus2 = !M3 && !m3 && !sus4 && has(2);
    const bool b5 = has(6) && !has(7), s5 = has(8) && !has(7) && M3;
    const bool b7 = has(10), M7 = has(11), six = has(9);
    if (m3 && b5) return b7 ? "m7b5" : six ? "dim7" : "dim";
    std::string s = m3 ? "m" : "";
    const bool ninth = has(2) && !sus2;
    if (b7 || M7) {
        std::string ext = "7";
        if (ninth) ext = "9";
        if (ninth && has(5) && !sus4) ext = "11";
        if (six) ext = "13";
        s += (M7 ? "maj" : "") + ext;
        if (has(1)) s += "b9";
        if (M3 && has(3)) s += "#9";
        if (M3 && b5) s += "#11";
        else if (has(6) && M3 && has(7)) s += "#11";
    } else if (six) {
        s += ninth ? "69" : "6";
    } else if (ninth) {
        s += "add9";
    } else if (has(5) && (M3 || m3)) {
        s += "add11";
    }
    if (sus4) s += "sus4";
    if (sus2) s += "sus2";
    if (s5) s += "aug";
    if (!M3 && !m3 && !sus2 && !sus4 && s.empty()) s = "5";
    return s;
}
int relative(int mask, int root) {
    int r = 0;
    for (int i = 0; i < 12; ++i) if (mask & (1 << ((root + i) % 12))) r |= 1 << i;
    return r;
}
}

std::string chordName(const Chord& c, bool flats) {
    if (c.empty()) return {};
    if (c.n == 1) return pcName(c.note[0], flats);
    std::string s = std::string(pcName(c.root, flats)) + quality(relative(pcMask(c), c.root));
    if (c.note[0] % 12 != c.root) s += std::string("/") + pcName(c.note[0], flats);
    return s;
}

std::string numeral(const Chord& c, int keyPc) {
    if (c.empty()) return {};
    static const char* const up[] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
    static const char* const lo[] = { "i", "bii", "ii", "biii", "iii", "iv", "#iv", "v", "bvi", "vi", "bvii", "vii" };
    const int rel = relative(pcMask(c), c.root);
    const bool minor = (rel & (1 << 3)) && !(rel & (1 << 4));
    const int degree = ((c.root - keyPc) % 12 + 12) % 12;
    const char* const* names = minor ? lo : up;
    return names[degree];
}

std::array<int, kPads> suggest(const std::array<Chord, kPads>& pads, int from, int keyPc, bool minor) {
    std::array<int, kPads> level;
    level.fill(-1);
    if (from < 0 || from >= kPads || pads[(size_t) from].empty()) return level;
    const Chord& a = pads[(size_t) from];
    const int am = pcMask(a);
    const int scale = minor ? 0x5AD : 0xAB5;                 // natural minor / major, bit per semitone
    const int aDeg = ((a.root - keyPc) % 12 + 12) % 12;

    struct Score { int pad; float s; };
    std::vector<Score> scores;
    for (int i = 0; i < kPads; ++i) {
        const Chord& b = pads[(size_t) i];
        if (i == from || b.empty()) continue;
        const int bm = pcMask(b);
        if (bm == am && b.root == a.root) continue;
        const int move = ((b.root - a.root) % 12 + 12) % 12;
        const int bDeg = ((b.root - keyPc) % 12 + 12) % 12;
        static const float motion[12] = { 0.2f, 0.8f, 1.4f, 1.0f, 0.9f, 3.0f, -0.8f, 1.8f, 1.6f, 2.0f, 1.2f, 0.4f };
        float s = motion[move];                              // falling fifth (= up a fourth) is strongest
        int common = 0, outside = 0;
        const int inKey = relative(bm, keyPc);
        for (int p = 0; p < 12; ++p) {
            if ((am & bm) & (1 << p)) ++common;
            if ((inKey & (1 << p)) && !(scale & (1 << p))) ++outside;
        }
        s += 0.45f * (float) std::min(common, 3);
        s -= 0.9f * (float) outside;
        if (aDeg == 7 && bDeg == 0) s += 1.5f;               // dominant resolving home
        if ((aDeg == 5 || aDeg == 2) && bDeg == 7) s += 1.0f; // predominant to dominant
        if (bDeg == 0) s += 0.5f;
        if (minor && aDeg == 8 && bDeg == 10) s += 1.0f;
        scores.push_back({ i, s });
    }
    std::stable_sort(scores.begin(), scores.end(), [](const Score& x, const Score& y) { return x.s > y.s; });
    const int n = (int) scores.size();
    for (int r = 0; r < n; ++r) {
        const float q = (float) r / (float) std::max(1, n);
        level[(size_t) scores[(size_t) r].pad] = q < 0.2f ? 3 : q < 0.47f ? 2 : q < 0.74f ? 1 : 0;
    }
    return level;
}

} // namespace pp
