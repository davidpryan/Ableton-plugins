#include "GrooveEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace gl {

namespace {
template <class T> T clampT(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

const char* kStyleNames[kNumStyles] = { "2-Step", "UK Garage", "Dubstep", "Speed Garage", "Grime 140", "Broken Beat" };
const char* kLaneNames[kLanes] = { "Kick", "Snare", "Clap", "C-Hat", "O-Hat", "Rim", "Perc", "Shaker" };
const char* kRandNames[kNumRandModes] = { "Fill", "Sparse", "Offbeat", "Euclid", "Mutate" };
const char* kRateNames[kNumRates] = { "1/8", "1/16", "1/16T", "1/32" };
const char* kGridNames[kNumGrids] = { "1/8", "1/16", "1/32" };
const int kLaneNotes[kLanes] = { 36, 38, 39, 42, 46, 37, 47, 70 };
const float kLaneVel[kLanes] = { 112.f, 108.f, 100.f, 84.f, 92.f, 88.f, 90.f, 76.f };

// 16-step weight templates per style and lane. '.' = never, '1'..'9' = 10%..90%, 'X' = always.
// lanes: Kick, Snare, Clap, Hat Closed, Hat Open, Rim, Perc, Shaker
const char* kTemplates[kNumStyles][kLanes] = {
    // 2-Step
    { "X.....2...X..3..", "....X.2.....X.3.", "....6.......6...", "5.X.5.X.5.X.5.X.", "......X.......X.", "..3..6..3..6....", "3...2..5...3..4.", "4545454545454545" },
    // UK Garage
    { "X..2..X...X..3..", "....X.......X.2.", "....5.......5...", "X.5.X.5.X.5.X.5.", "..4...X...4...X.", "3..4..3..4..3...", "..3.5...3...5.3.", "3535353535353535" },
    // Dubstep half-time
    { "X.....3.....6...", "......2.X.....3.", "........6.......", "X.5.X.5.X.5.X.5.", "..3.........6...", "..2.....2......3.", "4...3...5...3..2", "2323232323232323" },
    // Speed Garage
    { "X...X...X...X...", "....X.....5.X...", "....6.......6...", "6565656565656565", "..X...X...X...X.", "3.....3.....3...", "..2...3...2...4.", "4444444444444444" },
    // Grime 140
    { "X.....X..2..X...", "....X.......X..3", "....7.......7...", "6.X.6.X.6.X.6.X.", "...2...2...2...6", "..5...3...5...3.", "3...4...3...4...", "2.2.2.2.2.2.2.2." },
    // Broken Beat
    { "X..4.4..X.2.4...", "....X..3.2..X..3", ".......3....6...", "6.4.6.4.6.4.6.4.", "..3...2...3...5.", "2..5..2..5..2..5", "..4..3.4..3..4.3", "3.3.3.3.3.3.3.3." },
};

uint32_t mix(uint32_t h) {
    h ^= h >> 16; h *= 0x7feb352dU; h ^= h >> 15; h *= 0x846ca68bU; h ^= h >> 16;
    return h;
}

void putVar(std::vector<uint8_t>& v, uint32_t x) {
    uint8_t buf[5]; int n = 0;
    buf[n++] = x & 0x7f;
    while ((x >>= 7) != 0) buf[n++] = (uint8_t)((x & 0x7f) | 0x80);
    while (n > 0) v.push_back(buf[--n]);
}
void put32(std::vector<uint8_t>& v, uint32_t x) { for (int s = 24; s >= 0; s -= 8) v.push_back((uint8_t)(x >> s)); }
void put16(std::vector<uint8_t>& v, uint32_t x) { v.push_back((uint8_t)(x >> 8)); v.push_back((uint8_t) x); }

bool isHatLane(int lane) { return lane == 3 || lane == 4 || lane == 7; }

uint8_t makeVel(int lane, float w, float var, uint32_t seed, int i) {
    float v = kLaneVel[lane] * (0.72f + 0.28f * w) + (rand01(seed, (uint32_t)(lane * 64 + i), 5) - 0.5f) * var * 26.f;
    if (isHatLane(lane)) v += (i % 4 == 0) ? 8.f : ((i % 2 == 1) ? -6.f : 0.f);
    return (uint8_t) clampT((int) std::lround(v), 1, 127);
}
} // namespace

const char* styleName(int s) { return kStyleNames[clampT(s, 0, kNumStyles - 1)]; }
const char* laneName(int l) { return kLaneNames[clampT(l, 0, kLanes - 1)]; }
const char* randModeName(int m) { return kRandNames[clampT(m, 0, kNumRandModes - 1)]; }
const char* rateName(int r) { return kRateNames[clampT(r, 0, kNumRates - 1)]; }
const char* gridName(int g) { return kGridNames[clampT(g, 0, kNumGrids - 1)]; }
int defaultLaneNote(int l) { return kLaneNotes[clampT(l, 0, kLanes - 1)]; }
double rateBeats(int r) { static const double v[kNumRates] = { 0.5, 0.25, 1.0 / 6.0, 0.125 }; return v[clampT(r, 0, kNumRates - 1)]; }
double gridBeats(int g) { static const double v[kNumGrids] = { 0.5, 0.25, 0.125 }; return v[clampT(g, 0, kNumGrids - 1)]; }

uint32_t hash32(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t h = mix(a + 0x9E3779B9U);
    h = mix(h ^ (b + 0x85EBCA6BU));
    h = mix(h ^ (c * 0xC2B2AE35U + 0x27D4EB2FU));
    h = mix(h ^ (d * 0x165667B1U + 0x1B873593U));
    return h;
}
float rand01(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return (float)(hash32(a, b, c, d) >> 8) / 16777216.f; }

// ---------------------------------------------------------------------------------------------
std::string encodeBank(const Bank& b) {
    static const char* hex = "0123456789abcdef";
    std::string s = "GL1";
    for (const auto& pat : b.p)
        for (const auto& lane : pat.s)
            for (const auto& st : lane)
                for (uint8_t byte : { st.vel, st.prob, st.ratchet }) { s.push_back(hex[byte >> 4]); s.push_back(hex[byte & 15]); }
    return s;
}

bool decodeBank(const std::string& s, Bank& out) {
    const size_t expected = 3 + (size_t) 2 * kLanes * kMaxSteps * 3 * 2;
    if (s.size() != expected || s.compare(0, 3, "GL1") != 0) return false;
    auto nib = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); };
    Bank b;
    size_t pos = 3;
    for (auto& pat : b.p)
        for (auto& lane : pat.s)
            for (auto& st : lane) {
                int vals[3];
                for (int& v : vals) {
                    const int hi = nib(s[pos]), lo = nib(s[pos + 1]);
                    if (hi < 0 || lo < 0) return false;
                    v = hi * 16 + lo; pos += 2;
                }
                st.vel = (uint8_t) clampT(vals[0], 0, 127);
                st.prob = (uint8_t) clampT(vals[1], 0, 100);
                st.ratchet = (uint8_t) clampT(vals[2], 1, 4);
            }
    out = b;
    return true;
}

// ---------------------------------------------------------------------------------------------
float templateWeight(int style, int lane, int step16) {
    style = clampT(style, 0, kNumStyles - 1); lane = clampT(lane, 0, kLanes - 1);
    const char c = kTemplates[style][lane][((step16 % 16) + 16) % 16];
    if (c == 'X') return 1.f;
    if (c >= '1' && c <= '9') return (float)(c - '0') / 10.f;
    return 0.f;
}

void clearPattern(Pattern& p, uint32_t lockMask) {
    for (int l = 0; l < kLanes; ++l)
        if (!(lockMask & (1u << l))) p.s[(size_t) l].fill(Step {});
}

int countHits(const Pattern& p, int lane) {
    int n = 0;
    for (const auto& st : p.s[(size_t) lane]) n += st.vel > 0;
    return n;
}

void generate(Pattern& p, const GenOptions& o) {
    const int steps = clampT(o.steps, 4, kMaxSteps);
    const float dens = clampT(o.density, 0.f, 1.f), var = clampT(o.variation, 0.f, 1.f);
    const float e = 2.2f - 1.8f * dens;
    for (int lane = 0; lane < kLanes; ++lane) {
        if (o.lockMask & (1u << lane)) continue;
        auto& L = p.s[(size_t) lane];
        L.fill(Step {});
        for (int i = 0; i < steps; ++i) {
            const uint32_t slot = (uint32_t)(lane * 64 + i);
            const float w = templateWeight(o.style, lane, i);
            const float vary = var * (i >= 16 ? 1.f : 0.6f);
            Step st;
            if (w > 0.f) {
                float pOn = std::pow(w, e);
                pOn = clampT(pOn + (rand01(o.seed, slot, 3, (uint32_t) o.style) - 0.5f) * vary * 0.8f, 0.f, 1.f);
                const bool core = (lane == 0 && i == 0);
                if (w >= 1.f && !core && rand01(o.seed, slot, 6) < vary * 0.15f * (1.f - dens * 0.5f)) pOn = 0.f;
                if (core) pOn = 1.f;
                if (o.probabilistic) {
                    if (pOn < 0.04f) continue;
                    st.vel = makeVel(lane, w, var, o.seed, i);
                    st.prob = (uint8_t)(pOn >= 0.97f || w >= 1.f ? 100 : clampT((int) std::lround(100.f * pOn), 5, 100));
                } else if (rand01(o.seed, slot, 1, (uint32_t) o.style) < pOn) {
                    st.vel = makeVel(lane, w, var, o.seed, i);
                } else continue;
            } else if (var > 0.f && rand01(o.seed, slot, 4) < var * 0.07f * (0.3f + dens)) {
                st.vel = (uint8_t) clampT((int) std::lround(makeVel(lane, 0.3f, var, o.seed, i) * 0.6f), 1, 127);
                if (o.probabilistic) st.prob = (uint8_t)(20 + (int)(rand01(o.seed, slot, 8) * 35.f));
            } else continue;
            if (isHatLane(lane) && st.vel > 0 && rand01(o.seed, slot, 7) < var * 0.12f * dens)
                st.ratchet = rand01(o.seed, slot, 9) < 0.25f ? 3 : 2;
            L[(size_t) i] = st;
        }
        for (int i = steps; i < kMaxSteps; ++i) L[(size_t) i] = Step {};
    }
}

void mutate(Pattern& p, const GenOptions& o, float amount) {
    const int steps = clampT(o.steps, 4, kMaxSteps);
    amount = clampT(amount, 0.f, 1.f);
    for (int lane = 0; lane < kLanes; ++lane) {
        if (o.lockMask & (1u << lane)) continue;
        for (int i = 0; i < steps; ++i) {
            const uint32_t slot = (uint32_t)(lane * 64 + i);
            auto& st = p.s[(size_t) lane][(size_t) i];
            if (rand01(o.seed, slot, 10) >= amount * 0.5f) continue;
            const float w = templateWeight(o.style, lane, i);
            if (st.vel > 0) {
                if (!(lane == 0 && i == 0) && rand01(o.seed, slot, 11) < 0.4f) st = Step {};
                else st.vel = (uint8_t) clampT((int) st.vel + (int)((rand01(o.seed, slot, 12) - 0.5f) * 30.f), 1, 127);
            } else if ((w > 0.f && rand01(o.seed, slot, 13) < w * 0.8f) || rand01(o.seed, slot, 14) < 0.04f) {
                st.vel = makeVel(lane, std::max(w, 0.3f), o.variation, o.seed, i);
                st.prob = 100; st.ratchet = 1;
            }
        }
    }
}

void randomizeLane(Pattern& p, int lane, int mode, const GenOptions& o, uint32_t salt) {
    lane = clampT(lane, 0, kLanes - 1);
    const int steps = clampT(o.steps, 4, kMaxSteps);
    const float dens = clampT(o.density, 0.f, 1.f);
    auto& L = p.s[(size_t) lane];
    GenOptions oo = o; oo.seed = hash32(o.seed, salt, (uint32_t) lane);
    if (mode == 4) {   // Mutate: only this lane
        oo.lockMask = ~(1u << lane);
        mutate(p, oo, std::max(0.35f, o.variation));
        return;
    }
    L.fill(Step {});
    const int k = clampT((int) std::lround(1.f + dens * steps * 0.5f), 1, steps);
    const int rot = (int)(hash32(oo.seed, 99) % (uint32_t) steps);
    for (int i = 0; i < steps; ++i) {
        const uint32_t slot = (uint32_t)(lane * 64 + i);
        const float r = rand01(oo.seed, slot, 21);
        bool on = false;
        switch (mode) {
            case 0: on = r < 0.25f + dens * 0.6f; break;                               // Fill
            case 1: on = r < 0.06f + dens * 0.3f; break;                               // Sparse
            case 2: on = (i % 4 != 0) ? r < 0.18f + dens * 0.5f : r < 0.04f; break;    // Offbeat
            case 3: on = (((i + rot) * k) % steps) < k; break;                         // Euclid
            default: break;
        }
        if (!on) continue;
        Step st;
        st.vel = makeVel(lane, mode == 3 ? 0.9f : 0.5f + 0.5f * rand01(oo.seed, slot, 22), o.variation, oo.seed, i);
        if (isHatLane(lane) && rand01(oo.seed, slot, 23) < o.variation * 0.15f) st.ratchet = 2;
        L[(size_t) i] = st;
    }
    for (int i = steps; i < kMaxSteps; ++i) L[(size_t) i] = Step {};
}

// ---------------------------------------------------------------------------------------------
double swingWarp(double t, double G, double s) {
    if (G <= 0.0 || s <= 0.0) return t;
    const double pair = 2.0 * G, k = std::floor(t / pair), x = t - k * pair;
    const double y = x < G ? x * (1.0 + s) : G * (1.0 + s) + (x - G) * (1.0 - s);
    return k * pair + y;
}

bool laneAudible(const SeqSettings& S, int lane) {
    bool anySolo = false;
    for (const auto& l : S.lane) anySolo |= l.solo;
    const auto& L = S.lane[(size_t) lane];
    return !L.mute && (!anySolo || L.solo);
}

Step effectiveStep(const Bank& b, const SeqSettings& S, int lane, int idx) {
    idx = clampT(idx, 0, kMaxSteps - 1);
    const Step& a = b.p[0].s[(size_t) lane][(size_t) idx];
    const Step& c = b.p[1].s[(size_t) lane][(size_t) idx];
    if (S.morph <= 0.001f) return a;
    if (S.morph >= 0.999f) return c;
    return rand01(S.seed, 7777, (uint32_t) lane, (uint32_t) idx) < S.morph ? c : a;
}

namespace {
bool stepTriggers(const Bank& b, const SeqSettings& S, int lane, long n, Step& st) {
    const auto& ls = S.lane[(size_t) lane];
    const int len = clampT(ls.len, 1, kMaxSteps);
    const long m = n + ls.rotate;
    const int idx = (int)(((m % len) + len) % len);
    const uint32_t pass = S.reroll ? (uint32_t)(n / len) : 0u;
    st = effectiveStep(b, S, lane, idx);
    if (st.vel == 0) return false;
    return st.prob >= 100 || rand01(S.seed, pass, (uint32_t) lane, (uint32_t) idx + 1000u) * 100.f < (float) st.prob;
}
} // namespace

void collectEvents(const Bank& bank, const SeqSettings& S, double b0, double b1, std::vector<NoteEvt>& out) {
    const double sb = S.stepBeats;
    if (!(sb > 0.0) || b1 <= b0) return;
    const long n0 = std::max(0L, (long) std::floor((b0 - 1.0) / sb)), n1 = (long) std::floor((b1 + 1.0) / sb);
    for (long n = n0; n <= n1; ++n) {
        for (int lane = 0; lane < kLanes; ++lane) {
            if (!laneAudible(S, lane)) continue;
            const auto& ls = S.lane[(size_t) lane];
            Step st;
            bool trig = stepTriggers(bank, S, lane, n, st);
            int vel = st.vel;
            if (!trig && ls.chainSrc > 0 && ls.chainSrc - 1 != lane) {
                Step ss;
                const int src = ls.chainSrc - 1;
                if (stepTriggers(bank, S, src, n, ss)) {
                    const int len = clampT(ls.len, 1, kMaxSteps);
                    const long m = n + ls.rotate;
                    const int idx = (int)(((m % len) + len) % len);
                    const uint32_t pass = S.reroll ? (uint32_t)(n / len) : 0u;
                    if (rand01(S.seed, pass, (uint32_t) lane, (uint32_t) idx + 2000u) < ls.chainProb) {
                        trig = true; vel = st.vel > 0 ? st.vel : 90;
                    }
                }
            }
            if (!trig) continue;
            const int r = clampT((int) st.ratchet, 1, 4);
            for (int k = 0; k < r; ++k) {
                const double nominal = (double) n * sb + (double) k * sb / r;
                const double t = swingWarp(nominal, S.swingGrid, S.swing) + (double) ls.shift * sb;
                if (t < b0 || t >= b1) continue;
                const int v = clampT((int) std::lround(vel * (1.0 - 0.1 * k)), 1, 127);
                out.push_back({ t, sb / r * 0.85, lane, ls.note, v });
            }
        }
    }
}

std::vector<uint8_t> exportMidiFile(const Bank& bank, const SeqSettings& S, int bars, double bpm) {
    constexpr int kPPQ = 480;
    bars = clampT(bars, 1, 64);
    if (!(bpm > 1.0)) bpm = 120.0;
    std::vector<NoteEvt> evs;
    collectEvents(bank, S, 0.0, bars * 4.0, evs);
    struct N { long on, off; int note, vel; };
    std::vector<N> notes;
    for (const auto& e : evs) {
        const long on = std::lround(e.beat * kPPQ);
        notes.push_back({ on, std::max(on + 1, std::lround((e.beat + e.lenBeats) * kPPQ)), e.note, e.vel });
    }
    std::stable_sort(notes.begin(), notes.end(), [](const N& a, const N& b) { return a.on < b.on; });
    for (size_t i = 0; i < notes.size(); ++i)
        for (size_t j = i + 1; j < notes.size(); ++j)
            if (notes[j].note == notes[i].note) {
                if (notes[j].on < notes[i].off) notes[i].off = std::max(notes[i].on + 1, notes[j].on);
                break;
            }
    struct Ev { long tick; int order; int note, vel; bool on; };
    std::vector<Ev> te;
    for (const auto& n : notes) { te.push_back({ n.on, 1, n.note, n.vel, true }); te.push_back({ n.off, 0, n.note, 0, false }); }
    std::stable_sort(te.begin(), te.end(), [](const Ev& a, const Ev& b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });

    std::vector<uint8_t> trk;
    static const char name[] = "Groove Lab";
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x03); trk.push_back((uint8_t)(sizeof(name) - 1));
    for (size_t i = 0; i + 1 < sizeof(name); ++i) trk.push_back((uint8_t) name[i]);
    const uint32_t us = (uint32_t) std::lround(60000000.0 / bpm);
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x51); trk.push_back(0x03);
    trk.push_back((uint8_t)(us >> 16)); trk.push_back((uint8_t)(us >> 8)); trk.push_back((uint8_t) us);
    long prev = 0;
    for (const auto& e : te) {
        putVar(trk, (uint32_t)(e.tick - prev)); prev = e.tick;
        trk.push_back(e.on ? 0x99 : 0x89); trk.push_back((uint8_t) e.note); trk.push_back((uint8_t) e.vel);
    }
    const long end = std::max(prev, (long) bars * 4 * kPPQ);
    putVar(trk, (uint32_t)(end - prev)); trk.push_back(0xFF); trk.push_back(0x2F); trk.push_back(0x00);

    std::vector<uint8_t> f { 'M', 'T', 'h', 'd' };
    put32(f, 6); put16(f, 0); put16(f, 1); put16(f, kPPQ);
    f.push_back('M'); f.push_back('T'); f.push_back('r'); f.push_back('k');
    put32(f, (uint32_t) trk.size());
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}

// ---------------------------------------------------------------------------------------------
HumResult humanize(const HumSettings& h, double bpm, double beat, int vel, uint32_t counter) {
    if (!(bpm > 1.0)) bpm = 120.0;
    const double G = h.gridBeats > 0.0 ? h.gridBeats : 0.25;
    const double q = std::round(beat / G) * G;
    const double t1 = beat + (double) h.quantize * (q - beat);
    const double t2 = swingWarp(t1, G, (double) h.swing);
    const double bpms = bpm / 60.0;
    const double rnd = (double)(rand01(h.seed, counter, 1) * 2.f - 1.f) * (double) h.spreadMs / 1000.0 * bpms;
    const double L = (double) std::max(0.f, h.latencyMs) / 1000.0 * bpms;
    double d = (t2 - beat) + rnd;
    if (d < -L) d = -L;
    HumResult r {};
    r.delayBeats = L + d;
    const double u = std::fmod(t1 / G + 1e-6, 2.0);
    const double sign = (u < 0 ? u + 2.0 : u) < 1.0 ? 1.0 : -1.0;
    const double v = vel + (double) h.velGroove * sign * 18.0 + (double)(rand01(h.seed, counter, 2) * 2.f - 1.f) * (double) h.velSpread * 30.0;
    r.vel = clampT((int) std::lround(v), 1, 127);
    r.ghost = h.ghostChance > 0.f && rand01(h.seed, counter, 3) < h.ghostChance;
    if (r.ghost) {
        r.ghostDelayBeats = r.delayBeats + h.ghostOffsetBeats;
        r.ghostVel = std::max(1, (int) std::lround(r.vel * (double) h.ghostVel));
        r.ghostLenBeats = std::min(h.ghostOffsetBeats * 0.5, 0.12);
    }
    return r;
}

} // namespace gl
