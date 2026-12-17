#include "Genres.h"
#include <algorithm>
#include <cstring>

namespace hat {
namespace {
template <class T> T clampT(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

const GenreInfo kGenres[kNumGenres] = {
    //  name         bpm  pattern             rate feel swing accent gate  hVel  hTime
    { "Footwork",    160, "X.xgX.xgX.xgX.3.", 2, 0, 0.00f, 0.35f, 0.40f, 0.15f, 0.05f },
    { "Amapiano",    112, "XgxgXgXgXgxgXgXg", 2, 0, 0.12f, 0.30f, 0.35f, 0.15f, 0.10f },
    { "Dembow",       95, "X.x.X.x.X.x.X.x.", 2, 0, 0.00f, 0.20f, 0.45f, 0.05f, 0.00f },
    { "Dilla Swing",  90, "XgxgXgxgXg.gxgxg", 2, 0, 0.30f, 0.30f, 0.50f, 0.35f, 0.30f },
    { "Baile Funk",  130, "XgxgXgxgXgxgXgx3", 2, 0, 0.00f, 0.30f, 0.35f, 0.10f, 0.00f },
    { "Phonk",       135, "X.x.X.x.X.x.X.6.", 2, 0, 0.06f, 0.35f, 0.40f, 0.15f, 0.05f },
};

struct Lesson { const char* title; const char* text; };
const Lesson kLessons[kNumGenres][kNumLessons] = {
    { { "Footwork 1: the pulse", "Footwork runs near 160 BPM. Start with a hat on every beat only: this is the steady pulse the dancers count against." },
      { "Footwork 2: 8th notes", "Fill in the 8ths. The hats stay light while the kick (in Groove Lab) plays its 3-3-3-3-2-2 pattern against them." },
      { "Footwork 3: ghost hats", "Soft ghost hats on the 16ths give the fast, skittering feel. They sit well below the main hits in velocity." },
      { "Footwork 4: the stutter", "A short ratchet burst at the end of the bar sets up the next downbeat. Pull the Ratchet count up or down to taste." } },
    { { "Amapiano 1: the pulse", "Amapiano sits near 112 BPM. Begin with one soft hat per beat. It is a gentle, rolling groove." },
      { "Amapiano 2: 8th notes", "Add the 8ths. The shaker-style hat is an accent on the off-beat, which gives the pattern its lift." },
      { "Amapiano 3: 16th shaker", "Fill in the 16ths as a quiet shaker. Keep ghost notes low so the log drum and piano have room." },
      { "Amapiano 4: the swing", "A little swing (around 12%) makes it bounce. Use Humanize timing lightly: amapiano is relaxed, not sloppy." } },
    { { "Dembow 1: the pulse", "Dembow sits near 95 BPM. Start with one hat per beat, perfectly even." },
      { "Dembow 2: 8th notes", "Straight 8th hats with a slight accent on the beat. No swing: dembow is rigid and machine-like by design." },
      { "Dembow 3: keep it simple", "There are no ghost notes here. The space between the hits is what lets the 3-3-2 snare riddim cut through." },
      { "Dembow 4: the full pattern", "That is it. Pair this with the Dembow genre in Groove Lab, then try a slightly higher Velocity Accent for push." } },
    { { "Dilla 1: the pulse", "J Dilla played drums by hand around 90 BPM. Start with one hat per beat and listen for the slight drag." },
      { "Dilla 2: 8th notes", "Add the 8ths, then raise Swing to about 30%. Swing is what turns a straight grid into a rolling one." },
      { "Dilla 3: ghosts and gaps", "Soft ghost hats and one missing hit in the second half keep it from sounding like a loop." },
      { "Dilla 4: loosen up", "Raise Humanize timing and velocity: a human drummer never hits the same spot twice. This is the full feel." } },
    { { "Baile funk 1: the pulse", "Baile funk sits near 130 BPM. Start with one hat per beat, hard and dry." },
      { "Baile funk 2: 8th notes", "Add the 8ths with a steady accent on the beat. The energy is straight ahead, with no swing." },
      { "Baile funk 3: 16th drive", "Fill in the 16ths with ghost hats. This constant motion is what keeps a baile track moving on a sound system." },
      { "Baile funk 4: the fill", "End the bar with a triplet burst on the last 16th. It leads straight into the next tamborzao kick." } },
    { { "Phonk 1: the pulse", "Phonk sits near 135 BPM, often felt in half-time. Start with one hat per beat." },
      { "Phonk 2: 8th notes", "Add the 8ths. Memphis-style hats are clean and dry, with a slight bounce from a touch of swing." },
      { "Phonk 3: the gaps", "Leave the 16ths empty. Phonk's space is where the 808 and cowbell live." },
      { "Phonk 4: the roll", "Finish with a six-hit roll before the bar ends. Try it with a rising velocity curve for the classic trap-style build." } },
};

// Notation: '.' off, 'X' full, 'x' 0.75, 'g' ghost, '2'..'6' ratchet. Lesson grids keep only the hits that belong to the step.
char keepAt(char c, int i, int step) {
    if (step >= kNumLessons - 1) return c;
    if (step == 0) return (i % 4 == 0) ? 'X' : '.';
    if (step == 1) return (i % 2 == 0) ? (c >= '2' && c <= '6' ? 'x' : c) : '.';
    // step 2: every hit of the groove, but ratchet bursts are held back for the last step
    return (c >= '2' && c <= '6') ? 'x' : c;
}
}

const GenreInfo& genreInfo(int g) { return kGenres[clampT(g, 0, kNumGenres - 1)]; }
const char* lessonTitle(int g, int n) { return kLessons[clampT(g, 0, kNumGenres - 1)][clampT(n, 0, kNumLessons - 1)].title; }
const char* lessonText(int g, int n) { return kLessons[clampT(g, 0, kNumGenres - 1)][clampT(n, 0, kNumLessons - 1)].text; }

std::string lessonGrid(int g, int step) {
    const char* full = genreInfo(g).pattern;
    std::string out(16, '.');
    for (int i = 0; i < 16; ++i) out[(size_t) i] = keepAt(full[i], i, clampT(step, 0, kNumLessons - 1));
    return out;
}

void applyGrid(Settings& s, const char* grid) {
    const size_t n = std::strlen(grid);
    for (int i = 0; i < kGridSteps; ++i) {
        const char c = (size_t) i < n ? grid[i] : '.';
        float vel = 1.f; int rat = 1; bool on = true;
        switch (c) {
            case 'X': break;
            case 'x': vel = 0.75f; break;
            case 'g': vel = 0.4f; break;
            default: if (c >= '2' && c <= '6') { rat = c - '0'; vel = 0.85f; } else on = false; break;
        }
        s.gridOn[(size_t) i] = on; s.gridVel[(size_t) i] = vel; s.gridRatchet[(size_t) i] = rat;
    }
}

Settings genreSettings(int g, int step) {
    const auto& gi = genreInfo(g);
    Settings s;
    s.pattern = PatternType::Custom;
    s.rate = gi.rate; s.feel = gi.feel; s.cycleBeats = 4;
    s.swing = gi.swing; s.accent = gi.accent; s.gate = gi.gate;
    s.humanizeVel = gi.humanizeVel; s.humanizeTime = gi.humanizeTime;
    applyGrid(s, lessonGrid(g, step).c_str());
    return s;
}

} // namespace hat
