#pragma once
#include "Pattern.h"
#include <algorithm>
#include <bitset>
#include <cmath>
#include <vector>

namespace stackroll
{
struct MidiEv
{
    int sampleOffset = 0;
    bool on = false;
    int channel = 1;  // 1..16
    int note = 60;
    int velocity = 100;
};

// Stateless-ish scheduler: given the ppq range of an audio block it emits note on/offs for the
// looping pattern. Tracks held notes so stops, jumps, mutes and hidden tracks never leave stuck notes.
class SeqEngine
{
public:
    SeqEngine() { scratch.reserve (2048); }
    void reset() { held.reset(); haveExpected = false; }

    // audibleMask: bit t set = track t plays.
    void process (const Pattern& p, double ppqStart, int numSamples, double samplesPerPpq,
                  bool playing, unsigned audibleMask, std::vector<MidiEv>& out)
    {
        out.clear();
        if (! playing)
        {
            flushAll (out);
            haveExpected = false;
            return;
        }

        const double a = ppqStart;
        const double blockPpq = numSamples / samplesPerPpq;
        const double b = a + blockPpq;

        if (haveExpected && std::abs (a - expectedPpq) > 0.02)
            flushAll (out);                       // transport jumped
        expectedPpq = b;
        haveExpected = true;

        for (int t = 0; t < kMaxTracks; ++t)      // muted/hidden tracks release what they hold
            if (! (audibleMask & (1u << t)))
                for (int n = 0; n < 128; ++n)
                    if (held.test ((size_t) (t * 128 + n))) { out.push_back ({ 0, false, t + 1, n, 0 }); held.reset ((size_t) (t * 128 + n)); }

        const double loopLen = p.bars * 4.0;
        if (loopLen <= 0.0) return;
        const long k0 = (long) std::floor (a / loopLen);
        const long k1 = (long) std::floor (b / loopLen);
        const int loopTicks = p.lengthTicks();

        std::vector<MidiEv>& ev = scratch;
        ev.clear();
        for (long k = k0; k <= k1; ++k)
        {
            const double base = (double) k * loopLen;
            for (const auto& n : p.notes)
            {
                const double s = base + (double) n.start / kTicksPerQuarter;
                const double e = base + (double) std::min (n.start + n.len, loopTicks) / kTicksPerQuarter;
                if (e >= a && e < b)
                    ev.push_back ({ offsetOf (e, a, samplesPerPpq, numSamples), false, n.track + 1, n.pitch, 0 });
                if (s >= a && s < b && (audibleMask & (1u << n.track)))
                    ev.push_back ({ offsetOf (s, a, samplesPerPpq, numSamples), true, n.track + 1, n.pitch, 100 });
            }
        }
        // Offs sort before ons at the same offset; held-state is applied in that order so that an
        // off is only sent for a note that is actually sounding.
        for (size_t i = 1; i < ev.size(); ++i)     // stable insertion sort: no heap buffer on the audio thread
        {
            const MidiEv x = ev[i]; size_t j = i;
            while (j > 0 && (ev[j - 1].sampleOffset != x.sampleOffset ? ev[j - 1].sampleOffset > x.sampleOffset : (! x.on && ev[j - 1].on)))
            { ev[j] = ev[j - 1]; --j; }
            ev[j] = x;
        }
        for (const auto& m : ev)
        {
            const size_t idx = (size_t) ((m.channel - 1) * 128 + m.note);
            if (m.on) { held.set (idx); out.push_back (m); }
            else if (held.test (idx)) { held.reset (idx); out.push_back (m); }
        }
    }

    void flushAll (std::vector<MidiEv>& out)
    {
        for (int t = 0; t < kMaxTracks; ++t)
            for (int n = 0; n < 128; ++n)
                if (held.test ((size_t) (t * 128 + n))) out.push_back ({ 0, false, t + 1, n, 0 });
        held.reset();
    }

private:
    static int offsetOf (double ppq, double a, double spp, int numSamples)
    {
        return std::clamp ((int) ((ppq - a) * spp), 0, std::max (0, numSamples - 1));
    }
    std::bitset<kMaxTracks * 128> held;
    std::vector<MidiEv> scratch;
    double expectedPpq = 0.0;
    bool haveExpected = false;
};
} // namespace stackroll
