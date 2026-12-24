#include "TerrainEngine.h"
#include "MapData.h"
#include <algorithm>
#include <cmath>

namespace dt {
namespace {
const double kRates[kNumRates] = { 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.1875, 0.125 };

float digit(const char* row, int step) { return row[step] == '.' ? 0.f : (float) (row[step] - '0'); }

uint32_t mix(uint32_t a) {
    a ^= a >> 16; a *= 0x7feb352du;
    a ^= a >> 15; a *= 0x846ca68bu;
    return a ^ (a >> 16);
}
float unit(uint32_t seed, int part, long long tick) {
    const auto t = (uint64_t) tick;
    const uint32_t h = mix(mix(seed + 0x9e3779b9u * (uint32_t) (part + 1)) ^ (uint32_t) t ^ mix((uint32_t) (t >> 32)));
    return (float) (h >> 8) / 16777216.f;
}
long long floorMod(long long a, long long b) { return ((a % b) + b) % b; }
} // namespace

double rateBeats(int rate) { return kRates[std::clamp(rate, 0, kNumRates - 1)]; }
const char* rateName(int rate) {
    static const char* const n[kNumRates] = { "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32.", "1/32" };
    return n[std::clamp(rate, 0, kNumRates - 1)];
}
const char* mapName(int map) {
    static const char* const n[kMaps] = { "Foundry", "Breakwater", "Halfmoon", "Tidepool" };
    return n[std::clamp(map, 0, kMaps - 1)];
}
const char* mapBlurb(int map) {
    static const char* const n[kMaps] = { "Four-on-the-floor machine beats", "Broken, funk-leaning kits",
                                          "Half-time weight and fast hats", "Clave and dembow percussion" };
    return n[std::clamp(map, 0, kMaps - 1)];
}
const char* partName(int part) {
    static const char* const n[kParts] = { "Kick", "Snare", "Hat", "Perc" };
    return n[std::clamp(part, 0, kParts - 1)];
}

float weightAt(int map, int part, float x, float y, int step) {
    const auto& m = data::kMapData[std::clamp(map, 0, kMaps - 1)][std::clamp(part, 0, kParts - 1)];
    step = (int) floorMod(step, 16);
    x = std::clamp(x, 0.f, 1.f);
    y = std::clamp(y, 0.f, 1.f);
    const float bl = digit(m.bottomLeft, step), br = digit(m.bottomRight, step),
                tl = digit(m.topLeft, step), tr = digit(m.topRight, step), c = digit(m.centre, step);
    // Four triangles meeting at the centre: exact at all five anchors and continuous everywhere.
    const float dx = x - 0.5f, dy = y - 0.5f, ax = std::abs(dx), ay = std::abs(dy);
    const float edge = 2.f * std::max(ax, ay);                 // 0 at the centre, 1 on the border
    if (edge <= 0.f) return c;
    float border;
    if (ax >= ay) {
        const float t = dy / (2.f * ax) + 0.5f;
        border = dx > 0 ? br + (tr - br) * t : bl + (tl - bl) * t;
    } else {
        const float t = dx / (2.f * ay) + 0.5f;
        border = dy > 0 ? tl + (tr - tl) * t : bl + (br - bl) * t;
    }
    return c + (border - c) * edge;
}

int partVelocity(const Settings& s, int part, long long tick) {
    const auto& p = s.parts[(size_t) part];
    if (p.density <= 0.f) return 0;
    const long long length = std::clamp(s.length, 1, kMaxLength);
    const int pos = (int) floorMod(tick - s.resetTick, length);
    const int step = pos % 16;
    float w = weightAt(s.map, part, p.locked ? p.lockX : s.x, p.locked ? p.lockY : s.y, step);
    if ((pos / 16) % 2 == 1)
        w = std::max(w, digit(data::kMapData[std::clamp(s.map, 0, kMaps - 1)][part].turn, step));
    if (p.random > 0.f) w += (unit(s.seed, part, tick) - 0.5f) * 14.f * p.random;
    const float threshold = 9.f * (1.f - std::min(p.density, 1.f));
    if (w < 0.5f || w < threshold) return 0;
    // Strong steps sit above the middle velocity and weak ones below it, as far as Accent says.
    const float strength = std::clamp((std::min(w, 9.f) - 1.f) / 8.f, 0.f, 1.f);
    return std::clamp((int) std::lround(96.f + p.accent * (strength * 80.f - 49.f)), 1, 127);
}

int echoVelocity(const Settings& s, int part, long long tick) {
    const auto& p = s.parts[(size_t) part];
    if (p.echo <= 0.f || p.density <= 0.f || partVelocity(s, part, tick) > 0) return 0;
    long long before = 1, after = 1;
    while (before <= kMaxLength && partVelocity(s, part, tick - before) == 0) ++before;
    if (before > kMaxLength) return 0;
    while (after <= kMaxLength && partVelocity(s, part, tick + after) == 0) ++after;
    if (after > kMaxLength) return 0;
    if (before != (before + after) / 2) return 0;          // only the step half way between two hits
    return std::clamp((int) std::lround(127.f * std::min(p.echo, 1.f)), 1, 127);
}

int collectHits(const Settings& s, double start, double end, Hit* out, int maxOut) {
    if (end <= start || maxOut <= 0) return 0;
    const double step = rateBeats(s.rate);
    const double late = (std::clamp((double) s.swing, 0.5, 0.75) - 0.5) * 2.0 * step;
    const double length = std::max(0.01, (double) s.gate * step);
    int count = 0;
    for (long long tick = (long long) std::floor(start / step) - 1; (double) tick * step < end; ++tick) {
        const double time = (double) tick * step + (floorMod(tick - s.resetTick, 2) == 1 ? late : 0.0);
        if (time < start || time >= end) continue;
        for (int part = 0; part < kParts; ++part) {
            if (s.parts[(size_t) part].mute) continue;
            int output = part, velocity = partVelocity(s, part, tick);
            if (velocity == 0) { output = part + kParts; velocity = echoVelocity(s, part, tick); }
            if (velocity == 0 || count >= maxOut) continue;
            out[count++] = { time, length, output, s.notes[(size_t) output], velocity };
        }
    }
    return count;
}

std::vector<uint8_t> exportMidiFile(const Settings& in, int bars, double bpm, int channel) {
    constexpr int ppq = 960;
    Settings s = in;
    s.resetTick = 0;
    const double beats = 4.0 * std::clamp(bars, 1, 64);
    std::vector<Hit> hits((size_t) (beats / rateBeats(s.rate) + 2) * kParts);
    hits.resize((size_t) collectHits(s, 0.0, beats - 1.0e-9, hits.data(), (int) hits.size()));

    struct Event { long tick; uint8_t status, note, velocity; };
    std::vector<Event> events;
    const uint8_t ch = (uint8_t) (std::clamp(channel, 1, 16) - 1);
    const long endTick = std::lround(beats * ppq);
    for (size_t i = 0; i < hits.size(); ++i) {
        const auto& h = hits[i];
        double off = h.time + h.length;
        for (size_t j = i + 1; j < hits.size(); ++j)
            if (hits[j].note == h.note) { off = std::min(off, hits[j].time); break; }
        const long on = std::lround(h.time * ppq);
        events.push_back({ on, (uint8_t) (0x90 | ch), (uint8_t) h.note, (uint8_t) h.velocity });
        events.push_back({ std::min(endTick, std::max(on + 1, std::lround(off * ppq))), (uint8_t) (0x80 | ch), (uint8_t) h.note, 0 });
    }
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        return a.tick != b.tick ? a.tick < b.tick : (a.status & 0xf0) < (b.status & 0xf0);
    });

    std::vector<uint8_t> track;
    auto varLen = [&](unsigned long v) {
        uint8_t b[5];
        int n = 0;
        do { b[n++] = (uint8_t) (v & 0x7f); v >>= 7; } while (v > 0);
        while (n > 0) { --n; track.push_back((uint8_t) (b[n] | (n > 0 ? 0x80 : 0))); }
    };
    const unsigned long tempo = (unsigned long) std::lround(60000000.0 / std::clamp(bpm, 20.0, 999.0));
    track.insert(track.end(), { 0x00, 0xff, 0x51, 0x03, (uint8_t) (tempo >> 16), (uint8_t) (tempo >> 8), (uint8_t) tempo });
    long last = 0;
    for (const auto& e : events) {
        varLen((unsigned long) (e.tick - last));
        last = e.tick;
        track.insert(track.end(), { e.status, e.note, e.velocity });
    }
    varLen((unsigned long) (endTick - last));
    track.insert(track.end(), { 0xff, 0x2f, 0x00 });

    std::vector<uint8_t> file { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t) (ppq >> 8), (uint8_t) (ppq & 0xff),
                                'M', 'T', 'r', 'k' };
    const auto size = (uint32_t) track.size();
    for (int shift = 24; shift >= 0; shift -= 8) file.push_back((uint8_t) (size >> shift));
    file.insert(file.end(), track.begin(), track.end());
    return file;
}

} // namespace dt
