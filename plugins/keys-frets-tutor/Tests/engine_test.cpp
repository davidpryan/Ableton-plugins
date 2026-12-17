// JUCE-free test of the Keys and Frets Tutor engine: theory, spelling, circle of fifths, chords,
// key finder, question generation and judging, progress and the tone generator.
#include "Trainer.h"
#include "Tone.h"
#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
#define CHECK_EQ(a, b) do { auto va = (a); auto vb = (b); if (! (va == vb)) { std::printf ("FAIL line %d: %s == %s\n", __LINE__, #a, #b); ++failures; } } while (0)

using namespace kft;

static std::string join (const std::vector<std::string>& v) { std::string s; for (auto& x : v) s += (s.empty() ? "" : " ") + x; return s; }

int main()
{
    // ---- spelling ----
    CHECK_EQ (join (spellScale (0, 0)), std::string ("C D E F G A B"));
    CHECK_EQ (join (spellScale (7, 0)), std::string ("G A B C D E F#"));
    CHECK_EQ (join (spellScale (10, 0)), std::string ("Bb C D Eb F G A"));
    CHECK_EQ (join (spellScale (6, 0)), std::string ("F# G# A# B C# D# E#"));
    CHECK_EQ (join (spellScale (2, 1)), std::string ("D E F G A B C"));          // D Dorian
    CHECK_EQ (join (spellScale (4, 2)), std::string ("E F G A B C D"));          // E Phrygian
    CHECK_EQ (join (spellScale (5, 3)), std::string ("F G A B C D E"));          // F Lydian
    CHECK_EQ (join (spellScale (0, 7)), std::string ("C D Eb F G Ab B"));        // C harmonic minor
    CHECK_EQ (join (spellScale (9, 11)), std::string ("A C D E G"));             // A minor pentatonic
    CHECK_EQ (join (spellScale (9, 5)), std::string ("A B C D E F G"));
    CHECK_EQ (noteNameBoth (6), std::string ("F#/Gb"));
    CHECK_EQ (midiName (60), std::string ("C4"));
    CHECK_EQ ((int) scales().size(), 15);
    for (const auto& s : scales()) { CHECK (s.steps.front() == 0); for (size_t i = 1; i < s.steps.size(); ++i) CHECK (s.steps[i] > s.steps[i - 1]); CHECK (s.steps.back() < 12); }

    // ---- circle of fifths ----
    CHECK_EQ (circleMajorPc (1), 7);
    CHECK_EQ (circleMajorPc (11), 5);                       // F
    CHECK_EQ (circlePosOfMajor (2), 2);                     // D
    CHECK_EQ (circleMinorPc (0), 9);                        // Am
    CHECK_EQ (circleMinorPc (3), 6);                        // F#m (relative of A)
    CHECK_EQ (signedAccidentals (3), 3); CHECK_EQ (signedAccidentals (9), -3); CHECK_EQ (signedAccidentals (0), 0);
    CHECK_EQ (keySigText (-2), std::string ("2 flats: Bb Eb"));
    CHECK_EQ (keySigText (1), std::string ("1 sharp: F#"));
    CHECK_EQ (sigAlteration (-2, 6), -1); CHECK_EQ (sigAlteration (-2, 2), -1); CHECK_EQ (sigAlteration (-2, 0), 0);
    CHECK_EQ (sigAlteration (3, 3), 1); CHECK_EQ (sigAlteration (3, 6), 0);
    for (int p = 0; p < 12; ++p) CHECK_EQ (circlePosOfMajor (circleMajorPc (p)), p);

    // ---- chords ----
    auto cn = [] (std::vector<int> m, bool fl = false) { return chordName (detectChord (m), fl); };
    CHECK_EQ (cn ({ 60, 64, 67 }), std::string ("C"));
    CHECK_EQ (cn ({ 57, 60, 64 }), std::string ("Am"));
    CHECK_EQ (cn ({ 55, 60, 64 }), std::string ("C/G"));
    CHECK_EQ (cn ({ 60, 64, 67, 71 }), std::string ("Cmaj7"));
    CHECK_EQ (cn ({ 67, 71, 74, 77 }), std::string ("G7"));
    CHECK_EQ (cn ({ 62, 65, 69, 72 }), std::string ("Dm7"));
    CHECK_EQ (cn ({ 59, 62, 65 }), std::string ("Bdim"));
    CHECK_EQ (cn ({ 58, 62, 65 }, true), std::string ("Bb"));
    CHECK_EQ (cn ({ 60, 67 }), std::string ("C5"));
    CHECK (! detectChord ({ 60 }).valid);
    CHECK_EQ (romanNumeral (detectChord ({ 62, 65, 69 }), 0, 0), std::string ("ii"));
    CHECK_EQ (romanNumeral (detectChord ({ 67, 71, 74, 77 }), 0, 0), std::string ("V7"));
    CHECK_EQ (romanNumeral (detectChord ({ 65, 69, 72, 76 }), 0, 0), std::string ("IVmaj7"));
    CHECK_EQ (romanNumeral (detectChord ({ 61, 65, 68 }), 0, 0), std::string (""));     // C#m is not diatonic to C major... root C#
    CHECK_EQ (romanNumeral (detectChord ({ 71, 74, 77 }), 0, 0), std::string ("viio"));

    // ---- key finder ----
    {
        KeyFinder kf; CHECK (! kf.detect().valid);
        const int cmaj[] = { 60, 62, 64, 65, 67, 69, 71, 72, 60, 64, 67, 67, 65, 64, 62, 60 };
        for (int n : cmaj) kf.noteOn (n);
        auto g = kf.detect(); CHECK (g.valid && g.root == 0 && ! g.minor);
        kf.reset();
        const int amin[] = { 57, 59, 60, 62, 64, 65, 68, 69, 57, 60, 64, 64, 62, 60, 59, 57, 68, 69 };
        for (int n : amin) kf.noteOn (n);
        g = kf.detect(); CHECK (g.valid && g.root == 9 && g.minor);
    }

    // ---- trainer: questions are consistent ----
    Opts o;
    for (int ex = 0; ex < NumExercises; ++ex)
        for (int lvl = 1; lvl <= MaxLevel; ++lvl)
        {
            Trainer t (777 + (uint32_t) ex * 10 + (uint32_t) lvl);
            for (int i = 0; i < 400; ++i)
            {
                o.clef = i % 3; o.dir = i % 3; o.tuning = i % (int) tunings().size();
                auto q = t.make (ex, lvl, o);
                CHECK (q.valid && ! q.prompt.empty() && ! q.seq.empty());
                for (int pc : q.seq) CHECK (pc >= 0 && pc < 12);
                if (ex == SightRead)
                {
                    CHECK (q.midi >= 36 && q.midi <= 96);
                    CHECK_EQ (q.midi % 12, q.seq[0]);
                    const int letter = q.diatonic % 7, oct = q.diatonic / 7;
                    const int alt = q.midi - (12 * (oct + 1) + naturalPc[letter]);
                    CHECK (alt >= -1 && alt <= 1);
                    const int keyAlt = sigAlteration (q.keySig, letter);
                    if (alt == keyAlt) CHECK_EQ (q.accidental, 0); else CHECK (q.accidental != 0);
                    if (lvl == 1) { CHECK (q.keySig == 0 && q.accidental == 0); }
                    if (lvl < 5) CHECK_EQ (alt, keyAlt);
                    CHECK (std::abs (q.keySig) <= (lvl == 1 ? 0 : lvl == 2 ? 0 : lvl == 3 ? 2 : lvl == 4 ? 4 : 6));
                }
                if (ex == Fretboard)
                {
                    const int ns = (int) tunings()[(size_t) q.tuning].strings.size();
                    CHECK (q.str >= 0 && q.str < ns && q.fret >= 0 && q.fret <= 12);
                    CHECK_EQ (mod12 (fretPitch (q.tuning, q.str, q.fret)), q.seq[0]);
                    if (lvl <= 2) CHECK (q.seq[0] == 0 || q.seq[0] == 2 || q.seq[0] == 4 || q.seq[0] == 5 || q.seq[0] == 7 || q.seq[0] == 9 || q.seq[0] == 11);
                }
                if (ex == Scales)
                {
                    const auto& st = scales()[(size_t) q.scale].steps; const size_t n = st.size();
                    CHECK_EQ (q.seq.size(), q.dir == 2 ? 2 * n + 1 : n + 1);
                    if (q.dir == 0) CHECK_EQ (q.seq.front(), q.root);
                    CHECK_EQ (q.seq.back(), q.root);
                    if (lvl == 1) CHECK (q.scale == 0 && (q.root == 0 || q.root == 7 || q.root == 5));
                }
            }
        }

    // ---- circle questions have the right answers ----
    {
        Trainer t (5); int kindsSeen = 0;
        for (int i = 0; i < 600; ++i)
        {
            auto q = t.make (Circle, 5, o);
            kindsSeen |= 1 << q.kind;
            const int p = q.circleHi;
            switch (q.kind)
            {
                case RelMinor:   CHECK_EQ (q.seq[0], mod12 (circleMajorPc (p) + 9)); break;
                case Dominant:   CHECK_EQ (q.seq[0], mod12 (circleMajorPc (p) + 7)); break;
                case Subdominant: CHECK_EQ (q.seq[0], mod12 (circleMajorPc (p) + 5)); break;
                case RelMajor:   CHECK_EQ (q.seq[0], mod12 (circleMinorPc (p) + 3)); break;
                case DominantOfMinor: CHECK_EQ (q.seq[0], mod12 (circleMinorPc (p) + 7)); break;
                default: break;
            }
        }
        CHECK_EQ (kindsSeen, 63);
    }
    {   // level 1 stays near C
        Trainer t (6);
        for (int i = 0; i < 200; ++i) { auto q = t.make (Circle, 1, o); CHECK (q.kind == RelMinor); CHECK (q.circleHi == 0 || q.circleHi == 1 || q.circleHi == 11); }
    }

    // ---- judging: single answers ----
    {
        Trainer t (9); t.autoLevelFlag = false;
        Question q = t.make (Circle, 1, o);
        std::string msg;
        CHECK_EQ (t.answer (q, 60 + q.seq[0], o), Correct);
        CHECK (q.done && q.correct);
        CHECK_EQ (t.answer (q, 60, o), Ignored);                                    // already answered
        CHECK_EQ (t.stats[Circle].attempts, 1); CHECK_EQ (t.stats[Circle].correct, 1); CHECK_EQ (t.stats[Circle].streak, 1);
        q = t.make (Circle, 1, o);
        CHECK_EQ (t.answer (q, 60 + mod12 (q.seq[0] + 1), o), Failed);
        CHECK (! q.correct);
        CHECK_EQ (t.stats[Circle].streak, 0); CHECK_EQ (t.stats[Circle].best, 1); CHECK_EQ (t.stats[Circle].weak[(size_t) q.seq[0]], 1);

        // strict octave for sight-reading
        o.strictOctave = true; o.clef = 0;
        q = t.make (SightRead, 1, o);
        CHECK_EQ (t.answer (q, q.midi + 12, o, -1, -1, &msg), Failed);
        CHECK (msg.find ("octave") != std::string::npos);
        q = t.make (SightRead, 1, o);
        CHECK_EQ (t.answer (q, q.midi, o), Correct);
        o.strictOctave = false;
        q = t.make (SightRead, 1, o);
        CHECK_EQ (t.answer (q, q.midi + 12, o), Correct);

        // fretboard clicks: wrong string with the right pitch class is wrong
        Question fq;
        do fq = t.make (Fretboard, 2, o); while (false);
        const int wrongStr = (fq.str + 1) % (int) tunings()[(size_t) fq.tuning].strings.size();
        CHECK_EQ (t.answer (fq, fretPitch (fq.tuning, fq.str, fq.fret), o, wrongStr, 3), Failed);
        fq = t.make (Fretboard, 2, o);
        CHECK_EQ (t.answer (fq, fretPitch (fq.tuning, fq.str, fq.fret), o, fq.str, fq.fret), Correct);
        fq = t.make (Fretboard, 2, o);
        CHECK_EQ (t.answer (fq, 36 + fq.seq[0], o), Correct);                       // MIDI: any octave, no string info
    }

    // ---- judging: scale runs ----
    {
        Trainer t (11); t.autoLevelFlag = false;
        Question q = t.make (Scales, 1, o);
        const auto seq = q.seq;
        for (size_t i = 0; i < seq.size(); ++i)
        {
            auto r = t.answer (q, 48 + (int) i * 2, o);   // pitch classes ignored in this synthetic check
            (void) r;
        }
        q = t.make (Scales, 1, o);
        Result r = Ignored;
        for (size_t i = 0; i < q.seq.size(); ++i) r = t.answer (q, 48 + q.seq[i], o);
        CHECK_EQ (r, Correct); CHECK (q.done && q.correct && q.mistakes == 0);

        q = t.make (Scales, 1, o);
        CHECK_EQ (t.answer (q, 48 + mod12 (q.seq[0] + 1), o), Wrong);               // one slip, then finish
        CHECK_EQ (q.progress, 0);
        for (size_t i = 0; i < q.seq.size(); ++i) r = t.answer (q, 48 + q.seq[i], o);
        CHECK_EQ (r, Failed); CHECK (q.done && ! q.correct && q.mistakes == 1);

        q = t.make (Scales, 1, o);                                                  // three slips end the question
        for (int i = 0; i < 2; ++i) CHECK_EQ (t.answer (q, 48 + mod12 (q.seq[0] + 1), o), Wrong);
        CHECK_EQ (t.answer (q, 48 + mod12 (q.seq[0] + 1), o), Failed); CHECK (q.done);

        // strict octave: notes must keep rising
        o.strictOctave = true; o.dir = 0;
        q = t.make (Scales, 1, o);
        CHECK_EQ (t.answer (q, 60 + q.seq[0], o), Progress);
        CHECK_EQ (t.answer (q, 48 + q.seq[1], o), Wrong);                           // right pitch class, but lower
        CHECK_EQ (t.answer (q, 60 + q.seq[1] + (q.seq[1] < q.seq[0] ? 12 : 0), o), Progress);
        o.strictOctave = false; o.dir = 0;
    }

    // ---- progress and auto-level ----
    {
        Trainer t (3);
        int ch = 0;
        for (int i = 0; i < 8; ++i) ch = t.record (Circle, true, -1, true);
        CHECK_EQ (ch, 1); CHECK_EQ (t.stats[Circle].level, 2);
        for (int i = 0; i < 8; ++i) ch = t.record (Circle, i < 2, 3, true);
        CHECK_EQ (ch, -1); CHECK_EQ (t.stats[Circle].level, 1);
        for (int i = 0; i < 20; ++i) ch = t.record (Scales, true, -1, false);
        CHECK_EQ (t.stats[Scales].level, 1); CHECK_EQ (t.stats[Scales].streak, 20);
        t.record (Fretboard, false, 5, true);
        const auto txt = t.serialize();
        Trainer u (4); u.deserialize (txt);
        CHECK_EQ (u.serialize(), txt);
        CHECK_EQ (u.stats[Circle].weak[3], 6); CHECK_EQ (u.stats[Scales].best, 20);
        Trainer w; w.deserialize ("garbage;;1 2"); CHECK_EQ (w.stats[0].level, 1);   // bad input is harmless
        t.reset (); CHECK_EQ (t.stats[Scales].attempts, 0);
    }

    // ---- tone generator ----
    {
        Tone tone; tone.prepare (48000);
        std::vector<float> l (480), r (480);
        tone.noteOn (69, 1.f);
        float peak = 0; bool finite = true;
        for (int b = 0; b < 20; ++b) { std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); tone.process (l.data(), r.data(), 480, 1.f);
            for (float x : l) { peak = std::max (peak, std::abs (x)); finite = finite && std::isfinite (x); } }
        CHECK (finite && peak > 0.05f && peak < 1.f);
        tone.noteOff (69);
        for (int b = 0; b < 100; ++b) { std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); tone.process (l.data(), r.data(), 480, 1.f); }
        CHECK (! tone.busy());
        const int notes[] = { 60, 62, 64 };
        tone.schedule (notes, 3, 100, 80, false);
        CHECK (tone.busy());
        float late = 0;
        for (int b = 0; b < 200; ++b) { std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); tone.process (l.data(), r.data(), 480, 1.f); if (b > 60 && b < 100) for (float x : l) late = std::max (late, std::abs (x)); }
        CHECK (late < 0.01f);
        CHECK (! tone.busy());
    }

    std::printf (failures ? "%d FAILURES\n" : "All engine tests passed\n", failures);
    return failures ? 1 : 0;
}
