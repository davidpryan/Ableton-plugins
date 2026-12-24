#include "StackEngine.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace ss {
namespace {

struct Rate { const char* name; double beats; };
const Rate kRates[kNumRates] = {
    { "1/4", 1.0 }, { "3/16", 0.75 }, { "1/4T", 2.0 / 3.0 }, { "1/8", 0.5 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 },
    { "1/16T", 1.0 / 6.0 }, { "1/32", 0.125 }, { "1/32T", 1.0 / 12.0 }, { "1/64", 0.0625 }, { "1/128", 0.03125 },
    { "1/2", 2.0 }, { "1 bar", 4.0 } };

struct Scale { const char* name; int n; int s[12]; };
const Scale kScales[kNumScales] = {
    { "Major", 7, { 0,2,4,5,7,9,11 } },          { "Natural Minor", 7, { 0,2,3,5,7,8,10 } },
    { "Harmonic Minor", 7, { 0,2,3,5,7,8,11 } }, { "Melodic Minor", 7, { 0,2,3,5,7,9,11 } },
    { "Dorian", 7, { 0,2,3,5,7,9,10 } },         { "Phrygian", 7, { 0,1,3,5,7,8,10 } },
    { "Lydian", 7, { 0,2,4,6,7,9,11 } },         { "Mixolydian", 7, { 0,2,4,5,7,9,10 } },
    { "Locrian", 7, { 0,1,3,5,6,8,10 } },        { "Phrygian Dominant", 7, { 0,1,4,5,7,8,10 } },
    { "Major Pentatonic", 5, { 0,2,4,7,9 } },    { "Minor Pentatonic", 5, { 0,3,5,7,10 } },
    { "Blues", 6, { 0,3,5,6,7,10 } },            { "Whole Tone", 6, { 0,2,4,6,8,10 } },
    { "Diminished", 8, { 0,2,3,5,6,8,9,11 } },   { "Augmented", 6, { 0,3,4,7,8,11 } },
    { "Hungarian Minor", 7, { 0,2,3,6,7,8,11 } },{ "Double Harmonic", 7, { 0,1,4,5,7,8,11 } },
    { "Hirajoshi", 5, { 0,2,3,7,8 } },           { "In Sen", 5, { 0,1,5,7,10 } },
    { "Chromatic", 12, { 0,1,2,3,4,5,6,7,8,9,10,11 } } };

const Scale& sc(int i) { return kScales[std::min(kNumScales - 1, std::max(0, i))]; }
int clampi(int v, int lo, int hi) { return std::min(hi, std::max(lo, v)); }
int mod(int a, int b) { const int r = a % b; return r < 0 ? r + b : r; }
int floorDiv(int a, int b) { return (a - mod(a, b)) / b; }

uint32_t hashu(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x85EBCA6Bu + (a << 6));
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= c * 0x297A2D39u; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}
double unit(uint32_t h) { return (double) (h >> 8) / 16777216.0; }

// Scale-degree number of a note (snapping down), counted from MIDI note 0's key root.
int degreeOf(int note, int root, const Scale& s) {
    const int rel = note - root;
    const int oct = floorDiv(rel, 12);
    const int pc = rel - oct * 12;
    int d = 0;
    for (int i = 0; i < s.n; ++i) if (s.s[i] <= pc) d = i;
    return oct * s.n + d;
}
int noteOfDegree(int degree, int root, const Scale& s) {
    return root + floorDiv(degree, s.n) * 12 + s.s[mod(degree, s.n)];
}
}

double rateBeats(int r) { return kRates[clampi(r, 0, kNumRates - 1)].beats; }
const char* rateName(int r) { return kRates[clampi(r, 0, kNumRates - 1)].name; }
const char* scaleName(int s) { return sc(s).name; }
const char* noteName(int pc) {
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[mod(pc, 12)];
}
const char* directionName(int d) {
    static const char* n[] = { "Forward", "Reverse", "Ping-pong", "Pendulum", "Random", "Wander" };
    return n[clampi(d, 0, kNumDirections - 1)];
}
const char* arpName(int a) {
    static const char* n[] = { "Chord", "Arp up", "Arp down", "Arp up-down", "Arp random", "Arp as entered" };
    return n[clampi(a, 0, kNumArps - 1)];
}
const char* strumName(int s) {
    static const char* n[] = { "No strum", "Strum up", "Strum down", "Strum random" };
    return n[clampi(s, 0, kNumStrums - 1)];
}
const char* chanceName(int c) {
    static const char* n[] = { "Always", "90%", "75%", "50%", "25%", "10%",
                               "1 of 2", "2 of 2", "1 of 3", "3 of 3", "1 of 4", "4 of 4" };
    return n[clampi(c, 0, kNumChances - 1)];
}
const char* switchName(int s) {
    static const char* n[] = { "Stay", "Next", "Random", "A-B / C-D", "A A A B" };
    return n[clampi(s, 0, kNumSwitches - 1)];
}
const char* shapeName(int s) {
    static const char* n[] = { "Single", "Octaves", "Fifth", "Triad", "Seventh", "Ninth",
                               "Sus2", "Sus4", "Sixth", "Quartal", "Shell", "Spread" };
    return n[clampi(s, 0, kNumShapes - 1)];
}

// ---- Step ----
bool Step::has(int note) const {
    for (int i = 0; i < count; ++i) if (notes[(size_t) i] == note) return true;
    return false;
}
bool Step::add(int note) {
    if (note < 0 || note > 127 || count >= kMaxNotes || has(note)) return false;
    notes[(size_t) count++] = (uint8_t) note;
    return true;
}
bool Step::remove(int note) {
    for (int i = 0; i < count; ++i)
        if (notes[(size_t) i] == note) {
            for (int j = i; j < count - 1; ++j) notes[(size_t) j] = notes[(size_t) j + 1];
            --count;
            return true;
        }
    return false;
}

// ---- pitch ----
bool inScale(int note, int root, int scale) {
    const auto& s = sc(scale);
    const int pc = mod(note - root, 12);
    for (int i = 0; i < s.n; ++i) if (s.s[i] == pc) return true;
    return false;
}
int snapToScale(int note, int root, int scale) {
    for (int d = 0; d < 12; ++d) {
        if (note - d >= 0 && inScale(note - d, root, scale)) return note - d;
        if (note + d <= 127 && inScale(note + d, root, scale)) return note + d;
    }
    return note;
}
int moveInScale(int note, int degrees, int root, int scale) {
    const auto& s = sc(scale);
    const int d = degreeOf(note, root, s);
    const int chroma = note - noteOfDegree(d, root, s);      // keeps out-of-key notes out of key by the same amount
    return clampi(noteOfDegree(d + degrees, root, s) + chroma, 0, 127);
}
int degreeNote(int degree, int root, int scale, int base) {
    const auto& s = sc(scale);
    return clampi(base + root + floorDiv(degree, s.n) * 12 + s.s[mod(degree, s.n)], 0, 127);
}
int shiftedNote(int note, const Settings& st, int root, int scale) {
    int n = note;
    if (st.keyShift != 0) {
        if (st.keyShiftInScale) {
            const auto& s = sc(scale);
            const int home = 60 + root;
            n = moveInScale(n, degreeOf(home + st.keyShift, root, s) - degreeOf(home, root, s), root, scale);
        } else n += st.keyShift;
    }
    return clampi(n + st.transpose, 0, 127);
}

// ---- order ----
int cycleLength(int len, int dir) {
    len = clampi(len, 1, kMaxSteps);
    if (dir == PingPong) return len > 1 ? 2 * len - 2 : 1;
    if (dir == Pendulum) return 2 * len;
    return len;
}
int stepIndexFor(int dir, int len, int p, int64_t k, uint32_t seed) {
    len = clampi(len, 1, kMaxSteps);
    p = mod(p, cycleLength(len, dir));
    switch (dir) {
        case Reverse:     return len - 1 - p;
        case PingPong:    return p < len ? p : 2 * len - 2 - p;
        case Pendulum:    return p < len ? p : 2 * len - 1 - p;
        case RandomOrder: return (int) (hashu(seed, (uint32_t) k, 11u) % (uint32_t) len);
        case Wander:      return mod(p + (int) (hashu(seed, (uint32_t) k, 13u) % 3u) - 1, len);
        default:          return p;
    }
}
int variationFor(int mode, int base, int64_t cycle, uint32_t seed) {
    base = clampi(base, 0, kVariations - 1);
    const int c = (int) (cycle < 0 ? 0 : cycle % 1000000);
    switch (mode) {
        case SwitchNext:   return (base + c) % kVariations;
        case SwitchRandom: return (int) (hashu(seed, (uint32_t) c, 17u) % (uint32_t) kVariations);
        case SwitchPairs:  return (base / 2) * 2 + c % 2;
        case SwitchAAAB:   return c % 4 == 3 ? (base + 1) % kVariations : base;
        default:           return base;
    }
}

// ---- editing ----
void applyShape(Step& step, int shape, int rootNote, int keyRoot, int scale) {
    // degree offsets above the lowest note
    static const int off[kNumShapes][6] = {
        { 0, -99 }, { 0, 100, -99 }, { 0, 4, -99 }, { 0, 2, 4, -99 }, { 0, 2, 4, 6, -99 }, { 0, 2, 4, 6, 8, -99 },
        { 0, 1, 4, -99 }, { 0, 3, 4, -99 }, { 0, 2, 4, 5, -99 }, { 0, 3, 6, 9, -99 }, { 0, 2, 6, -99 },
        { 0, 4, 9, 13, -99 } };
    shape = clampi(shape, 0, kNumShapes - 1);
    step.clearNotes();
    for (int i = 0; i < 6 && off[shape][i] != -99; ++i) {
        if (off[shape][i] == 100) step.add(clampi(rootNote + 12, 0, 127));
        else step.add(off[shape][i] == 0 ? rootNote : moveInScale(rootNote, off[shape][i], keyRoot, scale));
    }
}
void randomize(Variation& v, int keyRoot, int scale, int low, uint32_t seed, bool props) {
    const auto& s = sc(scale);
    const int base = degreeOf(snapToScale(clampi(low, 0, 100), keyRoot, scale), keyRoot, s);
    for (int i = 0; i < v.length; ++i) {
        auto& st = v.steps[(size_t) i];
        const auto r = [&](uint32_t salt) { return unit(hashu(seed, (uint32_t) i, salt)); };
        st = Step();
        if (r(1) < 0.3 && i != 0) continue;
        const int d = base + (int) (r(2) * s.n * 2);
        st.add(clampi(noteOfDegree(d, keyRoot, s), 0, 127));
        const int extra = r(3) < 0.55 ? 0 : (r(3) < 0.8 ? 1 : 2);
        for (int x = 1; x <= extra; ++x) st.add(clampi(noteOfDegree(d + 2 * x, keyRoot, s), 0, 127));
        st.velocity = (uint8_t) (70 + (int) (r(4) * 50));
        if (props) {
            st.gate = (uint16_t) (30 + (int) (r(5) * 90));
            st.repeats = (uint8_t) (r(6) < 0.85 ? 1 : 2 + (int) (r(7) * 3));
            st.chance = (uint8_t) (r(8) < 0.8 ? 0 : 1 + (int) (r(9) * 5));
            st.arp = (uint8_t) (st.count > 1 && r(10) < 0.2 ? 1 + (int) (r(11) * 4) : 0);
            st.strum = (uint8_t) (st.count > 1 && r(12) < 0.2 ? 1 + (int) (r(13) * 2) : 0);
        }
    }
}
void alterPitches(Variation& v, int keyRoot, int scale, uint32_t seed) {
    for (int i = 0; i < v.length; ++i) {
        auto& st = v.steps[(size_t) i];
        if (st.count == 0) continue;
        const uint32_t h = hashu(seed, (uint32_t) i, 23u);
        const int move = (int) (h % 5u) - 2;
        Step out = st;
        out.clearNotes();
        for (int n = 0; n < st.count; ++n) out.add(moveInScale(st.notes[(size_t) n], move, keyRoot, scale));
        st = out;
    }
}
void rotate(Variation& v, int by) {
    const int len = clampi(v.length, 1, kMaxSteps);
    std::rotate(v.steps.begin(), v.steps.begin() + mod(-by, len), v.steps.begin() + len);
}
void transposeSteps(Variation& v, int amount, bool inKey, int keyRoot, int scale) {
    for (auto& st : v.steps) {
        Step out = st;
        out.clearNotes();
        for (int n = 0; n < st.count; ++n) {
            const int note = st.notes[(size_t) n];
            out.add(inKey ? moveInScale(note, amount, keyRoot, scale) : clampi(note + amount, 0, 127));
        }
        st = out;
    }
}
void snapVariation(Variation& v, int keyRoot, int scale) {
    for (auto& st : v.steps) {
        Step out = st;
        out.clearNotes();
        for (int n = 0; n < st.count; ++n) out.add(snapToScale(st.notes[(size_t) n], keyRoot, scale));
        st = out;
    }
}

// ---- recording ----
void Recorder::reset() { held = 0; extension = 0; down.fill(false); }
void Recorder::advance(Variation& v, int by) { cursor = mod(cursor + by, clampi(v.length, 1, kMaxSteps)); }

void Recorder::stepNoteOn(Variation& v, int note, int velocity) {
    if (note < 0 || note > 127 || down[(size_t) note]) return;
    cursor = mod(cursor, v.length);
    auto& st = v.steps[(size_t) cursor];
    if (held == 0) { st.clearNotes(); st.tie = false; st.velocity = (uint8_t) clampi(velocity, 1, 127); extension = 0; }
    st.add(note);
    down[(size_t) note] = true;
    ++held;
}
void Recorder::stepNoteOff(Variation& v, int note) {
    if (note < 0 || note > 127 || !down[(size_t) note]) return;
    down[(size_t) note] = false;
    if (--held == 0) { advance(v, 1 + extension); extension = 0; }
}
void Recorder::rest(Variation& v) {
    if (held > 0) return;
    cursor = mod(cursor, v.length);
    v.steps[(size_t) cursor].clearNotes();
    v.steps[(size_t) cursor].tie = false;
    advance(v, 1);
}
void Recorder::tie(Variation& v) {
    cursor = mod(cursor, v.length);
    if (held > 0) {
        if (extension + 1 >= v.length) return;
        ++extension;
        auto& st = v.steps[(size_t) mod(cursor + extension, v.length)];
        st.clearNotes();
        st.tie = true;
    } else {
        v.steps[(size_t) cursor].clearNotes();
        v.steps[(size_t) cursor].tie = true;
        advance(v, 1);
    }
}
void Recorder::liveNoteOn(Variation& v, int index, double position, int note, int velocity) {
    if (note < 0 || note > 127 || index < 0 || index >= kMaxSteps) return;
    auto& st = v.steps[(size_t) index];
    if (st.count == 0) st.velocity = (uint8_t) clampi(velocity, 1, 127);
    st.tie = false;
    st.add(note);
    down[(size_t) note] = true;
    liveIndex[(size_t) note] = index;
    liveStart[(size_t) note] = position;
}
void Recorder::liveNoteOff(Variation& v, double position, int note) {
    if (note < 0 || note > 127 || !down[(size_t) note]) return;
    down[(size_t) note] = false;
    double len = position - liveStart[(size_t) note];
    if (len < 0) len += v.length;
    v.steps[(size_t) liveIndex[(size_t) note]].gate = (uint16_t) clampi((int) std::lround(len * 100.0), 10, 1600);
}

// ---- playback ----
void Sequencer::reset() {
    numPending = 0; numPoints = 0; numSounding = 0; started = false;
    for (auto& c : sounding) c.fill(false);
    for (auto& l : lanes) l = LaneState();
}

void Sequencer::stop(EventList& out, int offset) {
    for (int c = 0; c < 16; ++c)
        for (int n = 0; n < 128; ++n)
            if (sounding[(size_t) c][(size_t) n]) out.add(Event::NoteOff, offset, c + 1, n, 0);
    for (auto& l : lanes) {
        if (l.lastSent < 0) continue;
        if (l.target == LaneBend) out.add(Event::Bend, offset, l.channel, 0, 8192);
        if (l.target == LanePressure) out.add(Event::Pressure, offset, l.channel, 0, 0);
    }
    reset();
}

void Sequencer::push(double on, double off, int note, int velocity, int channel) {
    if (numPending < kPending) pending[(size_t) numPending++] = Pending { on, off, note, velocity, channel };
}

void Sequencer::generate(const Bank& bank, const Settings& s, int64_t k, double blockStart) {
    const double len = rateBeats(s.rate);
    const int wantPattern = clampi(s.pattern, 0, kPatterns - 1);
    auto varOf = [&](int pat, int var) -> const Variation& {
        return bank.patterns[(size_t) pat].vars[(size_t) var];
    };

    if (!started) {
        started = true;
        curPattern = wantPattern;
        const auto& base = varOf(curPattern, clampi(s.variation, 0, kVariations - 1));
        const int cl = cycleLength(base.length, base.direction);
        cycle = k / cl;
        cycleStart = prevCycleStart = cycle * cl;
        curVariation = variationFor(s.autoSwitch, s.variation, cycle, s.seed);
    } else {
        const auto& v = varOf(curPattern, curVariation);
        if (k - cycleStart >= cycleLength(v.length, v.direction)) {      // switches happen on the loop boundary
            prevCycleStart = cycleStart;
            cycleStart = k;
            ++cycle;
            curPattern = wantPattern;
            curVariation = variationFor(s.autoSwitch, s.variation, cycle, s.seed);
        }
    }

    const Pattern& pat = bank.patterns[(size_t) curPattern];
    const Variation& v = pat.vars[(size_t) curVariation];
    const int cl = cycleLength(v.length, v.direction);
    const int pos = (int) (k - cycleStart);
    const int index = stepIndexFor(v.direction, v.length, pos, k, s.seed);
    const Step& st = v.steps[(size_t) index];

    const double swing = (k & 1) ? s.swing * len * 0.5 : 0.0;
    const double grid = (double) k * len + swing;
    const double human = s.humanTiming > 0.0 ? (unit(hashu(s.seed, (uint32_t) k, 3u)) - 0.5) * s.humanTiming * len * 0.3 : 0.0;
    const double t = std::max(blockStart, grid + (double) st.nudge / 100.0 * len + human);

    for (int i = 0; i < kLanes; ++i) {
        const auto& l = pat.lanes[(size_t) i];
        if (l.target == LaneOff || st.lane[(size_t) i] < 0 || numPoints >= kLanePoints) continue;
        points[(size_t) numPoints++] = LanePoint { t, len * clampi(l.lag, 0, 100) / 100.0, i, l.target, l.cc,
                                                   s.channel, (double) st.lane[(size_t) i] };
    }

    if (st.tie || st.muted || st.count == 0) return;

    // chance
    if (st.chance >= 6) {
        static const int m[6] = { 1, 2, 1, 3, 1, 4 }, n[6] = { 2, 2, 3, 3, 4, 4 };
        const int c = std::min((int) st.chance, kNumChances - 1) - 6;
        if ((int) (cycle % n[c]) != m[c] - 1) return;
        if (s.density < 1.0 && unit(hashu(s.seed, (uint32_t) k, 5u)) >= s.density) return;
    } else {
        static const double pc[6] = { 1.0, 0.9, 0.75, 0.5, 0.25, 0.1 };
        if (unit(hashu(s.seed, (uint32_t) k, 5u)) >= pc[st.chance] * s.density) return;
    }

    // ties: following tie steps (in playing order) lengthen this one
    int extend = 0;
    for (int j = 1; j < cl; ++j) {
        const int p = (pos + j) % cl;
        if (!v.steps[(size_t) stepIndexFor(v.direction, v.length, p, k + j, s.seed)].tie) break;
        ++extend;
    }

    const double gate = std::max(0.05, (double) st.gate / 100.0 * s.gateScale);
    const int repeats = clampi(st.repeats, 1, 16);

    int notes[kMaxNotes];
    int n = st.count;
    for (int i = 0; i < n; ++i) notes[i] = shiftedNote(st.notes[(size_t) i], s, pat.root, pat.scale);

    int velocity = (int) std::lround(st.velocity * s.velocityScale);
    if (s.humanVelocity > 0.0)
        velocity += (int) std::lround((unit(hashu(s.seed, (uint32_t) k, 7u)) - 0.5) * s.humanVelocity * 60.0);
    velocity = clampi(velocity, 1, 127);

    int seq[kMaxNotes * 2];
    int sn = 0;
    if (st.arp != ArpOff) {
        for (int i = 0; i < n; ++i) seq[sn++] = notes[i];
        if (st.arp == ArpUp || st.arp == ArpUpDown || st.arp == ArpRandom) std::sort(seq, seq + sn);
        if (st.arp == ArpDown) std::sort(seq, seq + sn, [](int a, int b) { return a > b; });
        if (st.arp == ArpUpDown) for (int i = n - 2; i > 0; --i) seq[sn++] = seq[i];
    } else if (st.strum != StrumOff) {
        std::sort(notes, notes + n);
        if (st.strum == StrumDown) std::reverse(notes, notes + n);
        if (st.strum == StrumRandom)
            for (int i = n - 1; i > 0; --i) std::swap(notes[i], notes[hashu(s.seed, (uint32_t) k, 31u + (uint32_t) i) % (uint32_t) (i + 1)]);
    }

    // With repeats (or an arpeggio) the step's whole span is cut into equal slices.
    const int slices = st.arp != ArpOff && repeats == 1 ? std::max(1, sn) : repeats;
    const double span = (extend + std::max(1.0, gate)) * len;
    for (int r = 0; r < slices; ++r) {
        double on = t, off;
        if (slices == 1) off = t + (extend + gate) * len;
        else {
            const double slice = span / slices;
            on = t + r * slice;
            off = on + slice * std::min(1.0, gate);
        }
        if (s.legato) off = slices == 1 ? t + (extend + std::max(1.0, gate) + 0.02) * len : on + span / slices * 1.02;

        if (st.arp != ArpOff) {
            const int pick = st.arp == ArpRandom ? (int) (hashu(s.seed, (uint32_t) k, 41u + (uint32_t) r) % (uint32_t) sn)
                                                 : r % sn;
            push(on, off, seq[pick], velocity, s.channel);
        } else {
            const double spread = st.strum != StrumOff && n > 1
                                      ? (off - on) * 0.6 * clampi(st.strumAmount, 0, 100) / 100.0 / (n - 1) : 0.0;
            for (int i = 0; i < n; ++i) push(on + i * spread, off, notes[i], velocity, s.channel);
        }
    }
}

void Sequencer::emitLanes(double beat, int offset, EventList& out) {
    for (auto& l : lanes) {
        if (!l.active) continue;
        double v = l.to;
        if (l.duration > 0.0 && beat < l.start + l.duration)
            v = l.from + (l.to - l.from) * std::max(0.0, (beat - l.start) / l.duration);
        int iv;
        if (l.target == LaneBend) iv = clampi((int) std::lround(8192.0 + (v - 64.0) * (8191.0 / 63.0)), 0, 16383);
        else iv = clampi((int) std::lround(v), 0, 127);
        if (iv == l.lastSent) continue;
        l.lastSent = iv;
        if (l.target == LaneBend) out.add(Event::Bend, offset, l.channel, 0, iv);
        else if (l.target == LanePressure) out.add(Event::Pressure, offset, l.channel, 0, iv);
        else out.add(Event::Control, offset, l.channel, l.cc, iv);
    }
}

void Sequencer::process(const Bank& bank, const Settings& s, double start, double bps, int numSamples, EventList& out) {
    if (numSamples <= 0 || bps <= 0.0) return;
    const double len = rateBeats(s.rate);
    const double end = start + numSamples * bps;

    // a block that begins just after a grid line (start of play, loop wrap) still gets that step
    if (!started) nextStep = (int64_t) std::ceil((start - std::min(0.02, len * 0.25)) / len - 1.0e-6);
    // the rate was changed while running: pick up at the next step of the new grid
    else if (std::abs((double) nextStep * len - start) > 2.5 * std::max(len, 0.25)) {
        const int64_t k = (int64_t) std::ceil(start / len - 1.0e-6);
        cycleStart += k - nextStep;
        nextStep = k;
    }
    // generate half a step early so negative nudges land on time
    while ((double) nextStep * len - 0.5 * len < end) generate(bank, s, nextStep++, start);

    auto offsetOf = [&](double beat) { return clampi((int) std::floor((beat - start) / bps + 1.0e-6), 0, numSamples - 1); };

    // lanes are sampled on a fine grid so lag glides smoothly
    const int chunk = 64;
    int laneSample = 0;
    auto runLanes = [&](int upTo) {
        for (; laneSample <= upTo; laneSample += chunk) {
            const double b = start + laneSample * bps;
            for (int i = 0; i < numPoints;) {
                const auto p = points[(size_t) i];
                if (p.time <= b + 1.0e-9) {
                    auto& l = lanes[(size_t) p.lane];
                    double current = l.to;
                    if (l.active && l.duration > 0.0 && p.time < l.start + l.duration)
                        current = l.from + (l.to - l.from) * std::max(0.0, (p.time - l.start) / l.duration);
                    const bool same = l.active && l.target == p.target && l.cc == p.cc;
                    l.from = same ? current : p.value;
                    l.to = p.value; l.start = p.time; l.duration = p.duration;
                    if (!same) l.lastSent = -1;
                    l.target = p.target; l.cc = p.cc; l.channel = p.channel; l.active = true;
                    for (int j = i; j < numPoints - 1; ++j) points[(size_t) j] = points[(size_t) j + 1];
                    --numPoints;
                } else ++i;
            }
            emitLanes(b, std::min(laneSample, numSamples - 1), out);
        }
    };

    for (;;) {
        // earliest note-off and note-on inside this block
        double offTime = end; int offC = -1, offN = -1;
        if (numSounding > 0)
            for (int c = 0; c < 16; ++c)
                for (int n = 0; n < 128; ++n)
                    if (sounding[(size_t) c][(size_t) n] && offAt[(size_t) c][(size_t) n] < offTime) {
                        offTime = offAt[(size_t) c][(size_t) n]; offC = c; offN = n;
                    }
        double onTime = end; int on = -1;
        for (int i = 0; i < numPending; ++i)
            if (pending[(size_t) i].on < onTime) { onTime = pending[(size_t) i].on; on = i; }

        if (offC >= 0 && (on < 0 || offTime <= onTime)) {
            const int o = offsetOf(offTime);
            runLanes(o);
            out.add(Event::NoteOff, o, offC + 1, offN, 0);
            sounding[(size_t) offC][(size_t) offN] = false;
            --numSounding;
        } else if (on >= 0) {
            const Pending p = pending[(size_t) on];
            for (int j = on; j < numPending - 1; ++j) pending[(size_t) j] = pending[(size_t) j + 1];
            --numPending;
            const int o = offsetOf(p.on);
            runLanes(o);
            const auto c = (size_t) clampi(p.channel - 1, 0, 15);
            const auto n = (size_t) p.note;
            if (sounding[c][n]) out.add(Event::NoteOff, o, (int) c + 1, p.note, 0);
            else { sounding[c][n] = true; ++numSounding; }
            out.add(Event::NoteOn, o, (int) c + 1, p.note, p.velocity);
            offAt[c][n] = std::max(p.off, p.on + bps);
        } else break;
    }
    runLanes(numSamples - 1);
}

int Sequencer::indexAt(const Settings& s, const Variation& v, double beat, double* positionInCycle) const {
    if (!started) return -1;
    const double len = rateBeats(s.rate);
    const int cl = cycleLength(v.length, v.direction);
    double p = beat / len - (double) cycleStart;
    if (p < 0) p = beat / len - (double) prevCycleStart;
    p = std::fmod(p, (double) cl);
    if (p < 0) p += cl;
    if (positionInCycle != nullptr) *positionInCycle = p;
    const int whole = std::min(cl - 1, (int) p);
    const int64_t k = (int64_t) std::floor(beat / len);
    return stepIndexFor(v.direction, v.length, whole, k, s.seed);
}

// ---- export ----
std::vector<uint8_t> exportMidi(const Bank& bank, const Settings& settings, int loops, double bpm) {
    constexpr int tpq = 960;
    Settings s = settings;
    const auto& pat = bank.patterns[(size_t) clampi(s.pattern, 0, kPatterns - 1)];
    int64_t steps = 0;
    for (int c = 0; c < std::max(1, loops); ++c) {
        const auto& v = pat.vars[(size_t) variationFor(s.autoSwitch, s.variation, c, s.seed)];
        steps += cycleLength(v.length, v.direction);
    }
    const double len = rateBeats(s.rate), total = (double) steps * len;
    const int64_t endTick = (int64_t) std::llround(total * tpq);

    struct Msg { int64_t tick; int order; uint8_t a, b, c; int size; };
    std::vector<Msg> msgs;
    auto seq = std::vector<Sequencer>(1);
    auto ev = std::vector<EventList>(1);
    seq[0].reset();
    const double bps = 1.0 / tpq;       // one "sample" per tick
    for (int64_t tick = 0; tick < endTick; tick += 120) {
        const int n = (int) std::min<int64_t>(120, endTick - tick);
        ev[0].clear();
        seq[0].process(bank, s, (double) tick * bps, bps, n, ev[0]);
        for (int i = 0; i < ev[0].n; ++i) {
            const auto& e = ev[0].e[(size_t) i];
            const auto ch = (uint8_t) (e.channel - 1);
            const int64_t t = tick + e.offset;
            if (e.type == Event::NoteOn) msgs.push_back({ t, 1, (uint8_t) (0x90 | ch), (uint8_t) e.data1, (uint8_t) e.value, 3 });
            else if (e.type == Event::NoteOff) msgs.push_back({ t, 0, (uint8_t) (0x80 | ch), (uint8_t) e.data1, 0, 3 });
            else if (e.type == Event::Control) msgs.push_back({ t, 0, (uint8_t) (0xB0 | ch), (uint8_t) e.data1, (uint8_t) e.value, 3 });
            else if (e.type == Event::Pressure) msgs.push_back({ t, 0, (uint8_t) (0xD0 | ch), (uint8_t) e.value, 0, 2 });
            else msgs.push_back({ t, 0, (uint8_t) (0xE0 | ch), (uint8_t) (e.value & 127), (uint8_t) (e.value >> 7), 3 });
        }
    }
    // close anything still sounding at the loop end
    ev[0].clear();
    seq[0].stop(ev[0], 0);
    for (int i = 0; i < ev[0].n; ++i) {
        const auto& e = ev[0].e[(size_t) i];
        if (e.type == Event::NoteOff) msgs.push_back({ endTick, 0, (uint8_t) (0x80 | (e.channel - 1)), (uint8_t) e.data1, 0, 3 });
    }

    std::vector<uint8_t> trk;
    auto var = [&](uint32_t v) {
        uint8_t buf[5]; int n = 0;
        buf[n++] = (uint8_t) (v & 0x7F);
        while ((v >>= 7) != 0) buf[n++] = (uint8_t) ((v & 0x7F) | 0x80);
        while (n > 0) trk.push_back(buf[--n]);
    };
    const uint32_t us = (uint32_t) std::llround(60000000.0 / std::max(20.0, bpm));
    var(0); for (uint8_t b : { (uint8_t) 0xFF, (uint8_t) 0x51, (uint8_t) 3, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us }) trk.push_back(b);
    int64_t last = 0;
    for (const auto& m : msgs) {
        const int64_t t = std::max(last, std::min(m.tick, endTick));
        var((uint32_t) (t - last));
        last = t;
        trk.push_back(m.a); trk.push_back(m.b);
        if (m.size == 3) trk.push_back(m.c);
    }
    var((uint32_t) std::max<int64_t>(0, endTick - last));
    trk.push_back(0xFF); trk.push_back(0x2F); trk.push_back(0);

    std::vector<uint8_t> out = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, (uint8_t) (tpq >> 8), (uint8_t) (tpq & 255), 'M','T','r','k' };
    const uint32_t n = (uint32_t) trk.size();
    for (int sh = 24; sh >= 0; sh -= 8) out.push_back((uint8_t) (n >> sh));
    out.insert(out.end(), trk.begin(), trk.end());
    return out;
}

// ---- text form ----
// P root scale / L lane target cc lag / V var length direction / S var index vel gate rep chance arp strum amt nudge l0 l1 tie mute notes...
std::string writePattern(const Pattern& p) {
    std::ostringstream o;
    o << "P " << p.root << ' ' << p.scale << '\n';
    for (int i = 0; i < kLanes; ++i)
        o << "L " << i << ' ' << p.lanes[(size_t) i].target << ' ' << p.lanes[(size_t) i].cc << ' ' << p.lanes[(size_t) i].lag << '\n';
    const Step empty;
    for (int v = 0; v < kVariations; ++v) {
        const auto& var = p.vars[(size_t) v];
        o << "V " << v << ' ' << var.length << ' ' << var.direction << '\n';
        for (int i = 0; i < kMaxSteps; ++i) {
            const auto& s = var.steps[(size_t) i];
            if (s.count == 0 && !s.tie && !s.muted && s.velocity == empty.velocity && s.gate == empty.gate
                && s.repeats == 1 && s.chance == 0 && s.arp == 0 && s.strum == 0 && s.nudge == 0
                && s.lane[0] < 0 && s.lane[1] < 0) continue;
            o << "S " << v << ' ' << i << ' ' << (int) s.velocity << ' ' << s.gate << ' ' << (int) s.repeats << ' '
              << (int) s.chance << ' ' << (int) s.arp << ' ' << (int) s.strum << ' ' << (int) s.strumAmount << ' '
              << (int) s.nudge << ' ' << s.lane[0] << ' ' << s.lane[1] << ' ' << (s.tie ? 1 : 0) << ' ' << (s.muted ? 1 : 0);
            for (int n = 0; n < s.count; ++n) o << ' ' << (int) s.notes[(size_t) n];
            o << '\n';
        }
    }
    return o.str();
}

bool readPattern(const std::string& text, Pattern& out) {
    Pattern p;
    std::istringstream in(text);
    std::string line;
    bool any = false;
    while (std::getline(in, line)) {
        std::istringstream l(line);
        std::string tag;
        l >> tag;
        if (tag == "P") {
            int r = 0, s = 0;
            if (l >> r >> s) { p.root = clampi(r, 0, 11); p.scale = clampi(s, 0, kNumScales - 1); any = true; }
        } else if (tag == "L") {
            int i = 0, t = 0, cc = 0, lag = 0;
            if (l >> i >> t >> cc >> lag && i >= 0 && i < kLanes)
                p.lanes[(size_t) i] = Lane { clampi(t, 0, kNumLaneTargets - 1), clampi(cc, 0, 119), clampi(lag, 0, 100) };
        } else if (tag == "V") {
            int v = 0, len = 0, dir = 0;
            if (l >> v >> len >> dir && v >= 0 && v < kVariations) {
                p.vars[(size_t) v].length = clampi(len, 1, kMaxSteps);
                p.vars[(size_t) v].direction = clampi(dir, 0, kNumDirections - 1);
            }
        } else if (tag == "S") {
            int v, i, vel, gate, rep, ch, arp, strum, amt, nudge, l0, l1, tie, mute;
            if (l >> v >> i >> vel >> gate >> rep >> ch >> arp >> strum >> amt >> nudge >> l0 >> l1 >> tie >> mute
                && v >= 0 && v < kVariations && i >= 0 && i < kMaxSteps) {
                Step s;
                s.velocity = (uint8_t) clampi(vel, 1, 127);
                s.gate = (uint16_t) clampi(gate, 5, 1600);
                s.repeats = (uint8_t) clampi(rep, 1, 16);
                s.chance = (uint8_t) clampi(ch, 0, kNumChances - 1);
                s.arp = (uint8_t) clampi(arp, 0, kNumArps - 1);
                s.strum = (uint8_t) clampi(strum, 0, kNumStrums - 1);
                s.strumAmount = (uint8_t) clampi(amt, 0, 100);
                s.nudge = (int8_t) clampi(nudge, -50, 50);
                s.lane = { { (int16_t) clampi(l0, -1, 127), (int16_t) clampi(l1, -1, 127) } };
                s.tie = tie != 0;
                s.muted = mute != 0;
                int n;
                while (l >> n) s.add(n);
                p.vars[(size_t) v].steps[(size_t) i] = s;
            }
        }
    }
    if (any) out = p;
    return any;
}

std::string writeBank(const Bank& b) {
    std::string s;
    for (int i = 0; i < kPatterns; ++i) s += "B " + std::to_string(i) + "\n" + writePattern(b.patterns[(size_t) i]);
    return s;
}
bool readBank(const std::string& text, Bank& b) {
    std::istringstream in(text);
    std::string line, chunk;
    int cur = -1;
    bool any = false;
    auto flush = [&] {
        if (cur >= 0 && cur < kPatterns) any = readPattern(chunk, b.patterns[(size_t) cur]) || any;
        chunk.clear();
    };
    while (std::getline(in, line)) {
        if (line.size() > 2 && line[0] == 'B' && line[1] == ' ') { flush(); cur = std::atoi(line.c_str() + 2); }
        else chunk += line + "\n";
    }
    flush();
    return any;
}

Variation parseRiff(const char* riff, int keyRoot, int scale) {
    Variation v;
    std::istringstream in(riff);
    std::string tok;
    int i = 0;
    while (in >> tok && i < kMaxSteps) {
        Step& s = v.steps[(size_t) i++];
        std::istringstream parts(tok);
        std::string part;
        std::getline(parts, part, '/');
        if (part == "~") s.tie = true;
        else if (part != ".") {
            std::istringstream notes(part);
            std::string d;
            while (std::getline(notes, d, ',')) s.add(degreeNote(std::atoi(d.c_str()), keyRoot, scale));
        }
        while (std::getline(parts, part, '/')) {
            if (part.size() < 2) continue;
            const int val = std::atoi(part.c_str() + 1);
            switch (part[0]) {
                case 'v': s.velocity = (uint8_t) clampi(val, 1, 127); break;
                case 'g': s.gate = (uint16_t) clampi(val, 5, 1600); break;
                case 'r': s.repeats = (uint8_t) clampi(val, 1, 16); break;
                case 'c': s.chance = (uint8_t) clampi(val, 0, kNumChances - 1); break;
                case 'a': s.arp = (uint8_t) clampi(val, 0, kNumArps - 1); break;
                case 's': s.strum = (uint8_t) clampi(val, 0, kNumStrums - 1); break;
                case 'n': s.nudge = (int8_t) clampi(val, -50, 50); break;
                case 'x': s.lane[0] = (int16_t) clampi(val, 0, 127); break;
                case 'y': s.lane[1] = (int16_t) clampi(val, 0, 127); break;
                default: break;
            }
        }
    }
    v.length = std::max(1, i);
    return v;
}

} // namespace ss
