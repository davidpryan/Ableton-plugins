// Lyric Pad engine (JUCE-free): English syllable counting and word stress, spelling-based rhyme keys,
// melody phrase/strength analysis and the lyric-to-melody fit report.
//
// Everything here is rule based and offline: a small stress table for common words plus spelling heuristics.
// It is a writing aid, not a pronouncing dictionary; the README says where it guesses and how to override it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace lp
{
// ======================================================================================================
// Text helpers
// ======================================================================================================
inline std::string lowerStr (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }
inline bool isAlphaCh (char c) { return std::isalpha ((unsigned char) c) != 0; }
inline bool isUpperCh (char c) { return std::isupper ((unsigned char) c) != 0; }

// Letters only, lower case ("don't" -> "dont", "ev'ry" -> "evry"). UTF-8 apostrophes are skipped as non-letters.
inline std::string lettersOf (const std::string& s)
{
    std::string r;
    for (char c : s) if (isAlphaCh (c)) r += (char) std::tolower ((unsigned char) c);
    return r;
}

// ======================================================================================================
// Vowel groups (syllable nuclei)
// ======================================================================================================
struct Group { int s, e; };     // [s, e)

inline bool plainVowel (char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u'; }

inline bool vowelAt (const std::string& w, int i)
{
    const char c = w[(size_t) i];
    if (plainVowel (c)) return ! (c == 'u' && i > 0 && w[(size_t) i - 1] == 'q');
    if (c == 'y')
    {
        if (i == 0) return false;
        const bool prevV = plainVowel (w[(size_t) i - 1]), nextV = i + 1 < (int) w.size() && plainVowel (w[(size_t) i + 1]);
        return ! (prevV && nextV);
    }
    return false;
}

inline std::vector<Group> vowelGroups (const std::string& w)
{
    std::vector<Group> g;
    const int n = (int) w.size();
    int i = 0;
    while (i < n)
    {
        if (! vowelAt (w, i)) { ++i; continue; }
        int j = i; while (j < n && vowelAt (w, j)) ++j;
        const std::string run = w.substr ((size_t) i, (size_t) (j - i));
        const char prev = i > 0 ? w[(size_t) i - 1] : 0;
        const bool softPrev = prev == 'c' || prev == 't' || prev == 's' || prev == 'x' || prev == 'g';
        if ((run == "ia" || run == "io" || run == "iu") && ! softPrev) { g.push_back ({ i, i + 1 }); g.push_back ({ i + 1, j }); }
        else if (run == "iou" && ! softPrev) { g.push_back ({ i, i + 1 }); g.push_back ({ i + 1, j }); }
        else if (run == "yi") { g.push_back ({ i, i + 1 }); g.push_back ({ i + 1, j }); }
        else if (run == "eo" || (run == "ua" && prev != 'q' && prev != 'g')) { g.push_back ({ i, i + 1 }); g.push_back ({ i + 1, j }); }
        else g.push_back ({ i, j });
        i = j;
    }
    // silent endings
    if (g.size() > 1)
    {
        const Group last = g.back();
        const char p1 = n >= 2 ? w[(size_t) n - 2] : 0, p2 = n >= 3 ? w[(size_t) n - 3] : 0;
        if (last.s == n - 1 && last.e == n && w[(size_t) n - 1] == 'e' && ! vowelAt (w, n - 2))
        {
            const bool consLe = p1 == 'l' && n >= 3 && ! vowelAt (w, n - 3);       // "table", "little" keep their e
            if (! consLe) g.pop_back();
        }
        else if (last.s == n - 2 && last.e == n - 1 && w[(size_t) n - 2] == 'e' && w[(size_t) n - 1] == 'd' && p2 != 't' && p2 != 'd'
                 && n >= 3 && ! vowelAt (w, n - 3))
            g.pop_back();
        else if (last.s == n - 2 && last.e == n - 1 && w[(size_t) n - 2] == 'e' && w[(size_t) n - 1] == 's' && n >= 3 && ! vowelAt (w, n - 3))
        {
            const bool sib = p2 == 's' || p2 == 'x' || p2 == 'z' || p2 == 'c' || p2 == 'g' || (p2 == 'h' && n >= 4 && (w[(size_t) n - 4] == 's' || w[(size_t) n - 4] == 'c'));
            if (! sib) g.pop_back();
        }
    }
    return g;
}

// ======================================================================================================
// Stress
// ======================================================================================================
// Pattern characters: '1' stressed, '0' unstressed, '2' flexible (pronouns and the like: fine on either).
inline const std::unordered_map<std::string, std::string>& stressTable()
{
    static const std::unordered_map<std::string, std::string> t = [] {
        std::unordered_map<std::string, std::string> m;
        auto add = [&m] (const char* pat, const char* words) {
            std::string w;
            for (const char* p = words;; ++p)
            {
                if (*p == ' ' || *p == 0) { if (! w.empty()) m[w] = pat; w.clear(); if (*p == 0) break; }
                else w += *p;
            }
        };
        add ("01", "above alone away around across afraid again ago alive apart aside asleep awake aware along among attack arrive appear "
                   "behind beside between beyond believe because before begin below belong become beneath beware decide deny desire destroy "
                   "deserve despair forget forgive forgot embrace escape explain express excuse indeed inside instead invite outside return "
                   "remain remove repeat reply report request resist relax release refuse regret remind reveal toward upon until undo unknown "
                   "without within hello goodbye guitar police hotel surround parade mistake perhaps prepare pretend protect provide suppose "
                   "support survive surprise disguise display dismiss tonight today alright okay create react machine unless pursue "
                   "excite explode explore extreme exact exist insane inspire ignite ignore enjoy engage entire decay replay betray allow allowed "
                   "divide divine balloon cartoon design designed improve "
                   "demand defend deceive delay deliver relate rely repair rebel receive reflect refrain reject rejoice");
        add ("010", "tomorrow together forever remember forgotten idea unafraid creation whatever discover recover");
        add ("100", "yesterday everyone everything anyone anything nobody somebody anywhere beautiful wonderful melody memory radio family "
                    "different chocolate favorite camera general separate magical emotional miracle ordinary diamonds seventeen");
        add ("1000", "everybody anybody");
        add ("001", "disappear understand overcome overflow");
        add ("10", "every evening heaven being poem poet ruin science quiet diamond fire hour flower power tower shower higher lion people "
                   "rhythm business wednesday something somewhere nowhere being lonely angel angels over never ever river maybe");
        add ("1", "eyes eye isle aisle one once two what");
        add ("0", "a an the of to in on at and but or nor so if as is are was were be am been for from by with than then");
        add ("2", "i me my we us our you your he him his she her they them their it its this that these those do does did can will would "
                  "shall should could may might must not no up out off just all");
        return m;
    }();
    return t;
}

inline bool trochaicEnding (const std::string& w)
{
    static const char* ends[] = { "er", "ing", "ed", "ly", "le", "ow", "en", "ful", "less", "ish", "ness", "age", "or", "on", "ic" };
    for (auto* e : ends) { const size_t l = std::char_traits<char>::length (e); if (w.size() > l && w.compare (w.size() - l, l, e) == 0) return true; }
    if (w.size() > 2 && w.back() == 'y' && ! plainVowel (w[w.size() - 2])) return true;      // happy, but not "betray"
    return false;
}

// Stress digits for a lower-case letters-only word with `n` syllables.
inline std::string stressFor (const std::string& w, int n, int depth = 0)
{
    if (n <= 0) return "";
    auto it = stressTable().find (w);
    if (it != stressTable().end()) return it->second;
    if (n == 1) return "1";
    const std::vector<Group> g = vowelGroups (w);
    std::string out ((size_t) n, '0');
    const int nn = (int) g.size();
    auto setPrimary = [&] (int idx) { out[(size_t) std::max (0, std::min (n - 1, idx))] = '1'; };

    // suffixes that carry no stress of their own: stress the stem
    static const char* weak[] = { "ing", "ers", "er", "ly", "ness", "less", "ful", "est", "ish", "ed", "es", "s" };
    if (depth < 2)
        for (auto* sfx : weak)
        {
            const size_t l = std::char_traits<char>::length (sfx);
            if (w.size() > l + 2 && w.compare (w.size() - l, l, sfx) == 0)
            {
                const std::string stem = w.substr (0, w.size() - l);
                const int sn = (int) vowelGroups (stem).size();
                if (sn >= 1 && sn < n && sn >= n - 2)
                {
                    std::string sp = stressFor (stem, sn, depth + 1);
                    if ((int) sp.size() == sn) { sp.append ((size_t) (n - sn), '0'); return sp; }
                }
            }
        }
    auto endsWith = [&] (const char* e) { const size_t l = std::char_traits<char>::length (e); return w.size() > l && w.compare (w.size() - l, l, e) == 0; };
    if (n >= 2 && (endsWith ("tion") || endsWith ("sion") || endsWith ("cian") || endsWith ("tian"))) { setPrimary (nn - 2); return out; }
    if (n >= 3 && (endsWith ("ity") || endsWith ("ify") || endsWith ("ical") || endsWith ("ogy"))) { setPrimary (nn - 3); return out; }
    if (n >= 3 && endsWith ("ic")) { setPrimary (nn - 2); return out; }
    if (n == 2)
    {
        const bool pre = (w.size() >= 5) && ! trochaicEnding (w) &&
                         ((w[0] == 'a' && ! vowelAt (w, 1)) || ((w.compare (0, 2, "be") == 0 || w.compare (0, 2, "de") == 0 || w.compare (0, 2, "re") == 0) && ! vowelAt (w, 2)));
        setPrimary (pre ? 1 : 0);
        return out;
    }
    // three or more: the third syllable from the end
    setPrimary (n - 3);
    return out;
}

// ======================================================================================================
// Words
// ======================================================================================================
struct WordInfo
{
    std::string text;           // as typed (punctuation trimmed)
    std::string key;            // rhyme key, "-" separated tokens, e.g. "AI-T"
    std::string stress;         // one digit per syllable
    int syl = 1;
    bool hyphenated = false;
};

// ---- rhyme keys ---------------------------------------------------------------------------------------
inline const std::unordered_map<std::string, std::string>& keyTable()
{
    static const std::unordered_map<std::string, std::string> t = [] {
        std::unordered_map<std::string, std::string> m;
        auto add = [&m] (const char* key, const char* words) {
            std::string w;
            for (const char* p = words;; ++p)
            {
                if (*p == ' ' || *p == 0) { if (! w.empty()) m[w] = key; w.clear(); if (*p == 0) break; }
                else w += *p;
            }
        };
        add ("U-V", "love above dove glove shove of");
        add ("AI-T", "midnight moonlight daylight starlight highlight spotlight sunlight overnight goodnight");
        add ("AI-R", "liar choir");
        add ("AI-D", "guide");
        add ("AI-Z", "disguise");
        add ("U-CH", "touch much such");
        add ("U-NG", "young");
        add ("E-S-T", "guest");
        add ("E-S", "guess");
        add ("U-D", "blood flood");
        add ("U-V-R", "lover cover discover recover");
        add ("OU-V-R", "over clover rover moreover");
        add ("U-N-D-R", "wonder thunder under");
        add ("U-V-I-NG", "loving shoving");
        add ("UU-V-I-NG", "moving proving");
        add ("U-N-II", "money honey");
        add ("E-N-II", "any many");
        add ("OU-D", "showed snowed slowed flowed glowed");
        add ("UU-Z", "news blues");
        add ("AI-N-D", "signed designed");
        add ("AI-M", "climb");
        add ("EI-D", "played stayed prayed");
        add ("EI-K", "break");
        add ("EI-T", "great");
        add ("II", "key");
        add ("UU", "view");
        add ("II-V", "receive conceive deceive perceive");
        add ("II-L-I-NG", "ceiling");
        add ("E-N", "again");
        add ("ER", "prayer");
        add ("OR-N-I-NG", "warning");
        add ("UU-V", "move prove groove improve");
        add ("UU-Z", "lose shoes choose whose");
        add ("AR-T", "heart hearts");
        add ("U-N", "one done none son ton won");
        add ("U-M", "come some become from");
        add ("U-T", "what but cut shut gut");
        add ("U-Z", "does");
        add ("O-N", "gone");
        add ("UU", "who do to two too through true you");
        add ("OR", "your four pour door floor poor more before war");
        add ("OR-M", "warm");
        add ("OR-N", "warn born torn worn morn");
        add ("OR-T", "court");
        add ("OR-S", "course source");
        add ("UH-D", "could would should good stood wood hood");
        add ("UH-K", "book look took shook cook hook");
        add ("UH-T", "foot put");
        add ("UH-L", "full pull");
        add ("E-D", "said head dead bread instead ahead spread thread dread");
        add ("E-Z", "says");
        add ("E-N-D", "friend");
        add ("E-N-D-Z", "friends");
        add ("AI-Z", "eyes");
        add ("AI", "eye buy guy bye dye rye high sigh thigh why my sky fly try cry dry fry shy by");
        add ("AI-T", "height");
        add ("EI-T", "eight weight straight wait late gate hate fate date");
        add ("OU", "low slow know show grow flow glow snow blow throw below crow row bestow though although ago go no so oh");
        add ("OU-N", "own known grown blown shown flown thrown sown");
        add ("OU-L", "soul whole hole goal role pole stole");
        add ("OW-R", "hour our flour sour devour");
        add ("UR-D", "heard word third bird");
        add ("UR-TH", "earth worth birth");
        add ("UR-N", "learn earn burn turn");
        add ("UR-L", "pearl girl world curl");
        add ("UR-K", "work");
        add ("UR-S", "worse nurse curse purse");
        add ("UR-CH", "search church");
        add ("UR", "were her stir fur");
        add ("ER", "there where their bear wear tear swear pear");
        add ("AR", "are");
        add ("A-F", "laugh");
        add ("U-F", "enough rough tough");
        add ("O-F", "cough");
        add ("O-T-R", "water daughter");
        add ("O-T", "thought brought bought fought caught taught sought ought");
        add ("E-TH", "breath death");
        add ("E-LTH", "health wealth");
        add ("E-T", "threat sweat");
        add ("E-NT", "meant");
        add ("E-D-II", "ready steady");
        add ("E-V-II", "heavy");
        add ("E-V-N", "heaven");
        add ("E-TH-R", "weather feather leather");
        add ("E-ZH-R", "pleasure measure treasure");
        add ("U-TH-R", "mother brother other another smother");
        add ("U-V-R", "lover cover discover recover");
        
        add ("UU-TH", "youth truth");
        return m;
    }();
    return t;
}


// Converts the tail of a word (from its stressed vowel group to the end) to phoneme-like tokens.
inline std::vector<std::string> soundTokens (const std::string& t)
{
    const int n = (int) t.size();
    std::vector<std::string> out;
    auto V = [&] (int i) { return i >= 0 && i < n && (i == 0 ? true : vowelAt (t, i)); };
    auto push = [&] (const std::string& s) { if (s.empty()) return; if (! out.empty() && out.back() == s) return; out.push_back (s); };
    auto at = [&] (int i, const char* s) { const int l = (int) std::char_traits<char>::length (s); return i >= 0 && i + l <= n && t.compare ((size_t) i, (size_t) l, s) == 0; };
    auto rest = [&] (int i) { return t.substr ((size_t) i); };
    auto longV = [&] (int j)            // vowel ends at j: long if one consonant then a final e (or "le")
    {
        if (j < n && ! V (j))
        {
            const int k = j + 1;
            if (k == n - 1 && t[(size_t) k] == 'e') return true;
            if (k == n - 2 && t[(size_t) k] == 'e' && t[(size_t) k + 1] == 'd' && t[(size_t) j] != 't' && t[(size_t) j] != 'd') return true;
            if (k == n - 2 && t[(size_t) k] == 'l' && t[(size_t) k + 1] == 'e' && t[(size_t) j] != 'l') return true;
        }
        return false;
    };

    int i = 0; bool first = true;
    while (i < n)
    {
        if (V (i))
        {
            int j = i; while (j < n && V (j)) ++j;
            const std::string run = t.substr ((size_t) i, (size_t) (j - i));
            if (first)
            {
                first = false;
                if (at (i, "igh")) { push ("AI"); i += 3; continue; }
                if (run == "yi") { push ("AI"); i += 1; continue; }
                const bool hasR = j < n && t[(size_t) j] == 'r';
                const int afterR = j + 1;
                const bool finalE = afterR == n - 1 && t[(size_t) afterR] == 'e';
                const bool rCtl = hasR && (afterR >= n || ! V (afterR) || finalE);
                if (rCtl)
                {
                    std::string code;
                    if (run == "a") code = finalE ? "ER" : "AR";
                    else if (run == "e") code = finalE ? "IR" : "UR";
                    else if (run == "i") { if (finalE) { push ("AI"); push ("R"); i = n; continue; } code = "UR"; }
                    else if (run == "o" || run == "oo" || run == "oa") code = "OR";
                    else if (run == "u") { if (finalE) { push ("UU"); push ("R"); i = n; continue; } code = "UR"; }
                    else if (run == "ea" || run == "ee" || run == "ie") code = "IR";
                    else if (run == "ai") code = "ER";
                    if (! code.empty()) { push (code); i = finalE ? n : afterR; continue; }
                }
                if (j < n && t[(size_t) j] == 'w' && (j + 1 >= n || ! V (j + 1) || (t[(size_t) j + 1] == 'e' && (j + 2 >= n || t[(size_t) j + 2] == 'r' || t[(size_t) j + 2] == 'd' || t[(size_t) j + 2] == 's'))) && (run == "a" || run == "e" || run == "o" || run == "ie"))
                {
                    push (run == "a" ? "O" : run == "o" ? "OW" : "UU");
                    i = j + 1; continue;
                }
                std::string code;
                if (run == "a")
                {
                    const std::string r = rest (j);
                    if (r == "ll" || r.rfind ("lling", 0) == 0 || r.rfind ("lled", 0) == 0 || r.rfind ("lls", 0) == 0) { push ("O"); push ("L"); i = j + 2; continue; }
                    if (r == "lk") { push ("O"); push ("K"); break; }
                    if (j + 1 < n && ! V (j) && V (j + 1) && ((t[(size_t) j + 1] == 'i' && t.compare ((size_t) j + 1, 3, "ing") == 0) || (j + 2 == n && t[(size_t) j + 1] == 'y')))
                    { push ("EI"); i = j; continue; }
                    if (r == "nge") { push ("EI"); push ("NJ"); break; }
                    if (r == "ste") { push ("EI"); push ("ST"); break; }
                    code = (j >= n) ? "AH" : (longV (j) ? "EI" : "A");
                }
                else if (run == "e") code = (j >= n) ? "II" : (longV (j) ? "II" : "E");
                else if (run == "i")
                {
                    const std::string r = rest (j);
                    if (r == "nd" || r == "ld" || r == "gn") { push ("AI"); for (char c : r) { if (c == 'n') push ("N"); else if (c == 'd') push ("D"); else if (c == 'l') push ("L"); } break; }
                    if (t.rfind ("iving", 0) != 0 && j + 3 < n && ! V (j) && t.compare ((size_t) j + 1, 3, "ing") == 0) { push ("AI"); i = j; continue; }
                    code = (j >= n) ? "AI" : (longV (j) ? "AI" : "I");
                }
                else if (run == "o")
                {
                    const std::string r = rest (j);
                    if (r == "ld") { push ("OU"); push ("L"); push ("D"); break; }
                    if (r == "lt") { push ("OU"); push ("L"); push ("T"); break; }
                    if (r == "ll") { push ("OU"); push ("L"); break; }
                    code = (j >= n) ? "OU" : (longV (j) ? "OU" : "O");
                }
                else if (run == "u") code = (j >= n) ? "UU" : (longV (j) ? "UU" : "U");
                else if (run == "y") code = (j >= n) ? "AI" : (longV (j) ? "AI" : "I");
                else if (run == "ai" || run == "ay" || run == "ey" || run == "ei") code = "EI";
                else if (run == "ee" || run == "ea") code = "II";
                else if (run == "ie") code = (j >= n) ? "AI" : "II";
                else if (run == "oo" || run == "ew" || run == "ue" || run == "ui") code = "UU";
                else if (run == "ou" || run == "ow") code = "OW";
                else if (run == "oa" || run == "oe" || run == "eau") code = "OU";
                else if (run == "oi" || run == "oy") code = "OY";
                else if (run == "au" || run == "aw") code = "O";
                else if (run == "uy" || run == "ye" || run == "eye") code = "AI";
                else code = std::string (1, (char) std::toupper ((unsigned char) run[0]));
                push (code);
                i = j;
                continue;
            }
            // unstressed vowel groups
            const char nextc = j < n ? t[(size_t) j] : 0;
            const char prevc = i > 0 ? t[(size_t) i - 1] : 0;
            if (nextc == 'r') { i = j; continue; }                                         // "er", "or", "ar" fold into the r
            if (j >= n && (run == "y" || run == "ey" || run == "ie" || run == "ee")) { push ("II"); i = j; continue; }
            if ((j >= n && (run == "ow" || run == "o")) || (run == "o" && nextc == 'w')) { push ("OU"); i = j; continue; }
            if (run == "e" && j >= n && ! V (i - 1)) { i = j; continue; }                  // final silent e
            if (run == "e" && j == n - 1 && (nextc == 'd' || nextc == 's') && std::string ("tdsxzcg").find (prevc) == std::string::npos) { i = j; continue; }
            if (run == "i") push ("I"); else push ("@");
            i = j;
            continue;
        }
        // consonants
        if (at (i, "tion") || at (i, "sion") || at (i, "cian") || at (i, "tian")) { push ("SH"); push ("N"); break; }
        if (at (i, "ture")) { push ("CH"); push ("R"); break; }
        if (at (i, "sure")) { push ("ZH"); push ("R"); break; }
        if (at (i, "dge")) { push ("J"); i += 3; continue; }
        if (at (i, "ge") && i + 2 == n) { push ("J"); break; }
        if (at (i, "ch")) { push ("CH"); i += 2; continue; }
        if (at (i, "sh")) { push ("SH"); i += 2; continue; }
        if (at (i, "th")) { push ("TH"); i += 2; continue; }
        if (at (i, "ph")) { push ("F"); i += 2; continue; }
        if (at (i, "gh")) { i += 2; continue; }
        if (at (i, "ck")) { push ("K"); i += 2; continue; }
        if (at (i, "qu")) { push ("K"); push ("W"); i += 2; continue; }
        if (at (i, "ng")) { push ("NG"); i += 2; continue; }
        if (at (i, "nk")) { push ("NG"); push ("K"); i += 2; continue; }
        if (at (i, "mb") && i + 2 == n) { push ("M"); break; }
        if (at (i, "mn") && i + 2 == n) { push ("M"); break; }
        if (at (i, "se") && i + 2 == n && i > 0 && (t[(size_t) i - 1] == 'i' || t[(size_t) i - 1] == 'o')) { push ("Z"); break; }
        const char c = t[(size_t) i];
        switch (c)
        {
            case 'c': { const char nx = i + 1 < n ? t[(size_t) i + 1] : 0; push (nx == 'e' || nx == 'i' || nx == 'y' ? "S" : "K"); break; }
            case 's': push (i == n - 1 && i >= 2 && V (i - 1) && V (i - 2) ? "Z" : "S"); break;
            case 'x': push ("K"); push ("S"); break;
            case 'h': case 'w': break;
            case 'q': push ("K"); break;
            case 'y': push ("Y"); break;
            default: push (std::string (1, (char) std::toupper ((unsigned char) c)));
        }
        ++i;
    }
    return out;
}

inline std::string joinTokens (const std::vector<std::string>& v) { std::string s; for (size_t i = 0; i < v.size(); ++i) s += (i ? "-" : "") + v[i]; return s; }

inline std::string rhymeKeyOf (const std::string& w, const std::string& stress)
{
    if (w.empty()) return "";
    auto& kt = keyTable();
    auto it = kt.find (w);
    if (it != kt.end()) return it->second;
    if (w.size() > 2 && w.back() == 's' && w[w.size() - 2] != 's')
    {
        auto it2 = kt.find (w.substr (0, w.size() - 1));
        if (it2 != kt.end()) return it2->second + "-S";
    }
    if (w.size() >= 4 && w.compare (w.size() - 3, 3, "ies") == 0 && ! stressTable().count (w))      // skies, tries, memories
    {
        const std::string stem = w.substr (0, w.size() - 3) + "y";
        const int sn = (int) vowelGroups (stem).size();
        return rhymeKeyOf (stem, stressFor (stem, sn)) + "-Z";
    }
    const std::vector<Group> g = vowelGroups (w);
    if (g.empty()) return w;
    int idx = (int) stress.find ('1');
    if (idx < 0) idx = (int) stress.find ('2');
    if (idx < 0) idx = 0;
    idx = std::min (idx, (int) g.size() - 1);
    return joinTokens (soundTokens (w.substr ((size_t) g[(size_t) idx].s)));
}

inline std::string firstToken (const std::string& key) { const auto p = key.find ('-'); return p == std::string::npos ? key : key.substr (0, p); }
inline std::string codaOf (const std::string& key) { const auto p = key.find ('-'); return p == std::string::npos ? "" : key.substr (p + 1); }

inline std::string consonantClass (const std::string& tok)
{
    if (tok == "P" || tok == "B" || tok == "T" || tok == "D" || tok == "K" || tok == "G") return "P";
    if (tok == "M" || tok == "N" || tok == "NG") return "N";
    if (tok == "F" || tok == "V" || tok == "S" || tok == "Z" || tok == "TH" || tok == "SH" || tok == "ZH" || tok == "CH" || tok == "J") return "F";
    if (tok == "L" || tok == "R") return "L";
    return tok;
}
inline std::string codaClasses (const std::string& coda)
{
    std::string r, tok;
    for (size_t i = 0; i <= coda.size(); ++i)
    {
        if (i == coda.size() || coda[i] == '-') { if (! tok.empty()) r += consonantClass (tok) + "-"; tok.clear(); }
        else tok += coda[i];
    }
    return r;
}

// kind: 0 perfect, 1 near (same vowel, same kind of ending), 2 loose (same vowel or same ending), -1 none
inline int rhymeKind (const std::string& a, const std::string& b)
{
    if (a.empty() || b.empty()) return -1;
    if (a == b) return 0;
    const bool sameV = firstToken (a) == firstToken (b);
    const std::string ca = codaOf (a), cb = codaOf (b);
    if (sameV && codaClasses (ca) == codaClasses (cb)) return 1;
    if (sameV) return 2;
    if (! ca.empty() && ca == cb) return 2;
    return -1;
}

// ---- analyse one token --------------------------------------------------------------------------------
inline WordInfo analyseWord (const std::string& token)
{
    WordInfo w; w.text = token;
    std::vector<std::string> parts;
    { std::string cur; for (char c : token) { if (c == '-') { if (! cur.empty()) parts.push_back (cur); cur.clear(); } else cur += c; } if (! cur.empty()) parts.push_back (cur); }
    const std::string joined = lettersOf (token);
    if (joined.empty()) { w.syl = 1; w.stress = "1"; return w; }          // digits and the like: one stressed beat

    if (parts.size() >= 2)
    {
        w.hyphenated = true;
        w.syl = (int) parts.size();
        bool anyUp = false, anyLow = false;
        for (auto& p : parts)
        {
            bool up = true, hasLetter = false;
            for (char c : p) if (isAlphaCh (c)) { hasLetter = true; if (! isUpperCh (c)) up = false; }
            if (hasLetter) { if (up) anyUp = true; else anyLow = true; }
        }
        std::string s ((size_t) w.syl, '0');
        if (anyUp && anyLow)
        {
            for (size_t k = 0; k < parts.size(); ++k)
            {
                bool up = true, hasLetter = false;
                for (char c : parts[k]) if (isAlphaCh (c)) { hasLetter = true; if (! isUpperCh (c)) up = false; }
                if (hasLetter && up) s[k] = '1';
            }
        }
        else
        {
            const int natural = (int) stressFor (joined, (int) vowelGroups (joined).size()).size();
            const std::string st = stressFor (joined, w.syl);
            if (natural == w.syl || stressTable().count (joined)) s = st; else s[0] = '1';
        }
        w.stress = s;
        w.key = rhymeKeyOf (joined, s.size() == vowelGroups (joined).size() ? s : std::string (vowelGroups (joined).size(), '0').replace (0, 1, "1"));
        return w;
    }

    auto it = stressTable().find (joined);
    int n = (int) vowelGroups (joined).size();
    if (it != stressTable().end()) n = (int) it->second.size();
    if (n < 1) n = 1;
    w.syl = n;
    w.stress = stressFor (joined, n);
    if ((int) w.stress.size() != n) w.stress = std::string ((size_t) n, '0'), w.stress[0] = '1';
    w.key = rhymeKeyOf (joined, w.stress);
    return w;
}

// ======================================================================================================
// Lyrics: lines, words, syllables
// ======================================================================================================
struct Line
{
    std::string text;
    int sourceLine = 0;                     // line number in the pasted text (0 based)
    std::vector<WordInfo> words;
    int syllables() const { int n = 0; for (auto& w : words) n += w.syl; return n; }
};

inline std::string trimPunct (const std::string& s)
{
    size_t a = 0, b = s.size();
    auto keep = [] (char c) { return isAlphaCh (c) || std::isdigit ((unsigned char) c) || (unsigned char) c >= 0x80; };
    while (a < b && ! keep (s[a]) && s[a] != '\'') ++a;
    while (b > a && ! keep (s[b - 1]) && s[b - 1] != '\'') --b;
    return s.substr (a, b - a);
}

// Splits text into sung lines. Blank lines and [Section] / (note) only lines are skipped.
inline std::vector<Line> parseLyrics (const std::string& text)
{
    std::vector<Line> lines;
    int ln = 0;
    size_t pos = 0;
    while (pos <= text.size())
    {
        size_t e = text.find ('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string raw = text.substr (pos, e - pos);
        if (! raw.empty() && raw.back() == '\r') raw.pop_back();
        size_t a = raw.find_first_not_of (" \t");
        const bool header = a != std::string::npos && (raw[a] == '[' || raw[a] == '#');
        if (a != std::string::npos && ! header)
        {
            Line l; l.text = raw; l.sourceLine = ln;
            std::string tok;
            auto flush = [&] {
                if (tok.empty()) return;
                std::string t = trimPunct (tok);
                bool hasAlnum = false; for (char c : t) if (isAlphaCh (c) || std::isdigit ((unsigned char) c)) hasAlnum = true;
                if (hasAlnum) l.words.push_back (analyseWord (t));
                tok.clear();
            };
            for (char c : raw) { if (c == ' ' || c == '\t') flush(); else tok += c; }
            flush();
            if (! l.words.empty()) lines.push_back (std::move (l));
        }
        ++ln;
        if (e >= text.size()) break;
        pos = e + 1;
    }
    return lines;
}

// ======================================================================================================
// Melody
// ======================================================================================================
struct Note { int pitch = 60; double start = 0, len = 1; int vel = 100; };

inline std::string serializeMelody (const std::vector<Note>& v)
{
    std::string s;
    char buf[96];
    for (auto& n : v) { std::snprintf (buf, sizeof buf, "%d:%.4f:%.4f:%d ", n.pitch, n.start, n.len, n.vel); s += buf; }
    return s;
}
inline std::vector<Note> parseMelody (const std::string& s)
{
    std::vector<Note> v;
    size_t pos = 0;
    while (pos < s.size())
    {
        size_t e = s.find (' ', pos); if (e == std::string::npos) e = s.size();
        const std::string tok = s.substr (pos, e - pos);
        int p = 0, vel = 100; double st = 0, len = 0;
        if (std::sscanf (tok.c_str(), "%d:%lf:%lf:%d", &p, &st, &len, &vel) >= 3 && p >= 0 && p < 128 && len > 0 && st >= 0) v.push_back ({ p, st, len, vel });
        pos = e + 1;
    }
    std::sort (v.begin(), v.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    if (v.size() > 1024) v.resize (1024);
    return v;
}

// Quantise to `grid` beats (0 = off), keep the top note of chords (the tune), cut overlaps short.
inline std::vector<Note> cleanMelody (std::vector<Note> in, double grid)
{
    std::sort (in.begin(), in.end(), [] (const Note& a, const Note& b) { return a.start < b.start || (a.start == b.start && a.pitch > b.pitch); });
    std::vector<Note> out;
    for (auto n : in)
    {
        if (grid > 0)
        {
            n.start = std::floor (n.start / grid + 0.5) * grid;
            n.len = std::max (grid, std::floor (n.len / grid + 0.5) * grid);
        }
        if (! out.empty() && std::abs (n.start - out.back().start) < 0.06)
        {
            if (n.pitch > out.back().pitch) { out.back().pitch = n.pitch; out.back().len = std::max (out.back().len, n.len); }
            continue;
        }
        if (! out.empty() && out.back().start + out.back().len > n.start) out.back().len = std::max (0.05, n.start - out.back().start);
        out.push_back (n);
    }
    return out;
}

struct Phrase { int first = 0, count = 0; double start = 0, end = 0; };

// A new phrase starts after a rest of at least `gapBeats`.
inline std::vector<Phrase> splitPhrases (const std::vector<Note>& notes, double gapBeats)
{
    std::vector<Phrase> p;
    for (int i = 0; i < (int) notes.size(); ++i)
    {
        const auto& n = notes[(size_t) i];
        if (p.empty() || n.start - p.back().end >= gapBeats - 1e-6) { Phrase f; f.first = i; f.count = 1; f.start = n.start; f.end = n.start + n.len; p.push_back (f); }
        else { p.back().count++; p.back().end = std::max (p.back().end, n.start + n.len); }
    }
    return p;
}

// How naturally a note carries a stressed syllable, 0..1: metric position, length and being a melodic peak.
inline double metricWeight (double start, int beatsPerBar)
{
    const double bpb = std::max (1, beatsPerBar);
    double pos = std::fmod (start, bpb); if (pos < 0) pos += bpb;
    const double beat = std::floor (pos + 0.02), frac = pos - beat;
    if (frac < 0.03 || frac > 0.97)
    {
        const int b = (int) std::floor (pos + 0.5) % (int) bpb;
        if (b == 0) return 1.0;
        if (beatsPerBar % 2 == 0 && b == beatsPerBar / 2) return 0.7;
        if (beatsPerBar == 6 && b == 3) return 0.7;
        return 0.5;
    }
    if (std::abs (frac - 0.5) < 0.03) return 0.3;
    if (std::abs (frac - 0.25) < 0.03 || std::abs (frac - 0.75) < 0.03) return 0.15;
    return 0.1;
}

inline std::vector<double> noteStrengths (const std::vector<Note>& notes, const Phrase& ph, int beatsPerBar)
{
    std::vector<double> s;
    for (int k = 0; k < ph.count; ++k)
    {
        const Note& n = notes[(size_t) (ph.first + k)];
        const double metric = metricWeight (n.start, beatsPerBar);
        const double dur = std::min (1.0, n.len / 1.5);
        double peak = 0;
        const bool hasPrev = k > 0, hasNext = k + 1 < ph.count;
        const int pp = hasPrev ? notes[(size_t) (ph.first + k - 1)].pitch : -1, np = hasNext ? notes[(size_t) (ph.first + k + 1)].pitch : -1;
        if (hasPrev && hasNext) peak = (n.pitch > pp && n.pitch > np) ? 1.0 : (n.pitch > pp || n.pitch > np) ? 0.5 : 0.0;
        else if (hasPrev) peak = n.pitch > pp ? 0.5 : 0.0;
        else if (hasNext) peak = n.pitch > np ? 0.5 : 0.0;
        s.push_back (0.55 * metric + 0.30 * dur + 0.15 * peak);
    }
    return s;
}

// ======================================================================================================
// Fit report
// ======================================================================================================
enum Status { Ok = 0, Warn = 1, Bad = 2, NoNote = 3 };

struct SylReport
{
    std::string text;           // the syllable text as shown (best effort split of the word)
    int word = 0;               // index of the word in the line
    char stress = '1';
    int note = -1;              // index into the melody (global), -1 = no note for it
    double strength = 0;
    double penalty = 0;
    int status = Ok;
};

struct LineReport
{
    std::string text;
    int sourceLine = 0;
    int phrase = -1;            // melody phrase this line was matched to, -1 = none
    int notes = 0, syllables = 0;
    double score = 0;           // 0..100
    std::string endWord, endKey;
    std::string rhymeLabel;     // "A", "B~" ...
    std::vector<SylReport> syl;
    std::vector<std::string> issues;
};

// Splits a word into syllable-sized pieces for display (not linguistically exact; follows the vowel groups).
inline std::vector<std::string> splitForDisplay (const WordInfo& w)
{
    std::vector<std::string> out;
    if (w.syl <= 1) { out.push_back (w.text); return out; }
    if (w.hyphenated)
    {
        std::string cur;
        for (char c : w.text) { if (c == '-') { if (! cur.empty()) out.push_back (cur); cur.clear(); } else cur += c; }
        if (! cur.empty()) out.push_back (cur);
        if ((int) out.size() == w.syl) return out;
        out.clear();
    }
    const std::string lw = lowerStr (w.text);
    // keep apostrophes and punctuation out of the vowel analysis by working on the letters-only form
    std::string letters; std::vector<int> map;
    for (size_t i = 0; i < lw.size(); ++i) if (isAlphaCh (lw[i])) { letters += lw[i]; map.push_back ((int) i); }
    const auto g = vowelGroups (letters);
    auto evenSplit = [&] {
        out.clear();
        const int L = (int) w.text.size();
        for (int k = 0; k < w.syl; ++k)
        {
            const int a = L * k / w.syl, b = L * (k + 1) / w.syl;
            out.push_back (b > a ? w.text.substr ((size_t) a, (size_t) (b - a)) : std::string ("+"));
        }
    };
    if ((int) g.size() != w.syl || g.size() < 2) { evenSplit(); return out; }
    // cut before the consonant that starts each following syllable: after one consonant, or between two
    int begin = 0;
    for (size_t k = 0; k + 1 < g.size(); ++k)
    {
        int cons = g[k + 1].s - g[k].e;
        int cut = cons <= 1 ? g[k].e : g[k].e + (cons >= 2 ? 1 : 0);
        if (cons == 0) cut = g[k].e;
        if (cons >= 3) cut = g[k].e + 1;
        const int a = begin == 0 ? 0 : map[(size_t) begin], b = cut < (int) map.size() ? map[(size_t) cut] : (int) w.text.size();
        out.push_back (w.text.substr ((size_t) a, (size_t) (b - a)));
        begin = cut;
    }
    out.push_back (w.text.substr (begin < (int) map.size() ? (size_t) map[(size_t) begin] : w.text.size()));
    if ((int) out.size() != w.syl) evenSplit();
    return out;
}

inline double sylPenalty (char stress, double strength)
{
    if (stress == '1') return std::min (1.0, std::max (0.0, (0.62 - strength) / 0.3));
    if (stress == '0') return std::min (1.0, std::max (0.0, (strength - 0.6) / 0.4)) * 0.6;
    return 0.0;
}
inline int statusFor (double p) { return p < 0.2 ? Ok : p < 0.5 ? Warn : Bad; }

// Fits the syllables of one lyric line to the notes of a phrase. Syllables are placed in order on notes; when there
// are more notes than syllables the best notes are chosen (the rest are melisma), when there are more syllables
// the extras have no note.
inline LineReport fitLine (const Line& line, const std::vector<Note>& notes, const Phrase* ph, int beatsPerBar)
{
    LineReport r;
    r.text = line.text; r.sourceLine = line.sourceLine;
    // syllable list
    struct S { std::string text; int word; char stress; };
    std::vector<S> syls;
    for (size_t wi = 0; wi < line.words.size(); ++wi)
    {
        const auto& w = line.words[wi];
        const auto parts = splitForDisplay (w);
        for (int k = 0; k < w.syl; ++k)
            syls.push_back ({ k < (int) parts.size() ? parts[(size_t) k] : "+", (int) wi, k < (int) w.stress.size() ? w.stress[(size_t) k] : '0' });
    }
    r.syllables = (int) syls.size();
    if (! line.words.empty()) { r.endWord = lowerStr (trimPunct (line.words.back().text)); r.endKey = line.words.back().key; }
    const int S = (int) syls.size();
    r.syl.resize ((size_t) S);
    for (int i = 0; i < S; ++i) { r.syl[(size_t) i].text = syls[(size_t) i].text; r.syl[(size_t) i].word = syls[(size_t) i].word; r.syl[(size_t) i].stress = syls[(size_t) i].stress; r.syl[(size_t) i].status = NoNote; }

    if (ph == nullptr || ph->count == 0)
    {
        r.issues.push_back ("No melody phrase for this line.");
        r.score = 0;
        return r;
    }
    const int N = ph->count;
    r.notes = N;
    const auto str = noteStrengths (notes, *ph, beatsPerBar);

    // monotone alignment: syllable i -> note j, skipping notes costs a little (held notes), unsung syllables cost a lot
    const int M = std::min (S, N);
    if (S <= N)
    {
        const double INF = 1e9, skip = 0.12;
        std::vector<std::vector<double>> dp ((size_t) S + 1, std::vector<double> ((size_t) N + 1, INF));
        std::vector<std::vector<int>> from ((size_t) S + 1, std::vector<int> ((size_t) N + 1, -1));
        dp[0][0] = 0;
        for (int i = 0; i <= S; ++i)
            for (int j = 0; j <= N; ++j)
            {
                if (dp[(size_t) i][(size_t) j] >= INF) continue;
                if (j < N && dp[(size_t) i][(size_t) j] + skip < dp[(size_t) i][(size_t) j + 1]) { dp[(size_t) i][(size_t) j + 1] = dp[(size_t) i][(size_t) j] + skip; from[(size_t) i][(size_t) j + 1] = 0; }
                if (i < S && j < N)
                {
                    const double c = dp[(size_t) i][(size_t) j] + sylPenalty (syls[(size_t) i].stress, str[(size_t) j]);
                    if (c < dp[(size_t) i + 1][(size_t) j + 1]) { dp[(size_t) i + 1][(size_t) j + 1] = c; from[(size_t) i + 1][(size_t) j + 1] = 1; }
                }
            }
        int i = S, j = N;
        std::vector<int> noteOf ((size_t) S, -1);
        while (i > 0 || j > 0)
        {
            const int f = from[(size_t) i][(size_t) j];
            if (f == 1) { noteOf[(size_t) i - 1] = j - 1; --i; --j; }
            else if (f == 0) --j;
            else break;
        }
        for (int k = 0; k < S; ++k) if (noteOf[(size_t) k] >= 0) { r.syl[(size_t) k].note = ph->first + noteOf[(size_t) k]; r.syl[(size_t) k].strength = str[(size_t) noteOf[(size_t) k]]; }
    }
    else
        for (int k = 0; k < M; ++k) { r.syl[(size_t) k].note = ph->first + k; r.syl[(size_t) k].strength = str[(size_t) k]; }

    double total = 0; int placed = 0;
    for (auto& s : r.syl)
    {
        if (s.note < 0) { s.status = NoNote; continue; }
        s.penalty = sylPenalty (s.stress, s.strength);
        s.status = statusFor (s.penalty);
        total += s.penalty; ++placed;
    }
    double score = placed ? 100.0 * (1.0 - total / placed) : 0.0;
    if (S > N) { score -= 14.0 * (S - N); r.issues.push_back (std::to_string (S - N) + (S - N == 1 ? " syllable has" : " syllables have") + " no note: trim words or add notes."); }
    else if (N > S) { score -= 4.0 * (N - S); r.issues.push_back (std::to_string (N - S) + (N - S == 1 ? " note is" : " notes are") + " held under a syllable (melisma). Add a syllable if that is not what you want."); }
    int bad = 0, warn = 0;
    for (auto& s : r.syl) { if (s.status == Bad) ++bad; else if (s.status == Warn) ++warn; }
    for (auto& s : r.syl)
        if (s.status == Bad || s.status == Warn)
        {
            const auto& w = line.words[(size_t) s.word];
            if (s.stress == '1') r.issues.push_back ("Stressed \"" + s.text + "\" (" + w.text + ") sits on a weak note.");
            else r.issues.push_back ("Unstressed \"" + s.text + "\" (" + w.text + ") lands on a strong beat.");
            if (r.issues.size() > 6) break;
        }
    r.score = std::max (0.0, std::min (100.0, score));
    r.phrase = -2;      // filled by caller
    return r;
}

// Lines map to phrases in order. The rhyme scheme labels line endings.
inline std::vector<LineReport> fitAll (const std::vector<Line>& lines, const std::vector<Note>& notes, double gapBeats, int beatsPerBar)
{
    const auto phrases = splitPhrases (notes, gapBeats);
    std::vector<LineReport> out;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        const Phrase* p = i < phrases.size() ? &phrases[i] : nullptr;
        auto r = fitLine (lines[i], notes, p, beatsPerBar);
        r.phrase = p ? (int) i : -1;
        out.push_back (std::move (r));
    }
    // rhyme scheme
    struct Rep { std::string key; std::string label; };
    std::vector<Rep> reps;
    int next = 0;
    auto labelFor = [] (int k) { std::string s; s += (char) ('A' + k % 26); if (k >= 26) s += std::to_string (k / 26); return s; };
    for (auto& r : out)
    {
        if (r.endKey.empty()) continue;
        std::string label; bool near = false; bool found = false;
        for (auto& rep : reps)
        {
            const int k = rhymeKind (rep.key, r.endKey);
            if (k == 0) { label = rep.label; found = true; break; }
            if (k == 1 && ! found) { label = rep.label; near = true; found = true; }
        }
        if (! found) { label = labelFor (next++); reps.push_back ({ r.endKey, label }); }
        r.rhymeLabel = label + (near ? "~" : "");
    }
    return out;
}

inline double overallScore (const std::vector<LineReport>& r)
{
    if (r.empty()) return 0;
    double s = 0; for (auto& l : r) s += l.score;
    return s / (double) r.size();
}

// Replaces the last word of one lyric line, keeping its leading and trailing punctuation.
inline std::string replaceLastWord (const std::string& lineText, const std::string& word)
{
    size_t end = lineText.find_last_not_of (" \t\r");
    if (end == std::string::npos) return lineText;
    size_t begin = lineText.find_last_of (" \t", end);
    begin = begin == std::string::npos ? 0 : begin + 1;
    std::string tok = lineText.substr (begin, end - begin + 1);
    auto keep = [] (char c) { return isAlphaCh (c) || std::isdigit ((unsigned char) c) || (unsigned char) c >= 0x80; };
    size_t a = 0, b = tok.size();
    while (a < b && ! keep (tok[a])) ++a;
    while (b > a && ! keep (tok[b - 1])) --b;
    if (a == b) return lineText;          // the last token has no letters; leave the line alone
    std::string w = word;
    if (a < tok.size() && isUpperCh (tok[a]) && ! w.empty()) w[0] = (char) std::toupper ((unsigned char) w[0]);
    return lineText.substr (0, begin) + tok.substr (0, a) + w + tok.substr (b) + lineText.substr (end + 1);
}

// ======================================================================================================
// Rhyme finder
// ======================================================================================================
struct Entry { std::string word, key, stress; int syl = 1; };

inline const char* lexiconText();   // Lexicon.h

inline const std::vector<Entry>& lexicon()
{
    static const std::vector<Entry> v = [] {
        std::vector<Entry> e;
        std::set<std::string> seen;
        std::string w;
        for (const char* p = lexiconText();; ++p)
        {
            if (*p == ' ' || *p == '\n' || *p == 0)
            {
                if (! w.empty() && seen.insert (w).second)
                {
                    const WordInfo wi = analyseWord (w);
                    e.push_back ({ w, wi.key, wi.stress, wi.syl });
                }
                w.clear();
                if (*p == 0) break;
            }
            else w += *p;
        }
        return e;
    }();
    return v;
}

struct RhymeHit { std::string word; int kind = 0; int syl = 1; std::string stress; int lineFit = -1; };

// mode: 0 perfect only, 1 perfect and near, 2 everything (perfect, near, loose).
inline std::vector<RhymeHit> findRhymes (const std::string& word, int mode, int maxHits = 120)
{
    std::vector<RhymeHit> hits;
    const std::string target = lowerStr (trimPunct (word));
    if (target.empty()) return hits;
    const WordInfo wi = analyseWord (target);
    for (const auto& e : lexicon())
    {
        if (e.word == target) continue;
        const int k = rhymeKind (wi.key, e.key);
        if (k < 0 || k > mode) continue;
        hits.push_back ({ e.word, k, e.syl, e.stress, -1 });
    }
    std::stable_sort (hits.begin(), hits.end(), [] (const RhymeHit& a, const RhymeHit& b) { return a.kind < b.kind; });
    if ((int) hits.size() > maxHits) hits.resize ((size_t) maxHits);
    return hits;
}

// Replaces the last word of a line and re-scores it, to rank rhymes by how well they sing on that phrase.
inline void rankByFit (std::vector<RhymeHit>& hits, const Line& line, const std::vector<Note>& notes, const Phrase* ph, int beatsPerBar)
{
    if (line.words.empty() || ph == nullptr) return;
    for (auto& h : hits)
    {
        Line l = line;
        l.words.back() = analyseWord (h.word);
        const auto r = fitLine (l, notes, ph, beatsPerBar);
        h.lineFit = (int) std::lround (r.score);
    }
    std::stable_sort (hits.begin(), hits.end(), [] (const RhymeHit& a, const RhymeHit& b) { return a.kind != b.kind ? a.kind < b.kind : a.lineFit > b.lineFit; });
}
}

#include "Lexicon.h"
