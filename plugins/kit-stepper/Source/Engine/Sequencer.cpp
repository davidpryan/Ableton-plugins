#include "Sequencer.h"
#include <algorithm>
#include <cmath>

namespace ks
{
void Sequencer::stop()
{
    running = false;
    count = 0;
    step = -1;
}

void Sequencer::seek(const Bank& bank, const SeqSettings& s, double start)
{
    active = std::clamp(s.pattern, 0, kPatterns - 1);
    const auto& p = bank[(size_t) active];
    const double len = resolutionQuarters(p.resolution);
    long long k = (long long) std::floor(start / len) - 1;
    while (k * len + shuffleDelay(k, len, p.shuffle, s.shuffle) < start - 1.0e-6) ++k;
    nextStep = k;
}

void Sequencer::push(long long time, int channel, int velocity, int gate)
{
    if (count < kMaxPending)
        pending[count++] = { time, channel, velocity, gate };
}

int Sequencer::process(const Bank& bank, const SeqSettings& s, double start, double bpm, int numSamples, Hit* out)
{
    const double quartersPerSample = std::max(1.0, bpm) / 60.0 / sr;
    const double end = start + numSamples * quartersPerSample;

    // Starting, looping or relocating: line up with the new position.
    if (! running || std::abs(start - expected) > 0.02)
    {
        count = 0;
        seek(bank, s, start);
        running = true;
    }
    expected = end;

    const int requested = std::clamp(s.pattern, 0, kPatterns - 1);
    const double bar = s.barQuarters > 0.0 ? s.barQuarters : 4.0;

    for (int guard = 0; guard < 4096; ++guard)
    {
        const Pattern* p = &bank[(size_t) active];
        double len = resolutionQuarters(p->resolution);
        double grid = nextStep * len;

        // A pattern change waits for the first step of a new bar.
        if (requested != active
            && static_cast<long long>(std::floor(grid / bar + 1.0e-9)) != static_cast<long long>(std::floor((grid - len) / bar + 1.0e-9)))
        {
            const double barStart = std::floor(grid / bar + 1.0e-9) * bar;
            if (barStart >= end) break;
            active = requested;
            p = &bank[(size_t) active];
            len = resolutionQuarters(p->resolution);
            nextStep = (long long) std::ceil(barStart / len - 1.0e-9);
            grid = nextStep * len;
        }

        const double at = grid + shuffleDelay(nextStep, len, p->shuffle, s.shuffle);
        if (at >= end) break;

        const int length = std::clamp(p->length, 1, kMaxSteps);
        const int index = (int) (((nextStep % length) + length) % length);
        const long long time = now + std::max(0LL, (long long) std::llround((at - start) / quartersPerSample));
        const int gate = std::max(1, (int) (len / quartersPerSample));
        for (int c = 0; c < kChannels; ++c)
        {
            const uint8_t cell = p->cells[(size_t) c][(size_t) index];
            if (strengthOf(cell) == 0) continue;
            const int vel = velocityFor(strengthOf(cell));
            push(time, c, vel, gate);
            if (flamOf(cell))
                push(time + (long long) (s.flamMs * 0.001 * sr), c, vel, gate);
        }
        step = index;
        ++nextStep;
    }

    // Hand out everything due in this block, in time order.
    int n = 0, keep = 0;
    for (int i = 0; i < count; ++i)
    {
        const auto e = pending[i];
        if (e.time < now + numSamples && n < kMaxHits)
            out[n++] = { (int) std::max(0LL, e.time - now), e.channel, e.velocity, e.gate };
        else
            pending[keep++] = e;
    }
    count = keep;
    // insertion sort: the list is nearly ordered already and this never allocates
    for (int i = 1; i < n; ++i)
    {
        const Hit h = out[i];
        int j = i - 1;
        while (j >= 0 && out[j].offset > h.offset) { out[j + 1] = out[j]; --j; }
        out[j + 1] = h;
    }
    now += numSamples;
    return n;
}
} // namespace ks
