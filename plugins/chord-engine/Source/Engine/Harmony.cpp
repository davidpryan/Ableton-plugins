#include "Harmony.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

namespace ce {

// ---------------------------------------------------------------------------------------------
VLReport analyzeVoiceLeading(const std::vector<int>& prev, const std::vector<int>& next) {
    VLReport r;
    std::vector<int> a = prev, b = next;
    std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end());
    std::vector<int> partner(b.size(), -1);        // index into a for each note of b
    if (a.size() == b.size()) {
        for (size_t i = 0; i < b.size(); ++i) partner[i] = (int) i;
    } else {
        // greedy nearest matching, closest pairs first
        struct Pr { int d; size_t i, j; };
        std::vector<Pr> prs;
        for (size_t i = 0; i < a.size(); ++i) for (size_t j = 0; j < b.size(); ++j) prs.push_back({ std::abs(a[i] - b[j]), i, j });
        std::stable_sort(prs.begin(), prs.end(), [](const Pr& x, const Pr& y) { return x.d < y.d; });
        std::vector<bool> usedA(a.size(), false);
        for (auto& p : prs) if (!usedA[p.i] && partner[p.j] < 0) { usedA[p.i] = true; partner[p.j] = (int) p.i; }
    }
    for (size_t j = 0; j < b.size(); ++j) {
        VoiceMotion m; m.to = b[j]; m.from = partner[j] >= 0 ? a[(size_t) partner[j]] : -1;
        r.voices.push_back(m);
        if (m.from >= 0) {
            const int d = std::abs(m.to - m.from);
            r.totalMotion += d; r.maxLeap = std::max(r.maxLeap, d);
            if (d == 0) ++r.commonTones;
        }
    }
    for (size_t i = 0; i < r.voices.size(); ++i)
        for (size_t j = i + 1; j < r.voices.size(); ++j) {
            const auto &lo = r.voices[i], &hi = r.voices[j];
            if (lo.from < 0 || hi.from < 0) continue;
            const int dl = lo.to - lo.from, dh = hi.to - hi.from;
            if (dl == 0 || dh == 0 || (dl > 0) != (dh > 0)) continue;      // parallel motion needs both voices moving the same way
            const int before = hi.from - lo.from, after = hi.to - lo.to;
            if (before <= 0 || after <= 0) continue;
            if (before % 12 == 7 && after % 12 == 7) r.parallelFifths = true;
            if (before % 12 == 0 && after % 12 == 0) r.parallelOctaves = true;
        }
    return r;
}

// ---------------------------------------------------------------------------------------------
const char* voiceModeName(int m) { return m == VmGospel ? "Gospel" : m == VmFutureBass ? "Future bass" : "Off"; }
const char* voiceModeBlurb(int m) {
    switch (m) {
    case VmGospel:     return "Left hand root + 5th, right hand a tight 3rd / 7th / 9th / 13th cluster. Minor chords get 9ths and 11ths, dominants get 9ths and 13ths.";
    case VmFutureBass: return "Sub + root, then a wide stack of 5th, 7th, 9th and 3rd across three octaves, built for supersaw and detuned pad sounds.";
    default:           return "Standard voicing from the Play page (inversion, spread and bass note).";
    }
}

namespace {
struct Quality { bool has3 = false, has4 = false, has2 = false, has5 = false, dim5 = false, aug5 = false, b7 = false, maj7 = false, six = false; };
Quality qualityOf(const std::vector<int>& iv) {
    Quality q; std::set<int> s;
    for (int v : iv) s.insert(((v % 12) + 12) % 12);
    q.has3 = s.count(3); q.has4 = s.count(4); q.has2 = s.count(2); q.has5 = s.count(5);
    q.dim5 = s.count(6) && !s.count(7); q.aug5 = s.count(8) && !s.count(7) && q.has4;
    q.b7 = s.count(10); q.maj7 = s.count(11); q.six = s.count(9);
    return q;
}
int fifthOf(const Quality& q) { return q.dim5 ? 6 : q.aug5 ? 8 : 7; }
int placeAbove(int rootNote, int semis, int floorOffset) { int n = rootNote + ((semis % 12) + 12) % 12; while (n < rootNote + floorOffset) n += 12; return n; }
void finish(std::vector<int>& v) {
    for (auto& n : v) n = std::clamp(n, 0, 127);
    std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end());
}
} // namespace

std::vector<int> modeVoicing(int mode, const std::vector<int>& iv, int rootNote, int& nBass) {
    nBass = 0;
    if (mode != VmGospel && mode != VmFutureBass) return {};
    if (iv.empty()) return {};
    const Quality q = qualityOf(iv);
    const int fifth = fifthOf(q);
    std::vector<int> out;
    if (mode == VmGospel) {
        out.push_back(rootNote - 12);
        out.push_back(rootNote - 12 + fifth);
        nBass = 2;
        std::vector<int> tones;                                          // semitones above the root (any octave)
        if (q.has3 && !q.has4) {
            if (q.dim5) tones = { 3, 6, q.six ? 9 : 10, 14 };              // m7b5 / dim7 keep their colour
            else tones = { 3, 10, 14, 17 };                                // m11
        } else if (q.has4) {
            if (q.aug5) tones = { 4, 8, 10, 14 };
            else if (q.b7) tones = { 4, 10, 14, 21 };                      // 13
            else tones = { 4, 11, 14, 21 };                                // maj13 (3 7 9 13)
        } else {                                                         // sus chords
            tones = { q.has5 ? 5 : 2, 10, 14, 17 };
            if (q.has5) tones = { 5, 10, 14, 21 };
        }
        for (int t : tones) out.push_back(placeAbove(rootNote, t, 3));
    } else {
        const int third = q.has3 && !q.has4 ? 3 : q.has4 ? 4 : q.has5 ? 5 : 2;
        const int seventh = q.b7 ? 10 : q.maj7 ? 11 : q.six && q.dim5 ? 9 : (q.has3 && !q.has4 ? 10 : 11);
        out.push_back(rootNote - 12);
        out.push_back(rootNote);
        nBass = 2;
        out.push_back(rootNote + fifth);
        out.push_back(rootNote + seventh);
        out.push_back(rootNote + 14);
        out.push_back(rootNote + 12 + third);
        out.push_back(rootNote + 12 + fifth);
        out.push_back(rootNote + 12 + seventh);
    }
    finish(out);
    // keep the bass count honest after clamping / de-duplication
    int bassCount = 0; for (int n : out) if (n <= rootNote) ++bassCount; else break;
    nBass = std::min(nBass, bassCount);
    return out;
}

std::vector<int> fitUpperToPrevious(std::vector<int> notes, int nBass, const std::vector<int>& prevUpper) {
    if (prevUpper.empty() || (int) notes.size() <= nBass) return notes;
    double pm = 0; for (int n : prevUpper) pm += n; pm /= (double) prevUpper.size();
    double um = 0; for (size_t i = (size_t) nBass; i < notes.size(); ++i) um += notes[i]; um /= (double) (notes.size() - (size_t) nBass);
    int bestShift = 0; double best = 1e9;
    for (int k = -1; k <= 1; ++k) {
        const double d = std::abs(um + 12.0 * k - pm);
        if (d < best - 1e-9 || (std::abs(d - best) < 1e-9 && k == 0)) { best = d; bestShift = k; }
    }
    for (size_t i = (size_t) nBass; i < notes.size(); ++i) {
        notes[i] = std::clamp(notes[i] + 12 * bestShift, 0, 127);
    }
    return notes;
}

// ---------------------------------------------------------------------------------------------
namespace {
enum { TMaj = 0, TMin = 1, TMaj7 = 7, TDom7 = 8, TMin7 = 9, TDim7 = 12, TSus7 = 22, TAlt = 23, TMaj9 = 17, TMin9 = 19 };
struct Cls { bool dom, major, minor; };
Cls classify(int type) {
    const auto& t = chordType(type);
    std::set<int> s; for (int i = 0; i < t.count; ++i) s.insert(t.iv[i] % 12);
    Cls c {};
    c.dom = s.count(4) && s.count(10);
    c.major = s.count(4) && !c.dom;
    c.minor = s.count(3) && !s.count(4);
    return c;
}
int wrap12(int v) { return ((v % 12) + 12) % 12; }
}

std::vector<ReharmOption> reharmonize(int rootOffset, int type, int nextRootOffset, bool minorKey) {
    std::vector<ReharmOption> r;
    const int root = wrap12(rootOffset);
    if (type < 0 || type >= numChordTypes()) type = TMaj;
    const Cls c = classify(type);
    auto add = [&](const char* name, int ro, int ty) {
        ro = wrap12(ro);
        if (ro == root && ty == type) return;
        for (auto& o : r) if (o.rootOffset == ro && o.type == ty) return;
        r.push_back({ name, ro, ty });
    };
    if (c.dom) {
        add("Tritone sub", root + 6, TDom7);
        add("Altered (7b9)", root, TAlt);
        add("Suspended delay (7sus4)", root, TSus7);
    } else if (c.major) {
        add("Relative minor", root + 9, TMin7);
        add("Mediant minor", root + 4, TMin7);
        add("Parallel minor (borrowed)", root, TMin7);
        add("Major 9th colour", root, TMaj9);
    } else if (c.minor) {
        add("Relative major", root + 3, TMaj7);
        add("Parallel major", root, TMaj7);
        add("Minor 9th colour", root, TMin9);
    }
    if (nextRootOffset >= 0) {
        const int nx = wrap12(nextRootOffset);
        if (nx != root) {
            add("Secondary dominant (V7 of next)", nx + 7, TDom7);
            add("Tritone approach (bII7 of next)", nx + 1, TDom7);
            add("Passing diminished", nx - 1, TDim7);
            if (nx == 0 && !minorKey) add("Backdoor (bVII7)", 10, TDom7);
            if (nx == 0 && minorKey) add("Backdoor (bVII7)", 10, TDom7);
            add("Related ii of next", nx + 2, TMin7);
        }
    }
    return r;
}

int reharmonizeProgression(std::array<ProgSlot, kMaxProgSlots>& slots, int length, bool minorKey, float amount, uint32_t seed) {
    uint32_t rng = seed ? seed : 1u;
    auto rnd = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xFFFFFF) / (float) 0x1000000; };
    length = std::clamp(length, 0, kMaxProgSlots);
    int changed = 0;
    std::array<ProgSlot, kMaxProgSlots> src = slots;
    for (int i = 0; i < length; ++i) {
        if (src[(size_t) i].locked) continue;
        if (rnd() >= amount) continue;
        if (i == 0 && length > 1 && rnd() < 0.7f) continue;          // tend to leave the opening chord alone
        const int next = i + 1 < length ? src[(size_t) i + 1].rootOffset : src[0].rootOffset;
        const int ty = src[(size_t) i].type;
        if (ty < 0) continue;                                         // "Auto" slots follow the scale: leave them
        auto opts = reharmonize(src[(size_t) i].rootOffset, ty, next, minorKey);
        if (opts.empty()) continue;
        const auto& o = opts[(size_t) (rnd() * (float) opts.size()) % opts.size()];
        slots[(size_t) i].rootOffset = o.rootOffset; slots[(size_t) i].type = o.type;
        ++changed;
    }
    return changed;
}

} // namespace ce
