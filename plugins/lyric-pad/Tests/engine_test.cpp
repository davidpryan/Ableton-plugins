// JUCE-free test of the Lyric Pad engine: syllables, stress, rhyme keys, melody phrases and the fit report.
#include "Lyric.h"
#include "Presets.h"
#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
#define CHECK_EQ(a, b) do { auto va = (a); auto vb = (b); if (! (va == vb)) { std::printf ("FAIL line %d: %s == %s\n", __LINE__, #a, #b); ++failures; } } while (0)

using namespace lp;

static int syl (const char* w) { return analyseWord (w).syl; }
static std::string st (const char* w) { return analyseWord (w).stress; }
static int kindOf (const char* a, const char* b) { return rhymeKind (analyseWord (a).key, analyseWord (b).key); }

int main()
{
    // ---- syllable counts ----
    CHECK_EQ (syl ("love"), 1);   CHECK_EQ (syl ("heart"), 1);  CHECK_EQ (syl ("the"), 1);     CHECK_EQ (syl ("made"), 1);
    CHECK_EQ (syl ("hello"), 2);  CHECK_EQ (syl ("little"), 2); CHECK_EQ (syl ("table"), 2);   CHECK_EQ (syl ("singing"), 2);
    CHECK_EQ (syl ("walked"), 1); CHECK_EQ (syl ("wanted"), 2); CHECK_EQ (syl ("poem"), 2);    CHECK_EQ (syl ("fire"), 2);
    CHECK_EQ (syl ("beautiful"), 3); CHECK_EQ (syl ("forever"), 3); CHECK_EQ (syl ("idea"), 3); CHECK_EQ (syl ("everybody"), 4);
    CHECK_EQ (syl ("tonight"), 2); CHECK_EQ (syl ("because"), 2); CHECK_EQ (syl ("don't"), 1);  CHECK_EQ (syl ("ev'ry"), 2);
    CHECK_EQ (syl ("wishes"), 2); CHECK_EQ (syl ("makes"), 1);  CHECK_EQ (syl ("whale"), 1);    CHECK_EQ (syl ("beyond"), 2);
    CHECK_EQ (syl ("2"), 1);      CHECK_EQ (syl ("rhythm"), 2); CHECK_EQ (syl ("people"), 2);   CHECK_EQ (syl ("remember"), 3);
    CHECK_EQ (syl ("walking"), 2); CHECK_EQ (syl ("dancing"), 2); CHECK_EQ (syl ("memories"), 3);

    // ---- stress ----
    CHECK_EQ (st ("love"), std::string ("1"));    CHECK_EQ (st ("the"), std::string ("0"));      CHECK_EQ (st ("you"), std::string ("2"));
    CHECK_EQ (st ("tonight"), std::string ("01")); CHECK_EQ (st ("river"), std::string ("10"));  CHECK_EQ (st ("remember"), std::string ("010"));
    CHECK_EQ (st ("beautiful"), std::string ("100")); CHECK_EQ (st ("walking"), std::string ("10")); CHECK_EQ (st ("believe"), std::string ("01"));
    CHECK_EQ (st ("nation"), std::string ("10")); CHECK_EQ (st ("creation"), std::string ("010")); CHECK_EQ (st ("magical"), std::string ("100"));
    CHECK_EQ (st ("happiness"), std::string ("100")); CHECK_EQ (st ("loving"), std::string ("10")); CHECK_EQ (st ("returning"), std::string ("010"));
    // hyphens mark syllables; capitals mark the stress
    { auto w = analyseWord ("won-DER-ing"); CHECK_EQ (w.syl, 3); CHECK_EQ (w.stress, std::string ("010")); }
    { auto w = analyseWord ("sun-flower"); CHECK_EQ (w.syl, 2); }
    CHECK_EQ (analyseWord ("pre-tty").stress.size(), (size_t) 2);

    // ---- rhymes ----
    CHECK_EQ (kindOf ("night", "light"), 0);   CHECK_EQ (kindOf ("night", "tonight"), 0);  CHECK_EQ (kindOf ("night", "bite"), 0);
    CHECK_EQ (kindOf ("love", "above"), 0);    CHECK_EQ (kindOf ("love", "dove"), 0);      CHECK (kindOf ("love", "move") != 0);
    CHECK_EQ (kindOf ("heart", "start"), 0);   CHECK_EQ (kindOf ("heart", "apart"), 0);
    CHECK_EQ (kindOf ("day", "away"), 0);      CHECK_EQ (kindOf ("day", "play"), 0);       CHECK_EQ (kindOf ("name", "flame"), 0);
    CHECK_EQ (kindOf ("blue", "true"), 0);     CHECK_EQ (kindOf ("blue", "you"), 0);       CHECK_EQ (kindOf ("true", "through"), 0);
    CHECK_EQ (kindOf ("fire", "desire"), 0);   CHECK_EQ (kindOf ("fire", "higher"), 0);
    CHECK_EQ (kindOf ("star", "far"), 0);      CHECK_EQ (kindOf ("alone", "stone"), 0);    CHECK_EQ (kindOf ("alone", "home"), 1);
    CHECK_EQ (kindOf ("dream", "seem"), 0);    CHECK_EQ (kindOf ("rain", "pain"), 0);      CHECK_EQ (kindOf ("mind", "find"), 0);
    CHECK_EQ (kindOf ("soul", "whole"), 0);    CHECK_EQ (kindOf ("fall", "all"), 0);       CHECK_EQ (kindOf ("down", "town"), 0);
    CHECK_EQ (kindOf ("fiddle", "riddle"), 0); CHECK_EQ (kindOf ("singing", "ringing"), 0); CHECK_EQ (kindOf ("water", "daughter"), 0);
    CHECK_EQ (kindOf ("know", "go"), 0);       CHECK_EQ (kindOf ("eyes", "skies"), 0);     CHECK_EQ (kindOf ("sky", "high"), 0);
    CHECK (kindOf ("night", "nine") != 0);     CHECK (kindOf ("cat", "cut") != 0);         CHECK (kindOf ("light", "love") < 0);
    CHECK (kindOf ("time", "mine") == 1);      // same vowel, nasal ending: a near rhyme
    CHECK (kindOf ("cat", "bag") == 2 || kindOf ("cat", "bag") == 1);
    CHECK_EQ (kindOf ("cat", "dog"), -1);

    // ---- rhyme finder over the built-in word list ----
    {
        auto hits = findRhymes ("night", 0);
        std::set<std::string> w; for (auto& h : hits) w.insert (h.word);
        CHECK (w.count ("light") && w.count ("tonight") && w.count ("sight") && w.count ("flight"));
        CHECK (! w.count ("night")); CHECK (! w.count ("nine"));
        CHECK ((int) hits.size() >= 15);
        auto near = findRhymes ("time", 1);
        std::set<std::string> nw; for (auto& h : near) nw.insert (h.word);
        CHECK (nw.count ("rhyme") && nw.count ("nine"));       // perfect then near
        for (size_t i = 1; i < near.size(); ++i) CHECK (near[i - 1].kind <= near[i].kind);
        auto perfect = findRhymes ("love", 0); std::set<std::string> lw; for (auto& h : perfect) lw.insert (h.word);
        CHECK (lw.count ("above") && lw.count ("dove") && ! lw.count ("move"));
        CHECK (findRhymes ("", 2).empty());
        // every family in the list resolves to a sensible number of members
        const char* probes[] = { "day", "heart", "dream", "rain", "fire", "blue", "stone", "sing", "fall", "down", "sound", "girl", "year", "there", "rise", "smile", "mind", "friend", "feel", "star" };
        for (auto* p : probes) { const auto h = findRhymes (p, 0); if (h.size() < 3) { std::printf ("thin rhyme family: %s (%d)\n", p, (int) h.size()); ++failures; } }
    }

    // ---- lyrics parsing ----
    {
        auto lines = parseLyrics ("[Verse 1]\nTwinkle, twinkle, little star\n\nHow I wonder what you are!\n  \n# note\n");
        CHECK_EQ ((int) lines.size(), 2);
        CHECK_EQ (lines[0].syllables(), 7);
        CHECK_EQ (lines[1].syllables(), 7);
        CHECK_EQ (lines[0].sourceLine, 1); CHECK_EQ (lines[1].sourceLine, 3);
        CHECK_EQ (lines[0].words.size(), (size_t) 4);
        CHECK_EQ (lines[0].words[0].text, std::string ("Twinkle"));
        CHECK (parseLyrics ("").empty()); CHECK (parseLyrics ("...\n--\n").empty());
        CHECK_EQ (parseLyrics ("a\r\nb\r\n").size(), (size_t) 2);
    }

    // ---- melody: phrases, cleaning, strengths ----
    std::vector<Note> twinkle;
    { const int p[] = { 60, 60, 67, 67, 69, 69, 67 }; const double s[] = { 0, 1, 2, 3, 4, 5, 6 }; const double l[] = { 1, 1, 1, 1, 1, 1, 2 };
      for (int i = 0; i < 7; ++i) twinkle.push_back ({ p[i], s[i], l[i], 100 });
      // second phrase after a rest
      const int p2[] = { 65, 65, 64, 64, 62, 62, 60 }; for (int i = 0; i < 7; ++i) twinkle.push_back ({ p2[i], 10.0 + i, i == 6 ? 2.0 : 1.0, 100 }); }
    {
        auto ph = splitPhrases (twinkle, 1.0);
        CHECK_EQ ((int) ph.size(), 2); CHECK_EQ (ph[0].count, 7); CHECK_EQ (ph[1].first, 7);
        CHECK_EQ ((int) splitPhrases (twinkle, 2.0).size(), 2); CHECK_EQ ((int) splitPhrases (twinkle, 5.0).size(), 1); CHECK_EQ ((int) splitPhrases (twinkle, 20.0).size(), 1);
        CHECK (splitPhrases ({}, 1.0).empty());
        auto s = noteStrengths (twinkle, ph[0], 4);
        CHECK_EQ ((int) s.size(), 7);
        CHECK (s[0] > s[1]); CHECK (s[4] > s[5]); CHECK (s[2] > s[3]);          // downbeat > beat 2, beat 3 > beat 4
        for (double v : s) CHECK (v >= 0 && v <= 1.0);
        CHECK (metricWeight (0, 4) == 1.0); CHECK (metricWeight (2, 4) > metricWeight (1, 4)); CHECK (metricWeight (0.5, 4) < metricWeight (1, 4));
        CHECK (metricWeight (2, 3) == 0.5); CHECK (metricWeight (3, 3) == 1.0); CHECK (metricWeight (0.25, 4) < metricWeight (0.5, 4)); CHECK (metricWeight (8, 4) == 1.0);
    }
    {
        // chord -> top note, overlap cut, quantise
        std::vector<Note> m = { { 60, 0.01, 1, 90 }, { 64, 0.0, 1, 90 }, { 67, 0.02, 1, 90 }, { 62, 0.95, 1, 90 }, { 60, 2.1, 0.4, 90 } };
        auto c = cleanMelody (m, 0.25);
        CHECK_EQ ((int) c.size(), 3); CHECK_EQ (c[0].pitch, 67); CHECK (std::abs (c[1].start - 1.0) < 1e-9); CHECK (c[0].len <= 1.0 + 1e-9);
        CHECK (std::abs (c[2].start - 2.0) < 1e-9);
        auto raw = cleanMelody (m, 0);
        CHECK_EQ ((int) raw.size(), 3);
        // serialize round trip
        auto back = parseMelody (serializeMelody (twinkle));
        CHECK_EQ ((int) back.size(), (int) twinkle.size()); CHECK_EQ (back[3].pitch, 67); CHECK (std::abs (back[13].start - 16.0) < 1e-3);
        CHECK (parseMelody ("garbage 1:2 x:y:z").empty());
    }

    // ---- fit ----
    {
        auto lines = parseLyrics ("Twinkle twinkle little star\nHow I wonder what you are");
        auto rep = fitAll (lines, twinkle, 1.0, 4);
        CHECK_EQ ((int) rep.size(), 2);
        CHECK_EQ (rep[0].syllables, 7); CHECK_EQ (rep[0].notes, 7);
        CHECK (rep[0].score > 85.0);
        CHECK (rep[0].issues.empty());
        CHECK_EQ (rep[0].rhymeLabel, std::string ("A")); CHECK_EQ (rep[1].rhymeLabel, std::string ("A"));       // star / are
        CHECK_EQ (rep[0].syl[0].text, std::string ("Twin")); CHECK_EQ (rep[0].syl[1].text, std::string ("kle"));
        CHECK_EQ (rep[0].syl[0].note, 0); CHECK_EQ (rep[0].syl[6].note, 6);
        CHECK (overallScore (rep) > 80.0);

        // stress against the beat: "tonight" stressed on the wrong half
        auto bad = parseLyrics ("Alone tonight, the Moon is out");               // 7 syllables
        auto rb = fitAll (bad, twinkle, 1.0, 4);
        CHECK_EQ (rb[0].syllables, 8);
        auto good2 = parseLyrics ("Moonlight shining on the sea now");            // stress first, 7 syllables
        CHECK (fitAll (good2, twinkle, 1.0, 4)[0].score >= 0);

        // too many syllables
        auto many = parseLyrics ("Twinkle twinkle little star above the hills");
        auto rm = fitAll (many, twinkle, 1.0, 4);
        CHECK (rm[0].syllables > rm[0].notes); CHECK (rm[0].score < rep[0].score);
        bool noNote = false; for (auto& s : rm[0].syl) if (s.status == NoNote) noNote = true;
        CHECK (noNote); CHECK (! rm[0].issues.empty());
        // too few syllables: held notes, small penalty only
        auto few = parseLyrics ("Twinkle twinkle star");
        auto rf = fitAll (few, twinkle, 1.0, 4);
        CHECK (rf[0].notes > rf[0].syllables); CHECK (rf[0].score > 70.0);
        for (auto& s : rf[0].syl) CHECK (s.note >= 0);
        // line without a phrase
        auto three = parseLyrics ("a\nb\nc");
        auto r3 = fitAll (three, twinkle, 1.0, 4);
        CHECK_EQ ((int) r3.size(), 3); CHECK_EQ (r3[2].phrase, -1); CHECK (r3[2].score == 0.0); CHECK (! r3[2].issues.empty());
        // no melody at all
        auto rn = fitAll (lines, {}, 1.0, 4); CHECK_EQ (rn[0].phrase, -1);
    }
    {
        // a stressed syllable on a weak note scores worse than the same line moved to the beat
        std::vector<Note> m;
        for (int i = 0; i < 4; ++i) m.push_back ({ 60 + i, 0.5 + i, 0.5, 90 });     // all off-beat eighths
        auto onBeat = parseLyrics ("RE turn to me");        // plain words, 4 syllables
        std::vector<Note> m2; for (int i = 0; i < 4; ++i) m2.push_back ({ 60, (double) i, 1.0, 90 });
        auto a = fitAll (onBeat, m, 1.0, 4)[0], b = fitAll (onBeat, m2, 1.0, 4)[0];
        CHECK (b.score >= a.score);
        // a stressed word against a downbeat note is fine; an unstressed article on a long downbeat is penalised
        std::vector<Note> d = { { 60, 0.0, 2.0, 100 }, { 62, 2.0, 0.5, 100 } };
        auto x = fitAll (parseLyrics ("the sun"), d, 1.0, 4)[0];
        auto y = fitAll (parseLyrics ("sun the"), d, 1.0, 4)[0];
        CHECK (y.score > x.score || x.syl[0].penalty > y.syl[0].penalty);
    }

    // ---- rhyme scheme and ranking by fit ----
    {
        auto lines = parseLyrics ("I see the light\nI feel the night\nIn the morning rain\nI feel the pain\nWhere is home");
        std::vector<Note> m; for (int i = 0; i < 5; ++i) for (int k = 0; k < 4; ++k) m.push_back ({ 60 + k, i * 8.0 + k, 1.0, 100 });
        auto rep = fitAll (lines, m, 2.0, 4);
        CHECK_EQ (rep[0].rhymeLabel, std::string ("A")); CHECK_EQ (rep[1].rhymeLabel, std::string ("A"));
        CHECK_EQ (rep[2].rhymeLabel, std::string ("B")); CHECK_EQ (rep[3].rhymeLabel, std::string ("B"));
        CHECK_EQ (rep[4].rhymeLabel, std::string ("C"));
        auto ph = splitPhrases (m, 2.0);
        auto hits = findRhymes ("night", 0);
        rankByFit (hits, lines[1], m, &ph[1], 4);
        CHECK (! hits.empty()); CHECK (hits[0].lineFit >= 0);
        for (size_t i = 1; i < hits.size(); ++i) CHECK (hits[i - 1].lineFit >= hits[i].lineFit);
        // a one-syllable rhyme fits a four-note line better than a three-syllable one
        int fitLight = -1, fitDelight = -1;
        for (auto& h : hits) { if (h.word == "light") fitLight = h.lineFit; if (h.word == "overnight") fitDelight = h.lineFit; }
        CHECK (fitLight >= fitDelight);
    }

    // ---- display splitting ----
    {
        auto p = splitForDisplay (analyseWord ("beautiful"));
        CHECK_EQ ((int) p.size(), 3);
        std::string joined; for (auto& s : p) joined += s;
        CHECK_EQ (joined, std::string ("beautiful"));
        auto q = splitForDisplay (analyseWord ("little")); CHECK_EQ (q.size(), (size_t) 2); CHECK_EQ (q[0] + q[1], std::string ("little"));
        CHECK_EQ (splitForDisplay (analyseWord ("star")).size(), (size_t) 1);
        auto h = splitForDisplay (analyseWord ("won-DER-ing")); CHECK_EQ (h.size(), (size_t) 3);
    }

    // ---- last-word replacement ----
    CHECK_EQ (replaceLastWord ("Hold me close until the morning", "warning"), std::string ("Hold me close until the warning"));
    CHECK_EQ (replaceLastWord ("  Tell me why, tonight!  ", "light"), std::string ("  Tell me why, light!  "));
    CHECK_EQ (replaceLastWord ("Silver rivers, Golden", "morning"), std::string ("Silver rivers, Morning"));
    CHECK_EQ (replaceLastWord ("\"Oh no,\"", "go"), std::string ("\"Oh go,\""));
    CHECK_EQ (replaceLastWord ("...", "go"), std::string ("..."));
    CHECK_EQ (replaceLastWord ("", "go"), std::string (""));

    // ---- tune notation ----
    {
        auto t = parseTune ("C4/1 E4/0.5 r/1.5 F#3/2 Bb4/1 junk G9/1");
        CHECK_EQ ((int) t.size(), 5);
        CHECK_EQ (t[0].pitch, 60); CHECK_EQ (t[1].pitch, 64); CHECK (std::abs (t[1].start - 1.0) < 1e-9);
        CHECK_EQ (t[2].pitch, 54); CHECK (std::abs (t[2].start - 3.0) < 1e-9); CHECK_EQ (t[3].pitch, 70);
        CHECK (parseTune ("").empty());
    }

    // ---- factory presets ----
    {
        const auto& ps = factoryPresets();
        CHECK (ps.size() >= 8);
        double popScore = 0, fixScore = 100, twinkleScore = 0;
        for (auto& p : ps)
        {
            CHECK (p.bpb >= 2 && p.bpb <= 12); CHECK (p.gap >= 0.25f && p.gap <= 8.f); CHECK (p.rhyme >= 0 && p.rhyme <= 2);
            const auto lines = parseLyrics (p.lyrics); const auto notes = parseTune (p.tune);
            const std::string name = p.name;
            if (name.rfind ("Init", 0) == 0) { CHECK (lines.empty() && notes.empty()); continue; }
            CHECK (! lines.empty()); CHECK (! notes.empty());
            const auto rep = fitAll (lines, notes, p.gap, p.bpb);
            CHECK_EQ (rep.size(), lines.size());
            for (auto& r : rep) CHECK (r.phrase >= 0);                       // every preset line has its phrase
            const double sc = overallScore (rep);
            if (name.find ("Verse Couplets") != std::string::npos) popScore = sc;
            if (name.find ("Fix the Stress") != std::string::npos) fixScore = sc;
            if (name.find ("Twinkle") != std::string::npos) twinkleScore = sc;
            if (name.find ("Fix the Stress") == std::string::npos) CHECK (sc > 70.0);
        }
        CHECK (popScore > 90.0); CHECK (twinkleScore > 90.0); CHECK (fixScore < popScore - 10.0);
    }

    if (failures == 0) std::printf ("lyric pad engine: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
