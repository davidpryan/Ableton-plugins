#include "Player.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace pp {

int snapSteps(int snap) { static const int s[] = { 16, 8, 4, 2, 1 }; return s[std::clamp(snap, 0, 4)]; }

void loadSet(Pattern& p, int set, int root) {
    p.s.set = std::clamp(set, 0, emptySetIndex());
    p.s.setRoot = ((root % 12) + 12) % 12;
    p.pads = buildSet(p.s.set, p.s.setRoot);
}

void changeRoot(Pattern& p, int root) {
    root = ((root % 12) + 12) % 12;
    int delta = (root - p.s.setRoot + 12) % 12;
    if (delta > 6) delta -= 12;
    bool anyEdited = false;
    for (const auto& c : p.pads) anyEdited = anyEdited || c.edited;
    // Untouched sets are rebuilt so repeated changes never drift up or down the keyboard.
    auto fresh = buildSet(p.s.set, root);
    for (int i = 0; i < kPads; ++i) {
        auto& c = p.pads[(size_t) i];
        if (!anyEdited) c = fresh[(size_t) i];
        else if (!c.empty()) c.transpose(delta);
    }
    p.s.setRoot = root;
}

void removeEvent(Pattern& p, int index) {
    if (index < 0 || index >= p.numEvents) return;
    for (int i = index; i < p.numEvents - 1; ++i) p.ev[(size_t) i] = p.ev[(size_t) i + 1];
    --p.numEvents;
}

static bool insertSorted(Pattern& p, const Event& e) {
    if (p.numEvents >= kMaxEvents) return false;
    int i = p.numEvents;
    while (i > 0 && p.ev[(size_t) i - 1].start > e.start) { p.ev[(size_t) i] = p.ev[(size_t) i - 1]; --i; }
    p.ev[(size_t) i] = e;
    ++p.numEvents;
    return true;
}

bool addEvent(Pattern& p, int start, int len, int pad, int vel) {
    const int limit = kMaxBars * kBarSteps;
    start = std::clamp(start, 0, limit - 1);
    len = std::clamp(len, 1, limit - start);
    const int end = start + len;
    for (int i = p.numEvents - 1; i >= 0; --i) {
        Event& e = p.ev[(size_t) i];
        const int eEnd = e.start + e.len;
        if (eEnd <= start || e.start >= end) continue;
        if (e.start < start) {                         // keep the head, and a tail if we land in the middle
            const Event tail { end, eEnd - end, e.pad, e.vel };
            e.len = start - e.start;
            if (tail.len > 0) insertSorted(p, tail);
        } else if (eEnd > end) { e.len = eEnd - end; e.start = end; }
        else removeEvent(p, i);
    }
    return insertSorted(p, { start, len, std::clamp(pad, 0, kPads - 1), std::clamp(vel, -100, 100) });
}

int eventAt(const Pattern& p, int step) {
    for (int i = 0; i < p.numEvents; ++i)
        if (step >= p.ev[(size_t) i].start && step < p.ev[(size_t) i].start + p.ev[(size_t) i].len) return i;
    return -1;
}

void copyBars(Pattern& p, int fromBar, int toBar, int count) {
    if (fromBar == toBar) return;
    const Pattern src = p;
    const int from = fromBar * kBarSteps, to = toBar * kBarSteps, len = count * kBarSteps;
    for (int i = p.numEvents - 1; i >= 0; --i) {
        const Event e = p.ev[(size_t) i];
        if (e.start >= to && e.start < to + len) removeEvent(p, i);
    }
    for (int i = 0; i < src.numEvents; ++i) {
        const Event& e = src.ev[(size_t) i];
        if (e.start >= from && e.start < from + len && e.start - from + to < kMaxBars * kBarSteps)
            addEvent(p, e.start - from + to, std::min(e.len, from + len - e.start), e.pad, e.vel);
    }
}

std::vector<int> encode(const Pattern& p) {
    const auto& s = p.s;
    std::vector<int> v { 1, s.set, s.setRoot, s.bars, s.snap, s.shuffle, s.velMode, s.velAmount, s.humanVel, s.humanTime,
                         s.bassMode, s.bassBelow, s.addRoot, s.inversion, s.spread, s.lead, s.rangeLo, s.rangeHi };
    for (const auto& c : p.pads) {
        v.push_back(c.n); v.push_back(c.root); v.push_back(c.edited ? 1 : 0);
        for (int i = 0; i < c.n; ++i) { v.push_back(c.note[(size_t) i]); v.push_back(c.vel[(size_t) i]); }
    }
    v.push_back(p.numEvents);
    for (int i = 0; i < p.numEvents; ++i) {
        const auto& e = p.ev[(size_t) i];
        v.insert(v.end(), { e.start, e.len, e.pad, e.vel });
    }
    return v;
}

bool decode(Pattern& p, const std::vector<int>& v) {
    size_t at = 0;
    bool ok = true;
    auto next = [&](int lo, int hi) {
        if (at >= v.size()) { ok = false; return lo; }
        return std::clamp(v[at++], lo, hi);
    };
    if (next(0, 100) != 1) return false;
    Pattern q;
    auto& s = q.s;
    s.set = next(0, emptySetIndex()); s.setRoot = next(0, 11); s.bars = next(1, kMaxBars); s.snap = next(0, 4);
    s.shuffle = next(50, 75); s.velMode = next(0, 1); s.velAmount = next(-64, 64); s.humanVel = next(0, 100);
    s.humanTime = next(0, 100); s.bassMode = next(0, 2); s.bassBelow = next(0, 127); s.addRoot = next(0, 3);
    s.inversion = next(-3, 3); s.spread = next(0, 3); s.lead = next(0, 1); s.rangeLo = next(0, 127); s.rangeHi = next(0, 127);
    for (auto& c : q.pads) {
        const int n = next(0, kMaxNotes);
        c.root = next(0, 11);
        c.edited = next(0, 1) != 0;
        for (int i = 0; i < n; ++i) { const int m = next(0, 127); c.add(m, next(1, 127)); }
    }
    const int ne = next(0, kMaxEvents);
    for (int i = 0; i < ne && ok; ++i) {
        const int st = next(0, kMaxBars * kBarSteps - 1), len = next(1, kMaxBars * kBarSteps), pad = next(0, kPads - 1), vel = next(-100, 100);
        addEvent(q, st, len, pad, vel);
    }
    if (ok) p = q;
    return ok;
}

namespace {
void invert(std::vector<int>& n, int steps) {
    for (; steps > 0 && n.size() > 1; --steps) { n.front() += 12; std::sort(n.begin(), n.end()); }
    for (; steps < 0 && n.size() > 1; ++steps) { n.back() -= 12; std::sort(n.begin(), n.end()); }
}
}

Chord voiceChord(const Pattern& p, int pad, const Chord& previous, int octave) {
    Chord out;
    if (pad < 0 || pad >= kPads || p.pads[(size_t) pad].empty()) return out;
    const Chord& c = p.pads[(size_t) pad];
    const Settings& s = p.s;
    out.root = c.root;
    out.edited = c.edited;

    std::vector<std::pair<int, int>> notes;              // midi, velocity
    for (int i = 0; i < c.n; ++i) notes.push_back({ c.note[(size_t) i], c.vel[(size_t) i] });

    // A detached bass note stays put; inversion, spread and voice leading act on the chord above it.
    const bool hasBass = notes.size() > 2 && notes[1].first - notes[0].first > 7;
    const size_t first = hasBass ? 1 : 0;
    std::vector<int> upper;
    for (size_t i = first; i < notes.size(); ++i) upper.push_back(notes[i].first);
    invert(upper, s.inversion);
    if (s.spread == 1 && upper.size() > 2) upper[upper.size() - 2] -= 12;
    if (s.spread == 2 && upper.size() > 3) upper[upper.size() - 3] -= 12;
    if (s.spread == 3) for (size_t i = 1; i < upper.size(); i += 2) upper[i] += 12;
    std::sort(upper.begin(), upper.end());

    if (s.lead != 0 && !previous.empty()) {
        std::vector<int> best = upper;
        int bestCost = 1 << 30;
        const size_t pFirst = previous.n > 2 && previous.note[1] - previous.note[0] > 7 ? 1 : 0;
        for (int k = -4; k <= 4; ++k) {
            auto t = upper;
            invert(t, k);
            int cost = std::abs(k);                      // prefer the written voicing on a tie
            auto nearest = [](int m, const auto& begin, size_t count) {
                int d = 127;
                for (size_t j = 0; j < count; ++j) d = std::min(d, std::abs(m - (int) begin[j]));
                return d;
            };
            const size_t pCount = (size_t) previous.n - pFirst;
            for (int m : t) cost += 4 * nearest(m - 12 * octave, previous.note.data() + pFirst, pCount);
            for (size_t j = 0; j < pCount; ++j) cost += 4 * nearest(previous.note[pFirst + j] - 12 * octave, t.data(), t.size());
            if (cost < bestCost) { bestCost = cost; best = t; }
        }
        upper = best;
    }

    std::vector<std::pair<int, int>> v;
    if (hasBass) v.push_back(notes[0]);
    for (size_t i = 0; i < upper.size(); ++i) v.push_back({ upper[i], notes[std::min(first + i, notes.size() - 1)].second });
    std::sort(v.begin(), v.end());

    if (s.bassMode == 1 && v.size() > 1 && v[1].first - v[0].first > 7) v.erase(v.begin());
    if (s.bassMode == 2) v.erase(std::remove_if(v.begin(), v.end(), [&](const auto& x) { return x.first < s.bassBelow; }), v.end());
    if (!v.empty() && s.addRoot != 0) {
        const int lo = v.front().first, hi = v.back().first;
        if (s.addRoot == 1 || s.addRoot == 3) v.push_back({ hi + 1 + ((c.root - (hi + 1)) % 12 + 12) % 12, 90 });
        if (s.addRoot == 2 || s.addRoot == 3) v.push_back({ lo - 1 - (((lo - 1) - c.root) % 12 + 12) % 12, 96 });
        std::sort(v.begin(), v.end());
    }

    const int lo = s.rangeLo, hi = std::max(s.rangeHi, s.rangeLo + 11);
    for (auto& [m, vel] : v) {
        while (m < lo) m += 12;
        while (m > hi) m -= 12;
        out.add(m + 12 * octave, vel);                   // add() drops notes pushed off the keyboard
    }
    return out;
}

// ---------------------------------------------------------------------------------------------
void Player::prepare(double sampleRate) { sr = sampleRate; reset(); }

void Player::reset() {
    numHeld = numPending = 0;
    for (auto& c : count) c.fill(0);
    last = {};
    clock = 0; pos = -1.0;
    active = seqPad = liveHeld = -1;
    seqId = lastBar = -1;
}

float Player::random() {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (float) (rng % 2001u) / 1000.f - 1.f;
}

void Player::noteOn(uint8_t note, uint8_t channel, uint8_t vel, uint8_t src, int offset, EventList& out) {
    if (numHeld >= (int) held.size()) return;
    auto& n = count[(size_t) (channel - 1)][note];
    if (n > 0) out.push({ offset, false, note, 0, channel });     // retrigger a shared note
    out.push({ offset, true, note, vel, channel });
    ++n;
    held[(size_t) numHeld++] = { note, channel, src };
}

void Player::flush(int upTo, EventList& out) {
    int i = 0;
    while (i < numPending) {
        const Pending p = pending[(size_t) i];
        if (p.at < clock + upTo) {
            noteOn(p.note, p.channel, p.vel, p.src, (int) std::max<long long>(0, p.at - clock), out);
            for (int j = i; j < numPending - 1; ++j) pending[(size_t) j] = pending[(size_t) j + 1];
            --numPending;
        } else ++i;
    }
}

void Player::stop(Source src, int offset, EventList& out) {
    flush(offset, out);
    int w = 0;
    for (int i = 0; i < numPending; ++i) if (pending[(size_t) i].src != src) pending[(size_t) w++] = pending[(size_t) i];
    numPending = w;
    w = 0;
    for (int i = 0; i < numHeld; ++i) {
        const Held h = held[(size_t) i];
        if (h.src != src) { held[(size_t) w++] = h; continue; }
        auto& n = count[(size_t) (h.channel - 1)][h.note];
        if (n > 0 && --n == 0) out.push({ offset, false, h.note, 0, h.channel });
    }
    numHeld = w;
}

void Player::start(const Pattern& p, const Globals& g, Source src, int pad, int extraVel, int inVelocity, int offset, EventList& out) {
    stop(src, offset, out);
    const Chord c = voiceChord(p, pad, last, g.octave);
    if (c.empty()) return;
    last = c;
    const auto& s = p.s;
    auto send = [&](int note, int vel, int channel) {
        float v = (float) ((s.velMode == 1 ? 100 : vel) + s.velAmount + g.velocity + extraVel);
        if (inVelocity > 0) v *= (float) inVelocity / 100.f;
        v += random() * 0.25f * (float) s.humanVel;
        const auto vv = (uint8_t) std::clamp((int) std::lround(v), 1, 127);
        const int delay = s.humanTime > 0 ? (int) (std::abs(random()) * 0.0004 * s.humanTime * sr) : 0;   // up to 40 ms
        if (delay > 0 && numPending < (int) pending.size())
            pending[(size_t) numPending++] = { clock + offset + delay, (uint8_t) note, vv, (uint8_t) channel, (uint8_t) src };
        else noteOn((uint8_t) note, (uint8_t) channel, vv, (uint8_t) src, offset, out);
    };
    for (int i = 0; i < c.n; ++i) send(c.note[(size_t) i], c.vel[(size_t) i], std::clamp(g.channel, 1, 16));
    if (g.rootOut) send(std::clamp(12 * (g.rootOctave + 2) + c.root, 0, 127), c.vel[0], std::clamp(g.rootChannel, 1, 16));
}

void Player::allOff(int offset, EventList& out) {
    stop(Seq, offset, out);
    stop(Live, offset, out);
    seqId = -1; seqPad = liveHeld = -1;
}

void Player::stopSequence(int offset, EventList& out) {
    stop(Seq, offset, out);
    seqId = -1; seqPad = -1; lastBar = -1;
}

void Player::liveOn(const Bank& bank, const Globals& g, int pad, int inVelocity, int offset, EventList& out) {
    if (pad < 0 || pad >= kPads) return;
    // A pad played by hand takes over from the timeline until the timeline reaches its next chord.
    stop(Seq, offset, out);
    const int pi = active >= 0 ? active : std::clamp(g.pattern, 0, kPatterns - 1);
    liveHeld = pad;
    start(bank[(size_t) pi], g, Live, pad, 0, inVelocity, offset, out);
}

void Player::liveOff(int offset, EventList& out) {
    stop(Live, offset, out);
    liveHeld = -1;
}

void Player::sequence(const Bank& bank, const Globals& g, double ppq, double bps, int from, int to, bool running, EventList& out) {
    const int want = std::clamp(g.pattern, 0, kPatterns - 1);
    if (!running || bps <= 0.0) {
        if (seqId >= 0 || pos >= 0.0) stopSequence(from, out);
        active = want; pos = -1.0;
        flush(to, out);
        return;
    }
    if (active < 0 || g.switchMode == 0) active = want;
    const double sps = bps * 4.0;                        // sixteenths per sample
    const double origin = ppq * 4.0;
    int cur = from;
    while (cur < to) {
        const double x = origin + cur * sps + 1.0e-7;
        const long long bar = (long long) std::floor(x / kBarSteps);
        if (bar != lastBar) { if (lastBar >= 0 || active < 0) active = want; lastBar = bar; }
        const Pattern& p = bank[(size_t) active];
        const int length = std::clamp(p.s.bars, 1, kMaxBars) * kBarSteps;
        const long long loop = (long long) std::floor(x / length);
        const double local = x - (double) loop * length;
        const double swing = (std::clamp(p.s.shuffle, 50, 75) - 50) / 50.0;
        auto swung = [swing](int step) { return (double) step + ((step & 1) ? swing : 0.0); };

        double next = std::min((double) length, (std::floor(x / kBarSteps) + 1.0) * kBarSteps - (double) loop * length);
        int found = -1;
        for (int i = 0; i < p.numEvents; ++i) {
            const auto& e = p.ev[(size_t) i];
            if (e.start >= length) break;
            const double a = swung(e.start), b = swung(std::min(length, e.start + e.len));
            if (local >= a && local < b) found = i;
            if (a > local) next = std::min(next, a);
            if (b > local) next = std::min(next, b);
        }
        if (cur == from) pos = local;

        const long long id = found < 0 ? -1
            : ((loop * (kMaxBars * kBarSteps) + p.ev[(size_t) found].start) * kPads + p.ev[(size_t) found].pad) * kPatterns + active;
        if (id != seqId) {
            stop(Seq, cur, out);
            seqId = id;
            seqPad = -1;
            if (found >= 0) {
                const auto& e = p.ev[(size_t) found];
                seqPad = e.pad;
                if (liveHeld < 0) start(p, g, Seq, e.pad, e.vel, 0, cur, out);
            }
        }
        const double boundary = (double) loop * length + next;
        cur = std::max(cur + 1, (int) std::min((double) to, std::ceil((boundary - origin) / sps - 1.0e-6)));
    }
    flush(to, out);
}

void Player::endBlock(int numSamples, EventList& out) {
    flush(numSamples, out);
    clock += numSamples;
}

} // namespace pp
