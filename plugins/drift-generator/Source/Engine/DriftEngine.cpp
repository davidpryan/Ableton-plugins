#include "DriftEngine.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace dg {

namespace {
struct ScaleDef { const char* name; int n; int iv[8]; };
const ScaleDef kScales[kNumScales] = {
    { "Major",             7, { 0, 2, 4, 5, 7, 9, 11, 0 } },
    { "Natural Minor",     7, { 0, 2, 3, 5, 7, 8, 10, 0 } },
    { "Dorian",            7, { 0, 2, 3, 5, 7, 9, 10, 0 } },
    { "Phrygian",          7, { 0, 1, 3, 5, 7, 8, 10, 0 } },
    { "Lydian",            7, { 0, 2, 4, 6, 7, 9, 11, 0 } },
    { "Mixolydian",        7, { 0, 2, 4, 5, 7, 9, 10, 0 } },
    { "Harmonic Minor",    7, { 0, 2, 3, 5, 7, 8, 11, 0 } },
    { "Major Pentatonic",  5, { 0, 2, 4, 7, 9, 0, 0, 0 } },
    { "Minor Pentatonic",  5, { 0, 3, 5, 7, 10, 0, 0, 0 } },
    { "Suspended Penta",   5, { 0, 2, 5, 7, 10, 0, 0, 0 } },
    { "Whole Tone",        6, { 0, 2, 4, 6, 8, 10, 0, 0 } },
    { "Hirajoshi",         5, { 0, 2, 3, 7, 8, 0, 0, 0 } },
    { "Insen",             5, { 0, 1, 5, 7, 10, 0, 0, 0 } },
    { "Lydian Dominant",   7, { 0, 2, 4, 6, 7, 9, 10, 0 } },
};
const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const char* kRateNames[kNumRates] = { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars" };
const double kRateBeats[kNumRates] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };
const char* kShapeNames[kNumShapes] = { "Flat", "Ramp up", "Ramp down", "Arch", "Valley", "Accents", "Scatter", "Waves" };

template <typename T> T clampT(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
int floorDiv(int a, int b) { int q = a / b; return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q; }
int posMod(int a, int b) { int m = a % b; return m < 0 ? m + b : m; }
}

const char* scaleName(int i) { return kScales[clampT(i, 0, kNumScales - 1)].name; }
int scaleSize(int i) { return kScales[clampT(i, 0, kNumScales - 1)].n; }
const int* scaleIntervals(int i) { return kScales[clampT(i, 0, kNumScales - 1)].iv; }
const char* noteName(int pc) { return kNoteNames[posMod(pc, 12)]; }
const char* rateName(int i) { return kRateNames[clampT(i, 0, kNumRates - 1)]; }
double rateBeats(int i) { return kRateBeats[clampT(i, 0, kNumRates - 1)]; }
const char* shapeName(int i) { return kShapeNames[clampT(i, 0, kNumShapes - 1)]; }

int degreeToSemitones(int scale, int degree) {
    const auto& s = kScales[clampT(scale, 0, kNumScales - 1)];
    return s.iv[posMod(degree, s.n)] + 12 * floorDiv(degree, s.n);
}

uint32_t mix32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
float rnd01(uint32_t seed, uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = mix32(seed * 0x9E3779B1U + 0x85ebca6bU);
    h = mix32(h ^ (a + 0x27d4eb2fU));
    h = mix32(h ^ (b * 0x165667b1U + 0x9e3779b9U));
    h = mix32(h ^ (c * 0xc2b2ae35U + 0x7f4a7c15U));
    return (float) (h >> 8) * (1.0f / 16777216.0f);
}

bool euclidHit(int pulses, int length, int rotation, int step) {
    if (length < 1) return false;
    pulses = clampT(pulses, 0, length);
    if (pulses <= 0) return false;
    const int i = posMod(step + length - posMod(rotation, length), length);
    return (int64_t) i * pulses % length < pulses;
}

float shapeValue(int shape, int step, int length, uint32_t seed) {
    const float x = ((float) step + 0.5f) / (float) clampT(length, 1, kMaxLen);
    constexpr float pi = 3.14159265f;
    switch (clampT(shape, 0, kNumShapes - 1)) {
        case 1: return x;
        case 2: return 1.f - x;
        case 3: return std::sin(pi * x);
        case 4: return 1.f - std::sin(pi * x);
        case 5: return (step % 4 == 0) ? 1.f : ((step % 2 == 0) ? 0.5f : 0.2f);
        case 6: return rnd01(seed, (uint32_t) step, 0, 77);
        case 7: return 0.5f + 0.5f * std::cos(2.f * pi * x * 2.f);
        default: return 1.f;
    }
}

float fieldProbability(const LoopSettings& L, int step, uint32_t seed, int loop) {
    const int len = clampT(L.length, 1, kMaxLen);
    const uint32_t base = mix32(seed * 0x9E3779B1U + (uint32_t) loop * 7919U + 1U);
    const float shape = shapeValue(L.shape, step, len, base);
    const float depth = clampT(L.depth, 0.f, 1.f);
    float p = clampT(L.density, 0.f, 1.f) * (1.f - depth + depth * shape);
    const int pulses = clampT(L.euclidPulses, 0, len);
    if (pulses > 0 && L.euclidMix > 0.f) {
        const float hit = euclidHit(pulses, len, L.euclidRot, step) ? 1.f : 0.f;
        p += (hit - p) * clampT(L.euclidMix, 0.f, 1.f);
    }
    return clampT(p, 0.f, 1.f);
}

namespace {
// A random value that is frozen per phrase step, except that with probability `drift` it is re-rolled each cycle.
float stableRnd(uint32_t base, uint32_t step, uint32_t cycle, float drift, uint32_t salt) {
    const float r0 = rnd01(base, step, 0, salt);
    if (drift <= 0.f) return r0;
    if (rnd01(base, step, cycle, salt + 100) >= drift) return r0;
    return rnd01(base, step, cycle + 1, salt + 200);
}
}

StepNote evalStep(const Settings& s, int loop, int64_t absStep) {
    StepNote out;
    const auto& L = s.loops[(size_t) clampT(loop, 0, kNumLoops - 1)];
    if (!L.on || absStep < 0) return out;
    const int len = clampT(L.length, 1, kMaxLen);
    const int64_t idx = absStep + clampT(L.phase, 0, kMaxLen - 1);
    const int step = (int) (idx % len);
    const uint32_t cycle = (uint32_t) (idx / len);
    const uint32_t base = mix32(s.seed * 0x9E3779B1U + (uint32_t) loop * 7919U + 1U);
    const float drift = clampT(L.drift, 0.f, 1.f);

    const float p = fieldProbability(L, step, s.seed, loop) * clampT(s.chance, 0.f, 1.f);
    if (!(stableRnd(base, (uint32_t) step, cycle, drift, 11) < p)) return out;

    // pitch: weighted pick of a scale degree in [low, high]
    int lo = clampT(L.low, -28, 28), hi = clampT(L.high, -28, 28);
    if (lo > hi) std::swap(lo, hi);
    const int n = kScales[clampT(s.scale, 0, kNumScales - 1)].n;
    const float w = 1.f + 4.f * clampT(L.chordBias, 0.f, 1.f);
    auto weight = [&](int d) { const int m = posMod(d, n); return (m == 0 || m == 2 || m == 4) ? w : 1.f; };
    float total = 0.f;
    for (int d = lo; d <= hi; ++d) total += weight(d);
    float pick = stableRnd(base, (uint32_t) step, cycle, drift, 21) * total;
    int degree = hi;
    for (int d = lo; d <= hi; ++d) {
        pick -= weight(d);
        if (pick < 0.f) { degree = d; break; }
    }
    out.note = clampT(60 + s.root + degreeToSemitones(s.scale, degree) + 12 * clampT(L.octave, -3, 3) + s.transpose, 0, 127);

    float v = (float) clampT(L.velocity, 1, 127);
    v += (stableRnd(base, (uint32_t) step, cycle, drift, 31) * 2.f - 1.f) * clampT(L.velVar, 0.f, 1.f) * 40.f;
    if (s.humVel > 0.f) v += (rnd01(base, (uint32_t) step, cycle, 6) * 2.f - 1.f) * s.humVel * 25.f;
    if (step == 0) v += 6.f;
    out.velocity = clampT((int) std::lround(v), 1, 127);

    const double sb = rateBeats(L.rate);
    out.lenBeats = std::max(0.005, (double) clampT(L.noteLen, 0.05f, 16.f) * sb);
    out.delayBeats = (s.humTime > 0.f) ? (double) rnd01(base, (uint32_t) step, cycle, 5) * 0.5 * sb * clampT(s.humTime, 0.f, 1.f) : 0.0;
    out.play = true;
    return out;
}

//==============================================================================
void Scheduler::reset() { numPending = 0; lastEnd = -1.0; }

int Scheduler::findPending(int channel, int note) const {
    for (int i = 0; i < numPending; ++i)
        if (pending[i].channel == channel && pending[i].note == note) return i;
    return -1;
}

void Scheduler::addPending(double offBeat, int channel, int note) {
    if (numPending >= kMaxPending) return;
    pending[numPending++] = { offBeat, (uint8_t) channel, (uint8_t) note };
}

static int sampleOf(double t, double beat0, double bps, int numSamples) {
    const long o = std::lround((t - beat0) / bps);
    return (int) clampT<long>(o, 0, std::max(0, numSamples - 1));
}

void Scheduler::flushOffs(double upTo, double beat0, double bps, int numSamples, EventList& out) {
    for (int i = 0; i < numPending;) {
        if (pending[i].offBeat <= upTo) {
            Event e; e.type = Event::NoteOff; e.channel = pending[i].channel; e.note = pending[i].note;
            e.sampleOffset = sampleOf(pending[i].offBeat, beat0, bps, numSamples);
            out.add(e);
            pending[i] = pending[--numPending];
        } else ++i;
    }
}

void Scheduler::allOff(int sampleOffset, EventList& out) {
    for (int i = 0; i < numPending; ++i) {
        Event e; e.type = Event::NoteOff; e.channel = pending[i].channel; e.note = pending[i].note; e.sampleOffset = sampleOffset;
        out.add(e);
    }
    numPending = 0;
    lastEnd = -1.0;
}

void Scheduler::process(const Settings& s, double beat0, double bps, int numSamples, bool active, EventList& out) {
    if (lastEnd >= 0.0 && std::fabs(beat0 - lastEnd) < 1e-4) beat0 = lastEnd;   // keep block edges exactly contiguous
    const double beat1 = beat0 + (double) numSamples * bps;
    constexpr double kEdgeEps = 1e-9;
    lastEnd = beat1;
    const int startN = out.n;

    struct On { double t; int loop, step, channel; StepNote n; };
    On ons[256];
    int numOns = 0;

    if (active) {
        for (int li = 0; li < kNumLoops && numOns < 256; ++li) {
            const auto& L = s.loops[(size_t) li];
            if (!L.on) continue;
            const double sb = rateBeats(L.rate);
            const double maxDelay = clampT(s.humTime, 0.f, 1.f) * 0.5 * sb;
            int64_t n0 = (int64_t) std::floor((beat0 - maxDelay) / sb);
            if (n0 < 0) n0 = 0;
            int64_t n1 = (int64_t) std::floor(beat1 / sb);
            if (n1 - n0 > 4096) n1 = n0 + 4096;
            for (int64_t n = n0; n <= n1 && numOns < 256; ++n) {
                const StepNote sn = evalStep(s, li, n);
                if (!sn.play) continue;
                const double t = (double) n * sb + sn.delayBeats;
                if (t < beat0 - kEdgeEps || t >= beat1 - kEdgeEps) continue;   // windows tile exactly despite rounding
                const int len = clampT(L.length, 1, kMaxLen);
                ons[numOns++] = { t, li, (int) ((n + clampT(L.phase, 0, kMaxLen - 1)) % len), clampT(L.channel, 1, 16), sn };
            }
        }
        for (int i = 1; i < numOns; ++i) {   // stable insertion sort by time
            const On e = ons[i]; int j = i;
            while (j > 0 && ons[j - 1].t > e.t) { ons[j] = ons[j - 1]; --j; }
            ons[j] = e;
        }
    }

    for (int i = 0; i < numOns; ++i) {
        const auto& o = ons[i];
        flushOffs(o.t, beat0, bps, numSamples, out);
        const int off = sampleOf(o.t, beat0, bps, numSamples);
        const int dup = findPending(o.channel, o.n.note);
        if (dup >= 0) {   // same pitch still sounding: retrigger
            Event e; e.type = Event::NoteOff; e.channel = (uint8_t) o.channel; e.note = (uint8_t) o.n.note; e.sampleOffset = off;
            out.add(e);
            pending[dup] = pending[--numPending];
        }
        Event e; e.type = Event::NoteOn; e.channel = (uint8_t) o.channel; e.note = (uint8_t) o.n.note;
        e.velocity = (uint8_t) o.n.velocity; e.loop = (uint8_t) o.loop; e.step = o.step; e.sampleOffset = off;
        out.add(e);
        addPending(o.t + o.n.lenBeats, o.channel, o.n.note);
    }
    flushOffs(beat1 - kEdgeEps, beat0, bps, numSamples, out);

    // Stable insertion sort of what this call appended, by sample only: emission order already puts a note-off
    // ahead of the note-on that retriggers the same pitch, and a stable sort keeps it that way.
    auto before = [](const Event& a, const Event& b) { return a.sampleOffset < b.sampleOffset; };
    for (int i = startN + 1; i < out.n; ++i) {
        const Event e = out.e[i]; int j = i;
        while (j > startN && before(e, out.e[j - 1])) { out.e[j] = out.e[j - 1]; --j; }
        out.e[j] = e;
    }
}

//==============================================================================
namespace {
void putVlq(std::vector<uint8_t>& v, uint32_t x) {
    uint8_t buf[5]; int n = 0;
    buf[n++] = (uint8_t) (x & 0x7f);
    while ((x >>= 7) > 0) buf[n++] = (uint8_t) ((x & 0x7f) | 0x80);
    while (n > 0) v.push_back(buf[--n]);
}
void put32(std::vector<uint8_t>& v, uint32_t x) { for (int s = 24; s >= 0; s -= 8) v.push_back((uint8_t) (x >> s)); }
void put16(std::vector<uint8_t>& v, uint32_t x) { v.push_back((uint8_t) (x >> 8)); v.push_back((uint8_t) x); }
struct TEv { uint32_t tick; int order; uint8_t b[3]; };
}

std::vector<uint8_t> exportMidi(const Settings& s, int bars, double bpm) {
    bars = clampT(bars, 1, 64);
    bpm = clampT(bpm, 20.0, 400.0);
    constexpr int kPpq = 480;
    constexpr double kSr = 48000.0, kBps = 1.0 / 24000.0;   // synthetic 120 bpm timeline: 50 samples per tick
    constexpr int kBlock = 4800;
    const int totalSamples = bars * 4 * 24000;

    std::vector<TEv> evs;
    Scheduler sch;
    auto list = std::make_unique<EventList>();
    (void) kSr;
    for (int pos = 0; pos < totalSamples; pos += kBlock) {
        list->clear();
        sch.process(s, (double) pos * kBps, kBps, kBlock, true, *list);
        for (int i = 0; i < list->n; ++i) {
            const auto& e = list->e[i];
            const uint32_t tick = (uint32_t) ((pos + e.sampleOffset + 25) / 50);
            const uint8_t ch = (uint8_t) ((e.channel - 1) & 15);
            if (e.type == Event::NoteOn) evs.push_back({ tick, 1, { (uint8_t) (0x90 | ch), e.note, e.velocity } });
            else evs.push_back({ tick, 0, { (uint8_t) (0x80 | ch), e.note, 0 } });
        }
    }
    // Floating-point block edges can let a note land exactly on the end tick: drop anything at or past the end,
    // then close whatever is still open.
    const uint32_t endTick = (uint32_t) (bars * 4 * kPpq);
    evs.erase(std::remove_if(evs.begin(), evs.end(), [&](const TEv& e) { return e.tick >= endTick; }), evs.end());
    {
        int open[16][128] = {};
        std::vector<TEv> sorted = evs;
        std::stable_sort(sorted.begin(), sorted.end(), [](const TEv& a, const TEv& b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });
        for (const auto& e : sorted) open[e.b[0] & 15][e.b[1] & 127] += (e.order == 1) ? 1 : -1;
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
                if (open[c][n] > 0) evs.push_back({ endTick, 0, { (uint8_t) (0x80 | c), (uint8_t) n, 0 } });
    }
    std::stable_sort(evs.begin(), evs.end(), [](const TEv& a, const TEv& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });

    std::vector<uint8_t> trk;
    putVlq(trk, 0); trk.push_back(0xFF); trk.push_back(0x51); trk.push_back(0x03);
    const uint32_t us = (uint32_t) std::lround(60000000.0 / bpm);
    trk.push_back((uint8_t) (us >> 16)); trk.push_back((uint8_t) (us >> 8)); trk.push_back((uint8_t) us);
    putVlq(trk, 0); trk.push_back(0xFF); trk.push_back(0x58); trk.push_back(0x04);
    trk.push_back(4); trk.push_back(2); trk.push_back(24); trk.push_back(8);
    uint32_t last = 0;
    for (const auto& e : evs) {
        putVlq(trk, e.tick - last); last = e.tick;
        trk.push_back(e.b[0]); trk.push_back(e.b[1]); trk.push_back(e.b[2]);
    }
    putVlq(trk, endTick > last ? endTick - last : 0);
    trk.push_back(0xFF); trk.push_back(0x2F); trk.push_back(0x00);

    std::vector<uint8_t> out = { 'M', 'T', 'h', 'd' };
    put32(out, 6); put16(out, 0); put16(out, 1); put16(out, kPpq);
    out.push_back('M'); out.push_back('T'); out.push_back('r'); out.push_back('k');
    put32(out, (uint32_t) trk.size());
    out.insert(out.end(), trk.begin(), trk.end());
    return out;
}

} // namespace dg
