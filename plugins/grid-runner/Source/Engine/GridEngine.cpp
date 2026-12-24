#include "GridEngine.h"
#include <algorithm>
#include <cmath>

namespace gr {

namespace {
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed * 2654435761u + 0x9e3779b9u) { if (s == 0) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) / 16777216.f; }
    int below(int n) { return n > 0 ? (int) (next() % (uint32_t) n) : 0; }
};
int clampi(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
}

double rateBeats(int r) {
    static const double b[kNumRates] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
    return b[clampi(r, 0, kNumRates - 1)];
}
const char* rateName(int r) {
    static const char* n[kNumRates] = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };
    return n[clampi(r, 0, kNumRates - 1)];
}
const char* directionName(int d) {
    static const char* n[kNumDirections] = { "Forward", "Reverse", "Ping-pong", "Random" };
    return n[clampi(d, 0, kNumDirections - 1)];
}
static const char* kScaleNames[kNumScales] = { "Chromatic", "Major", "Minor", "Dorian", "Phrygian", "Harmonic minor", "Minor pentatonic", "Major pentatonic" };
static const uint16_t kScaleMasks[kNumScales] = { 0xfff, 0xab5, 0x5ad, 0x6ad, 0x5ab, 0x9ad, 0x4a9, 0x295 };
const char* scaleName(int s) { return kScaleNames[clampi(s, 0, kNumScales - 1)]; }
bool inScale(int s, int semis) { return (kScaleMasks[clampi(s, 0, kNumScales - 1)] >> (((semis % 12) + 12) % 12)) & 1; }

bool Pattern::isEmpty() const {
    for (int i = 0; i < kMaxSteps; ++i)
        if (steps[(size_t) i].gate || curve[(size_t) i] > 0.f) return false;
    return true;
}

void shiftSteps(Pattern& p, int delta) {
    const int len = clampi(p.length, 1, kMaxSteps);
    const int d = ((delta % len) + len) % len;
    if (d == 0) return;
    std::rotate(p.steps.begin(), p.steps.begin() + (len - d), p.steps.begin() + len);
    std::rotate(p.curve.begin(), p.curve.begin() + (len - d), p.curve.begin() + len);
}
void transposePattern(Pattern& p, int semis) {
    for (int i = 0; i < p.length; ++i)
        p.steps[(size_t) i].pitch = (uint8_t) clampi(p.steps[(size_t) i].pitch + semis, 0, kMaxPitch);
}
void reversePattern(Pattern& p) {
    std::reverse(p.steps.begin(), p.steps.begin() + p.length);
    std::reverse(p.curve.begin(), p.curve.begin() + p.length);
}
void clearPattern(Pattern& p) {
    p.steps.fill(Step {});
    p.curve.fill(0.f);
}
void randomizeNotes(Pattern& p, int scale, int lo, int hi, float density, float ties, uint32_t seed) {
    Rng r(seed);
    lo = clampi(lo, 0, kMaxPitch); hi = clampi(hi, lo, kMaxPitch);
    std::array<int, kMaxPitch + 1> pool {};
    int n = 0;
    for (int v = lo; v <= hi; ++v) if (inScale(scale, v)) pool[(size_t) n++] = v;
    if (n == 0) pool[(size_t) n++] = lo;
    for (int i = 0; i < p.length; ++i) {
        auto& s = p.steps[(size_t) i];
        s.gate = i == 0 || r.uni() < density;
        // the first step and most downbeats sit on the root, so results feel anchored
        s.pitch = (uint8_t) pool[(size_t) r.below(n)];
        if (i == 0 || (i % 4 == 0 && r.uni() < 0.4f)) {
            const int rootPitch = ((lo + 11) / 12) * 12;
            if (rootPitch <= hi) s.pitch = (uint8_t) rootPitch;
        }
        s.vel = (uint8_t) (i % 4 == 0 ? 110 + r.below(18) : 60 + r.below(45));
        s.tie = s.gate && r.uni() < ties;
    }
}
void randomizeCurve(Pattern& p, uint32_t seed) {
    Rng r(seed);
    float v = r.uni();
    for (int i = 0; i < p.length; ++i) {
        v = std::max(0.f, std::min(1.f, v + (r.uni() - 0.5f) * 0.55f));
        p.curve[(size_t) i] = v;
    }
}
void alterPattern(Pattern& p, uint32_t seed) {
    Rng r(seed);
    std::array<int, kMaxSteps> on {};
    int n = 0;
    for (int i = 0; i < p.length; ++i) if (p.steps[(size_t) i].gate) on[(size_t) n++] = i;
    if (n < 2) return;
    const int swaps = std::max(1, n / 3);
    for (int k = 0; k < swaps; ++k) {
        const int a = r.below(n);
        const int b = (a + 1 + r.below(n - 1)) % n;
        std::swap(p.steps[(size_t) on[(size_t) a]].pitch, p.steps[(size_t) on[(size_t) b]].pitch);
    }
}

int stepIndexFor(const Pattern& p, int64_t n) {
    const int len = clampi(p.length, 1, kMaxSteps);
    auto mod = [](int64_t a, int64_t m) { return (int) (((a % m) + m) % m); };
    switch (p.direction) {
        case 1: return len - 1 - mod(n, len);
        case 2: {
            if (len < 2) return 0;
            const int period = 2 * len - 2, k = mod(n, period);
            return k < len ? k : period - k;
        }
        case 3: { Rng r((uint32_t) (n * 7919 + 13)); return r.below(len); }   // repeatable for a song position
        default: return mod(n, len);
    }
}

// Layout: length, rate, direction, smooth, bipolar, then per step: flags(gate|tie<<1), pitch, velocity, curve(0..1000).
std::vector<int> encode(const Pattern& p) {
    std::vector<int> v { p.length, p.rate, p.direction, p.smooth ? 1 : 0, p.bipolar ? 1 : 0 };
    for (int i = 0; i < kMaxSteps; ++i) {
        const auto& s = p.steps[(size_t) i];
        v.push_back((s.gate ? 1 : 0) | (s.tie ? 2 : 0));
        v.push_back(s.pitch);
        v.push_back(s.vel);
        v.push_back((int) std::lround(p.curve[(size_t) i] * 1000.f));
    }
    return v;
}
bool decode(Pattern& p, const std::vector<int>& v) {
    if (v.size() != (size_t) (5 + 4 * kMaxSteps)) return false;
    p.length = clampi(v[0], 1, kMaxSteps);
    p.rate = clampi(v[1], 0, kNumRates - 1);
    p.direction = clampi(v[2], 0, kNumDirections - 1);
    p.smooth = v[3] != 0;
    p.bipolar = v[4] != 0;
    for (int i = 0; i < kMaxSteps; ++i) {
        const size_t o = (size_t) (5 + 4 * i);
        auto& s = p.steps[(size_t) i];
        s.gate = (v[o] & 1) != 0;
        s.tie = (v[o] & 2) != 0;
        s.pitch = (uint8_t) clampi(v[o + 1], 0, kMaxPitch);
        s.vel = (uint8_t) clampi(v[o + 2], 1, 127);
        p.curve[(size_t) i] = (float) clampi(v[o + 3], 0, 1000) / 1000.f;
    }
    return true;
}

double onsetBeat(int64_t n, double stepBeats, float swing) {
    const double t = (double) n * stepBeats;
    return (n & 1) ? t + stepBeats * std::max(0.f, std::min(1.f, swing)) / 3.0 : t;
}

// ---------------------------------------------------------------------------------------------
void Scheduler::allOff(int offset, EventList& out) {
    if (sounding >= 0) out.add(Event::NoteOff, offset, soundingChannel, sounding, 0);
    sounding = -1; offBeat = -1.0;
    lastStepNumber = INT64_MIN;
}
void Scheduler::reset() {
    current = -1; step = -1; sounding = -1; offBeat = -1.0; lastStepNumber = INT64_MIN;
    lastCcValue = lastCc = lastCcChannel = -1; lastCurve = 0.f;
}

void Scheduler::sendCurve(const Settings& s, float value, int offset, EventList& out) {
    lastCurve = value;
    if (!s.curveOn) { lastCcValue = -1; return; }
    const int v = clampi((int) std::lround(value * 127.f), 0, 127);
    if (v == lastCcValue && s.cc == lastCc && s.channel == lastCcChannel) return;
    lastCcValue = v; lastCc = s.cc; lastCcChannel = s.channel;
    out.add(Event::Control, offset, s.channel, s.cc, v);
}

void Scheduler::startStep(const Bank& bank, const Settings& s, int64_t n, double onBeat, int offset, EventList& out) {
    const int wanted = clampi(s.pattern, 0, kPatterns - 1);
    if (current < 0 || s.switchMode == 0) current = wanted;
    else if (wanted != current) {
        const Pattern& cur = bank.p[(size_t) current];
        const double sb = rateBeats(cur.rate);
        const bool onBeatLine = std::abs((double) n * sb - std::round((double) n * sb)) < 1e-6;
        const int len = cur.direction == 2 && cur.length > 1 ? 2 * cur.length - 2 : cur.length;
        const bool atEnd = n % len == 0;
        if ((s.switchMode == 1 && onBeatLine) || (s.switchMode == 2 && atEnd)) {
            current = wanted;
            // a new rate has its own step grid: restart from the matching position on it
            const double nsb = rateBeats(bank.p[(size_t) current].rate);
            if (nsb != sb) { n = (int64_t) std::llround((double) n * sb / nsb); lastStepNumber = n; }
        }
    }
    const Pattern& p = bank.p[(size_t) current];
    step = stepIndexFor(p, n);
    const Step& st = p.steps[(size_t) step];
    const double sb = rateBeats(p.rate);

    if (!p.smooth) sendCurve(s, p.curve[(size_t) step], offset, out);

    const bool held = sounding >= 0 && offBeat < 0.0;       // previous step tied into this one
    if (!st.gate || s.mute) {
        if (held) { out.add(Event::NoteOff, offset, soundingChannel, sounding, 0); sounding = -1; }
        return;
    }
    const int note = clampi(s.root + st.pitch + s.transpose, 0, 127);
    const int vel = clampi(st.vel + s.accent, 1, 127);
    const double len = st.tie ? -1.0 : onBeat + sb * std::max(0.05f, std::min(1.f, s.gateLen));

    if (held && note == sounding && s.channel == soundingChannel) { offBeat = len; return; }   // tie: keep sounding
    const int prev = sounding, prevCh = soundingChannel;
    const bool legato = held && (note != prev || s.channel != prevCh);
    if (prev >= 0 && !legato) out.add(Event::NoteOff, offset, prevCh, prev, 0);
    out.add(Event::NoteOn, offset, s.channel, note, vel);
    if (legato) out.add(Event::NoteOff, offset, prevCh, prev, 0);   // after the new note, so mono synths glide
    sounding = note; soundingChannel = s.channel; offBeat = len;
}

void Scheduler::process(const Bank& bank, const Settings& s, double beat0, double bps, int numSamples,
                        bool running, EventList& out) {
    if (!running || bps <= 0.0 || numSamples <= 0) { step = -1; return; }
    const double beat1 = beat0 + bps * numSamples;
    auto offsetOf = [&](double b) { return clampi((int) std::floor((b - beat0) / bps + 1e-6), 0, numSamples - 1); };
    if (s.mute && sounding >= 0) { out.add(Event::NoteOff, 0, soundingChannel, sounding, 0); sounding = -1; }

    constexpr double eps = 1e-9;
    double from = beat0;
    for (int guard = 0; guard < 512; ++guard) {
        const int pat = current >= 0 ? current : clampi(s.pattern, 0, kPatterns - 1);
        const double sb = rateBeats(bank.p[(size_t) pat].rate);
        // first step (by onset) that has not been started yet and begins at or after `from`
        int64_t n = (int64_t) std::floor(from / sb) - 1;
        while (onsetBeat(n, sb, s.swing) < from - eps || (lastStepNumber != INT64_MIN && n == lastStepNumber)) ++n;
        // starting mid-step (transport start just after a grid line) still plays that step
        if (lastStepNumber == INT64_MIN) {
            const int64_t prev = n - 1;
            if (prev >= 0 && from - onsetBeat(prev, sb, s.swing) < 0.01) n = prev;
        }
        const double on = std::max(from, onsetBeat(n, sb, s.swing));
        const bool stepDue = on < beat1 - eps;
        if (sounding >= 0 && offBeat >= 0.0 && offBeat < beat1 && (!stepDue || offBeat <= on + eps)) {
            out.add(Event::NoteOff, offsetOf(offBeat), soundingChannel, sounding, 0);
            sounding = -1; offBeat = -1.0;
            continue;
        }
        if (!stepDue) break;
        lastStepNumber = n;
        startStep(bank, s, n, onsetBeat(n, sb, s.swing), offsetOf(on), out);
        from = on + eps * 2;
    }

    // smooth curve: sample the glide every 64 samples
    if (current >= 0 && step >= 0) {
        const Pattern& p = bank.p[(size_t) current];
        if (p.smooth) {
            const double sb = rateBeats(p.rate);
            for (int off = 0; off < numSamples; off += 64) {
                const double pos = std::max(0.0, beat0 + bps * off) / sb;
                const auto n = (int64_t) std::floor(pos);
                const float frac = (float) (pos - (double) n);
                const float a = p.curve[(size_t) stepIndexFor(p, n)], b = p.curve[(size_t) stepIndexFor(p, n + 1)];
                sendCurve(s, a + (b - a) * frac, off, out);
            }
        }
    }
}

} // namespace gr
