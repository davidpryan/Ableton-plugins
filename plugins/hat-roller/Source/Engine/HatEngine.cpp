#include "HatEngine.h"
#include <algorithm>
#include <cmath>

namespace hat {

namespace {

constexpr double kRateBeats[kNumRates] = { 1.0, 0.5, 0.25, 0.125, 0.0625 };
constexpr double kEps = 1e-9;

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) {
        s = seed * 2654435761u + 0x9E3779B9u;
        if (s == 0) s = 0x1234567u;
        for (int i = 0; i < 8; ++i) next();
    }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni() { return (next() >> 8) * (1.0 / 16777216.0); }   // [0,1)
};

struct Hit {
    double start;       // beats, pre-swing/humanize
    double len;         // nominal slot length of this hit (gate reference)
    double grid;        // swing grid length (<=0 : no swing)
    float  velMul;      // 0..1
};

double feelFactor(int feel) { return feel == 1 ? 2.0 / 3.0 : (feel == 2 ? 1.5 : 1.0); }

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Fill [from,to) with evenly spaced hits of length `step`.
void fillRun(std::vector<Hit>& h, double from, double to, double step, float velMul = 1.f) {
    if (step <= 0) return;
    for (int i = 0; from + i * step < to - kEps; ++i)
        h.push_back({ from + i * step, step, step, velMul });
}

double shape(double t, double curve) {
    // curve>0 : slow then fast (t^p, p>1); curve<0 : fast then slow
    return std::pow(std::min(1.0, std::max(0.0, t)), std::pow(4.0, curve));
}

} // namespace

double slotBeats(int rate, int feel) {
    return kRateBeats[clampi(rate, 0, kNumRates - 1)] * feelFactor(clampi(feel, 0, kNumFeels - 1));
}

const char* patternName(PatternType p) {
    switch (p) {
        case PatternType::Straight:      return "Straight";
        case PatternType::TrapRoll:      return "Trap Roll";
        case PatternType::Accelerate:    return "Accelerate";
        case PatternType::Decelerate:    return "Decelerate";
        case PatternType::Stutter:       return "Stutter";
        case PatternType::Ratchet:       return "Ratchet";
        case PatternType::Skip:          return "Skip";
        case PatternType::TripletBounce: return "Triplet Bounce";
        case PatternType::Custom:        return "Custom";
        default: return "?";
    }
}
const char* rateName(int r) {
    static const char* n[kNumRates] = { "1/4", "1/8", "1/16", "1/32", "1/64" };
    return n[clampi(r, 0, kNumRates - 1)];
}
const char* feelName(int f) {
    static const char* n[kNumFeels] = { "Straight", "Triplet", "Dotted" };
    return n[clampi(f, 0, kNumFeels - 1)];
}

std::vector<NoteEvent> generateCycle(const Settings& s) {
    const double cycle = (double) std::max(1, s.cycleBeats);
    const int rate = clampi(s.rate, 0, kNumRates - 1);
    const int feel = clampi(s.feel, 0, kNumFeels - 1);
    const double slot = slotBeats(rate, feel);
    const int ratchets = clampi(s.ratchetCount, 1, 6);
    std::vector<Hit> hits;
    hits.reserve(256);

    switch (s.pattern) {
    case PatternType::Straight:
    default:
        fillRun(hits, 0, cycle, slot);
        break;
    case PatternType::TrapRoll: {
        // half the cycle at 2x slot (1/8), a quarter at slot (1/16), final quarter at slot/2 (1/32)
        fillRun(hits, 0, cycle * 0.5, slot * 2);
        fillRun(hits, cycle * 0.5, cycle * 0.75, slot);
        fillRun(hits, cycle * 0.75, cycle, slot * 0.5);
        break;
    }
    case PatternType::Accelerate:
    case PatternType::Decelerate: {
        const double mult[4] = { 2.0, 1.0, 0.5, 0.25 };
        const bool acc = s.pattern == PatternType::Accelerate;
        for (int p = 0; p < 4; ++p) {
            double m = acc ? mult[p] : mult[3 - p];
            fillRun(hits, cycle * p / 4.0, cycle * (p + 1) / 4.0, slot * m);
        }
        break;
    }
    case PatternType::Stutter: {
        // group of two slots: two fast hits (half slot each) then a one-slot gap
        const double grp = slot * 2;
        for (int g = 0; g * grp < cycle - kEps; ++g) {
            double b = g * grp;
            hits.push_back({ b, slot * 0.5, slot, 1.f });
            if (b + slot * 0.5 < cycle - kEps) hits.push_back({ b + slot * 0.5, slot * 0.5, slot, 0.8f });
        }
        break;
    }
    case PatternType::Ratchet: {
        for (int g = 0; g * slot < cycle - kEps; ++g) {
            double sub = slot / ratchets;
            for (int r = 0; r < ratchets; ++r) {
                double st = g * slot + r * sub;
                if (st < cycle - kEps) hits.push_back({ st, sub, slot, r == 0 ? 1.f : 0.8f });
            }
        }
        break;
    }
    case PatternType::Skip: {
        // group of three slots: hit, rest, hit-hit (second pair at half-slot)
        const double grp = slot * 3;
        for (int g = 0; g * grp < cycle - kEps; ++g) {
            double b = g * grp;
            const double off[3] = { 0.0, 2.0, 2.5 };
            const double len[3] = { 1.0, 0.5, 0.5 };
            const float  vm[3]  = { 1.f, 1.f, 0.75f };
            for (int k = 0; k < 3; ++k) {
                double st = b + off[k] * slot;
                if (st < cycle - kEps) hits.push_back({ st, len[k] * slot, slot, vm[k] });
            }
        }
        break;
    }
    case PatternType::TripletBounce: {
        const double ts = (feel == 1) ? slot : slot * 2.0 / 3.0;
        for (int i = 0; i * ts < cycle - kEps; ++i)
            hits.push_back({ i * ts, ts, ts * 2, (i % 3 == 0) ? 1.f : 0.7f });
        break;
    }
    case PatternType::Custom: {
        for (int i = 0; i * slot < cycle - kEps; ++i) {
            int g = i % kGridSteps;
            if (!s.gridOn[g]) continue;
            int rc = clampi(s.gridRatchet[g], 1, 6);
            float gv = clampf(s.gridVel[g], 0.f, 1.f);
            if (gv <= 0.f) continue;
            double sub = slot / rc;
            for (int r = 0; r < rc; ++r)
                hits.push_back({ i * slot + r * sub, sub, slot, gv });
        }
        break;
    }
    }

    std::vector<NoteEvent> out;
    out.reserve(hits.size());
    if (s.density <= 0.f) return out;

    Rng rng(s.seed);
    const float swing = clampf(s.swing, 0.f, 0.75f);
    const float gate = clampf(s.gate, 0.05f, 2.0f);
    const float gateRamp = clampf(s.gateRamp, -1.f, 1.f);
    const double top = cycle - 1e-6;

    for (const Hit& h : hits) {
        // fixed draw order per hit keeps results stable when probability/density change
        const double rProb = rng.uni(), rDens = rng.uni(), rVel = rng.uni(), rTime = rng.uni();
        const double t = h.start / cycle;

        if (rProb >= s.probability) continue;
        if (s.density < 1.f) {
            double keep = 1.0 - (1.0 - s.density) * (0.4 + 0.6 * t);
            if (rDens >= keep) continue;
        }

        double start = h.start;
        if (swing > 0.f && h.grid > 0) {
            long idx = (long) std::floor(h.start / h.grid + 1e-6);
            if (idx % 2 != 0) start += swing * h.grid;
        }
        if (s.humanizeTime > 0.f)
            start += (rTime * 2.0 - 1.0) * 0.12 * clampf(s.humanizeTime, 0.f, 1.f) * h.len;
        start = std::min(std::max(start, 0.0), top);

        // velocity
        double u = shape(t, clampf(s.velCurve, -1.f, 1.f));
        double v = s.velStart + (s.velEnd - s.velStart) * u;
        v *= h.velMul;
        double beatPos = h.start - std::floor(h.start + 1e-6);
        if (s.accent > 0.f && beatPos < 1e-6) v += clampf(s.accent, 0.f, 1.f) * 30.0;
        if (s.humanizeVel > 0.f) v += (rVel * 2.0 - 1.0) * 24.0 * clampf(s.humanizeVel, 0.f, 1.f);

        // gate
        double len = h.len * gate * std::pow(2.0, gateRamp * (2.0 * t - 1.0));
        len = std::max(len, 0.001);

        // pitch
        double pu = shape(t, clampf(s.pitchCurve, -1.f, 1.f));
        double p = s.pitchStart + (s.pitchEnd - s.pitchStart) * pu;
        int pitch = s.pitchQuantize ? (int) std::lround(p) : (int) p;   // offset is integral either way

        NoteEvent e;
        e.startBeats = start;
        e.lengthBeats = len;
        e.pitchOffset = pitch;
        e.velocity = clampi((int) std::lround(v), 1, 127);
        out.push_back(e);
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const NoteEvent& a, const NoteEvent& b) { return a.startBeats < b.startBeats; });
    return out;
}

// ------------------------------------------------------------------------------------
void Scheduler::setSettings(const Settings& s) {
    settings_ = s;
    cycle_ = generateCycle(s);
    cycle_.reserve(std::max<size_t>(cycle_.capacity(), 1024));
    pending_.reserve(std::max<size_t>(pending_.capacity(), 512));
}

void Scheduler::reset() {
    pending_.clear();
    lastHeld_ = -1;
    cycleOrigin_ = 0;
    lastPpqEnd_ = -1;
}

void Scheduler::process(double ppqStart, double bps, int numSamples, int heldNote, int /*heldVelocity*/,
                        bool retrigger, std::vector<ScheduledNote>& out) {
    const size_t firstNew = out.size();
    const double ppqEnd = ppqStart + bps * numSamples;
    const int last = numSamples > 0 ? numSamples - 1 : 0;
    auto offsetOf = [&](double beat) {
        if (bps <= 0) return 0;
        double o = std::floor((beat - ppqStart) / bps);
        return o < 0 ? 0 : (o > last ? last : (int) o);
    };
    auto flushAll = [&]() {
        for (const auto& p : pending_) out.push_back({ 0, false, p.note, 0 });
        pending_.clear();
    };

    // transport discontinuity (loop / seek / stop-start)
    bool jumped = lastPpqEnd_ >= 0 && std::fabs(ppqStart - lastPpqEnd_) > std::max(bps * 2.0, 1e-6);
    if (jumped) flushAll();

    const bool newNote = heldNote >= 0 && (heldNote != lastHeld_ || jumped);
    if (heldNote != lastHeld_) flushAll();

    if (heldNote < 0) {
        lastHeld_ = -1;
        lastPpqEnd_ = ppqEnd;
        return;
    }
    if (!retrigger) cycleOrigin_ = 0;
    else if (newNote || lastHeld_ < 0) cycleOrigin_ = ppqStart;
    lastHeld_ = heldNote;
    lastPpqEnd_ = ppqEnd;

    const double cyc = (double) std::max(1, settings_.cycleBeats);
    if (!cycle_.empty() && numSamples > 0 && bps > 0) {
        long k = (long) std::floor((ppqStart - cycleOrigin_) / cyc + 1e-12);
        if (k < 0 && retrigger) k = 0;
        for (; cycleOrigin_ + k * cyc < ppqEnd; ++k) {
            const double org = cycleOrigin_ + k * cyc;
            // first event with abs start >= ppqStart
            double rel = ppqStart - org;
            auto it = std::lower_bound(cycle_.begin(), cycle_.end(), rel - 1e-9,
                [](const NoteEvent& e, double v) { return e.startBeats < v; });
            for (; it != cycle_.end(); ++it) {
                const double abs = org + it->startBeats;
                if (abs >= ppqEnd) break;
                // due note-offs (and same-pitch overlaps) go before this note-on
                const int note = clampi(heldNote + it->pitchOffset, 0, 127);
                for (size_t i = 0; i < pending_.size();) {
                    if (pending_[i].offBeat <= abs || pending_[i].note == note) {
                        out.push_back({ offsetOf(std::min(pending_[i].offBeat, abs)), false, pending_[i].note, 0 });
                        pending_[i] = pending_.back();
                        pending_.pop_back();
                    } else ++i;
                }
                out.push_back({ offsetOf(abs), true, note, it->velocity });
                pending_.push_back({ abs + it->lengthBeats, note });
            }
        }
    }
    for (size_t i = 0; i < pending_.size();) {
        if (pending_[i].offBeat < ppqEnd) {
            out.push_back({ offsetOf(pending_[i].offBeat), false, pending_[i].note, 0 });
            pending_[i] = pending_.back();
            pending_.pop_back();
        } else ++i;
    }
    // stable insertion sort of newly appended events by sample offset (no allocation)
    for (size_t i = firstNew + 1; i < out.size(); ++i) {
        ScheduledNote x = out[i];
        size_t j = i;
        while (j > firstNew && out[j - 1].sampleOffset > x.sampleOffset) { out[j] = out[j - 1]; --j; }
        out[j] = x;
    }
}

// ------------------------------------------------------------------------------------
namespace {
void putVar(std::vector<uint8_t>& b, uint32_t v) {
    uint8_t tmp[5]; int n = 0;
    tmp[n++] = v & 0x7F;
    while (v >>= 7) tmp[n++] = (uint8_t)((v & 0x7F) | 0x80);
    while (n--) b.push_back(tmp[n]);
}
void put32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 3; i >= 0; --i) b.push_back((uint8_t)(v >> (8 * i)));
}
void put16(std::vector<uint8_t>& b, uint32_t v) { b.push_back((uint8_t)(v >> 8)); b.push_back((uint8_t) v); }
}

std::vector<uint8_t> exportMidiFile(const Settings& s, int baseNote, int repeatCycles, double bpm) {
    constexpr int kPPQ = 480;
    if (repeatCycles < 1) repeatCycles = 1;
    if (!(bpm > 1.0)) bpm = 120.0;
    const auto cyc = generateCycle(s);
    const double cycleBeats = (double) std::max(1, s.cycleBeats);

    struct N { long on, off; int note, vel; };
    std::vector<N> notes;
    for (int c = 0; c < repeatCycles; ++c)
        for (const auto& e : cyc) {
            long on = std::lround((c * cycleBeats + e.startBeats) * kPPQ);
            long off = std::max(on + 1, std::lround((c * cycleBeats + e.startBeats + e.lengthBeats) * kPPQ));
            notes.push_back({ on, off, clampi(baseNote + e.pitchOffset, 0, 127), e.velocity });
        }
    // truncate overlaps of the same pitch
    for (size_t i = 0; i < notes.size(); ++i)
        for (size_t j = i + 1; j < notes.size(); ++j)
            if (notes[j].note == notes[i].note && notes[j].on >= notes[i].on) {
                if (notes[j].on < notes[i].off) notes[i].off = std::max(notes[i].on + 1, notes[j].on);
                break;
            }

    struct Ev { long tick; int order; int note, vel; bool on; };
    std::vector<Ev> evs;
    for (const auto& n : notes) {
        evs.push_back({ n.on, 1, n.note, n.vel, true });
        evs.push_back({ n.off, 0, n.note, 0, false });
    }
    std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });

    std::vector<uint8_t> trk;
    static const char name[] = "Hat Roller";
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x03); trk.push_back((uint8_t)(sizeof(name) - 1));
    for (size_t i = 0; i + 1 < sizeof(name); ++i) trk.push_back((uint8_t) name[i]);
    uint32_t us = (uint32_t) std::lround(60000000.0 / bpm);
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x51); trk.push_back(0x03);
    trk.push_back((uint8_t)(us >> 16)); trk.push_back((uint8_t)(us >> 8)); trk.push_back((uint8_t) us);
    long prev = 0;
    for (const auto& e : evs) {
        putVar(trk, (uint32_t)(e.tick - prev)); prev = e.tick;
        trk.push_back(e.on ? 0x90 : 0x80);
        trk.push_back((uint8_t) e.note);
        trk.push_back((uint8_t)(e.on ? e.vel : 64));
    }
    long endTick = std::max(prev, (long) std::lround(repeatCycles * cycleBeats * kPPQ));
    putVar(trk, (uint32_t)(endTick - prev));
    trk.push_back(0xFF); trk.push_back(0x2F); trk.push_back(0x00);

    std::vector<uint8_t> f;
    f.reserve(trk.size() + 22);
    f.insert(f.end(), { 'M', 'T', 'h', 'd' });
    put32(f, 6); put16(f, 0); put16(f, 1); put16(f, kPPQ);
    f.insert(f.end(), { 'M', 'T', 'r', 'k' });
    put32(f, (uint32_t) trk.size());
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}

} // namespace hat
