// JUCE-free quiz logic: questions for the four exercises, answer judging and progress.
#pragma once
#include "Theory.h"
#include <sstream>

namespace kft
{
enum Exercise { Circle = 0, Scales = 1, SightRead = 2, Fretboard = 3, NumExercises = 4 };
constexpr int MaxLevel = 5;
inline const char* exerciseName (int ex)
{
    static const char* n[] = { "Circle of Fifths", "Scales and Modes", "Sight-Reading", "Fretboard" };
    return n[ex];
}

// Circle kinds
enum CircleKind { RelMinor = 0, Dominant, Subdominant, KeyFromSig, RelMajor, DominantOfMinor };
// Fretboard kinds
enum FretKind { FindOnString = 0, IdentifyPosition };

struct Opts
{
    int clef = 0;        // 0 treble, 1 bass, 2 grand
    int dir = 0;         // scale direction: 0 up, 1 down, 2 up and down
    int tuning = 0;
    bool strictOctave = false;
};

struct Question
{
    bool valid = false, done = false, correct = false;
    int ex = 0, level = 1, kind = 0;
    std::string prompt;
    std::vector<int> seq;            // expected pitch classes, in order
    int progress = 0, mistakes = 0, lastMidi = -1;
    // scales
    int root = 0, scale = 0, dir = 0;
    // sight-reading
    int midi = -1, clef = 0, keySig = 0, accidental = 0, diatonic = 0;   // accidental: 0 none, 1 sharp, -1 flat, 2 natural
    // circle
    int circleHi = -99;              // circle position to highlight (named in the prompt)
    // fretboard
    int str = -1, fret = -1, tuning = 0;
    int target() const { return seq.empty() ? -1 : seq[(size_t) std::min<int> (progress, (int) seq.size() - 1)]; }
};

enum Result { Ignored = 0, Progress, Wrong, Correct, Failed };

struct Stat
{
    int level = 1, attempts = 0, correct = 0, streak = 0, best = 0, nHist = 0;
    std::array<uint8_t, 8> hist {};
    std::array<int, 12> weak {};
    float accuracy() const { return attempts ? (float) correct / (float) attempts : 0.f; }
};

class Trainer
{
public:
    explicit Trainer (uint32_t seed = 12345) : rng (seed ? seed : 1) {}
    std::array<Stat, NumExercises> stats;

    uint32_t next() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
    int rnd (int n) { return n <= 1 ? 0 : (int) (next() % (uint32_t) n); }

    void reset() { for (auto& s : stats) s = Stat(); }

    // Records a result; returns +1 on level up, -1 on level down, else 0 (levels move only when autoLevel).
    int record (int ex, bool ok, int missPc, bool autoLevel) { return lastChange = recordImpl (ex, ok, missPc, autoLevel); }
    int lastChange = 0;

    int recordImpl (int ex, bool ok, int missPc, bool autoLevel)
    {
        auto& s = stats[(size_t) ex];
        ++s.attempts; if (ok) { ++s.correct; ++s.streak; s.best = std::max (s.best, s.streak); }
        else { s.streak = 0; if (missPc >= 0) ++s.weak[(size_t) mod12 (missPc)]; }
        if (s.nHist < 8) s.hist[(size_t) s.nHist++] = ok ? 1 : 0;
        else { for (int i = 0; i < 7; ++i) s.hist[(size_t) i] = s.hist[(size_t) i + 1]; s.hist[7] = ok ? 1 : 0; }
        if (! autoLevel || s.nHist < 8) return 0;
        int right = 0; for (auto h : s.hist) right += h;
        if (right >= 7 && s.level < MaxLevel) { ++s.level; s.nHist = 0; return 1; }
        if (right <= 3 && s.level > 1) { --s.level; s.nHist = 0; return -1; }
        return 0;
    }

    Question make (int ex, int level, const Opts& o)
    {
        level = std::max (1, std::min (MaxLevel, level));
        Question q; q.valid = true; q.ex = ex; q.level = level;
        switch (ex)
        {
            case Circle:    makeCircle (q, o); break;
            case Scales:    makeScale (q, o); break;
            case SightRead: makeSight (q, o); break;
            default:        makeFret (q, o); break;
        }
        return q;
    }

    // Judge a played / clicked note. str,fret >= 0 when the answer came from a click on the fretboard.
    Result answer (Question& q, int midi, const Opts& o, int str = -1, int /*fret*/ = -1, std::string* msg = nullptr)
    {
        if (! q.valid || q.done) return Ignored;
        auto say = [&] (const std::string& s) { if (msg) *msg = s; };
        const bool flats = q.ex == Scales ? keyPrefersFlats (q.root, isMinorish (q.scale)) : false;
        const int want = q.target();
        if (q.ex == Scales)
        {
            bool ok = mod12 (midi) == want;
            if (ok && o.strictOctave && q.lastMidi >= 0)
            {
                const bool down = q.dir == 1 || (q.dir == 2 && q.progress >= (int) q.seq.size() / 2 + 1);
                ok = down ? midi < q.lastMidi : midi > q.lastMidi;
            }
            if (ok)
            {
                q.lastMidi = midi; ++q.progress;
                if (q.progress >= (int) q.seq.size())
                {
                    q.done = true; q.correct = q.mistakes == 0;
                    record (q.ex, q.correct, q.root, autoLevelFlag);
                    say (q.correct ? "Clean run!" : "Finished with " + std::to_string (q.mistakes) + " wrong note(s)");
                    return q.correct ? Correct : Failed;
                }
                return Progress;
            }
            ++q.mistakes;
            say ("Not " + noteName (midi, flats) + ": next note is " + noteName (want, flats));
            if (q.mistakes >= 3)
            {
                q.done = true; q.correct = false; record (q.ex, false, q.root, autoLevelFlag);
                say ("Three wrong notes. Watch the scale and try the next one.");
                return Failed;
            }
            return Wrong;
        }
        bool ok;
        if (q.ex == SightRead && o.strictOctave) ok = midi == q.midi;
        else ok = mod12 (midi) == want;
        if (ok && q.ex == Fretboard && q.kind == FindOnString && str >= 0 && str != q.str) { ok = false; say ("Right note, wrong string"); }
        q.done = true; q.correct = ok;
        if (! ok && q.ex == SightRead && mod12 (midi) == want && o.strictOctave) say ("Right note, wrong octave");
        record (q.ex, ok, want, autoLevelFlag);
        return ok ? Correct : Failed;
    }

    bool autoLevelFlag = true;     // set by the owner before answering

    std::string serialize() const
    {
        std::ostringstream os;
        for (const auto& s : stats)
        {
            os << s.level << ' ' << s.attempts << ' ' << s.correct << ' ' << s.streak << ' ' << s.best << ' ' << s.nHist;
            for (auto h : s.hist) os << ' ' << (int) h;
            for (int w : s.weak) os << ' ' << w;
            os << ';';
        }
        return os.str();
    }
    void deserialize (const std::string& txt)
    {
        std::istringstream all (txt); std::string part; size_t i = 0;
        Trainer fresh; fresh.stats = stats;
        while (i < stats.size() && std::getline (all, part, ';'))
        {
            std::istringstream is (part); Stat s; int v;
            if (! (is >> s.level >> s.attempts >> s.correct >> s.streak >> s.best >> s.nHist)) break;
            bool ok = true;
            for (auto& h : s.hist) { if (! (is >> v)) { ok = false; break; } h = (uint8_t) (v ? 1 : 0); }
            for (auto& w : s.weak) { if (! (is >> w)) { ok = false; break; } }
            if (! ok) break;
            s.level = std::max (1, std::min (MaxLevel, s.level)); s.nHist = std::max (0, std::min (8, s.nHist));
            stats[i++] = s;
        }
    }

private:
    uint32_t rng;

    // ---------- circle of fifths ----------
    void makeCircle (Question& q, const Opts&)
    {
        static const int maxPos[] = { 1, 2, 3, 5, 6 };
        const int mp = maxPos[q.level - 1];
        const int pos = rnd (2 * mp + 1) - mp;                       // signed: sharps +, flats -
        const int p = mod12 (pos);
        int kinds = q.level == 1 ? 1 : q.level == 2 ? 3 : q.level == 3 ? 4 : q.level == 4 ? 5 : 6;
        q.kind = rnd (kinds);
        if (q.kind == KeyFromSig && pos == 0 && kinds > 1) q.kind = rnd (3);
        const auto maj = circleMajorLabel (p), min = circleMinorLabel (p);
        auto nameMaj = [&] (int pp) { auto s = circleMajorLabel (pp); return s == "F#/Gb" ? std::string (pos < 0 ? "Gb" : "F#") : s; };
        auto nameMin = [&] (int pp) { auto s = circleMinorLabel (pp); return s == "D#m/Ebm" ? std::string (pos < 0 ? "Ebm" : "D#m") : s; };
        q.circleHi = p;
        switch (q.kind)
        {
            case RelMinor:  q.prompt = "Play the relative minor of " + nameMaj (p) + " major";    q.seq = { circleMinorPc (p) }; break;
            case Dominant:  q.prompt = "Play the dominant (V) of " + nameMaj (p) + " major";       q.seq = { mod12 (circleMajorPc (p) + 7) }; break;
            case Subdominant: q.prompt = "Play the subdominant (IV) of " + nameMaj (p) + " major"; q.seq = { mod12 (circleMajorPc (p) + 5) }; break;
            case KeyFromSig:
                q.prompt = "Play the major key with " + (pos == 0 ? std::string ("no sharps or flats")
                           : std::to_string (std::abs (pos)) + (pos > 0 ? (pos == 1 ? " sharp" : " sharps") : (pos == -1 ? " flat" : " flats")));
                q.seq = { circleMajorPc (p) }; q.circleHi = -99; break;
            case RelMajor:  q.prompt = "Play the relative major of " + nameMin (p);                 q.seq = { circleMajorPc (p) }; break;
            default:        q.prompt = "Play the dominant (v) of " + nameMin (p);                   q.seq = { mod12 (circleMinorPc (p) + 7) }; break;
        }
        (void) maj; (void) min;
    }

    // ---------- scales ----------
    void makeScale (Question& q, const Opts& o)
    {
        static const int poolL3[] = { 0, 5, 10 }, poolL4[] = { 0, 5, 7, 8, 10, 11, 12 };
        q.root = rnd (12);
        switch (q.level)
        {
            case 1: { static const int r[] = { 0, 7, 5 }; q.root = r[rnd (3)]; q.scale = 0; break; }
            case 2: q.scale = 0; break;
            case 3: q.scale = poolL3[rnd (3)]; break;
            case 4: q.scale = poolL4[rnd (7)]; break;
            default: q.scale = rnd (numScales()); break;
        }
        q.dir = o.dir;
        const auto pcs = scalePcs (q.root, q.scale);
        std::vector<int> up = pcs; up.push_back (q.root);
        if (q.dir == 0) q.seq = up;
        else if (q.dir == 1) q.seq.assign (up.rbegin(), up.rend());
        else { q.seq = up; for (auto it = up.rbegin() + 1; it != up.rend(); ++it) q.seq.push_back (*it); }
        const bool flats = keyPrefersFlats (q.root, isMinorish (q.scale));
        q.prompt = "Play " + noteName (q.root, flats) + " " + scales()[(size_t) q.scale].name
                 + (q.dir == 0 ? ", going up" : q.dir == 1 ? ", coming down" : ", up and back down");
    }

    // ---------- sight-reading ----------
    void makeSight (Question& q, const Opts& o)
    {
        static const int maxAcc[] = { 0, 0, 2, 4, 6 };
        q.clef = o.clef == 2 ? rnd (2) : o.clef;
        const int lo = q.clef == 0 ? (q.level == 1 ? 30 : 28) : (q.level == 1 ? 18 : 16);      // diatonic number: octave*7 + letter
        const int hi = q.clef == 0 ? (q.level == 1 ? 38 : 40) : (q.level == 1 ? 26 : 28);
        int acc = rnd (maxAcc[q.level - 1] + 1);
        const bool sharp = rnd (2) == 0;
        q.keySig = sharp ? acc : -acc;
        q.diatonic = lo + rnd (hi - lo + 1);
        const int letter = q.diatonic % 7, oct = q.diatonic / 7;
        const int keyAlt = sigAlteration (q.keySig, letter);
        int alt = keyAlt;
        if (q.level >= 5 && rnd (4) == 0) alt = rnd (3) - 1;          // chromatic note
        q.accidental = alt == keyAlt ? 0 : (alt == 0 ? 2 : alt);
        q.midi = 12 * (oct + 1) + naturalPc[letter] + alt;
        q.seq = { mod12 (q.midi) };
        q.prompt = "Play the note on the staff";
    }

    // ---------- fretboard ----------
    void makeFret (Question& q, const Opts& o)
    {
        q.tuning = std::max (0, std::min ((int) tunings().size() - 1, o.tuning));
        const int ns = (int) tunings()[(size_t) q.tuning].strings.size();
        q.kind = q.level >= 4 ? IdentifyPosition : FindOnString;
        if (q.kind == FindOnString)
        {
            q.str = q.level == 1 ? (rnd (2) ? 0 : ns - 1) : rnd (ns);
            int pc;
            if (q.level <= 2) { pc = naturalPc[rnd (7)]; } else pc = rnd (12);
            q.seq = { pc };
            const int open = tunings()[(size_t) q.tuning].strings[(size_t) q.str];
            q.fret = mod12 (pc - open);
            q.prompt = "Find " + (q.level <= 2 ? noteName (pc, false) : noteNameBoth (pc)) + " on string " + std::to_string (q.str + 1);
        }
        else
        {
            q.str = rnd (ns);
            const int maxFret = q.level == 4 ? 7 : 12;
            q.fret = rnd (maxFret + 1);
            q.seq = { mod12 (fretPitch (q.tuning, q.str, q.fret)) };
            q.prompt = "Name the note at string " + std::to_string (q.str + 1) + ", fret " + std::to_string (q.fret);
        }
    }
};
}
