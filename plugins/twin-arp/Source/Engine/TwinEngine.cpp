#include "TwinEngine.h"
#include <algorithm>
#include <cmath>

namespace twin {

namespace {
constexpr double kLateStart = 0.12;     // a key this far (in steps) after a step still plays on that step

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
int foldNote(int n) { while (n > 127) n -= 12; while (n < 0) n += 12; return n; }
int floorMod(int64_t a, int b) { return (int) (((a % b) + b) % b); }
int64_t floorDiv(int64_t a, int b) { return (a - floorMod(a, b)) / b; }
}

void Engine::reset() {
    for (auto& a : arps) a = Arp {};
    for (auto& c : count) c.fill(0);
    thru.fill(0);
    sustain = false;
    internalBeat = expectedBeat = 0.0;
    wasSynced = false;
}

uint32_t Engine::random() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

int Engine::soundingCount(int arp) const {
    int n = 0;
    for (auto& v : arps[(size_t) arp].voices) n += v.active ? 1 : 0;
    return n;
}

// The output is shared: both arpeggiators (and passed-through keys) may want the same note.
void Engine::sound(int source, int channel, int note, int velocity, int offset, EventList& out) {
    auto& c = count[(size_t) (channel - 1)][(size_t) note];
    if (c > 0) out.add(offset, false, note, 0, channel, source);      // retrigger
    out.add(offset, true, note, velocity, channel, source);
    if (c < 255) ++c;
}

void Engine::unsound(int source, int channel, int note, int offset, EventList& out) {
    auto& c = count[(size_t) (channel - 1)][(size_t) note];
    if (c == 0) return;
    if (--c == 0) out.add(offset, false, note, 0, channel, source);
}

void Engine::release(int arpIndex, Voice& v, int offset, EventList& out) {
    if (!v.active) return;
    v.active = false;
    unsound(arpIndex, v.channel, v.note, offset, out);
}

void Engine::releaseAll(int arpIndex, int offset, EventList& out) {
    for (auto& v : arps[(size_t) arpIndex].voices) release(arpIndex, v, offset, out);
}

void Engine::silence(int offset, EventList& out) {
    for (int a = 0; a < kArps; ++a) releaseAll(a, offset, out);
    for (int n = 0; n < 128; ++n)
        if (thru[(size_t) n] != 0) { unsound(kThru, thru[(size_t) n], n, offset, out); thru[(size_t) n] = 0; }
}

void Engine::prune(int arpIndex, int offset, EventList& out) {
    auto& a = arps[(size_t) arpIndex];
    int n = 0;
    for (int i = 0; i < a.nKeys; ++i) if (a.keys[(size_t) i].down) a.keys[(size_t) n++] = a.keys[(size_t) i];
    a.nKeys = n;
    if (n == 0) { releaseAll(arpIndex, offset, out); a.lastStep = -1; }
}

void Engine::dropLatched(int offset, EventList& out) { for (int a = 0; a < kArps; ++a) prune(a, offset, out); }

double Engine::stepTime(const Arp& a, const ArpSettings& s, int64_t k) {
    const double swing = (k & 1) != 0 ? (double) std::min(1.f, std::max(0.f, s.shuffle)) / 3.0 : 0.0;
    return a.anchor + ((double) k + swing) * a.stepBeats;
}

int64_t Engine::firstStepAtOrAfter(const Arp& a, const ArpSettings& s, double beat) {
    int64_t k = (int64_t) std::floor((beat - a.anchor) / a.stepBeats) - 1;
    while (stepTime(a, s, k) < beat - 1e-9) ++k;
    return k;
}

void Engine::startPhrase(Arp& a, const ArpSettings& s, const Clock& clock, double beat, int offset) {
    a.stepBeats = std::max(1.0 / 64.0, s.stepBeats);
    // Short steps lock to the song grid. Steps longer than a beat would leave a new chord waiting,
    // so they count from the beat the chord arrived on instead.
    if (!clock.hostSynced) a.anchor = beat;
    else if (a.stepBeats <= 1.0) a.anchor = 0.0;
    else a.anchor = beat - std::floor(beat) < kLateStart ? std::floor(beat) : beat;
    a.nextStep = a.firstStep = firstStepAtOrAfter(a, s, beat - kLateStart * std::min(1.0, a.stepBeats));
    a.counter = 0;
    a.earliest = offset + clock.chordWindow;
}

void Engine::handle(const Settings& set, const Clock& clock, const InEvent& ev, double beat, EventList& out) {
    const int offset = ev.offset;
    const int note = clampInt(ev.note, 0, 127);
    switch (ev.type) {
        case InEvent::NoteOn: {
            bool claimed = false;
            for (int index = 0; index < kArps; ++index) {
                const auto& s = set.arp[(size_t) index];
                if (!s.on || note < s.low || note > s.high) continue;
                claimed = true;
                auto& a = arps[(size_t) index];
                const bool latchedOnly = a.holding && a.nKeys > 0 &&
                    std::none_of(a.keys.begin(), a.keys.begin() + a.nKeys, [](const Key& k) { return k.down; });
                if (latchedOnly) { a.nKeys = 0; releaseAll(index, offset, out); }   // a new chord replaces the held one
                const bool wasIdle = a.nKeys == 0;
                int existing = -1;
                for (int i = 0; i < a.nKeys; ++i) if (a.keys[(size_t) i].note == note) existing = i;
                if (existing < 0 && a.nKeys == kMaxKeys) existing = 0;
                if (existing >= 0) {
                    for (int j = existing; j < a.nKeys - 1; ++j) a.keys[(size_t) j] = a.keys[(size_t) j + 1];
                    --a.nKeys;
                }
                a.keys[(size_t) a.nKeys++] = { (uint8_t) note, (uint8_t) clampInt(ev.velocity, 1, 127), true };
                if (wasIdle) startPhrase(a, s, clock, beat, offset);
            }
            if (!claimed) {
                const int channel = clampInt(ev.channel, 1, 16);
                if (thru[(size_t) note] != 0) unsound(kThru, thru[(size_t) note], note, offset, out);
                thru[(size_t) note] = (uint8_t) channel;
                sound(kThru, channel, note, clampInt(ev.velocity, 1, 127), offset, out);
            }
            break;
        }
        case InEvent::NoteOff:
            if (thru[(size_t) note] != 0) { unsound(kThru, thru[(size_t) note], note, offset, out); thru[(size_t) note] = 0; }
            for (int index = 0; index < kArps; ++index) {
                auto& a = arps[(size_t) index];
                for (int i = 0; i < a.nKeys; ++i)
                    if (a.keys[(size_t) i].note == note) a.keys[(size_t) i].down = false;
                if (!a.holding) prune(index, offset, out);
            }
            break;
        case InEvent::Sustain:
            sustain = ev.note != 0;
            for (int index = 0; index < kArps; ++index) {
                auto& a = arps[(size_t) index];
                a.holding = set.arp[(size_t) index].hold || sustain;
                if (!a.holding) prune(index, offset, out);
            }
            break;
        case InEvent::AllOff:
            sustain = false;
            for (int index = 0; index < kArps; ++index) {
                arps[(size_t) index].nKeys = 0;
                arps[(size_t) index].lastStep = -1;
                arps[(size_t) index].holding = set.arp[(size_t) index].hold;
            }
            silence(offset, out);
            break;
    }
}

int Engine::sequence(int arpIndex, const ArpSettings& s, Note* dest, int capacity) const {
    const auto& a = arps[(size_t) arpIndex];
    if (a.nKeys == 0 || capacity <= 0) return 0;
    std::array<Key, kMaxKeys> order = a.keys;
    auto keyPitch = [](const Key& x, const Key& y) { return x.note < y.note; };
    if (s.direction != Direction::Played) std::sort(order.begin(), order.begin() + a.nKeys, keyPitch);

    std::array<Note, kMaxKeys * kMaxOctaves> base {};
    int nb = 0;
    for (int o = 0; o < clampInt(s.octaves, 1, kMaxOctaves); ++o)
        for (int i = 0; i < a.nKeys; ++i) {
            const Note x { (uint8_t) foldNote(order[(size_t) i].note + 12 * o), order[(size_t) i].velocity };
            bool dup = false;
            for (int j = 0; j < nb; ++j) dup = dup || base[(size_t) j].note == x.note;
            if (!dup) base[(size_t) nb++] = x;
        }
    if (s.direction != Direction::Played)
        std::sort(base.begin(), base.begin() + nb, [](const Note& x, const Note& y) { return x.note < y.note; });

    int n = 0;
    auto push = [&](const Note& x) { if (n < capacity) dest[n++] = x; };
    if (s.direction == Direction::Down) for (int i = nb - 1; i >= 0; --i) push(base[(size_t) i]);
    else for (int i = 0; i < nb; ++i) push(base[(size_t) i]);
    if (s.direction == Direction::UpDown) for (int i = nb - 2; i >= 1; --i) push(base[(size_t) i]);
    return n;
}

void Engine::fireStep(int arpIndex, const ArpSettings& s, int offset, EventList& out) {
    auto& a = arps[(size_t) arpIndex];
    const int64_t k = a.nextStep++;
    const int channel = clampInt(s.channel, 1, 16);
    const int len = clampInt(s.steps, 1, kSteps);
    const bool gridLocked = s.patternOn || s.stepsOn;
    const int64_t position = (gridLocked ? k : (int64_t) a.counter) + s.shift;
    const double now = stepTime(a, s, k);
    const double stepLength = stepTime(a, s, k + 1) - now;
    const float gate = std::min(4.f, std::max(0.05f, s.gate));
    ++a.counter;

    auto start = [&](int note, int velocity, int row, double length, bool tied) {
        note = foldNote(note + s.transpose);
        Voice* v = nullptr;
        for (auto& x : a.voices) if (x.active && x.note == note && x.channel == channel) release(arpIndex, x, offset, out);
        for (auto& x : a.voices) if (!x.active) { v = &x; break; }
        if (v == nullptr) {             // all busy: take the one that ends soonest
            v = &a.voices[0];
            for (auto& x : a.voices) if (x.offAt < v->offAt) v = &x;
            release(arpIndex, *v, offset, out);
        }
        *v = { true, tied, (uint8_t) note, (uint8_t) channel, row, now + length };
        sound(arpIndex, channel, note, clampInt(velocity, 1, 127), offset, out);
    };

    if (!s.patternOn) {
        // Arpeggio mode. Repeat plays each entry twice; a fixed step count restarts the run every `len` steps.
        const int64_t inCycle = s.stepsOn ? floorMod(position, len) : position;
        const int64_t noteIndex = s.repeat ? floorDiv(inCycle, 2) : inCycle;
        std::array<Note, kMaxKeys * kMaxOctaves * 2> seq {};
        const int n = sequence(arpIndex, s, seq.data(), (int) seq.size());
        if (n == 0) return;
        const int cycle = s.stepsOn ? len : std::min(kSteps, n * (s.repeat ? 2 : 1));
        a.lastStep = floorMod(position, cycle);
        for (auto& v : a.voices) v.tied = false;
        const int laneVelocity = s.velocity[(size_t) a.lastStep];
        if (s.velocityOn && laneVelocity == 0) return;      // a silent step
        int index = floorMod(noteIndex, n);
        if (s.direction == Direction::Random && !(s.repeat && (inCycle & 1) != 0)) index = (int) (random() % (uint32_t) n);
        else if (s.direction == Direction::Random) {
            // second half of a repeated random step: play the same note again
            for (int i = 0; i < n; ++i)
                for (auto& v : a.voices) if (v.row == -2 && v.note == foldNote(seq[(size_t) i].note + s.transpose)) index = i;
        }
        for (auto& v : a.voices) v.row = -1;
        const Note x = seq[(size_t) index];
        start(x.note, s.velocityOn ? laneVelocity : x.velocity, -2, stepLength * gate, false);
        return;
    }

    // Pattern mode: rows 1..4 are the four lowest held notes. Direction moves through the steps,
    // and each pass through the pattern climbs one octave of the range.
    int step = floorMod(position, len);
    switch (s.direction) {
        case Direction::Down: step = len - 1 - step; break;
        case Direction::UpDown:
            if (len > 2) { const int p = floorMod(position, 2 * len - 2); step = p < len ? p : 2 * len - 2 - p; }
            break;
        case Direction::Random: step = (int) (random() % (uint32_t) len); break;
        case Direction::Up: case Direction::Played: break;
    }
    a.lastStep = step;
    const int64_t pass = floorDiv(k + s.shift, len) - floorDiv(a.firstStep + s.shift, len);
    const int octave = floorMod(pass, clampInt(s.octaves, 1, kMaxOctaves));

    std::array<Key, kMaxKeys> order = a.keys;
    if (s.direction != Direction::Played)
        std::sort(order.begin(), order.begin() + a.nKeys, [](const Key& x, const Key& y) { return x.note < y.note; });

    const int laneVelocity = s.velocity[(size_t) step];
    for (int row = 0; row < kRows; ++row) {
        const int cell = cellLength(s.pattern[(size_t) step], row);
        Voice* held = nullptr;                              // a full-length note from the last step, same row
        for (auto& v : a.voices) if (v.active && v.tied && v.row == row) held = &v;
        const bool silent = cell == 0 || row >= a.nKeys || (s.velocityOn && laneVelocity == 0);
        if (silent) { if (held != nullptr) release(arpIndex, *held, offset, out); continue; }

        const Key key = order[(size_t) row];
        const int note = key.note + 12 * octave;
        const double length = stepLength * gate * (cell / 3.0);
        const bool tied = cell == 3 && gate >= 0.999f;
        if (held != nullptr) {
            if (held->note == foldNote(note + s.transpose) && held->channel == channel) {
                held->offAt = now + length;
                held->tied = tied;
                continue;
            }
            release(arpIndex, *held, offset, out);
        }
        start(note, s.velocityOn ? laneVelocity : key.velocity, row, length, tied);
    }
}

void Engine::process(const Settings& set, const Clock& clock, int numSamples, const InEvent* in, int numIn, EventList& out) {
    const double inc = clock.beatsPerSample;

    for (int i = 0; i < kArps; ++i) {
        auto& a = arps[(size_t) i];
        const auto& s = set.arp[(size_t) i];
        if (a.on && !s.on) { a.nKeys = 0; a.lastStep = -1; releaseAll(i, 0, out); }
        a.on = s.on;
        const bool wasHolding = a.holding;
        a.holding = s.hold || sustain;
        if (wasHolding && !a.holding) prune(i, 0, out);
    }

    // Keep our clock and the host's in agreement.
    const double blockBeat = clock.hostSynced ? clock.hostBeat : internalBeat;
    if (clock.hostSynced && (!wasSynced || std::abs(clock.hostBeat - expectedBeat) > 0.02)) {
        for (int i = 0; i < kArps; ++i) {                    // transport started or jumped
            auto& a = arps[(size_t) i];
            releaseAll(i, 0, out);
            a.anchor = a.stepBeats > 1.0 ? blockBeat : 0.0;
            a.nextStep = a.firstStep = firstStepAtOrAfter(a, set.arp[(size_t) i], blockBeat - 0.005);
            a.counter = 0;
        }
    } else if (!clock.hostSynced && wasSynced) {
        for (int i = 0; i < kArps; ++i) {
            auto& a = arps[(size_t) i];
            releaseAll(i, 0, out);
            a.anchor = blockBeat; a.nextStep = a.firstStep = 0; a.counter = 0; a.earliest = 0.0;
        }
    }
    wasSynced = clock.hostSynced;

    // A rate change keeps the arpeggio running on the new grid.
    for (int i = 0; i < kArps; ++i) {
        auto& a = arps[(size_t) i];
        const double stepBeats = std::max(1.0 / 64.0, set.arp[(size_t) i].stepBeats);
        if (std::abs(stepBeats - a.stepBeats) > 1e-12) {
            a.stepBeats = stepBeats;
            a.anchor = !clock.hostSynced || stepBeats > 1.0 ? blockBeat : 0.0;
            a.nextStep = a.firstStep = firstStepAtOrAfter(a, set.arp[(size_t) i], blockBeat);
        }
    }

    int cursor = 0, inIndex = 0;
    auto sampleFor = [&](double beat) {
        const double x = std::ceil((beat - blockBeat) / inc - 1e-3);
        return x <= (double) cursor ? cursor : (x >= (double) numSamples ? numSamples : (int) x);
    };

    // Bounded: every pass consumes an input event, ends a note or advances a step.
    for (int guard = 0; guard < 8192 && inc > 0.0; ++guard) {
        int offAt = numSamples, offArp = -1;
        Voice* offVoice = nullptr;
        int stepAt = numSamples, stepArp = -1;
        for (int i = 0; i < kArps; ++i) {
            auto& a = arps[(size_t) i];
            for (auto& v : a.voices)
                if (v.active) {
                    // A tied note waits for the step that may extend it, so it ends just after it.
                    const int at = sampleFor(v.offAt + (v.tied ? 2.0 * inc : 0.0));
                    if (at < offAt) { offAt = at; offArp = i; offVoice = &v; }
                }
            if (a.nKeys > 0) {
                int at = sampleFor(stepTime(a, set.arp[(size_t) i], a.nextStep));
                at = std::max(at, (int) std::min((double) numSamples, std::ceil(std::max(0.0, a.earliest))));
                if (at < stepAt) { stepAt = at; stepArp = i; }
            }
        }
        const int inAt = inIndex < numIn ? std::max(cursor, std::min(in[inIndex].offset, numSamples - 1)) : numSamples;

        if (offVoice != nullptr && offAt <= inAt && offAt <= stepAt) {
            cursor = offAt;
            release(offArp, *offVoice, offAt, out);
        } else if (inIndex < numIn && inAt <= stepAt) {
            InEvent ev = in[inIndex++];
            ev.offset = cursor = inAt;
            handle(set, clock, ev, blockBeat + inAt * inc, out);
        } else if (stepArp >= 0) {
            cursor = stepAt;
            fireStep(stepArp, set.arp[(size_t) stepArp], stepAt, out);
        } else {
            break;
        }
    }

    internalBeat = blockBeat + numSamples * inc;
    expectedBeat = internalBeat;
    for (auto& a : arps) a.earliest = std::max(0.0, a.earliest - numSamples);
}

} // namespace twin
