#include "Song.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace sc {

namespace {
int mod12(int v) { return ((v % 12) + 12) % 12; }

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed * 2654435761u + 0x9e3779b9u) { if (!s) s = 1; for (int i = 0; i < 4; ++i) next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (float) (next() >> 8) / 16777216.f; }                    // [0,1)
    int   i(int n) { return n <= 1 ? 0 : (int) (next() % (uint32_t) n); }       // [0,n)
    bool  chance(float p) { return f() < p; }
};

const char* kSectionNames[] = { "Off", "Intro", "Verse", "Chorus", "Bridge", "Outro" };
const int kBars[] = { 1, 2, 4, 8, 16 };

const char* kChordStyles[] = { "Sustain", "Pop stabs", "Arp up", "Offbeat", "8th pulse", "Strum", "Ballad arp", "Piano comp" };
const char* kMelodyStyles[] = { "Hook", "Flowing 8ths", "Sparse", "Driving 16ths", "Arp-like", "Call and response" };
const char* kBassStyles[] = { "Root sustain", "Root 8ths", "Root and fifth", "Octave pump", "Walking", "Syncopated", "808 sub", "Walking jazz", "Root-fifth country" };
const char* kDrumStyles[] = { "Pop rock", "Four on floor", "Trap", "Boom bap", "Lo-fi", "Half-time", "Breakbeat", "Ballad" };
const char* kContours[] = { "Arch", "Rise", "Fall", "Wave", "Flat" };

// Pattern characters: '.' off, 'x' normal, 'X' accent, 'g' ghost
struct DrumPattern { const char *kick, *snare, *hat, *open, *extra; int snareNote, extraNote; float swingDefault; };
const DrumPattern kDrums[] = {
    /* Pop rock      */ { "X.....x.x.x.....", "....X.......X...", "x.x.x.x.x.x.x.x.", "................", "................", gm::snare, gm::clap, 0.f },
    /* Four on floor */ { "X...X...X...X...", "....X.......X...", "g.g.g.g.g.g.g.g.", "..x...x...x...x.", "....x.......x...", gm::clap, gm::clap, 0.f },
    /* Trap          */ { "X.......x.x.....", "........X.......", "x.x.x.x.x.x.x.x.", "................", "................", gm::snare, gm::clap, 0.f },
    /* Boom bap      */ { "X..x....x.x.....", "....X.......X...", "x.x.x.x.x.x.x.x.", "..............x.", "................", gm::snare, gm::clap, 0.5f },
    /* Lo-fi         */ { "X.....x...x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "................", "g.......g.......", gm::snare, gm::rim, 0.6f },
    /* Half-time     */ { "X.......x.......", "........X.......", "x.x.x.x.x.x.x.x.", "......x.......x.", "................", gm::snare, gm::clap, 0.f },
    /* Breakbeat     */ { "X.x...x...x.x...", "....X..g.g..X..g", "x.x.x.x.x.x.x.x.", "..............x.", "................", gm::snare, gm::clap, 0.f },
    /* Ballad        */ { "X.......x.......", "....x.......x...", "x...x...x...x...", "................", "................", gm::rim, gm::rim, 0.f },
};

// strength of each 16th step for melody rhythm generation
const float kStepWeight[16] = { 1.0f, .15f, .45f, .15f, .7f, .15f, .45f, .15f, .85f, .15f, .45f, .15f, .7f, .15f, .45f, .15f };

struct Span { double start, len; int off, type; };

int clampVel(float v) { return std::clamp((int) std::lround(v), 1, 127); }

} // namespace

// ---------------------------------------------------------------------------------------------
const char* sectionKindName(int k) { return kSectionNames[std::clamp(k, 0, (int) NumSectionKinds - 1)]; }
int numBarChoices() { return 5; }
int barsFromIndex(int i) { return kBars[std::clamp(i, 0, 4)]; }
int progForSection(int kind) {
    switch (kind) {
        case SecIntro: case SecVerse: return 0;
        case SecChorus: case SecOutro: return 1;
        case SecBridge: return 2;
        default: return -1;
    }
}
const char* progName(int p) { static const char* n[] = { "Verse", "Chorus", "Bridge" }; return n[std::clamp(p, 0, 2)]; }
const char* partName(int p) { static const char* n[] = { "Chords", "Melody", "Bass", "Drums" }; return n[std::clamp(p, 0, 3)]; }
int numStyles(int part) {
    switch (part) { case PartChords: return 8; case PartMelody: return 6; case PartBass: return 9; default: return 8; }
}
const char* styleName(int part, int i) {
    switch (part) {
        case PartChords: return kChordStyles[std::clamp(i, 0, 7)];
        case PartMelody: return kMelodyStyles[std::clamp(i, 0, 5)];
        case PartBass:   return kBassStyles[std::clamp(i, 0, 8)];
        default:         return kDrumStyles[std::clamp(i, 0, 7)];
    }
}
int numContours() { return 5; }
const char* contourName(int i) { return kContours[std::clamp(i, 0, 4)]; }
int partChannel(int part) { static const int ch[] = { 0, 1, 2, 9 }; return ch[std::clamp(part, 0, 3)]; }

SongSettings defaultSong() {
    SongSettings s;
    const int kinds[] = { SecIntro, SecVerse, SecChorus, SecVerse, SecChorus, SecBridge, SecChorus, SecOutro };
    const int bars[] = { 2, 3, 3, 3, 3, 2, 3, 1 };      // indices into kBars: 4, 8, 8, 8, 8, 4, 8, 2 bars
    for (int i = 0; i < kSections; ++i) { s.sec[(size_t) i].kind = kinds[i]; s.sec[(size_t) i].bars = kBars[bars[i]]; }
    const char* verse[] = { "vi", "IV", "I", "V" };
    const char* chorus[] = { "I", "V", "vi", "IV" };
    const char* bridge[] = { "IV", "V", "vi", "iii" };
    const char** progs[] = { verse, chorus, bridge };
    for (int p = 0; p < kProgs; ++p)
        for (int i = 0; i < 4; ++i) {
            int off = 0, type = 0;
            parseNumeral(progs[p][i], off, type);
            auto& sl = s.prog[(size_t) p][(size_t) i];
            sl.rootOffset = off; sl.type = type; sl.beats = 4; sl.inversion = 0; sl.locked = false;
        }
    s.part[PartChords].style = 4; s.part[PartMelody].style = 0; s.part[PartBass].style = 1; s.part[PartDrums].style = 0;
    for (int p = 0; p < NumParts; ++p) s.part[(size_t) p].seed = (uint32_t) (11 + p * 7);
    return s;
}

double sectionBeats(const SongSettings::Sec& s) { return s.kind == SecOff ? 0.0 : 4.0 * s.bars; }
double songBeats(const SongSettings& s) { double t = 0; for (auto& x : s.sec) t += sectionBeats(x); return t; }

int resolveType(const SongSettings& s, int off, int type) {
    if (type >= 0) return std::clamp(type, 0, numChordTypes() - 1);
    const auto cs = chordScale(s.scale);
    for (int d = 0; d < 7; ++d)
        if (cs[(size_t) d] == mod12(off)) {
            const auto id = identifyIntervals(diatonicIntervals(s.scale, d, 0), mod12(s.keyRoot + off));
            if (id.found) return id.type;
        }
    return scaleIsMinorish(s.scale) ? 1 : 0;
}

void regenerateProgression(SongSettings& s, int prog, int genre, float complexity, uint32_t seed) {
    prog = std::clamp(prog, 0, kProgs - 1);
    GenParams gp;
    gp.genre = genre; gp.scale = s.scale; gp.length = std::clamp(s.progLen[(size_t) prog], 1, kMaxProgSlots);
    gp.complexity = complexity; gp.seed = seed + (uint32_t) prog * 101u; gp.beatsPerChord = 4;
    generateProgression(gp, s.prog[(size_t) prog]);
}

// ---------------------------------------------------------------------------------------------
namespace {

std::vector<Span> buildSpans(const SongSettings& s, int prog, double length) {
    std::vector<Span> out;
    const int n = std::clamp(s.progLen[(size_t) prog], 1, kMaxProgSlots);
    double total = 0;
    for (int i = 0; i < n; ++i) total += std::max(1, s.prog[(size_t) prog][(size_t) i].beats);
    if (total <= 0) return out;
    double t = 0; int i = 0;
    while (t < length - 1e-9) {
        const auto& sl = s.prog[(size_t) prog][(size_t) (i % n)];
        const double len = std::min((double) std::max(1, sl.beats), length - t);
        out.push_back({ t, len, mod12(sl.rootOffset), resolveType(s, sl.rootOffset, sl.type) });
        t += len; ++i;
    }
    return out;
}

const Span* spanAt(const std::vector<Span>& spans, double t) {
    for (auto& sp : spans) if (t >= sp.start - 1e-9 && t < sp.start + sp.len - 1e-9) return &sp;
    return spans.empty() ? nullptr : &spans.back();
}

std::vector<int> chordIntervals(int type) {
    const auto& ct = chordType(type);
    return std::vector<int>(ct.iv, ct.iv + ct.count);
}

struct Ctx {
    const SongSettings& s;
    int kind, bars, occurrence;
    double length;
    std::vector<Span> spans;
    bool minor;
};

float velScale(const PartSettings& p) { return 0.45f + 0.65f * p.velocity; }

// ---- chords -------------------------------------------------------------------------------
void renderChords(const Ctx& c, std::vector<Note>& out) {
    const auto& ps = c.s.part[PartChords];
    if (!ps.on || c.spans.empty()) return;
    Rng rng(ps.seed * 31u + (uint32_t) c.kind * 977u);
    std::vector<int> prev;
    const float vs = velScale(ps);
    const float fade = c.kind == SecOutro ? 1.f : 1.f;
    (void) fade;
    for (auto& sp : c.spans) {
        const int rootPc = mod12(c.s.keyRoot + sp.off);
        VoicingOpts vo; vo.spread = c.s.chordSpread; vo.octave = ps.octave;
        auto cand = voiceChord(chordIntervals(sp.type), placeRoot(rootPc, 48), vo);
        std::vector<int> notes = c.s.voiceLeading ? voiceLead(prev, cand) : cand;
        if (c.s.voiceLeading) {
            // keep the chords in a comfortable register
            while (!notes.empty() && notes.front() < 43 + 12 * ps.octave) for (auto& x : notes) x += 12;
            while (!notes.empty() && notes.back() > 82 + 12 * ps.octave) for (auto& x : notes) x -= 12;
        }
        prev = notes;
        if (notes.empty()) continue;
        auto add = [&](double t, double len, int pitch, float vel) {
            Note n; n.part = PartChords; n.start = sp.start + t; n.len = std::max(0.05, len); n.pitch = pitch; n.vel = clampVel(vel * vs);
            out.push_back(n);
        };
        const int style = ps.style;
        const double L = sp.len;
        if (style == 0) {                                        // sustain
            for (int p : notes) add(0, L * 0.98, p, 78.f);
            continue;
        }
        if (style == 5) {                                        // strum
            const int hits = (L >= 4 && ps.density > 0.4f) ? 2 : 1;
            for (int h = 0; h < hits; ++h) {
                const double t0 = h * 2.0;
                for (size_t k = 0; k < notes.size(); ++k)
                    add(t0 + 0.04 * (double) k, (hits == 2 ? 2.0 : L) * 0.96 - 0.04 * (double) k, notes[k], 72.f - 3.f * (float) k + (h ? -6.f : 0.f));
            }
            continue;
        }
        // pattern based styles (16 steps per bar, bar position taken from the section start)
        static const char* pats[] = { "", "x..x..x...x..x..", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "x.x.x.x.x.x.x.x.", "", "x.x.x.x.x.x.x.x.", "x....x..x.x....." };
        const char* pat = pats[std::clamp(style, 0, 7)];
        std::vector<double> onsets;
        const int firstStep = (int) std::lround(sp.start * 4.0), lastStep = (int) std::lround((sp.start + L) * 4.0);
        for (int st = firstStep; st < lastStep; ++st) {
            const char ch = pat[st % 16];
            bool on = ch == 'x';
            if (on && st != firstStep) on = rng.chance(0.4f + 0.6f * ps.density);
            if (!on && ch == '.' && ps.variation > 0.f && rng.chance(ps.variation * 0.12f * ps.density)) on = true;
            if (on) onsets.push_back((double) st * 0.25 - sp.start);
        }
        if (onsets.empty()) onsets.push_back(0.0);
        int arpIdx = 0;
        static const int updown[] = { 0, 1, 2, 3, 2, 1 };
        for (size_t k = 0; k < onsets.size(); ++k) {
            const double t = onsets[k];
            const double next = k + 1 < onsets.size() ? onsets[k + 1] : L;
            const double len = std::max(0.2, (next - t) * (style == 3 || style == 7 ? 0.7 : 0.92));
            const bool onBeat = std::fabs(t - std::floor(t)) < 1e-6;
            const float vel = 70.f + (onBeat ? 8.f : 0.f) + (t == 0 ? 6.f : 0.f);
            if (style == 2 || style == 6) {
                const size_t n = notes.size();
                size_t idx;
                if (style == 2) idx = (size_t) (arpIdx % (int) n);
                else idx = (size_t) (updown[arpIdx % 6] % (int) n);
                ++arpIdx;
                add(t, (next - t) * 0.95, notes[idx], vel);
            } else {
                for (int p : notes) add(t, len, p, vel - (&p - &notes[0] == 0 ? 0.f : 3.f));
            }
        }
    }
}

// ---- bass ---------------------------------------------------------------------------------
void renderBass(const Ctx& c, std::vector<Note>& out) {
    const auto& ps = c.s.part[PartBass];
    if (!ps.on || c.spans.empty() || c.kind == SecIntro) return;
    Rng rng(ps.seed * 17u + (uint32_t) c.kind * 613u);
    const float vs = velScale(ps);
    for (size_t si = 0; si < c.spans.size(); ++si) {
        const auto& sp = c.spans[si];
        const auto* nx = &c.spans[(si + 1) % c.spans.size()];
        const int rootPc = mod12(c.s.keyRoot + sp.off);
        int base = placeRoot(rootPc, 36 + 12 * ps.octave);
        if (ps.style == 6) base = placeRoot(rootPc, 28 + 12 * ps.octave);
        const auto iv = chordIntervals(sp.type);
        const int third = iv.size() > 1 ? iv[1] : 7, fifth = iv.size() > 2 ? iv[2] : 7;
        auto add = [&](double t, double len, int pitch, float vel) {
            if (t >= sp.len - 1e-9) return;
            Note n; n.part = PartBass; n.start = sp.start + t; n.len = std::max(0.08, std::min(len, sp.len - t)); n.pitch = std::clamp(pitch, 24, 70); n.vel = clampVel(vel * vs);
            out.push_back(n);
        };
        const double L = sp.len;
        switch (ps.style) {
            case 0: add(0, L * 0.97, base, 92.f); break;
            case 1:
                for (double t = 0; t < L - 1e-9; t += 0.5) {
                    if (t > 0 && !rng.chance(0.55f + 0.45f * ps.density)) continue;
                    int p = base;
                    if (t > 0 && rng.chance(ps.variation * 0.25f)) p = base + (rng.chance(0.5f) ? 12 : fifth);
                    add(t, 0.45, p, std::fmod(t, 1.0) < 1e-6 ? 96.f : 82.f);
                }
                break;
            case 2:
                for (double t = 0; t < L - 1e-9; t += 1.0) {
                    const int beat = (int) t % 4;
                    int p = base; if (beat == 2) p = base + fifth; else if (beat == 3 && ps.density > 0.5f) p = base;
                    add(t, 0.9, p, beat == 0 ? 96.f : 84.f);
                    if (ps.density > 0.75f && beat == 1) add(t + 0.5, 0.45, base, 78.f);
                }
                break;
            case 3:
                for (double t = 0; t < L - 1e-9; t += 0.5) {
                    const bool up = std::fmod(t, 1.0) > 0.4;
                    add(t, 0.45, up ? base + 12 : base, up ? 80.f : 96.f);
                }
                break;
            case 4: {                                            // walking quarters
                const int nextRoot = placeRoot(mod12(c.s.keyRoot + nx->off), base - 5);
                for (double t = 0; t < L - 1e-9; t += 1.0) {
                    const int beat = (int) t % 4;
                    int p = base;
                    if (beat == 1) p = base + (rng.chance(0.5f) ? third : fifth);
                    else if (beat == 2) p = base + fifth;
                    else if (beat == 3) {
                        const int dir = nextRoot >= base ? -1 : 1;
                        p = nextRoot + dir * (rng.chance(0.5f) ? 1 : 2);
                        if (rng.chance(1.f - ps.variation)) p = base + fifth;
                    }
                    add(t, 0.95, p, beat == 0 ? 96.f : 84.f);
                }
                break;
            }
            case 5: {
                static const char* pat = "x..x..x.x..x..x.";
                const int first = (int) std::lround(sp.start * 4.0), last = (int) std::lround((sp.start + L) * 4.0);
                for (int st = first; st < last; ++st) {
                    if (pat[st % 16] != 'x') continue;
                    if (st != first && !rng.chance(0.5f + 0.5f * ps.density)) continue;
                    const int p = (st != first && rng.chance(ps.variation * 0.3f)) ? base + fifth : base;
                    add((double) st * 0.25 - sp.start, 0.4, p, st == first ? 100.f : 86.f);
                }
                break;
            }
            case 7: {                                            // walking jazz: chord tones, scale steps, approach into the next root
                const int nextRoot = placeRoot(mod12(c.s.keyRoot + nx->off), 36 + 12 * ps.octave);
                const int nIdx = (int) std::lround(L);
                int prev = base;
                for (int b = 0; b < std::max(1, nIdx); ++b) {
                    const double t = (double) b;
                    int p = base;
                    const bool last = (b == nIdx - 1) && nIdx > 1;
                    if (b == 0) p = base;
                    else if (last) {
                        // approach: half step or scale step from above or below the next root
                        const int fromAbove = prev >= nextRoot ? 1 : -1;               // approach from the side we are on
                        int a = nextRoot + fromAbove;
                        if (rng.chance(0.5f * (1.f - ps.variation) + 0.15f)) a = snapToScale(nextRoot + fromAbove * 2, c.s.keyRoot, c.s.scale);
                        p = a;
                    } else {
                        const int cands[] = { base + third, base + fifth, base + fifth + 2, base + 12, base + (iv.size() > 3 ? iv[3] : 10) };
                        int best = cands[0], bestScore = -1000;
                        for (int ci = 0; ci < 5; ++ci) {
                            int cand = cands[ci];
                            if (cand > base + 12) cand -= 12;
                            cand = snapToScale(cand, c.s.keyRoot, c.s.scale);
                            int score = -std::abs(cand - prev);                       // stepwise
                            if (b == nIdx - 2) score -= std::abs(cand - nextRoot) / 2;  // head toward the next root
                            if (cand == prev) score -= 20;
                            if (std::abs(cand - prev) > 7) score -= 8;
                            score += rng.i(3);
                            if (score > bestScore) { bestScore = score; best = cand; }
                        }
                        p = best;
                    }
                    prev = p;
                    add(t, 0.97, p, b == 0 ? 96.f : 84.f);
                }
                break;
            }
            case 8: {                                            // root-fifth country: root on 1, low fifth on 3, bar by bar
                const int lowFifth = base + fifth - 12;
                for (double t = 0; t < L - 1e-9; t += 2.0) {
                    const bool one = std::fmod(t, 4.0) < 1e-6;
                    add(t, 1.85, one ? base : lowFifth, one ? 98.f : 86.f);
                    if (ps.density > 0.65f && L - t > 1.9) add(t + 1.5, 0.4, one ? base : lowFifth, 72.f);
                }
                if (ps.variation > 0.5f && L >= 4) add(L - 0.5, 0.4, nx->off == sp.off ? base + 2 : placeRoot(mod12(c.s.keyRoot + nx->off), base - 6), 80.f);
                break;
            }
            default:                                             // 808 sub
                add(0, L * 0.95, base, 100.f);
                if (L >= 4 && ps.density > 0.5f && rng.chance(0.4f + ps.variation * 0.5f)) {
                    out.back().len = std::min(out.back().len, L - 0.75);
                    add(L - 0.5, 0.45, base, 88.f);
                }
                break;
        }
    }
}

// ---- melody -------------------------------------------------------------------------------
void renderMelody(const Ctx& c, std::vector<Note>& out) {
    const auto& ps = c.s.part[PartMelody];
    if (!ps.on || c.spans.empty() || c.kind == SecIntro) return;
    Rng rng(ps.seed * 13u + (uint32_t) c.kind * 389u);
    const float vs = velScale(ps);
    const int span = std::clamp(c.s.melodySpan, 5, 26);
    int lo = 72 + 12 * ps.octave - span / 2;
    if (c.kind == SecChorus) lo += 3;
    const int hi = lo + span;
    std::vector<int> pool;
    for (int n = lo; n <= hi; ++n) if (inScale(mod12(n), c.s.keyRoot, c.s.scale)) pool.push_back(n);
    if (pool.size() < 3) return;

    const int style = ps.style;
    // ---- rhythm templates (one per bar of a 4-bar phrase) ----
    auto makeBar = [&](int barInPhrase) {
        std::array<bool, 16> r {};
        float scale = 1.f;
        switch (style) { case 0: scale = 1.0f; break; case 1: scale = 1.0f; break; case 2: scale = 0.5f; break; case 3: scale = 1.25f; break; case 4: scale = 1.0f; break; default: scale = 0.9f; }
        const float d = 0.4f + 1.2f * ps.density;
        for (int st = 0; st < 16; ++st) {
            float p = kStepWeight[st] * d * scale;
            if (style == 1 && st % 2 == 0) p = std::max(p, 0.9f);
            if (style == 3 && st % 2 == 1) p = std::max(p, 0.5f);
            if (style == 4 && st % 2 == 0) p = std::max(p, 0.85f);
            if (style == 0 && (st == 6 || st == 10 || st == 14)) p += 0.25f;                    // syncopation
            if (style == 5) { if (barInPhrase % 2 == 0 && st > 9) p = 0; if (barInPhrase % 2 == 1 && st < 6) p = 0; }
            r[(size_t) st] = rng.chance(std::min(p, 1.f));
        }
        bool any = false; for (bool b : r) any |= b;
        if (!any) r[style == 5 && barInPhrase % 2 ? 8 : 0] = true;
        return r;
    };
    const auto rhythmA = makeBar(0), rhythmB = makeBar(1);

    struct Mem { int step; int pitch; };
    std::vector<Mem> motif;                                      // pitches of bar 0 of the current phrase
    int prev = pool[pool.size() / 2];
    int repeatCount = 0;
    const int totalBars = c.bars;
    const double barLen = 4.0;
    for (int bar = 0; bar < totalBars; ++bar) {
        const int bip = bar % 4;                                  // bar in phrase
        std::array<bool, 16> r = (bip == 0 || bip == 2) ? rhythmA : rhythmB;
        if (bip == 3) { r[14] = r[14] && rng.chance(0.6f); r[15] = false; }                        // leave a breath before the next phrase
        if (style == 2 && bip == 1 && rng.chance(0.6f)) r = {};                                    // sparse: rest bars
        std::vector<int> steps;
        for (int st = 0; st < 16; ++st) if (r[(size_t) st]) steps.push_back(st);
        if (bip == 0) motif.clear();
        for (size_t k = 0; k < steps.size(); ++k) {
            const int st = steps[k];
            const double t = bar * barLen + st * 0.25;
            const auto* sp = spanAt(c.spans, t);
            if (!sp) continue;
            const int rootPc = mod12(c.s.keyRoot + sp->off);
            std::vector<int> tonePcs;
            for (int v : chordIntervals(sp->type)) tonePcs.push_back(mod12(rootPc + v));
            auto isTone = [&](int n) { return std::find(tonePcs.begin(), tonePcs.end(), mod12(n)) != tonePcs.end(); };
            const bool strong = st % 4 == 0;
            const bool last = k + 1 == steps.size() && bip == 3;
            int pitch = prev;
            // motif repetition: bar 2 of the phrase mirrors bar 0
            bool reused = false;
            if (bip == 2 && !motif.empty()) {
                for (auto& m : motif) if (m.step == st && rng.chance(1.f - ps.variation * 0.6f)) { pitch = m.pitch; reused = true; ++repeatCount; break; }
            }
            if (!reused) {
                const double ph = ((double) bip * 16 + st) / 64.0;
                double target01 = 0.5;
                switch (c.s.contour) {
                    case 0: target01 = std::sin(ph * 3.14159265); break;
                    case 1: target01 = ph; break;
                    case 2: target01 = 1.0 - ph; break;
                    case 3: target01 = 0.5 + 0.5 * std::sin(ph * 6.2831853); break;
                    default: target01 = 0.5; break;
                }
                const double target = lo + target01 * (hi - lo);
                std::vector<double> w(pool.size());
                double wmax = -1e9;
                for (size_t i = 0; i < pool.size(); ++i) {
                    const int n = pool[i];
                    double sc_ = -0.30 * std::fabs(n - target) - 0.42 * std::fabs(n - prev);
                    if (std::abs(n - prev) > 7) sc_ -= 2.0;
                    if (n == prev) sc_ -= (style == 3 ? 0.4 : 1.2);
                    if (strong && isTone(n)) sc_ += 3.0;
                    if (!strong && isTone(n)) sc_ += 0.6;
                    if (last) sc_ += isTone(n) ? (mod12(n) == rootPc ? 6.0 : 4.0) : -3.0;
                    if (style == 4 && isTone(n)) sc_ += 3.0;
                    w[i] = sc_; wmax = std::max(wmax, sc_);
                }
                const double temp = 0.5 + 1.5 * ps.variation;
                double sum = 0;
                for (auto& x : w) { x = std::exp((x - wmax) / temp); sum += x; }
                double pick = (double) rng.f() * sum, acc = 0; size_t chosen = 0;
                for (size_t i = 0; i < w.size(); ++i) { acc += w[i]; if (pick <= acc) { chosen = i; break; } }
                pitch = pool[chosen];
            }
            if (bip == 0) motif.push_back({ st, pitch });
            prev = pitch;
            const double nextT = k + 1 < steps.size() ? bar * barLen + steps[k + 1] * 0.25 : (bar + 1) * barLen;
            double len = (nextT - t) * 0.92;
            if (style == 2) len = std::min(len, 3.0);
            if (style == 3) len = std::min(len, 0.45);
            if (style == 4) len = std::min(len, 0.5);
            if (last) len = std::min((bar + 1) * barLen - t, 2.0) * 0.98;
            Note n; n.part = PartMelody; n.start = t; n.len = std::max(0.1, len); n.pitch = pitch;
            n.vel = clampVel((strong ? 88.f : 76.f) * vs);
            out.push_back(n);
        }
    }
}

// ---- drums --------------------------------------------------------------------------------
void renderDrums(const Ctx& c, std::vector<Note>& out) {
    const auto& ps = c.s.part[PartDrums];
    if (!ps.on) return;
    Rng rng(ps.seed * 7u + (uint32_t) c.kind * 211u);
    const float vs = velScale(ps);
    int style = std::clamp(ps.style, 0, 7);
    DrumPattern pat = kDrums[style];
    if (c.kind == SecBridge && style != 5 && style != 7) pat = kDrums[5];      // bridge drops to half-time
    const bool intro = c.kind == SecIntro, chorus = c.kind == SecChorus;
    auto add = [&](double t, int note, float vel, double len = 0.2) {
        Note n; n.part = PartDrums; n.start = t; n.len = len; n.pitch = note; n.vel = clampVel(vel * vs);
        out.push_back(n);
    };
    const int totalSteps = c.bars * 16;
    for (int st = 0; st < totalSteps; ++st) {
        const int ps16 = st % 16;
        const int bar = st / 16;
        const double t = st * 0.25;
        const bool lastBar = bar == c.bars - 1;
        auto lane = [&](const char* p, int note, float base, float keepProb, bool allowGhost) {
            const char ch = p[ps16];
            if (ch == '.') return;
            if (ch == 'g' && !allowGhost) return;
            if (ch != 'X' && !rng.chance(keepProb)) return;
            float v = base;
            if (ch == 'X') v = base + 12.f; else if (ch == 'g') v = base - 30.f;
            v *= 1.f + (rng.f() - 0.5f) * 0.18f * c.s.humanize;
            add(t, note, v);
        };
        const float dens = 0.55f + 0.45f * ps.density;
        lane(pat.kick, gm::kick, 96.f, dens, true);
        if (!intro) lane(pat.snare, pat.snareNote, 92.f, 1.f, ps.density > 0.3f);
        lane(pat.hat, gm::hatClosed, 66.f, intro ? 0.9f : dens, ps.density > 0.5f);
        if (chorus || style == 1 || style == 5 || style == 3 || style == 6) lane(pat.open, gm::hatOpen, 70.f, chorus ? 0.9f : 0.8f, true);
        if (!intro) lane(pat.extra, pat.extraNote, 70.f, 0.9f, true);
        // trap rolls and extra ghost snares add variation
        if (style == 2 && ps16 % 4 == 3 && rng.chance(ps.variation * 0.5f * ps.density)) {
            add(t, gm::hatClosed, 62.f, 0.1); add(t + 0.125, gm::hatClosed, 54.f, 0.1);
        }
        if (style != 7 && ps16 % 2 == 1 && pat.snare[ps16] == '.' && ps.density > 0.55f && rng.chance(0.07f * ps.variation * ps.density)) add(t, pat.snareNote, 38.f);
        // crash at the start of a chorus
        if (chorus && st == 0) add(0.0, gm::crash, 100.f, 1.5);
        // fill in the last beat of the last bar of a phrase section
        if (lastBar && !intro && ps16 >= 12 && c.bars >= 2 && ps.variation > 0.15f && (c.occurrence >= 0)) {
            if (ps16 == 12) {
                static const int toms[] = { gm::snare, gm::tomHigh, gm::tomMid, gm::tomLow };
                const bool doFill = rng.chance(0.4f + 0.6f * ps.variation);
                if (doFill) for (int k = 0; k < 4; ++k) {
                    if (c.bars >= 1 && k < 4) add(t + k * 0.25, toms[(k + rng.i(2)) % 4], 74.f + k * 6.f);
                }
            }
        }
    }
    // remove straight pattern hits that collide with a fill (same step, any note) on the last beat
    if (c.bars >= 2) {
        const double fillStart = (c.bars * 4.0) - 1.0;
        bool hasFill = false;
        for (auto& n : out) if (n.part == PartDrums && n.start >= fillStart && (n.pitch == gm::tomHigh || n.pitch == gm::tomMid || n.pitch == gm::tomLow)) hasFill = true;
        if (hasFill)
            out.erase(std::remove_if(out.begin(), out.end(), [&](const Note& n) {
                return n.part == PartDrums && n.start >= fillStart && (n.pitch == gm::kick || n.pitch == gm::hatClosed || n.pitch == gm::hatOpen); }), out.end());
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------
std::vector<Note> renderSection(const SongSettings& s, int idx, double offset, int occurrence) {
    std::vector<Note> notes;
    if (idx < 0 || idx >= kSections) return notes;
    const auto& sec = s.sec[(size_t) idx];
    if (sec.kind == SecOff) return notes;
    Ctx c { s, sec.kind, std::max(1, sec.bars), occurrence, 4.0 * std::max(1, sec.bars), {}, scaleIsMinorish(s.scale) };
    c.spans = buildSpans(s, progForSection(sec.kind), c.length);
    renderChords(c, notes);
    renderBass(c, notes);
    renderMelody(c, notes);
    renderDrums(c, notes);

    // swing on odd sixteenths, outro fade, velocity humanize
    Rng hum(s.part[PartChords].seed * 3u + (uint32_t) idx * 91u);
    const double swingBeats = s.swing * 0.0833;
    for (auto& n : notes) {
        const double st16 = n.start * 4.0;
        const long r = std::lround(st16);
        if (std::fabs(st16 - (double) r) < 1e-6 && (r & 1) && swingBeats > 0) n.start += swingBeats;
        if (sec.kind == SecOutro) {
            const float f = 1.f - 0.45f * (float) (n.start / c.length);
            n.vel = clampVel((float) n.vel * f);
        }
        if (n.part != PartDrums && s.humanize > 0.f) n.vel = clampVel((float) n.vel * (1.f + (hum.f() - 0.5f) * 0.25f * s.humanize));
        n.len = std::min(n.len, std::max(0.05, c.length - 0.01 - n.start));
        n.start += offset;
    }
    std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
    return notes;
}

std::vector<Note> renderLoop(const SongSettings& s, int loopSel, double* totalBeats) {
    std::vector<Note> out;
    double t = 0;
    std::array<int, NumSectionKinds> seen {};
    for (int i = 0; i < kSections; ++i) {
        const auto& sec = s.sec[(size_t) i];
        if (sec.kind == SecOff) continue;
        const int occ = seen[(size_t) sec.kind]++;
        if (loopSel >= 1 && loopSel != i + 1) continue;
        auto part = renderSection(s, i, t, occ);
        out.insert(out.end(), part.begin(), part.end());
        t += sectionBeats(sec);
    }
    if (totalBeats) *totalBeats = t;
    return out;
}

// ---------------------------------------------------------------------------------------------
namespace {
void putVlq(std::vector<uint8_t>& b, uint32_t v) {
    uint8_t tmp[5]; int n = 0;
    tmp[n++] = (uint8_t) (v & 0x7f);
    while ((v >>= 7) > 0) tmp[n++] = (uint8_t) (0x80 | (v & 0x7f));
    while (n > 0) b.push_back(tmp[--n]);
}
void put32(std::vector<uint8_t>& b, uint32_t v) { for (int i = 3; i >= 0; --i) b.push_back((uint8_t) (v >> (8 * i))); }
void put16(std::vector<uint8_t>& b, uint16_t v) { b.push_back((uint8_t) (v >> 8)); b.push_back((uint8_t) v); }
void putMeta(std::vector<uint8_t>& b, uint32_t delta, uint8_t type, const std::vector<uint8_t>& data) {
    putVlq(b, delta); b.push_back(0xff); b.push_back(type); putVlq(b, (uint32_t) data.size()); b.insert(b.end(), data.begin(), data.end());
}
void putTrack(std::vector<uint8_t>& file, const std::vector<uint8_t>& body) {
    file.insert(file.end(), { 'M', 'T', 'r', 'k' }); put32(file, (uint32_t) body.size()); file.insert(file.end(), body.begin(), body.end());
}
}

std::vector<uint8_t> exportMidi(const std::vector<Note>& notes, double bpm, unsigned partMask, const char* title) {
    constexpr int ppq = 480;
    std::vector<uint8_t> f;
    int tracks = 1;
    for (int p = 0; p < NumParts; ++p) if (partMask & (1u << p)) ++tracks;
    f.insert(f.end(), { 'M', 'T', 'h', 'd' }); put32(f, 6); put16(f, 1); put16(f, (uint16_t) tracks); put16(f, ppq);
    {   // tempo track
        std::vector<uint8_t> t;
        const std::string name = title ? title : "Song Coach";
        putMeta(t, 0, 0x03, std::vector<uint8_t>(name.begin(), name.end()));
        const uint32_t mpq = (uint32_t) std::lround(60000000.0 / std::clamp(bpm, 20.0, 400.0));
        putMeta(t, 0, 0x51, { (uint8_t) (mpq >> 16), (uint8_t) (mpq >> 8), (uint8_t) mpq });
        putMeta(t, 0, 0x58, { 4, 2, 24, 8 });
        putMeta(t, 0, 0x2f, {});
        putTrack(f, t);
    }
    for (int p = 0; p < NumParts; ++p) {
        if (!(partMask & (1u << p))) continue;
        struct Ev { long tick; int order; uint8_t status, d1, d2; };
        std::vector<Ev> evs;
        const uint8_t ch = (uint8_t) partChannel(p);
        for (auto& n : notes) {
            if (n.part != p) continue;
            const long a = std::lround(n.start * ppq);
            const long b = std::max(a + 1, std::lround((n.start + n.len) * ppq));
            evs.push_back({ a, 1, (uint8_t) (0x90 | ch), (uint8_t) n.pitch, (uint8_t) n.vel });
            evs.push_back({ b, 0, (uint8_t) (0x80 | ch), (uint8_t) n.pitch, 0 });
        }
        std::stable_sort(evs.begin(), evs.end(), [](const Ev& x, const Ev& y) { return x.tick != y.tick ? x.tick < y.tick : x.order < y.order; });
        std::vector<uint8_t> t;
        const std::string name = std::string(partName(p));
        putMeta(t, 0, 0x03, std::vector<uint8_t>(name.begin(), name.end()));
        long last = 0;
        for (auto& e : evs) { putVlq(t, (uint32_t) (e.tick - last)); last = e.tick; t.push_back(e.status); t.push_back(e.d1); t.push_back(e.d2); }
        putMeta(t, 0, 0x2f, {});
        putTrack(f, t);
    }
    return f;
}

} // namespace sc
