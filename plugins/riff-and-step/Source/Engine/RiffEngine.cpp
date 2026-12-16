#include "RiffEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

namespace rs {

// ---------------------------------------------------------------------------------------------
// hashing
uint32_t hash32(uint32_t a, uint32_t b, uint32_t c) {
    uint64_t x = (uint64_t) a * 0x9E3779B97F4A7C15ULL ^ ((uint64_t) b + 0x7F4A7C15ULL) * 0xC2B2AE3D27D4EB4FULL
               ^ ((uint64_t) c + 0x165667B1ULL) * 0x94D049BB133111EBULL;
    x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ULL; x ^= x >> 29; x *= 0x94D049BB133111EBULL; x ^= x >> 32;
    return (uint32_t) x;
}
float hashUni(uint32_t a, uint32_t b, uint32_t c) { return (float) (hash32(a, b, c) & 0xFFFFFF) / 16777216.f; }

// ---------------------------------------------------------------------------------------------
// lanes
static const LaneInfo kLanes[NumLanes] = {
    { "Gate",     "GATE",  0,   2,   1,   "Per step: empty = rest, bar = note, dotted = tie (holds the previous note)." },
    { "Pitch",    "PITCH", -21, 21,  0,   "Scale degree of each step relative to the root (0 = root). Follows the Scale and Root settings." },
    { "Octave",   "OCT",   -3,  3,   0,   "Octave shift per step, from -3 to +3." },
    { "Velocity", "VEL",   1,   127, 100, "Note velocity per step." },
    { "Length",   "LEN",   5,   400, 80,  "Note length as a percentage of the step. Above 100% notes overlap the next step." },
    { "Chance",   "PROB",  0,   100, 100, "Probability that the step plays, per step." },
    { "Ratchet",  "RATCH", 1,   8,   1,   "Repeats of the note inside the step." },
    { "Slide",    "SLIDE", 0,   1,   0,   "Legato: the note overlaps the next one so a synth glides between them." },
    { "CC A",     "CC A",  0,   127, 64,  "Value of the first controller lane (CC number set in the Output panel)." },
    { "CC B",     "CC B",  0,   127, 64,  "Value of the second controller lane (CC number set in the Output panel)." },
};
const LaneInfo& laneInfo(int lane) { return kLanes[std::clamp(lane, 0, (int) NumLanes - 1)]; }

static const char* kDirNames[NumDirections] = { "Forward", "Reverse", "Ping-pong", "Random" };
const char* directionName(int d) { return kDirNames[std::clamp(d, 0, (int) NumDirections - 1)]; }

static const double kSpeeds[kNumSpeeds] = { 0.25, 0.5, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
static const char* kSpeedNames[kNumSpeeds] = { "/4", "/2", "/1.5", "x1", "x1.5", "x2", "x4" };
double laneSpeed(int idx) { return kSpeeds[std::clamp(idx, 0, kNumSpeeds - 1)]; }
const char* laneSpeedName(int idx) { return kSpeedNames[std::clamp(idx, 0, kNumSpeeds - 1)]; }

// ---------------------------------------------------------------------------------------------
// pattern
Pattern::Pattern() {
    for (int l = 0; l < NumLanes; ++l) v[(size_t) l].fill((int16_t) kLanes[l].defV);
    stepLock.fill(false);
    laneLock.fill(false);
    static const int trig[16]  = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1 };
    static const int pitch[16] = { 0, 0, 3, 0, 5, 3, 0, -2, 0, 0, 3, 5, 4, 3, 2, 1 };
    static const int vel[16]   = { 112, 80, 96, 90, 80, 100, 80, 96, 112, 80, 96, 90, 80, 100, 84, 96 };
    for (int i = 0; i < 16; ++i) {
        v[Trig][(size_t) i] = (int16_t) trig[i];
        v[Pitch][(size_t) i] = (int16_t) pitch[i];
        v[Velocity][(size_t) i] = (int16_t) vel[i];
    }
    for (int i = 0; i < kMaxSteps; ++i) {
        v[CcA][(size_t) i] = (int16_t) (64 + (int) std::lround(48.0 * std::sin(i * 0.4)));
        v[CcB][(size_t) i] = (int16_t) (64 + (int) std::lround(40.0 * std::sin(i * 0.25 + 1.0)));
    }
}

void Pattern::set(int lane, int step, int value) {
    if (lane < 0 || lane >= NumLanes || step < 0 || step >= kMaxSteps) return;
    v[(size_t) lane][(size_t) step] = (int16_t) std::clamp(value, kLanes[lane].minV, kLanes[lane].maxV);
}
void Pattern::clearLane(int lane) { fillLane(lane, kLanes[lane].defV); }
void Pattern::fillLane(int lane, int value) {
    value = std::clamp(value, kLanes[lane].minV, kLanes[lane].maxV);
    v[(size_t) lane].fill((int16_t) value);
}
void Pattern::setAllLengths(int len) { for (auto& c : cfg) c.length = std::clamp(len, 1, kMaxSteps); }
void Pattern::rotateLane(int lane, int steps) {
    const int len = std::clamp(cfg[(size_t) lane].length, 1, kMaxSteps);
    auto copy = v[(size_t) lane];
    for (int i = 0; i < len; ++i) {
        int j = (((i + steps) % len) + len) % len;
        v[(size_t) lane][(size_t) j] = copy[(size_t) i];
    }
}
void Pattern::reverseLane(int lane) {
    const int len = std::clamp(cfg[(size_t) lane].length, 1, kMaxSteps);
    std::reverse(v[(size_t) lane].begin(), v[(size_t) lane].begin() + len);
}
void Pattern::doubleLane(int lane) {
    const int len = std::clamp(cfg[(size_t) lane].length, 1, kMaxSteps);
    const int half = (len + 1) / 2;
    for (int i = half; i < len; ++i) v[(size_t) lane][(size_t) i] = v[(size_t) lane][(size_t) (i - half)];
}
bool Pattern::sameCfg(const Pattern& o) const {
    for (int i = 0; i < NumLanes; ++i)
        if (cfg[(size_t) i].length != o.cfg[(size_t) i].length || cfg[(size_t) i].direction != o.cfg[(size_t) i].direction
            || cfg[(size_t) i].speed != o.cfg[(size_t) i].speed) return false;
    return true;
}

std::string Pattern::toString() const {
    std::ostringstream o;
    o << "RS1";
    for (int l = 0; l < NumLanes; ++l) {
        o << ';' << cfg[(size_t) l].length << ',' << cfg[(size_t) l].direction << ',' << cfg[(size_t) l].speed << ','
          << (laneLock[(size_t) l] ? 1 : 0) << ':';
        for (int i = 0; i < kMaxSteps; ++i) o << (i ? " " : "") << v[(size_t) l][(size_t) i];
    }
    o << ";L:";
    for (int i = 0; i < kMaxSteps; ++i) o << (stepLock[(size_t) i] ? '1' : '0');
    return o.str();
}

bool Pattern::fromString(const std::string& str) {
    std::vector<std::string> parts;
    { std::string cur; for (char c : str) { if (c == ';') { parts.push_back(cur); cur.clear(); } else cur += c; } parts.push_back(cur); }
    if (parts.size() != (size_t) NumLanes + 2 || parts[0] != "RS1") return false;
    Pattern t;
    for (int l = 0; l < NumLanes; ++l) {
        const auto& s = parts[(size_t) l + 1];
        const auto colon = s.find(':');
        if (colon == std::string::npos) return false;
        int len, dir, spd, lk; char c1, c2, c3;
        std::istringstream h(s.substr(0, colon));
        if (!(h >> len >> c1 >> dir >> c2 >> spd >> c3 >> lk) || c1 != ',' || c2 != ',' || c3 != ',') return false;
        t.cfg[(size_t) l] = { std::clamp(len, 1, kMaxSteps), std::clamp(dir, 0, (int) NumDirections - 1), std::clamp(spd, 0, kNumSpeeds - 1) };
        t.laneLock[(size_t) l] = lk != 0;
        std::istringstream vs(s.substr(colon + 1));
        for (int i = 0; i < kMaxSteps; ++i) {
            int x; if (!(vs >> x)) return false;
            t.set(l, i, x);
        }
    }
    const auto& ls = parts.back();
    if (ls.size() != (size_t) kMaxSteps + 2 || ls.substr(0, 2) != "L:") return false;
    for (int i = 0; i < kMaxSteps; ++i) t.stepLock[(size_t) i] = ls[(size_t) i + 2] == '1';
    *this = t;
    return true;
}

// ---------------------------------------------------------------------------------------------
// scales
struct ScaleDef { const char* name; int n; int iv[12]; };
static const ScaleDef kScales[kNumScales] = {
    { "Chromatic",        12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    { "Major",             7, { 0, 2, 4, 5, 7, 9, 11 } },
    { "Dorian",            7, { 0, 2, 3, 5, 7, 9, 10 } },
    { "Phrygian",          7, { 0, 1, 3, 5, 7, 8, 10 } },
    { "Lydian",            7, { 0, 2, 4, 6, 7, 9, 11 } },
    { "Natural Minor",     7, { 0, 2, 3, 5, 7, 8, 10 } },
    { "Mixolydian",        7, { 0, 2, 4, 5, 7, 9, 10 } },
    { "Locrian",           7, { 0, 1, 3, 5, 6, 8, 10 } },
    { "Harmonic Minor",    7, { 0, 2, 3, 5, 7, 8, 11 } },
    { "Melodic Minor",     7, { 0, 2, 3, 5, 7, 9, 11 } },
    { "Major Pentatonic",  5, { 0, 2, 4, 7, 9 } },
    { "Minor Pentatonic",  5, { 0, 3, 5, 7, 10 } },
    { "Blues",             6, { 0, 3, 5, 6, 7, 10 } },
    { "Whole Tone",        6, { 0, 2, 4, 6, 8, 10 } },
    { "Diminished",        8, { 0, 2, 3, 5, 6, 8, 9, 11 } },
    { "Phrygian Dominant", 7, { 0, 1, 4, 5, 7, 8, 10 } },
    { "Hungarian Minor",   7, { 0, 2, 3, 6, 7, 8, 11 } },
    { "Double Harmonic",   7, { 0, 1, 4, 5, 7, 8, 11 } },
    { "Hirajoshi",         5, { 0, 2, 3, 7, 8 } },
    { "In-Sen",            5, { 0, 1, 5, 7, 10 } },
    { "Bebop Dominant",    8, { 0, 2, 4, 5, 7, 9, 10, 11 } },
    { "Lydian Dominant",   7, { 0, 2, 4, 6, 7, 9, 10 } },
};
const char* scaleName(int i) { return kScales[std::clamp(i, 0, kNumScales - 1)].name; }
int scaleSize(int i) { return kScales[std::clamp(i, 0, kNumScales - 1)].n; }
int degreeToSemitones(int scaleIdx, int degree) {
    const auto& s = kScales[std::clamp(scaleIdx, 0, kNumScales - 1)];
    int oct = degree >= 0 ? degree / s.n : -((-degree + s.n - 1) / s.n);
    int idx = degree - oct * s.n;
    return s.iv[idx] + 12 * oct;
}
int snapSemitoneToScale(int scaleIdx, int semis) {
    const auto& s = kScales[std::clamp(scaleIdx, 0, kNumScales - 1)];
    int best = semis, bestD = 1000;
    const int base = (semis >= 0 ? semis / 12 : -((-semis + 11) / 12)) * 12;
    for (int o = -12; o <= 12; o += 12)
        for (int k = 0; k < s.n; ++k) {
            const int cand = base + o + s.iv[k];
            const int d = std::abs(cand - semis);
            if (d < bestD || (d == bestD && cand < best)) { bestD = d; best = cand; }
        }
    return best;
}
static const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const char* noteName(int pc) { return kNoteNames[((pc % 12) + 12) % 12]; }

// ---------------------------------------------------------------------------------------------
// timing helpers
double stepBeats(const Settings& s) {
    static const double base[4] = { 1.0, 0.5, 0.25, 0.125 };
    double b = base[std::clamp(s.rate, 0, 3)];
    if (s.feel == 1) b *= 2.0 / 3.0; else if (s.feel == 2) b *= 1.5;
    return b;
}

static int64_t floorMod(int64_t a, int64_t m) { int64_t r = a % m; return r < 0 ? r + m : r; }

int mapLaneIndex(const Pattern& p, int lane, int64_t counter, uint32_t seed) {
    const int len = std::clamp(p.cfg[(size_t) lane].length, 1, kMaxSteps);
    switch (p.cfg[(size_t) lane].direction) {
        case Reverse:  return len - 1 - (int) floorMod(counter, len);
        case PingPong: {
            if (len == 1) return 0;
            const int period = 2 * len - 2;
            const int m = (int) floorMod(counter, period);
            return m < len ? m : period - m;
        }
        case RandomDir: return (int) (hash32(seed, (uint32_t) lane, (uint32_t) counter) % (uint32_t) len);
        default:       return (int) floorMod(counter, len);
    }
}

int64_t laneCounterAt(const Settings& s, const Pattern& p, int lane, double beat) {
    const double ls = stepBeats(s) / laneSpeed(p.cfg[(size_t) lane].speed);
    return (int64_t) std::floor(beat / ls + 1e-9);
}

static int sampleLane(const Settings& s, const Pattern& p, int lane, double beat) {
    const int64_t c = laneCounterAt(s, p, lane, beat);
    return p.v[(size_t) lane][(size_t) mapLaneIndex(p, lane, c, s.seed)];
}

void generateRange(const Settings& s, const Pattern& p, double b0, double b1,
                   std::vector<NoteEvent>& notes, std::vector<CcEvent>& ccs) {
    if (b1 <= b0) return;
    const double sb = stepBeats(s);
    const double trigStep = sb / laneSpeed(p.cfg[Trig].speed);
    const size_t firstNote = notes.size();
    const int64_t k0 = (int64_t) std::floor(b0 / trigStep) - 2, k1 = (int64_t) std::ceil(b1 / trigStep) + 1;
    for (int64_t k = std::max<int64_t>(0, k0); k <= k1; ++k) {
        const double nominal = (double) k * trigStep;
        const double swung = nominal + ((k & 1) ? (double) s.swing * trigStep : 0.0);
        const float hT = hashUni(s.seed, (uint32_t) k, 1u);
        double start = swung + (double) (hT - 0.5f) * 2.0 * (double) s.humanizeTime * 0.12 * trigStep;
        if (start < 0.0) start = 0.0;
        const int tpos = mapLaneIndex(p, Trig, k, s.seed);
        if (p.v[Trig][(size_t) tpos] != 1) continue;
        // lanes are sampled at the nominal (un-swung) time
        const double at = nominal + 1e-7;
        const double chance = (double) sampleLane(s, p, Prob, at) / 100.0 * (double) s.chance;
        if (chance < 1.0 && (double) hashUni(s.seed, (uint32_t) k, 2u) >= chance) continue;
        const int deg = sampleLane(s, p, Pitch, at);
        const int oct = sampleLane(s, p, Octave, at);
        int vel = sampleLane(s, p, Velocity, at);
        const int lenPct = sampleLane(s, p, Length, at);
        const int ratchet = std::clamp(sampleLane(s, p, Ratchet, at), 1, 8);
        const bool slide = sampleLane(s, p, Slide, at) != 0;
        int note = s.baseMidi + s.root + degreeToSemitones(s.scale, deg) + 12 * (oct + s.octaveOffset) + s.transpose;
        note = std::clamp(note, 0, 127);
        vel += (int) std::lround((double) (hashUni(s.seed, (uint32_t) k, 3u) - 0.5f) * 2.0 * (double) s.humanizeVel * 24.0);
        vel = std::clamp(vel, 1, 127);

        int ties = 0;
        if (ratchet == 1)
            while (ties < kMaxSteps - 1 && p.v[Trig][(size_t) mapLaneIndex(p, Trig, k + 1 + ties, s.seed)] == 2) ++ties;
        const double gatePct = (double) lenPct / 100.0 * (double) s.gate;

        for (int r = 0; r < ratchet; ++r) {
            NoteEvent e;
            const double sub = trigStep / ratchet;
            e.start = start + r * sub;
            if (e.start < b0 || e.start >= b1) continue;
            e.note = note;
            e.velocity = r == 0 ? vel : std::clamp((int) std::lround(vel * 0.88), 1, 127);
            e.step = tpos;
            e.slide = slide && r == ratchet - 1;
            double len = ratchet == 1 ? ties * trigStep + trigStep * gatePct : sub * std::min(gatePct, 0.95);
            if (e.slide) len = std::max(len, (ties + 1) * trigStep + 0.04);
            e.length = std::max(0.01, len);
            notes.push_back(e);
        }
    }
    for (size_t i = firstNote + 1; i < notes.size(); ++i) {     // stable insertion sort (no heap buffer, safe on the audio thread)
        const NoteEvent x = notes[i]; size_t j = i;
        while (j > firstNote && x.start < notes[j - 1].start) { notes[j] = notes[j - 1]; --j; }
        notes[j] = x;
    }

    for (int lane : { (int) CcA, (int) CcB }) {
        if (!(lane == CcA ? s.ccAOn : s.ccBOn)) continue;
        const double ls = sb / laneSpeed(p.cfg[(size_t) lane].speed);
        const int64_t c0 = (int64_t) std::floor(b0 / ls) - 1, c1 = (int64_t) std::ceil(b1 / ls) + 1;
        for (int64_t c = std::max<int64_t>(0, c0); c <= c1; ++c) {
            const double st = (double) c * ls;
            if (st < b0 || st >= b1) continue;
            ccs.push_back({ st, lane == CcA ? s.ccANumber : s.ccBNumber,
                            p.v[(size_t) lane][(size_t) mapLaneIndex(p, lane, c, s.seed)] });
        }
    }
}

double patternPeriodBeats(const Settings& s, const Pattern& p) {
    const double sb = stepBeats(s);
    auto g = [](int64_t a, int64_t b) { while (b) { int64_t t = a % b; a = b; b = t; } return a; };
    const int64_t cap = 64 * 7680;
    int64_t l = 1;
    for (int lane = 0; lane < NumLanes; ++lane) {
        const auto& c = p.cfg[(size_t) lane];
        const int period = c.direction == PingPong && c.length > 1 ? 2 * c.length - 2 : c.length;
        const int64_t ticks = std::max<int64_t>(1, (int64_t) std::llround(period * sb / laneSpeed(c.speed) * 7680.0));
        l = l / g(l, ticks) * ticks;
        if (l > cap) return 64.0;
    }
    return (double) l / 7680.0;
}

// ---------------------------------------------------------------------------------------------
// riff generator
static const char* kRiffNames[(int) RiffStyle::Count] = { "Random", "Walk", "Chord Tones", "Motif", "Bass" };
const char* riffStyleName(int i) { return kRiffNames[std::clamp(i, 0, (int) RiffStyle::Count - 1)]; }

static int clampDeg(int d, int lo, int hi) { return std::clamp(d, lo, hi); }

static int walkStep(Rng& rng, const RiffSettings& r, int prev, int lo, int hi) {
    const bool leap = rng.chance(r.leap);
    const int size = leap ? rng.range(2, 5) : rng.range(1, 2);
    const float mid = (float) (lo + hi) * 0.5f;
    float up = 0.5f + r.contour * 0.35f + std::clamp((mid - (float) prev) / (float) std::max(1, hi - lo), -0.5f, 0.5f) * 0.4f;
    up = std::clamp(up, 0.05f, 0.95f);
    int d = prev + (rng.chance(up) ? size : -size);
    if (d > hi) d = hi - (d - hi);
    if (d < lo) d = lo + (lo - d);
    return clampDeg(d, lo, hi);
}

static void rollPitch(Pattern& p, const RiffSettings& r, uint32_t seed) {
    Rng rng(seed);
    int lo = std::min(r.rangeLow, r.rangeHigh), hi = std::max(r.rangeLow, r.rangeHigh);
    lo = std::clamp(lo, -21, 21); hi = std::clamp(hi, -21, 21);
    const int len = std::clamp(p.cfg[Pitch].length, 1, kMaxSteps);
    int prev = clampDeg(0, lo, hi);
    std::vector<int> motif;
    int motifLen = 0;
    if (r.style == (int) RiffStyle::Motif) {
        static const int opts[5] = { 3, 4, 5, 6, 8 };
        motifLen = opts[rng.range(0, 4)];
        motifLen = std::max(2, std::min(motifLen, std::max(2, len / 2)));
        int m = prev;
        for (int i = 0; i < motifLen; ++i) { m = (i == 0) ? clampDeg(rng.range(lo, hi) / 2, lo, hi) : walkStep(rng, r, m, lo, hi); motif.push_back(m); }
    }
    for (int i = 0; i < kMaxSteps; ++i) {
        int d = prev;
        switch ((RiffStyle) r.style) {
            case RiffStyle::Random:
                d = rng.chance(r.repeat) ? prev : rng.range(lo, hi);
                break;
            case RiffStyle::Walk:
                d = rng.chance(r.repeat) ? prev : walkStep(rng, r, prev, lo, hi);
                break;
            case RiffStyle::ChordTones: {
                if (rng.chance(r.repeat)) { d = prev; break; }
                std::vector<int> tones;
                for (int x = lo; x <= hi; ++x) { const int m = ((x % 7) + 7) % 7; if (m == 0 || m == 2 || m == 4) tones.push_back(x); }
                if (tones.empty()) { d = prev; break; }
                int cur = 0, bestDist = 1000;
                for (int t = 0; t < (int) tones.size(); ++t) if (std::abs(tones[(size_t) t] - prev) < bestDist) { bestDist = std::abs(tones[(size_t) t] - prev); cur = t; }
                int nxt = cur + (rng.chance(r.leap) ? rng.range(2, 3) : 1) * (rng.chance(0.5f + r.contour * 0.35f) ? 1 : -1);
                if (nxt >= (int) tones.size()) nxt = (int) tones.size() - 1 - (nxt - (int) tones.size());
                if (nxt < 0) nxt = -nxt;
                d = tones[(size_t) std::clamp(nxt, 0, (int) tones.size() - 1)];
                break;
            }
            case RiffStyle::Motif: {
                const int base = motif[(size_t) (i % motifLen)];
                if (i < motifLen) d = base;
                else if (rng.chance(0.78f)) d = base;
                else d = clampDeg(base + (rng.chance(0.5f) ? 1 : -1) * rng.range(1, 2), lo, hi);
                break;
            }
            case RiffStyle::Bass: {
                static const int pool[8] = { 0, 0, 0, 0, 4, 2, 7, -3 };
                d = rng.chance(r.repeat * 0.5f + 0.3f) ? 0 : pool[rng.range(0, 7)];
                if (rng.chance(r.leap * 0.4f)) d += rng.range(-2, 2);
                d = clampDeg(d, lo, hi);
                break;
            }
            default: break;
        }
        prev = d;
        if (!p.stepLock[(size_t) i]) p.v[Pitch][(size_t) i] = (int16_t) d;
        else prev = p.v[Pitch][(size_t) i];
    }
}

void randomizeLane(Pattern& p, int lane, const RiffSettings& r, const Settings& st) {
    (void) st;
    if (lane < 0 || lane >= NumLanes || p.laneLock[(size_t) lane]) return;
    const uint32_t seed = hash32(r.seed, (uint32_t) lane, 77u);
    Rng rng(seed);
    const int len = std::clamp(p.cfg[(size_t) lane].length, 1, kMaxSteps);
    if (lane == Pitch) { rollPitch(p, r, seed); return; }
    float ccLevel = (float) rng.range(30, 100);
    const float phase = rng.uni();
    for (int i = 0; i < kMaxSteps; ++i) {
        // always consume the same random numbers per step so locking a step does not shift later steps
        const float u1 = rng.uni(), u2 = rng.uni(), u3 = rng.uni();
        const int ri = rng.range(0, 3);
        if (lane == CcA) ccLevel = std::clamp(ccLevel + (u1 - 0.5f) * 44.f, 0.f, 127.f);
        if (p.stepLock[(size_t) i]) continue;
        int val = laneInfo(lane).defV;
        switch (lane) {
            case Trig: {
                float d = r.density * (i % 4 == 0 ? 1.18f : (i % 2 == 0 ? 1.0f : 0.82f));
                const int prevV = i > 0 ? p.v[Trig][(size_t) (i - 1)] : 0;
                if (u1 < std::clamp(d, 0.f, 1.f)) val = 1;
                else val = (prevV != 0 && u2 < r.tie) ? 2 : 0;
                if (i == 0 && r.downbeat) val = 1;
                break;
            }
            case Octave:
                if (u1 < r.octaveJump) val = (u2 < 0.5f + r.contour * 0.3f) ? 1 : -1;
                else val = 0;
                break;
            case Velocity: {
                float vv = (float) r.velBase + (i % 4 == 0 ? 10.f : 0.f);
                if (u1 < r.accent) vv += 24.f;
                vv += (u2 - 0.5f) * 2.f * r.velVar * 34.f;
                val = (int) std::lround(vv);
                break;
            }
            case Length: {
                float pc = 75.f + (u1 - 0.5f) * 2.f * r.lengthVar * 45.f;
                if (u2 < r.lengthVar * 0.18f) pc = 100.f + u3 * 60.f;
                else if (u3 < r.lengthVar * 0.18f) pc = 25.f;
                val = (int) std::lround(pc);
                break;
            }
            case Prob: val = u1 < r.chanceVar ? 30 + (int) (u2 * 60.f) : 100; break;
            case Ratchet: val = u1 < r.ratchet ? (ri == 3 ? 4 : 2 + ri % 2) : 1; break;
            case Slide: val = u1 < r.slide ? 1 : 0; break;
            case CcA: val = (int) std::lround(ccLevel); break;
            case CcB: val = (int) std::lround(64.0 + 58.0 * std::sin(6.2831853 * ((double) i / (double) len + (double) phase))); break;
            default: break;
        }
        p.set(lane, i, val);
    }
}

void generateRiff(Pattern& p, const RiffSettings& r, const Settings& st) {
    const int len = std::clamp(r.length, 1, kMaxSteps);
    for (int l = 0; l < NumLanes; ++l)
        if (!p.laneLock[(size_t) l]) p.cfg[(size_t) l].length = len;
    for (int l = 0; l < NumLanes; ++l) randomizeLane(p, l, r, st);
}

void evolveRiff(Pattern& p, const RiffSettings& r, const Settings& st, float amount) {
    Rng rng(hash32(r.seed, 991u));
    Pattern tmp = p;
    tmp.laneLock.fill(false);
    const int len = std::clamp(p.cfg[Trig].length, 1, kMaxSteps);
    bool any = false;
    for (int i = 0; i < kMaxSteps; ++i) {
        const bool pick = i < len && !p.stepLock[(size_t) i] && rng.chance(amount);
        tmp.stepLock[(size_t) i] = !pick;
        any = any || pick;
    }
    if (!any) return;
    for (int l : { (int) Trig, (int) Pitch, (int) Octave, (int) Velocity, (int) Length }) {
        if (p.laneLock[(size_t) l]) continue;
        randomizeLane(tmp, l, r, st);
        p.v[(size_t) l] = tmp.v[(size_t) l];
    }
}

void applyEuclid(Pattern& p, int pulses, int rotation) {
    if (p.laneLock[Trig]) return;
    const int len = std::clamp(p.cfg[Trig].length, 1, kMaxSteps);
    pulses = std::clamp(pulses, 0, len);
    for (int i = 0; i < len; ++i) {
        const int j = (((i - rotation) % len) + len) % len;     // rotation shifts later
        const bool on = pulses > 0 && ((j * pulses) % len) < pulses;
        if (!p.stepLock[(size_t) i]) p.v[Trig][(size_t) i] = on ? 1 : 0;
    }
}

void quantizePitchLane(Pattern& p, int fromScale, int toScale) {
    for (int i = 0; i < kMaxSteps; ++i) {
        const int semis = degreeToSemitones(fromScale, p.v[Pitch][(size_t) i]);
        const int snapped = snapSemitoneToScale(toScale, semis);
        int best = p.v[Pitch][(size_t) i], bestD = 1000;
        for (int d = -21; d <= 21; ++d) {
            const int dist = std::abs(degreeToSemitones(toScale, d) - snapped);
            if (dist < bestD) { bestD = dist; best = d; }
        }
        p.v[Pitch][(size_t) i] = (int16_t) best;
    }
}

// ---------------------------------------------------------------------------------------------
// scheduler
Scheduler::Scheduler() { pending_.reserve(512); notes_.reserve(512); ccs_.reserve(256); }
void Scheduler::setSettings(const Settings& s) { s_ = s; }
void Scheduler::setPattern(const Pattern& p) { p_ = p; }
void Scheduler::reset() { pending_.clear(); }
void Scheduler::panic(int sampleOffset, std::vector<ScheduledEvent>& out) {
    for (const auto& pd : pending_) { ScheduledEvent e; e.type = ScheduledEvent::NoteOff; e.sampleOffset = sampleOffset; e.a = pd.note; out.push_back(e); }
    pending_.clear();
}

void Scheduler::process(double ppqStart, double bps, int numSamples, bool active, std::vector<ScheduledEvent>& out) {
    if (numSamples <= 0 || bps <= 0.0) return;
    const double ppqEnd = ppqStart + numSamples * bps;
    auto offsetOf = [&](double beat) { return std::clamp((int) std::floor((beat - ppqStart) / bps + 0.5), 0, numSamples - 1); };
    if (active) {
        notes_.clear(); ccs_.clear();
        generateRange(s_, p_, ppqStart, ppqEnd, notes_, ccs_);
        for (const auto& n : notes_) {
            ScheduledEvent e; e.type = ScheduledEvent::NoteOn; e.sampleOffset = offsetOf(n.start);
            e.a = n.note; e.b = n.velocity; e.slide = n.slide; e.step = n.step;
            out.push_back(e);
            pending_.push_back({ n.start + n.length, n.note });
        }
        for (const auto& c : ccs_) {
            ScheduledEvent e; e.type = ScheduledEvent::Cc; e.sampleOffset = offsetOf(c.start); e.a = c.cc; e.b = c.value;
            out.push_back(e);
        }
    }
    for (size_t i = 0; i < pending_.size();) {
        if (pending_[i].offBeat < ppqEnd) {
            ScheduledEvent e; e.type = ScheduledEvent::NoteOff; e.sampleOffset = offsetOf(pending_[i].offBeat); e.a = pending_[i].note;
            out.push_back(e);
            pending_[i] = pending_.back(); pending_.pop_back();
        } else ++i;
    }
}

// ---------------------------------------------------------------------------------------------
// MIDI export
static void putVlq(std::vector<uint8_t>& d, uint32_t v) {
    uint8_t buf[5]; int n = 0;
    buf[n++] = v & 0x7F;
    while ((v >>= 7) != 0) buf[n++] = (uint8_t) ((v & 0x7F) | 0x80);
    while (n--) d.push_back(buf[n]);
}
static void put32(std::vector<uint8_t>& d, uint32_t v) { for (int i = 3; i >= 0; --i) d.push_back((uint8_t) (v >> (8 * i))); }

std::vector<uint8_t> exportMidiFile(const Settings& s, const Pattern& p, int bars, double bpm, int channel) {
    bars = std::clamp(bars, 1, 64);
    const double total = bars * 4.0;
    std::vector<NoteEvent> notes; std::vector<CcEvent> ccs;
    generateRange(s, p, 0.0, total, notes, ccs);
    struct Ev { int tick; int order; uint8_t st, a, b; };
    std::vector<Ev> evs;
    const uint8_t ch = (uint8_t) (std::clamp(channel, 1, 16) - 1);
    auto tk = [](double beats) { return (int) std::llround(beats * 480.0); };
    const int endTick = tk(total);
    for (const auto& n : notes) {
        const int on = tk(n.start);
        int off = std::min(tk(n.start + n.length), endTick);
        if (off <= on) off = on + 1;
        evs.push_back({ on, 1, (uint8_t) (0x90 | ch), (uint8_t) n.note, (uint8_t) n.velocity });
        evs.push_back({ off, 0, (uint8_t) (0x80 | ch), (uint8_t) n.note, 0 });
    }
    for (const auto& c : ccs) evs.push_back({ tk(c.start), 2, (uint8_t) (0xB0 | ch), (uint8_t) c.cc, (uint8_t) c.value });
    std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });

    std::vector<uint8_t> tr;
    { const char* name = "Riff and Step"; tr.push_back(0); tr.push_back(0xFF); tr.push_back(0x03); tr.push_back((uint8_t) std::strlen(name)); for (const char* c = name; *c; ++c) tr.push_back((uint8_t) *c); }
    const uint32_t uspq = (uint32_t) std::llround(60000000.0 / std::clamp(bpm, 20.0, 400.0));
    tr.push_back(0); tr.push_back(0xFF); tr.push_back(0x51); tr.push_back(3);
    tr.push_back((uint8_t) (uspq >> 16)); tr.push_back((uint8_t) (uspq >> 8)); tr.push_back((uint8_t) uspq);
    tr.push_back(0); tr.push_back(0xFF); tr.push_back(0x58); tr.push_back(4); tr.push_back(4); tr.push_back(2); tr.push_back(24); tr.push_back(8);
    int last = 0;
    for (const auto& e : evs) { putVlq(tr, (uint32_t) (e.tick - last)); last = e.tick; tr.push_back(e.st); tr.push_back(e.a); tr.push_back(e.b); }
    putVlq(tr, (uint32_t) std::max(0, endTick - last));
    tr.push_back(0xFF); tr.push_back(0x2F); tr.push_back(0);

    std::vector<uint8_t> f;
    f.push_back('M'); f.push_back('T'); f.push_back('h'); f.push_back('d'); put32(f, 6);
    f.push_back(0); f.push_back(0); f.push_back(0); f.push_back(1); f.push_back(480 >> 8); f.push_back(480 & 0xFF);
    f.push_back('M'); f.push_back('T'); f.push_back('r'); f.push_back('k'); put32(f, (uint32_t) tr.size());
    f.insert(f.end(), tr.begin(), tr.end());
    return f;
}

} // namespace rs
