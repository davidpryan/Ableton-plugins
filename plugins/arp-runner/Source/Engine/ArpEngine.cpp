#include "ArpEngine.h"
#include <algorithm>
#include <cmath>

namespace arp {

namespace {
constexpr double kLateStart = 0.12;    // a key this soon after a step still plays on that step

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
int foldNote(int n) { while (n > 127) n -= 12; while (n < 0) n += 12; return n; }
}

void Engine::reset() {
    nKeys = 0; sustain = false; holding = false;
    internalPos = expectedPos = 0.0; wasSynced = false; nextStep = 0; earliest = 0.0;
    current = -1; offAt = 0.0; tied = false;
    startPhrase();
    lastPatternStep = -1;
}

void Engine::startPhrase() { counter = 0; singlePlayed = false; lastSeqIndex = -1; }

uint32_t Engine::random() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

bool Engine::keyDown(int note) const {
    for (int i = 0; i < nKeys; ++i) if (keys[(size_t) i].note == note && keys[(size_t) i].down) return true;
    return false;
}

void Engine::silence(int offset, EventList& out) {
    if (current >= 0) out.add(offset, false, current, 0);
    current = -1;
}

void Engine::removeKey(int index) {
    for (int j = index; j < nKeys - 1; ++j) keys[(size_t) j] = keys[(size_t) j + 1];
    --nKeys;
}

void Engine::pruneReleased(int offset, EventList& out) {
    for (int i = nKeys - 1; i >= 0; --i) if (!keys[(size_t) i].down) removeKey(i);
    if (nKeys == 0) { silence(offset, out); lastPatternStep = -1; lastSeqIndex = -1; }
}

void Engine::dropLatched(const Settings&, int offset, EventList& out) { pruneReleased(offset, out); }

double Engine::stepTime(const Settings& s, int64_t k) const {
    return (double) k + ((k & 1) != 0 ? (double) std::min(1.f, std::max(0.f, s.shuffle)) / 3.0 : 0.0);
}

int64_t Engine::firstStepAtOrAfter(const Settings& s, double position) const {
    int64_t k = (int64_t) std::floor(position) - 1;
    while (stepTime(s, k) < position) ++k;
    return k;
}

void Engine::handle(const Settings& s, const Clock& clock, const InEvent& ev, double position, EventList& out) {
    const int offset = ev.offset;
    switch (ev.type) {
        case InEvent::NoteOn: {
            const bool latchedOnly = holding && nKeys > 0 &&
                std::none_of(keys.begin(), keys.begin() + nKeys, [](const Key& k) { return k.down; });
            const bool wasIdle = nKeys == 0;
            if (latchedOnly) { nKeys = 0; startPhrase(); }      // a new chord replaces the held one
            for (int i = 0; i < nKeys; ++i) if (keys[(size_t) i].note == ev.note) { removeKey(i); break; }
            if (nKeys == kMaxKeys) removeKey(0);
            keys[(size_t) nKeys++] = { (uint8_t) ev.note, (uint8_t) ev.velocity, true };
            singlePlayed = false;
            if (wasIdle) {
                startPhrase();
                earliest = offset + clock.chordWindow;
                if (clock.hostSynced) nextStep = firstStepAtOrAfter(s, position - kLateStart);
                else { internalPos = -(double) offset * clock.stepsPerSample; nextStep = 0; }
            }
            break;
        }
        case InEvent::NoteOff:
            for (int i = 0; i < nKeys; ++i)
                if (keys[(size_t) i].note == ev.note && keys[(size_t) i].down) {
                    keys[(size_t) i].down = false;
                    if (!holding) pruneReleased(offset, out);
                    break;
                }
            break;
        case InEvent::Sustain:
            sustain = ev.note != 0;
            holding = s.hold || sustain;
            if (!holding) pruneReleased(offset, out);
            break;
        case InEvent::AllOff:
            nKeys = 0; sustain = false; holding = s.hold;
            silence(offset, out);
            break;
    }
}

int Engine::buildSequence(const Settings& s, Note* dest, int capacity) const {
    if (nKeys == 0 || capacity <= 0) return 0;
    std::array<Key, kMaxKeys> order = keys;
    if (s.mode != Mode::Played)
        std::sort(order.begin(), order.begin() + nKeys, [](const Key& a, const Key& b) { return a.note < b.note; });

    // Spread over the octave range.
    std::array<Note, kMaxKeys * kMaxOctaves> base {};
    int nb = 0;
    const int octs = clampInt(s.octaves, 1, kMaxOctaves);
    for (int o = 0; o < octs; ++o)
        for (int i = 0; i < nKeys; ++i) {
            const int n = order[(size_t) i].note + 12 * o + 12 * s.octaveShift;
            const Note note { (uint8_t) foldNote(n), order[(size_t) i].velocity };
            bool dup = false;
            for (int j = 0; j < nb; ++j) if (base[(size_t) j].note == note.note) { dup = true; break; }
            if (!dup) base[(size_t) nb++] = note;
        }
    auto byPitch = [](const Note& a, const Note& b) { return a.note < b.note; };
    if (s.mode != Mode::Played) std::sort(base.begin(), base.begin() + nb, byPitch);

    // Direction.
    std::array<Note, kMaxKeys * kMaxOctaves * 2> dir {};
    int nd = 0;
    if (s.mode == Mode::Down) for (int i = nb - 1; i >= 0; --i) dir[(size_t) nd++] = base[(size_t) i];
    else for (int i = 0; i < nb; ++i) dir[(size_t) nd++] = base[(size_t) i];
    if (s.mode == Mode::UpDown) for (int i = nb - 2; i >= 1; --i) dir[(size_t) nd++] = base[(size_t) i];

    int n = 0;
    auto push = [&](const Note& x) { if (n < capacity) dest[n++] = x; };
    const Note lowest = *std::min_element(base.begin(), base.begin() + nb, byPitch);
    const Note highest = *std::max_element(base.begin(), base.begin() + nb, byPitch);

    // Note insert. Random draws from the plain pool and applies inserts while playing.
    const Insert ins = s.mode == Mode::Random ? Insert::Off : (nd < 2 ? Insert::Off : s.insert);
    switch (ins) {
        case Insert::Off: for (int i = 0; i < nd; ++i) push(dir[(size_t) i]); break;
        case Insert::Low:
            for (int i = 0; i < nd; ++i) if (dir[(size_t) i].note != lowest.note) { push(lowest); push(dir[(size_t) i]); }
            break;
        case Insert::High:
            for (int i = 0; i < nd; ++i) if (dir[(size_t) i].note != highest.note) { push(dir[(size_t) i]); push(highest); }
            break;
        case Insert::ThreeOne:     // three forward, one back
            if (nd < 3) { for (int i = 0; i < nd; ++i) push(dir[(size_t) i]); break; }
            for (int start = 0; start + 3 <= nd; ++start)
                for (int j = 0; j < 3; ++j) push(dir[(size_t) (start + j)]);
            break;
        case Insert::FourTwo:      // four forward, two back
            if (nd < 4) { for (int i = 0; i < nd; ++i) push(dir[(size_t) i]); break; }
            for (int start = 0; ; start += 2) {
                const int from = std::min(start, nd - 4);   // the last run ends on the last note
                for (int j = 0; j < 4; ++j) push(dir[(size_t) (from + j)]);
                if (from == nd - 4) break;
            }
            break;
    }
    return n;
}

void Engine::fireStep(const Settings& s, int offset, EventList& out) {
    const int64_t k = nextStep++;
    const int len = clampInt(s.patternLength, 1, kSteps);
    const int p = (int) (((k % len) + len) % len);
    lastPatternStep = p;
    const uint8_t state = s.steps[(size_t) p];
    const double now = stepTime(s, k);

    const int n = buildSequence(s, seq.data(), kMaxSeq);
    const bool lone = n == 1 && !s.repeatSingle;
    const bool play = state != StepMute && n > 0 && !(lone && singlePlayed);

    if (!play) {
        if (state == StepMute && s.restsAdvance) ++counter;
        silence(offset, out);      // a tie or long gate ends at a rest
        return;
    }

    int index = (int) (counter % (uint32_t) n);
    if (s.mode == Mode::Random) {
        index = (int) (random() % (uint32_t) n);
        if (n > 1 && (s.insert == Insert::Low || s.insert == Insert::High)) {
            const bool low = s.insert == Insert::Low;
            const bool anchor = low ? (counter % 2 == 0) : (counter % 2 == 1);
            index = anchor ? (low ? 0 : n - 1) : (low ? 1 : 0) + (int) (random() % (uint32_t) (n - 1));
        }
    }
    ++counter;
    singlePlayed = true;
    lastSeqIndex = index;

    const Note note = seq[(size_t) index];
    int vel = s.fixedVelocity ? s.velocity : note.velocity;
    if (state == StepAccent) vel += s.accent;
    vel = clampInt(vel, 1, 127);

    // A tie overlaps the two notes by sending the new note-on first (legato for the synth).
    if (current >= 0 && tied && current != note.note) {
        out.add(offset, true, note.note, vel);
        out.add(offset, false, current, 0);
    } else {
        silence(offset, out);
        out.add(offset, true, note.note, vel);
    }
    current = note.note;
    tied = s.gate >= 0.999f;
    const double length = stepTime(s, k + 1) - now;
    offAt = now + length * (double) std::min(1.f, std::max(0.02f, s.gate));
}

void Engine::process(const Settings& s, const Clock& clock, int numSamples, const InEvent* in, int numIn, EventList& out) {
    const double inc = clock.stepsPerSample;

    const bool wasHolding = holding;
    holding = s.hold || sustain;
    if (wasHolding && !holding) pruneReleased(0, out);

    // Keep our clock and the host's in agreement.
    if (clock.hostSynced) {
        if (!wasSynced || std::abs(clock.hostPosition - expectedPos) > 0.05) {
            silence(0, out);
            nextStep = firstStepAtOrAfter(s, clock.hostPosition - 0.02);
            if (!wasSynced) startPhrase();
        }
        internalPos = clock.hostPosition;
    } else if (wasSynced) {
        silence(0, out);
        internalPos = 0.0; nextStep = 0; earliest = 0.0;
        startPhrase();
    }
    wasSynced = clock.hostSynced;

    int cursor = 0, inIndex = 0;
    // Bounded: every pass either consumes an input event, advances a step or ends a note.
    for (int guard = 0; guard < 8192 && inc > 0.0; ++guard) {
        const double origin = internalPos;     // position at sample 0 (a new phrase moves it)
        auto sampleFor = [&](double target) {
            const double x = std::ceil((target - origin) / inc - 1e-7);
            return x <= (double) cursor ? cursor : (x >= (double) numSamples ? numSamples : (int) x);
        };
        const int inAt = inIndex < numIn ? std::max(cursor, std::min(in[inIndex].offset, numSamples - 1)) : numSamples;
        int stepAt = numSamples;
        if (nKeys > 0) {
            stepAt = sampleFor(stepTime(s, nextStep));
            const int gateOpen = (int) std::min((double) numSamples, std::ceil(std::max(0.0, earliest)));
            stepAt = std::max(stepAt, gateOpen);
        }
        const int offSample = current >= 0 ? sampleFor(offAt) : numSamples;

        if (inIndex < numIn && inAt <= stepAt && inAt <= offSample) {
            InEvent ev = in[inIndex++];
            ev.offset = inAt;
            cursor = inAt;
            handle(s, clock, ev, origin + inAt * inc, out);
        } else if (stepAt < numSamples && stepAt <= offSample) {
            cursor = stepAt;
            fireStep(s, stepAt, out);
        } else if (offSample < numSamples) {
            cursor = offSample;
            silence(offSample, out);
        } else {
            break;
        }
    }

    internalPos += numSamples * inc;
    expectedPos = internalPos;
    earliest = std::max(0.0, earliest - numSamples);
}

} // namespace arp
