#include "PitchEngine.h"
#include "PitchTracker.h"
#include "Scales.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace vs::dsp
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kMinHz = 65.0f;     // lowest trackable pitch (C2); sets the latency
constexpr float kMaxHz = 1400.0f;
constexpr int   kNumVoices = 5;     // lead, oct down, oct up, harmony 1, harmony 2
constexpr int   kMarkRing = 1 << 15;
constexpr int   kEstRing = 1 << 12;
constexpr float kMaxFreezeSeconds = 4.0f;
constexpr int   kDispersionStages = 16;

inline int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }

inline float cubic (float xm1, float x0, float x1, float x2, float t)
{
    // Catmull-Rom / Hermite
    float c0 = x0;
    float c1 = 0.5f * (x1 - xm1);
    float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

struct OnePole
{
    float z = 0.0f, a = 0.0f;
    void setTime (float seconds, double sr) { a = seconds <= 0.0f ? 0.0f : std::exp (-1.0f / (float) (seconds * sr)); }
    float process (float target) { z = target + a * (z - target); return z; }
};

// TPT state-variable filter (Zavalishin), 12 dB/oct
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    float g = 0.0f, k = 1.41421356f, a1 = 0, a2 = 0, a3 = 0;
    void set (float hz, double sr)
    {
        hz = std::clamp (hz, 10.0f, (float) sr * 0.45f);
        g = std::tan (kPi * hz / (float) sr);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0f; }
    // returns low-pass, writes high-pass
    float process (float v0, float& hp)
    {
        float v3 = v0 - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        hp = v0 - k * v1 - v2;
        return v2;
    }
};

// 8-line feedback delay network with Hadamard mixing and in-loop damping.
class FdnReverb
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        int maxLen = (int) (0.2 * sr) + 8;
        for (auto& l : lines) { l.assign ((size_t) nextPow2 (maxLen), 0.0f); }
        mask = (int) lines[0].size() - 1;
        reset();
        setSize (0.5f);
    }
    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        damp.fill (0.0f);
        pos = 0;
    }
    void setSize (float size01)
    {
        static const float base[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0591f, 0.0671f, 0.0747f };
        float scale = 0.45f + 1.4f * size01;
        float rt60 = 0.5f + 7.5f * size01 * size01;
        for (int i = 0; i < 8; ++i)
        {
            len[(size_t) i] = std::min (mask - 1, (int) (base[i] * scale * (float) sr));
            float secs = (float) len[(size_t) i] / (float) sr;
            gain[(size_t) i] = std::pow (10.0f, -3.0f * secs / rt60);
        }
        dampCoef = 0.25f + 0.4f * (1.0f - size01);
    }
    void process (float in, float& outL, float& outR)
    {
        std::array<float, 8> y;
        for (int i = 0; i < 8; ++i)
        {
            float v = lines[(size_t) i][(size_t) ((pos - len[(size_t) i]) & mask)];
            damp[(size_t) i] += (1.0f - dampCoef) * (v - damp[(size_t) i]); // one-pole low-pass (damping)
            y[(size_t) i] = damp[(size_t) i] * gain[(size_t) i];
        }
        // Fast Walsh-Hadamard (normalised)
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    float a = y[(size_t) j], b = y[(size_t) j + (size_t) h];
                    y[(size_t) j] = a + b;
                    y[(size_t) j + (size_t) h] = a - b;
                }
        const float norm = 0.35355339f;
        for (int i = 0; i < 8; ++i)
            lines[(size_t) i][(size_t) (pos & mask)] = y[(size_t) i] * norm + in * 0.5f;
        outL = (damp[0] - damp[2] + damp[4] - damp[6]) * 0.5f;
        outR = (damp[1] - damp[3] + damp[5] - damp[7]) * 0.5f;
        ++pos;
    }

private:
    double sr = 48000.0;
    std::array<std::vector<float>, 8> lines;
    std::array<int, 8> len {};
    std::array<float, 8> gain {};
    std::array<float, 8> damp {};
    float dampCoef = 0.5f;
    int mask = 0, pos = 0;
};

// First-order ADAA tanh waveshaper.
struct AdaaTanh
{
    float x1 = 0.0f;
    static float F (float x) { float a = std::abs (x); return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f; } // log(cosh(x))
    float process (float x)
    {
        float d = x - x1;
        float y = std::abs (d) < 1.0e-4f ? std::tanh (0.5f * (x + x1)) : (F (x) - F (x1)) / d;
        x1 = x;
        return y;
    }
};

struct Mark { int64_t pos; float period; bool voiced; };
struct Estimate { float period; bool voiced; };

struct Voice
{
    double nextSynth = 0.0;
    bool   active = false;
    float  level = 0.0f;
    float  panL = 1.0f, panR = 1.0f;
    float  driftCents = 0.0f, driftTarget = 0.0f, formantDrift = 0.0f;
    float  lastTs = 0.0f, lastTargetHz = 0.0f;
};
} // namespace

struct PitchEngine::Impl
{
    double sr = 48000.0;
    int latency = 0;
    int Tmax = 0, Tu = 0, Lfix = 0, hop = 0;

    // Input analysis ring
    std::vector<float> in, inLP;
    int inMask = 0;
    int64_t n = 0;                       // absolute index of the current sample
    float lpz1 = 0.0f, lpz2 = 0.0f, lpA = 0.0f;

    // Dry (delayed) path
    std::vector<float> dryL, dryR;
    int dryMask = 0;

    // Pitch
    PitchTracker tracker;
    std::vector<float> frame;
    int hopCounter = 0;
    std::vector<Estimate> est;
    int64_t estCount = 0, estFirstCenter = 0;

    // Marks
    std::vector<Mark> marks;
    int64_t markCount = 0;

    // Freeze capture
    std::vector<float> freezeBuf;
    std::vector<Mark> freezeMarks;
    int numFreezeMarks = 0;
    int64_t freezeBase = 0, freezeInStart = 0, freezeOutStart = 0;
    double freezeLen = 0.0;
    bool frozen = false;

    // Synthesis
    std::array<Voice, kNumVoices> voices;
    std::vector<float> olaL, olaR;
    int olaMask = 0;

    // Pitch-control state
    float corrState = 0.0f;              // semitone correction (Quantize / MIDI)
    float glideNote = 48.0f;
    bool  glideInit = false;
    uint32_t rng = 0x12345678u;

    // MIDI
    std::array<int, 16> held {};
    int numHeld = 0;
    int latched = -1;
    float bendSemis = 0.0f;

    // Chord for MIDI chord harmony (copy of the held notes; kept after release when MIDI latch is on)
    std::array<int, 16> chord {};
    int numChord = 0;
    int chordGen = 0;
    struct ChordCache { int gen = -1; float lead = 0.0f; float target = 0.0f; };
    std::array<ChordCache, 4> chordCache {};

    // Latch off: the chord is whatever is held. Latch on: a chord keeps sounding after release, and the
    // first note pressed after everything was released starts a new chord.
    void syncChord (int newNote = -1, bool wasEmpty = false)
    {
        if (! p.midiLatch)
        {
            if (numChord != numHeld || ! std::equal (held.begin(), held.begin() + numHeld, chord.begin())) ++chordGen;
            numChord = numHeld;
            for (int i = 0; i < numHeld; ++i) chord[(size_t) i] = held[(size_t) i];
            return;
        }
        if (newNote >= 0)
        {
            if (wasEmpty) numChord = 0;
            bool have = false;
            for (int i = 0; i < numChord; ++i) have = have || chord[(size_t) i] == newNote;
            if (! have && numChord < (int) chord.size()) chord[(size_t) numChord++] = newNote;
            ++chordGen;
        }
    }

    // Params + smoothing
    EngineParams p;
    double bpm = 120.0;
    OnePole smMix, smOut, smDrive, smLow, smHigh, smRev, smBend;
    Svf hpL, hpR, lpL, lpR;
    AdaaTanh shL, shR;
    std::array<float, kDispersionStages> apL {}, apR {};
    FdnReverb reverb;
    float lastRevSize = -1.0f;
    float dcL = 0.0f, dcR = 0.0f;

    EngineTelemetry tele;

    // ------------------------------------------------------------------ helpers
    float frand() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (1.0f / 16777216.0f) * 2.0f - 1.0f; }

    float inputAt (int64_t i) const { return in[(size_t) (i & inMask)]; }

    float readInterp (double pos, bool fromFreeze) const
    {
        int64_t i = (int64_t) std::floor (pos);
        float t = (float) (pos - (double) i);
        if (fromFreeze)
        {
            auto at = [this] (int64_t k)
            {
                int64_t j = k - freezeBase;
                if (j < 0 || j >= (int64_t) freezeBuf.size()) return 0.0f;
                return freezeBuf[(size_t) j];
            };
            return cubic (at (i - 1), at (i), at (i + 1), at (i + 2), t);
        }
        return cubic (inputAt (i - 1), inputAt (i), inputAt (i + 1), inputAt (i + 2), t);
    }

    Estimate lookupEst (int64_t t) const
    {
        if (estCount == 0) return { (float) Tu, false };
        int64_t lo = std::max<int64_t> (0, estCount - kEstRing + 1);
        double kf = (double) (t - estFirstCenter) / hop;
        int64_t k = (int64_t) std::floor (kf);
        if (k < lo) return est[(size_t) (lo & (kEstRing - 1))];
        if (k >= estCount - 1) return est[(size_t) ((estCount - 1) & (kEstRing - 1))];
        const auto& a = est[(size_t) (k & (kEstRing - 1))];
        const auto& b = est[(size_t) ((k + 1) & (kEstRing - 1))];
        float frac = (float) (kf - (double) k);
        if (a.voiced && b.voiced) return { a.period + frac * (b.period - a.period), true };
        return frac < 0.5f ? a : b;
    }

    // ------------------------------------------------------------------ setup
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        Tmax = (int) std::ceil (sr / kMinHz);
        Tu = (int) std::round (sr / 200.0);
        Lfix = (int) std::ceil (1.5 * Tmax) + 2;
        hop = std::max (32, (int) std::round (sr * 0.004));
        latency = latencySamplesFor (sr);

        in.assign ((size_t) nextPow2 ((int) (sr * 10.0)), 0.0f);
        inLP.assign (in.size(), 0.0f);
        inMask = (int) in.size() - 1;

        dryL.assign ((size_t) nextPow2 (latency + 8), 0.0f);
        dryR.assign (dryL.size(), 0.0f);
        dryMask = (int) dryL.size() - 1;

        tracker.prepare (sr, kMinHz, kMaxHz);
        frame.assign ((size_t) tracker.getFrameLength(), 0.0f);
        est.assign (kEstRing, {});
        marks.assign (kMarkRing, {});

        freezeBuf.assign ((size_t) (kMaxFreezeSeconds * sr) + (size_t) (6 * Tmax), 0.0f);
        freezeMarks.assign (kMarkRing, {});

        olaL.assign ((size_t) nextPow2 (8 * Tmax + 64), 0.0f);
        olaR.assign (olaL.size(), 0.0f);
        olaMask = (int) olaL.size() - 1;

        // 2-pole low-pass around 1 kHz for glottal peak picking
        lpA = std::exp (-2.0f * kPi * 1000.0f / (float) sr);

        smMix.setTime (0.02f, sr);  smOut.setTime (0.02f, sr);  smDrive.setTime (0.03f, sr);
        smLow.setTime (0.03f, sr);  smHigh.setTime (0.03f, sr); smRev.setTime (0.03f, sr);
        smBend.setTime (0.05f, sr);
        reverb.prepare (sr);
        reset();
    }

    void reset()
    {
        std::fill (in.begin(), in.end(), 0.0f);
        std::fill (inLP.begin(), inLP.end(), 0.0f);
        std::fill (dryL.begin(), dryL.end(), 0.0f);
        std::fill (dryR.begin(), dryR.end(), 0.0f);
        std::fill (olaL.begin(), olaL.end(), 0.0f);
        std::fill (olaR.begin(), olaR.end(), 0.0f);
        n = 0;
        lpz1 = lpz2 = 0.0f;
        hopCounter = 0;
        estCount = 0;
        markCount = 0;
        frozen = false;
        tracker.reset();
        for (auto& v : voices) v = Voice {};
        corrState = 0.0f;
        glideInit = false;
        numHeld = 0;
        latched = -1;
        bendSemis = 0.0f;
        hpL.reset(); hpR.reset(); lpL.reset(); lpR.reset();
        shL = {}; shR = {};
        apL.fill (0.0f); apR.fill (0.0f);
        reverb.reset();
        dcL = dcR = 0.0f;
        smMix.z = p.mix; smOut.z = std::pow (10.0f, p.outputDb / 20.0f);
        smDrive.z = p.drive; smLow.z = p.lowCutHz; smHigh.z = p.highCutHz;
        smRev.z = p.reverb; smBend.z = p.bend;
        tele = {};
    }

    // ------------------------------------------------------------------ analysis
    void runPitchAnalysis()
    {
        const int len = tracker.getFrameLength();
        int64_t start = n - len + 1;
        for (int i = 0; i < len; ++i) frame[(size_t) i] = inputAt (start + i);
        auto r = tracker.analyze (frame.data());

        if (estCount == 0) estFirstCenter = n - len / 2;
        Estimate e;
        e.voiced = r.voiced;
        e.period = r.voiced ? std::clamp (r.period, 2.0f, (float) Tmax) : (float) Tu;
        est[(size_t) (estCount & (kEstRing - 1))] = e;
        ++estCount;
    }

    void placeMarks()
    {
        // Marks may run a little past the newest pitch estimate, but never past the input
        if (estCount == 0) return;
        const int64_t newestCentre = estFirstCenter + (estCount - 1) * (int64_t) hop;
        const int64_t limit = std::min<int64_t> (n - 2, newestCentre + (int64_t) (0.4 * Tmax));
        for (int guard = 0; guard < 64; ++guard)
        {
            if (markCount == 0)
            {
                if (limit < 0) return;
                marks[0] = { limit, (float) Tu, false };
                markCount = 1;
                continue;
            }
            const Mark& last = marks[(size_t) ((markCount - 1) & (kMarkRing - 1))];
            Estimate e = lookupEst (last.pos + (int64_t) (last.voiced ? last.period : (float) Tu));
            Mark m;
            if (e.voiced)
            {
                const float per = e.period;
                int64_t lo, hi;
                if (last.voiced)
                {
                    lo = last.pos + (int64_t) std::floor (0.8f * per);
                    hi = last.pos + (int64_t) std::ceil (1.2f * per);
                }
                else
                {
                    lo = last.pos + std::max<int64_t> (2, Tu / 2);
                    hi = lo + (int64_t) std::ceil (per);
                }
                if (hi + 2 > limit) return;
                int64_t best = lo;
                float bestV = -1.0e9f;
                for (int64_t i = lo; i <= hi; ++i)
                {
                    float v = inLP[(size_t) (i & inMask)];
                    if (v > bestV) { bestV = v; best = i; }
                }
                m = { best, per, true };
            }
            else
            {
                int64_t pos = last.pos + Tu;
                if (pos > limit) return;
                m = { pos, (float) Tu, false };
            }
            marks[(size_t) (markCount & (kMarkRing - 1))] = m;
            ++markCount;
        }
    }

    // Nearest usable mark to an input time. Returns false when nothing is usable.
    bool findMark (double target, Mark& out) const
    {
        const Mark* arr = frozen ? freezeMarks.data() : marks.data();
        int64_t first, count;
        if (frozen) { first = 0; count = numFreezeMarks; }
        else        { first = std::max<int64_t> (0, markCount - kMarkRing + 8); count = markCount; }
        if (count - first < 1) return false;

        auto at = [&] (int64_t i) -> const Mark& { return frozen ? arr[i] : arr[i & (kMarkRing - 1)]; };

        int64_t lo = first, hi = count - 1;
        if ((double) at (lo).pos >= target) hi = lo;
        else
        {
            while (hi - lo > 1)
            {
                int64_t mid = (lo + hi) / 2;
                if ((double) at (mid).pos <= target) lo = mid; else hi = mid;
            }
            if (std::abs ((double) at (hi).pos - target) < std::abs ((double) at (lo).pos - target)) lo = hi;
        }

        if (! frozen)
        {
            // Make sure the grain's input span has already arrived
            while (lo > first)
            {
                const Mark& m = at (lo);
                float span = m.voiced ? m.period : 2.0f * (float) Tu;
                if ((double) m.pos + span + 3.0 <= (double) n) break;
                --lo;
            }
            const Mark& m = at (lo);
            float span = m.voiced ? m.period : 2.0f * (float) Tu;
            if ((double) m.pos + span + 3.0 > (double) n) return false;
        }
        out = at (lo);
        return true;
    }

    // ------------------------------------------------------------------ pitch control
    const Scale& scale() const { return scaleTable()[(size_t) std::clamp (p.scale, 0, 10)]; }

    int leadMidiNote() const
    {
        if (numHeld > 0) return held[(size_t) numHeld - 1];
        return p.midiLatch ? latched : -1;
    }

    // Lead target as an absolute MIDI pitch. update=true advances the smoothing state.
    float leadTarget (float inMidi, float dtSec, bool update)
    {
        auto smooth = [dtSec] (float& state, float target, float ms)
        {
            if (ms <= 0.5f) { state = target; return; }
            float a = 1.0f - std::exp (-dtSec / (ms * 0.001f));
            state += a * (target - state);
        };

        switch (p.mode)
        {
            case 1: // Quantize
            {
                float desired = quantizeToScale (inMidi + p.pitchSemis, p.key, scale());
                // Flex-tune: leave notes that are already close to the scale note alone
                if (std::abs (desired - (inMidi + p.pitchSemis)) < p.flexCents * 0.01f) desired = inMidi + p.pitchSemis;
                if (update) smooth (corrState, (desired - inMidi) * p.tuneAmount, p.retuneMs);
                return inMidi + corrState;
            }
            case 2: // Robot
            {
                float target = (float) p.robotNote + p.pitchSemis;
                if (! glideInit) { glideNote = target; glideInit = true; }
                if (update) smooth (glideNote, target, p.glideMs);
                return glideNote;
            }
            case 3: // MIDI
            {
                int note = leadMidiNote();
                if (note >= 0)
                {
                    float target = (float) note + p.pitchSemis + bendSemis;
                    if (! glideInit) { glideNote = target; glideInit = true; }
                    if (update)
                    {
                        smooth (glideNote, target, p.glideMs);
                        smooth (corrState, glideNote - inMidi, p.retuneMs);
                    }
                    return inMidi + corrState;
                }
                if (update) smooth (corrState, p.pitchSemis, p.retuneMs);
                return inMidi + corrState;
            }
            default: // Transpose
                if (update) corrState = p.pitchSemis;
                return inMidi + p.pitchSemis;
        }
    }

    // Rank of a voice in the chord harmony: voices 3, 4 first, then 1, 2
    static int chordRank (int voiceIndex) { return voiceIndex == 3 ? 0 : voiceIndex == 4 ? 1 : voiceIndex == 1 ? 2 : 3; }

    // Chord tone for a harmony voice. The choice is held until the lead moves by more than ~0.7 st
    // (or the chord changes), so vibrato does not make a voice jump between chord tones.
    float chordTarget (int voiceIndex, float lead)
    {
        const int k = chordRank (voiceIndex);
        auto& cc = chordCache[(size_t) k];
        if (cc.gen == chordGen && std::abs (lead - cc.lead) < 0.7f) return cc.target;

        int pcMask = 0;
        for (int i = 0; i < numChord; ++i) pcMask |= 1 << (((chord[(size_t) i] % 12) + 12) % 12);
        const int leadNote = (int) std::lround (lead);
        const int leadPc = ((leadNote % 12) + 12) % 12;

        // all chord notes within two octaves of the lead, other than the lead's own pitch
        std::array<int, 64> cands {};
        int nc = 0;
        for (int n = leadNote - 24; n <= leadNote + 24 && nc < (int) cands.size(); ++n)
            if ((pcMask >> (((n % 12) + 12) % 12)) & 1 && std::abs ((float) n - lead) > 0.8f)
                cands[(size_t) nc++] = n;

        auto pick = [&] (int dir, int idx, bool distinctOnly) -> int   // dir +1 above, -1 below, 0 closest
        {
            std::array<int, 64> sel {};
            int ns = 0;
            for (int i = 0; i < nc; ++i)
            {
                const int n = cands[(size_t) i];
                if (dir > 0 && (float) n < lead) continue;
                if (dir < 0 && (float) n > lead) continue;
                if (distinctOnly && ((n % 12) + 12) % 12 == leadPc) continue;
                sel[(size_t) ns++] = n;
            }
            if (ns == 0) return -1000;
            if (dir < 0) std::reverse (sel.begin(), sel.begin() + ns);                       // nearest first
            else if (dir == 0)
                std::stable_sort (sel.begin(), sel.begin() + ns, [lead] (int a, int b) { return std::abs ((float) a - lead) < std::abs ((float) b - lead); });
            return idx < ns ? sel[(size_t) idx] : -1000;
        };

        int dir = 1, idx = k;
        switch (p.chordVoicing)
        {
            case 1: dir = -1; break;
            case 2: dir = (k % 2 == 0) ? 1 : -1; idx = k / 2; break;
            case 3: dir = 0; break;
            default: break;
        }
        int note = pick (dir, idx, true);
        if (note == -1000) note = pick (dir, idx, false);                 // chord has fewer notes than voices: double up
        if (note == -1000) note = pick (dir, 0, false);
        if (note == -1000) note = pick (0, 0, false);
        cc.gen = chordGen; cc.lead = lead;
        cc.target = note == -1000 ? lead : (float) note;
        return cc.target;
    }

    float harmonyTarget (int voiceIndex, float lead)
    {
        if (p.chordHarm && numChord > 0) return chordTarget (voiceIndex, lead);
        // In MIDI mode extra held notes drive the harmony voices
        if (p.mode == 3 && numHeld > 1)
        {
            int extra = voiceIndex == 3 ? 2 : 3; // second-newest, third-newest
            if (numHeld >= extra) return (float) held[(size_t) (numHeld - extra)] + p.pitchSemis + bendSemis;
        }
        const int steps = voiceIndex == 3 ? p.harm1 : p.harm2;
        const Scale& s = scale();
        int deg = nearestDegree (lead, p.key, s);
        int offset = degreeToMidi (deg + steps, p.key, s) - degreeToMidi (deg, p.key, s);
        return lead + (float) offset;
    }

    float voiceLevel (int v) const
    {
        switch (v)
        {
            case 0: return 1.0f;
            case 1: return p.chordHarm ? (numChord > 0 ? p.harm3Level : 0.0f) : p.octDown;
            case 2: return p.chordHarm ? (numChord > 0 ? p.harm4Level : 0.0f) : p.octUp;
            case 3:
            case 4:
            {
                if (p.chordHarm) return numChord > 0 ? (v == 3 ? p.harm1Level : p.harm2Level) : 0.0f;
                float lvl = v == 3 ? p.harm1Level : p.harm2Level;
                if (p.mode == 3 && numHeld >= (v == 3 ? 2 : 3)) lvl = std::max (lvl, 0.75f);
                return lvl;
            }
            default: return 0.0f;
        }
    }

    // ------------------------------------------------------------------ synthesis
    void scheduleGrain (int vi)
    {
        Voice& v = voices[(size_t) vi];
        const double s = v.nextSynth;

        double target;
        if (frozen)
        {
            double rel = std::fmod (s - (double) freezeOutStart, freezeLen);
            if (rel < 0.0) rel += freezeLen;
            target = (double) freezeInStart + rel;
        }
        else
            target = s - (double) latency;

        Mark m;
        if (! findMark (target, m))
        {
            v.nextSynth += Tu;
            return;
        }

        const float Ta = m.voiced ? m.period : (float) Tu;
        float Ts = Ta;
        float fr = std::exp2 (p.formantSemis / 12.0f);
        float gain = v.level;
        float targetHz = 0.0f;

        if (m.voiced)
        {
            const float inHz = (float) sr / Ta;
            const float inMidi = hzToMidi (inHz);
            const float dt = (vi == 0 ? std::max (v.lastTs, Ta) : Ta) / (float) sr;
            float lead = leadTarget (inMidi, dt, vi == 0);
            float tgt = lead;
            if (vi == 1) tgt = p.chordHarm ? harmonyTarget (vi, lead) : lead - 12.0f;
            else if (vi == 2) tgt = p.chordHarm ? harmonyTarget (vi, lead) : lead + 12.0f;
            else if (vi >= 3) tgt = harmonyTarget (vi, lead);

            if (vi > 0 && p.humanize > 0.0f)
            {
                // Slow random drift so layered voices don't phase like a chorus pedal
                if (std::abs (v.driftCents - v.driftTarget) < 0.5f) v.driftTarget = frand() * 18.0f * p.humanize;
                v.driftCents += (v.driftTarget - v.driftCents) * std::min (1.0f, dt * 2.5f);
                tgt += v.driftCents * 0.01f;
            }

            targetHz = std::clamp (midiToHz (tgt), 20.0f, 2400.0f);
            Ts = std::clamp ((float) sr / targetHz, 2.0f, 4.0f * (float) Tmax);
            if (p.link) fr *= Ta / Ts;
            if (vi > 0) fr *= std::exp2 (v.formantDrift * p.humanize / 12.0f);

            if (vi == 0)
            {
                tele.detectedHz = inHz;
                tele.targetHz = targetHz;
                tele.voiced = true;
            }
        }
        else
        {
            if (vi != 0) gain = 0.0f;   // layered voices stay silent on breaths and consonants
            if (vi == 0) { tele.voiced = false; tele.detectedHz = 0.0f; tele.targetHz = 0.0f; }
        }

        fr = std::clamp (fr, 0.25f, 4.0f);

        float Hin, Hout;
        if (m.voiced)
        {
            Hin = Ta;
            Hout = Hin / fr;
            if (Hout > 1.5f * Ta) { Hout = 1.5f * Ta; Hin = Hout * fr; }
        }
        else
        {
            Hout = (float) Tu;
            Hin = std::min ((float) Tu * fr, 2.0f * (float) Tu);
        }

        v.lastTs = Ts;
        v.nextSynth += Ts;
        // When the voice is not being re-pitched (unity, or unvoiced pass-through) pull the
        // synthesis grid onto the analysis marks so the wet signal stays phase-aligned with
        // the dry one (clean parallel blending, transparent at 0 st).
        if (! frozen && std::abs (Ts - Ta) < 0.0006f * Ta)
        {
            const double err = ((double) m.pos + (double) latency) - s;
            if (std::abs (err) < 0.75 * Ta) v.nextSynth += 0.5 * err;
        }
        if (gain <= 1.0e-5f) return;

        gain *= std::clamp (std::sqrt (Ts / Hout), 0.3f, 1.6f);

        // Harmonics: a second copy half a period later, inverted (odd only) or not (even only)
        const float h = m.voiced ? p.harmonics : 0.0f;
        const float mainGain = gain / (1.0f + 0.5f * std::abs (h));

        const float gamma = std::exp2 (p.alpha);   // 0.5..2, 1 = linear (pure formant shift)
        writeGrain (s, (double) m.pos, Hin, Hout, gamma, mainGain, v.panL, v.panR);
        if (std::abs (h) > 0.005f)
            writeGrain (s + 0.5 * Ts, (double) m.pos, Hin, Hout, gamma, mainGain * h, v.panL, v.panR);
    }

    void writeGrain (double centre, double srcPos, float Hin, float Hout, float gamma, float gain, float pl, float pr)
    {
        const int64_t j0 = (int64_t) std::ceil (centre - Hout);
        const int64_t j1 = (int64_t) std::floor (centre + Hout);
        const float invH = 1.0f / Hout;
        const bool linear = std::abs (gamma - 1.0f) < 1.0e-3f;
        const float gl = gain * pl, gr = gain * pr;
        for (int64_t j = std::max (j0, n); j <= j1; ++j)
        {
            float u = (float) ((double) j - centre) * invH;
            float w = 0.5f + 0.5f * std::cos (kPi * u);
            float off = linear ? u : std::copysign (std::pow (std::abs (u), gamma), u);
            float x = readInterp (srcPos + (double) (off * Hin), frozen) * w;
            olaL[(size_t) (j & olaMask)] += x * gl;
            olaR[(size_t) (j & olaMask)] += x * gr;
        }
    }

    void updateFreeze()
    {
        if (p.freeze && ! frozen)
        {
            double L = (double) p.freezeBeats * 60.0 / std::max (bpm, 20.0) * sr;
            L = std::clamp (L, 0.03 * sr, (double) kMaxFreezeSeconds * sr);
            freezeLen = L;
            freezeOutStart = n;
            freezeInStart = n - latency - (int64_t) L;
            freezeBase = freezeInStart - 2 * Tmax;
            for (size_t i = 0; i < freezeBuf.size(); ++i) freezeBuf[i] = inputAt (freezeBase + (int64_t) i);

            numFreezeMarks = 0;
            int64_t first = std::max<int64_t> (0, markCount - kMarkRing + 8);
            for (int64_t i = first; i < markCount && numFreezeMarks < kMarkRing; ++i)
            {
                const Mark& mk = marks[(size_t) (i & (kMarkRing - 1))];
                if (mk.pos >= freezeInStart && (double) mk.pos < (double) freezeInStart + L)
                    freezeMarks[(size_t) numFreezeMarks++] = mk;
            }
            frozen = numFreezeMarks > 0;
        }
        else if (! p.freeze && frozen)
            frozen = false;
    }

    void updateVoiceRouting()
    {
        static const float pans[kNumVoices] = { 0.0f, -0.35f, 0.35f, -0.8f, 0.8f };
        for (int vi = 0; vi < kNumVoices; ++vi)
        {
            Voice& v = voices[(size_t) vi];
            v.level = voiceLevel (vi);
            bool shouldBeActive = v.level > 1.0e-4f;
            if (shouldBeActive && ! v.active)
            {
                v.nextSynth = (double) (n + Lfix);
                v.formantDrift = frand() * 0.35f;
                v.driftCents = v.driftTarget = 0.0f;
            }
            v.active = shouldBeActive;
            if (vi == 0) { v.panL = v.panR = 1.0f; continue; }
            float pan = pans[vi] * p.width;
            float th = (pan + 1.0f) * kPi * 0.25f;
            v.panL = std::cos (th) * 1.41421356f;
            v.panR = std::sin (th) * 1.41421356f;
        }
    }

    // ------------------------------------------------------------------ main loop
    void process (float* L, float* R, int num)
    {
        updateVoiceRouting();
        updateFreeze();
        tele.frozen = frozen;
        tele.midiNote = p.mode == 3 ? leadMidiNote() : -1;
        tele.chordMask = 0;
        for (int i = 0; i < numChord; ++i) tele.chordMask |= 1 << (((chord[(size_t) i] % 12) + 12) % 12);

        if (std::abs (p.reverbSize - lastRevSize) > 0.002f) { reverb.setSize (p.reverbSize); lastRevSize = p.reverbSize; }

        const float outTarget = std::pow (10.0f, p.outputDb / 20.0f);

        for (int i = 0; i < num; ++i)
        {
            const float xl = L[i];
            const float xr = R ? R[i] : xl;
            const float mono = 0.5f * (xl + xr);

            // --- analysis input
            in[(size_t) (n & inMask)] = mono;
            lpz1 = mono + lpA * (lpz1 - mono);
            lpz2 = lpz1 + lpA * (lpz2 - lpz1);
            inLP[(size_t) (n & inMask)] = lpz2;
            dryL[(size_t) (n & dryMask)] = xl;
            dryR[(size_t) (n & dryMask)] = xr;

            if (++hopCounter >= hop)
            {
                hopCounter = 0;
                runPitchAnalysis();
            }
            if ((n & 15) == 0) placeMarks();

            // --- synthesis
            for (int vi = 0; vi < kNumVoices; ++vi)
            {
                Voice& v = voices[(size_t) vi];
                if (! v.active) continue;
                int guard = 0;
                while (v.nextSynth - Lfix <= (double) n && guard++ < 64)
                    scheduleGrain (vi);
            }

            float wl = olaL[(size_t) (n & olaMask)];
            float wr = olaR[(size_t) (n & olaMask)];
            olaL[(size_t) (n & olaMask)] = 0.0f;
            olaR[(size_t) (n & olaMask)] = 0.0f;

            // --- Bend: dispersive all-pass chain (a = 1 is transparent)
            const float bend = smBend.process (p.bend);
            if (bend > 1.0e-4f)
            {
                const float a = 1.0f - 0.75f * bend;
                for (int s = 0; s < kDispersionStages; ++s)
                {
                    float yl = a * wl + apL[(size_t) s];
                    apL[(size_t) s] = wl - a * yl;
                    wl = yl;
                    float yr = a * wr + apR[(size_t) s];
                    apR[(size_t) s] = wr - a * yr;
                    wr = yr;
                }
            }

            // --- Drive
            const float drive = smDrive.process (p.drive);
            if (drive > 1.0e-4f)
            {
                const float g = std::pow (10.0f, drive * 30.0f / 20.0f);
                const float makeup = 0.5f / std::tanh (0.5f * g);
                const float blend = std::min (1.0f, drive * 4.0f);
                float sl = shL.process (wl * g) * makeup;
                float sr2 = shR.process (wr * g) * makeup;
                wl += blend * (sl - wl);
                wr += blend * (sr2 - wr);
            }
            else
            {
                shL.x1 = 0.0f; shR.x1 = 0.0f;
            }

            // --- Filters (coefficients every 16 samples)
            const float lowHz = smLow.process (p.lowCutHz);
            const float highHz = smHigh.process (p.highCutHz);
            if ((i & 15) == 0)
            {
                hpL.set (lowHz, sr); hpR.set (lowHz, sr);
                lpL.set (highHz, sr); lpR.set (highHz, sr);
            }
            float hp;
            if (lowHz > 20.5f) { hpL.process (wl, hp); wl = hp; hpR.process (wr, hp); wr = hp; }
            if (highHz < 19900.0f) { wl = lpL.process (wl, hp); wr = lpR.process (wr, hp); }

            // --- Reverb
            const float rev = smRev.process (p.reverb);
            if (rev > 1.0e-4f || p.reverb > 0.0f)
            {
                float rl, rr;
                reverb.process (0.5f * (wl + wr), rl, rr);
                wl = wl * (1.0f - 0.35f * rev) + rl * rev;
                wr = wr * (1.0f - 0.35f * rev) + rr * rev;
            }

            // --- Mix with latency-aligned dry
            const int64_t dIdx = n - latency;
            const float dl = dryL[(size_t) (dIdx & dryMask)];
            const float dr = dryR[(size_t) (dIdx & dryMask)];
            const float mix = smMix.process (p.mix);
            const float og = smOut.process (outTarget);
            float ol = (dl + mix * (wl - dl)) * og;
            float orr = (dr + mix * (wr - dr)) * og;
            if (! std::isfinite (ol)) ol = 0.0f;
            if (! std::isfinite (orr)) orr = 0.0f;
            L[i] = ol;
            if (R) R[i] = orr;
            ++n;
        }
    }
};

// ====================================================================== public API
PitchEngine::PitchEngine() : impl (std::make_unique<Impl>()) {}
PitchEngine::~PitchEngine() = default;

int PitchEngine::latencySamplesFor (double sampleRate)
{
    const double Tmax = std::ceil (sampleRate / kMinHz);
    return (int) std::ceil (2.6 * Tmax + 0.004 * sampleRate);
}

void PitchEngine::prepare (double sampleRate, int) { impl->prepare (sampleRate); }
void PitchEngine::reset() { impl->reset(); }
int PitchEngine::getLatencySamples() const { return impl->latency; }

void PitchEngine::setParams (const EngineParams& p)
{
    auto& d = *impl;
    d.p = p;
    d.syncChord();
    static const float ranges[4][2] = { { 65.0f, 500.0f }, { 75.0f, 900.0f }, { 110.0f, 1400.0f }, { 65.0f, 1400.0f } };
    const int r = std::clamp (p.range, 0, 3);
    d.tracker.setRange (ranges[r][0], ranges[r][1]);
    d.tracker.setSensitivity (p.sensitivity);
    if (p.mode != 2 && p.mode != 3) d.glideInit = false;
}

void PitchEngine::setTempo (double bpm) { if (bpm > 0.0) impl->bpm = bpm; }

void PitchEngine::noteOn (int note, float)
{
    auto& d = *impl;
    const bool wasEmpty = d.numHeld == 0;
    for (int i = 0; i < d.numHeld; ++i)
        if (d.held[(size_t) i] == note)
        {
            std::memmove (&d.held[(size_t) i], &d.held[(size_t) i + 1], sizeof (int) * (size_t) (d.numHeld - i - 1));
            --d.numHeld;
            break;
        }
    if (d.numHeld == (int) d.held.size())
    {
        std::memmove (&d.held[0], &d.held[1], sizeof (int) * (d.held.size() - 1));
        --d.numHeld;
    }
    d.held[(size_t) d.numHeld++] = note;
    d.latched = note;
    d.syncChord (note, wasEmpty);
}

void PitchEngine::noteOff (int note)
{
    auto& d = *impl;
    for (int i = 0; i < d.numHeld; ++i)
        if (d.held[(size_t) i] == note)
        {
            std::memmove (&d.held[(size_t) i], &d.held[(size_t) i + 1], sizeof (int) * (size_t) (d.numHeld - i - 1));
            --d.numHeld;
            break;
        }
    d.syncChord();
}

void PitchEngine::allNotesOff() { impl->numHeld = 0; impl->latched = -1; impl->numChord = 0; ++impl->chordGen; }
void PitchEngine::pitchBend (float semis) { impl->bendSemis = semis; }

void PitchEngine::process (float* left, float* right, int numSamples) { impl->process (left, right, numSamples); }

EngineTelemetry PitchEngine::getTelemetry() const { return impl->tele; }
} // namespace vs::dsp
