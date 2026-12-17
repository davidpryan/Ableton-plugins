#include "Topline.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace sc {
namespace {

int mod12(int v) { return ((v % 12) + 12) % 12; }

std::string beatLabel(double beat) {
    const int bar = (int) std::floor(beat / 4.0) + 1;
    const double inBar = beat - std::floor(beat / 4.0) * 4.0 + 1.0;
    char buf[48];
    if (std::fabs(inBar - std::round(inBar)) < 0.01) std::snprintf(buf, sizeof buf, "bar %d, beat %d", bar, (int) std::lround(inBar));
    else std::snprintf(buf, sizeof buf, "bar %d, beat %.1f", bar, inBar);
    return buf;
}

std::vector<Note> partNotes(const std::vector<Note>& all, int part) {
    std::vector<Note> v;
    for (auto& n : all) if (n.part == part) v.push_back(n);
    std::sort(v.begin(), v.end(), [](const Note& a, const Note& b) { return a.start < b.start || (a.start == b.start && a.pitch < b.pitch); });
    return v;
}

// Pitch classes of chord notes sounding at time t (with a small tolerance so the chord at a bar line counts).
std::set<int> chordPcsAt(const std::vector<Note>& chords, double t) {
    std::set<int> s;
    for (auto& c : chords) if (c.start <= t + 0.01 && t < c.start + c.len - 0.01) s.insert(mod12(c.pitch));
    return s;
}

// Lowest bass pitch sounding at t, or -1.
int bassAt(const std::vector<Note>& bass, double t) {
    int best = -1;
    double bestStart = -1;     // prefer the most recently started note
    for (auto& b : bass) if (b.start <= t + 0.01 && t < b.start + b.len + 0.02 && b.start >= bestStart) { bestStart = b.start; best = b.pitch; }
    return best;
}

bool isStrong(double beat) {
    const double inBar = std::fmod(beat, 4.0);
    return std::fabs(inBar) < 0.01 || std::fabs(inBar - 2.0) < 0.01;
}

} // namespace

// ---------------------------------------------------------------------------------------------
ToplineReport coachTopline(const SongSettings& s, const std::vector<Note>& all, double totalBeats) {
    ToplineReport r;
    const auto mel = partNotes(all, PartMelody);
    const auto chords = partNotes(all, PartChords);
    auto add = [&](Sev sev, double beat, const char* title, const std::string& text) {
        Finding f; f.sev = sev; f.beat = beat; f.title = title; f.text = text; r.findings.push_back(f);
    };
    r.stats.notes = (int) mel.size();
    if (mel.size() < 3) {
        add(Sev::Tip, -1, "No topline yet", "There is no melody to coach in this section. Turn the Melody part on (Parts page) or play a line into the generator, then come back.");
        r.score = 0;
        return r;
    }

    int strongN = 0, strongCt = 0, inKeyN = 0;
    for (auto& n : mel) {
        if (inScale(mod12(n.pitch), s.keyRoot, s.scale)) ++inKeyN;
        if (isStrong(n.start)) {
            ++strongN;
            const auto pcs = chordPcsAt(chords, n.start);
            if (pcs.empty() || pcs.count(mod12(n.pitch))) ++strongCt;
            else if (!inScale(mod12(n.pitch), s.keyRoot, s.scale))
                add(Sev::Warn, n.start, "Outside the key on a strong beat",
                    "The note at " + beatLabel(n.start) + " is " + noteNameMidi(n.pitch, keyUsesFlats(s.keyRoot, s.scale)) +
                    ", which is not in the key and not in the chord. Strong beats want chord tones; move it to a chord note or a scale note that resolves by step.");
        }
    }
    r.stats.strongChordTone = strongN ? (float) strongCt / (float) strongN : 1.f;
    r.stats.inKey = (float) inKeyN / (float) mel.size();

    int lo = 127, hi = 0;
    for (auto& n : mel) { lo = std::min(lo, n.pitch); hi = std::max(hi, n.pitch); }
    r.stats.range = hi - lo;

    // leaps and recovery
    int bigLeaps = 0;
    for (size_t i = 1; i < mel.size(); ++i) {
        const int d = mel[i].pitch - mel[i - 1].pitch;
        const int a = std::abs(d);
        r.stats.largestLeap = std::max(r.stats.largestLeap, a);
        if (a > 4 && i + 1 < mel.size()) {
            const int d2 = mel[i + 1].pitch - mel[i].pitch;
            const bool recovered = (d2 != 0) && ((d > 0) != (d2 > 0)) && std::abs(d2) <= 2;
            if (!recovered && a > 7) {
                ++r.stats.unrecoveredLeaps;
                if (r.stats.unrecoveredLeaps <= 3)
                    add(Sev::Tip, mel[i].start, "Leap without a step back",
                        "A leap of " + std::to_string(a) + " semitones at " + beatLabel(mel[i].start) +
                        " keeps going. Classic toplines answer a big jump by turning back with a step, which makes the leap feel intended.");
            }
        }
        if (a > 12) ++bigLeaps;
    }
    if (bigLeaps) add(Sev::Warn, -1, "Leaps wider than an octave", std::to_string(bigLeaps) + " jump(s) are larger than an octave. Those are hard to sing; keep most moves within a fifth.");

    // repeated notes
    int run = 1;
    for (size_t i = 1; i < mel.size(); ++i) {
        run = (mel[i].pitch == mel[i - 1].pitch) ? run + 1 : 1;
        r.stats.longestRepeat = std::max(r.stats.longestRepeat, run);
    }
    if (r.stats.longestRepeat >= 5)
        add(Sev::Tip, -1, "Stuck on one note", "The same pitch repeats " + std::to_string(r.stats.longestRepeat) + " times in a row. A little movement, or a change of rhythm on the repeats, keeps the ear interested.");

    // range and climax
    if (r.stats.range < 5) add(Sev::Tip, -1, "Narrow range", "The line only covers " + std::to_string(r.stats.range) + " semitones. Chorus lines usually open up to at least an octave to lift the energy.");
    else if (r.stats.range > 19) add(Sev::Warn, -1, "Very wide range", "The line spans " + std::to_string(r.stats.range) + " semitones, more than most singers can reach. Lower the Melody range setting or the top note.");
    int hiCount = 0; for (auto& n : mel) if (n.pitch == hi) ++hiCount;
    if (hiCount == 1) add(Sev::Good, -1, "Clear peak", "The highest note happens once, so it works as the climax of the phrase.");
    else if (hiCount > 3 && mel.size() > 8) add(Sev::Tip, -1, "Peak is not special", "The top note appears " + std::to_string(hiCount) + " times, so none of them stands out. Save the highest note for the most important word or beat.");

    // rhythm and motif repetition
    std::map<std::string, int> cells;
    int cellsTotal = 0;
    for (double bar = 0; bar + 4.0 <= totalBeats + 1e-6; bar += 4.0) {
        std::string sig;
        for (auto& n : mel) if (n.start >= bar - 1e-6 && n.start < bar + 4.0 - 1e-6) sig += std::to_string((int) std::lround((n.start - bar) * 4.0)) + ",";
        if (sig.empty()) continue;
        ++cells[sig]; ++cellsTotal;
    }
    int mostCommon = 0; for (auto& kv : cells) mostCommon = std::max(mostCommon, kv.second);
    r.stats.motifRepeat = cellsTotal ? (float) mostCommon / (float) cellsTotal : 0.f;
    if (cellsTotal >= 3) {
        if (cells.size() == (size_t) cellsTotal) add(Sev::Tip, -1, "No rhythmic hook", "Every bar has a different rhythm, so nothing repeats. Reuse one rhythm every other bar: repetition is what makes a hook memorable.");
        else if (mostCommon == cellsTotal) add(Sev::Tip, -1, "Rhythm never changes", "Every bar plays the same rhythm. Keep the hook but vary one bar (a held note or a pause) so the phrase breathes.");
        else add(Sev::Good, -1, "Hook with variation", "Some bars repeat a rhythm and others change it, the balance most memorable toplines use.");
    }

    // space
    double gaps = 0;
    for (size_t i = 1; i < mel.size(); ++i) gaps = std::max(gaps, mel[i].start - (mel[i - 1].start + mel[i - 1].len));
    if (gaps < 0.01 && mel.size() > 12) add(Sev::Tip, -1, "No room to breathe", "The line never rests. A rest of a beat or two between phrases lets a singer breathe and gives the lyric room.");

    // ending
    {
        const auto& last = mel.back();
        const auto pcs = chordPcsAt(chords, last.start);
        r.stats.endsOnChordTone = pcs.empty() || pcs.count(mod12(last.pitch)) > 0;
        if (r.stats.endsOnChordTone) add(Sev::Good, last.start, "Lands on a chord tone", "The last note (" + beatLabel(last.start) + ") belongs to the chord underneath, so the phrase feels finished.");
        else add(Sev::Warn, last.start, "Ends off the chord", "The last note is not part of the final chord. End on a chord tone (root or third are strongest) so the phrase resolves.");
    }

    if (r.stats.strongChordTone >= 0.8f) add(Sev::Good, -1, "Strong beats sit on the chord", "Most strong-beat notes are chord tones, which makes the melody sound locked to the harmony.");
    else if (r.stats.strongChordTone < 0.5f) add(Sev::Warn, -1, "Melody fights the chords", "Only " + std::to_string((int) std::lround(r.stats.strongChordTone * 100)) + "% of the notes on beats 1 and 3 are chord tones. Move more of them onto chord notes and keep the others for passing steps.");
    if (r.stats.inKey < 0.99f) add(Sev::Tip, -1, "Notes outside the key", std::to_string((int) std::lround((1.f - r.stats.inKey) * 100)) + "% of the notes are outside the scale. That is fine for colour on weak beats, but resolve them by half step.");

    // score
    float sc = 100.f;
    sc -= (1.f - r.stats.strongChordTone) * 35.f;
    sc -= (1.f - r.stats.inKey) * 25.f;
    sc -= (float) std::min(3, r.stats.unrecoveredLeaps) * 4.f;
    sc -= (float) std::min(3, bigLeaps) * 5.f;
    if (!r.stats.endsOnChordTone) sc -= 10.f;
    if (r.stats.range < 5) sc -= 8.f;
    if (r.stats.range > 19) sc -= 8.f;
    if (r.stats.longestRepeat >= 5) sc -= 6.f;
    r.score = std::clamp((int) std::lround(sc), 0, 100);

    std::stable_sort(r.findings.begin(), r.findings.end(), [](const Finding& a, const Finding& b) { return (int) a.sev > (int) b.sev; });
    return r;
}

// ---------------------------------------------------------------------------------------------
CounterpointReport checkCounterpoint(const std::vector<Note>& all, double totalBeats) {
    (void) totalBeats;
    CounterpointReport r;
    const auto mel = partNotes(all, PartMelody);
    const auto bass = partNotes(all, PartBass);
    auto add = [&](Sev sev, double beat, const char* title, const std::string& text) {
        Finding f; f.sev = sev; f.beat = beat; f.title = title; f.text = text; r.findings.push_back(f);
        if (sev == Sev::Warn) ++r.issues;
    };
    if (mel.empty() || bass.empty()) {
        add(Sev::Tip, -1, "Need melody and bass", "The counterpoint check compares the melody with the bass line. Turn both parts on to use it.");
        return r;
    }
    struct Moment { double t; int m, b; };
    std::vector<Moment> mo;
    for (auto& n : mel) {
        const int b = bassAt(bass, n.start);
        if (b < 0) continue;
        if (!mo.empty() && mo.back().t == n.start) continue;
        mo.push_back({ n.start, n.pitch, b });
    }
    r.pairs = (int) mo.size();
    int parallels = 0, hidden = 0, crossings = 0, clashes = 0, gaps = 0;
    auto icOf = [](const Moment& m) { return mod12(m.m - m.b); };
    auto cap = [](int& counter) { return ++counter <= 4; };   // only list the first few of each kind
    const char* kIv[] = { "unison/octave", "", "", "", "", "", "", "fifth" };
    for (size_t i = 0; i < mo.size(); ++i) {
        const auto& cur = mo[i];
        if (cur.m < cur.b && cap(crossings))
            add(Sev::Warn, cur.t, "Voices cross", "At " + beatLabel(cur.t) + " the melody (" + noteNameMidi(cur.m, true) + ") dips below the bass (" + noteNameMidi(cur.b, true) +
                "). Keep the topline above the bass or the two lines swap roles and the harmony muddies.");
        const int ic = icOf(cur);
        if (isStrong(cur.t) && (ic == 1 || ic == 11) && cap(clashes))
            add(Sev::Warn, cur.t, "Half-step clash on a strong beat", "At " + beatLabel(cur.t) + " the melody and bass are a half step apart (b9 or major 7th). On a strong beat that grates; shift one voice by a step.");
        if (cur.m - cur.b > 28 && cap(gaps))
            add(Sev::Tip, cur.t, "Wide gap between voices", "At " + beatLabel(cur.t) + " melody and bass are more than two octaves apart. Chords or a mid-range part usually need to fill that hole.");
        if (i == 0) continue;
        const auto& prv = mo[i - 1];
        const int dm = cur.m - prv.m, db = cur.b - prv.b;
        const bool similar = (dm > 0 && db > 0) || (dm < 0 && db < 0);
        const int pic = icOf(prv);
        if (similar && (ic == 0 || ic == 7)) {
            if (pic == ic && cap(parallels))
                add(Sev::Warn, cur.t, ic == 7 ? "Parallel fifths" : "Parallel octaves",
                    "Melody and bass move together in parallel " + std::string(kIv[ic]) + "s into " + beatLabel(cur.t) +
                    ". The two lines lose their independence; move one of them in the opposite direction or by a different interval.");
            else if (pic != ic && std::abs(dm) > 2 && cap(hidden))
                add(Sev::Tip, cur.t, "Hidden fifth or octave", "Both voices leap the same way into a perfect " + std::string(ic == 7 ? "fifth" : "octave") + " at " + beatLabel(cur.t) +
                    ". It sounds hollow; step the melody into it or move the bass the other way.");
        }
    }
    if (r.issues == 0) add(Sev::Good, -1, "Clean voice leading", "No parallel fifths or octaves, no crossings and no strong-beat half-step clashes between melody and bass in " + std::to_string(r.pairs) + " compared moments.");
    std::stable_sort(r.findings.begin(), r.findings.end(), [](const Finding& a, const Finding& b) { return (int) a.sev > (int) b.sev; });
    return r;
}

} // namespace sc
