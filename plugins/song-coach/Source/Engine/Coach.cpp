#include "Coach.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace sc {

namespace {
int mod12(int v) { return ((v % 12) + 12) % 12; }
}

// ---------------------------------------------------------------------------------------------
void KeyTracker::noteOn(int note, int velocity) {
    h_[(size_t) mod12(note)] += 0.35f + 0.65f * (float) std::clamp(velocity, 1, 127) / 127.f;
}
void KeyTracker::hold(uint64_t lo, uint64_t hi, double seconds) {
    for (int n = 0; n < 128; ++n) {
        const bool on = n < 64 ? ((lo >> n) & 1u) != 0 : ((hi >> (n - 64)) & 1u) != 0;
        if (on) h_[(size_t) (n % 12)] += (float) (seconds * 1.5);
    }
}
void KeyTracker::decay(double seconds) {
    const float f = (float) std::pow(0.5, seconds / 20.0);
    for (auto& v : h_) v *= f;
}
void KeyTracker::addWeighted(int pc, float w) { h_[(size_t) mod12(pc)] += w; }

// ---------------------------------------------------------------------------------------------
ChromaAnalyzer::ChromaAnalyzer() : ring_(kSize, 0.f), window_(kSize), re_(kSize), im_(kSize) {
    for (int i = 0; i < kSize; ++i) window_[(size_t) i] = 0.5f - 0.5f * (float) std::cos(2.0 * 3.14159265358979 * i / kSize);
}
void ChromaAnalyzer::prepare(double sr) { sr_ = sr > 1000 ? sr : 44100.0; reset(); }
void ChromaAnalyzer::reset() { std::fill(ring_.begin(), ring_.end(), 0.f); fill_ = 0; sinceHop_ = 0; level_ = 0.f; }

void ChromaAnalyzer::process(const float* x, int n, KeyTracker& t) {
    for (int i = 0; i < n; ++i) {
        ring_[(size_t) fill_] = x[i];
        fill_ = (fill_ + 1) % kSize;
        if (++sinceHop_ >= kHop) { sinceHop_ = 0; analyse(t); }
    }
}

void ChromaAnalyzer::analyse(KeyTracker& t) {
    double e = 0;
    for (int i = 0; i < kSize; ++i) {
        const float v = ring_[(size_t) ((fill_ + i) % kSize)];
        re_[(size_t) i] = v * window_[(size_t) i]; im_[(size_t) i] = 0.f;
        e += (double) v * v;
    }
    level_ = (float) std::sqrt(e / kSize);
    if (level_ < 0.003f) return;                                 // silence: add nothing
    // iterative radix-2 FFT
    for (int i = 1, j = 0; i < kSize; ++i) {
        int bit = kSize >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(re_[(size_t) i], re_[(size_t) j]); std::swap(im_[(size_t) i], im_[(size_t) j]); }
    }
    for (int len = 2; len <= kSize; len <<= 1) {
        const double ang = -2.0 * 3.14159265358979 / len;
        const float wr = (float) std::cos(ang), wi = (float) std::sin(ang);
        for (int i = 0; i < kSize; i += len) {
            float cr = 1.f, ci = 0.f;
            for (int k = 0; k < len / 2; ++k) {
                const size_t a = (size_t) (i + k), b = (size_t) (i + k + len / 2);
                const float tr = re_[b] * cr - im_[b] * ci, ti = re_[b] * ci + im_[b] * cr;
                re_[b] = re_[a] - tr; im_[b] = im_[a] - ti; re_[a] += tr; im_[a] += ti;
                const float ncr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = ncr;
            }
        }
    }
    const int lo = std::max(2, (int) (60.0 * kSize / sr_)), hi = std::min(kSize / 2 - 2, (int) (2200.0 * kSize / sr_));
    std::vector<float> mag((size_t) kSize / 2);
    float mx = 0.f;
    for (int k = lo - 1; k <= hi + 1; ++k) { mag[(size_t) k] = std::sqrt(re_[(size_t) k] * re_[(size_t) k] + im_[(size_t) k] * im_[(size_t) k]); mx = std::max(mx, mag[(size_t) k]); }
    if (mx <= 0.f) return;
    std::array<double, 12> chroma {};
    double total = 0;
    for (int k = lo; k <= hi; ++k) {
        const float m = mag[(size_t) k];
        if (m < 0.08f * mx || m < mag[(size_t) k - 1] || m < mag[(size_t) k + 1]) continue;       // spectral peaks only
        // parabolic interpolation for the true peak frequency
        const float a = mag[(size_t) k - 1], b = m, c = mag[(size_t) k + 1];
        const float den = a - 2.f * b + c;
        const float delta = den != 0.f ? 0.5f * (a - c) / den : 0.f;
        const double f = ((double) k + delta) * sr_ / kSize;
        const double midi = 69.0 + 12.0 * std::log2(f / 440.0);
        const int pc = mod12((int) std::lround(midi));
        const double w = std::sqrt((double) m / mx);
        chroma[(size_t) pc] += w; total += w;
    }
    if (total <= 0) return;
    for (int pc = 0; pc < 12; ++pc) t.addWeighted(pc, (float) (3.0 * chroma[(size_t) pc] / total));
}

// ---------------------------------------------------------------------------------------------
Function functionOf(int off, int /*type*/, bool minor) {
    off = mod12(off);
    if (!minor) {
        switch (off) {
            case 0: case 4: case 9: return Function::Tonic;
            case 2: case 5: return Function::Subdominant;
            case 7: case 11: return Function::Dominant;
            default: return Function::Colour;
        }
    }
    switch (off) {
        case 0: case 3: case 8: return Function::Tonic;
        case 2: case 5: return Function::Subdominant;
        case 7: case 10: case 11: return Function::Dominant;
        default: return Function::Colour;
    }
}
const char* functionName(Function f) {
    static const char* n[] = { "Tonic", "Subdominant", "Dominant", "Colour" };
    return n[(int) f];
}
const char* functionShort(Function f) {
    static const char* n[] = { "T", "S", "D", "C" };
    return n[(int) f];
}

std::string chordLabel(int keyRoot, int off, int type, bool flats) {
    type = std::clamp(type, 0, numChordTypes() - 1);
    return std::string(pcName(mod12(keyRoot + off), flats)) + chordType(type).symbol;
}

std::vector<DiatonicChord> keyChords(int keyRoot, int scaleIdx, int kind) {
    std::vector<DiatonicChord> out;
    const bool flats = keyUsesFlats(keyRoot, scaleIdx);
    for (int d = 0; d < 7; ++d) {
        DiatonicChord c;
        c.degree = d;
        c.rootOffset = diatonicRootOffset(scaleIdx, d);
        c.intervals = diatonicIntervals(scaleIdx, d, kind);
        const auto id = identifyIntervals(c.intervals, mod12(keyRoot + c.rootOffset));
        c.type = id.found ? id.type : 0;
        c.roman = romanNumeral(mod12(keyRoot + c.rootOffset), c.type, keyRoot);
        c.name = chordLabel(keyRoot, c.rootOffset, c.type, flats);
        c.fn = functionOf(c.rootOffset, c.type, scaleIsMinorish(scaleIdx));
        out.push_back(std::move(c));
    }
    return out;
}

// ---------------------------------------------------------------------------------------------
namespace {
std::string degreeText(int off, bool minor) {
    if (!minor) switch (off) {
        case 0:  return "Home. Everything wants to come back here, so it feels settled and stable.";
        case 2:  return "A gentle pre-dominant. It leads naturally to V, which is the classic ii-V-I move.";
        case 4:  return "A soft tonic substitute. It shares two notes with I, so it sounds like a mellow, hesitant version of home.";
        case 5:  return "The subdominant: warm and open. It can go almost anywhere and drops back to I with an 'Amen' feel.";
        case 7:  return "The dominant. It carries the leading tone, so it pulls strongly back to I.";
        case 9:  return "The relative minor and a sadder tonic substitute. The I-V-vi-IV pop loop hinges on it.";
        case 11: return "An unstable diminished chord that behaves like V7 without its root; it resolves up to I.";
        case 10: return "Borrowed from Mixolydian (the b7 chord). It gives the anthemic rock sound and falls nicely to IV or I.";
        case 8:  return "Borrowed from the parallel minor (bVI). It adds a cinematic lift before returning to I or V.";
        case 3:  return "Borrowed from the parallel minor (bIII). A bittersweet colour that works well before IV or bVI.";
        case 1:  return "A Neapolitan-style chord (bII): dark and dramatic, usually resolving to V or I.";
        case 6:  return "A tritone away from home: a tense, unusual colour. Use it briefly as a passing chord.";
        default: return "";
    }
    switch (off) {
        case 0:  return "Home in a minor key. Darker than a major tonic but just as stable.";
        case 2:  return "A diminished pre-dominant. It is unstable and leans toward V.";
        case 3:  return "The relative major (III): a bright lift and a common place for a chorus to land.";
        case 5:  return "The minor subdominant (iv): moody and warm. It resolves home gently or climbs to V.";
        case 7:  return "The dominant. A minor v is soft and modal; a major V or V7 (from harmonic minor) pulls strongly back to i.";
        case 8:  return "The submediant (VI): warm and hopeful. It is a very common step between i and V or VII.";
        case 10: return "The subtonic (VII): the 'anthem' chord. It leads back to i or up to III.";
        case 11: return "The leading-tone chord from harmonic minor: tense, it resolves up to i.";
        case 1:  return "A Neapolitan-style chord (bII): dark and dramatic, usually resolving to V or i.";
        case 4:  return "Borrowed from the parallel major (III#): a bright, unexpected colour.";
        case 9:  return "Borrowed from Dorian (the raised 6th): a bittersweet, jazzy brightness.";
        case 6:  return "A tritone away from home: tense, best as a passing chord.";
        default: return "";
    }
}

std::string typeText(int type) {
    switch (type) {
        case 7: case 17: return " The major 7th adds a dreamy, floating colour.";
        case 8: case 18: return " The flat 7th adds a tritone, which makes the chord pull harder toward its resolution.";
        case 9: case 19: return " The minor 7th softens the chord and makes it smooth and jazzy.";
        case 11: return " Half-diminished (m7b5) is a smooth pre-dominant in minor keys.";
        case 4: case 5: return " A suspended chord leaves out the 3rd, so it feels open and unresolved.";
        case 6: return " A power chord has no 3rd, so it is neither major nor minor; it is huge and works with distortion.";
        case 15: case 16: return " The added 9th gives shimmer without changing the chord's function.";
        case 2: return " Diminished triads are tense because they stack two minor thirds.";
        case 3: return " Augmented triads are tense and ambiguous; they often lead upward by a step.";
        case 20: return " 6/9 chords sound finished and sweet; good for endings.";
        default: return "";
    }
}
} // namespace

std::string explainChord(int keyRoot, int scaleIdx, int off, int type) {
    off = mod12(off);
    type = std::clamp(type, 0, numChordTypes() - 1);
    const bool minor = scaleIsMinorish(scaleIdx);
    const bool flats = keyUsesFlats(keyRoot, scaleIdx);
    const int rootPc = mod12(keyRoot + off);
    const auto& ct = chordType(type);
    bool diatonic = inScale(rootPc, keyRoot, scaleIdx);
    // every chord tone in the key?
    bool allIn = true;
    for (int i = 0; i < ct.count; ++i) if (!inScale(mod12(rootPc + ct.iv[i]), keyRoot, scaleIdx)) allIn = false;
    std::string s = chordLabel(keyRoot, off, type, flats) + " (" + romanNumeral(rootPc, type, keyRoot) + ") is a "
                    + functionName(functionOf(off, type, minor)) + " chord in " + pcName(keyRoot, flats) + " " + scaleDef(scaleIdx).name + ". ";
    s += degreeText(off, minor);
    s += typeText(type);
    if (!diatonic) s += " Its root is outside the key, so it adds colour.";
    else if (!allIn) s += " Some of its notes are outside the key, so it adds a touch of colour.";
    return s;
}

std::string explainMove(int fromOff, int fromType, int toOff, int toType, bool minor) {
    fromOff = mod12(fromOff); toOff = mod12(toOff);
    (void) fromType; (void) toType;
    const int motion = mod12(toOff - fromOff);
    if (fromOff == 7 && toOff == 0) return "Authentic cadence (V to I): the strongest resolution. The leading tone rises to the tonic.";
    if (fromOff == 5 && toOff == 0) return "Plagal cadence (IV to I): a soft 'Amen' resolution.";
    if (fromOff == 7 && toOff == (minor ? 8 : 9)) return "Deceptive cadence: you expect home but land on the submediant, which keeps the story going.";
    if (fromOff == 10 && toOff == 0) return "The b7 chord steps down to home: the classic rock 'backdoor' resolution.";
    if (toOff == 7 && (fromOff == 0 || fromOff == 5 || fromOff == 2 || fromOff == 9)) return "Lands on V: a half cadence, which sounds like an open question asking for an answer.";
    if (fromOff == 2 && toOff == 7) return "Pre-dominant to dominant (ii to V): the engine of the ii-V-I.";
    if (toOff == 0 && fromOff != 0) return "Returns home to the tonic: a sense of arrival.";
    switch (motion) {
        case 5: return "Root falls a fifth (or rises a fourth): the strongest, most natural root motion.";
        case 7: return "Root rises a fifth: a bright, forward-leaning move.";
        case 2: return "Root rises a step: flowing and hopeful.";
        case 10: return "Root falls a step: relaxed and settling.";
        case 3: case 4: return "Root rises a third: the chords share two notes, so it is very smooth.";
        case 8: case 9: return "Root falls a third: the chords share two notes, so it is very smooth.";
        case 1: return "Root rises a semitone: tense and dramatic.";
        case 11: return "Root falls a semitone: tense, and it resolves with a sigh.";
        case 6: return "A tritone leap: surprising and dramatic.";
        default: return "A repeat of the same root: movement comes from the change in quality or extension.";
    }
}

std::vector<Suggestion> suggestChords(int keyRoot, int scaleIdx, int fromOff, int fromType, int maxCount) {
    const bool minor = scaleIsMinorish(scaleIdx);
    const bool flats = keyUsesFlats(keyRoot, scaleIdx);
    std::vector<Suggestion> out;
    std::set<std::pair<int, int>> seen;
    const auto toks = suggestNext(mod12(fromOff), fromType, minor);
    int score = 100;
    for (const auto& tok : toks) {
        int off = 0, type = 0;
        if (!parseNumeral(tok, off, type, minor)) continue;
        if (!seen.insert({ off, type }).second) continue;
        Suggestion s;
        s.rootOffset = off; s.type = type; s.score = score; score -= 8;
        s.roman = romanNumeral(mod12(keyRoot + off), type, keyRoot);
        s.name = chordLabel(keyRoot, off, type, flats);
        s.reason = explainMove(fromOff, fromType, off, type, minor);
        out.push_back(std::move(s));
        if ((int) out.size() >= maxCount) break;
    }
    return out;
}

// ---------------------------------------------------------------------------------------------
std::vector<std::string> progressionReport(int keyRoot, int scaleIdx, const std::vector<std::pair<int, int>>& chords) {
    std::vector<std::string> out;
    if (chords.empty()) { out.push_back("Add some chords to get feedback."); return out; }
    const bool minor = scaleIsMinorish(scaleIdx);
    const bool flats = keyUsesFlats(keyRoot, scaleIdx);
    std::vector<std::string> outside;
    std::set<std::pair<int, int>> distinct;
    int dominant = 0;
    for (auto [off, type] : chords) {
        distinct.insert({ mod12(off), type });
        const int pc = mod12(keyRoot + off);
        if (!inScale(pc, keyRoot, scaleIdx)) outside.push_back(romanNumeral(pc, type, keyRoot));
        if (functionOf(off, type, minor) == Function::Dominant) ++dominant;
    }
    if (outside.empty()) out.push_back("Every chord root belongs to " + std::string(pcName(keyRoot, flats)) + " " + scaleDef(scaleIdx).name + ", so the progression sits firmly in the key.");
    else {
        std::string l = "Chords from outside the key (borrowed colour): ";
        for (size_t i = 0; i < outside.size(); ++i) l += (i ? ", " : "") + outside[i];
        out.push_back(l + ". Use them sparingly so the key stays clear.");
    }
    const int first = mod12(chords.front().first), last = mod12(chords.back().first);
    if (first == 0) out.push_back("It starts on the tonic, which gives a stable, confident opening.");
    else out.push_back("It starts away from the tonic, so the opening feels unsettled until home arrives.");
    if (chords.size() >= 2) {
        const auto& p = chords[chords.size() - 2];
        out.push_back("Ending: " + explainMove(p.first, p.second, last, chords.back().second, minor));
        out.push_back("Loop: going back to the start is a move of this kind. " + explainMove(last, chords.back().second, first, chords.front().second, minor));
    }
    if (distinct.size() == 1) out.push_back("Only one chord: vary the quality, the voicing or the rhythm for interest.");
    else if (distinct.size() == 2) out.push_back("Only two distinct chords: great for a hypnotic verse, but add a third for movement in a chorus.");
    else out.push_back(std::to_string(distinct.size()) + " distinct chords: a good amount of variety.");
    if (dominant == 0) out.push_back("No dominant-function chord: the harmony floats. Try a V or bVII before the loop returns.");
    return out;
}

// ---------------------------------------------------------------------------------------------
namespace {
const Lesson kLessons[] = {
    { "1. Notes and intervals",
      "An interval is the distance between two notes, counted in semitones (piano keys). 0 is a unison, 3 a minor third (sad), 4 a major third (happy), 5 a perfect fourth, 7 a perfect fifth (strong and open) and 12 an octave.\n\n"
      "Try it: hold a note, then add a note 4 semitones higher, then 3 semitones higher. The first sounds major, the second minor. That one-semitone difference is the whole difference between happy and sad chords." },
    { "2. The major scale",
      "The major scale is built from whole and half steps: W W H W W W H. From C that gives C D E F G A B. Songs in a major key mostly use only these seven notes.\n\n"
      "Why it matters: if you stay on these notes, nothing can sound 'wrong'. Song Coach's Key setting does this for you: generated melodies and chords stay inside the scale you pick." },
    { "3. Minor scales and modes",
      "Natural minor is W H W W H W W (C D Eb F G Ab Bb). Harmonic minor raises the 7th for a stronger pull home. Modes are the same notes starting from different degrees: Dorian is minor with a bright 6th, Mixolydian is major with a flat 7th, Lydian is major with a raised 4th.\n\n"
      "Use: Dorian for jazzy or neo-soul minor, Mixolydian for rock and anthem energy, Lydian for dreamy film-score wonder." },
    { "4. Building chords",
      "A triad stacks two thirds on a root: major = major third + minor third, minor = minor third + major third. Adding a third more gives a 7th chord. Skipping a third and going up gives 9ths, 11ths and 13ths.\n\n"
      "Try it: on the Coach page switch Kind between Triads, 7ths and 9ths. The same progression gets richer without changing function." },
    { "5. Chords of a key",
      "Stack thirds on each note of a major scale and you get seven chords: I ii iii IV V vi vii-dim (upper case = major, lower case = minor). Every chord of the key is shown on the Coach page, with its roman numeral.\n\n"
      "Roman numerals describe the job of a chord, not the key. A I-V-vi-IV in C is C-G-Am-F, and in D it is D-A-Bm-G. Learn the numerals once and you can play any song in any key." },
    { "6. Harmonic function",
      "Chords fall into three jobs. Tonic (I, iii, vi) is home and feels stable. Subdominant (ii, IV) moves away from home. Dominant (V, vii-dim) builds tension that wants to return home.\n\n"
      "The natural cycle is Tonic, Subdominant, Dominant, Tonic. Look at the T, S and D tags on the Coach page, and try writing a progression that goes through all three." },
    { "7. Cadences",
      "A cadence is how a phrase ends. Authentic (V to I) is a full stop. Plagal (IV to I) is a gentle amen. Half (any chord to V) is a comma that asks a question. Deceptive (V to vi) is a plot twist.\n\n"
      "Tip: end a verse on a half cadence and the chorus on an authentic or plagal one. The question and answer shape keeps listeners hooked." },
    { "8. Voice leading",
      "Good voice leading means each note of a chord moves as little as possible to the next chord. Instead of jumping a whole hand, keep common notes and move the rest by a step.\n\n"
      "Song Coach voice-leads every chord it generates. Try switching Voice leading off on the Parts page and listen to how much more jumpy the chords sound." },
    { "9. Borrowed chords (modal interchange)",
      "You can borrow chords from the parallel scale. In a major key the most common borrowed chords are bVII (from Mixolydian), bVI and bIII and iv (from minor). Each adds a particular emotion: bVII is anthemic, iv is bittersweet, bVI is cinematic.\n\n"
      "Try it: in a C major progression replace the F with Fm for an instant 'tears at the end of the film' moment." },
    { "10. Writing a melody",
      "Strong melodies mix repetition and change. Use a short rhythmic motif, repeat it, then vary the end. Land on chord tones (the notes of the underlying chord) on strong beats, and use scale notes in between.\n\n"
      "Contour matters: an arch (rise then fall) feels like a sentence, a steady climb builds energy, a descent relaxes. Choose a Contour on the Parts page and hear the difference." },
    { "11. Bass lines",
      "The bass defines the chord. Play the root on the downbeat, add the fifth or an octave for movement, and use passing notes to connect chords. In dance music the bass sits between kicks; in ballads it holds long notes.\n\n"
      "Tip: the bass and kick should lock. If your kick hits on 1 and 3, avoid busy bass notes on the same beats." },
    { "12. Rhythm and groove",
      "Most pop is in 4/4: four beats per bar, each divided into four sixteenth notes. Kicks sit on strong beats, snares on 2 and 4 (backbeat). Swing delays every second sixteenth or eighth, making the groove loose and human.\n\n"
      "Half-time grooves put the snare on beat 3 for a heavier, slower feel (trap, ambient). Four-on-the-floor puts a kick on every beat (house)." },
    { "13. Song form",
      "Most songs use blocks: Intro, Verse (tells the story), Chorus (the hook, biggest and most repeated), Bridge (a contrast, usually once), Outro. Verse-Chorus-Verse-Chorus-Bridge-Chorus is the classic recipe.\n\n"
      "On the Song page set up the arrangement and give the chorus a different progression from the verse. The change of chords alone makes the chorus feel like a lift." },
    { "14. Tension and release",
      "Music is a conversation of tension and release. Dominant chords, 7ths, suspensions and borrowed chords add tension; tonic chords release it. Build tension before a chorus (end the verse on V), release when it lands.\n\n"
      "Try it: set the verse progression to end on V and the chorus to begin on I or vi. That alone makes the chorus feel like arriving." },
};
} // namespace
int numLessons() { return (int) (sizeof(kLessons) / sizeof(kLessons[0])); }
const Lesson& lesson(int i) { return kLessons[std::clamp(i, 0, numLessons() - 1)]; }

} // namespace sc
