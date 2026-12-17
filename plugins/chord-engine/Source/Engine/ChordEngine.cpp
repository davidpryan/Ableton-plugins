#include "ChordEngine.h"
#include <algorithm>
#include <cmath>

namespace ce {

namespace {
// stable insertion sort: std::stable_sort / stable_partition allocate a temporary buffer, which must not happen on the audio thread
template <class It, class Less> void stableSortNoAlloc(It first, It last, Less less) {
    for (It i = first; i != last; ++i) {
        auto v = std::move(*i);
        It j = i;
        while (j != first && less(v, *(j - 1))) { *j = std::move(*(j - 1)); --j; }
        *j = std::move(v);
    }
}
}


const char* sourceName(int i) { static const char* n[] = { "Manual Map", "Scale Keys", "Progression" }; return n[std::clamp(i, 0, 2)]; }
const char* styleName(int i) { static const char* n[] = { "Block", "Strum", "Arp", "Groove" }; return n[std::clamp(i, 0, 3)]; }
const char* arpPatternName(int i) {
    static const char* n[] = { "Up", "Down", "Up-Down", "Down-Up", "Up & Down", "Converge", "Diverge", "Random", "Walk",
                               "Chord", "Thumb Up", "Pinky Up", "Cascade" };
    return n[std::clamp(i, 0, kNumArpPatterns - 1)];
}
const char* rateName(int i) { static const char* n[] = { "1/4", "1/8", "1/16", "1/32" }; return n[std::clamp(i, 0, 3)]; }
const char* feelName(int i) { static const char* n[] = { "Straight", "Triplet", "Dotted" }; return n[std::clamp(i, 0, 2)]; }
const char* strumDirName(int i) { static const char* n[] = { "Up", "Down", "Alternate", "Random" }; return n[std::clamp(i, 0, 3)]; }
double stepBeatsFor(int rate, int feel) {
    static const double base[] = { 1.0, 0.5, 0.25, 0.125 };
    static const double f[] = { 1.0, 2.0 / 3.0, 1.5 };
    return base[std::clamp(rate, 0, 3)] * f[std::clamp(feel, 0, 2)];
}

namespace {
constexpr size_t kMaxPending = 4096;
int clampNote(int n) { return std::clamp(n, 0, 127); }
inline int64_t toSamples(double v) { return (int64_t) std::llround(v); }
} // namespace

Engine::Engine() {
    pend_.reserve(kMaxPending + 64);
    trigs_.reserve(64);
    items_.reserve(2048); gridIdx_.reserve(512);
    for (auto& h : hist) h.store(0.f);
    sounding_.fill(0); stale_.fill(0); passOut_.fill(-1);
}

void Engine::prepare(double sr) { sr_ = sr > 1000.0 ? sr : 44100.0; reset(); }

void Engine::reset() {
    pend_.clear(); trigs_.clear(); sounding_.fill(0); stale_.fill(0); passOut_.fill(-1); heldIn_.fill(false);
    physicalHeld_ = 0; prevVoiced_.clear(); wasPlaying_ = false; internalPpq_ = 0; expectedPpq_ = -1; audWas_ = false;
    arpCounter_ = 0; walkPos_ = 0; virtId_ = -1; lastSlot_ = -1; rng_ = s_.seed * 2654435761u + 1u; if (!rng_) rng_ = 1;
    histLocal_.fill(0.f); activeSlot.store(-1);
    updateMasks();
}

void Engine::setSettings(const Settings& s) {
    const bool reseed = s.seed != s_.seed;
    s_ = s;
    if (reseed) { rng_ = s_.seed * 2654435761u + 1u; if (!rng_) rng_ = 1; }
}
void Engine::setMap(const ChordMap& m) { map_ = m; }

float Engine::rnd() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return (float) (rng_ & 0xFFFFFF) / 16777216.f; }
float Engine::jitter(float a) { return a > 0.f ? rnd() * a : 0.f; }
int Engine::baseVel(const Trig& t) const { return s_.fixedVel ? s_.velFixed : t.vel; }

// ---------------------------------------------------------------------------------------------
ResolvedChord Engine::resolveManual(int key) const {
    ResolvedChord rc;
    const MapChord* mc = nullptr;
    if (map_.c[(size_t) key].n > 0) mc = &map_.c[(size_t) key];
    else if (map_.wrap) {
        const int base = map_.wrapBase, pc = key % 12;
        const int mk = base + (((pc - base) % 12) + 12) % 12;
        if (mk < 128 && map_.c[(size_t) mk].n > 0) mc = &map_.c[(size_t) mk];
    }
    if (!mc) return rc;
    std::vector<int> abs;
    for (int i = 0; i < mc->n; ++i) abs.push_back(clampNote(key + mc->off[(size_t) i]));
    std::sort(abs.begin(), abs.end());
    abs.erase(std::unique(abs.begin(), abs.end()), abs.end());
    if (abs.empty()) return rc;
    const auto id = identifyChord(abs);
    rc.rootNote = abs.front();
    rc.rootPc = abs.front() % 12;
    rc.type = -1;
    if (id.found && !id.slash) {
        rc.rootPc = id.rootPc;
        for (int n : abs) if (n % 12 == id.rootPc) { rc.rootNote = n; break; }
        rc.type = id.type;
    }
    for (int n : abs) rc.iv.push_back(n - rc.rootNote);
    rc.valid = true;
    return rc;
}

ResolvedChord Engine::resolveScale(int key) const {
    ResolvedChord rc;
    const auto kc = chordForKeyPc(key % 12, s_.scale, s_.chordKind);
    rc.rootPc = (s_.keyRoot + kc.rootOffset) % 12;
    rc.rootNote = placeRoot(rc.rootPc, 12 * (s_.chordOct + 2));
    rc.iv = kc.iv;
    const auto id = identifyIntervals(kc.iv, rc.rootPc);
    rc.type = id.found ? id.type : -1;
    rc.valid = true;
    return rc;
}

ResolvedChord Engine::resolveSlot(int slot) const {
    ResolvedChord rc;
    slot = std::clamp(slot, 0, kMaxProgSlots - 1);
    const auto& ps = s_.prog[(size_t) slot];
    rc.rootPc = (s_.keyRoot + ps.rootOffset) % 12;
    rc.rootNote = placeRoot(rc.rootPc, 12 * (s_.chordOct + 2));
    if (ps.type >= 0) {
        const auto& t = chordType(ps.type);
        rc.iv.assign(t.iv, t.iv + t.count); rc.type = ps.type;
    } else {
        const auto cs = chordScale(s_.scale);
        int deg = -1; for (int d = 0; d < 7; ++d) if (cs[(size_t) d] == ps.rootOffset % 12) deg = d;
        if (deg >= 0) rc.iv = diatonicIntervals(s_.scale, deg, s_.chordKind); else rc.iv = { 0, 4, 7 };
        const auto id = identifyIntervals(rc.iv, rc.rootPc); rc.type = id.found ? id.type : -1;
    }
    rc.extraInv = ps.inversion;
    rc.valid = true;
    return rc;
}

int Engine::keyToSlot(int key) const {
    static const int slotOfPc[12] = { 0, 7, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    const int s = slotOfPc[key % 12];
    return (s >= 0 && s < std::max(1, s_.progLen)) ? s : -1;
}

ResolvedChord Engine::resolveKey(int key) const {
    ResolvedChord none;
    key = clampNote(key);
    if (s_.source == SrcManual) return resolveManual(key);
    if (key < s_.trigLow || key > s_.trigHigh) return none;
    if (s_.source == SrcScale) return resolveScale(key);
    if (s_.progMode == 1) { const int slot = keyToSlot(key); return slot >= 0 ? resolveSlot(slot) : none; }
    return none;
}

std::vector<int> Engine::voiceFor(const ResolvedChord& rc, const std::vector<int>* prev, int* nBassOut) const {
    if (nBassOut) *nBassOut = s_.bass == 3 ? 2 : (s_.bass > 0 ? 1 : 0);
    if (s_.voiceMode > 0) {
        int nb = 0;
        auto m = modeVoicing(s_.voiceMode, rc.iv, rc.rootNote + 12 * s_.octave, nb);
        if (!m.empty()) {
            if (s_.voiceLead && prev && !prev->empty()) m = fitUpperToPrevious(m, nb, *prev);
            if (m.size() > 24) m.resize(24);
            if (nBassOut) *nBassOut = nb;
            return m;
        }
    }
    VoicingOpts o;
    o.inversion = std::clamp(s_.inversion + rc.extraInv, -3, 3); o.spread = s_.spread; o.octave = s_.octave; o.bass = 0;
    auto notes = voiceChord(rc.iv, rc.rootNote, o);
    if (notes.empty()) return notes;
    if (s_.voiceLead && prev && !prev->empty()) {
        VoicingOpts o0 = o; o0.inversion = 0;
        notes = voiceLead(*prev, voiceChord(rc.iv, rc.rootNote, o0));
    }
    if (s_.bass > 0) {
        int bn = notes.front() - 1;
        while (bn > 0 && bn % 12 != rc.rootPc) --bn;
        std::vector<int> add;
        if (s_.bass == 1) add = { bn };
        else if (s_.bass == 2) add = { bn - 12 };
        else add = { bn - 12, bn - 5 };
        for (int b : add) if (b >= 0) notes.insert(notes.begin(), b);
        std::sort(notes.begin(), notes.end());
        notes.erase(std::unique(notes.begin(), notes.end()), notes.end());
    }
    if (notes.size() > 24) notes.resize(24);
    return notes;
}

ResolvedChord Engine::previewChord(int key) const {
    auto rc = resolveKey(key);
    if (rc.valid) rc.notes = voiceFor(rc, nullptr);
    return rc;
}

std::vector<std::vector<int>> Engine::voicedProgression() const {
    std::vector<std::vector<int>> out;
    std::vector<int> prev;
    for (int i = 0; i < std::clamp(s_.progLen, 0, kMaxProgSlots); ++i) {
        int nb = 0;
        auto notes = voiceFor(resolveSlot(i), prev.empty() ? nullptr : &prev, &nb);
        prev.assign(notes.begin() + std::min<size_t>((size_t) nb, notes.size()), notes.end());
        out.push_back(std::move(notes));
    }
    return out;
}

Engine::Trig Engine::makeTrig(const ResolvedChord& rc, int key, int vel, bool physical) {
    Trig t; t.id = nextId_++; t.key = key; t.vel = vel; t.physical = physical;
    int nBass = 0;
    auto notes = voiceFor(rc, &prevVoiced_, &nBass);
    // remember the upper structure for voice leading (bass notes excluded)
    prevVoiced_.clear();
    for (size_t i = (size_t) nBass; i < notes.size(); ++i) prevVoiced_.push_back(notes[i]);
    t.n = (int) std::min<size_t>(notes.size(), t.notes.size());
    for (int i = 0; i < t.n; ++i) t.notes[(size_t) i] = notes[(size_t) i];
    uiChordRoot.store(rc.rootPc); uiChordType.store(rc.type);
    return t;
}

// ---------------------------------------------------------------------------------------------
void Engine::schedule(int64_t t, int note, int vel, int trig, bool on) {
    if (pend_.size() >= kMaxPending) return;
    pend_.push_back({ t < now_ ? now_ : t, clampNote(note), std::clamp(vel, 1, 127), trig, on });
}

void Engine::strumOffsets(int n, std::array<int64_t, 24>& offs) {
    offs.fill(0);
    if (n < 2) return;
    const double span = (double) s_.strumMs * 0.001 * sr_;
    std::array<int, 24> order {};
    for (int i = 0; i < n; ++i) order[(size_t) i] = i;
    int dir = s_.strumDir;
    if (dir == 2) { dir = strumToggle_ & 1; ++strumToggle_; }
    if (dir == 1) std::reverse(order.begin(), order.begin() + n);
    else if (dir == 3) for (int i = n - 1; i > 0; --i) std::swap(order[(size_t) i], order[(size_t) (rnd() * (float) (i + 1)) % (size_t) (i + 1)]);
    const double e = std::pow(2.0, (double) s_.strumCurve * 1.5);
    for (int i = 0; i < n; ++i) {
        const double pos = std::pow((double) i / (double) (n - 1), e);
        offs[(size_t) order[(size_t) i]] = toSamples(span * pos);
    }
}

void Engine::startTrig(Trig& t, int64_t at) {
    if (s_.style == StyleBlock || s_.style == StyleStrum) {
        std::array<int64_t, 24> offs {};
        if (s_.style == StyleStrum) strumOffsets(t.n, offs);
        const int vel = baseVel(t);
        for (int i = 0; i < t.n; ++i) {
            const int v = std::clamp(vel + (int) std::lround((rnd() - 0.5f) * 40.f * s_.humVel), 1, 127);
            const int64_t d = toSamples(jitter(s_.humTime * 0.02f * (float) sr_));
            schedule(at + offs[(size_t) i] + d, t.notes[(size_t) i], v, t.id, true);
        }
        t.blockNotes = true;
    }
}

void Engine::releaseTrig(const Trig& t, int64_t at) {
    if (!t.blockNotes) return;
    for (int i = 0; i < t.n; ++i) {
        const int note = t.notes[(size_t) i];
        bool removed = false;
        for (size_t k = 0; k < pend_.size(); ++k)
            if (pend_[k].on && pend_[k].trig == t.id && pend_[k].note == note && pend_[k].t > at) { pend_.erase(pend_.begin() + (long) k); removed = true; break; }
        if (!removed) schedule(at, note, 64, t.id, false);
    }
}

void Engine::releaseAll(std::vector<OutEvent>& out, int sample) {
    pend_.clear();
    for (int n = 0; n < 128; ++n) {
        if (sounding_[(size_t) n] > 0) out.push_back({ sample, n, 0, false });
        sounding_[(size_t) n] = 0; stale_[(size_t) n] = 0;
    }
    updateMasks();
}

void Engine::panic(std::vector<OutEvent>& out, int sample) {
    releaseAll(out, sample);
    trigs_.clear(); physicalHeld_ = 0; heldIn_.fill(false); passOut_.fill(-1); virtId_ = -1; prevVoiced_.clear();
    updateMasks();
}

void Engine::emitDue(int64_t end, std::vector<OutEvent>& out) {
    std::vector<Pend>& p = pend_;
    // stable partition: due events first
    stableSortNoAlloc(p.begin(), p.end(), [](const Pend& a, const Pend& b) { return a.t != b.t ? a.t < b.t : (!a.on && b.on); });
    auto mid = p.begin();
    while (mid != p.end() && mid->t < end) ++mid;
    const int lastSample = (int) std::max<int64_t>(0, end - now_ - 1);
    for (auto it = p.begin(); it != mid; ++it) {
        const int sample = (int) std::clamp<int64_t>(it->t - now_, 0, lastSample);
        auto& cnt = sounding_[(size_t) it->note];
        if (it->on) {
            if (cnt > 0) { out.push_back({ sample, it->note, 0, false }); ++stale_[(size_t) it->note]; }
            out.push_back({ sample, it->note, it->vel, true });
            cnt = 1;
        } else {
            if (stale_[(size_t) it->note] > 0) { --stale_[(size_t) it->note]; continue; }
            if (cnt > 0) { out.push_back({ sample, it->note, 0, false }); cnt = 0; }
        }
    }
    p.erase(p.begin(), mid);
}

void Engine::updateMasks() {
    uint64_t s0 = 0, s1 = 0, i0 = 0, i1 = 0;
    for (int n = 0; n < 128; ++n) {
        if (sounding_[(size_t) n] > 0) (n < 64 ? s0 : s1) |= 1ull << (n % 64);
        if (heldIn_[(size_t) n]) (n < 64 ? i0 : i1) |= 1ull << (n % 64);
    }
    soundingMask[0].store(s0); soundingMask[1].store(s1);
    inputMask[0].store(i0); inputMask[1].store(i1);
    for (int i = 0; i < 12; ++i) hist[i].store(histLocal_[(size_t) i]);
}

// ---------------------------------------------------------------------------------------------
void Engine::handleInput(const InEvent& e, int64_t at) {
    const int note = clampNote(e.note);
    if (e.on) {
        if (s_.ksOn && note >= s_.ksBase && note < s_.ksBase + 12) {
            const int idx = note - s_.ksBase;
            if (idx < 4) keyswitchStyle.store(idx); else keyswitchRhythm.store(idx - 4);
            return;
        }
        for (auto& h : histLocal_) h *= 0.985f;
        histLocal_[(size_t) (note % 12)] += 1.0f;
        heldIn_[(size_t) note] = true;
        auto rc = resolveKey(note);
        const bool progTransport = s_.source == SrcProgression && s_.progMode == 0;
        if (rc.valid && !progTransport) {
            if (s_.hold && physicalHeld_ == 0)
                for (auto& t : trigs_) { releaseTrig(t, at); }
            if (s_.hold && physicalHeld_ == 0) trigs_.clear();
            for (size_t i = 0; i < trigs_.size(); ++i) if (trigs_[i].key == note && trigs_[i].physical) { releaseTrig(trigs_[i], at); trigs_.erase(trigs_.begin() + (long) i); --physicalHeld_; break; }
            const bool first = trigs_.empty();
            Trig t = makeTrig(rc, note, std::clamp(e.vel, 1, 127), true);
            ++physicalHeld_;
            if (trigs_.size() >= 16) { releaseTrig(trigs_.front(), at); trigs_.erase(trigs_.begin()); }
            startTrig(t, at);
            trigs_.push_back(t);
            if (first && s_.arpRetrig) { arpCounter_ = 0; walkPos_ = 0; }
        } else if (s_.passThru && !progTransport) {
            const int out = s_.scaleLock ? snapToScale(note, s_.keyRoot, s_.scale) : note;
            passOut_[(size_t) note] = out;
            schedule(at, out, e.vel, -1, true);
        } else if (s_.passThru) {
            passOut_[(size_t) note] = note;
            schedule(at, note, e.vel, -1, true);
        }
    } else {
        heldIn_[(size_t) note] = false;
        if (passOut_[(size_t) note] >= 0) { schedule(at, passOut_[(size_t) note], 64, -1, false); passOut_[(size_t) note] = -1; }
        for (size_t i = 0; i < trigs_.size(); ++i)
            if (trigs_[i].key == note && trigs_[i].physical) {
                physicalHeld_ = std::max(0, physicalHeld_ - 1);
                if (!s_.hold) { releaseTrig(trigs_[i], at); trigs_.erase(trigs_.begin() + (long) i); }
                else trigs_[i].physical = false;     // stays latched
                break;
            }
    }
}

void Engine::clearVirtual(int64_t at) {
    for (size_t i = 0; i < trigs_.size(); ++i)
        if (trigs_[i].id == virtId_) { releaseTrig(trigs_[i], at); trigs_.erase(trigs_.begin() + (long) i); break; }
    virtId_ = -1;
}

void Engine::slotStart(int slot, int64_t at) {
    clearVirtual(at);
    auto rc = resolveSlot(slot);
    Trig t = makeTrig(rc, -1, 100, false);
    startTrig(t, at);
    trigs_.push_back(t);
    virtId_ = t.id; lastSlot_ = slot;
    activeSlot.store(slot);
    if (s_.arpRetrig) { arpCounter_ = 0; walkPos_ = 0; }
}

const Engine::Trig* Engine::topTrig() const { return trigs_.empty() ? nullptr : &trigs_.back(); }

namespace {
int patternIndex(int pat, int L, int k, int& walk, uint32_t& r) {
    if (L <= 1) return 0;
    auto conv = [&](int m) { return (m % 2 == 0) ? m / 2 : L - 1 - m / 2; };
    switch (pat) {
        case ApUp: return k % L;
        case ApDown: return L - 1 - k % L;
        case ApUpDown: { const int p = 2 * L - 2, m = k % p; return m < L ? m : p - m; }
        case ApDownUp: { const int p = 2 * L - 2, m = k % p; return L - 1 - (m < L ? m : p - m); }
        case ApUpDownIncl: { const int p = 2 * L, m = k % p; return m < L ? m : p - 1 - m; }
        case ApConverge: return std::clamp(conv(k % L), 0, L - 1);
        case ApDiverge: return std::clamp(conv(L - 1 - k % L), 0, L - 1);
        case ApRandom: r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (int) (r % (uint32_t) L);
        case ApWalk: {
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            walk += (r & 1) ? 1 : -1; walk = std::clamp(walk, 0, L - 1);
            return walk;
        }
        case ApThumbUp: { const int p = 2 * (L - 1), m = k % p; return m % 2 == 0 ? 0 : std::min(L - 1, m / 2 + 1); }
        case ApPinkyUp: { const int p = 2 * (L - 1), m = k % p; return m % 2 == 0 ? L - 1 : std::min(L - 2, m / 2); }
        case ApCascade: { const int i = k % (2 * L); return (i / 2 + (i % 2) * 2) % L; }
        default: return k % L;
    }
}
} // namespace

void Engine::arpStep(const Trig& t, int64_t at, double stepSamples) {
    const int len = std::clamp(s_.arpLen, 1, kSteps);
    const int s = arpCounter_ % len;
    const int counter = arpCounter_++;
    uiArpStep.store(s);
    if (!s_.aOn[(size_t) s] || t.n == 0) return;
    std::vector<int> ext;
    for (int o = 0; o < std::clamp(s_.arpOctaves, 1, 4); ++o)
        for (int i = 0; i < t.n; ++i) if (t.notes[(size_t) i] + 12 * o <= 127) ext.push_back(t.notes[(size_t) i] + 12 * o);
    const int L = (int) ext.size();
    if (L == 0) return;
    std::vector<int> pick;
    if (s_.aIdx[(size_t) s] > 0) pick.push_back(t.notes[(size_t) ((s_.aIdx[(size_t) s] - 1) % t.n)]);
    else if (s_.arpPattern == ApChord) for (int i = 0; i < t.n; ++i) pick.push_back(t.notes[(size_t) i]);
    else pick.push_back(ext[(size_t) patternIndex(s_.arpPattern, L, counter, walkPos_, rng_)]);
    const float velScale = std::clamp(s_.aVel[(size_t) s], 0.f, 1.f);
    const int base = (int) std::lround((float) baseVel(t) * (0.25f + 0.75f * velScale));
    const double gate = std::max(0.02, (double) s_.arpGate * (double) s_.aGate[(size_t) s]);
    const int64_t dly = toSamples(jitter(s_.arpHum * 0.12f * (float) stepSamples));
    const int64_t len64 = std::max<int64_t>(1, toSamples(stepSamples * gate));
    for (int n : pick) {
        const int note = clampNote(n + 12 * s_.aOct[(size_t) s]);
        const int v = std::clamp(base + (int) std::lround((rnd() - 0.5f) * 40.f * s_.arpHum), 1, 127);
        schedule(at + dly, note, v, -1, true);
        schedule(at + dly + len64, note, 64, -1, false);
    }
}

void Engine::grooveStep(const Trig& t, int64_t at, long long stepIndex, double stepSamples) {
    const int len = std::clamp(s_.gvLen, 1, kSteps);
    const int p = (int) (((stepIndex % len) + len) % len);
    uiGrooveStep.store(p);
    if (!s_.gOn[(size_t) p] || t.n == 0) return;
    const int lenSteps = std::clamp(s_.gLen[(size_t) p], 1, 8);
    const int base = (int) std::lround((float) baseVel(t) * (0.2f + 0.8f * std::clamp(s_.gVel[(size_t) p], 0.f, 1.f)));
    const int64_t dly = toSamples(jitter(s_.humTime * 0.1f * (float) stepSamples));
    const int64_t noteLen = std::max<int64_t>(1, toSamples(stepSamples * lenSteps * std::max(0.05f, s_.gvGate)));
    std::array<int64_t, 24> offs {};
    strumOffsets(t.n, offs);
    for (int i = 0; i < t.n; ++i) {
        const int v = std::clamp(base + (int) std::lround((rnd() - 0.5f) * 40.f * s_.humVel), 1, 127);
        const int64_t on = at + dly + offs[(size_t) i];
        schedule(on, t.notes[(size_t) i], v, -1, true);
        schedule(std::max(on + 1, at + dly + noteLen), t.notes[(size_t) i], 64, -1, false);
    }
}

// ---------------------------------------------------------------------------------------------
void Engine::process(const InEvent* in, int numIn, const Transport& tp, int numSamples, std::vector<OutEvent>& out) {
    if (numSamples <= 0) return;
    const bool hostRun = tp.playing && tp.hasPpq;
    if (tp.bpm > 1.0) curBpm_ = tp.bpm;
    const double bps = curBpm_ / 60.0;
    const double beatsPerSample = bps / sr_;
    const bool progTransport = s_.source == SrcProgression && s_.progMode == 0;

    // transport / mode changes -------------------------------------------------------------
    if (tp.playing != wasPlaying_) {
        releaseAll(out, 0); clearVirtual(now_);
        for (auto& t : trigs_) t.blockNotes = false;
        if (tp.playing && tp.hasPpq) internalPpq_ = tp.ppq;
        expectedPpq_ = -1; lastBoundary_ = -1e18; lastStepN_ = INT64_MIN;
        wasPlaying_ = tp.playing;
    }
    if (s_.audition && !audWas_ && !hostRun) { internalPpq_ = 0; audOrigin_ = 0; lastBoundary_ = -1e18; lastStepN_ = INT64_MIN; clearVirtual(now_); releaseAll(out, 0); }
    if (!s_.audition && audWas_ && !hostRun) { clearVirtual(now_); releaseAll(out, 0); }
    audWas_ = s_.audition;
    if (s_.style != prevStyle_ || s_.source != prevSource_ || s_.progMode != prevProgMode_) {
        releaseAll(out, 0); clearVirtual(now_);
        if (s_.source != prevSource_ || s_.progMode != prevProgMode_) { trigs_.clear(); physicalHeld_ = 0; }
        for (auto& t : trigs_) t.blockNotes = false;
        prevStyle_ = s_.style; prevSource_ = s_.source; prevProgMode_ = s_.progMode;
    }
    if (prevHold_ && !s_.hold && physicalHeld_ == 0) {
        for (auto& t : trigs_) if (t.id != virtId_) releaseTrig(t, now_);
        trigs_.erase(std::remove_if(trigs_.begin(), trigs_.end(), [&](const Trig& t) { return t.id != virtId_; }), trigs_.end());
    }
    prevHold_ = s_.hold;

    const bool useHost = hostRun;
    double ppq0 = useHost ? tp.ppq : internalPpq_;
    if (useHost && expectedPpq_ >= 0 && std::abs(ppq0 - expectedPpq_) > 0.05) {
        releaseAll(out, 0); clearVirtual(now_);
        for (auto& t : trigs_) t.blockNotes = false;
        lastBoundary_ = -1e18; lastStepN_ = INT64_MIN;
    }
    const double ppq1 = ppq0 + numSamples * beatsPerSample;
    const bool progRun = progTransport && (hostRun || s_.audition);

    items_.clear();
    for (int i = 0; i < numIn; ++i) items_.push_back({ (double) std::clamp(in[i].sample, 0, numSamples - 1), 1, i });

    // progression slot boundaries
    if (progRun) {
        const int plen = std::clamp(s_.progLen, 1, kMaxProgSlots);
        double total = 0; std::array<double, kMaxProgSlots + 1> cum {};
        for (int j = 0; j < plen; ++j) { cum[(size_t) j] = total; total += std::max(1, s_.prog[(size_t) j].beats); }
        cum[(size_t) plen] = total;
        const double posNow = std::fmod(std::fmod(ppq0, total) + total, total);
        if (virtId_ < 0) {
            int cur = plen - 1; for (int j = 0; j < plen; ++j) if (posNow >= cum[(size_t) j] && posNow < cum[(size_t) j + 1]) cur = j;
            items_.push_back({ 0.0, 0, cur });
            lastBoundary_ = ppq0;
        }
        const long long k0 = (long long) std::floor(ppq0 / total);
        for (long long k = k0; k <= k0 + 1; ++k)
            for (int j = 0; j < plen; ++j) {
                const double start = (double) k * total + cum[(size_t) j];
                if (start >= ppq0 - 1e-6 && start < ppq1 && start > lastBoundary_ + 1e-6) {
                    items_.push_back({ std::max(0.0, (start - ppq0) / beatsPerSample), 0, j });
                    lastBoundary_ = start;
                }
            }
    } else if (virtId_ >= 0) clearVirtual(now_);
    if (!progRun) activeSlot.store(-1);

    // grid steps
    const bool grid = s_.style == StyleArp || s_.style == StyleGroove;
    double stepBeats = 0.25, swing = 0;
    if (grid) {
        stepBeats = s_.style == StyleArp ? stepBeatsFor(s_.arpRate, s_.arpFeel) : stepBeatsFor(s_.gvRate, s_.gvFeel);
        swing = s_.style == StyleArp ? s_.arpSwing : s_.gvSwing;
        if (stepBeats != lastStepBeats_) { lastStepBeats_ = stepBeats; lastStepN_ = INT64_MIN; }
        const long long n0 = (long long) std::floor(ppq0 / stepBeats) - 1, n1 = (long long) std::floor(ppq1 / stepBeats) + 1;
        for (long long n = n0; n <= n1; ++n) {
            const double beat = (double) n * stepBeats + (((n % 2) + 2) % 2 == 1 ? swing * stepBeats * 0.667 : 0.0);
            if (beat >= ppq0 - 1e-7 && beat < ppq1 && n > lastStepN_) {
                lastStepN_ = n;
                items_.push_back({ std::max(0.0, (beat - ppq0) / beatsPerSample), 2, 0 });
                gridIdx_.push_back(n);
            }
        }
    }
    stableSortNoAlloc(items_.begin(), items_.end(), [](const Item& a, const Item& b) { return a.pos != b.pos ? a.pos < b.pos : a.kind < b.kind; });

    size_t gi = 0;
    // grid indices were appended in order of creation == ascending beat order == ascending item order for kind 2
    for (const auto& it : items_) {
        const int64_t at = now_ + (int64_t) std::llround(it.pos);
        if (it.kind == 1) handleInput(in[it.a], at);
        else if (it.kind == 0) slotStart(it.a, at);
        else {
            const long long n = gridIdx_[gi++];
            if (const Trig* t = topTrig()) {
                if (s_.style == StyleArp) arpStep(*t, at, stepBeats / beatsPerSample);
                else grooveStep(*t, at, n, stepBeats / beatsPerSample);
            }
        }
    }
    gridIdx_.clear();

    emitDue(now_ + numSamples, out);
    now_ += numSamples;
    expectedPpq_ = ppq1;
    if (!useHost) internalPpq_ = ppq1;
    updateMasks();
}

// ---------------------------------------------------------------------------------------------
std::vector<NoteTick> renderProgression(const Settings& in, const ChordMap& map, int bars, double bpm) {
    Settings s = in;
    s.source = SrcProgression; s.progMode = 0; s.audition = false; s.ksOn = false;
    Engine e; e.prepare(48000.0); e.setSettings(s); e.setMap(map);
    const double sr = 48000.0, bps = bpm / 60.0;
    const int block = 256;
    const long long total = (long long) std::ceil((double) bars * 4.0 / bps * sr);
    std::vector<NoteTick> notes;
    std::vector<OutEvent> out; out.reserve(512);
    Transport tp; tp.playing = true; tp.hasPpq = true; tp.bpm = bpm;
    auto tick = [&](long long smp) { return (long) std::llround((double) smp / sr * bps * 480.0); };
    long long pos = 0;
    while (pos < total) {
        const int n = (int) std::min<long long>(block, total - pos);
        tp.ppq = (double) pos / sr * bps;
        out.clear();
        e.process(nullptr, 0, tp, n, out);
        for (const auto& o : out) notes.push_back({ tick(pos + o.sample), o.note, o.vel, o.on });
        pos += n;
    }
    out.clear();
    e.releaseAll(out, 0);
    const long endTick = (long) bars * 4 * 480;
    for (const auto& o : out) notes.push_back({ endTick, o.note, 0, false });
    std::stable_sort(notes.begin(), notes.end(), [](const NoteTick& a, const NoteTick& b) { return a.tick != b.tick ? a.tick < b.tick : (!a.on && b.on); });
    for (auto& n : notes) n.tick = std::min(n.tick, endTick);
    return notes;
}

namespace {
void putVar(std::vector<uint8_t>& v, uint32_t x) {
    uint8_t buf[5]; int n = 0;
    buf[n++] = x & 0x7F;
    while ((x >>= 7) > 0) buf[n++] = (uint8_t) ((x & 0x7F) | 0x80);
    while (n--) v.push_back(buf[n]);
}
void put32(std::vector<uint8_t>& v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back((uint8_t) (x >> (8 * i))); }
void put16(std::vector<uint8_t>& v, uint16_t x) { v.push_back((uint8_t) (x >> 8)); v.push_back((uint8_t) x); }
} // namespace

std::vector<uint8_t> exportMidiFile(const Settings& s, const ChordMap& map, int bars, double bpm, const char* trackName) {
    if (!(bpm > 1.0)) bpm = 120.0;
    const auto notes = renderProgression(s, map, std::max(1, bars), bpm);
    std::vector<uint8_t> trk;
    const std::string name = trackName;
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x03); trk.push_back((uint8_t) name.size());
    for (char c : name) trk.push_back((uint8_t) c);
    const uint32_t us = (uint32_t) std::llround(60000000.0 / bpm);
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x51); trk.push_back(0x03);
    trk.push_back((uint8_t) (us >> 16)); trk.push_back((uint8_t) (us >> 8)); trk.push_back((uint8_t) us);
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x58); trk.push_back(0x04); trk.push_back(4); trk.push_back(2); trk.push_back(24); trk.push_back(8);
    long prev = 0;
    for (const auto& n : notes) {
        putVar(trk, (uint32_t) (n.tick - prev)); prev = n.tick;
        trk.push_back(n.on ? 0x90 : 0x80); trk.push_back((uint8_t) n.note); trk.push_back((uint8_t) (n.on ? n.vel : 64));
    }
    putVar(trk, 0); trk.push_back(0xFF); trk.push_back(0x2F); trk.push_back(0x00);
    std::vector<uint8_t> f;
    const char hdr[] = "MThd"; f.insert(f.end(), hdr, hdr + 4);
    put32(f, 6); put16(f, 0); put16(f, 1); put16(f, 480);
    const char trh[] = "MTrk"; f.insert(f.end(), trh, trh + 4);
    put32(f, (uint32_t) trk.size());
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}

} // namespace ce
