#include "ShaperEngine.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace shaper {

namespace {
constexpr long long kForever = std::numeric_limits<long long>::max();
int clampVel(int v) { return std::clamp(v, 1, 127); }
}

int curveValue(const std::array<int, kCurvePoints>& curve, int velocity) {
    const int v = clampVel(velocity);
    for (int i = 1; i < kCurvePoints; ++i)
        if (v <= kCurveX[i]) {
            const double f = (double) (v - kCurveX[i - 1]) / (kCurveX[i] - kCurveX[i - 1]);
            return clampVel((int) std::lround(curve[(size_t) (i - 1)] + f * (curve[(size_t) i] - curve[(size_t) (i - 1)])));
        }
    return clampVel(curve[kCurvePoints - 1]);
}

int shapeVelocity(const Settings& s, int velocity) {
    if (!s.velOn) return clampVel(velocity);
    int v = curveValue(s.curve, velocity);
    if (s.velMode == VelMode::Offset) v += s.velOffset;
    else if (s.velMode == VelMode::Fixed) v = s.velFixed;
    else v = (int) std::lround(v * s.velScale / 100.0);
    const int lo = std::min(s.velFloor, s.velCeiling), hi = std::max(s.velFloor, s.velCeiling);
    return clampVel(std::clamp(v, lo, hi));
}

int shapePitch(const Settings& s, int note) {
    int n = note;
    if (s.pitchOn) n = s.pitchMode == PitchMode::Fixed ? s.fixedNote : n + s.semitones;
    if (s.octaveOn) n += 12 * s.octave;
    while (n < 0) n += 12;       // fold back into the MIDI range, keeping the pitch class
    while (n > 127) n -= 12;
    return n;
}

bool passesSieve(const Settings& s, int note, int velocity) {
    if (s.pitchSieve) {
        const bool inside = note >= std::min(s.lowNote, s.highNote) && note <= std::max(s.lowNote, s.highNote);
        if (inside == s.pitchInvert) return false;
    }
    if (s.velSieve) {
        const bool inside = velocity >= std::min(s.lowVel, s.highVel) && velocity <= std::max(s.lowVel, s.highVel);
        if (inside == s.velInvert) return false;
    }
    return true;
}

void Engine::reset() {
    voices = {};
    ringing = {};
    down = {};
    now = blockStart = 0;
    reports = {};
    reported = 0;
}

void Engine::start(Voice& v, long long t, EventList& out) {
    const int off = (int) std::max<long long>(0, t - blockStart);
    auto& count = ringing[(size_t) v.channel][(size_t) v.note];
    if (count > 0) out.add({ off, v.channel, v.note, 0, false });   // retrigger a shared pitch
    out.add({ off, v.channel, v.note, v.vel, true });
    ++count;
    v.started = true;
}

void Engine::stop(Voice& v, long long t, EventList& out) {
    if (v.started) {
        auto& count = ringing[(size_t) v.channel][(size_t) v.note];
        if (count > 0 && --count == 0)
            out.add({ (int) std::max<long long>(0, t - blockStart), v.channel, v.note, 0, false });
    }
    v.used = false;
}

// Fires every delayed start and timed stop due at or before upTo, in time order.
void Engine::advance(long long upTo, EventList& out) {
    for (;;) {
        Voice* next = nullptr;
        long long when = kForever;
        for (auto& v : voices) {
            if (!v.used) continue;
            const long long t = v.started ? v.offAt : v.onAt;
            if (t == kForever || t > upTo) continue;
            if (t < when || (t == when && next != nullptr && v.order < next->order)) { when = t; next = &v; }
        }
        if (next == nullptr) return;
        if (next->started) stop(*next, when, out);
        else start(*next, when, out);
    }
}

void Engine::release(const Settings& s, long long t, Voice& v) {
    v.released = true;
    const long long natural = std::max(t + (v.processed && s.nudgeOn ? (long long) s.nudgeSamples : 0), v.onAt + 1);
    if (!v.processed || !s.lengthOn) { v.offAt = natural; return; }
    const long long len = std::max<long long>(1, (long long) s.lengthSamples);
    if (s.lengthMode == LengthMode::Minimum) v.offAt = std::max(natural, v.onAt + len);
    else if (s.lengthMode == LengthMode::Maximum) v.offAt = std::min(v.offAt, natural);
    else if (v.offAt == kForever) v.offAt = std::max(natural, v.onAt + len);   // Fixed, chosen after the note began
}

void Engine::noteOn(const Settings& s, long long t, int key, int velocity, EventList& out) {
    const bool noKeys = std::none_of(down.begin(), down.end(), [](bool b) { return b; });
    down[(size_t) key] = true;

    int note = key, vel = clampVel(velocity);
    bool accepted, processed, spill = false;
    if (s.order == Order::ShapeThenSieve) {
        note = shapePitch(s, key);
        vel = shapeVelocity(s, velocity);
        accepted = passesSieve(s, note, vel);
        processed = accepted;
    } else {
        accepted = passesSieve(s, key, vel);
        processed = accepted;
        if (accepted) { note = shapePitch(s, key); vel = shapeVelocity(s, velocity); }
    }
    Report& last = reports[reported++ % kReports];
    last = { key, clampVel(velocity), note, vel, accepted };

    if (s.holdOn && processed) {
        if (s.holdMode == HoldMode::Chord && noKeys)
            for (auto& v : voices) if (v.used && v.processed && !v.keyDown) stop(v, t, out);
        if (s.holdMode == HoldMode::Latch) {
            bool wasLatched = false;
            for (auto& v : voices)
                if (v.used && v.processed && v.key == key && !v.released) { stop(v, t, out); wasLatched = true; }
            if (wasLatched) { last.outNote = -1; return; }
        }
    }
    // the same key again: finish what it left ringing
    for (auto& v : voices) if (v.used && v.key == key && !v.released) stop(v, t, out);

    if (!accepted && s.order != Order::ShapeSievedOnly) {
        if (s.spillChannel == 0) { last.outNote = -1; return; }
        spill = true;
    }

    if (processed && s.polyOn) {
        const int limit = std::max(1, s.voices);
        // the note that would give way: highest, lowest or oldest
        auto pick = [&](int& active) {
            Voice* victim = nullptr;
            active = 0;
            for (auto& v : voices) {
                if (!v.used || !v.processed) continue;
                ++active;
                if (victim == nullptr
                    || (s.priority == Priority::Low ? v.note > victim->note
                        : s.priority == Priority::High ? v.note < victim->note
                        : v.order < victim->order))
                    victim = &v;
            }
            return victim;
        };
        // a loop, because lowering the limit while notes ring can leave several over
        int active = 0;
        for (Voice* victim = pick(active); victim != nullptr && active >= limit; victim = pick(active)) {
            const bool newLoses = s.priority == Priority::First
                || (s.priority == Priority::Low && note >= victim->note)
                || (s.priority == Priority::High && note <= victim->note);
            if (newLoses) {
                if (s.spillChannel == 0) { last.outNote = -1; return; }
                spill = true;
                processed = false;
                break;
            }
            Voice moved = *victim;
            stop(*victim, t, out);
            if (s.spillChannel != 0) {          // move the displaced note to the spill channel
                moved.channel = s.spillChannel;
                moved.processed = false;
                moved.spill = true;
                if (moved.started) moved.onAt = t;
                moved.started = false;
                moved.offAt = moved.released ? std::max(moved.offAt, moved.onAt + 1) : kForever;
                *victim = moved;
            }
        }
    }

    Voice* slot = nullptr;
    for (auto& v : voices) if (!v.used) { slot = &v; break; }
    if (slot == nullptr) {
        slot = &*std::min_element(voices.begin(), voices.end(), [](const Voice& a, const Voice& b) { return a.order < b.order; });
        stop(*slot, t, out);
    }
    Voice v;
    v.used = true;
    v.keyDown = true;
    v.processed = processed;
    v.spill = spill;
    v.key = key;
    v.note = note;
    v.vel = vel;
    v.channel = spill ? s.spillChannel : s.channel;
    v.order = ++counter;
    v.onAt = t + (processed && s.nudgeOn ? (long long) s.nudgeSamples : 0);
    v.offAt = kForever;
    if (processed && s.lengthOn && s.lengthMode != LengthMode::Minimum)
        v.offAt = v.onAt + std::max<long long>(1, (long long) s.lengthSamples);
    *slot = v;
    last.outNote = note;
}

void Engine::noteOff(const Settings& s, long long t, int key) {
    down[(size_t) key] = false;
    for (auto& v : voices) {
        if (!v.used || v.key != key || !v.keyDown) continue;
        v.keyDown = false;
        if (!(s.holdOn && v.processed)) release(s, t, v);
    }
}

void Engine::process(const Settings& s, int numSamples, const InEvent* in, int numIn, EventList& out) {
    blockStart = now;
    // Hold switched off (or changed) with keys up: let those notes go.
    if (!s.holdOn)
        for (auto& v : voices) if (v.used && !v.keyDown && !v.released) release(s, now, v);
    for (int i = 0; i < numIn; ++i) {
        const auto& e = in[i];
        const long long t = blockStart + std::clamp(e.offset, 0, std::max(0, numSamples - 1));
        advance(t, out);
        if (e.type == InEvent::AllOff) releaseAll((int) (t - blockStart), out);
        else if (e.type == InEvent::NoteOn) noteOn(s, t, e.note & 127, e.velocity, out);
        else noteOff(s, t, e.note & 127);
        advance(t, out);
    }
    advance(blockStart + numSamples - 1, out);
    now += numSamples;
}

void Engine::releaseAll(int offset, EventList& out) {
    for (auto& v : voices) if (v.used) stop(v, blockStart + offset, out);
    down = {};
}

void Engine::dropHeld(const Settings&, int offset, EventList& out) {
    for (auto& v : voices) if (v.used && !v.keyDown && !v.released) stop(v, blockStart + offset, out);
}

int Engine::soundingCount() const {
    return (int) std::count_if(voices.begin(), voices.end(), [](const Voice& v) { return v.used && v.started; });
}

} // namespace shaper
