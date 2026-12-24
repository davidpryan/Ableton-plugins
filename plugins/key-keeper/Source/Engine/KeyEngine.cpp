#include "KeyEngine.h"
#include <algorithm>
#include <cmath>

namespace kk {
namespace {
int pc(int n) { return ((n % 12) + 12) % 12; }

// The next scale note strictly above n.
int above(int n, const Settings& s) {
    for (int i = 1; i <= 12; ++i) if (inScale(n + i, s)) return n + i;
    return n + 12;
}
int size(uint16_t m) { int c = 0; for (int i = 0; i < 12; ++i) c += (m >> i) & 1; return c; }

// One chord step up: every other scale note. Very sparse or very dense scales
// use the first scale note at least a minor third higher instead.
int third(int n, const Settings& s) {
    const int count = size(scaleMask(s));
    if (count >= 5 && count <= 8) return above(above(n, s), s);
    const int m = n + 2;
    return above(m, s);
}

struct Tones {
    int n = 0;
    std::array<int, kMaxChord> t {};
    void add(int v) { if (n < kMaxChord) t[(size_t) n++] = v; }
    void sort() { std::sort(t.begin(), t.begin() + n); }
};
}

uint16_t scaleMask(const Settings& s) {
    const uint16_t m = s.scale >= 0 && s.scale < kNumScales ? kScales[s.scale].mask : (uint16_t) (s.custom & 0xfff);
    return m != 0 ? m : (uint16_t) 1;
}

bool inScale(int note, const Settings& s) { return (scaleMask(s) >> pc(note - s.key)) & 1; }

int correctNote(int note, const Settings& s) {
    if (inScale(note, s)) return note;
    if (s.correct == Correct::Block) return -1;
    for (int d = 1; d <= 12; ++d) {
        const bool down = note - d >= 0 && inScale(note - d, s);
        const bool up = note + d <= 127 && inScale(note + d, s);
        if (s.correct == Correct::Down) { if (down) return note - d; }
        else if (s.correct == Correct::Up) { if (up) return note + d; }
        else if (down) return note - d;               // a tie goes down
        else if (up) return note + d;
    }
    return -1;
}

Voiced voice(int input, const Settings& s) {
    Voiced v;
    if (!s.on) { v.n = 1; v.note[0] = (uint8_t) input; return v; }
    const int root = correctNote(input, s);
    if (root < 0) return v;
    if (!s.chords) { v.n = 1; v.note[0] = (uint8_t) root; return v; }

    Tones c;
    c.add(root);
    const int count = std::clamp(s.notes, 1, 6) + (s.reach ? 1 : 0);
    while (c.n < count) c.add(third(c.t[(size_t) c.n - 1], s));

    if (s.sus && c.n > 1) c.t[1] = above(c.t[1], s);
    if (s.alter) {
        // Move the third (or a lone note) a semitone so the chord steps outside the scale.
        const size_t i = c.n > 1 ? 1 : 0;
        int dir = c.n > 1 && pc(c.t[1] - c.t[0]) == 3 ? 1 : c.n > 1 ? -1 : 1;
        if (inScale(c.t[i] + dir, s) && !inScale(c.t[i] - dir, s)) dir = -dir;
        c.t[i] += dir;
    }

    c.sort();
    if (s.inversion > 0 && s.inversion < c.n) {
        const int bass = c.t[(size_t) s.inversion];
        for (int i = 0; i < s.inversion; ++i) while (c.t[(size_t) i] < bass) c.t[(size_t) i] += 12;
        c.sort();
    }

    if ((s.voicing == Voicing::Open || s.voicing == Voicing::Wide) && c.n >= 3) {
        for (int i = 1; i < c.n; i += 2) c.t[(size_t) i] += 12;
        if (s.voicing == Voicing::Wide) c.t[0] -= 12;
        c.sort();
    } else if (s.voicing == Voicing::Drop2 && c.n >= 3) {
        c.t[(size_t) c.n - 2] -= 12;
        c.sort();
    }

    // The note the player pressed (after any alteration) keeps full velocity.
    const int lead = s.alter && count == 1 ? c.t[0] : root;
    const int chordTop = c.t[(size_t) c.n - 1];
    Tones all = c;
    if (s.colour) {
        int col = root;                                // two chord steps beyond the top of the stack
        for (int i = 0; i <= count; ++i) col = third(col, s);
        while (col > chordTop + 12) col -= 12;
        while (col <= chordTop) col += 12;
        all.add(col);
    }
    if (s.octUp) all.add(root + 12);
    if (s.octDown) all.add(root - 12);

    for (int i = 0; i < all.n; ++i) {                 // fold anything off the keyboard back in
        int& m = all.t[(size_t) i];
        while (m < 0) m += 12;
        while (m > 127) m -= 12;
    }
    all.sort();
    for (int i = 0; i < all.n; ++i) {
        const int m = all.t[(size_t) i];
        if (v.n > 0 && v.note[(size_t) v.n - 1] == m) continue;
        v.note[(size_t) v.n] = (uint8_t) m;
        v.added[(size_t) v.n] = pc(m) != pc(lead) || m != lead;
        ++v.n;
    }
    // If voicing moved the played note out of its octave, its lowest copy leads.
    bool haveLead = false;
    for (int i = 0; i < v.n; ++i) haveLead = haveLead || !v.added[(size_t) i];
    for (int i = 0; i < v.n && !haveLead; ++i)
        if (pc(v.note[(size_t) i]) == pc(lead)) { v.added[(size_t) i] = false; haveLead = true; }
    return v;
}

void Router::start(int offset, int channel, int note, int velocity, bool added, float level, OutList& out) {
    auto& c = count[(size_t) channel - 1][(size_t) note];
    if (c > 0) out.add({ offset, channel, note, 0, false });      // retrigger a shared note
    ++c;
    const int v = added ? (int) std::lround((float) velocity * level) : velocity;
    out.add({ offset, channel, note, std::clamp(v, 1, 127), true });
}

void Router::stop(int offset, int channel, int note, OutList& out) {
    auto& c = count[(size_t) channel - 1][(size_t) note];
    if (c > 0 && --c == 0) out.add({ offset, channel, note, 0, false });
}

void Router::release(Key& k, int offset, OutList& out) {
    if (!k.held) return;
    for (int i = 0; i < k.out.n; ++i) stop(offset, k.outChannel, k.out.note[(size_t) i], out);
    k.held = false;
    k.out.n = 0;
}

Settings Router::effective(const Settings& s) const {
    Settings e = s;
    if (s.keySwitches && s.on)
        for (const auto& ch : switches) { e.alter |= ch[0]; e.sus |= ch[1]; e.reach |= ch[2]; }
    return e;
}

void Router::noteOn(const Settings& s, int offset, int channel, int note, int velocity, OutList& out) {
    if (channel < 1 || channel > 16 || note < 0 || note > 127) return;
    if (s.on && s.keySwitches && switchIndex(note) >= 0) {
        switches[(size_t) channel - 1][(size_t) switchIndex(note)] = true;
        revoice(s, offset, out);
        return;
    }
    auto& k = keys[(size_t) channel - 1][(size_t) note];
    release(k, offset, out);
    k.held = true;
    k.velocity = (uint8_t) std::clamp(velocity, 1, 127);
    k.outChannel = (uint8_t) (s.outChannel >= 1 && s.outChannel <= 16 ? s.outChannel : channel);
    k.order = ++clock;
    k.out = voice(note, effective(s));
    for (int i = 0; i < k.out.n; ++i)
        start(offset, k.outChannel, k.out.note[(size_t) i], k.velocity, k.out.added[(size_t) i], s.addedLevel, out);
}

void Router::noteOff(const Settings& s, int offset, int channel, int note, OutList& out) {
    if (channel < 1 || channel > 16 || note < 0 || note > 127) return;
    const int sw = switchIndex(note);
    if (sw >= 0 && switches[(size_t) channel - 1][(size_t) sw]) {
        switches[(size_t) channel - 1][(size_t) sw] = false;
        revoice(s, offset, out);
        return;
    }
    release(keys[(size_t) channel - 1][(size_t) note], offset, out);
}

void Router::revoice(const Settings& s, int offset, OutList& out) {
    const Settings e = effective(s);
    for (auto& channel : keys)
        for (int note = 0; note < 128; ++note) {
            auto& k = channel[(size_t) note];
            if (!k.held) continue;
            const Voiced next = voice(note, e);
            auto has = [](const Voiced& v, int m) {
                for (int i = 0; i < v.n; ++i) if (v.note[(size_t) i] == m) return true;
                return false;
            };
            for (int i = 0; i < k.out.n; ++i)
                if (!has(next, k.out.note[(size_t) i])) stop(offset, k.outChannel, k.out.note[(size_t) i], out);
            for (int i = 0; i < next.n; ++i)
                if (!has(k.out, next.note[(size_t) i]))
                    start(offset, k.outChannel, next.note[(size_t) i], k.velocity, next.added[(size_t) i], s.addedLevel, out);
            k.out = next;
        }
}

void Router::releaseAll(int offset, OutList& out) {
    for (auto& channel : keys) for (auto& k : channel) release(k, offset, out);
    for (auto& ch : switches) ch.fill(false);
}

void Router::reset() {
    for (auto& channel : keys) for (auto& k : channel) k = {};
    for (auto& c : count) c.fill(0);
    for (auto& ch : switches) ch.fill(false);
}

int Router::outputsFor(int channel, int note, const Settings&, std::array<int, kMaxChord>& notes, int& outChannel) const {
    if (channel < 1 || channel > 16 || note < 0 || note > 127) return 0;
    const auto& k = keys[(size_t) channel - 1][(size_t) note];
    if (!k.held) return 0;
    for (int i = 0; i < k.out.n; ++i) notes[(size_t) i] = k.out.note[(size_t) i];
    outChannel = k.outChannel;
    return k.out.n;
}

void Router::heldInput(std::array<uint64_t, 2>& m) const {
    m = { 0, 0 };
    for (const auto& channel : keys)
        for (int n = 0; n < 128; ++n) if (channel[(size_t) n].held) m[(size_t) (n / 64)] |= 1ull << (n % 64);
}

void Router::heldOutput(std::array<uint64_t, 2>& m) const {
    m = { 0, 0 };
    for (const auto& channel : count)
        for (int n = 0; n < 128; ++n) if (channel[(size_t) n] > 0) m[(size_t) (n / 64)] |= 1ull << (n % 64);
}

} // namespace kk
