#include "MutatorEngine.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace rm {
namespace {
const char* const kRateNames[kNumRates] = { "1/1", "1/2", "1/4", "3/16", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };
const int kRateTicks[kNumRates] = { 3840, 1920, 960, 720, 640, 480, 320, 240, 160, 120, 60 };
const char* const kScaleNames[kNumScales] = { "Off (chromatic)", "Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian",
                                              "Harmonic minor", "Melodic minor", "Major pentatonic", "Minor pentatonic", "Blues" };
constexpr int mask(std::initializer_list<int> notes) { int m = 0; for (int n : notes) m |= 1 << n; return m; }
const int kScaleMask[kNumScales] = {
    0xfff, mask({0,2,4,5,7,9,11}), mask({0,2,3,5,7,8,10}), mask({0,2,3,5,7,9,10}), mask({0,1,3,5,7,8,10}),
    mask({0,2,4,6,7,9,11}), mask({0,2,4,5,7,9,10}), mask({0,2,3,5,7,8,11}), mask({0,2,3,5,7,9,11}),
    mask({0,2,4,7,9}), mask({0,3,5,7,10}), mask({0,3,5,6,7,10}) };

// A repeatable random number in [0, 1) for one decision. Each decision has its own value, so turning an
// amount up adds changes without reshuffling the ones already there.
uint32_t hashOf(uint32_t seed, uint32_t salt, uint32_t index) {
    uint32_t x = seed * 0x9E3779B1u ^ salt * 0x85EBCA77u ^ index * 0xC2B2AE3Du;
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}
double rnd(uint32_t seed, uint32_t salt, uint32_t index) { return (double) hashOf(seed, salt, index) / 4294967296.0; }

enum Salt { sDrop = 1, sAdd, sAddPitch, sOrderA, sRhythm, sRhythmKind, sRhythmDir, sPitch, sPitchSize, sPitchDir,
            sOct, sOctDir, sLen, sLenKind, sAcc, sAccKind, sRand1, sRand2 };

bool anchored(const Note& n, int anchor, int firstStart, int beatTicks) {
    if (anchor == AnchorNone) return false;
    if (anchor == AnchorFirst) return n.start == firstStart;
    return n.start % beatTicks == 0;
}
bool startsNear(const NoteList& l, int tick, int slack) {
    for (int i = 0; i < l.n; ++i) if (std::abs(l.note[(size_t) i].start - tick) < slack) return true;
    return false;
}
// move "steps" notes up or down the scale
int scaleMove(int pitch, int degrees, int root, int scale) {
    int p = snapToScale(pitch, root, scale);
    const int dir = degrees < 0 ? -1 : 1;
    for (int k = 0; k < std::abs(degrees); ++k)
        do p += dir; while (p > 0 && p < 127 && !inScale(p, root, scale));
    return std::clamp(p, 0, 127);
}
}

const char* rateName(int r) { return kRateNames[std::clamp(r, 0, kNumRates - 1)]; }
int rateTicks(int r) { return kRateTicks[std::clamp(r, 0, kNumRates - 1)]; }
const char* scaleName(int s) { return kScaleNames[std::clamp(s, 0, kNumScales - 1)]; }
const char* noteName(int pc) {
    static const char* const n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((pc % 12) + 12) % 12];
}
bool inScale(int pitch, int root, int scale) {
    return (kScaleMask[std::clamp(scale, 0, kNumScales - 1)] >> (((pitch - root) % 12 + 12) % 12)) & 1;
}
int snapToScale(int pitch, int root, int scale) {
    for (int d = 0; d < 7; ++d) {
        if (pitch - d >= 0 && inScale(pitch - d, root, scale)) return pitch - d;
        if (pitch + d <= 127 && inScale(pitch + d, root, scale)) return pitch + d;
    }
    return pitch;
}
void detectKey(const NoteList& l, int& root, int& scale) {
    if (l.n == 0) return;
    double best = -1e18;
    const int lowest = std::min_element(l.note.begin(), l.note.begin() + l.n,
                                        [](const Note& a, const Note& b) { return a.pitch < b.pitch; })->pitch;
    for (int s : { 1, 2, 3, 6, 4, 5, 7 })
        for (int r = 0; r < 12; ++r) {
            double score = 0;
            for (int i = 0; i < l.n; ++i) {
                const auto& n = l.note[(size_t) i];
                score += inScale(n.pitch, r, s) ? 1.0 : -3.0;
                if ((n.pitch - r + 120) % 12 == 0) score += n.start == l.note[0].start ? 1.0 : 0.35;
                if ((n.pitch - r + 120) % 12 == 7) score += 0.1;
            }
            if ((lowest - r + 120) % 12 == 0) score += 0.6;
            if (s <= 2) score += 0.2;               // prefer plain major and minor
            if (score > best) { best = score; root = r; scale = s; }
        }
}

void tidy(NoteList& l, int loop) {
    for (int i = l.n - 1; i >= 0; --i) {
        auto& n = l.note[(size_t) i];
        if (n.start < 0 || n.start >= loop) { l.removeAt(i); continue; }
        n.length = std::clamp(n.length, 1, loop);
        n.pitch = std::clamp(n.pitch, 0, 127);
        n.velocity = std::clamp(n.velocity, 1, 127);
    }
    // insertion sort: stable and allocation free
    for (int i = 1; i < l.n; ++i) {
        const Note x = l.note[(size_t) i];
        int j = i - 1;
        for (; j >= 0 && (l.note[(size_t) j].start > x.start
                          || (l.note[(size_t) j].start == x.start && l.note[(size_t) j].pitch > x.pitch)); --j)
            l.note[(size_t) j + 1] = l.note[(size_t) j];
        l.note[(size_t) j + 1] = x;
    }
    for (int i = 0; i < l.n; ++i)
        for (int j = i + 1; j < l.n;) {
            auto& a = l.note[(size_t) i];
            const auto& b = l.note[(size_t) j];
            if (b.pitch != a.pitch) { ++j; continue; }
            if (b.start == a.start) { a.length = std::max(a.length, b.length); l.removeAt(j); continue; }
            a.length = std::min(a.length, b.start - a.start);
            break;
        }
}

void mutate(const Pattern& p, const Amounts& a, uint32_t seed, NoteList& out) {
    out = p.notes;
    const int step = stepTicks(p), loop = loopTicks(p);
    for (int i = 0; i < out.n; ++i) {
        out.note[(size_t) i].accent = false;
        out.note[(size_t) i].rand1 = (uint8_t) (hashOf(seed, sRand1, (uint32_t) i) & 127);
        out.note[(size_t) i].rand2 = (uint8_t) (hashOf(seed, sRand2, (uint32_t) i) & 127);
    }
    if (!p.mutate || out.n == 0) { tidy(out, loop); return; }
    tidy(out, loop);

    auto amt = [&a](double v) { return std::clamp(v * a.stray, -1.0, 1.0); };
    const double density = amt(a.density), order = amt(a.order), rhythm = amt(a.rhythm), octave = amt(a.octave),
                 pitch = amt(a.pitch), length = amt(a.length), accent = amt(a.accent);
    const int beat = std::max(step, kTicks);
    const int first = out.note[0].start;
    auto safe = [&](const Note& n) { return anchored(n, a.anchor, first, beat); };
    const NoteList source = out;

    // ---- note order: swap what two onsets play, keeping the timing ----
    if (order > 0) {
        int starts[kMaxNotes]; int ng = 0;
        for (int i = 0; i < out.n; ++i)
            if ((ng == 0 || starts[ng - 1] != out.note[(size_t) i].start) && !safe(out.note[(size_t) i]))
                starts[ng++] = out.note[(size_t) i].start;
        for (int i = ng - 1; i > 0; --i)        // seeded shuffle decides the pairs
            std::swap(starts[i], starts[hashOf(seed, sOrderA, (uint32_t) i) % (uint32_t) (i + 1)]);
        const int pairs = ng < 2 ? 0 : (int) std::ceil(order * (ng / 2) - 1e-9);
        for (int k = 0; k < pairs; ++k) {
            const int x = starts[2 * k], y = starts[2 * k + 1];
            for (int i = 0; i < out.n; ++i) {
                auto& n = out.note[(size_t) i];
                if (n.start == x) n.start = -1 - y;         // mark so it is not moved twice
                else if (n.start == y) n.start = -1 - x;
            }
            for (int i = 0; i < out.n; ++i)
                if (out.note[(size_t) i].start < 0) out.note[(size_t) i].start = -1 - out.note[(size_t) i].start;
        }
    }

    // ---- density: thin out, or fill the gaps (split notes when there are none) ----
    if (density < 0) {
        for (int i = out.n - 1; i >= 0; --i)
            if (!safe(out.note[(size_t) i]) && rnd(seed, sDrop, (uint32_t) i) < -density * 0.85) out.removeAt(i);
    } else if (density > 0) {
        for (int s = 0; s < p.steps; ++s) {
            const int t = s * step;
            if (startsNear(source, t, step) || rnd(seed, sAdd, (uint32_t) s) >= density * 0.75) continue;
            const Note* from = &source.note[0];              // borrow from the nearest earlier note
            for (int i = 0; i < source.n; ++i) if (source.note[(size_t) i].start <= t) from = &source.note[(size_t) i];
            Note n = *from;
            const int degrees = (int) (hashOf(seed, sAddPitch, (uint32_t) s) % 5) - 2;
            n.pitch = scaleMove(n.pitch, degrees, a.root, a.scale);
            n.start = t;
            n.length = std::max(1, step * 3 / 4);
            n.velocity = from->velocity * 4 / 5;
            n.rand1 = (uint8_t) (hashOf(seed, sRand1, (uint32_t) (kMaxNotes + s)) & 127);
            n.rand2 = (uint8_t) (hashOf(seed, sRand2, (uint32_t) (kMaxNotes + s)) & 127);
            out.add(n);
        }
        const int count = out.n;
        for (int i = 0; i < count; ++i) {
            auto n = out.note[(size_t) i];
            if (n.length < step || rnd(seed, sAdd, (uint32_t) (1000 + i)) >= (density - 0.4) * 0.8) continue;
            const int half = std::max(1, step / 2);
            out.note[(size_t) i].length = half;
            n.start += half; n.length = half; n.velocity = n.velocity * 3 / 4; n.accent = false;
            if (!startsNear(out, n.start, 1)) out.add(n);
        }
    }

    // ---- rhythm: push, pull, syncopate and ratchet ----
    if (rhythm > 0) {
        const int count = out.n;
        for (int i = 0; i < count; ++i) {
            auto& n = out.note[(size_t) i];
            // chord notes share a decision, so chords stay together
            const auto key = (uint32_t) n.start;
            if (safe(n) || rnd(seed, sRhythm, key) >= rhythm * 0.85) continue;
            const double kind = rnd(seed, sRhythmKind, key) * (0.45 + 0.55 * rhythm);
            const int dir = rnd(seed, sRhythmDir, key) < 0.5 ? -1 : 1;
            if (kind < 0.45) n.start = (n.start + dir * step + loop) % loop;
            else if (kind < 0.65) n.start = (n.start + dir * std::max(1, step / 2) + loop) % loop;
            else if (kind < 0.85) n.start = (n.start + dir * step * 2 + loop * 2) % loop;
            else {
                Note echo = n;
                const int half = std::max(1, std::min(step, n.length) / 2);
                n.length = half;
                echo.start = (n.start + half) % loop; echo.length = half; echo.velocity = n.velocity * 3 / 4;
                out.add(echo);
            }
        }
    }

    // ---- pitch and octave ----
    for (int i = 0; i < out.n; ++i) {
        auto& n = out.note[(size_t) i];
        if (safe(n)) continue;
        const auto u = (uint32_t) i;
        if (pitch > 0 && rnd(seed, sPitch, u) < pitch * 0.85) {
            const int dir = rnd(seed, sPitchDir, u) < 0.5 ? -1 : 1;
            const double size = rnd(seed, sPitchSize, u) * pitch;
            // small amounts move to fifths and neighbours, large amounts leap
            if (size < 0.15) n.pitch += dir * 7;
            else if (a.scale > 0) n.pitch = scaleMove(n.pitch, dir * (1 + (int) ((size - 0.15) * 7.0)), a.root, a.scale);
            else n.pitch += dir * (1 + (int) ((size - 0.15) * 12.0));
        }
        if (octave > 0 && rnd(seed, sOct, u) < octave * 0.8)
            n.pitch += rnd(seed, sOctDir, u) < 0.5 ? -12 : 12;
    }

    // ---- note length ----
    if (length > 0) {
        for (int i = 0; i < out.n; ++i) {
            auto& n = out.note[(size_t) i];
            const auto u = (uint32_t) i;
            if (rnd(seed, sLen, u) >= length) continue;
            const double kind = rnd(seed, sLenKind, u);
            if (kind < 0.25) n.length = std::max(1, n.length / 4);
            else if (kind < 0.5) n.length = std::max(1, n.length / 2);
            else if (kind < 0.7) n.length = n.length * 3 / 2;
            else if (kind < 0.85) n.length = n.length * 2;
            else {                                          // tie over to the next onset
                int next = loop;
                for (int j = 0; j < out.n; ++j)
                    if (out.note[(size_t) j].start > n.start) next = std::min(next, out.note[(size_t) j].start);
                n.length = next - n.start + step / 4;
            }
        }
    }

    // ---- accents: some notes loud, others soft ----
    if (accent > 0) {
        for (int i = 0; i < out.n; ++i) {
            auto& n = out.note[(size_t) i];
            const auto u = (uint32_t) i;
            if (rnd(seed, sAcc, u) >= accent * 0.9) continue;
            if (rnd(seed, sAccKind, u) < 0.45) {
                n.velocity += (int) std::lround((127 - n.velocity) * (0.4 + 0.6 * accent));
                n.accent = true;
            } else n.velocity -= (int) std::lround(n.velocity * 0.65 * accent);
        }
    }

    if (a.scale > 0)
        for (int i = 0; i < out.n; ++i) out.note[(size_t) i].pitch = snapToScale(std::clamp(out.note[(size_t) i].pitch, 0, 127), a.root, a.scale);
    tidy(out, loop);
}

void setRate(Pattern& p, int rate) {
    rate = std::clamp(rate, 0, kNumRates - 1);
    const long long from = rateTicks(p.rate), to = rateTicks(rate);
    for (int i = 0; i < p.notes.n; ++i) {
        auto& n = p.notes.note[(size_t) i];
        n.start = (int) ((n.start * to + from / 2) / from);
        n.length = std::max(1, (int) ((n.length * to + from / 2) / from));
    }
    p.rate = rate;
    tidy(p.notes, loopTicks(p));
}
void rotate(Pattern& p, int steps) {
    const int loop = loopTicks(p), d = ((steps * stepTicks(p)) % loop + loop) % loop;
    for (int i = 0; i < p.notes.n; ++i) p.notes.note[(size_t) i].start = (p.notes.note[(size_t) i].start + d) % loop;
    tidy(p.notes, loop);
}

std::string writeBank(const Bank& b) {
    std::ostringstream o;
    o << "RM1\n";
    for (int s = 0; s < kSlots; ++s) {
        const auto& p = b.slot[(size_t) s];
        o << "P " << s << ' ' << p.rate << ' ' << p.steps << ' ' << p.shuffle << ' ' << (p.mutate ? 1 : 0) << '\n';
        for (int i = 0; i < p.notes.n; ++i) {
            const auto& n = p.notes.note[(size_t) i];
            o << "N " << n.start << ' ' << n.length << ' ' << n.pitch << ' ' << n.velocity << '\n';
        }
    }
    return o.str();
}
bool readBank(const std::string& text, Bank& b) {
    std::istringstream in(text);
    std::string tag;
    if (!(in >> tag) || tag != "RM1") return false;
    b = Bank();
    Pattern* p = nullptr;
    while (in >> tag) {
        if (tag == "P") {
            int s, rate, steps, shuffle, m;
            if (!(in >> s >> rate >> steps >> shuffle >> m) || s < 0 || s >= kSlots) return false;
            p = &b.slot[(size_t) s];
            p->rate = std::clamp(rate, 0, kNumRates - 1);
            p->steps = std::clamp(steps, 1, kMaxSteps);
            p->shuffle = std::clamp(shuffle, 50, 75);
            p->mutate = m != 0;
        } else if (tag == "N") {
            Note n;
            if (!(in >> n.start >> n.length >> n.pitch >> n.velocity) || p == nullptr) return false;
            p->notes.add(n);
        } else return false;
    }
    for (auto& s : b.slot) tidy(s.notes, loopTicks(s));
    return true;
}

// ---- playback ----
void Player::reset() { for (auto& h : held) h.on = false; valid = false; step = -1; }
void Player::stop(EventList& out, int offset) {
    for (auto& h : held)
        if (h.on) { out.add({ Event::NoteOff, offset, h.channel, h.pitch, 0 }); h.on = false; }
    step = -1;
}

void Player::process(const Pattern& p, const Amounts& a, const PlaySettings& s,
                     double beat, double bps, int samples, EventList& out) {
    if (samples <= 0 || bps <= 0) return;
    const double end = beat + samples * bps;
    const int stepT = stepTicks(p), loopT = loopTicks(p);
    const double loopBeats = (double) loopT / kTicks;
    auto offsetOf = [&](double b) { return std::clamp((int) std::floor((b - beat) / bps + 1e-6), 0, samples - 1); };
    auto release = [&](Held& h, int offset) { out.add({ Event::NoteOff, offset, h.channel, h.pitch, 0 }); h.on = false; };

    const double swing = (std::clamp(p.shuffle, 50, 75) - 50) / 50.0 * stepT;
    const int shift = ((s.shift * stepT) % loopT + loopT) % loopT;

    // every loop that overlaps this block
    const auto firstLoop = (long long) std::floor(beat / loopBeats);
    for (long long k = firstLoop; k * loopBeats < end; ++k) {
        const uint32_t seed = s.seed + (s.evolve > 0 && k > 0 ? (uint32_t) (k / s.evolve) : 0u);
        if (!valid || seed != lastSeed) { mutate(p, a, seed, rendered); valid = true; lastSeed = seed; }
        // two passes over the list so notes shifted past the loop end stay in time order
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < rendered.n; ++i) {
                const auto& n = rendered.note[(size_t) i];
                int t = n.start + shift;
                if ((t >= loopT) != (pass == 0)) continue;
                t %= loopT;
                const bool odd = (t / stepT) % 2 == 1;
                const double at = k * loopBeats + (t + (odd ? swing : 0.0)) / kTicks;
                if (at < beat - 1e-9 || at >= end - 1e-9) continue;
                const int offset = offsetOf(at);
                const int channel = n.accent && s.accentChannel > 0 ? s.accentChannel : s.channel;
                const int pitch = std::clamp(n.pitch + s.transpose, 0, 127);
                Held* free = nullptr;
                for (auto& h : held) {
                    if (h.on && (h.off <= at + 1e-9 || (h.pitch == pitch && h.channel == channel)))
                        release(h, std::min(offset, offsetOf(h.off)));
                    if (!h.on && free == nullptr) free = &h;
                }
                if (free == nullptr) { release(held[0], offset); free = &held[0]; }
                const int velocity = std::clamp((int) std::lround(n.velocity * s.velocityScale), 1, 127);
                auto cc = [&](int number, int value) {
                    if (number > 0) out.add({ Event::Control, offset, s.channel, number, s.bipolar ? value / 2 + 32 : value });
                };
                cc(s.cc1, n.rand1);
                cc(s.cc2, n.rand2);
                out.add({ Event::NoteOn, offset, channel, pitch, velocity });
                *free = { true, pitch, channel, at + std::max(0.005, n.length * s.gate / kTicks) };
            }
    }
    for (auto& h : held)
        if (h.on && h.off < end) release(h, offsetOf(h.off));

    double in = std::fmod(beat, loopBeats);
    if (in < 0) in += loopBeats;
    step = std::min(p.steps - 1, (int) (in * kTicks / stepT));
}

// ---- recording ----
void Recorder::reset() { pos = 0; lastStart = -1; down.fill(false); numDown = 0; for (auto& o : open) o.on = false; }

void Recorder::stepOn(Pattern& p, int pitch, int velocity) {
    if (pitch < 0 || pitch > 127 || down[(size_t) pitch] || pos >= kMaxSteps) return;
    if (pos >= p.steps) p.steps = pos + 1;
    const int s = stepTicks(p);
    Note n; n.start = pos * s; n.length = std::max(1, s * 9 / 10); n.pitch = pitch; n.velocity = velocity;
    p.notes.add(n);
    lastStart = n.start;
    down[(size_t) pitch] = true;
    ++numDown;
    tidy(p.notes, loopTicks(p));
}
void Recorder::stepOff(Pattern&, int pitch) {
    if (pitch < 0 || pitch > 127 || !down[(size_t) pitch]) return;
    down[(size_t) pitch] = false;
    if (--numDown == 0) pos = std::min(pos + 1, kMaxSteps);
}
void Recorder::rest(Pattern& p) {
    if (pos >= kMaxSteps) return;
    ++pos;
    if (pos > p.steps) p.steps = pos;
    lastStart = -1;
}
void Recorder::tie(Pattern& p) {
    if (lastStart < 0 || pos >= kMaxSteps) return;
    const int s = stepTicks(p);
    // with keys still down the tie covers the step being entered, otherwise the one after the last step
    const int cover = pos + 1;
    if (cover > p.steps) p.steps = cover;
    for (int i = 0; i < p.notes.n; ++i) {
        auto& n = p.notes.note[(size_t) i];
        if (n.start == lastStart) n.length = cover * s - n.start - s / 10;
    }
    pos = std::min(pos + 1, kMaxSteps);
}
void Recorder::deleteLast(Pattern& p) {
    if (pos <= 0) return;
    --pos;
    const int t = pos * stepTicks(p);
    for (int i = p.notes.n - 1; i >= 0; --i) {
        auto& n = p.notes.note[(size_t) i];
        if (n.start >= t) p.notes.removeAt(i);
        else if (n.start + n.length > t) n.length = std::max(1, t - n.start - stepTicks(p) / 10);
    }
    lastStart = p.notes.n > 0 ? p.notes.note[(size_t) (p.notes.n - 1)].start : -1;
}

void Recorder::liveOn(Pattern& p, int tick, int pitch, int velocity, bool quantise) {
    if (pitch < 0 || pitch > 127) return;
    const int loop = loopTicks(p), s = stepTicks(p);
    if (quantise) tick = ((tick + s / 2) / s) * s;
    tick = ((tick % loop) + loop) % loop;
    for (int i = p.notes.n - 1; i >= 0; --i) {
        const auto& n = p.notes.note[(size_t) i];
        if (n.pitch == pitch && n.start == tick) p.notes.removeAt(i);
    }
    Note n; n.start = tick; n.length = std::max(1, s / 2); n.pitch = pitch; n.velocity = velocity;
    p.notes.add(n);
    open[(size_t) pitch] = { true, tick };
}
void Recorder::liveOff(Pattern& p, int tick, int pitch) {
    if (pitch < 0 || pitch > 127 || !open[(size_t) pitch].on) return;
    const int loop = loopTicks(p), start = open[(size_t) pitch].start;
    open[(size_t) pitch].on = false;
    int length = ((tick - start) % loop + loop) % loop;
    if (length > loop - stepTicks(p) / 2) length = stepTicks(p) / 4;   // released before the quantised start
    for (int i = 0; i < p.notes.n; ++i) {
        auto& n = p.notes.note[(size_t) i];
        if (n.pitch == pitch && n.start == start) n.length = std::max(stepTicks(p) / 4, length);
    }
    tidy(p.notes, loop);
}

} // namespace rm
