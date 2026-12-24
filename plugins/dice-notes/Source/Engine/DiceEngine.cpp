#include "DiceEngine.h"
#include <algorithm>
#include <cmath>

namespace dice {

namespace {
uint64_t mix(uint64_t x) {          // splitmix64
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
// Independent streams, so turning one amount does not reshuffle the others.
enum Stream { Pass, ChSync, ChPitch, Pitch, ChOct, Oct, OctSign, ChVel, Vel, ChTime, Time, ChLen, Len };

int pick(float u, int lo, int hi) {
    if (hi < lo) std::swap(lo, hi);
    return std::min(hi, lo + (int) (u * (float) (hi - lo + 1)));
}
bool inScale(int note, int root, uint16_t mask) { return (mask >> (((note - root) % 12 + 12) % 12)) & 1; }

// A note from lo..hi that belongs to the scale; falls back to snapping when none does.
int pickInScale(float u, int lo, int hi, int root, uint16_t mask) {
    if (hi < lo) std::swap(lo, hi);
    lo = std::clamp(lo, 0, 127); hi = std::clamp(hi, 0, 127);
    int count = 0;
    for (int n = lo; n <= hi; ++n) count += inScale(n, root, mask) ? 1 : 0;
    if (count == 0) return snapToScale(lo, root, mask);
    int k = std::min(count - 1, (int) (u * (float) count));
    for (int n = lo; n <= hi; ++n)
        if (inScale(n, root, mask) && k-- == 0) return n;
    return lo;
}
}

int snapToScale(int note, int root, uint16_t mask) {
    note = std::clamp(note, 0, 127);
    if ((mask & 0xFFF) == 0) return note;
    for (int d = 0; d < 12; ++d) {
        if (note - d >= 0 && inScale(note - d, root, mask)) return note - d;
        if (note + d <= 127 && inScale(note + d, root, mask)) return note + d;
    }
    return note;
}

float Engine::roll(const Settings& s, uint64_t key, int stream) const {
    const uint64_t base = s.repeat == Repeat::Free ? freeBase : s.seed;
    const uint64_t h = mix(mix(base) ^ mix(key * 64u + (uint64_t) stream));
    return (float) (h >> 40) * (1.0f / 16777216.0f);
}

void Engine::reset() {
    for (auto& v : voices) v.used = false;
    now = 0; blockStart = 0; lastInput = -1; groupTime = -1000000;
    order = group = 0; condCounter = 0; lastStep = -1; wasPlaying = false; groupPass = true;
}

int Engine::activeVoices() const {
    int n = 0;
    for (const auto& v : voices) n += v.used ? 1 : 0;
    return n;
}

void Engine::end(Voice& v, long long at, EventList& out) {
    if (v.used && v.started)
        out.add({ (int) std::max<long long>(0, at - blockStart), false, v.note, 0, v.channel,
                  v.rejected ? Event::Rejected : Event::Out });
    v.used = false;
}

void Engine::flush(int offset, EventList& out) {
    blockStart = now;
    for (auto& v : voices) end(v, now + offset, out);
}

// Emits everything that falls due before time t, in time order.
void Engine::runUntil(long long t, EventList& out) {
    for (;;) {
        Voice* next = nullptr;
        long long when = t;
        bool isOn = false;
        for (auto& v : voices) {
            if (!v.used) continue;
            if (!v.started) {
                if (v.on < when) { next = &v; when = v.on; isOn = true; }
            } else if (v.off >= 0 && v.off < t && (v.off < when || (v.off == when && (next == nullptr || isOn)))) {
                next = &v; when = v.off; isOn = false;
            }
        }
        if (next == nullptr) return;
        if (!isOn) { end(*next, when, out); continue; }
        for (auto& v : voices)          // the same pitch again: close the older note first
            if (v.used && v.started && &v != next && v.note == next->note && v.channel == next->channel)
                end(v, when, out);
        next->started = true;
        out.add({ (int) std::max<long long>(0, when - blockStart), true, next->note, next->velocity, next->channel,
                  next->rejected ? Event::Rejected : Event::Out });
    }
}

void Engine::noteOn(const Settings& s, const Routing& r, const Clock& c, const InEvent& e, long long at, EventList& out) {
    // A silent gap restarts the condition pattern.
    const double gap = s.condReset == CondReset::After1s ? 1.0 : s.condReset == CondReset::After5s ? 5.0 : 0.0;
    if (gap > 0.0 && lastInput >= 0 && at - lastInput > (long long) (gap * c.sampleRate)) condCounter = 0;

    const bool newGroup = !s.chordAsOne || at - groupTime > (long long) (0.008 * c.sampleRate);
    if (newGroup) { ++group; groupTime = at; }

    uint64_t noteKey, groupKey;
    const double ppq = c.ppq + (double) e.offset * c.beatsPerSample;
    if (s.repeat == Repeat::SongPosition && c.playing) {
        const auto tick = (uint64_t) (std::llround(ppq * 48.0) + (1ll << 30));
        noteKey = tick * 128u + (uint64_t) e.note;
        groupKey = tick * 128u + (s.chordAsOne ? 0u : (uint64_t) e.note);
    } else if (s.repeat == Repeat::Free) {
        noteKey = ++freeCounter * 2u + 1u;
        groupKey = s.chordAsOne ? group * 2u : noteKey;
    } else {
        noteKey = ++order * 2u + 1u;
        groupKey = s.chordAsOne ? group * 2u : noteKey;
    }

    if (newGroup) {
        bool pass = true;
        if (s.condOn) {
            const int len = std::clamp(s.condLength, 2, kMaxSteps);
            lastStep = condCounter % len;
            condCounter = (lastStep + 1) % len;
            pass = s.cond[(size_t) lastStep];
        } else lastStep = -1;
        groupPass = pass && roll(s, groupKey, Pass) < s.playChance;
    }
    lastInput = at;

    Voice* v = nullptr;
    for (auto& x : voices) if (!x.used) { v = &x; break; }
    if (v == nullptr) return;
    *v = Voice {};
    v->inNote = e.note; v->inChannel = e.channel;
    v->held = true;
    v->note = e.note; v->velocity = e.velocity;
    v->channel = r.outChannel > 0 ? r.outChannel : e.channel;
    v->on = at;

    if (!groupPass) {
        if (r.rejectChannel <= 0) { v->used = false; return; }
        v->used = true; v->rejected = true; v->channel = r.rejectChannel;
        runUntil(at + 1, out);
        return;
    }

    auto hit = [&](int stream, float chance) {
        return roll(s, noteKey, s.syncChance ? (int) ChSync : stream) < chance;
    };

    int note = e.note;
    bool changed = false;
    if (hit(ChPitch, s.pitchChance)) {
        changed = true;
        const float u = roll(s, noteKey, Pitch);
        if (s.pitchMode == PitchMode::Semitones)
            note = pickInScale(u, note - s.pitchRange, note + s.pitchRange, s.root, s.scaleMask);
        else if (s.pitchMode == PitchMode::Between)
            note = pickInScale(u, s.pitchLow, s.pitchHigh, s.root, s.scaleMask);
        else
            note = snapToScale(s.pitchNote, s.root, s.scaleMask);
    }
    if (changed || s.snapAll) note = snapToScale(note, s.root, s.scaleMask);
    if (hit(ChOct, s.octaveChance)) {
        const int range = std::max(1, s.octaveRange);
        const int size = pick(roll(s, noteKey, Oct), 1, range);
        const bool down = s.octaveDir == OctaveDir::Down
                       || (s.octaveDir == OctaveDir::Both && roll(s, noteKey, OctSign) < 0.5f);
        int shifted = note + (down ? -12 : 12) * size;
        while (shifted > 127) shifted -= 12;
        while (shifted < 0) shifted += 12;
        note = shifted;
    }
    v->note = std::clamp(note, 0, 127);

    if (hit(ChVel, s.velChance)) {
        const float u = roll(s, noteKey, Vel);
        if (s.velMode == VelMode::Offset) v->velocity = e.velocity + pick(u, -s.velRange, s.velRange);
        else if (s.velMode == VelMode::Between) v->velocity = pick(u, s.velLow, s.velHigh);
        else v->velocity = s.velValue;
        v->velocity = std::clamp(v->velocity, 1, 127);
    }

    if (s.timeMax > 0.0 && hit(ChTime, s.timeChance))
        v->delay = (long long) ((double) roll(s, noteKey, Time) * s.timeMax);
    v->on = at + v->delay;

    if (hit(ChLen, s.lenChance)) {
        const float u = roll(s, noteKey, Len);
        const double spb = 1.0 / std::max(1.0e-12, c.beatsPerSample);
        const double a = std::min(s.lenA, s.lenB), b = std::max(s.lenA, s.lenB);
        auto samples = [spb](double beats) { return std::max<long long>(1, std::llround(beats * spb)); };
        if (s.lenMode == LenMode::SetTo) v->off = v->on + samples(s.lenA);
        else if (s.lenMode == LenMode::Between) v->off = v->on + samples(a + (double) u * (b - a));
        else if (s.lenMode == LenMode::Stretch) v->extra = (long long) ((double) u * s.lenA * spb);
        else v->maxOff = v->on + samples(s.lenA);
        if (v->off >= 0) v->held = false;
    }

    v->used = true;
    if (v->maxOff >= 0) v->off = v->maxOff;     // shorten: ends at the cap or when the key is let go
    runUntil(at + 1, out);
}

void Engine::noteOff(const InEvent& e, long long at) {
    // The oldest note still waiting for this key.
    Voice* v = nullptr;
    for (auto& x : voices)
        if (x.used && x.held && x.inNote == e.note && x.inChannel == e.channel && (v == nullptr || x.on < v->on))
            v = &x;
    if (v == nullptr) return;
    v->held = false;
    const long long off = std::max(v->on + 1, at + v->delay + v->extra);
    v->off = v->maxOff >= 0 ? std::min(v->maxOff, off) : off;
}

void Engine::process(const Settings& s, const Routing& r, const Clock& c, int numSamples,
                     const InEvent* in, int numIn, EventList& out) {
    blockStart = now;

    const bool started = c.playing && !wasPlaying;
    const bool jumpedBack = c.playing && wasPlaying && c.ppq < expectedPpq - 0.05;
    if (started || jumpedBack) {
        order = 0; group = 0; groupTime = -1000000;
        if (s.condReset == CondReset::OnPlay) condCounter = 0;
    }
    wasPlaying = c.playing;
    expectedPpq = c.ppq + numSamples * c.beatsPerSample;

    for (int i = 0; i < numIn; ++i) {
        InEvent e = in[i];
        e.offset = std::clamp(e.offset, 0, std::max(0, numSamples - 1));
        const long long at = now + e.offset;
        runUntil(at, out);
        if (e.type == InEvent::NoteOn) noteOn(s, r, c, e, at, out);
        else if (e.type == InEvent::NoteOff) { noteOff(e, at); runUntil(at + 1, out); }
        else for (auto& v : voices) end(v, at, out);
    }
    runUntil(now + numSamples, out);
    now += numSamples;
}

} // namespace dice
