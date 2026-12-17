// JUCE-free tests for the Style Coach analysis core, targets and advisor.
#include "Core/Analyzer.h"
#include "Core/Targets.h"
#include "Core/Advisor.h"
#include "Core/Energy.h"
#include <cstdio>
#include <random>

using namespace sc;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
#define NEAR(a, b, tol, what) CHECK (std::abs ((a) - (b)) <= (tol), "%s: got %.3f, expected %.3f +/- %.3f", what, (double) (a), (double) (b), (double) (tol))

namespace
{
constexpr double fs = 48000.0;

template <typename Gen>
Snapshot run (Analyzer& an, double seconds, Gen gen, bool recent = false)
{
    const int n = (int) (seconds * an.getSampleRate());
    std::vector<float> L (4096), R (4096);
    int done = 0;
    while (done < n)
    {
        const int m = std::min (4096, n - done);
        for (int i = 0; i < m; ++i) gen (done + i, L[(size_t) i], R[(size_t) i]);
        an.process (L.data(), R.data(), m);
        done += m;
    }
    return an.snapshot (recent);
}

struct Pink
{
    std::mt19937 rng;
    std::normal_distribution<double> nd { 0.0, 1.0 };
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    explicit Pink (unsigned seed) : rng (seed) {}
    double next()
    {
        const double w = nd (rng);
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        const double p = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
        b6 = w * 0.115926;
        return p * 0.05;
    }
};
}

static void testLoudness()
{
    Analyzer an; an.prepare (fs);
    auto s = run (an, 20.0, [] (int i, float& l, float& r) { l = r = (float) (0.1 * std::sin (2 * kPi * 997.0 * i / fs)); });
    NEAR (s.integrated, -20.0, 0.25, "integrated of -20 dBFS stereo 997 Hz sine");
    NEAR (s.shortTerm, -20.0, 0.25, "short-term");
    NEAR (s.momentary, -20.0, 0.25, "momentary");
    NEAR (s.samplePeak, -20.0, 0.05, "sample peak");
    NEAR (s.truePeak, -20.0, 0.1, "true peak of a low sine");
    NEAR (s.plr, 0.0, 0.3, "PLR of a sine");
    NEAR (s.crest, 3.01, 0.1, "crest factor of a sine");
    CHECK (s.valid, "snapshot should be valid after 20 s");

    // one channel at 0 dBFS reads -3.01 LUFS (BS.1770 reference)
    Analyzer an2; an2.prepare (44100.0);
    auto s2 = run (an2, 10.0, [] (int i, float& l, float& r) { l = (float) std::sin (2 * kPi * 997.0 * i / 44100.0); r = 0; });
    NEAR (s2.integrated, -3.01, 0.25, "0 dBFS sine on one channel at 44.1 kHz");

    // gating: trailing silence must not change integrated loudness
    run (an, 20.0, [] (int, float& l, float& r) { l = r = 0; });
    auto s3 = an.snapshot (false);
    NEAR (s3.integrated, -20.0, 0.25, "integrated after silence (gated)");
    auto s4 = an.snapshot (true);
    CHECK (s4.integrated <= -70.0, "recent integrated after 20 s of silence should be silent, got %.2f", s4.integrated);
}

static void testLoudnessRange()
{
    Analyzer an; an.prepare (fs);
    auto s = run (an, 160.0, [] (int i, float& l, float& r)
    {
        const bool loud = ((i / (int) (20 * fs)) % 2) == 0;
        const double a = loud ? 0.1 : 0.0316227766;   // -20 / -30 dBFS
        l = r = (float) (a * std::sin (2 * kPi * 997.0 * i / fs));
    });
    NEAR (s.lra, 10.0, 1.0, "loudness range of alternating -20/-30 LUFS");
}

static void testTruePeak()
{
    Analyzer an; an.prepare (fs);
    auto s = run (an, 4.0, [] (int i, float& l, float& r) { l = r = (float) (0.9 * std::sin (2 * kPi * (fs / 4.0) * i / fs + kPi / 4)); });
    NEAR (s.samplePeak, gainToDb (0.9 * std::sqrt (0.5)), 0.05, "sample peak of fs/4 sine at 45 degrees");
    NEAR (s.truePeak, gainToDb (0.9), 0.5, "true peak recovers the inter-sample peak");
}

static void testSpectrum()
{
    Analyzer an; an.prepare (fs);
    Pink pl (1), pr (2);
    auto s = run (an, 30.0, [&] (int, float& l, float& r) { const double v = pl.next(); l = r = (float) v; (void) pr; });
    double lo = 1e9, hi = -1e9;
    for (int b = 5; b <= 28; ++b) { lo = std::min (lo, s.bands[(size_t) b]); hi = std::max (hi, s.bands[(size_t) b]); }
    CHECK (hi - lo < 2.5, "pink noise third-octave bands 63 Hz-12.5 kHz should be flat, spread %.2f dB", hi - lo);
    double mean = 0;
    for (int b = kNormFirst; b <= kNormLast; ++b) mean += s.bands[(size_t) b];
    NEAR (mean / (kNormLast - kNormFirst + 1), 0.0, 0.01, "bands are normalised to a 0 dB average");

    // a 100 Hz sine lands in the 100 Hz band
    Analyzer a2; a2.prepare (96000.0);
    auto s2 = run (a2, 5.0, [] (int i, float& l, float& r) { l = r = (float) (0.3 * std::sin (2 * kPi * 100.0 * i / 96000.0)); });
    int best = 0;
    for (int b = 0; b < kNumBands; ++b) if (s2.bands[(size_t) b] > s2.bands[(size_t) best]) best = b;
    CHECK (best == 7, "100 Hz sine should peak in band 7 (100 Hz), got %d (%s)", best, bandLabel (best));
    CHECK (s2.broad[0] > s2.broad[1] + 10, "100 Hz sine is all low end, got %.2f vs %.2f dB", s2.broad[0], s2.broad[1]);
}

static void testStereo()
{
    {
        Analyzer an; an.prepare (fs);
        Pink p (3);
        auto s = run (an, 10.0, [&] (int, float& l, float& r) { l = r = (float) p.next(); });
        NEAR (s.widthAll, 0.0, 0.5, "mono width");
        NEAR (s.correlation, 1.0, 0.01, "mono correlation");
    }
    {
        Analyzer an; an.prepare (fs);
        Pink a (4), b (5);
        auto s = run (an, 20.0, [&] (int, float& l, float& r) { l = (float) a.next(); r = (float) b.next(); });
        NEAR (s.widthAll, 50.0, 4.0, "uncorrelated width");
        NEAR (s.correlation, 0.0, 0.08, "uncorrelated correlation");
    }
    {
        Analyzer an; an.prepare (fs);
        Pink p (6);
        auto s = run (an, 10.0, [&] (int, float& l, float& r) { const float v = (float) p.next(); l = v; r = -v; });
        NEAR (s.widthAll, 100.0, 0.5, "out of phase width");
        NEAR (s.correlation, -1.0, 0.01, "out of phase correlation");
    }
    {
        // centred bass, wide highs
        Analyzer an; an.prepare (fs);
        auto s = run (an, 10.0, [&] (int i, float& l, float& r)
        {
            const double bass = 0.3 * std::sin (2 * kPi * 60.0 * i / fs);
            const double hi = 0.1 * std::sin (2 * kPi * 9000.0 * i / fs);
            l = (float) (bass + hi); r = (float) (bass - hi);
        });
        CHECK (s.width[0] < 3.0, "low band should be mono, got %.1f%%", s.width[0]);
        CHECK (s.width[2] > 90.0, "high band should be all side, got %.1f%%", s.width[2]);
        CHECK (s.lowCorrelation > 0.95, "low correlation should be ~1, got %.2f", s.lowCorrelation);
    }
}

static void testClipsAndRing()
{
    Analyzer an; an.prepare (fs);
    auto s = run (an, 5.0, [] (int i, float& l, float& r) { l = r = (float) std::clamp (1.5 * std::sin (2 * kPi * 100.0 * i / fs), -1.0, 1.0); });
    CHECK (s.clipsPerMinute > 10000, "a hard-clipped 100 Hz sine has flat tops every half cycle, got %.1f", s.clipsPerMinute);
    Analyzer clean; clean.prepare (fs);
    auto sc = run (clean, 5.0, [] (int i, float& l, float& r) { l = r = (float) (0.99 * std::sin (2 * kPi * 100.0 * i / fs)); });
    CHECK (sc.clipsPerMinute == 0, "a clean sine just under full scale has no clips, got %.1f", sc.clipsPerMinute);

    StereoRing ring; ring.prepare (1000);
    std::vector<float> L (700, 0.5f), R (700, -0.5f), oL (2000), oR (2000);
    CHECK (ring.push (L.data(), R.data(), 700) == 700, "first push fits");
    CHECK (ring.push (L.data(), R.data(), 700) == 324, "second push is cut to the free space (1024 capacity)");
    CHECK (ring.dropped.load() == 376, "dropped frames are counted");
    CHECK (ring.pop (oL.data(), oR.data(), 2000) == 1024, "pop returns everything");
    CHECK (oL[1000] == 0.5f && oR[1000] == -0.5f, "data survives the trip");
}

static Snapshot snapshotFromTarget (const Target& t)
{
    Snapshot s;
    s.valid = true; s.seconds = 60;
    s.bands = t.curve; s.broad = t.broad;
    s.integrated = t.lufs; s.momentary = s.shortTerm = t.lufs;
    s.plr = 0.5 * (t.plrLo + t.plrHi); s.truePeak = s.integrated + s.plr; s.samplePeak = s.truePeak - 0.3;
    s.widthAll = 0.5 * (t.widthLo + t.widthHi); s.width = { 4, s.widthAll, s.widthAll + 5 };
    s.correlation = 0.6; s.lowCorrelation = 0.98; s.lra = 5;
    return s;
}

static bool hasTip (const std::vector<Tip>& tips, const std::string& text, int minSeverity = Tip::Minor)
{
    for (auto& t : tips) if (t.title.find (text) != std::string::npos && t.severity >= minSeverity) return true;
    return false;
}

static void testTargets()
{
    const auto& all = builtInTargets();
    CHECK (all.size() >= 12, "built-in targets present");
    for (auto& t : all)
    {
        double mean = 0;
        for (int b = kNormFirst; b <= kNormLast; ++b) mean += t.curve[(size_t) b];
        NEAR (mean / (kNormLast - kNormFirst + 1), 0.0, 0.01, ("target curve normalised: " + t.name).c_str());
        CHECK (t.plrLo < t.plrHi && t.widthLo < t.widthHi, "ranges ordered for %s", t.name.c_str());
    }
    // darker styles really are darker
    const Target* burial = nullptr; const Target* edm = nullptr;
    for (auto& t : all) { if (t.name.find ("Burial") != std::string::npos) burial = &t; if (t.name.find ("EDM") != std::string::npos) edm = &t; }
    CHECK (burial && edm && burial->broad[3] < edm->broad[3] - 3, "Night Garage should have much less top end than EDM");

    Target back;
    CHECK (Target::deserialise (all[1].serialise(), back), "serialise round trip parses");
    NEAR (back.curve[10], all[1].curve[10], 1e-3, "curve survives round trip");
    NEAR (back.lufs, all[1].lufs, 1e-6, "lufs survives round trip");
    CHECK (! Target::deserialise ("garbage", back), "garbage rejected");

    // custom target from two references sits between them
    Snapshot a = snapshotFromTarget (all[0]), b = snapshotFromTarget (all[5]);
    auto c = buildCustomTarget ({ a, b }, "Mine");
    CHECK (c.custom && c.sourceCount == 2, "custom target metadata");
    CHECK (c.broad[3] <= std::max (a.broad[3], b.broad[3]) + 0.01 && c.broad[3] >= std::min (a.broad[3], b.broad[3]) - 0.01, "custom curve between refs");
    NEAR (c.lufs, 0.5 * (a.integrated + b.integrated), 1e-6, "custom lufs average");
}

static void testAdvisor()
{
    const Target& pop = builtInTargets()[0];
    AdvisorInput in;
    in.target = pop; in.mix = snapshotFromTarget (pop); in.stage = Stage::Master; in.loudnessGoal = pop.lufs;
    in.mix.truePeak = -1.2;
    auto tips = advise (in);
    CHECK (! tips.empty() && tips.front().severity == Tip::Info, "on-target mix gives only info, got '%s'", tips.empty() ? "" : tips.front().title.c_str());
    auto sc = score (in);
    CHECK (sc.overall() > 95, "on-target score high, got %.1f", sc.overall());

    auto heavy = in;
    for (int b = 0; b < 9; ++b) heavy.mix.bands[(size_t) b] += 6;
    {   // renormalise
        normaliseDb (heavy.mix.bands);
        heavy.mix.broad = broadFromBands (heavy.mix.bands);
    }
    tips = advise (heavy);
    CHECK (hasTip (tips, "Low end is heavy"), "excess bass is reported");
    CHECK (score (heavy).tone < sc.tone, "tone score drops");

    auto hot = in; hot.mix.truePeak = 0.4;
    CHECK (advise (hot).front().severity == Tip::Critical, "true peak over 0 dBTP is critical when mastering");

    auto phase = in; phase.mix.correlation = -0.3;
    CHECK (hasTip (advise (phase), "out of phase", Tip::Critical), "negative correlation is critical");

    auto wideBass = in; wideBass.mix.width[0] = 35; wideBass.mix.lowCorrelation = 0.4;
    CHECK (hasTip (advise (wideBass), "Bass isn't centred"), "wide low end is reported");

    auto quiet = in; quiet.mix.integrated = pop.lufs - 6; quiet.mix.plr = 0.5 * (pop.plrLo + pop.plrHi);
    CHECK (hasTip (advise (quiet), "Quieter than your goal"), "quiet master is reported");

    auto squashed = in; squashed.mix.plr = pop.plrLo - 4;
    CHECK (hasTip (advise (squashed), "Squashed", Tip::Important), "over-limiting is reported");

    auto silent = in; silent.mix.valid = false;
    CHECK (advise (silent).front().title.find ("Play your track") != std::string::npos, "no audio prompt");

    auto top = topTips (heavy, 3);
    CHECK (! top.empty() && top.size() <= 3, "top tips bounded");

    // reference comparison
    auto ref = in; ref.hasReference = true; ref.reference = snapshotFromTarget (builtInTargets()[5]); ref.referenceName = "Ref A";
    CHECK (hasTip (advise (ref), "Ref A"), "reference differences are reported");
}

//==============================================================================
// 1.1: energy map, genre templates and mix-mistake alerts
namespace
{
template <typename Gen>
std::vector<Slice> slicesOf (double seconds, Gen gen)
{
    SliceMeter m; m.prepare (fs);
    std::vector<Slice> out;
    const int n = (int) (seconds * fs);
    std::vector<float> L (4096), R (4096);
    int done = 0;
    while (done < n)
    {
        const int k = std::min (4096, n - done);
        for (int i = 0; i < k; ++i) gen (done + i, L[(size_t) i], R[(size_t) i]);
        m.process (L.data(), R.data(), k, out);
        done += k;
    }
    return out;
}

const Snapshot kNoSnap;

AlertEngine alertsFor (const std::vector<Slice>& v, const Snapshot& snap = kNoSnap)
{
    AlertEngine a; a.reset();
    const auto t = builtInTargets()[0];
    for (auto& s : v) a.add (s, snap, t);
    return a;
}

/** Noise in a song-shaped amplitude envelope: amp(t) is the linear level. */
template <typename Env>
std::vector<Slice> songOf (double seconds, Env env, unsigned seed = 3)
{
    Pink pl (seed), pr (seed + 1);
    return slicesOf (seconds, [&] (int i, float& l, float& r)
    {
        const double a = env ((double) i / fs);
        const double c = pl.next();
        l = (float) (a * c);
        r = (float) (a * (0.7 * c + 0.3 * pr.next()));
    });
}
}

static void testSliceMeter()
{
    auto v = slicesOf (10.0, [] (int i, float& l, float& r) { l = r = (float) (0.1 * std::sin (2 * kPi * 1000.0 * i / fs)); });
    CHECK (v.size() == 10, "ten 1 s slices, got %d", (int) v.size());
    NEAR (v[4].rmsDb(), -23.0, 0.1, "slice RMS of a 0.1 sine");
    NEAR (v[4].peakDb(), -20.0, 0.1, "slice peak");
    NEAR (v[4].correlation(), 1.0, 0.001, "identical channels correlate");
    NEAR (v[4].monoLossDb(), 0.0, 0.1, "no mono loss for identical channels");
    NEAR (v[4].balanceDb(), 0.0, 0.05, "balanced");
    NEAR (v[4].t0, 4.0, 1e-6, "slice time");
    CHECK (! v[4].silent(), "not silent");

    auto z = slicesOf (3.0, [] (int, float& l, float& r) { l = r = 0; });
    CHECK (z.size() == 3 && z[1].silent(), "silence is flagged");

    auto hi = slicesOf (3.0, [] (int i, float& l, float& r) { l = r = (float) (0.2 * std::sin (2 * kPi * 8000.0 * i / fs)); });
    CHECK (hi[1].highShare() > 0.9 && hi[1].lowShare() < 0.01, "8 kHz tone is all high band");
    auto lo = slicesOf (3.0, [] (int i, float& l, float& r) { l = r = (float) (0.2 * std::sin (2 * kPi * 60.0 * i / fs)); });
    CHECK (lo[1].lowShare() > 0.9 && lo[1].highShare() < 0.001, "60 Hz tone is all low band");
}

static void testAlerts()
{
    // clean signal: nothing fires
    auto clean = slicesOf (12.0, [] (int i, float& l, float& r) { l = (float) (0.2 * std::sin (2 * kPi * 440.0 * i / fs)); r = (float) (0.2 * std::sin (2 * kPi * 660.0 * i / fs)); });
    auto a0 = alertsFor (clean);
    CHECK (a0.totalCount() == 0, "a clean stereo signal raises no alerts (got %d)", a0.totalCount());

    auto clip = slicesOf (6.0, [] (int i, float& l, float& r) { l = r = (float) std::clamp (2.0 * std::sin (2 * kPi * 100.0 * i / fs), -1.0, 1.0); });
    auto a1 = alertsFor (clip);
    CHECK (a1.states()[aClip].active && a1.states()[aClip].count == 1, "clipping detected once");

    auto phase = slicesOf (8.0, [] (int i, float& l, float& r) { l = (float) (0.2 * std::sin (2 * kPi * 440.0 * i / fs)); r = -l; });
    auto a2 = alertsFor (phase);
    CHECK (a2.states()[aPhase].active, "inverted channels are out of phase");
    CHECK (! a2.states()[aMonoLoss].active, "phase takes the place of the mono-loss alert");

    auto dc = slicesOf (8.0, [] (int i, float& l, float& r) { l = r = (float) (0.05 + 0.1 * std::sin (2 * kPi * 440.0 * i / fs)); });
    CHECK (alertsFor (dc).states()[aDc].active, "DC offset detected");

    auto bal = slicesOf (8.0, [] (int i, float& l, float& r) { l = (float) (0.2 * std::sin (2 * kPi * 440.0 * i / fs)); r = 0.35f * l; });
    auto a3 = alertsFor (bal);
    CHECK (a3.states()[aBalance].active, "left-heavy mix flagged");
    CHECK (a3.states()[aBalance].detail.find ("left") != std::string::npos, "says which side: %s", a3.states()[aBalance].detail.c_str());

    auto sub = slicesOf (8.0, [] (int i, float& l, float& r) { l = r = (float) (0.3 * std::sin (2 * kPi * 20.0 * i / fs)); });
    CHECK (alertsFor (sub).states()[aSubRumble].active, "20 Hz tone is sub rumble");
    auto kick = slicesOf (8.0, [] (int i, float& l, float& r) { l = r = (float) (0.3 * std::sin (2 * kPi * 55.0 * i / fs)); });
    CHECK (! alertsFor (kick).states()[aSubRumble].active, "a 55 Hz kick-style tone is not sub rumble");

    auto wide = slicesOf (8.0, [] (int i, float& l, float& r) { l = (float) (0.3 * std::sin (2 * kPi * 80.0 * i / fs)); r = (float) (0.3 * std::cos (2 * kPi * 80.0 * i / fs)); });
    CHECK (alertsFor (wide).states()[aWideBass].active, "wide bass flagged");

    // an alert needs a few quiet slices to clear, and counts separate occurrences
    std::vector<Slice> two;
    for (int rep = 0; rep < 2; ++rep)
    {
        auto c = slicesOf (3.0, [] (int i, float& l, float& r) { l = r = (float) std::clamp (2.0 * std::sin (2 * kPi * 100.0 * i / fs), -1.0, 1.0); });
        auto ok = slicesOf (6.0, [] (int i, float& l, float& r) { l = r = (float) (0.1 * std::sin (2 * kPi * 440.0 * i / fs)); });
        for (auto& s : c) { s.t0 += rep * 9.0; two.push_back (s); }
        for (auto& s : ok) { s.t0 += 3.0 + rep * 9.0; two.push_back (s); }
    }
    auto a4 = alertsFor (two);
    CHECK (a4.states()[aClip].count == 2 && ! a4.states()[aClip].active, "two separate clip events, now cleared (count %d)", a4.states()[aClip].count);

    // spectral alerts from the 10 s snapshot
    const auto pop = builtInTargets()[0];
    Snapshot snap; snap.valid = true; snap.bands = pop.curve; snap.plr = 8;
    auto s0 = alertsFor (clean, snap);
    CHECK (! s0.states()[aMud].active && ! s0.states()[aHarsh].active && ! s0.states()[aSquashed].active, "on-target spectrum raises nothing");
    for (int b = 0; b < kNumBands; ++b)
    {
        const double f = bandCentreHz (b);
        if (f >= 160 && f <= 400) snap.bands[(size_t) b] += 6;
        if (f >= 2000 && f <= 5000) snap.bands[(size_t) b] += 6;
    }
    snap.plr = pop.plrLo - 5;
    auto s1 = alertsFor (clean, snap);
    CHECK (s1.states()[aMud].active && s1.states()[aHarsh].active && s1.states()[aSquashed].active, "mud, harshness and squash flagged");
    CHECK (! s1.states()[aSibilance].active && ! s1.states()[aBoxy].active, "neighbouring regions are not");
    CHECK (s1.activeCount() == 3, "three alerts active, got %d", s1.activeCount());
    for (int k = 0; k < kNumAlerts; ++k) CHECK (alertInfo (k).name != nullptr && std::string (alertInfo (k).how).size() > 20, "alert %d has text", k);
}

static void testEnergyMap()
{
    // quiet intro, loud middle, quiet outro
    auto env = [] (double t) { return t < 30 ? 0.03 : (t < 60 ? 0.5 : 0.03); };
    auto song = songOf (90.0, env);
    EnergyMap map;
    for (auto& s : song) map.add (s);
    auto rep = map.report (nullptr);
    CHECK (rep.valid && rep.curve.size() == 90, "curve has a value per second (%d)", (int) rep.curve.size());
    CHECK (rep.range > 40, "range %.1f", rep.range);
    CHECK (rep.peakTime > 30 && rep.peakTime < 60, "peak in the loud middle (%.1f s)", rep.peakTime);
    CHECK (rep.sections.size() == 3, "three sections (got %d)", (int) rep.sections.size());
    if (rep.sections.size() == 3)
    {
        CHECK (rep.sections[0].level < rep.sections[1].level && rep.sections[2].level < rep.sections[1].level, "low, high, low");
        NEAR (rep.sections[1].start, 30.0, 4.0, "section boundary near 30 s");
        NEAR (rep.sections[1].end, 60.0, 4.0, "section boundary near 60 s");
    }
    bool jump = false;
    for (auto& t : rep.tips) if (t.title.find ("Sudden jump") != std::string::npos) jump = true;
    CHECK (jump, "the hard jump at 0:30 is reported");

    // flat arrangement
    auto flat = songOf (80.0, [] (double) { return 0.2; });
    EnergyMap fm;
    for (auto& s : flat) fm.add (s);
    auto fr = fm.report (nullptr);
    bool flatTip = false;
    for (auto& t : fr.tips) if (t.title.find ("flat") != std::string::npos) flatTip = true;
    CHECK (flatTip && fr.tips.front().severity == Tip::Important, "a constant-level song is flagged as flat");
    CHECK (fr.sections.size() == 1, "one section for a flat song (%d)", (int) fr.sections.size());

    // too short
    EnergyMap sh;
    for (size_t i = 0; i < 5; ++i) sh.add (song[i]);
    CHECK (! sh.report (nullptr).valid && ! sh.report (nullptr).tips.empty(), "short audio asks for more");

    // silence gap inside the song
    auto gap = songOf (60.0, [] (double t) { return 0.25 + 0.15 * std::sin (t * 0.3); });
    for (size_t i = 26; i < 31; ++i) { gap[i].ms = gap[i].mid = gap[i].side = gap[i].LL = gap[i].RR = gap[i].LR = gap[i].lowMs = gap[i].highMs = 0; }
    EnergyMap gm;
    for (auto& s : gap) gm.add (s);
    bool gapTip = false;
    for (auto& t : gm.report (nullptr).tips) if (t.title.find ("Silent gap") != std::string::npos) gapTip = true;
    CHECK (gapTip, "silent gap reported");

    // long songs fold into coarser slices
    EnergyMap longMap;
    Slice s = song[40];
    for (int i = 0; i < 1500; ++i) { s.t0 = i; longMap.add (s); }
    CHECK (longMap.size() < 1200 && longMap.sliceSeconds() == 2.0, "slices merged for long songs (%d slices, hop %.0f)", longMap.size(), longMap.sliceSeconds());
    NEAR (longMap.seconds(), 1500.0, 2.0, "total time is kept after merging");
}

static void testTemplates()
{
    const auto& t = genreTemplates();
    CHECK (t.size() == 9, "nine templates");
    for (auto& g : t)
    {
        CHECK (g.parts.size() >= 5, "%s has sections", g.name.c_str());
        for (double x = 0; x <= 1.0; x += 0.05) CHECK (g.at (x) >= 0 && g.at (x) <= 100, "%s energy in range", g.name.c_str());
        CHECK (! g.partAt (0.5).empty(), "%s names its sections", g.name.c_str());
    }
    const auto& edm = t[2];
    CHECK (edm.at (0.02) < 40 && edm.at (0.35) > 85, "EDM: quiet intro, big drop");
    CHECK (edm.partAt (0.02) == "Intro", "EDM starts with an intro");
    for (int i = 0; i < 14; ++i) CHECK (templateForTarget (i) >= 0 && templateForTarget (i) < (int) t.size(), "target %d maps to a template", i);
    CHECK (templateForTarget (14) == -1, "custom target has no template");

    // a song shaped like the EDM template matches it better than the lo-fi template
    auto song = songOf (180.0, [&] (double s) { return 0.5 * std::pow (10.0, -(1.0 - edm.at (s / 180.0) / 100.0) * 1.5); });
    EnergyMap map;
    for (auto& s : song) map.add (s);
    const auto asEdm = map.report (&edm), asLofi = map.report (&t[4]);
    CHECK (asEdm.match > 65, "EDM-shaped song scores well on EDM (%.0f)", asEdm.match);
    CHECK (asEdm.match > asLofi.match + 15, "and better than on lo-fi (%.0f vs %.0f)", asEdm.match, asLofi.match);

    // a flat song against EDM gets a template tip about the drop being too small
    auto flat = songOf (180.0, [] (double) { return 0.1; });
    EnergyMap fm;
    for (auto& s : flat) fm.add (s);
    bool below = false;
    for (auto& tip : fm.report (&edm).tips) if (tip.title.find ("EDM / Dance template") != std::string::npos) below = true;
    CHECK (below, "flat song strays from the EDM template");
}

int main()
{
    testLoudness();
    testLoudnessRange();
    testTruePeak();
    testSpectrum();
    testStereo();
    testClipsAndRing();
    testTargets();
    testAdvisor();
    testSliceMeter();
    testAlerts();
    testEnergyMap();
    testTemplates();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
