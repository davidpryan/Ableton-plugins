#include "LaneEngine.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace dl {
namespace {
const double kRateBeats[kNumRates] = { 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };
const char* const kRateNames[kNumRates] = { "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" };
const char* const kDirNames[kNumDirections] = { "Forward", "Reverse", "Ping-pong", "Random" };
const char* const kLaneNames[kLanes] = { "Kick", "Snare", "Clap", "Closed Hat", "Open Hat", "Tom", "Rim", "Perc" };

uint32_t mix(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}
uint32_t hash(uint32_t a, uint32_t b, uint64_t c) {
    return mix(mix(mix(a + 0x9e3779b9u) ^ (b * 0x85ebca6bu)) ^ (uint32_t) c ^ (uint32_t) (c >> 32) * 0xc2b2ae35u);
}
long long floorMod(long long a, long long m) { const long long r = a % m; return r < 0 ? r + m : r; }
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
} // namespace

double rateBeats(int r) { return kRateBeats[clampi(r, 0, kNumRates - 1)]; }
const char* rateName(int r) { return kRateNames[clampi(r, 0, kNumRates - 1)]; }
const char* directionName(int d) { return kDirNames[clampi(d, 0, kNumDirections - 1)]; }
const char* laneName(int l) { return kLaneNames[clampi(l, 0, kLanes - 1)]; }

int stepForTick(const Lane& lane, uint32_t seed, int laneIndex, long long tick) {
    const int len = clampi(lane.length, 1, kSteps);
    switch (lane.direction) {
        case Reverse: return len - 1 - (int) floorMod(tick, len);
        case PingPong: {
            if (len == 1) return 0;
            const int p = (int) floorMod(tick, 2 * len - 2);
            return p < len ? p : 2 * len - 2 - p;
        }
        case Random: return (int) (hash(seed, (uint32_t) laneIndex + 101u, (uint64_t) tick) % (uint32_t) len);
        default: return (int) floorMod(tick, len);
    }
}

int collectHits(const Bank& bank, int pattern, const Settings& s, double start, double end, Hit* out, int maxOut) {
    int count = 0;
    if (!(end > start)) return 0;
    const auto& pat = bank.patterns[(size_t) clampi(pattern, 0, kPatterns - 1)];
    for (int l = 0; l < kLanes; ++l) {
        const bool audible = s.soloMask != 0 ? (s.soloMask >> l) & 1 : !((s.muteMask >> l) & 1);
        if (!audible) continue;
        const auto& lane = pat.lanes[(size_t) l];
        const double len = rateBeats(lane.rate);
        const double slide = clampi(lane.slide, -50, 50) * 0.01 * len;
        // offsets stay within one step, so two ticks of margin on each side is enough
        const long long first = (long long) std::floor(start / len) - 2;
        const long long last = (long long) std::floor(end / len) + 2;
        for (long long k = std::max(0LL, first); k <= last; ++k) {
            const auto& step = lane.steps[(size_t) stepForTick(lane, bank.seed, l, k)];
            if (!step.on) continue;
            const float chance = step.chance * 0.01f * s.chance;
            if (chance < 1.f && (hash(bank.seed, (uint32_t) l, (uint64_t) k) % 10000u) >= (uint32_t) (chance * 10000.f))
                continue;
            const double swing = (k & 1) ? std::min(1.f, std::max(0.f, s.shuffle)) * len / 3.0 : 0.0;
            const int reps = clampi(step.repeat, 1, kMaxRepeat);
            const double slot = len / reps;
            for (int r = 0; r < reps; ++r) {
                double t = (double) k * len + swing + slide + r * slot;
                if (t < 0.0) t = 0.0;    // an early-slid first step still plays at song start
                if (t < start || t >= end || count >= maxOut) continue;
                auto& h = out[count++];
                h.time = t;
                h.length = std::max(0.005, slot * std::min(1.f, std::max(0.05f, s.gate)));
                h.lane = l;
                h.note = bank.notes[(size_t) l] & 127;
                // repeats taper slightly so a roll has shape
                h.velocity = clampi((int) std::lround(step.velocity * s.velocity * (1.0 - 0.08 * r)), 1, 127);
            }
        }
    }
    std::sort(out, out + count, [](const Hit& a, const Hit& b) {
        return a.time != b.time ? a.time < b.time : a.lane < b.lane;
    });
    return count;
}

void randomiseLane(Lane& lane, int laneIndex, uint32_t seed) {
    static const int density[kLanes] = { 32, 18, 12, 70, 15, 18, 20, 25 };
    for (int i = 0; i < kSteps; ++i) {
        const uint32_t h = hash(seed, (uint32_t) laneIndex, (uint64_t) i);
        auto& s = lane.steps[(size_t) i];
        s.on = (int) (h % 100u) < density[clampi(laneIndex, 0, kLanes - 1)] ? 1 : 0;
        s.velocity = (uint8_t) (60 + (h >> 8) % 68u);
        s.repeat = (uint8_t) (((h >> 16) % 12u) == 0 ? 2 : 1);
        s.chance = (uint8_t) (((h >> 24) % 7u) == 0 ? 50 : 100);
    }
}

void shiftLane(Lane& lane, int amount) {
    const int len = clampi(lane.length, 1, kSteps);
    const auto copy = lane.steps;
    for (int i = 0; i < len; ++i)
        lane.steps[(size_t) floorMod(i + amount, len)] = copy[(size_t) i];
}

void alterLane(Lane& lane, uint32_t seed) {
    const int len = clampi(lane.length, 1, kSteps);
    for (int i = len - 1; i > 0; --i)
        std::swap(lane.steps[(size_t) i], lane.steps[(size_t) (hash(seed, 7u, (uint64_t) i) % (uint32_t) (i + 1))]);
}

std::string bankToString(const Bank& b) {
    std::ostringstream o;
    o << "DL1 " << b.seed;
    for (auto n : b.notes) o << ' ' << (int) n;
    for (const auto& p : b.patterns)
        for (const auto& l : p.lanes) {
            o << ' ' << (int) l.length << ' ' << (int) l.rate << ' ' << (int) l.direction << ' ' << (int) l.slide;
            for (const auto& s : l.steps)
                o << ' ' << (int) s.on << ' ' << (int) s.velocity << ' ' << (int) s.repeat << ' ' << (int) s.chance;
        }
    return o.str();
}

bool bankFromString(const std::string& text, Bank& bank) {
    std::istringstream in(text);
    std::string tag;
    long long v = 0;
    if (!(in >> tag) || tag != "DL1") return false;
    bool ok = true;
    auto next = [&](int lo, int hi) {
        if (!(in >> v)) { ok = false; return lo; }
        return (int) (v < lo ? lo : (v > hi ? hi : v));
    };
    Bank b;
    if (!(in >> v)) return false;
    b.seed = (uint32_t) v;
    for (auto& n : b.notes) n = (uint8_t) next(0, 127);
    for (auto& p : b.patterns)
        for (auto& l : p.lanes) {
            l.length = (uint8_t) next(1, kSteps);
            l.rate = (uint8_t) next(0, kNumRates - 1);
            l.direction = (uint8_t) next(0, kNumDirections - 1);
            l.slide = (int8_t) next(-50, 50);
            for (auto& s : l.steps) {
                s.on = (uint8_t) next(0, 1);
                s.velocity = (uint8_t) next(1, 127);
                s.repeat = (uint8_t) next(1, kMaxRepeat);
                s.chance = (uint8_t) next(0, 100);
            }
        }
    if (ok) bank = b;
    return ok;
}

std::vector<uint8_t> exportMidiFile(const Bank& bank, int pattern, const Settings& s, int bars, double bpm, int channel) {
    constexpr int ppq = 480;
    const double beats = clampi(bars, 1, 64) * 4.0;
    std::vector<Hit> hits(32768);
    const int n = collectHits(bank, pattern, s, 0.0, beats, hits.data(), (int) hits.size());

    struct Ev { long tick; int order; uint8_t status, d1, d2; };
    std::vector<Ev> ev;
    const uint8_t ch = (uint8_t) (clampi(channel, 1, 16) - 1);
    const long endTick = std::lround(beats * ppq);
    for (int i = 0; i < n; ++i) {
        const long on = std::lround(hits[(size_t) i].time * ppq);
        long off = std::min(endTick, std::lround((hits[(size_t) i].time + hits[(size_t) i].length) * ppq));
        // never overlap the next hit on the same note
        for (int j = i + 1; j < n; ++j)
            if (hits[(size_t) j].note == hits[(size_t) i].note) {
                off = std::min(off, std::lround(hits[(size_t) j].time * ppq));
                break;
            }
        if (off <= on) continue;
        const auto note = (uint8_t) hits[(size_t) i].note;
        ev.push_back({ on, 1, (uint8_t) (0x90 | ch), note, (uint8_t) hits[(size_t) i].velocity });
        ev.push_back({ off, 0, (uint8_t) (0x80 | ch), note, 0 });
    }
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });

    std::vector<uint8_t> trk;
    auto varlen = [&](unsigned long v) {
        uint8_t buf[5]; int c = 0;
        buf[c++] = (uint8_t) (v & 0x7f);
        while (v >>= 7) buf[c++] = (uint8_t) ((v & 0x7f) | 0x80);
        while (c) trk.push_back(buf[--c]);
    };
    const uint32_t us = (uint32_t) std::lround(60000000.0 / std::max(20.0, bpm));
    varlen(0);
    for (uint8_t b : { (uint8_t) 0xff, (uint8_t) 0x51, (uint8_t) 3, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us })
        trk.push_back(b);
    long prev = 0;
    for (const auto& e : ev) {
        varlen((unsigned long) (e.tick - prev));
        prev = e.tick;
        trk.push_back(e.status); trk.push_back(e.d1); trk.push_back(e.d2);
    }
    varlen((unsigned long) std::max(0L, endTick - prev));
    trk.push_back(0xff); trk.push_back(0x2f); trk.push_back(0);

    std::vector<uint8_t> f { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, (ppq >> 8) & 0xff, ppq & 0xff, 'M','T','r','k' };
    const auto size = (uint32_t) trk.size();
    for (int shift = 24; shift >= 0; shift -= 8) f.push_back((uint8_t) (size >> shift));
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}

} // namespace dl
