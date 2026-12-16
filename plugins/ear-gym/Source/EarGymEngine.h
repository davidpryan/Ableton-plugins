// Ear Gym engine: question generation, progress tracking and the training-sound renderer.
// JUCE-free so it can be unit-tested on its own (Tests/engine_test.cpp).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace eargym
{
enum Exercise { Intervals = 0, Chords, EqFreq, Compression, Timing, NumExercises };
constexpr int MaxLevel = 5;

inline const char* exerciseName (int ex)
{
    static const char* n[] = { "Intervals", "Chords", "EQ Frequency", "Compression", "Timing" };
    return n[std::clamp (ex, 0, NumExercises - 1)];
}
inline const char* exercisePrompt (int ex)
{
    static const char* n[] = { "Which interval do you hear?", "What chord quality is this?",
                               "Where is the EQ boost or cut? (A = flat, B = EQ'd)",
                               "How much compression is on? (A = untouched, B = compressed)",
                               "The snare in bar 2 is... (listen to the backbeat)" };
    return n[std::clamp (ex, 0, NumExercises - 1)];
}
inline bool isLoopExercise (int ex) { return ex == EqFreq || ex == Compression; }

// ------------------------------------------------------------------ choices
inline const char* intervalName (int s)
{
    static const char* n[] = { "Unison", "m2", "M2", "m3", "M3", "P4", "Tritone", "P5", "m6", "M6", "m7", "M7", "P8" };
    return n[std::clamp (s, 0, 12)];
}
inline const char* intervalLong (int s)
{
    static const char* n[] = { "Unison", "Minor 2nd", "Major 2nd", "Minor 3rd", "Major 3rd", "Perfect 4th", "Tritone",
                               "Perfect 5th", "Minor 6th", "Major 6th", "Minor 7th", "Major 7th", "Octave" };
    return n[std::clamp (s, 0, 12)];
}
inline const std::vector<int>& chordIntervals (int quality)
{
    static const std::vector<std::vector<int>> c = {
        { 0, 4, 7 }, { 0, 3, 7 }, { 0, 3, 6 }, { 0, 4, 8 }, { 0, 4, 7, 10 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 5, 7 }, { 0, 2, 7 } };
    return c[(size_t) std::clamp (quality, 0, 8)];
}
inline const char* chordName (int q)
{
    static const char* n[] = { "Major", "Minor", "Dim", "Aug", "Dom 7", "Maj 7", "Min 7", "Sus4", "Sus2" };
    return n[std::clamp (q, 0, 8)];
}
inline const std::array<float, 9>& eqBands()
{
    static const std::array<float, 9> f = { 63.f, 125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f, 16000.f };
    return f;
}
inline const char* eqBandName (int b)
{
    static const char* n[] = { "63 Hz", "125 Hz", "250 Hz", "500 Hz", "1 kHz", "2 kHz", "4 kHz", "8 kHz", "16 kHz" };
    return n[std::clamp (b, 0, 8)];
}
inline const char* compName (int a)
{
    static const char* n[] = { "None", "Light", "Medium", "Heavy", "Squash" };
    return n[std::clamp (a, 0, 4)];
}
inline const char* timingName (int a)
{
    static const char* n[] = { "Early", "On time", "Late" };
    return n[std::clamp (a, 0, 2)];
}
inline const char* choiceLabel (int ex, int v)
{
    switch (ex)
    {
        case Intervals: return intervalName (v);
        case Chords: return chordName (v);
        case EqFreq: return eqBandName (v);
        case Compression: return compName (v);
        default: return timingName (v);
    }
}

// Order in which answers are introduced as the level rises.
inline const std::vector<int>& choiceOrder (int ex)
{
    static const std::vector<int> iv = { 7, 12, 4, 3, 5, 2, 8, 9, 10, 11, 1, 6 };
    static const std::vector<int> ch = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
    static const std::vector<int> eq = { 4, 2, 6, 1, 5, 3, 7, 0, 8 };
    static const std::vector<int> cp = { 0, 3, 2, 1, 4 };
    static const std::vector<int> tm = { 0, 1, 2 };
    switch (ex) { case Intervals: return iv; case Chords: return ch; case EqFreq: return eq; case Compression: return cp; default: return tm; }
}
inline int choiceCount (int ex, int level)
{
    static const int n[NumExercises][MaxLevel] = { { 4, 6, 8, 10, 12 }, { 2, 3, 4, 6, 9 }, { 3, 5, 7, 9, 9 }, { 2, 3, 4, 5, 5 }, { 3, 3, 3, 3, 3 } };
    return n[std::clamp (ex, 0, NumExercises - 1)][std::clamp (level, 1, MaxLevel) - 1];
}
// Answers available at a level, sorted ascending (the order the buttons are shown in).
inline std::vector<int> activeChoices (int ex, int level)
{
    auto& o = choiceOrder (ex);
    std::vector<int> v (o.begin(), o.begin() + choiceCount (ex, level));
    std::sort (v.begin(), v.end());
    return v;
}
inline float eqGainForLevel (int level) { static const float g[] = { 12.f, 10.f, 8.f, 6.f, 4.f }; return g[std::clamp (level, 1, MaxLevel) - 1]; }
inline float timingOffsetForLevel (int level) { static const float g[] = { 60.f, 35.f, 20.f, 12.f, 7.f }; return g[std::clamp (level, 1, MaxLevel) - 1]; }

// ------------------------------------------------------------------ questions
struct Rng
{
    uint32_t s = 2463534242u;
    explicit Rng (uint32_t seed = 1) { s = seed * 2654435761u + 88172645u; if (s == 0) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    int range (int n) { return n <= 1 ? 0 : (int) (next() % (uint32_t) n); }
    float uni() { return (float) (next() >> 8) * (1.f / 16777216.f); }
};

struct Question
{
    bool valid = false;
    int ex = 0, level = 1, answer = 0;
    int rootMidi = 60, dir = 0;      // dir: 0 ascending, 1 descending, 2 harmonic
    int inversion = 0;
    float gainDb = 0.f;              // EQ boost (+) or cut (-)
    float bpm = 100.f, offsetMs = 0.f;
};

struct Stats
{
    int attempts = 0, correct = 0, streak = 0, best = 0, level = 1;
    uint32_t recent = 0;   // last results, bit 0 = newest (1 = correct)
    int recentCount = 0;
    std::array<int, 16> tot {}, ok {};
    double accuracy() const { return attempts ? (double) correct / attempts : 0.0; }
    int recentCorrect (int window = 8) const
    {
        int c = 0;
        for (int i = 0; i < std::min (window, recentCount); ++i) c += (int) ((recent >> i) & 1u);
        return c;
    }
};

class Trainer
{
public:
    explicit Trainer (uint32_t seed = 12345) : rng (seed) {}

    // dirMode: 0 asc, 1 desc, 2 harmonic, 3 random
    Question make (int ex, int level, int dirMode)
    {
        Question q; q.valid = true; q.ex = std::clamp (ex, 0, NumExercises - 1); q.level = std::clamp (level, 1, MaxLevel);
        auto ch = activeChoices (q.ex, q.level);
        q.answer = ch[(size_t) rng.range ((int) ch.size())];
        if (q.ex == lastEx && ch.size() > 1 && q.answer == lastAnswer) q.answer = ch[(size_t) rng.range ((int) ch.size())];  // soften repeats
        lastEx = q.ex; lastAnswer = q.answer;
        switch (q.ex)
        {
            case Intervals:
                q.rootMidi = 48 + rng.range (25);
                q.dir = dirMode >= 3 ? rng.range (3) : std::clamp (dirMode, 0, 2);
                break;
            case Chords:
                q.rootMidi = 45 + rng.range (20);
                q.inversion = q.level >= 4 ? rng.range ((int) chordIntervals (q.answer).size()) : 0;
                break;
            case EqFreq:
                q.gainDb = eqGainForLevel (q.level);
                if (q.level >= 3 && rng.range (2) == 1) q.gainDb = -q.gainDb;
                break;
            case Compression: break;
            default:
                q.bpm = 90.f + (float) rng.range (41);
                q.offsetMs = q.answer == 0 ? -timingOffsetForLevel (q.level) : q.answer == 2 ? timingOffsetForLevel (q.level) : 0.f;
                break;
        }
        return q;
    }

    // Returns +1 if the level went up, -1 if it went down, 0 otherwise (only moves when autoLevel).
    int record (int ex, int answerValue, bool correct, bool autoLevel)
    {
        auto& s = stats[(size_t) ex];
        ++s.attempts; if (correct) { ++s.correct; ++s.streak; s.best = std::max (s.best, s.streak); } else s.streak = 0;
        const size_t idx = (size_t) std::clamp (answerValue, 0, 15);
        ++s.tot[idx]; if (correct) ++s.ok[idx];
        s.recent = (s.recent << 1) | (correct ? 1u : 0u); s.recentCount = std::min (s.recentCount + 1, 16);
        if (! autoLevel) return 0;
        if (s.recentCount >= 8)
        {
            const int c = s.recentCorrect (8);
            if (c >= 7 && s.level < MaxLevel) { ++s.level; s.recent = 0; s.recentCount = 0; return 1; }
            if (c <= 3 && s.level > 1) { --s.level; s.recent = 0; s.recentCount = 0; return -1; }
        }
        return 0;
    }

    void reset() { for (auto& s : stats) s = Stats(); }

    std::string serialize() const
    {
        std::ostringstream o; o << "EG1";
        for (auto& s : stats)
        {
            o << ' ' << s.attempts << ' ' << s.correct << ' ' << s.streak << ' ' << s.best << ' ' << s.level << ' ' << s.recent << ' ' << s.recentCount;
            for (int v : s.tot) o << ' ' << v;
            for (int v : s.ok) o << ' ' << v;
        }
        return o.str();
    }
    bool deserialize (const std::string& str)
    {
        std::istringstream in (str); std::string tag; in >> tag;
        if (tag != "EG1") return false;
        std::array<Stats, NumExercises> tmp;
        for (auto& s : tmp)
        {
            long long r = 0;
            if (! (in >> s.attempts >> s.correct >> s.streak >> s.best >> s.level >> r >> s.recentCount)) return false;
            s.recent = (uint32_t) r;
            for (auto& v : s.tot) if (! (in >> v)) return false;
            for (auto& v : s.ok) if (! (in >> v)) return false;
            s.level = std::clamp (s.level, 1, MaxLevel); s.recentCount = std::clamp (s.recentCount, 0, 16);
            s.attempts = std::max (0, s.attempts); s.correct = std::clamp (s.correct, 0, s.attempts);
        }
        stats = tmp; return true;
    }

    std::array<Stats, NumExercises> stats;
private:
    Rng rng; int lastEx = -1, lastAnswer = -1;
};

// ------------------------------------------------------------------ sound events
struct Event { int64_t at = 0; int kind = 0; float freq = 0.f, dur = 0.f, vel = 1.f; int tag = 0; };   // kind: 0 tone, 1 kick, 2 snare, 3 hat
constexpr int MaxEvents = 96;
using EventList = std::array<Event, MaxEvents>;

inline float midiToHz (float m) { return 440.f * std::pow (2.f, (m - 69.f) / 12.f); }

// Builds the schedule for a question (or its reference). Returns the event count and, for loops, the loop length in samples.
inline int buildEvents (const Question& q, bool reference, double sr, EventList& out, int64_t& loopLen)
{
    int n = 0; loopLen = 0;
    auto add = [&] (double sec, int kind, float freq, float dur, float vel, int tag = 0)
    {
        if (n < MaxEvents) { Event e; e.at = (int64_t) std::llround (sec * sr); e.kind = kind; e.freq = freq; e.dur = dur; e.vel = vel; e.tag = tag; out[(size_t) n++] = e; }
    };
    auto groove = [&] (float bpm, float shiftMs, bool bass)
    {
        const double beat = 60.0 / bpm;
        for (int k = 0; k < 8; ++k)
        {
            if ((k & 1) == 0) add (k * beat, 1, 0.f, 0.25f, 1.f);
            else add (k * beat + (k == 5 ? shiftMs * 0.001 : 0.0), 2, 0.f, 0.2f, 0.9f, k == 5 ? 1 : 0);
            add (k * beat, 3, 0.f, 0.06f, 0.55f); add (k * beat + beat * 0.5, 3, 0.f, 0.06f, 0.4f);
            if (bass && (k & 1) == 0) add (k * beat, 0, midiToHz (k % 4 == 0 ? 33.f : 36.f), (float) beat * 0.9f, 0.9f, 2);
        }
        loopLen = (int64_t) std::llround (8 * beat * sr);
    };

    switch (q.ex)
    {
        case Intervals:
        {
            const float lo = (float) q.rootMidi, hi = lo + (float) q.answer;
            if (reference) { add (0.0, 0, midiToHz (lo), 1.0f, 1.f); break; }
            if (q.dir == 2) { add (0.0, 0, midiToHz (lo), 1.7f, 1.f); add (0.0, 0, midiToHz (hi), 1.7f, 1.f); }
            else
            {
                const float a = q.dir == 1 ? hi : lo, b = q.dir == 1 ? lo : hi;
                add (0.0, 0, midiToHz (a), 0.75f, 1.f); add (0.85, 0, midiToHz (b), 1.2f, 1.f);
            }
            break;
        }
        case Chords:
        {
            auto iv = chordIntervals (reference ? 0 : q.answer);
            std::vector<float> notes;
            for (int s : iv) notes.push_back ((float) q.rootMidi + (float) s);
            if (reference) { add (0.0, 0, midiToHz (notes[0]), 1.2f, 1.f); break; }
            for (int i = 0; i < q.inversion && i < (int) notes.size() - 1; ++i) { notes[(size_t) i] += 12.f; }
            std::sort (notes.begin(), notes.end());
            for (float m : notes) add (0.0, 0, midiToHz (m), 1.5f, 0.9f);               // block
            for (size_t i = 0; i < notes.size(); ++i) add (2.0 + 0.2 * (double) i, 0, midiToHz (notes[i]), 0.9f, 0.9f);   // arpeggio
            break;
        }
        case Compression: groove (108.f, 0.f, true); break;
        case Timing: groove (q.bpm > 0.f ? q.bpm : 100.f, reference ? 0.f : q.offsetMs, false); break;
        default: break;
    }
    std::stable_sort (out.begin(), out.begin() + n, [] (const Event& a, const Event& b) { return a.at < b.at; });
    if (q.ex == Timing) { loopLen = 0; }      // one-shot: two bars
    return n;
}

// ------------------------------------------------------------------ renderer
class Engine
{
public:
    void prepare (double rate)
    {
        sr = rate; reset();
        actCoef = 1.f - std::exp (-1.f / (0.002f * (float) sr));
        mixCoef = 1.f - std::exp (-1.f / (0.012f * (float) sr));
        eqGainCoef = 1.f - std::exp (-1.f / (0.010f * (float) sr));
        peakFall = 12.f / (float) sr;
        compAtk = 1.f - std::exp (-1.f / (0.0004f * (float) sr));
        compRel = 1.f - std::exp (-1.f / (0.120f * (float) sr));
        powCoef = 1.f - std::exp (-1.f / (2.5f * (float) sr));
        mkCoef = 1.f - std::exp (-1.f / (0.5f * (float) sr));
    }
    void reset()
    {
        for (auto& v : voices) v = Voice();
        nEv = 0; evIdx = 0; pos = 0; loopLen = 0; noteRunning = false; loopRunning = false; act = 0.f;
        eqL = Biquad(); eqR = Biquad(); eqGain = 0.f; eqGainTarget = 0.f; abMix = 0.f; abTarget = 0.f;
        peakDb = -120.f; grDb = 0.f; inPow = outPow = 1e-9f; makeup = 1.f; pink = Pink(); coefCounter = 0;
    }

    void stop() { noteRunning = false; loopRunning = false; for (auto& v : voices) if (v.on) { v.releasing = true; } }

    void playNotes (const Question& q, bool reference)
    {
        loopRunning = false;
        int64_t ll = 0; nEv = buildEvents (q, reference, sr, events, ll); loopLen = 0;
        evIdx = 0; pos = 0; noteRunning = nEv > 0;
        for (auto& v : voices) v.on = false;
        act = 1.f;
    }

    // state: 0 stop, 1 reference (A), 2 question (B)
    void setLoop (const Question& q, int state)
    {
        noteRunning = false;
        if (state == 0) { loopRunning = false; return; }
        const bool restart = ! loopRunning || loopEx != q.ex;
        loopEx = q.ex; compAmount = q.answer; eqFreq = eqBands()[(size_t) std::clamp (q.answer, 0, 8)]; eqGainDb = q.gainDb;
        abTarget = state == 2 ? 1.f : 0.f;
        if (restart)
        {
            for (auto& v : voices) v.on = false;
            nEv = q.ex == Compression ? buildEvents (q, false, sr, events, loopLen) : 0;
            if (q.ex != Compression) loopLen = 0;
            evIdx = 0; pos = 0; loopRunning = true;
        }
        eqGainTarget = (loopEx == EqFreq && state == 2) ? eqGainDb : 0.f;
    }

    bool isPlaying() const { return noteRunning || loopRunning; }
    float getGainReductionDb() const { return grDb; }
    float getMakeup() const { return makeup; }

    void process (float* L, float* R, int n, bool stereo, bool useInput, float outGain)
    {
        const bool loopGen = loopRunning && ! useInput;
        const bool genOn = noteRunning || loopGen;
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = stereo ? R[i] : inL;
            float g = 0.f;
            if (genOn)
            {
                if (loopGen && loopLen > 0 && pos >= loopLen) { pos = 0; evIdx = 0; }
                while (evIdx < nEv && events[(size_t) evIdx].at <= pos) trigger (events[(size_t) evIdx++]);
                ++pos;
            }
            g = renderVoices();
            if (noteRunning && evIdx >= nEv && ! anyVoice()) noteRunning = false;

            float wL = 0.f, wR = 0.f; float target = 0.f;
            if (noteRunning) { wL = wR = std::tanh (g); target = 1.f; }
            else if (loopRunning)
            {
                target = 1.f;
                float sL, sR;
                if (useInput) { sL = inL; sR = inR; }
                else if (loopEx == EqFreq) sL = sR = pink.next() * 0.16f;
                else sL = sR = std::tanh (g);
                if (loopEx == EqFreq) processEq (sL, sR, wL, wR); else processComp (sL, sR, wL, wR);
            }
            act += (target - act) * actCoef;
            if (target == 0.f && act < 1e-4f) act = 0.f;
            const float oL = inL * (1.f - act) + wL * outGain * act;
            const float oR = inR * (1.f - act) + wR * outGain * act;
            L[i] = oL; if (stereo) R[i] = oR;
        }
    }

private:
    struct Voice
    {
        bool on = false, releasing = false; int kind = 0;
        double ph = 0.0, inc = 0.0; float amp = 0.f, env = 0.f, decay = 0.f, t = 0.f; float f0 = 0.f, lp = 0.f;
        int heldSamples = 0, age = 0; uint32_t noise = 1;
    };
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float run (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void copyCoefs (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
        void setPeak (float fs, float f, float gDb, float Q)
        {
            const float A = std::pow (10.f, gDb / 40.f), w = 6.2831853f * std::min (f, fs * 0.45f) / fs;
            const float al = std::sin (w) / (2.f * Q), c = std::cos (w), a0 = 1.f + al / A;
            b0 = (1.f + al * A) / a0; b1 = -2.f * c / a0; b2 = (1.f - al * A) / a0; a1 = -2.f * c / a0; a2 = (1.f - al / A) / a0;
        }
    };
    struct Pink
    {
        float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0; uint32_t s = 22222u;
        float white() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * (1.f / 2147483648.f); }
        float next()
        {
            const float w = white();
            b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f; b2 = 0.96900f * b2 + w * 0.1538520f;
            b3 = 0.86650f * b3 + w * 0.3104856f; b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
            const float o = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f; b6 = w * 0.115926f; return o * 0.11f;
        }
    };

    void trigger (const Event& e)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.on) { v = &x; break; }
        if (v == nullptr) v = &voices[0];
        *v = Voice(); v->on = true; v->kind = e.kind; v->amp = e.vel; v->noise = 2463534242u + (uint32_t) e.at * 17u;
        if (e.kind == 0)
        {
            v->inc = 6.283185307179586 * (double) e.freq / sr; v->heldSamples = (int) (e.dur * (float) sr);
            v->amp *= 0.2f; v->decay = std::exp (-1.f / (2.2f * (float) sr));
        }
        else if (e.kind == 1) { v->f0 = 130.f; v->decay = std::exp (-1.f / (0.09f * (float) sr)); }
        else if (e.kind == 2) { v->decay = std::exp (-1.f / (0.07f * (float) sr)); }
        else { v->decay = std::exp (-1.f / (0.018f * (float) sr)); }
        v->env = 1.f;
    }
    bool anyVoice() const { for (auto& v : voices) if (v.on) return true; return false; }
    static float nz (uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * (1.f / 2147483648.f); }

    float renderVoices()
    {
        float sum = 0.f;
        for (auto& v : voices)
        {
            if (! v.on) continue;
            ++v.age; float o = 0.f;
            if (v.kind == 0)
            {
                const float atk = std::min (1.f, (float) v.age / (0.006f * (float) sr));
                if (v.age > v.heldSamples) v.releasing = true;
                v.env *= v.releasing ? std::exp (-1.f / (0.09f * (float) sr)) : v.decay;
                const float p = (float) v.ph;
                o = (std::sin (p) + 0.45f * std::sin (2.f * p) + 0.22f * std::sin (3.f * p) + 0.1f * std::sin (4.f * p)) * 0.62f;
                v.ph += v.inc; if (v.ph > 6.283185307179586) v.ph -= 6.283185307179586;
                o *= v.env * atk * v.amp;
                if (v.env < 1e-4f) v.on = false;
            }
            else if (v.kind == 1)
            {
                v.env *= v.decay; v.f0 = 48.f + (v.f0 - 48.f) * 0.9993f;
                v.ph += 6.283185307179586 * (double) v.f0 / sr; o = std::sin ((float) v.ph) * v.env * v.amp * 0.9f;
                if (v.env < 1e-3f) v.on = false;
            }
            else if (v.kind == 2)
            {
                v.env *= v.decay; const float w = nz (v.noise); v.lp += 0.35f * (w - v.lp);
                v.ph += 6.283185307179586 * 190.0 / sr;
                o = ((w - v.lp) * 0.55f + std::sin ((float) v.ph) * 0.35f) * v.env * v.amp;
                if (v.env < 1e-3f) v.on = false;
            }
            else
            {
                v.env *= v.decay; const float w = nz (v.noise); v.lp += 0.6f * (w - v.lp);
                o = (w - v.lp) * v.env * v.amp * 0.3f; if (v.env < 1e-3f) v.on = false;
            }
            sum += o;
        }
        return sum;
    }

    void processEq (float sL, float sR, float& oL, float& oR)
    {
        eqGain += (eqGainTarget - eqGain) * eqGainCoef;
        if (std::fabs (eqGainTarget - eqGain) < 0.002f) eqGain = eqGainTarget;
        if (coefCounter == 0) { eqL.setPeak ((float) sr, eqFreq, eqGain, 1.4f); eqR.copyCoefs (eqL); }
        if (++coefCounter >= 8) coefCounter = 0;
        oL = eqL.run (sL); oR = eqR.run (sR);
    }

    void processComp (float sL, float sR, float& oL, float& oR)
    {
        static const float off[] = { 0.f, 4.f, 8.f, 14.f, 22.f }, ratio[] = { 1.f, 3.f, 4.f, 6.f, 12.f };
        const int a = std::clamp (compAmount, 0, 4);
        const float lvl = std::max (std::fabs (sL), std::fabs (sR));
        const float lvlDb = 20.f * std::log10 (std::max (lvl, 1e-6f));
        peakDb = std::max (lvlDb, peakDb - peakFall);
        float target = 0.f;
        if (a > 0) { const float over = lvlDb - (peakDb - off[a]); if (over > 0.f) target = over * (1.f - 1.f / ratio[a]); }
        grDb += (target - grDb) * (target > grDb ? compAtk : compRel);
        const float gain = std::exp (-grDb * 0.115129f);
        const float cL = sL * gain, cR = sR * gain;
        inPow += (0.5f * (sL * sL + sR * sR) - inPow) * powCoef;
        outPow += (0.5f * (cL * cL + cR * cR) - outPow) * powCoef;
        const float mkT = std::clamp (std::sqrt ((inPow + 1e-12f) / (outPow + 1e-12f)), 0.5f, 10.f);
        makeup += (mkT - makeup) * mkCoef;
        abMix += (abTarget - abMix) * mixCoef;
        float wL = cL * makeup, wR = cR * makeup;
        if (a > 0) { wL = std::tanh (wL); wR = std::tanh (wR); }      // soft ceiling: heavy make-up must never clip
        oL = sL + (wL - sL) * abMix;
        oR = sR + (wR - sR) * abMix;
    }

    double sr = 44100.0;
    std::array<Voice, 24> voices {};
    EventList events {};
    int nEv = 0, evIdx = 0; int64_t pos = 0, loopLen = 0;
    bool noteRunning = false, loopRunning = false; float act = 0.f;
    int loopEx = 0, compAmount = 0; float eqFreq = 1000.f, eqGainDb = 0.f;
    Biquad eqL, eqR; float eqGain = 0.f, eqGainTarget = 0.f; int coefCounter = 0;
    float abMix = 0.f, abTarget = 0.f;
    float peakDb = -120.f, grDb = 0.f, inPow = 1e-9f, outPow = 1e-9f, makeup = 1.f;
    float actCoef = 0.05f, mixCoef = 0.002f, eqGainCoef = 0.002f, peakFall = 0.0003f, compAtk = 0.01f, compRel = 0.0002f, powCoef = 0.0001f, mkCoef = 0.0001f;
    Pink pink;
};
}
