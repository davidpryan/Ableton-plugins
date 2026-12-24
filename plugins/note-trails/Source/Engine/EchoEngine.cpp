#include "EchoEngine.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace trails {
namespace {
// one bit per semitone above the root
constexpr int bits(std::initializer_list<int> notes) {
    int m = 0;
    for (int n : notes) m |= 1 << n;
    return m;
}
constexpr int scaleMasks[kNumScales] = {
    0xfff,
    bits({ 0, 2, 4, 5, 7, 9, 11 }),      // major
    bits({ 0, 2, 3, 5, 7, 8, 10 }),      // minor
    bits({ 0, 2, 3, 5, 7, 8, 11 }),      // harmonic minor
    bits({ 0, 2, 3, 5, 7, 9, 10 }),      // dorian
    bits({ 0, 2, 4, 5, 7, 9, 10 }),      // mixolydian
    bits({ 0, 2, 4, 7, 9 }),             // major pentatonic
    bits({ 0, 3, 5, 7, 10 }),            // minor pentatonic
    bits({ 0, 3, 5, 6, 7, 10 }),         // blues
};
}

int snapToScale(int note, int scale, int root, int direction) {
    if (scale <= 0 || scale >= kNumScales) return note;
    auto in = [&](int n) { return (scaleMasks[scale] >> (((n - root) % 12 + 12) % 12)) & 1; };
    const int first = direction < 0 ? -1 : 1;
    for (int d = 0; d < 12; ++d) {
        if (in(note + d * first)) return note + d * first;
        if (in(note - d * first)) return note - d * first;
    }
    return note;
}

Echo echoOf(int note, int velocity, int k, const Settings& s) {
    Echo e;
    if (k < 0 || k >= kSteps || k > s.repeats) return e;
    double v = velocity;
    int n = note;
    if (k > 0) {
        const double f = s.velocityPercent / 100.0;
        v = s.curve == Curve::Even ? velocity * (1.0 + k * (f - 1.0)) : velocity * std::pow(f, (double) k);
        n = snapToScale(note + k * s.pitch, s.scale, s.root, s.pitch);
    }
    e.note = n;
    e.velocity = (int) std::lround(std::max(0.0, std::min(127.0, v)));
    e.audible = s.play[(size_t) k] && n >= 0 && n <= 127 && e.velocity >= 1;
    return e;
}

void Engine::reset() {
    size = 0;
    reserved = 0;
    for (auto& h : held) h = {};
    count.fill(0);
    struck.fill(0);
}

void Engine::releaseAll(int offset, EventList& out) {
    for (int n = 0; n < 128; ++n)
        if (count[(size_t) n] > 0 && out.n < kMaxEvents) out.e[(size_t) out.n++] = { offset, false, n, 0, 0 };
    reset();
}

// Note-offs go before note-ons that fall on the same sample.
bool Engine::earlier(const Scheduled& a, const Scheduled& b) {
    if (a.time != b.time) return a.time < b.time;
    if (a.on != b.on) return !a.on;
    return (int32_t) (a.order - b.order) < 0;
}

void Engine::push(int64_t time, bool on, int note, int velocity, int step) {
    if (size >= kMaxPending) return;
    int i = size++;
    const Scheduled s { time, nextOrder++, on, (uint8_t) note, (uint8_t) velocity, (uint8_t) step };
    while (i > 0) {
        const int parent = (i - 1) / 2;
        if (!earlier(s, heap[(size_t) parent])) break;
        heap[(size_t) i] = heap[(size_t) parent];
        i = parent;
    }
    heap[(size_t) i] = s;
}

Engine::Scheduled Engine::pop() {
    const auto top = heap[0];
    const auto last = heap[(size_t) --size];
    int i = 0;
    for (;;) {
        int child = i * 2 + 1;
        if (child >= size) break;
        if (child + 1 < size && earlier(heap[(size_t) child + 1], heap[(size_t) child])) ++child;
        if (!earlier(heap[(size_t) child], last)) break;
        heap[(size_t) i] = heap[(size_t) child];
        i = child;
    }
    if (size > 0) heap[(size_t) i] = last;
    return top;
}

void Engine::noteOn(const Settings& s, int64_t delay, int64_t at, int note, int velocity) {
    auto& h = held[(size_t) note];
    if (h.active) noteOff(at, note);
    h = {};
    h.active = true;
    h.start = at;
    h.delay = delay;
    h.fixedLength = s.fixedLength;
    const auto gate = std::max<int64_t>(1, std::llround(s.gate * (double) delay));
    for (int k = 0; k < kSteps; ++k) {
        const auto e = echoOf(note, velocity, k, s);
        if (!e.audible) continue;
        // room for the note-on, its note-off, and every note-off already owed
        if (size + reserved + 2 > kMaxPending) break;
        const int64_t t = at + k * delay;
        push(t, true, e.note, e.velocity, k);
        // with no delay there is nothing to take a fixed length from: follow the key
        if (k > 0 && s.fixedLength && delay > 0) {
            push(t + gate, false, e.note, 0, k);
        } else {
            h.mask |= 1u << k;
            h.notes[(size_t) k] = (uint8_t) e.note;
            ++reserved;
        }
    }
}

void Engine::noteOff(int64_t at, int note) {
    auto& h = held[(size_t) note];
    if (!h.active) return;
    at = std::max(at, h.start + 1);              // every note lasts at least one sample
    for (int k = 0; k < kSteps; ++k)
        if ((h.mask >> k) & 1u) {
            --reserved;
            push(at + k * h.delay, false, h.notes[(size_t) k], 0, k);
        }
    h.active = false;
    h.mask = 0;
}

void Engine::drain(int64_t before, int64_t blockStart, EventList& out) {
    while (size > 0 && heap[0].time < before && out.n + 2 <= kMaxEvents) {
        const auto s = pop();
        const int off = (int) std::max<int64_t>(0, s.time - blockStart);
        auto& c = count[(size_t) s.note];
        if (s.on) {
            if (c > 0) {
                // two repeats landing together make one note
                if (struck[(size_t) s.note] == s.time) { ++c; continue; }
                out.e[(size_t) out.n++] = { off, false, s.note, 0, s.step };
            }
            ++c;
            struck[(size_t) s.note] = s.time;
            out.e[(size_t) out.n++] = { off, true, s.note, s.velocity, s.step };
        } else if (c > 0 && --c == 0) {
            out.e[(size_t) out.n++] = { off, false, s.note, 0, s.step };
        }
    }
}

void Engine::process(const Settings& s, double delaySamples, int numSamples,
                     const InEvent* inputs, int numInputs, EventList& out) {
    const int64_t start = now, end = now + numSamples;
    const int64_t delay = std::max<int64_t>(0, std::llround(delaySamples));
    int i = 0;
    while (i < numInputs) {
        const int offset = std::max(0, std::min(numSamples - 1, inputs[i].offset));
        drain(start + offset, start, out);
        for (; i < numInputs && std::max(0, std::min(numSamples - 1, inputs[i].offset)) == offset; ++i) {
            const auto& in = inputs[i];
            const int note = in.note & 127;
            if (in.type == InEvent::NoteOn && in.velocity > 0) noteOn(s, delay, start + offset, note, in.velocity);
            else noteOff(start + offset, note);
        }
    }
    drain(end, start, out);
    now = end;
}

} // namespace trails
