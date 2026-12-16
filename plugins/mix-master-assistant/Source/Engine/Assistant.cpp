#include "Assistant.h"
#include <cctype>
#include <cstdio>

namespace mma
{
namespace
{
using Anchors = std::vector<std::pair<float, float>>;

double interp(const Anchors& a, double f)
{
    if (f <= a.front().first) return a.front().second;
    if (f >= a.back().first) return a.back().second;
    for (size_t i = 1; i < a.size(); ++i)
        if (f <= a[i].first)
        {
            const double t = std::log(f / a[i - 1].first) / std::log((double) a[i].first / a[i - 1].first);
            return a[i - 1].second + t * (a[i].second - a[i - 1].second);
        }
    return a.back().second;
}

// balance of a typical finished master, energy per constant-Q band, relative to 1 kHz
const Anchors& masterCurve()
{
    static const Anchors a { { 20, -26 }, { 35, -8 }, { 60, -1 }, { 100, 1 }, { 200, 1 }, { 400, 0 }, { 800, 0 }, { 1000, 0 }, { 2000, -2 },
                             { 4000, -4.5f }, { 8000, -8.5f }, { 12000, -12.5f }, { 16000, -18 }, { 20000, -28 } };
    return a;
}

struct GenreDef { const char* name; Anchors delta; float lufs; float width[4]; float plr; int style; };
const std::vector<GenreDef>& genreDefs()
{
    static const std::vector<GenreDef> g = {
        { "Neutral",    { { 20, 0 }, { 20000, 0 } }, -14, { 0.05f, 0.25f, 0.40f, 0.50f }, 11, 0 },
        { "Pop",        { { 20, 0 }, { 80, 0.5f }, { 300, 0 }, { 3000, 1 }, { 6000, 0.5f }, { 12000, 2 }, { 20000, 2 } }, -9, { 0.03f, 0.25f, 0.40f, 0.55f }, 8, 3 },
        { "Rock",       { { 20, 0 }, { 100, 1.5f }, { 400, -1 }, { 800, -0.5f }, { 3000, 1.5f }, { 8000, 1 }, { 20000, 0 } }, -10, { 0.03f, 0.30f, 0.40f, 0.45f }, 9, 3 },
        { "Hip-Hop",    { { 20, 1 }, { 60, 3 }, { 120, 1.5f }, { 400, -1 }, { 3000, 0.5f }, { 10000, 1.5f }, { 20000, 0 } }, -8.5f, { 0.02f, 0.20f, 0.35f, 0.50f }, 8, 1 },
        { "Electronic", { { 20, 1 }, { 50, 2.5f }, { 200, 0 }, { 1000, -0.5f }, { 4000, 0.5f }, { 10000, 2.5f }, { 20000, 2 } }, -8, { 0.03f, 0.30f, 0.50f, 0.60f }, 7, 7 },
        { "Acoustic",   { { 20, 0 }, { 150, 1 }, { 500, 0.5f }, { 3000, -0.5f }, { 8000, -1.5f }, { 14000, -3 }, { 20000, -4 } }, -14, { 0.05f, 0.20f, 0.30f, 0.35f }, 13, 2 },
        { "Ambient",    { { 20, -2 }, { 100, 1 }, { 500, 0.5f }, { 3000, -1 }, { 8000, -2 }, { 16000, -3 }, { 20000, -4 } }, -16, { 0.10f, 0.40f, 0.55f, 0.65f }, 14, 0 },
        { "Lo-Fi",      { { 20, -3 }, { 40, -3 }, { 120, 1 }, { 500, 1 }, { 3000, 0 }, { 6000, -4 }, { 10000, -9 }, { 20000, -14 } }, -12, { 0.05f, 0.20f, 0.25f, 0.25f }, 11, 5 },
    };
    return g;
}

struct InstrumentDef { int type; Anchors curve; float hpHz; };
const std::vector<InstrumentDef>& instruments()
{
    static const std::vector<InstrumentDef> v = {
        { T_FullMix,        masterCurve(), 10 },
        { T_Vocal,          { {20,-60},{60,-40},{100,-24},{150,-12},{250,-4},{400,-1},{800,0},{1000,0},{2000,0.5f},{3500,1},{5000,-1.5f},{8000,-8},{12000,-14},{16000,-24},{20000,-36} }, 90 },
        { T_Bass,           { {20,-12},{35,-2},{60,2},{100,2},{160,0},{300,-5},{600,-12},{1200,-19},{2500,-27},{5000,-38},{20000,-60} }, 30 },
        { T_Kick,           { {20,-14},{40,-1},{60,2},{80,1},{120,-3},{200,-9},{400,-15},{1000,-19},{2500,-14},{4000,-14},{8000,-26},{20000,-50} }, 30 },
        { T_Drums,          { {20,-24},{40,-6},{70,0},{120,-1},{250,-3},{500,-6},{1000,-8},{2500,-8},{5000,-9},{10000,-14},{16000,-22},{20000,-34} }, 35 },
        { T_ElectricGuitar, { {20,-60},{60,-34},{100,-14},{200,-3},{400,0},{800,0},{1500,-0.5f},{3000,-2},{5000,-6},{8000,-14},{12000,-24},{20000,-45} }, 90 },
        { T_AcousticGuitar, { {20,-60},{70,-30},{120,-8},{250,0},{500,-1},{1000,-1.5f},{2500,-3},{5000,-6},{8000,-10},{12000,-16},{20000,-34} }, 80 },
        { T_Keys,           { {20,-40},{40,-18},{80,-4},{200,1},{500,0},{1000,-1.5f},{2500,-5},{5000,-9},{8000,-14},{14000,-22},{20000,-40} }, 50 },
        { T_Synth,          { {20,-60},{80,-30},{200,-8},{500,-2},{1000,0},{2000,0},{4000,-2},{8000,-7},{12000,-12},{20000,-30} }, 80 },
        { T_Pad,            { {20,-50},{60,-24},{150,-4},{300,0},{600,0},{1200,-2},{2500,-5},{5000,-9},{9000,-15},{14000,-24},{20000,-40} }, 100 },
    };
    return v;
}

std::string fmt(const char* f, double a = 0, double b = 0, double c = 0)
{
    char buf[256];
    std::snprintf(buf, sizeof buf, f, a, b, c);
    return buf;
}
float round1(float v) { return std::round(v * 10.0f) / 10.0f; }

float bandMean(const float* d, int from, int to)
{
    double s = 0; int n = 0;
    for (int b = from; b <= to; ++b) { s += d[b]; ++n; }
    return n ? (float) (s / n) : 0.0f;
}

// difference (target - heard) per third-octave band after matching the levels between 250 Hz and 4 kHz
void tonalDiff(const LearnStats& h, const TargetProfile& t, float* d, bool* valid)
{
    const float mh = bandMean(h.bandDb, 11, 23), mt = bandMean(t.tonalDb, 11, 23);
    float mx = -300; for (float v : h.bandDb) mx = std::max(mx, v);
    for (int b = 0; b < kThirdOctBands; ++b)
    {
        valid[b] = h.bandDb[b] > mx - 60.0f;
        d[b] = valid[b] ? (t.tonalDb[b] - mt) - (h.bandDb[b] - mh) : 0.0f;
    }
}

struct EqBandFit { int from, to; const char* where; };
const EqBandFit kFit[kEqBands] = {
    { 4, 8, "low end (around 90 Hz)" }, { 9, 12, "low mids (around 220 Hz)" }, { 13, 16, "mids (around 600 Hz)" },
    { 18, 21, "upper mids (around 1.8 kHz)" }, { 22, 25, "presence (around 4.5 kHz)" }, { 27, 29, "air (above 8 kHz)" } };
const float kEqFreq[kEqBands] = { 90, 220, 600, 1800, 4500, 10000 };
const float kEqQ[kEqBands] = { 0.7f, 0.9f, 0.9f, 0.9f, 0.9f, 0.7f };

void fitEq(const LearnStats& h, const TargetProfile& t, float amount, Suggestion& s, const char* targetName)
{
    float d[kThirdOctBands]; bool valid[kThirdOctBands];
    tonalDiff(h, t, d, valid);
    s.values.push_back({ P_EQ_ON, 1 });
    int moves = 0;
    for (int b = 0; b < kEqBands; ++b)
    {
        double sum = 0; int n = 0;
        for (int k = kFit[b].from; k <= kFit[b].to; ++k) if (valid[k]) { sum += d[k]; ++n; }
        const float diff = n ? (float) (sum / n) : 0.0f;
        const float g = round1(std::clamp(diff * 0.75f, -6.0f, 6.0f) * amount);
        s.values.push_back({ eqParam(b, EQ_FREQ), kEqFreq[b] });
        s.values.push_back({ eqParam(b, EQ_GAIN), g });
        s.values.push_back({ eqParam(b, EQ_Q), kEqQ[b] });
        if (std::abs(g) >= 1.0f)
        {
            ++moves;
            std::string w = kFit[b].where; w[0] = (char) std::toupper(w[0]);
            s.notes.push_back(w + fmt(diff < 0 ? " is %.1f dB heavier than " : " is %.1f dB lighter than ", std::abs(diff)) + targetName
                              + fmt(": EQ %+.1f dB.", g));
        }
    }
    if (moves == 0) s.notes.push_back(std::string("Tonal balance is already close to ") + targetName + ": EQ left flat.");
}

float tonalDeviation(const LearnStats& h, const TargetProfile& t)
{
    float d[kThirdOctBands]; bool valid[kThirdOctBands];
    tonalDiff(h, t, d, valid);
    double e = 0; int n = 0;
    for (int b = 6; b <= 28; ++b) if (valid[b]) { e += d[b] * d[b]; ++n; }
    return n ? (float) std::sqrt(e / n) : 0.0f;
}

TargetProfile fromAnchors(const std::string& name, const Anchors& a, const Anchors* delta)
{
    TargetProfile t;
    t.name = name;
    for (int b = 0; b < kThirdOctBands; ++b)
        t.tonalDb[b] = (float) (interp(a, thirdOctHz(b)) + (delta ? interp(*delta, thirdOctHz(b)) : 0.0));
    return t;
}
} // namespace

const char* trackTypeName(int t)
{
    static const char* n[kNumTrackTypes] = { "Full Mix", "Vocal", "Bass", "Kick", "Drums", "Electric Guitar", "Acoustic Guitar", "Keys", "Synth", "Pad" };
    return n[std::clamp(t, 0, kNumTrackTypes - 1)];
}

TargetProfile genreTarget(int genre, const LearnStats* ref)
{
    const auto& g = genreDefs();
    if (genre >= (int) g.size() && ref != nullptr && ref->valid)
    {
        TargetProfile t;
        t.name = "your reference";
        for (int b = 0; b < kThirdOctBands; ++b) t.tonalDb[b] = ref->bandDb[b];
        t.lufs = ref->lufs;
        for (int b = 0; b < 4; ++b) t.width[b] = ref->width[b];
        t.plr = ref->plr > 0 ? ref->plr : 10;
        t.limiterStyle = 0;
        return t;
    }
    const auto& d = g[(size_t) std::clamp(genre, 0, (int) g.size() - 1)];
    auto t = fromAnchors(std::string("a typical ") + d.name + " master", masterCurve(), &d.delta);
    if (genre == 0) t.name = "a neutral master balance";
    t.lufs = d.lufs;
    for (int b = 0; b < 4; ++b) t.width[b] = d.width[b];
    t.plr = d.plr;
    t.limiterStyle = d.style;
    return t;
}

TargetProfile instrumentTarget(int type)
{
    for (const auto& i : instruments())
        if (i.type == type) return fromAnchors(std::string("a typical ") + trackTypeName(type), i.curve, nullptr);
    return fromAnchors("a typical mix", masterCurve(), nullptr);
}

int detectTrackType(const LearnStats& s, float& confidence)
{
    auto shape = [](const float* v, float* out)
    {
        float mx = -300;
        for (int b = 3; b <= 29; ++b) mx = std::max(mx, v[b]);
        for (int b = 0; b < kThirdOctBands; ++b) out[b] = std::max(-40.0f, v[b] - mx);
    };
    float m[kThirdOctBands];
    shape(s.bandDb, m);
    double score[kNumTrackTypes];
    double best = -1e9; int bestT = T_FullMix;
    for (const auto& inst : instruments())
    {
        const auto t = fromAnchors("", inst.curve, nullptr);
        float p[kThirdOctBands];
        shape(t.tonalDb, p);
        double dist = 0; int n = 0;
        for (int b = 3; b <= 28; ++b) { dist += std::abs(m[b] - p[b]); ++n; }
        dist /= n;
        // rhythm and stereo hints
        const bool percussive = s.onsetsPerSec > 2.5f && s.plr > 12.0f;
        if (inst.type == T_Kick || inst.type == T_Drums) dist += percussive ? -2.0 : 2.5;
        if (inst.type == T_Pad) dist += s.onsetsPerSec < 1.0f ? -1.0 : 1.0;
        if (inst.type == T_FullMix) dist += (s.width[2] > 0.15f ? -1.0 : 1.5);
        score[inst.type] = -dist;
        if (-dist > best) { best = -dist; bestT = inst.type; }
    }
    double sum = 0;
    for (int t = 0; t < kNumTrackTypes; ++t) sum += std::exp((score[t] - best) / 1.5);
    confidence = (float) (1.0 / sum);
    return bestT;
}

Suggestion suggest(const LearnStats& h, const std::vector<float>& cur, const LearnStats* ref)
{
    Suggestion s;
    if (!h.valid)
    {
        s.headline = "Nothing to analyse yet: press Learn while the music plays.";
        return s;
    }
    const float amount = std::clamp(cur[P_AMOUNT] / 100.0f, 0.0f, 1.0f);
    const int mode = (int) std::lround(cur[P_MODE]);

    if (mode == MODE_Mix)
    {
        float conf = 0;
        const int type = detectTrackType(h, conf);
        s.trackType = type; s.confidence = conf;
        const auto t = instrumentTarget(type);
        s.headline = std::string("Detected ") + trackTypeName(type) + fmt(" (%.0f %% match): channel settings for this kind of track.", conf * 100.0);
        fitEq(h, t, amount, s, t.name.c_str());
        float hp = 10;
        for (const auto& i : instruments()) if (i.type == type) hp = i.hpHz;
        s.values.push_back({ P_EQ_HP, hp });
        s.values.push_back({ P_EQ_LP, 22000 });
        if (hp > 10.5f) s.notes.push_back(fmt("High-pass at %.0f Hz clears rumble below the useful range of this track.", hp));

        // resonances
        float resDepth = 0, resLo = 300, resHi = 12000;
        switch (type)
        {
            case T_Vocal: resDepth = 35; resLo = 800; resHi = 10000; break;
            case T_ElectricGuitar: case T_AcousticGuitar: resDepth = 30; resLo = 500; resHi = 8000; break;
            case T_Synth: case T_Pad: case T_Keys: resDepth = 25; resLo = 400; resHi = 12000; break;
            default: resDepth = h.peakiness > 1.2f ? 25.0f : 0.0f; break;
        }
        resDepth *= amount;
        s.values.push_back({ P_RES_ON, resDepth > 1 ? 1.0f : 0.0f });
        if (resDepth > 1)
        {
            s.values.push_back({ P_RES_DEPTH, round1(resDepth) });
            s.values.push_back({ P_RES_LO, resLo });
            s.values.push_back({ P_RES_HI, resHi });
            s.values.push_back({ P_RES_MODE, RES_Stereo });
            s.notes.push_back(fmt("Resonance suppressor at %.0f %% between %.0f Hz and %.1f kHz softens harsh, ringing frequencies.", resDepth, resLo, resHi / 1000.0));
        }
        s.values.push_back({ P_AEQ_ON, 0 });

        // dynamics: the multiband section acts as a channel compressor
        const float push = 6.0f * amount;
        float ratio[4] = { 2, 2, 2, 2 };
        float attack = 15, release = 150;
        if (type == T_Vocal) { ratio[1] = ratio[2] = 2.5f; ratio[3] = 4; }
        if (type == T_Bass) { ratio[0] = 3; ratio[1] = 2.5f; }
        if (type == T_Kick || type == T_Drums) { attack = 25; release = 120; }
        s.values.push_back({ P_MB_ON, amount > 0.15f ? 1.0f : 0.0f });
        s.values.push_back({ P_MB_ATTACK, attack });
        s.values.push_back({ P_MB_RELEASE, release });
        s.values.push_back({ P_MB_MIX, 100 });
        for (int b = 0; b < 4; ++b)
        {
            s.values.push_back({ mbParam(b, MB_THRESH), round1(std::clamp(h.bandRmsDb[b] + 4.0f - push - (type == T_Vocal && b == 3 ? 2.0f : 0.0f), -60.0f, 0.0f)) });
            s.values.push_back({ mbParam(b, MB_RATIO), ratio[b] });
            s.values.push_back({ mbParam(b, MB_GAIN), 0 });
        }
        if (type == T_Vocal) s.notes.push_back("Compression evens out the vocal; the top band works harder to calm sibilance.");
        else s.notes.push_back(fmt("Gentle %.0f:1 compression per band keeps the level steady.", ratio[0]));

        // stereo
        float w[4] = { 100, 100, 100, 100 };
        if (type == T_Bass || type == T_Kick) { w[0] = 0; w[1] = 50; }
        if (type == T_Pad) { w[2] = 100 + 30 * amount; w[3] = 100 + 30 * amount; }
        if (h.lowMonoCorrelation < 0.6f && w[0] > 50) w[0] = 50;
        bool img = false;
        for (int b = 0; b < 4; ++b) { s.values.push_back({ mbParam(b, MB_WIDTH), round1(w[b]) }); img |= std::abs(w[b] - 100) > 4; }
        s.values.push_back({ P_IMG_ON, img ? 1.0f : 0.0f });
        if (type == T_Bass || type == T_Kick) s.notes.push_back("Low band made mono so the low end stays solid on mono systems and in clubs.");
        else if (type == T_Pad) s.notes.push_back("Highs widened a little so the pad wraps around the centre and leaves room for leads.");

        if (type == T_Drums)
        {
            s.values.push_back({ P_LIM_ON, 1 }); s.values.push_back({ P_LIM_GAIN, round1(2.0f * amount) });
            s.values.push_back({ P_LIM_STYLE, 1 }); s.values.push_back({ P_LIM_CEILING, -1 });
            s.notes.push_back("Punchy limiter catches drum peaks.");
        }
        else
        {
            s.values.push_back({ P_LIM_ON, 0 });
            s.notes.push_back("Limiter off: a single track has no loudness target. Use Master mode on the master bus.");
        }
        return s;
    }

    // ---------------------------------------------------------------- master
    const int genre = (int) std::lround(cur[P_GENRE]);
    const bool useRef = genre == (int) genreNames().size() - 1;
    if (useRef && (ref == nullptr || !ref->valid))
    {
        s.headline = "Load a reference track first (Reference target), or pick a genre.";
        return s;
    }
    const auto t = genreTarget(genre, ref);
    const float targetLufs = useRef ? ref->lufs : cur[P_TARGET];
    s.headline = std::string("Master toward ") + t.name + fmt(" at %.1f LUFS.", targetLufs);

    fitEq(h, t, amount, s, t.name.c_str());
    float d[kThirdOctBands]; bool valid[kThirdOctBands];
    tonalDiff(h, t, d, valid);
    const float sub = bandMean(d, 0, 2);
    if (valid[1] && sub < -4.0f)
    {
        s.values.push_back({ P_EQ_HP, 28 });
        s.notes.push_back(fmt("There is %.1f dB more energy below 32 Hz than the target: high-pass at 28 Hz frees headroom for the limiter.", -sub));
    }
    else s.values.push_back({ P_EQ_HP, 10 });
    s.values.push_back({ P_EQ_LP, 22000 });

    const float dev = tonalDeviation(h, t);
    const bool aeq = dev > 2.5f && amount > 0.1f;
    s.values.push_back({ P_AEQ_ON, aeq ? 1.0f : 0.0f });
    if (aeq)
    {
        s.values.push_back({ P_AEQ_RECOVER, round1(25 * amount) });
        s.values.push_back({ P_AEQ_TAME, round1(30 * amount) });
        s.values.push_back({ P_AEQ_BIAS, 0 });
        s.notes.push_back(fmt("Balance wanders %.1f dB from the target across the spectrum: Auto EQ follows the music and keeps it even.", dev));
    }

    const bool res = h.peakiness > 0.8f && amount > 0.1f;
    s.values.push_back({ P_RES_ON, res ? 1.0f : 0.0f });
    if (res)
    {
        const float depth = round1(std::clamp(20.0f + (h.peakiness - 0.8f) * 25.0f, 20.0f, 60.0f) * amount);
        s.values.push_back({ P_RES_DEPTH, depth });
        s.values.push_back({ P_RES_LO, 200 });
        s.values.push_back({ P_RES_HI, 12000 });
        s.values.push_back({ P_RES_MODE, RES_Stereo });
        s.notes.push_back(fmt("Narrow resonant peaks average %.1f dB above their surroundings: resonance suppressor at %.0f %%.", h.peakiness, depth));
    }

    // multiband: tame peaks if the mix is more dynamic than the style usually is
    const float plrExcess = h.plr - t.plr;
    const float ratio = round1(std::clamp(1.3f + plrExcess * 0.15f, 1.2f, 3.0f));
    const bool mb = amount > 0.2f && h.plr > 0;
    s.values.push_back({ P_MB_ON, mb ? 1.0f : 0.0f });
    if (mb)
    {
        const bool fast = genre == 4 || genre == 3;
        s.values.push_back({ P_MB_ATTACK, fast ? 10.0f : 20.0f });
        s.values.push_back({ P_MB_RELEASE, fast ? 80.0f : 160.0f });
        s.values.push_back({ P_MB_MIX, 100 });
        for (int b = 0; b < 4; ++b)
        {
            s.values.push_back({ mbParam(b, MB_THRESH), round1(std::clamp(h.bandRmsDb[b] + 6.0f - 6.0f * amount, -60.0f, 0.0f)) });
            s.values.push_back({ mbParam(b, MB_RATIO), ratio });
            s.values.push_back({ mbParam(b, MB_GAIN), 0 });
        }
        if (plrExcess > 2) s.notes.push_back(fmt("Peaks sit %.1f dB above the loudness (%.1f dB more than usual for this style): %.1f:1 multiband compression.", h.plr, plrExcess, ratio));
        else s.notes.push_back(fmt("Dynamics already suit the style: light %.1f:1 multiband glue.", ratio));
    }

    // stereo width per band
    float w[4];
    bool img = false;
    const char* bandName[4] = { "lows", "low mids", "high mids", "highs" };
    for (int b = 0; b < 4; ++b)
    {
        float ww = 1.0f;
        if (b == 0)
        {
            if (h.width[0] > 0.2f || h.lowMonoCorrelation < 0.7f) ww = std::clamp(0.15f / std::max(h.width[0], 0.01f), 0.3f, 1.0f);
        }
        else ww = std::clamp(t.width[b] / std::max(h.width[b], 0.01f), 0.5f, 1.6f);
        ww = 1.0f + (ww - 1.0f) * amount;
        w[b] = round1(ww * 100.0f);
        s.values.push_back({ mbParam(b, MB_WIDTH), w[b] });
        if (std::abs(w[b] - 100.0f) > 8.0f)
        {
            img = true;
            if (b == 0) s.notes.push_back(fmt("The low end has stereo content (correlation %.2f): lows narrowed to %.0f %% for mono-safe bass.", h.lowMonoCorrelation, w[b]));
            else s.notes.push_back(std::string("The ") + bandName[b] + (w[b] > 100 ? " are narrower" : " are wider") + " than the target: "
                                   + bandName[b] + fmt(" set to %.0f %% width.", w[b]));
        }
    }
    s.values.push_back({ P_IMG_ON, img ? 1.0f : 0.0f });

    // loudness
    const float gain = round1(std::clamp(targetLufs - h.lufs, 0.0f, 18.0f));
    s.values.push_back({ P_LIM_ON, 1 });
    s.values.push_back({ P_LIM_GAIN, gain });
    s.values.push_back({ P_LIM_CEILING, -1 });
    s.values.push_back({ P_LIM_STYLE, (float) t.limiterStyle });
    if (h.lufs > targetLufs)
        s.notes.push_back(fmt("The mix is already %.1f LUFS, louder than the %.1f LUFS target: no extra gain, the limiter only guards the -1 dBTP ceiling.", h.lufs, targetLufs));
    else
        s.notes.push_back(fmt("The mix measures %.1f LUFS: limiter gain %+.1f dB toward %.1f LUFS, ceiling -1 dBTP.", h.lufs, gain, targetLufs)
                          + std::string(" Style: ") + limiterStyleNames()[(size_t) t.limiterStyle] + ".");
    if (gain > 12) s.notes.push_back("That is a lot of limiting. If it sounds squashed, turn the mix up before the master or aim for a lower target.");
    return s;
}
} // namespace mma
