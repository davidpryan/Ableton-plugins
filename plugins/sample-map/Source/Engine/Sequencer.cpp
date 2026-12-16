#include "Sequencer.h"
#include "Dsp.h"
#include <algorithm>
#include <cmath>

namespace sm
{
void Pattern::clear()
{
    for (auto& lane : vel) for (auto& v : lane) v.store(0);
}
void Pattern::copyFrom(const Pattern& o)
{
    for (int l = 0; l < kNumPads; ++l) for (int s = 0; s < kMaxSteps; ++s) vel[l][s].store(o.vel[l][s].load());
    length.store(o.length.load());
}
void Pattern::setLane(int lane, const std::string& s)
{
    if (lane < 0 || lane >= kNumPads) return;
    for (int i = 0; i < kMaxSteps; ++i)
    {
        uint8_t v = 0;
        if (i < (int) s.size())
            switch (s[(size_t) i])
            {
                case 'X': v = 127; break;
                case 'x': v = 100; break;
                case 'o': v = 70; break;
                case '-': v = 40; break;
                default: v = 0;
            }
        vel[lane][i].store(v);
    }
}
std::string Pattern::laneString(int lane) const
{
    std::string s;
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const int v = vel[lane][i].load();
        s += v == 0 ? '.' : v >= 120 ? 'X' : v >= 90 ? 'x' : v >= 55 ? 'o' : '-';
    }
    return s;
}
bool Pattern::isEmpty() const
{
    for (auto& lane : vel) for (auto& v : lane) if (v.load()) return false;
    return true;
}

double stepBeats(StepRate r)
{
    switch (r)
    {
        case StepRate::Eighth: return 0.5;
        case StepRate::ThirtySecond: return 0.125;
        case StepRate::SixteenthTriplet: return 1.0 / 6.0;
        default: return 0.25;
    }
}

void Sequencer::process(double ppqStart, double bpm, int numSamples, const Pattern& pattern, StepRate rate,
                        float swing, std::vector<Trigger>& out, const bool* laneMute)
{
    out.clear();
    if (bpm <= 0 || numSamples <= 0 || ! std::isfinite(ppqStart)) return;
    const double beatsPerSample = bpm / 60.0 / sr;
    const double ppqEnd = ppqStart + numSamples * beatsPerSample;
    const double step = stepBeats(rate);
    const int len = std::clamp(pattern.length.load(), 1, kMaxSteps);
    const double sw = clampd(swing, 0.0, 1.0) * 0.5 * step;

    // Steps whose (swung) time falls inside [ppqStart, ppqEnd). Look one step back for swung steps.
    const long long first = (long long) std::floor(ppqStart / step) - 1;
    const long long last = (long long) std::floor(ppqEnd / step);
    for (long long k = first; k <= last; ++k)
    {
        if (k < 0) continue;
        double t = k * step + ((k & 1) ? sw : 0.0);
        if (t < ppqStart || t >= ppqEnd) continue;
        // After a jump backwards (loop), don't replay a step that was just played.
        if (lastEnd >= 0 && t < lastEnd && ppqStart >= lastEnd - 1e-9) continue;
        const int s = (int) (k % len);
        curStep.store(s);
        const int off = std::clamp((int) std::floor((t - ppqStart) / beatsPerSample), 0, numSamples - 1);
        for (int lane = 0; lane < kNumPads; ++lane)
        {
            if (laneMute && laneMute[lane]) continue;
            const uint8_t v = pattern.vel[lane][s].load();
            if (v) out.push_back({ off, lane, v, s });
        }
    }
    lastEnd = ppqEnd;
    std::stable_sort(out.begin(), out.end(), [] (const Trigger& a, const Trigger& b) { return a.offset < b.offset; });
}

void Sequencer::processInternal(double bpm, int numSamples, const Pattern& pattern, StepRate rate, float swing,
                                std::vector<Trigger>& out, const bool* laneMute)
{
    process(internalPpq, bpm, numSamples, pattern, rate, swing, out, laneMute);
    internalPpq += numSamples * bpm / 60.0 / sr;
}

namespace
{
void writeVarLen(std::vector<uint8_t>& d, uint32_t v)
{
    uint8_t buf[5]; int n = 0;
    buf[n++] = (uint8_t) (v & 0x7f);
    while ((v >>= 7)) buf[n++] = (uint8_t) ((v & 0x7f) | 0x80);
    while (n) d.push_back(buf[--n]);
}
} // namespace

std::vector<uint8_t> patternToMidiFile(const Pattern& p, StepRate rate, float swing, int repeats)
{
    const int ppq = 960;
    const int len = std::clamp(p.length.load(), 1, kMaxSteps);
    const double step = stepBeats(rate) * ppq;
    struct Ev { uint32_t tick; uint8_t status, note, vel; };
    std::vector<Ev> evs;
    for (int r = 0; r < std::max(1, repeats); ++r)
        for (int s = 0; s < len; ++s)
        {
            const long long k = (long long) r * len + s;
            const uint32_t t = (uint32_t) std::lround(k * step + ((k & 1) ? clampd(swing, 0, 1) * 0.5 * step : 0.0));
            for (int lane = 0; lane < kNumPads; ++lane)
            {
                const uint8_t v = p.vel[lane][s].load();
                if (! v) continue;
                evs.push_back({ t, 0x99, (uint8_t) (36 + lane), v });
                evs.push_back({ t + (uint32_t) (step * 0.5), 0x89, (uint8_t) (36 + lane), 0 });
            }
        }
    std::stable_sort(evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.tick < b.tick || (a.tick == b.tick && a.status < b.status); });
    std::vector<uint8_t> trk;
    // Track name
    const char* name = "Sample Map";
    trk.insert(trk.end(), { 0x00, 0xFF, 0x03, (uint8_t) 10 });
    trk.insert(trk.end(), name, name + 10);
    uint32_t prev = 0;
    for (auto& e : evs)
    {
        writeVarLen(trk, e.tick - prev); prev = e.tick;
        trk.push_back(e.status); trk.push_back(e.note); trk.push_back(e.vel);
    }
    const uint32_t endTick = (uint32_t) std::lround(std::max(1, repeats) * len * step);
    writeVarLen(trk, endTick > prev ? endTick - prev : 0);
    trk.insert(trk.end(), { 0xFF, 0x2F, 0x00 });

    std::vector<uint8_t> d = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t) (ppq >> 8), (uint8_t) (ppq & 0xff),
                               'M', 'T', 'r', 'k' };
    const uint32_t L = (uint32_t) trk.size();
    d.push_back((uint8_t) (L >> 24)); d.push_back((uint8_t) (L >> 16)); d.push_back((uint8_t) (L >> 8)); d.push_back((uint8_t) L);
    d.insert(d.end(), trk.begin(), trk.end());
    return d;
}

const char* patternStyleName(PatternStyle s)
{
    static const char* n[] = { "Trap", "House", "2-step", "Boom bap", "Breaks", "Sparse", "Random" };
    const int i = (int) s;
    return i >= 0 && i < (int) PatternStyle::Count ? n[i] : "Random";
}

void generatePattern(Pattern& p, PatternStyle style, const Category* cats, uint32_t seed, const bool* locked, int onlyLane)
{
    Rng rng(0xBEEF00ull + seed * 0x9E3779B97F4A7C15ull);
    rng.next();
    const int len = 16;
    if (onlyLane < 0) p.length.store(len);
    const int L = std::clamp(p.length.load(), 1, kMaxSteps);
    // Probability per 16th step (16 values) for each role and style.
    auto probs = [&] (Category c, double out[16])
    {
        for (int i = 0; i < 16; ++i) out[i] = 0;
        auto set = [&] (std::initializer_list<int> steps, double v) { for (int s : steps) out[s] = v; };
        switch (style)
        {
            case PatternStyle::Trap:
                if (c == Category::Kick || c == Category::Bass808) { set({ 0 }, 1); set({ 6, 10, 11 }, 0.55); set({ 3, 14 }, 0.25); }
                else if (c == Category::Snare || c == Category::Clap) { set({ 8 }, 1); set({ 15 }, 0.15); }
                else if (c == Category::ClosedHat) { for (int i = 0; i < 16; ++i) out[i] = (i % 2 == 0) ? 0.95 : 0.45; }
                else if (c == Category::OpenHat) { set({ 7, 15 }, 0.3); }
                else { set({ 5, 13 }, 0.3); }
                break;
            case PatternStyle::House:
                if (c == Category::Kick || c == Category::Bass808) set({ 0, 4, 8, 12 }, 1);
                else if (c == Category::Snare || c == Category::Clap) set({ 4, 12 }, 0.95);
                else if (c == Category::ClosedHat) { for (int i = 0; i < 16; ++i) out[i] = (i % 4 == 2) ? 0.0 : 0.6; }
                else if (c == Category::OpenHat) set({ 2, 6, 10, 14 }, 0.95);
                else set({ 3, 7, 11, 15 }, 0.25);
                break;
            case PatternStyle::TwoStep:
                if (c == Category::Kick || c == Category::Bass808) { set({ 0 }, 1); set({ 7, 10 }, 0.6); set({ 13 }, 0.3); }
                else if (c == Category::Snare || c == Category::Clap) { set({ 4, 12 }, 1); set({ 15 }, 0.25); }
                else if (c == Category::ClosedHat) { for (int i = 0; i < 16; ++i) out[i] = (i % 2 == 0) ? 0.7 : 0.35; }
                else if (c == Category::OpenHat) set({ 6, 14 }, 0.35);
                else { set({ 3, 9, 11 }, 0.3); }
                break;
            case PatternStyle::BoomBap:
                if (c == Category::Kick || c == Category::Bass808) { set({ 0, 10 }, 1); set({ 3, 7, 11 }, 0.35); }
                else if (c == Category::Snare || c == Category::Clap) { set({ 4, 12 }, 1); }
                else if (c == Category::ClosedHat) { for (int i = 0; i < 16; i += 2) out[i] = 0.9; }
                else if (c == Category::OpenHat) set({ 14 }, 0.3);
                else set({ 6, 15 }, 0.25);
                break;
            case PatternStyle::Breaks:
                if (c == Category::Kick || c == Category::Bass808) { set({ 0, 10 }, 1); set({ 2, 11 }, 0.5); }
                else if (c == Category::Snare || c == Category::Clap) { set({ 4, 12 }, 1); set({ 7, 9, 15 }, 0.35); }
                else if (c == Category::ClosedHat) { for (int i = 0; i < 16; ++i) out[i] = (i % 2 == 0) ? 0.85 : 0.3; }
                else if (c == Category::OpenHat || c == Category::Cymbal) set({ 0 }, 0.4);
                else set({ 5, 13 }, 0.3);
                break;
            case PatternStyle::Sparse:
                if (c == Category::Kick || c == Category::Bass808) { set({ 0 }, 1); set({ 11 }, 0.4); }
                else if (c == Category::Snare || c == Category::Clap) set({ 12 }, 0.9);
                else if (c == Category::ClosedHat) set({ 2, 6, 10, 14 }, 0.5);
                else set({ 7, 15 }, 0.2);
                break;
            default:
                for (int i = 0; i < 16; ++i) out[i] = (c == Category::ClosedHat ? 0.45 : 0.18) + (i % 4 == 0 ? 0.15 : 0.0);
                break;
        }
        if (c == Category::Cymbal && style != PatternStyle::Breaks) { for (int i = 0; i < 16; ++i) out[i] = 0; out[0] = 0.35; }
        if (c == Category::Other) for (int i = 0; i < 16; ++i) out[i] *= 0.5;
    };
    for (int lane = 0; lane < kNumPads; ++lane)
    {
        if (onlyLane >= 0 && lane != onlyLane) continue;
        if (locked && locked[lane]) continue;
        double pr[16];
        probs(cats ? cats[lane] : Category::Perc, pr);
        for (int s = 0; s < kMaxSteps; ++s)
        {
            uint8_t v = 0;
            if (s < L && rng.uniform() < pr[s % 16])
            {
                const bool strong = (s % 4) == 0;
                v = (uint8_t) std::clamp((int) (strong ? 110 + rng.below(18) : 70 + rng.below(45)), 1, 127);
            }
            p.vel[lane][s].store(v);
        }
    }
}
} // namespace sm
