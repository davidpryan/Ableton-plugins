#include "Pattern.h"
#include <algorithm>
#include <cmath>

namespace ks
{
namespace
{
struct Rng
{
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed * 2654435761u + 0x6d2b79f5u) { if (s == 0) s = 1; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float unit() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
};

int clampLength(int n) { return std::clamp(n, 1, kMaxSteps); }
} // namespace

const char* resolutionName(int i)
{
    static const char* n[kNumResolutions] = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" };
    return n[std::clamp(i, 0, kNumResolutions - 1)];
}

double resolutionQuarters(int i)
{
    static const double q[kNumResolutions] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };
    return q[std::clamp(i, 0, kNumResolutions - 1)];
}

bool Pattern::isEmpty() const
{
    for (const auto& ch : cells)
        for (int i = 0; i < clampLength(length); ++i)
            if (strengthOf(ch[(size_t) i]) != 0) return false;
    return true;
}

bool Pattern::operator==(const Pattern& o) const
{
    return length == o.length && resolution == o.resolution && shuffle == o.shuffle && cells == o.cells;
}

std::string patternName(int index)
{
    index = std::clamp(index, 0, kPatterns - 1);
    return std::string(1, (char) ('A' + index / kPatternsPerBank)) + std::to_string(index % kPatternsPerBank + 1);
}

// "KS1" then one record per pattern: '|' length ',' resolution ',' shuffle { ',' channel cells '0'..'7' }.
// A channel with no hits is written as an empty field.
std::string encodeBank(const Bank& bank)
{
    std::string s = "KS1";
    for (const auto& p : bank)
    {
        s += '|';
        s += std::to_string(p.length) + "," + std::to_string(p.resolution) + "," + (p.shuffle ? "1" : "0");
        for (const auto& ch : p.cells)
        {
            s += ',';
            int last = kMaxSteps;
            while (last > 0 && ch[(size_t) last - 1] == 0) --last;
            for (int i = 0; i < last; ++i) s += (char) ('0' + (ch[(size_t) i] & 7));
        }
    }
    return s;
}

bool decodeBank(const std::string& s, Bank& out)
{
    if (s.compare(0, 3, "KS1") != 0) return false;
    Bank bank {};
    size_t pos = 3;
    auto field = [&s](size_t& p) {
        const size_t start = p;
        while (p < s.size() && s[p] != ',' && s[p] != '|') ++p;
        return s.substr(start, p - start);
    };
    auto number = [](const std::string& f) {
        int v = 0;
        for (char c : f) if (c >= '0' && c <= '9' && v < 10000) v = v * 10 + (c - '0');
        return v;
    };
    for (int i = 0; i < kPatterns && pos < s.size() && s[pos] == '|'; ++i)
    {
        auto& p = bank[(size_t) i];
        ++pos;
        p.length = clampLength(number(field(pos)));
        if (pos < s.size() && s[pos] == ',') ++pos;
        p.resolution = std::clamp(number(field(pos)), 0, kNumResolutions - 1);
        if (pos < s.size() && s[pos] == ',') ++pos;
        p.shuffle = number(field(pos)) != 0;
        for (int c = 0; c < kChannels && pos < s.size() && s[pos] == ','; ++c)
        {
            ++pos;
            const auto f = field(pos);
            for (size_t k = 0; k < f.size() && k < (size_t) kMaxSteps; ++k)
                if (f[k] >= '0' && f[k] <= '7') p.cells[(size_t) c][k] = (uint8_t) (f[k] - '0');
        }
    }
    out = bank;
    return true;
}

double shuffleDelay(long long k, double stepQuarters, bool shuffle, double amount)
{
    if (! shuffle || (k & 1) == 0) return 0.0;
    return std::clamp(amount, 0.0, 1.0) * stepQuarters * 0.5;
}

void clearPattern(Pattern& p)
{
    for (auto& c : p.cells) c.fill(0);
}

void clearChannel(Pattern& p, int channel)
{
    p.cells[(size_t) std::clamp(channel, 0, kChannels - 1)].fill(0);
}

void shiftChannel(Pattern& p, int channel, int by)
{
    auto& c = p.cells[(size_t) std::clamp(channel, 0, kChannels - 1)];
    const int n = clampLength(p.length);
    const int r = ((by % n) + n) % n;
    std::rotate(c.begin(), c.begin() + (n - r) % n, c.begin() + n);
}

void shiftPattern(Pattern& p, int by)
{
    for (int c = 0; c < kChannels; ++c) shiftChannel(p, c, by);
}

void randomizeChannel(Pattern& p, int channel, uint32_t seed)
{
    Rng r(seed + (uint32_t) channel * 977u);
    auto& c = p.cells[(size_t) std::clamp(channel, 0, kChannels - 1)];
    const float density = 0.12f + r.unit() * 0.38f;
    for (int i = 0; i < clampLength(p.length); ++i)
    {
        const float weight = i % 4 == 0 ? 1.6f : (i % 2 == 0 ? 1.0f : 0.6f);
        uint8_t cell = 0;
        if (r.unit() < density * weight)
        {
            cell = (uint8_t) (i % 4 == 0 ? kHard : 1 + (int) (r.next() % 3u));
            if (r.unit() < 0.06f) cell |= kFlam;
        }
        c[(size_t) i] = cell;
    }
}

void randomizePattern(Pattern& p, uint32_t seed)
{
    for (int c = 0; c < kChannels; ++c) randomizeChannel(p, c, seed);
}

void alterPattern(Pattern& p, uint32_t seed)
{
    Rng r(seed);
    const int n = clampLength(p.length);
    for (auto& c : p.cells)
        for (int i = n - 1; i > 0; --i)
            std::swap(c[(size_t) i], c[(size_t) (r.next() % (uint32_t) (i + 1))]);
}

void doublePattern(Pattern& p)
{
    const int n = clampLength(p.length);
    if (n * 2 > kMaxSteps) return;
    for (auto& c : p.cells)
        std::copy(c.begin(), c.begin() + n, c.begin() + n);
    p.length = n * 2;
}

std::vector<uint8_t> exportMidiFile(const Pattern& p, const ExportSettings& s)
{
    constexpr int kPPQ = 480;
    const double bpm = s.bpm > 1.0 ? s.bpm : 120.0;
    const double step = resolutionQuarters(p.resolution);
    const long end = std::lround(clampLength(p.length) * step * kPPQ);

    struct Ev { long tick; int order, note, vel; };
    std::vector<Ev> events;
    for (int c = 0; c < kChannels; ++c)
    {
        if (! s.audible[(size_t) c]) continue;
        std::vector<std::pair<long, int>> hits;
        for (int i = 0; i < clampLength(p.length); ++i)
        {
            const uint8_t cell = p.cells[(size_t) c][(size_t) i];
            if (strengthOf(cell) == 0) continue;
            const double q = i * step + shuffleDelay(i, step, p.shuffle, s.shuffleAmount);
            const int vel = velocityFor(strengthOf(cell));
            hits.push_back({ std::lround(q * kPPQ), vel });
            if (flamOf(cell)) hits.push_back({ std::lround((q + s.flamMs * 0.001 * bpm / 60.0) * kPPQ), vel });
        }
        std::sort(hits.begin(), hits.end());
        for (size_t i = 0; i < hits.size(); ++i)
        {
            const long on = hits[i].first;
            long off = on + std::max(1L, std::lround(step * 0.5 * kPPQ));
            if (i + 1 < hits.size()) off = std::max(on + 1, std::min(off, hits[i + 1].first));
            events.push_back({ on, 1, s.note[(size_t) c], hits[i].second });
            events.push_back({ off, 0, s.note[(size_t) c], 0 });
        }
    }
    std::stable_sort(events.begin(), events.end(), [](const Ev& a, const Ev& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });

    std::vector<uint8_t> trk;
    auto var = [&trk](uint32_t v) {
        uint8_t b[5]; int n = 0;
        do { b[n++] = (uint8_t) (v & 0x7f); v >>= 7; } while (v != 0);
        while (n > 0) { --n; trk.push_back((uint8_t) (b[n] | (n > 0 ? 0x80 : 0))); }
    };
    const uint32_t us = (uint32_t) std::lround(60000000.0 / bpm);
    var(0);
    for (uint32_t b : { 0xffu, 0x51u, 0x03u, us >> 16, us >> 8, us }) trk.push_back((uint8_t) b);
    long prev = 0;
    const int ch = std::clamp(s.midiChannel, 1, 16) - 1;
    for (const auto& e : events)
    {
        var((uint32_t) (e.tick - prev));
        prev = e.tick;
        trk.push_back((uint8_t) ((e.order == 1 ? 0x90 : 0x80) | ch));
        trk.push_back((uint8_t) std::clamp(e.note, 0, 127));
        trk.push_back((uint8_t) e.vel);
    }
    var((uint32_t) (std::max(prev, end) - prev));
    trk.push_back(0xff); trk.push_back(0x2f); trk.push_back(0x00);

    std::vector<uint8_t> f { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t) (kPPQ >> 8), (uint8_t) (kPPQ & 0xff), 'M', 'T', 'r', 'k' };
    const uint32_t len = (uint32_t) trk.size();
    for (int shift = 24; shift >= 0; shift -= 8) f.push_back((uint8_t) (len >> shift));
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}
} // namespace ks
