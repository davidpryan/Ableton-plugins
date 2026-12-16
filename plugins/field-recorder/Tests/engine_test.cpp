// JUCE-free tests for the Field Recorder engine and presets.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <set>
#include <string>
#include <vector>
#include "Engine/FieldEngine.h"
#include "Presets.h"

using namespace fr;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d  %s  ", __FILE__, __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Render { std::vector<float> l, r; };

static Render render (const float* params, double sr, double seconds, int block = 480, bool fuzz = false, uint32_t fuzzSeed = 1)
{
    FieldEngine e;
    float v[kNumParams]; std::memcpy (v, params, sizeof (v));
    e.prepare (sr); e.setParams (v);
    const size_t total = (size_t) (sr * seconds);
    Render out; out.l.resize (total); out.r.resize (total);
    Rng fz; fz.seed (fuzzSeed);
    size_t pos = 0;
    while (pos < total)
    {
        const int n = (int) std::min<size_t> ((size_t) block, total - pos);
        if (fuzz)
            for (int i = 0; i < kNumParams; ++i)
            {
                const ParamDef& d = paramTable()[i];
                if (i == p_seed) continue;
                if (fz.uni() < 0.3f)
                {
                    const float t = fz.uni() < 0.2f ? (fz.uni() < 0.5f ? 0.f : 1.f) : fz.uni();   // include the extremes
                    v[i] = d.kind == 1 ? std::floor (t * (d.maxV + 0.999f)) : d.minV + (d.maxV - d.minV) * t;
                }
            }
        e.setParams (v);
        e.process (out.l.data() + pos, out.r.data() + pos, n);
        pos += (size_t) n;
    }
    return out;
}

static void defaults (float* v) { initValues (v); }
static void only (float* v, int layerParam)
{
    initValues (v);
    v[p_rain] = v[p_street] = v[p_room] = v[p_crowd] = 0.f;
    v[layerParam] = 1.f; v[p_space] = 0.f; v[p_movement] = 0.f;
}
static double rmsDb (const std::vector<float>& x, size_t from = 0)
{
    double s = 0; size_t n = 0;
    for (size_t i = from; i < x.size(); ++i) { s += (double) x[i] * x[i]; ++n; }
    return 10.0 * std::log10 (s / (double) std::max<size_t> (n, 1) + 1e-20);
}
static double peak (const Render& r)
{
    double p = 0;
    for (size_t i = 0; i < r.l.size(); ++i) p = std::max (p, std::max (std::fabs ((double) r.l[i]), std::fabs ((double) r.r[i])));
    return p;
}
static bool finite (const Render& r)
{
    for (size_t i = 0; i < r.l.size(); ++i) if (! std::isfinite (r.l[i]) || ! std::isfinite (r.r[i])) return false;
    return true;
}
static double goertzel (const std::vector<float>& x, double sr, double f, size_t from = 0)
{
    const double w = 2.0 * 3.14159265358979 * f / sr, c = 2.0 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (size_t i = from; i < x.size(); ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    const double p = s1 * s1 + s2 * s2 - c * s1 * s2;
    return p / (double) std::max<size_t> (x.size() - from, 1) / (double) std::max<size_t> (x.size() - from, 1);
}
static double bandPower (const std::vector<float>& x, double sr, double f0, double f1, size_t from = 0)
{
    double sum = 0; const int bins = 20;
    for (int i = 0; i < bins; ++i) sum += goertzel (x, sr, f0 * std::pow (f1 / f0, (i + 0.5) / bins), from);
    return sum / bins;
}
static double blockRmsVariation (const std::vector<float>& x, double sr)
{
    const size_t bl = (size_t) (sr * 0.25);
    std::vector<double> r;
    for (size_t i = (size_t) sr; i + bl <= x.size(); i += bl) { double s = 0; for (size_t k = 0; k < bl; ++k) s += (double) x[i + k] * x[i + k]; r.push_back (std::sqrt (s / (double) bl)); }
    double m = 0; for (double v : r) m += v; m /= (double) r.size();
    double var = 0; for (double v : r) var += (v - m) * (v - m);
    return std::sqrt (var / (double) r.size()) / (m + 1e-12);
}

static void testParams()
{
    std::set<std::string> ids;
    for (int i = 0; i < kNumParams; ++i)
    {
        const ParamDef& d = paramTable()[i];
        CHECK (ids.insert (d.id).second, "duplicate id %s", d.id);
        CHECK (d.defV >= d.minV && d.defV <= d.maxV, "default out of range for %s", d.id);
        CHECK (findParam (d.id) == i, "findParam %s", d.id);
        if (d.kind == 1) CHECK (std::strchr (d.choices, '|') != nullptr, "choices for %s", d.id);
    }
    CHECK (findParam ("nope") == -1, "unknown id");
    CHECK (kNumParams == 28, "param count %d", (int) kNumParams);
}

static void testSilenceAndDeterminism()
{
    float v[kNumParams]; defaults (v);
    v[p_rain] = v[p_street] = v[p_room] = v[p_crowd] = 0.f;
    auto s = render (v, 48000, 2);
    CHECK (peak (s) < 1e-6, "all layers off should be silent, peak %g", peak (s));

    defaults (v); v[p_street] = 0.6f; v[p_room] = 0.6f; v[p_crowd] = 0.6f; v[p_thunder] = 0.5f; v[p_horns] = 0.5f;
    auto a = render (v, 48000, 6, 480), b = render (v, 48000, 6, 480);
    CHECK (a.l == b.l && a.r == b.r, "same seed must give identical audio");
    auto c = render (v, 48000, 6, 137);    // a different block size must not change the audio either
    double maxd = 0; for (size_t i = 0; i < a.l.size(); ++i) maxd = std::max (maxd, (double) std::fabs (a.l[i] - c.l[i]));
    CHECK (maxd < 1e-4, "block size independence, max diff %g", maxd);
    v[p_seed] = 2;
    auto d = render (v, 48000, 6);
    CHECK (a.l != d.l, "a different seed must change the take");
}

static void testLayers()
{
    const double sr = 48000;
    const struct { int idx; const char* name; } L[] = { { p_rain, "rain" }, { p_street, "street" }, { p_room, "room" }, { p_crowd, "crowd" } };
    for (auto& l : L)
    {
        float v[kNumParams]; only (v, l.idx);
        v[p_thunder] = 0.5f; v[p_horns] = 0.5f; v[p_creaks] = 0.5f; v[p_crowdDensity] = 0.8f;
        auto r = render (v, sr, 12);
        const double db = rmsDb (r.l, (size_t) sr);
        std::printf ("  %-6s rms %.1f dB  peak %.1f dB\n", l.name, db, 20 * std::log10 (peak (r) + 1e-12));
        CHECK (finite (r), "%s finite", l.name);
        CHECK (db > -40 && db < -8, "%s level %.1f dB", l.name, db);
        CHECK (peak (r) <= 1.0, "%s peak %g", l.name, peak (r));
    }
}

static void testSpectra()
{
    const double sr = 48000;
    float v[kNumParams];
    // rain: hiss, so most energy is above 1 kHz
    only (v, p_rain); v[p_rainIntensity] = 0.6f;
    auto rain = render (v, sr, 8);
    CHECK (bandPower (rain.l, sr, 2000, 8000) > 10 * bandPower (rain.l, sr, 60, 200), "rain should be high-frequency dominated");
    // distance and muffle darken it
    float w[kNumParams]; std::memcpy (w, v, sizeof (v)); w[p_rainDistance] = 1.f;
    auto far = render (w, sr, 8);
    CHECK (bandPower (far.l, sr, 4000, 10000) < 0.1 * bandPower (rain.l, sr, 4000, 10000), "distance should remove highs");
    std::memcpy (w, v, sizeof (v)); w[p_muffle] = 1.f;
    auto muf = render (w, sr, 8);
    CHECK (bandPower (muf.l, sr, 4000, 10000) < 0.05 * bandPower (rain.l, sr, 4000, 10000), "muffle should remove highs");
    // rain surfaces differ in colour
    std::memcpy (w, v, sizeof (v)); w[p_rainSurface] = 2.f;
    auto leaves = render (w, sr, 8);
    std::memcpy (w, v, sizeof (v)); w[p_rainSurface] = 1.f;
    auto roof = render (w, sr, 8);
    const double cl = bandPower (leaves.l, sr, 5000, 9000) / bandPower (leaves.l, sr, 500, 1500);
    const double cr = bandPower (roof.l, sr, 5000, 9000) / bandPower (roof.l, sr, 500, 1500);
    CHECK (cl > 2.0 * cr, "leaves should be brighter than roof (%g vs %g)", cl, cr);
    // intensity raises level
    std::memcpy (w, v, sizeof (v)); w[p_rainIntensity] = 0.1f;
    auto lite = render (w, sr, 8);
    CHECK (rmsDb (rain.l, (size_t) sr) > rmsDb (lite.l, (size_t) sr) + 6.0, "intensity should raise the level");

    // thunder adds low-frequency rumble bursts
    only (v, p_rain); v[p_rainIntensity] = 0.f; v[p_thunder] = 1.f;
    auto th = render (v, sr, 60);
    v[p_thunder] = 0.f;
    auto noth = render (v, sr, 60);
    CHECK (bandPower (th.l, sr, 30, 120) > 20 * bandPower (noth.l, sr, 30, 120) + 1e-12, "thunder should add low rumble");

    // street: low-frequency traffic bed
    only (v, p_street); v[p_trafficDensity] = 0.8f; v[p_horns] = 0.f;
    auto st = render (v, sr, 12);
    CHECK (bandPower (st.l, sr, 40, 400) > 3 * bandPower (st.l, sr, 6000, 12000), "street should be low-frequency dominated");
    CHECK (blockRmsVariation (st.l, sr) > 0.05, "cars passing should vary the level (%g)", blockRmsVariation (st.l, sr));
    // more traffic is louder
    std::memcpy (w, v, sizeof (v)); w[p_trafficDensity] = 0.05f;
    auto quiet = render (w, sr, 12);
    CHECK (rmsDb (st.l, (size_t) sr) > rmsDb (quiet.l, (size_t) sr) + 3.0, "traffic density should raise the level");

    // room tone: mains hum at 50 or 60 Hz
    only (v, p_room); v[p_hum] = 1.f; v[p_aircon] = 0.f; v[p_creaks] = 0.f;
    v[p_humFreq] = 0.f;
    auto h50 = render (v, sr, 4);
    v[p_humFreq] = 1.f;
    auto h60 = render (v, sr, 4);
    CHECK (goertzel (h50.l, sr, 50.0, 48000) > 50 * goertzel (h50.l, sr, 60.0, 48000), "50 Hz hum");
    CHECK (goertzel (h60.l, sr, 60.0, 48000) > 50 * goertzel (h60.l, sr, 50.0, 48000), "60 Hz hum");
    CHECK (goertzel (h50.l, sr, 100.0, 48000) > 10 * goertzel (h50.l, sr, 110.0, 48000), "hum harmonics");
    v[p_hum] = 0.f; v[p_aircon] = 0.8f; v[p_creaks] = 0.f;
    auto ac = render (v, sr, 8);
    CHECK (bandPower (ac.l, sr, 150, 600) > 3 * bandPower (ac.l, sr, 6000, 12000), "air con is a low-mid rush");
    v[p_aircon] = 0.f; v[p_creaks] = 1.f;
    auto cr2 = render (v, sr, 60);
    CHECK (rmsDb (cr2.l, (size_t) sr) > -70, "creaks should be audible (%.1f dB)", rmsDb (cr2.l, (size_t) sr));

    // crowd: speech band, with phrase-level variation
    only (v, p_crowd); v[p_crowdDensity] = 0.25f; v[p_crowdSwell] = 0.f;
    auto cw = render (v, sr, 14);
    CHECK (bandPower (cw.l, sr, 250, 3000) > 8 * bandPower (cw.l, sr, 8000, 16000), "crowd should sit in the speech band");
    CHECK (bandPower (cw.l, sr, 250, 3000) > 8 * bandPower (cw.l, sr, 30, 100), "crowd has no deep lows");
    CHECK (blockRmsVariation (cw.l, sr) > 0.05, "a small crowd should vary (%g)", blockRmsVariation (cw.l, sr));
    v[p_crowdDensity] = 1.f;
    auto big = render (v, sr, 14);
    CHECK (rmsDb (big.l, (size_t) sr) > rmsDb (cw.l, (size_t) sr) + 3.0, "bigger crowd is louder");
    CHECK (blockRmsVariation (big.l, sr) < blockRmsVariation (cw.l, sr), "bigger crowd is steadier");
    // voice pitch control moves the spectral balance
    v[p_crowdDensity] = 0.5f; v[p_crowdPitch] = 0.f;
    auto lo = render (v, sr, 10);
    v[p_crowdPitch] = 1.f;
    auto hi = render (v, sr, 10);
    CHECK (bandPower (hi.l, sr, 1500, 4000) / bandPower (hi.l, sr, 100, 500) > bandPower (lo.l, sr, 1500, 4000) / bandPower (lo.l, sr, 100, 500),
           "higher voices are brighter");
}

static void testMaster()
{
    const double sr = 48000;
    float v[kNumParams]; defaults (v);
    v[p_street] = 0.6f; v[p_crowd] = 0.6f; v[p_room] = 0.6f;
    auto base = render (v, sr, 6);
    float w[kNumParams];
    std::memcpy (w, v, sizeof (v)); w[p_width] = 0.f;
    auto mono = render (w, sr, 6);
    double d = 0; for (size_t i = 0; i < mono.l.size(); ++i) d = std::max (d, (double) std::fabs (mono.l[i] - mono.r[i]));
    CHECK (d < 1e-5, "width 0 should be mono (%g)", d);
    double dd = 0; for (size_t i = 0; i < base.l.size(); ++i) dd = std::max (dd, (double) std::fabs (base.l[i] - base.r[i]));
    CHECK (dd > 0.01, "default width should be stereo (%g)", dd);
    std::memcpy (w, v, sizeof (v)); w[p_lowcut] = 500.f;
    auto lc = render (w, sr, 6);
    CHECK (bandPower (lc.l, sr, 30, 100) < 0.05 * bandPower (base.l, sr, 30, 100), "low cut");
    std::memcpy (w, v, sizeof (v)); w[p_highcut] = 2000.f;
    auto hc = render (w, sr, 6);
    CHECK (bandPower (hc.l, sr, 6000, 12000) < 0.05 * bandPower (base.l, sr, 6000, 12000), "high cut");
    std::memcpy (w, v, sizeof (v)); w[p_output] = -12.f;
    auto og = render (w, sr, 6);
    CHECK (std::fabs ((rmsDb (base.l, 48000) - rmsDb (og.l, 48000)) - 12.0) < 0.5, "output gain -12 dB");
    std::memcpy (w, v, sizeof (v)); w[p_tone] = 1.f;
    auto br = render (w, sr, 6);
    std::memcpy (w, v, sizeof (v)); w[p_tone] = -1.f;
    auto dk = render (w, sr, 6);
    CHECK (bandPower (br.l, sr, 3000, 8000) / bandPower (br.l, sr, 100, 300) > 4 * bandPower (dk.l, sr, 3000, 8000) / bandPower (dk.l, sr, 100, 300), "tone tilt");
    std::memcpy (w, v, sizeof (v)); w[p_space] = 1.f;
    auto sp = render (w, sr, 6);
    CHECK (finite (sp) && peak (sp) <= 1.0, "space");
    // movement varies the level over time
    only (w, p_room); w[p_hum] = 1.f; w[p_aircon] = 0.f; w[p_creaks] = 0.f; w[p_movement] = 1.f;
    auto mv = render (w, sr, 30);
    w[p_movement] = 0.f;
    auto still = render (w, sr, 30);
    CHECK (blockRmsVariation (mv.l, sr) > 3 * blockRmsVariation (still.l, sr) + 0.01, "movement (%g vs %g)", blockRmsVariation (mv.l, sr), blockRmsVariation (still.l, sr));
    // output safety: everything on, +12 dB, must stay inside +-1
    for (int k = 0; k < 4; ++k) w[p_rain + k] = 1.f;
    w[p_output] = 12.f; w[p_thunder] = 1.f; w[p_rainIntensity] = 1.f; w[p_trafficDensity] = 1.f; w[p_crowdDensity] = 1.f; w[p_movement] = 1.f;
    auto loud = render (w, sr, 20);
    CHECK (finite (loud) && peak (loud) <= 1.0, "ceiling, peak %g", peak (loud));
}

static void testPresets()
{
    auto& all = getFactoryPresets();
    CHECK (all.size() >= 40, "preset count %d", (int) all.size());
    std::set<std::string> names; std::set<std::string> cats;
    for (auto& p : all)
    {
        float v[kNumParams];
        CHECK (names.insert (p.name).second, "duplicate preset name %s", p.name);
        cats.insert (p.category);
        CHECK (applyPresetSpec (p.spec, v), "preset '%s' has a bad spec: %s", p.name, p.spec);
        auto r = render (v, 44100, 3);
        CHECK (finite (r), "preset '%s' finite", p.name);
        CHECK (peak (r) <= 1.0, "preset '%s' peak %g", p.name, peak (r));
        const double db = rmsDb (r.l, 44100);
        CHECK (db > -48 && db < -6, "preset '%s' level %.1f dB", p.name, db);
    }
    CHECK (cats.size() >= 5, "categories %d", (int) cats.size());
    float v[kNumParams];
    CHECK (! applyPresetSpec ("bogus=1", v), "unknown id rejected");
    CHECK (! applyPresetSpec ("rain", v), "missing '=' rejected");
    CHECK (applyPresetSpec ("rain=5", v) && v[p_rain] == 1.f, "values are clamped");
}

static void testRatesAndBlocks()
{
    float v[kNumParams]; defaults (v);
    v[p_street] = 0.6f; v[p_room] = 0.6f; v[p_crowd] = 0.6f; v[p_thunder] = 0.4f; v[p_horns] = 0.3f;
    const double rates[] = { 22050, 32000, 44100, 48000, 88200, 96000, 192000 };
    const int blocks[] = { 1, 7, 64, 480, 1024 };
    double ref = 0;
    for (double sr : rates)
    {
        auto r = render (v, sr, 5, 480);
        const double db = rmsDb (r.l, (size_t) sr);
        if (sr == 48000) ref = db;
        CHECK (finite (r) && peak (r) <= 1.0, "rate %g", sr);
        std::printf ("  %.0f Hz: %.1f dB\n", sr, db);
        CHECK (db > -45 && db < -6, "rate %g level %.1f", sr, db);
    }
    for (double sr : rates) { auto r = render (v, sr, 5, 480); CHECK (std::fabs (rmsDb (r.l, (size_t) sr) - ref) < 4.0, "level at %g Hz differs from 48 kHz by more than 4 dB", sr); }
    for (int b : blocks) { auto r = render (v, 44100, 2, b); CHECK (finite (r), "block %d", b); }
}

static void testFuzz()
{
    for (uint32_t s = 1; s <= 8; ++s)
    {
        float v[kNumParams]; defaults (v);
        for (int k = 0; k < 4; ++k) v[p_rain + k] = 0.8f;
        v[p_seed] = (float) (s * 977);
        auto r = render (v, s % 2 ? 44100 : 96000, 12, 256, true, s);
        CHECK (finite (r), "fuzz %u finite", s);
        CHECK (peak (r) <= 1.0, "fuzz %u peak %g", s, peak (r));
    }
    // changing the seed mid-stream resets cleanly
    FieldEngine e; float v[kNumParams]; defaults (v); v[p_street] = 0.5f; v[p_crowd] = 0.5f;
    e.prepare (48000); e.setParams (v);
    std::vector<float> a (480), b (480);
    bool ok = true;
    for (int i = 0; i < 200; ++i)
    {
        if (i % 20 == 0) v[p_seed] = (float) (1 + i * 13);
        e.setParams (v); e.process (a.data(), b.data(), 480);
        for (int k = 0; k < 480; ++k) if (! std::isfinite (a[(size_t) k]) || ! std::isfinite (b[(size_t) k])) ok = false;
    }
    CHECK (ok, "seed changes keep output finite");
    CHECK (e.masterLevel.load() >= 0.f && e.layerLevel[1].load() > 0.f, "meters update");
}

int main()
{
    std::printf ("Field Recorder engine tests\n");
    testParams();
    testSilenceAndDeterminism();
    std::printf ("layers\n"); testLayers();
    testSpectra();
    testMaster();
    testPresets();
    std::printf ("sample rates\n"); testRatesAndBlocks();
    testFuzz();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
