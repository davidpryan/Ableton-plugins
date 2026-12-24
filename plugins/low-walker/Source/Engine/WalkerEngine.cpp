#include "WalkerEngine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace lw {
namespace {
const double kRates[kNumRates] = { 4.0, 2.0, 1.0, 0.75, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
const char* kRateNames[kNumRates] = { "1/1", "1/2", "1/4", "3/16", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };
int clampi(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
float clampf(float v, float lo, float hi) { return std::isfinite(v) ? std::max(lo, std::min(hi, v)) : lo; }
}

double rateBeats(int i) { return kRates[clampi(i, 0, kNumRates - 1)]; }
const char* rateName(int i) { return kRateNames[clampi(i, 0, kNumRates - 1)]; }

const char* shapeName(int i) {
    static const char* n[kNumShapes] = {
        "Square x1", "Square x2", "Square x4", "Pulse x1", "Pulse x2", "Pulse x4", "Ramp x1", "Ramp x2", "Ramp x4",
        "Inv Square x1", "Inv Square x2", "Inv Square x4", "Inv Pulse x1", "Inv Pulse x2", "Inv Pulse x4",
        "Inv Ramp x1", "Inv Ramp x2", "Inv Ramp x4" };
    return n[clampi(i, 0, kNumShapes - 1)];
}

float shapeValue(int shape, double position) {
    shape = clampi(shape, 0, kNumShapes - 1);
    const bool inverted = shape >= 9;
    const int kind = (shape % 9) / 3;
    const int cycles = 1 << (shape % 3);
    double f = position * cycles;
    f -= std::floor(f);
    float v = kind == 0 ? (f >= 0.5 ? 1.f : 0.f) : kind == 1 ? (f >= 0.75 ? 1.f : 0.f) : (float) f;
    return inverted ? 1.f - v : v;
}

// Each bank orders 16 slots (two bars' worth of one note type) by musical weight, with a little
// per-variation jitter. A groove takes the first N slots, so a higher number is always busier.
bool grooveHit(bool offbeat, int bank, int groove, int slot) {
    bank = clampi(bank, 0, kNumBanks - 1);
    groove = clampi(groove, 0, kNumGrooves - 1);
    slot &= 15;
    static const float onWeights[kNumBanks][8]  = { { 10, 3, 6, 4, 9, 3, 7, 5 }, { 10, 5, 3, 8, 4, 9, 6, 2 } };
    static const float offWeights[kNumBanks][8] = { { 3, 5, 4, 9, 2, 6, 5, 10 }, { 4, 10, 8, 3, 5, 9, 2, 7 } };
    const int variation = groove % 4;
    const int hits = offbeat ? (groove * 16 + 31) / 63 : 1 + (groove * 15 + 31) / 63;

    auto score = [&](int s) {
        const float base = (offbeat ? offWeights : onWeights)[bank][s % 8];
        Rng r((uint64_t) (1 + s + 32 * variation + 256 * bank + (offbeat ? 1024 : 0)));
        float v = base + r.uni() * (variation == 0 ? 1.f : 6.f);
        if (! offbeat && s == 0) v += 100.f;    // on-beat grooves always anchor the downbeat
        return v;
    };
    const float mine = score(slot);
    int rank = 0;
    for (int s = 0; s < 16; ++s) {
        if (s == slot) continue;
        const float other = score(s);
        if (other > mine || (! (other < mine) && s < slot)) ++rank;
    }
    return rank < hits;
}

int applyMinorness(int semis, int level) {
    const int pc = ((semis % 12) + 12) % 12;
    const bool flatten = (level >= 1 && pc == 11) || (level >= 2 && pc == 4)
                      || (level >= 3 && pc == 9)  || (level >= 4 && pc == 2);
    return flatten ? semis - 1 : semis;
}

int degreeToSemitones(int degree, int minorness) {
    static const int major[7] = { 0, 2, 4, 5, 7, 9, 11 };
    const int oct = (degree >= 0 ? degree : degree - 6) / 7;
    return applyMinorness(12 * oct + major[degree - 7 * oct], minorness);
}

namespace {
// The scale degree a given step of a given line wants, before range and minorness.
int lineDegree(int line, int step, float movement) {
    Rng r((uint64_t) line * 7919u + (uint64_t) step);
    r.next();
    const bool strong = step % 8 == 0;
    if (r.uni() >= clampf(movement, 0.f, 1.f) * (strong ? 0.35f : 1.f)) return 0;
    // octave, fifth, third, seventh, sixth, second, fourth, fifth below, seventh below
    static const int degrees[] = { 7, 4, 2, 6, 5, 1, 3, -3, -1 };
    static const int weights[] = { 24, 20, 16, 12, 8, 6, 6, 5, 3 };
    int pick = r.range(0, 99);
    for (int i = 0; i < 9; ++i) { if (pick < weights[i]) return degrees[i]; pick -= weights[i]; }
    return 0;
}

int stepPitch(const Settings& s, int step, int minorness) {
    const int degree = lineDegree(s.line, step, s.movement);
    const int scaled = (int) std::lround(degree * clampf(s.range, 0.f, 2.f));
    return degreeToSemitones(scaled, clampi(minorness, 0, 4));
}
}

Steps generate(const Settings& s) {
    Steps out {};
    const int steps = clampi(s.steps, kMinSteps, kMaxSteps);
    for (int i = 0; i < kMaxSteps; ++i) {
        const bool off = (i & 1) != 0;
        const int vel = off ? s.offVel : s.onVel;
        Step& st = out[(size_t) i];
        const float mod = shapeValue(s.shape, (double) (i % steps) / steps);
        const float amount = clampf(off ? s.offVary : s.onVary, -1.f, 1.f);
        const int groove = clampi((off ? s.offGroove : s.onGroove) + (int) std::lround(amount * mod * 40.f), 0, kNumGrooves - 1);
        st.on = vel > 0 && grooveHit(off, off ? s.offBank : s.onBank, groove, (i / 2) % 16);
        st.pitch = stepPitch(s, i, s.minorness);
        st.length = clampf(off ? s.offLen : s.onLen, 0.05f, 4.f);

        Rng r((uint64_t) s.line * 104729u + (uint64_t) i + 31u);
        r.next();
        const float accentRoll = r.uni(), slideRoll = r.uni();
        int v = clampi(vel, 1, kAccentThreshold);
        if (accentRoll < s.accent * (i % 4 == 0 ? 0.6f : 1.f)) v = std::min(127, std::max(kAccentThreshold + 6, v + 24));
        st.velocity = v;
        st.tie = slideRoll < s.slide;
    }
    return out;
}

Steps resolve(const Settings& s, const Edits& e) {
    Steps out = generate(s);
    for (int i = 0; i < kMaxSteps; ++i) {
        auto& o = out[(size_t) i];
        const auto& m = e.steps[(size_t) i];
        if (e.manualRhythm) { o.on = m.on; o.tie = m.tie; o.velocity = m.velocity; o.length = m.length; }
        if (e.manualPitch) o.pitch = m.pitch;
    }
    return out;
}

void freezeRhythm(const Settings& s, Edits& e) {
    if (e.manualRhythm) return;
    const Steps now = resolve(s, e);
    for (int i = 0; i < kMaxSteps; ++i) {
        auto& m = e.steps[(size_t) i];
        const auto& n = now[(size_t) i];
        m.on = n.on; m.tie = n.tie; m.velocity = n.velocity; m.length = n.length;
    }
    e.manualRhythm = true;
}

void freezePitch(const Settings& s, Edits& e) {
    if (e.manualPitch) return;
    const Steps now = resolve(s, e);
    for (int i = 0; i < kMaxSteps; ++i) e.steps[(size_t) i].pitch = now[(size_t) i].pitch;
    e.manualPitch = true;
}

std::string Edits::toString() const {
    std::string out = std::string(manualRhythm ? "1" : "0") + (manualPitch ? "1" : "0");
    if (! manualRhythm && ! manualPitch) return out;
    char buf[48];
    for (const auto& s : steps) {
        std::snprintf(buf, sizeof(buf), ";%d,%d,%d,%d,%d", s.on ? 1 : 0, s.tie ? 1 : 0, s.pitch, s.velocity,
                      (int) std::lround(s.length * 1000.f));
        out += buf;
    }
    return out;
}

bool Edits::fromString(const std::string& text) {
    if (text.size() < 2) return false;
    Edits e;
    e.manualRhythm = text[0] == '1';
    e.manualPitch = text[1] == '1';
    if (e.manualRhythm || e.manualPitch) {
        const char* p = text.c_str() + 2;
        for (auto& s : e.steps) {
            if (*p++ != ';') return false;
            long v[5];
            for (int k = 0; k < 5; ++k) {
                char* end = nullptr;
                v[k] = std::strtol(p, &end, 10);
                if (end == p) return false;
                p = end;
                if (k < 4 && *p++ != ',') return false;
            }
            s.on = v[0] != 0; s.tie = v[1] != 0;
            s.pitch = (int) std::max(-36L, std::min(36L, v[2]));
            s.velocity = (int) std::max(1L, std::min(127L, v[3]));
            s.length = std::max(0.05f, std::min(4.f, (float) v[4] / 1000.f));
        }
    }
    *this = e;
    return true;
}

Settings randomised(const Settings& in, uint32_t seed) {
    Rng r(seed);
    Settings s = in;
    s.onBank = r.range(0, 1);        s.offBank = r.range(0, 1);
    s.onGroove = r.range(6, 52);     s.offGroove = r.range(0, 44);
    s.onVel = r.range(84, 108);      s.offVel = r.range(64, 100);
    s.onLen = 0.25f + r.uni();       s.offLen = 0.2f + 0.8f * r.uni();
    s.shape = r.range(0, kNumShapes - 1);
    s.onVary = r.uni() * 0.8f - 0.3f; s.offVary = r.uni() - 0.4f;
    s.range = 0.6f + 0.8f * r.uni();
    s.minorness = r.range(0, 4);
    s.line = r.range(1, 999);
    s.movement = 0.2f + 0.7f * r.uni();
    s.slide = 0.3f * r.uni();
    s.accent = 0.4f * r.uni();
    return s;
}

Loop render(const Settings& in, const Edits& edits, const Performance& perf) {
    Settings s = in;
    s.minorness = std::max(s.minorness, perf.minorFloor);
    const Steps st = resolve(s, edits);
    const int steps = clampi(s.steps, kMinSteps, kMaxSteps);
    const double sb = rateBeats(s.rate);
    const double swing = (clampf(s.shuffle, 50.f, 75.f) - 50.f) / 50.0;   // fraction of one step
    const int root = (perf.rootNote >= 0 ? perf.rootNote : s.root) + 12 * perf.octave;

    Loop loop;
    loop.length = steps * sb;
    std::array<bool, kMaxSteps> tie {};
    std::array<double, kMaxSteps> end {};
    for (int out = 0; out < steps; ++out) {
        const int src = (((out - s.shift) % steps) + steps) % steps;
        const Step& x = st[(size_t) src];
        if (! x.on) continue;
        Note n;
        n.step = src;
        n.start = out * sb + ((out & 1) != 0 ? swing * sb : 0.0);
        // Minorness also applies to hand-drawn pitches only when a held chord asks for it.
        const int semis = edits.manualPitch ? applyMinorness(x.pitch, perf.minorFloor) : x.pitch;
        n.pitch = clampi(root + semis, 0, 127);
        float v = (float) x.velocity * perf.velocityScale * (1.f + 0.6f * clampf(perf.velocityAdjust, -1.f, 1.f));
        n.velocity = clampi((int) std::lround(v), 1, 127);
        const double len = clampf(x.length * (1.f + 0.9f * clampf(perf.lengthAdjust, -1.f, 1.f)), 0.05f, 4.f);
        n.length = len * sb;
        tie[(size_t) loop.count] = x.tie;
        end[(size_t) loop.count] = n.start + n.length;
        loop.notes[(size_t) loop.count++] = n;
    }

    // Ties, slides and overlaps. Same pitch joins into one note, a different pitch slides.
    int kept = 0;
    for (int i = 0; i < loop.count; ++i) {
        Note n = loop.notes[(size_t) i];
        double e = end[(size_t) i];
        bool tied = tie[(size_t) i];
        while (i + 1 < loop.count) {
            const Note& next = loop.notes[(size_t) i + 1];
            const bool touches = tied || e > next.start + 1e-9;
            if (! touches || next.pitch != n.pitch) break;
            if (! tied) { e = next.start; break; }      // plain overlap on one pitch: retrigger
            e = std::max(e, end[(size_t) i + 1]);
            tied = tie[(size_t) i + 1];
            ++i;
        }
        const bool hasNext = i + 1 < loop.count;
        const double nextStart = hasNext ? loop.notes[(size_t) i + 1].start : loop.length + loop.notes[0].start;
        const int nextPitch = hasNext ? loop.notes[(size_t) i + 1].pitch : loop.notes[0].pitch;
        n.slide = nextPitch != n.pitch && (tied || e > nextStart + 1e-9);
        if (n.slide)             e = nextStart + sb * 0.12;            // short legato overlap
        else if (e > nextStart - 1e-9) e = nextStart - sb * 0.02;      // never overlap the same pitch
        n.length = std::max(sb * 0.04, e - n.start);
        loop.notes[(size_t) kept++] = n;
    }
    loop.count = kept;
    return loop;
}

int placeRoot(int pc, int nearNote) {
    int n = nearNote + ((((pc - nearNote) % 12) + 12) % 12);
    if (n - nearNote > 6) n -= 12;
    while (n < 0) n += 12;
    while (n > 127) n -= 12;
    return n;
}

Chord findChord(const int* notes, int count) {
    Chord c;
    if (count <= 0) return c;
    int lowest = 127, mask = 0;
    for (int i = 0; i < count; ++i) { lowest = std::min(lowest, notes[i]); mask |= 1 << (notes[i] % 12); }

    struct Type { int mask; bool minor; };
    auto m = [](std::initializer_list<int> l) { int r = 0; for (int v : l) r |= 1 << v; return r; };
    const Type types[] = {
        { m({0,4,7}), false }, { m({0,3,7}), true }, { m({0,3,6}), true }, { m({0,4,8}), false },
        { m({0,4,7,10}), false }, { m({0,4,7,11}), false }, { m({0,3,7,10}), true }, { m({0,3,6,10}), true },
        { m({0,3,6,9}), true }, { m({0,3,7,11}), true }, { m({0,4,7,9}), false }, { m({0,3,7,9}), true },
        { m({0,2,7}), false }, { m({0,5,7}), false }, { m({0,2,4,7}), false }, { m({0,2,3,7}), true },
        { m({0,2,4,7,10}), false }, { m({0,2,4,7,11}), false }, { m({0,2,3,7,10}), true },
        { m({0,4,10}), false }, { m({0,4,11}), false }, { m({0,3,10}), true },
        { m({0,7}), false }, { m({0,4}), false }, { m({0,3}), true } };

    auto rotate = [mask](int root) { return ((mask >> root) | (mask << (12 - root))) & 0xFFF; };
    // The lowest note is tried first so that ambiguous shapes read from the bass.
    for (int off = 0; off < 12; ++off) {
        const int pc = (lowest + off) % 12;
        if ((mask & (1 << pc)) == 0) continue;
        const int rel = rotate(pc);
        for (const auto& t : types)
            if (t.mask == rel) { c.rootPc = pc; c.minor = t.minor; c.rootNote = placeRoot(pc, lowest); return c; }
    }
    c.rootPc = lowest % 12;
    c.rootNote = lowest;
    c.minor = (rotate(c.rootPc) & (1 << 3)) != 0 && (rotate(c.rootPc) & (1 << 4)) == 0;
    return c;
}

std::vector<uint8_t> exportMidi(const Loop& loop, int loops, double bpm, int channel) {
    constexpr int ppq = 480;
    struct Ev { int64_t tick; int order; uint8_t st, a, b; };
    std::vector<Ev> ev;
    const uint8_t ch = (uint8_t) clampi(channel - 1, 0, 15);
    for (int l = 0; l < std::max(1, loops); ++l)
        for (int i = 0; i < loop.count; ++i) {
            const auto& n = loop.notes[(size_t) i];
            const int64_t on = std::llround((l * loop.length + n.start) * ppq);
            const int64_t off = std::max(on + 1, (int64_t) std::llround((l * loop.length + n.start + n.length) * ppq));
            ev.push_back({ on, 1, (uint8_t) (0x90 | ch), (uint8_t) n.pitch, (uint8_t) n.velocity });
            ev.push_back({ off, 0, (uint8_t) (0x80 | ch), (uint8_t) n.pitch, 0 });
        }
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });

    std::vector<uint8_t> t;
    auto var = [&t](int64_t v) {
        uint8_t buf[10]; int n = 0;
        do { buf[n++] = (uint8_t) (v & 0x7F); v >>= 7; } while (v > 0);
        while (n > 1) t.push_back((uint8_t) (buf[--n] | 0x80));
        t.push_back(buf[0]);
    };
    const int us = (int) std::lround(60000000.0 / std::max(20.0, bpm));
    t.insert(t.end(), { 0x00, 0xFF, 0x51, 0x03, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
    int64_t last = 0;
    for (const auto& e : ev) { var(e.tick - last); last = e.tick; t.push_back(e.st); t.push_back(e.a); t.push_back(e.b); }
    var(std::max<int64_t>(0, std::llround(std::max(1, loops) * loop.length * ppq) - last));
    t.insert(t.end(), { 0xFF, 0x2F, 0x00 });

    std::vector<uint8_t> f = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, (uint8_t) (ppq >> 8), (uint8_t) (ppq & 0xFF), 'M','T','r','k' };
    const uint32_t len = (uint32_t) t.size();
    for (int s = 24; s >= 0; s -= 8) f.push_back((uint8_t) (len >> s));
    f.insert(f.end(), t.begin(), t.end());
    return f;
}

} // namespace lw
