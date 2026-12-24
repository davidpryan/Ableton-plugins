#include "WindsEngine.h"
#include <algorithm>
#include <cmath>

namespace fw {
namespace {

int clampi(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

// One independent random number in [0, 1) per (variation, line, cycle, step, purpose).
float roll(int variation, int line, int64_t cycle, int step, int purpose) {
    uint64_t x = (uint64_t) variation * (uint64_t) 0x9E3779B97F4A7C15ull;
    for (uint64_t part : { (uint64_t) line + 1, (uint64_t) cycle + 1, (uint64_t) step + 1, (uint64_t) purpose + 1 }) {
        x ^= part + (uint64_t) 0x9E3779B97F4A7C15ull + (x << 6) + (x >> 2);
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        x ^= x >> 31;
    }
    return (float) (x >> 40) / 16777216.f;
}

enum Purpose { Flip, Vel, Len, PitchMove, PitchDir, PitchSize, PitchEdge };

// Every note one line plays in one cycle.
template <typename Fn>
void lineNotes(const Line& l, int index, float master, int variation, int64_t cycle, int globalSteps, Fn&& fn) {
    if (!l.on) return;
    const double total = cycleBeats(globalSteps);
    const double step = rateBeats(l.rate);
    const int length = clampi(l.steps, 1, kMaxSteps);
    const int hits = clampi(l.density, 1, length);
    const float patVary = clampf(l.patVary * master, 0.f, 1.f);
    const float lenVary = clampf(l.lenVary * master, 0.f, 1.f);
    const float velVary = clampf(l.velVary * master, 0.f, 1.f);
    const float pitchVary = clampf(l.pitchVary * master, 0.f, 1.f);
    auto rnd = [&](int k, Purpose p) { return roll(variation, index, cycle, k, p); };

    for (int k = 0; k < 512; ++k) {
        double pos = k * step;
        if (pos >= total - 1e-9) break;
        if (rateShuffles(l.rate) && (k & 1)) pos += step / 3.0;

        bool hit = euclidHit(k % length, hits, length);
        if (patVary > 0.f) {
            const float bias = clampf(l.bias, -1.f, 1.f);
            const float chance = patVary * 0.5f * (hit ? 1.f - bias : 1.f + bias);
            if (rnd(k, Flip) < chance) hit = !hit;
        }
        if (!hit) continue;

        Note n;
        n.line = index;
        n.pos = std::fmod(pos + clampi(l.shift, -4, 4) * 0.25, total);
        if (n.pos < 0.0) n.pos += total;
        if (n.pos > total - 1e-9) n.pos = 0.0;

        const double scaleLen = 1.0 + (rnd(k, Len) * 2.f - 1.f) * lenVary;
        n.len = std::max(0.01, step * std::max(0.05, clampf(l.length, 0.1f, 2.f) * scaleLen));
        n.vel = clampi((int) std::lround((float) l.velocity + (rnd(k, Vel) * 2.f - 1.f) * velVary * 63.f), 1, 127);

        int semis = 0;
        const int high = clampi(l.high, 0, 24), low = clampi(l.low, 0, 24);
        if (high + low > 0 && rnd(k, PitchMove) < pitchVary) {
            const bool up = rnd(k, PitchDir) * (float) (high + low) < (float) high;
            const float spread = clampf(l.spread, 0.f, 1.f);
            float m = rnd(k, PitchSize);
            if (spread < 0.5f) m = std::pow(m, 1.f + (0.5f - spread) * 8.f);
            else if (rnd(k, PitchEdge) < (spread - 0.5f) * 2.f) m = 1.f;
            semis = (int) std::lround(m * (float) (up ? high : low)) * (up ? 1 : -1);
        }
        n.semis = semis + clampi(l.offset, -24, 24);
        fn(n);
    }
}

// Is this position (beats within the cycle) inside the freeze zone?
bool inZone(const Settings& s, double pos) {
    if (s.freezeLen <= 0) return false;
    const double a = s.freezeStart * 0.25, b = a + s.freezeLen * 0.25;
    return pos >= a - 1e-9 && pos < b - 1e-9;
}

} // namespace

double rateBeats(int r) {
    static const double b[kNumRates] = { 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 0.25,
                                         1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625, 0.03125 };
    return b[clampi(r, 0, kNumRates - 1)];
}
bool rateShuffles(int r) { return r == 8; }
const char* rateName(int r) {
    static const char* n[kNumRates] = { "1/2", "3/8", "1/4", "3/16", "1/4T", "1/8", "1/8T", "1/16", "Shuffle",
                                        "1/16T", "1/32", "1/32T", "1/64", "1/128" };
    return n[clampi(r, 0, kNumRates - 1)];
}

static const char* kScaleNames[kNumScales] = {
    "Major", "Minor", "Lydian", "Mixolydian", "Dorian", "Phrygian", "Locrian", "Harmonic minor", "Melodic minor",
    "Major pentatonic", "Minor pentatonic", "Hemi pentatonic", "Dim half-whole", "Dim whole-half", "Whole tone", "Blues" };
// bit n = n semitones above the key
static const uint16_t kScaleMasks[kNumScales] = {
    0xAB5, 0x5AD, 0xAD5, 0x6B5, 0x6AD, 0x5AB, 0x56B, 0x9AD, 0xAAD,
    0x295, 0x4A9, 0x18D, 0x6DB, 0xB6D, 0x555, 0x4E9 };
const char* scaleName(int s) { return kScaleNames[clampi(s, 0, kNumScales - 1)]; }
bool inScale(int s, int semis) { return (kScaleMasks[clampi(s, 0, kNumScales - 1)] >> (((semis % 12) + 12) % 12)) & 1; }
const char* outputName(int m) {
    static const char* n[kNumOutputs] = { "Poly", "Mono high", "Mono low", "Mono last", "Mono line" };
    return n[clampi(m, 0, kNumOutputs - 1)];
}
const char* lineName(int l) {
    static const char* n[kLines] = { "North", "East", "South", "West" };
    return n[clampi(l, 0, kLines - 1)];
}

double cycleBeats(int globalSteps) { return clampi(globalSteps, 1, kMaxSteps) * 0.25; }

bool euclidHit(int index, int hits, int steps) {
    if (steps <= 0 || hits <= 0) return false;
    return (index * std::min(hits, steps)) % steps < std::min(hits, steps);
}

int finalPitch(const Settings& s, int semis) {
    int p = s.base + semis;
    if (s.toScale) {
        const int key = s.key < 0 ? s.base : s.key;
        for (int d = 0; d < 7; ++d) {                    // nearest scale note, downwards first
            if (inScale(s.scale, p - d - key)) { p -= d; break; }
            if (inScale(s.scale, p + d - key)) { p += d; break; }
        }
    }
    p += clampi(s.octave, -2, 2) * 12;
    while (p < 0) p += 12;
    while (p > 127) p -= 12;
    return p;
}

Take captureTake(const Settings& s, int64_t cycle) {
    Take t;
    t.valid = true;
    t.line = s.line;
    t.globalSteps = s.globalSteps;
    t.masterVary = s.masterVary;
    t.variation = s.variation;
    t.cycle = s.evolve ? cycle : 0;
    return t;
}

void cycleNotes(const Settings& s, const Take& take, int64_t cycle, NoteList& out) {
    out.n = 0;
    const double total = cycleBeats(s.globalSteps);
    auto add = [&](const Note& n) { if (out.n < NoteList::kMax) out.v[(size_t) out.n++] = n; };
    for (int i = 0; i < kLines; ++i) {
        const Line& live = s.line[(size_t) i];
        const bool frozen = take.valid && s.freezeLen > 0 && live.freezable;
        lineNotes(live, i, s.masterVary, s.variation, s.evolve ? cycle : 0, s.globalSteps, [&](const Note& n) {
            if (!(frozen && inZone(s, n.pos))) add(n);
        });
        if (!frozen) continue;
        // the take supplies the zone; the line's on switch stays live
        Line stored = take.line[(size_t) i];
        stored.on = live.on;
        lineNotes(stored, i, take.masterVary, take.variation, take.cycle, take.globalSteps, [&](const Note& n) {
            if (n.pos < total - 1e-9 && inZone(s, n.pos)) { Note f = n; f.frozen = true; add(f); }
        });
    }
}

// ---------------------------------------------------------------------------------------------
void Scheduler::allOff(int offset, EventList& out) {
    for (auto& v : voices)
        if (v.on) { out.add(Event::NoteOff, offset, v.channel, v.pitch, 0, v.line); v.on = false; }
    doneUpTo = -1.0;
}

int Scheduler::sounding() const {
    int n = 0;
    for (const auto& v : voices) n += v.on ? 1 : 0;
    return n;
}

// Sends the note-offs that fall at or before `upTo`, earliest first.
void Scheduler::release(double upTo, double beat0, double bps, int numSamples, EventList& out) {
    for (;;) {
        Voice* first = nullptr;
        for (auto& v : voices)
            if (v.on && v.end <= upTo && (first == nullptr || v.end < first->end)) first = &v;
        if (first == nullptr) return;
        const int off = clampi((int) std::floor((first->end - beat0) / bps + 1e-6), 0, numSamples - 1);
        out.add(Event::NoteOff, off, first->channel, first->pitch, 0, first->line);
        first->on = false;
    }
}

void Scheduler::startNote(const Settings& s, const Due& d, int offset, EventList& out) {
    const int pitch = finalPitch(s, d.note.semis);
    const int channel = s.split ? 1 + (s.channel - 1 + d.note.line) % 16 : clampi(s.channel, 1, 16);
    const double end = d.beat + d.note.len;
    for (auto& v : voices)                      // the same pitch overlapping itself becomes one longer note
        if (v.on && v.pitch == pitch && v.channel == channel) { v.end = std::max(v.end, end); return; }
    Voice* slot = nullptr;
    for (auto& v : voices) if (!v.on) { slot = &v; break; }
    if (slot == nullptr) return;
    *slot = Voice { true, pitch, channel, d.note.line, end };
    out.add(Event::NoteOn, offset, channel, pitch, d.note.vel, d.note.line);
}

// `batch` = the notes that start at the same instant, in line order.
void Scheduler::startBatch(const Settings& s, const Due* batch, int count, int offset, EventList& out) {
    if (s.output == 0) {
        for (int i = 0; i < count; ++i) startNote(s, batch[i], offset, out);
        return;
    }
    int best = 0;
    for (int i = 1; i < count; ++i) {
        const int a = finalPitch(s, batch[i].note.semis), b = finalPitch(s, batch[best].note.semis);
        if ((s.output == 1 && a > b) || (s.output == 2 && a < b) || (s.output >= 3 && batch[i].note.line < batch[best].note.line))
            best = i;
    }
    const int pitch = finalPitch(s, batch[best].note.semis);
    for (auto& v : voices) {
        if (!v.on) continue;
        const bool blocked = (s.output == 1 && v.pitch > pitch) || (s.output == 2 && v.pitch < pitch)
                          || (s.output == 4 && v.line < batch[best].note.line);
        if (blocked) return;
    }
    const int channel = s.split ? 1 + (s.channel - 1 + batch[best].note.line) % 16 : clampi(s.channel, 1, 16);
    for (auto& v : voices)
        if (v.on && !(v.pitch == pitch && v.channel == channel)) {
            out.add(Event::NoteOff, offset, v.channel, v.pitch, 0, v.line);
            v.on = false;
        }
    startNote(s, batch[best], offset, out);
}

void Scheduler::process(const Settings& s, const Take& take, double beat0, double bps, int numSamples, EventList& out) {
    if (bps <= 0.0 || numSamples <= 0) return;
    const double beat1 = beat0 + bps * numSamples;
    if (s.mute) {
        for (auto& v : voices)
            if (v.on) { out.add(Event::NoteOff, 0, v.channel, v.pitch, 0, v.line); v.on = false; }
        doneUpTo = beat1;
        return;
    }
    // A note exactly on a block edge must play once, so continue from where the last block stopped.
    double from = beat0;
    if (doneUpTo >= 0.0 && std::abs(doneUpTo - beat0) < 0.01) from = doneUpTo;
    else if (beat0 < 0.02) from = std::min(beat0, 0.0);
    from = std::max(0.0, from);

    const double total = cycleBeats(s.globalSteps);
    constexpr double chunk = 0.5;                   // bounds the number of notes gathered at once
    while (from < beat1 - 1e-9) {
        const double to = std::min(beat1, from + chunk);
        int count = 0;
        for (auto c = (int64_t) std::floor(from / total); (double) c * total < to; ++c) {
            cycleNotes(s, take, c, scratch);
            for (int i = 0; i < scratch.n && count < (int) due.size(); ++i) {
                const double at = (double) c * total + scratch.v[(size_t) i].pos;
                if (at >= from - 1e-9 && at < to - 1e-9) due[(size_t) count++] = { at, scratch.v[(size_t) i] };
            }
        }
        // insertion sort: stable (keeps line order at equal times) and allocation-free
        for (int i = 1; i < count; ++i) {
            const Due d = due[(size_t) i];
            int j = i - 1;
            while (j >= 0 && due[(size_t) j].beat > d.beat + 1e-9) { due[(size_t) (j + 1)] = due[(size_t) j]; --j; }
            due[(size_t) (j + 1)] = d;
        }
        for (int i = 0; i < count;) {
            int e = i + 1;
            while (e < count && due[(size_t) e].beat - due[(size_t) i].beat < 1e-9) ++e;
            release(due[(size_t) i].beat + 1e-9, beat0, bps, numSamples, out);
            const int off = clampi((int) std::floor((due[(size_t) i].beat - beat0) / bps + 1e-6), 0, numSamples - 1);
            startBatch(s, &due[(size_t) i], e - i, off, out);
            i = e;
        }
        from = to;
    }
    release(beat1 - 1e-9, beat0, bps, numSamples, out);
    doneUpTo = beat1;
}

} // namespace fw
