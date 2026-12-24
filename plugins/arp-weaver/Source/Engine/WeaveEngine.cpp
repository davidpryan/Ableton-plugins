#include "WeaveEngine.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace weave {

namespace {
constexpr double kLateStart = 0.12;   // a key this soon after a step still plays on that step
constexpr double kForever = std::numeric_limits<double>::max();

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
int foldNote(int n) { while (n > 127) n -= 12; while (n < 0) n += 12; return n; }
int64_t floorDiv(int64_t a, int64_t b) { return a / b - ((a % b != 0 && (a % b < 0) != (b < 0)) ? 1 : 0); }

// A repeatable random number in [0,1) for one step of one modifier.
float hash01(uint32_t seed, int step, int part, int salt) {
    uint32_t x = seed * 0x9E3779B1u ^ (uint32_t) step * 0x85EBCA77u ^ (uint32_t) part * 0xC2B2AE3Du ^ (uint32_t) salt * 0x27D4EB2Fu;
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return (float) (x >> 8) / 16777216.f;
}

// Lower ranks fill first as Density rises: strong beats before weak ones.
int fillRank(int step) { int r = 0; for (int b = 0; b < 6; ++b) r |= ((step >> b) & 1) << (5 - b); return r; }

// Which chord notes the three voices of a warp pattern stand for.
int voiceIndex(int voice, int n) { return voice == 0 ? 0 : (voice == 1 ? n - 1 : std::min(1, n - 1)); }
int voiceMask(char c) {
    switch (c) { case '1': return 1; case '2': return 2; case '3': return 4; case 'a': return 3; case 'b': return 5; case 'c': return 7; default: return 0; }
}

struct Pool {
    std::array<int, 128> note {}, velocity {};
    int n = 0;
    void add(int pitch, int vel) {
        for (int i = 0; i < n; ++i) if (note[(size_t) i] == pitch) return;
        if (n >= 128) return;
        int i = n++;
        while (i > 0 && note[(size_t) (i - 1)] > pitch) { note[(size_t) i] = note[(size_t) (i - 1)]; velocity[(size_t) i] = velocity[(size_t) (i - 1)]; --i; }
        note[(size_t) i] = pitch; velocity[(size_t) i] = vel;
    }
};

// The notes the weft draws from: the chord notes the warp pattern leaves free, padded with higher octaves.
void buildPool(const Settings& s, const Chord& c, Pool& pool) {
    std::array<bool, kMaxKeys> used {};
    for (const char* p = warpPattern(s.warpPattern); *p != 0; ++p) {
        const int mask = voiceMask(*p);
        for (int v = 0; v < 3; ++v) if (mask & (1 << v)) used[(size_t) voiceIndex(v, c.n)] = true;
    }
    std::array<bool, 128> taken {};
    for (int i = 0; i < c.n; ++i)
        if (used[(size_t) i]) taken[(size_t) foldNote(c.note[(size_t) i] + 12 * s.warp.octave)] = true;

    const int oct = clampInt(s.weft.octave, -2, 2);
    // At octave 0 the weft never lands on a warp pitch: such notes move up until they are clear.
    auto add = [&](int pitch, int vel) {
        if (oct == 0) while (pitch < 128 && taken[(size_t) pitch]) pitch += 12;
        else pitch += 12 * oct;
        pool.add(foldNote(pitch), vel);
    };
    for (int i = 0; i < c.n; ++i) if (!used[(size_t) i]) add(c.note[(size_t) i], c.velocity[(size_t) i]);
    for (int o = 1; o <= 3 && pool.n < 4; ++o)
        for (int i = 0; i < c.n; ++i) add(c.note[(size_t) i] + 12 * o, c.velocity[(size_t) i]);
}

// How many weft notes come before this step, and whether it has one. 'u' is the unshifted step.
struct WeftSlot { bool on; int ordinal, count; };
WeftSlot weftSlot(const Settings& s, int u, int len) {
    const char* p = warpPattern(s.warpPattern);
    int open = 0;
    for (int i = 0; i < len; ++i) if (p[i % 16] == '.') ++open;
    const int count = (int) std::lround(clamp01(s.density) * (float) open);
    std::array<bool, kMaxSteps> chosen {};
    int made = 0;
    // walk the steps in fill order
    for (int rank = 0; rank < 64 && made < count; ++rank) {
        const int i = fillRank(rank);
        if (i < len && p[i % 16] == '.') { chosen[(size_t) i] = true; ++made; }
    }
    int before = 0;
    for (int i = 0; i < u; ++i) if (chosen[(size_t) i]) ++before;
    return { chosen[(size_t) u], before, made };
}

int velocityFor(const Layer& l, int played) {
    return clampInt(l.fixedVelocity ? l.velocity : played + l.velocityOffset, 1, 127);
}
}

void Chord::add(int noteNumber, int vel) {
    for (int i = 0; i < n; ++i) if (note[(size_t) i] == noteNumber) return;
    if (n >= kMaxKeys) return;
    int i = n++;
    while (i > 0 && note[(size_t) (i - 1)] > noteNumber) { note[(size_t) i] = note[(size_t) (i - 1)]; velocity[(size_t) i] = velocity[(size_t) (i - 1)]; --i; }
    note[(size_t) i] = (uint8_t) noteNumber; velocity[(size_t) i] = (uint8_t) vel;
}

int planStep(const Settings& s, const Chord& c, int step, int64_t cycle, Hit* out, int capacity) {
    const int len = clampInt(s.steps, 4, kMaxSteps);
    if (c.n == 0 || step < 0 || step >= len) return 0;
    Pool pool;
    buildPool(s, c, pool);
    int count = 0;

    // One layer's notes for this step, with the two modifiers applied. 'walk' is what a ratchet
    // steps through when it arpeggiates instead of repeating.
    auto layer = [&](int part, const Layer& l, int pitch, int played, const int* walk, int walkSize) {
        const bool weft = part == Weft;
        int mult = 1; bool arpeggiate = false;
        if ((weft || !s.ratchetWeftOnly) && hash01(s.ratchetSeed, step, part, 1) < s.ratchetAmount) {
            const bool second = hash01(s.ratchetSeed, step, part, 2) < 0.5f;
            switch (s.ratchet) {
                case Ratchet::Mute: mult = 0; break;
                case Ratchet::MuteOrDouble: mult = second ? 2 : 0; break;
                case Ratchet::Double: mult = 2; break;
                case Ratchet::DoubleOrTriple: mult = second ? 3 : 2; break;
                case Ratchet::Triple: mult = 3; break;
                case Ratchet::TripleOrQuad: mult = second ? 4 : 3; break;
                case Ratchet::Quad: mult = 4; break;
            }
            arpeggiate = hash01(s.ratchetSeed, step, part, 3) < 0.5f;
        }
        int octave = 0;
        if ((weft || !s.jumpWeftOnly) && hash01(s.jumpSeed, step, part, 4) < s.jumpAmount) {
            const bool second = hash01(s.jumpSeed, step, part, 5) < 0.5f;
            switch (s.jump) {
                case Jump::Down2: octave = -2; break;
                case Jump::Down2OrDown1: octave = second ? -1 : -2; break;
                case Jump::Down1: octave = -1; break;
                case Jump::Down1OrUp1: octave = second ? 1 : -1; break;
                case Jump::Up1: octave = 1; break;
                case Jump::Up1OrUp2: octave = second ? 2 : 1; break;
                case Jump::Up2: octave = 2; break;
            }
        }
        if (!l.on) return;
        int from = 0;
        for (int i = 0; i < walkSize; ++i) if (walk[i] == pitch) { from = i; break; }
        for (int m = 0; m < mult && count < capacity; ++m) {
            const int p = (arpeggiate && walkSize > 0 && m > 0) ? walk[(from + m) % walkSize] : pitch;
            const float length = l.length > 4.f ? kHoldLength : std::max(0.1f, l.length) / (float) mult;
            out[count++] = { (float) m / (float) mult, length, (uint8_t) foldNote(p + 12 * octave),
                             (uint8_t) velocityFor(l, played), (uint8_t) part };
        }
    };

    // Warp: up to three chord notes on the pattern's steps.
    const int mask = voiceMask(warpPattern(s.warpPattern)[step % 16]);
    std::array<int, kMaxKeys> warpWalk {};
    for (int i = 0; i < c.n; ++i) warpWalk[(size_t) i] = foldNote(c.note[(size_t) i] + 12 * s.warp.octave);
    std::array<bool, kMaxKeys> done {};
    for (int v = 0; v < 3; ++v) {
        if (!(mask & (1 << v))) continue;
        const int i = voiceIndex(v, c.n);
        if (done[(size_t) i]) continue;
        done[(size_t) i] = true;
        layer(Warp, s.warp, warpWalk[(size_t) i], c.velocity[(size_t) i], warpWalk.data(), c.n);
    }

    // Weft: the next note of the shape, if this step has one.
    const int u = ((step - s.shift) % len + len) % len;
    const auto slot = weftSlot(s, u, len);
    if (slot.on && pool.n > 0) {
        std::array<int, kMaxShapeLen> shape {};
        const int n = buildShape(s.shape, pool.n, shape.data(), kMaxShapeLen);
        if (n > 0) {
            const int64_t ordinal = cycle * slot.count + slot.ordinal;
            const int index = shape[(size_t) (((ordinal % n) + n) % n)];
            const int octave = (int) floorDiv(index, pool.n);
            const int i = index - octave * pool.n;
            std::array<int, 128> walk {};
            for (int k = 0; k < pool.n; ++k) walk[(size_t) k] = foldNote(pool.note[(size_t) k] + 12 * octave);
            layer(Weft, s.weft, walk[(size_t) i], pool.velocity[(size_t) i], walk.data(), pool.n);
        }
    }
    return count;
}

// ---------------------------------------------------------------------------------------------

void Engine::reset() {
    nKeys = 0; sustain = false; nPending = 0;
    for (auto& v : voices) v = { 0, 0, 0, false };
    internalPos = expectedPos = earliest = 0.0; wasSynced = false; nextStep = origin = 0;
    lastStep = -1; lastCycle = 0;
}

float Engine::random01() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) / 16777216.f; }

Chord Engine::chord() const {
    Chord c;
    for (int i = 0; i < nKeys; ++i) c.add(keys[(size_t) i].note, keys[(size_t) i].velocity);
    return c;
}

int Engine::soundingNotes() const { int n = 0; for (auto& v : voices) n += v.on ? 1 : 0; return n; }

void Engine::stopNote(int note, int offset, EventList& out) {
    auto& v = voices[(size_t) note];
    if (!v.on) return;
    out.add(offset, false, note, 0, v.part);
    v.on = false;
}

void Engine::silence(int offset, EventList& out) {
    for (int n = 0; n < 128; ++n) stopNote(n, offset, out);
    nPending = 0;
}

void Engine::clearKeys(int offset, EventList& out) {
    nKeys = 0; lastStep = -1;
    silence(offset, out);
}

void Engine::removeKey(int index) {
    for (int j = index; j < nKeys - 1; ++j) keys[(size_t) j] = keys[(size_t) j + 1];
    --nKeys;
}

void Engine::pruneReleased(int offset, EventList& out) {
    for (int i = nKeys - 1; i >= 0; --i) if (!keys[(size_t) i].down) removeKey(i);
    if (nKeys == 0) clearKeys(offset, out);
}

void Engine::dropLatched(int offset, EventList& out) { pruneReleased(offset, out); }

double Engine::stepTime(const Settings& s, double step) const {
    const double swing = std::min(0.75, std::max(0.5, (double) s.swing));
    if (swing <= 0.5001 || s.stepBeats <= 0) return step;
    // Stretch the first 1/16 of every 1/8 and squeeze the second, so the off-beat lands late.
    const double beats = step * s.stepBeats;
    const double eighth = std::floor(beats / 0.5 + 1e-9);
    const double f = beats - eighth * 0.5;
    const double g = f < 0.25 ? f * 2.0 * swing : 0.5 * swing + (f - 0.25) * 2.0 * (1.0 - swing);
    return (eighth * 0.5 + g) / s.stepBeats;
}

int64_t Engine::firstStepAtOrAfter(const Settings& s, double position) const {
    int64_t k = (int64_t) std::floor(position) - 4;
    while (stepTime(s, (double) k) < position) ++k;
    return k;
}

void Engine::handle(const Settings& s, const Clock& clock, const InEvent& ev, double position, EventList& out) {
    const int offset = ev.offset;
    // The pedal holds like "Replace" when Hold is off.
    const HoldMode effective = (s.hold == HoldMode::Off && sustain) ? HoldMode::Replace : s.hold;
    switch (ev.type) {
        case InEvent::NoteOn: {
            int found = -1;
            for (int i = 0; i < nKeys; ++i) if (keys[(size_t) i].note == ev.note) found = i;
            if (effective == HoldMode::Toggle && found >= 0) {
                removeKey(found);
                if (nKeys == 0) clearKeys(offset, out);
                break;
            }
            const bool allUp = std::none_of(keys.begin(), keys.begin() + nKeys, [](const Key& k) { return k.down; });
            const bool replace = effective == HoldMode::Replace && nKeys > 0 && allUp;
            const bool fresh = nKeys == 0 || replace;
            if (replace) { nKeys = 0; found = -1; silence(offset, out); }
            if (found >= 0) removeKey(found);
            if (nKeys == kMaxKeys) removeKey(0);
            keys[(size_t) nKeys++] = { (uint8_t) ev.note, (uint8_t) ev.velocity, true };
            if (fresh) {
                earliest = offset + clock.chordWindow;
                if (clock.hostSynced) {
                    nextStep = firstStepAtOrAfter(s, position - kLateStart);
                    origin = s.songSync ? 0 : nextStep;
                } else {
                    internalPos = -(double) offset * clock.stepsPerSample;
                    nextStep = origin = 0;
                }
            }
            break;
        }
        case InEvent::NoteOff: {
            for (int i = 0; i < nKeys; ++i) if (keys[(size_t) i].note == ev.note) keys[(size_t) i].down = false;
            const bool anyDown = std::any_of(keys.begin(), keys.begin() + nKeys, [](const Key& k) { return k.down; });
            if (effective == HoldMode::Off || (effective == HoldMode::WhileHeld && !anyDown && !sustain))
                pruneReleased(offset, out);
            break;
        }
        case InEvent::Sustain:
            sustain = ev.note != 0;
            if (!sustain && (s.hold == HoldMode::Off || s.hold == HoldMode::WhileHeld)) {
                const bool anyDown = std::any_of(keys.begin(), keys.begin() + nKeys, [](const Key& k) { return k.down; });
                if (s.hold == HoldMode::Off || !anyDown) pruneReleased(offset, out);
            }
            break;
        case InEvent::AllOff:
            sustain = false;
            clearKeys(offset, out);
            break;
    }
}

void Engine::fireStep(const Settings& s, EventList& out, int offset) {
    const int64_t k = nextStep++;
    const int len = clampInt(s.steps, 4, kMaxSteps);
    const int64_t rel = k - origin;
    const int64_t cycle = floorDiv(rel, len);
    const int step = (int) (rel - cycle * len);
    lastStep = step;
    lastCycle = cycle;

    std::array<Hit, kMaxHits> hits {};
    const int n = planStep(s, chord(), step, cycle, hits.data(), kMaxHits);
    const float human = clamp01(s.humanize);
    for (int i = 0; i < n; ++i) {
        const auto& h = hits[(size_t) i];
        double at = stepTime(s, (double) k + h.at);
        int vel = h.velocity;
        if (human > 0.f) {
            at += (double) (random01() * 0.2f * human);
            vel = clampInt(vel + (int) std::lround((random01() * 2.f - 1.f) * 30.f * human), 1, 127);
        }
        if (nPending == kPending) break;
        pending[(size_t) nPending++] = { at, h.length > 4.f ? -1.0 : (double) h.length, h.note, (uint8_t) vel, h.part };
    }
    (void) out; (void) offset;
}

void Engine::startNote(const Pending& p, int offset, EventList& out) {
    // Held notes of this layer end when the layer plays again.
    for (int n = 0; n < 128; ++n) {
        const auto& v = voices[(size_t) n];
        if (v.on && v.part == p.part && v.offAt >= kForever && v.start < p.at - 1e-6) stopNote(n, offset, out);
    }
    auto& v = voices[(size_t) p.note];
    // Both layers on one pitch at one instant sound it once.
    if (v.on && std::abs(v.start - p.at) < 1e-6) return;
    stopNote(p.note, offset, out);
    out.add(offset, true, p.note, p.velocity, p.part);
    v = { p.at, p.length < 0 ? kForever : p.at + p.length, p.part, true };
}

void Engine::process(const Settings& s, const Clock& clock, int numSamples, const InEvent* in, int numIn, EventList& out) {
    const double inc = clock.stepsPerSample;

    // Changing the hold mode to Off lets go of anything no longer pressed.
    if (s.hold != mode) {
        mode = s.hold;
        if ((mode == HoldMode::Off || mode == HoldMode::WhileHeld) && !sustain && nKeys > 0) {
            const bool anyDown = std::any_of(keys.begin(), keys.begin() + nKeys, [](const Key& k) { return k.down; });
            if (mode == HoldMode::Off || !anyDown) pruneReleased(0, out);
        }
    }

    // Keep our clock and the host's in agreement.
    if (clock.hostSynced) {
        if (!wasSynced || std::abs(clock.hostPosition - expectedPos) > 0.05) {
            silence(0, out);
            nextStep = firstStepAtOrAfter(s, clock.hostPosition - 0.02);
            if (!wasSynced) origin = s.songSync ? 0 : nextStep;
        }
        if (s.songSync) origin = 0;
        internalPos = clock.hostPosition;
    } else if (wasSynced) {
        silence(0, out);
        internalPos = earliest = 0.0; nextStep = origin = 0;
    }
    wasSynced = clock.hostSynced;

    int cursor = 0, inIndex = 0;
    // Bounded: every pass consumes an input event, a step, a waiting note or a sounding note.
    for (int guard = 0; guard < 16384 && inc > 0.0; ++guard) {
        const double base = internalPos;        // position at sample 0 (a new chord moves it)
        auto sampleFor = [&](double target) {
            const double x = std::ceil((target - base) / inc - 1e-7);
            return x <= (double) cursor ? cursor : (x >= (double) numSamples ? numSamples : (int) x);
        };
        const int inAt = inIndex < numIn ? std::max(cursor, std::min(in[inIndex].offset, numSamples - 1)) : numSamples;

        int offNote = -1; double offTime = kForever;
        for (int n = 0; n < 128; ++n)
            if (voices[(size_t) n].on && voices[(size_t) n].offAt < offTime) { offTime = voices[(size_t) n].offAt; offNote = n; }
        const int offAt = offNote >= 0 ? sampleFor(offTime) : numSamples;

        int stepAt = numSamples, onIndex = -1, onAt = numSamples;
        if (nKeys > 0) {
            const int gate = (int) std::min((double) numSamples, std::ceil(std::max(0.0, earliest)));
            stepAt = std::max(sampleFor(stepTime(s, (double) nextStep)), gate);
            for (int i = 0; i < nPending; ++i)
                if (onIndex < 0 || pending[(size_t) i].at < pending[(size_t) onIndex].at) onIndex = i;
            if (onIndex >= 0) onAt = std::max(sampleFor(pending[(size_t) onIndex].at), gate);
        }

        if (inIndex < numIn && inAt <= stepAt && inAt <= onAt && inAt <= offAt) {
            InEvent ev = in[inIndex++];
            ev.offset = cursor = inAt;
            handle(s, clock, ev, base + inAt * inc, out);
        } else if (offAt < numSamples && offAt <= stepAt && offAt <= onAt) {
            cursor = offAt;
            stopNote(offNote, offAt, out);
        } else if (stepAt < numSamples && stepAt <= onAt) {
            cursor = stepAt;
            fireStep(s, out, stepAt);
        } else if (onAt < numSamples) {
            cursor = onAt;
            const auto p = pending[(size_t) onIndex];
            pending[(size_t) onIndex] = pending[(size_t) --nPending];
            startNote(p, onAt, out);
        } else {
            break;
        }
    }

    internalPos += numSamples * inc;
    expectedPos = internalPos;
    earliest = std::max(0.0, earliest - numSamples);
}

} // namespace weave
