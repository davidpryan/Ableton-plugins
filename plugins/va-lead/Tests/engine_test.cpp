// Engine tests for VA Lead (no JUCE needed). Exit code 0 = all passed.
#include "Engine/VaEngine.h"
#include "Presets.h"
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace va;

static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

struct Rig
{
    VaEngine e; std::vector<float> p = defaultValues();
    explicit Rig(double sr = 48000.0) { e.prepare(sr, 512); e.setParams(p.data()); e.setTransport(120.0, 0.0, false); }
    void set(const char* id, float v) { int i = paramIndex(id); if (i < 0) { std::printf("unknown param %s\n", id); std::exit(2); } p[(size_t) i] = v; e.setParams(p.data()); }
    void setIdx(int i, float v) { p[(size_t) i] = v; e.setParams(p.data()); }
    void apply() { e.setParams(p.data()); }
    // render `seconds`, returns interleaved mono mix and writes stereo into L/R
    void run(float seconds, std::vector<float>& L, std::vector<float>& R)
    {
        const int total = (int) (seconds * e.samplerate());
        L.assign((size_t) total, 0.f); R.assign((size_t) total, 0.f);
        for (int pos = 0; pos < total; pos += 256) e.render(L.data() + pos, R.data() + pos, std::min(256, total - pos));
    }
};

static bool finite(const std::vector<float>& v, float lim = 4.f) { for (float x : v) if (!std::isfinite(x) || std::fabs(x) > lim) return false; return true; }
static float rms(const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += (double) v[i] * v[i]; return (float) std::sqrt(s / std::max<size_t>(1, b - a)); }

static float estimateFreq(const std::vector<float>& x, float sr, size_t from, size_t len)
{
    // interpolated positive-going zero crossings
    double first = -1, last = -1; int count = 0;
    for (size_t i = from + 1; i < from + len; ++i)
        if (x[i - 1] <= 0.f && x[i] > 0.f)
        {
            const double pos = (double) i - 1.0 + (double) (-x[i - 1]) / (double) (x[i] - x[i - 1]);
            if (first < 0) first = pos; last = pos; ++count;
        }
    return count < 2 ? 0.f : (float) ((count - 1) * (double) sr / (last - first));
}

static float bandEnergy(const std::vector<float>& x, size_t from, size_t len, float hz, float sr)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < len; ++i) { const double a = 2.0 * 3.14159265358979 * hz * (double) i / sr; re += x[from + i] * std::cos(a); im += x[from + i] * std::sin(a); }
    return (float) (std::sqrt(re * re + im * im) / (double) len);
}

static void testParams()
{
    const auto& d = paramDefs();
    CHECK((int) d.size() == kNumParams, "param table size");
    std::set<std::string> ids; bool unique = true, inRange = true; int used = 0;
    for (const auto& pd : d)
    {
        if (pd.id.rfind("unused", 0) == 0) continue;
        ++used;
        if (!ids.insert(pd.id).second) { unique = false; std::printf("dup id %s\n", pd.id.c_str()); }
        if (pd.def < pd.lo || pd.def > pd.hi || pd.lo >= pd.hi) { inRange = false; std::printf("bad range %s\n", pd.id.c_str()); }
        if (pd.kind == kChoice && (int) pd.choices.size() != (int) pd.hi + 1) { inRange = false; std::printf("choice count %s\n", pd.id.c_str()); }
    }
    CHECK(unique, "param ids unique"); CHECK(inRange, "param ranges valid");
    CHECK(used > 250, "param count");
    CHECK(paramIndex("a1_wave") == oscP(0, O_WAVE), "index a1_wave");
    CHECK(paramIndex("mm12_via") == modP(11, M_VIA), "index mm12_via");
    CHECK(paramIndex("cp_makeup") == X_CP_MAKEUP, "index cp_makeup");
    CHECK(paramIndex("st16_gate") == laneP(LN_GATE, 15), "index st16_gate");
    CHECK(paramIndex("nope") == -1, "unknown id");
}

static void testBasicNote()
{
    Rig r;
    std::vector<float> L, R;
    r.set("amp_a", 1.f); r.set("amp_r", 80.f);
    r.e.noteOn(69, 0.9f);
    r.run(0.5f, L, R);
    CHECK(finite(L) && finite(R), "note output finite");
    CHECK(rms(L, 10000, 20000) > 0.02f, "note audible");
    const float f = estimateFreq(L, 48000.f, 12000, 9000);
    CHECK(std::fabs(f - 440.f) < 3.f, "A4 pitch ~440");
    r.e.noteOff(69);
    r.run(0.6f, L, R);
    CHECK(rms(L, 30000 - 4000, 28000) < 1e-3f, "note decays to silence after release");
    CHECK(r.e.activeVoices() == 0, "voice freed");
}

static void testWaves()
{
    for (int w = 0; w < W_COUNT; ++w)
    {
        Rig r; std::vector<float> L, R;
        r.set("a1_wave", (float) w); r.e.noteOn(57, 1.f);
        r.run(0.3f, L, R);
        CHECK(finite(L) && finite(R), "wave finite");
        CHECK(rms(L, 5000, 10000) > 0.01f, "wave audible");
    }
    // pitch tracking octaves / semis
    Rig r; std::vector<float> L, R;
    r.set("a1_oct", 1.f); r.set("a1_semi", 7.f); r.e.noteOn(60, 1.f); r.run(0.3f, L, R);
    const float expect = 261.63f * 2.f * std::pow(2.f, 7.f / 12.f);
    CHECK(std::fabs(estimateFreq(L, 48000.f, 8000, 6000) - expect) < expect * 0.02f, "octave+semi tuning");
}

static void testUnison()
{
    Rig r; std::vector<float> L, R;
    r.set("a1_uni", 8.f); r.set("a1_det", 0.6f); r.set("a1_spread", 1.f); r.e.noteOn(48, 1.f); r.run(0.4f, L, R);
    CHECK(finite(L) && finite(R), "unison finite");
    double diff = 0; for (size_t i = 8000; i < L.size(); ++i) diff += std::fabs(L[i] - R[i]);
    CHECK(diff > 1.0, "unison is stereo wide");
    CHECK(rms(L, 8000, 18000) < 1.2f, "unison level sane");
}

static void testFilters()
{
    for (int t = 0; t < 10; ++t)
    {
        Rig r; std::vector<float> L, R;
        r.set("f1_type", (float) t); r.set("f1_cut", 800.f); r.set("f1_res", 0.7f); r.set("f1_drive", 0.4f);
        r.e.noteOn(45, 1.f); r.run(0.4f, L, R);
        CHECK(finite(L) && finite(R), "filter type finite");
        CHECK(rms(L, 8000, 16000) > 0.0005f, "filter type passes signal");
    }
    // low-pass really attenuates highs
    Rig a, b; std::vector<float> La, Ra, Lb, Rb;
    a.set("f1_cut", 20000.f); a.set("f1_type", FT_LP24); a.e.noteOn(45, 1.f); a.run(0.4f, La, Ra);
    b.set("f1_cut", 300.f); b.set("f1_type", FT_LP24); b.e.noteOn(45, 1.f); b.run(0.4f, Lb, Rb);
    const float ha = bandEnergy(La, 8000, 8192, 4400.f, 48000.f), hb = bandEnergy(Lb, 8000, 8192, 4400.f, 48000.f);
    CHECK(hb < ha * 0.1f, "LP24 attenuates highs");
    // high resonance stays bounded
    Rig c; std::vector<float> Lc, Rc; c.set("f1_res", 1.f); c.set("f1_cut", 2000.f); c.set("f1_type", FT_LADDER); c.e.noteOn(60, 1.f); c.run(0.5f, Lc, Rc);
    CHECK(finite(Lc), "ladder max resonance bounded");
    // filter envelope opens the cutoff
    Rig d; std::vector<float> Ld, Rd; d.set("f1_cut", 200.f); d.set("f1_env", 1.f); d.set("m1_a", 0.f); d.set("m1_d", 2000.f); d.set("m1_s", 0.f);
    d.e.noteOn(45, 1.f); d.run(0.5f, Ld, Rd);
    CHECK(bandEnergy(Ld, 500, 2048, 3000.f, 48000.f) > bandEnergy(Ld, 20000, 2048, 3000.f, 48000.f), "filter envelope sweeps down");
}

static void testCrossMod()
{
    for (int m = 1; m <= 4; ++m)
    {
        Rig r; std::vector<float> L, R;
        r.set("a2_lvl", 0.5f); r.set("a2_oct", 1.f); r.set("pa_xmode", (float) m); r.set("pa_xamt", 0.7f);
        r.e.noteOn(48, 1.f); r.run(0.4f, L, R);
        CHECK(finite(L) && finite(R), "cross mod finite");
        CHECK(rms(L, 8000, 16000) > 0.002f, "cross mod audible");
    }
    // part B with split routing and filters
    Rig r; std::vector<float> L, R;
    r.set("pb_vol", 1.f); r.set("b1_lvl", 0.7f); r.set("b1_wave", W_PULSE); r.set("f2_type", FT_HP12); r.set("f2_cut", 3000.f); r.e.noteOn(50, 1.f); r.run(0.3f, L, R);
    CHECK(finite(L) && rms(L, 5000, 12000) > 0.005f, "part B audible");
    for (int rt = 0; rt < 4; ++rt) { Rig q; std::vector<float> l, rr; q.set("filtroute", (float) rt); q.set("pb_vol", 1.f); q.set("b1_lvl", 0.6f); q.e.noteOn(55, 1.f); q.run(0.2f, l, rr); CHECK(finite(l) && finite(rr), "routing finite"); }
}

static void testModMatrix()
{
    Rig r; std::vector<float> L, R;
    r.set("f1_cut", 600.f); r.set("l1_rate", 4.f); r.set("mm1_src", MS_LFO1); r.set("mm1_dst", MD_CUT1); r.set("mm1_amt", 0.8f);
    r.e.noteOn(45, 1.f); r.run(1.0f, L, R);
    CHECK(finite(L), "mod matrix finite");
    // loudness fluctuates with cutoff sweep
    float lo = 1e9f, hi = 0.f;
    for (size_t i = 4000; i + 2000 < L.size(); i += 2000) { const float e = rms(L, i, i + 2000); lo = std::min(lo, e); hi = std::max(hi, e); }
    CHECK(hi > lo * 1.3f, "LFO modulates cutoff");
    // pitch vibrato changes frequency estimate over time and velocity via mod works
    Rig q; std::vector<float> l, rr; q.set("mm1_src", MS_VEL); q.set("mm1_dst", MD_AMP); q.set("mm1_amt", -0.9f); q.e.noteOn(60, 1.f); q.run(0.2f, l, rr);
    CHECK(rms(l, 5000, 9000) < 0.05f, "velocity->amp negative amount attenuates");
    // via scaling: mod wheel at 0 mutes the modulation
    Rig w; std::vector<float> lw, rw; w.set("mm1_src", MS_CONST); w.set("mm1_dst", MD_AMP); w.set("mm1_amt", -1.f); w.set("mm1_via", MS_MODWHEEL);
    w.e.noteOn(60, 1.f); w.run(0.2f, lw, rw);
    CHECK(rms(lw, 5000, 9000) > 0.02f, "via source at zero disables slot");
}

static void testVoiceModes()
{
    {
        Rig r; std::vector<float> L, R; r.set("voices", 4.f);
        for (int n = 60; n < 72; ++n) r.e.noteOn(n, 0.8f);
        r.run(0.2f, L, R);
        CHECK(r.e.activeVoices() <= 4, "voice limit respected");
        CHECK(finite(L) && finite(R), "voice stealing finite");
    }
    {
        Rig r; std::vector<float> L, R; r.set("mode", VM_MONO); r.e.noteOn(60, 1.f); r.e.noteOn(64, 1.f); r.e.noteOn(67, 1.f); r.run(0.2f, L, R);
        CHECK(r.e.activeVoices() == 1, "mono = one voice");
        r.e.noteOff(67); r.run(0.2f, L, R);
        CHECK(std::fabs(estimateFreq(L, 48000.f, 4000, 3000) - 329.63f) < 6.f, "mono falls back to previous held note");
    }
    {
        Rig r; std::vector<float> L, R; r.set("mode", VM_LEGATO); r.set("porta", 300.f); r.e.noteOn(48, 1.f); r.run(0.2f, L, R); r.e.noteOn(60, 1.f); r.run(0.08f, L, R);
        const float mid = estimateFreq(L, 48000.f, 600, 2400);
        CHECK(mid > 120.f && mid < 260.f, "portamento glides between notes");
    }
    {
        Rig r; std::vector<float> L, R; r.set("amp_r", 50.f); r.e.setSustainPedal(true); r.e.noteOn(60, 1.f); r.run(0.1f, L, R); r.e.noteOff(60); r.run(0.3f, L, R);
        CHECK(r.e.activeVoices() == 1, "sustain pedal holds note");
        r.e.setSustainPedal(false); r.run(0.6f, L, R); CHECK(r.e.activeVoices() == 0, "sustain release frees voice");
    }
}

static void testRetriggerNoClick()
{
    // mono retrigger of a sounding voice must not jump the oscillator phase (a step = click)
    Rig r; std::vector<float> L, R;
    r.set("mode", VM_MONO); r.set("a1_wave", W_SINE); r.set("a1_retrig", R_RETRIG); r.set("a1_phase", 90.f);
    r.e.noteOn(60, 1.f); r.run(0.25f, L, R);
    float steady = 0.f; for (size_t i = L.size() - 4000; i < L.size(); ++i) steady = std::max(steady, std::fabs(L[i] - L[i - 1]));
    r.e.noteOn(60, 1.f);
    std::vector<float> l2((size_t) 256), r2((size_t) 256);
    r.e.render(l2.data(), r2.data(), 256);
    float jump = std::fabs(l2[0] - L.back());
    for (size_t i = 1; i < 256; ++i) jump = std::max(jump, std::fabs(l2[i] - l2[i - 1]));
    CHECK(jump < steady * 2.f + 1e-4f, "mono retrigger does not click");
}

static void testArpHoldStopsWithTransport()
{
    Rig r; std::vector<float> L, R;
    r.set("arp_on", 1.f); r.set("arp_hold", 1.f); r.set("amp_r", 5.f);
    r.e.setTransport(120.0, 0.0, true);
    r.e.noteOn(60, 1.f); r.e.noteOff(60);
    r.run(0.5f, L, R);
    CHECK(rms(L, 0, L.size()) > 0.001f, "held arp plays while transport runs");
    r.e.setTransport(120.0, 1.0, false);
    r.run(0.5f, L, R);
    CHECK(r.e.activeVoices() == 0 && rms(L, 12000, L.size()) < 1e-4f, "held arp stops with the transport");
}

static void testArp()
{
    Rig r; std::vector<float> L, R;
    r.set("arp_on", 1.f); r.set("arp_rate", 5.f); /* 1/16 */ r.set("arp_mode", AM_UP); r.set("arp_gate", 0.5f); r.set("amp_r", 5.f);
    r.e.setTransport(120.0, 0.0, false);
    r.e.noteOn(60, 1.f); r.e.noteOn(64, 1.f); r.e.noteOn(67, 1.f);
    // at 120 bpm a 1/16 is 125 ms: in 2 s we expect 16 triggers
    int triggers = 0, lastActive = 0; std::set<int> seen;
    const int total = 96000;
    std::vector<float> l((size_t) total), rr((size_t) total);
    for (int pos = 0; pos < total; pos += 16)
    {
        r.e.render(l.data() + pos, rr.data() + pos, 16);
        const int a = r.e.activeVoices();
        if (a > 0 && lastActive == 0) ++triggers;
        lastActive = a;
    }
    CHECK(triggers >= 14 && triggers <= 17, "arp trigger rate matches tempo");
    CHECK(finite(l), "arp output finite");
    // pattern lanes: turning every other step off halves the triggers
    Rig q; q.set("arp_on", 1.f); q.set("arp_rate", 5.f); q.set("arp_gate", 0.4f); q.set("amp_r", 5.f);
    for (int s = 1; s < 16; s += 2) q.set(("st" + std::to_string(s + 1) + "_on").c_str(), 0.f);
    q.e.noteOn(60, 1.f); triggers = 0; lastActive = 0;
    for (int pos = 0; pos < total; pos += 16)
    {
        q.e.render(l.data() + pos, rr.data() + pos, 16);
        const int a = q.e.activeVoices(); if (a > 0 && lastActive == 0) ++triggers; lastActive = a;
    }
    CHECK(triggers >= 7 && triggers <= 9, "pattern rests silence steps");
    // all modes run, with hold
    for (int m = 0; m < 8; ++m)
    {
        Rig z; z.set("arp_on", 1.f); z.set("arp_mode", (float) m); z.set("arp_oct", 3.f); z.set("arp_hold", 1.f); z.set("arp_swing", 0.4f);
        z.e.setTransport(140.0, 0.0, true);
        z.e.noteOn(48, 1.f); z.e.noteOn(55, 0.7f); z.e.noteOn(63, 0.9f); z.e.noteOff(48); z.e.noteOff(55); z.e.noteOff(63);
        std::vector<float> a((size_t) 48000), b((size_t) 48000);
        for (int pos = 0; pos < 48000; pos += 128) z.e.render(a.data() + pos, b.data() + pos, 128);
        CHECK(finite(a) && rms(a, 8000, 40000) > 0.001f, "arp mode plays (with hold)");
    }
}

static void testFx()
{
    const char* ons[] = { "dist_on", "ph_on", "ch_on", "eq_on", "dl_on", "rv_on", "cp_on" };
    for (const char* on : ons)
    {
        Rig r; std::vector<float> L, R; r.set(on, 1.f); r.e.noteOn(55, 1.f); r.run(0.5f, L, R);
        CHECK(finite(L) && finite(R), on);
        CHECK(rms(L, 8000, 20000) > 0.003f, "fx passes signal");
    }
    for (int t = 0; t < 5; ++t) { Rig r; std::vector<float> L, R; r.set("dist_on", 1.f); r.set("dist_type", (float) t); r.set("dist_drive", 1.f); r.set("dist_mix", 1.f); r.e.noteOn(55, 1.f); r.run(0.3f, L, R); CHECK(finite(L) && finite(R) && rms(L, 5000, 12000) > 0.001f, "distortion type"); }
    for (int m = 0; m < 4; ++m) { Rig r; std::vector<float> L, R; r.set("ch_on", 1.f); r.set("ch_mode", (float) m); r.e.noteOn(55, 1.f); r.run(0.4f, L, R); CHECK(finite(L) && finite(R), "chorus mode"); }
    {
        // reverb tail rings after the note ends; delay produces an echo
        Rig r; std::vector<float> L, R; r.set("rv_on", 1.f); r.set("rv_mix", 0.5f); r.set("rv_size", 0.6f); r.set("amp_r", 5.f); r.e.noteOn(60, 1.f); r.run(0.2f, L, R); r.e.noteOff(60); r.run(0.6f, L, R);
        CHECK(rms(L, 20000, 28000) > 1e-4f, "reverb tail");
        Rig d; std::vector<float> Ld, Rd; d.set("dl_on", 1.f); d.set("dl_syncl", 0.f); d.set("dl_syncr", 0.f); d.set("dl_timel", 250.f); d.set("dl_timer", 250.f); d.set("dl_ping", 0.f); d.set("dl_mix", 0.8f);
        d.set("amp_r", 5.f); d.set("amp_s", 1.f); d.e.noteOn(60, 1.f); d.run(0.1f, Ld, Rd); d.e.noteOff(60); d.run(0.6f, Ld, Rd);
        CHECK(rms(Ld, 16000, 22000) > 1e-3f, "delay echo after note off");
    }
    {
        Rig r; std::vector<float> L, R; r.set("cp_on", 1.f); r.set("cp_thr", -30.f); r.set("cp_ratio", 10.f); r.e.noteOn(55, 1.f); r.run(0.5f, L, R);
        CHECK(r.e.gainReduction() > 1.f, "compressor reduces gain");
    }
    {
        Rig r; std::vector<float> L, R; r.set("eq_on", 1.f); r.set("eq_low", 12.f); r.set("eq_high", -12.f); r.e.noteOn(40, 1.f); r.run(0.3f, L, R); CHECK(finite(L), "eq finite");
    }
}

static void testPresets()
{
    const auto& ps = presets();
    CHECK(ps.size() >= 60, "at least 60 factory presets");
    std::set<std::string> names; std::set<std::string> cats;
    for (const auto& pr : ps)
    {
        CHECK(names.insert(pr.name).second, "preset names unique");
        cats.insert(pr.category);
        Rig r; std::vector<float> L, R;
        auto v = presetValues(pr);
        r.p = v; r.apply();
        r.e.setTransport(120.0, 0.0, false);
        r.e.noteOn(48, 0.9f); r.e.noteOn(55, 0.8f); r.e.noteOn(60, 0.8f);
        r.run(1.5f, L, R);
        if (!finite(L, 3.f) || !finite(R, 3.f)) { std::printf("  preset not finite: %s\n", pr.name.c_str()); CHECK(false, "preset finite"); }
        float e = 0.f;
        for (size_t a = 2000; a + 4000 < L.size(); a += 2000) e = std::max(e, std::max(rms(L, a, a + 4000), rms(R, a, a + 4000)));
        if (!(e > 0.004f)) { std::printf("  preset too quiet: %s (%f)\n", pr.name.c_str(), e); CHECK(false, "preset audible"); }
        if (e > 0.9f) { std::printf("  preset too loud: %s (%f)\n", pr.name.c_str(), e); CHECK(false, "preset level"); }
    }
    CHECK(cats.size() >= 7, "preset categories");
}

static void testFuzz()
{
    std::srand(7);
    auto rnd = [] { return (float) std::rand() / (float) RAND_MAX; };
    for (int round = 0; round < 24; ++round)
    {
        Rig r(round % 3 == 0 ? 44100.0 : (round % 3 == 1 ? 48000.0 : 96000.0));
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& d = paramDefs()[(size_t) i];
            if (d.id.rfind("unused", 0) == 0) continue;
            float v = d.lo + rnd() * (d.hi - d.lo);
            if (d.kind != kFloat) v = std::round(v);
            r.p[(size_t) i] = v;
        }
        r.p[G_GAIN] = 0.7f; r.apply();
        r.e.setTransport(60.0 + rnd() * 120.0, 0.0, round & 1);
        std::vector<float> L((size_t) 4096), R((size_t) 4096);
        bool ok = true;
        for (int blk = 0; blk < 60; ++blk)
        {
            if (rnd() < 0.3f) r.e.noteOn(24 + std::rand() % 80, rnd());
            if (rnd() < 0.2f) r.e.noteOff(24 + std::rand() % 80);
            if (rnd() < 0.05f) r.e.setSustainPedal(rnd() < 0.5f);
            r.e.setModWheel(rnd()); r.e.setPitchBend(rnd() * 2.f - 1.f); r.e.setAftertouch(rnd());
            if (rnd() < 0.1f) { int i = std::rand() % kNumParams; const auto& d = paramDefs()[(size_t) i]; if (d.id.rfind("unused", 0) != 0) { r.p[(size_t) i] = d.lo + rnd() * (d.hi - d.lo); if (d.kind != kFloat) r.p[(size_t) i] = std::round(r.p[(size_t) i]); r.apply(); } }
            const int n = 1 + std::rand() % 1024;
            r.e.render(L.data(), R.data(), n);
            for (int i = 0; i < n; ++i) if (!std::isfinite(L[(size_t) i]) || !std::isfinite(R[(size_t) i]) || std::fabs(L[(size_t) i]) > 1.2f || std::fabs(R[(size_t) i]) > 1.2f) ok = false;
        }
        CHECK(ok, "fuzz: output finite and limited");
    }
}

static void testSampleRates()
{
    for (double sr : { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Rig r(sr); std::vector<float> L, R; r.set("a1_uni", 5.f); r.set("f1_type", FT_LADDER); r.set("rv_on", 1.f); r.set("dl_on", 1.f);
        r.e.noteOn(64, 1.f); r.run(0.3f, L, R);
        CHECK(finite(L) && finite(R) && rms(L, (size_t) (sr * 0.1), (size_t) (sr * 0.25)) > 0.003f, "sample rate sweep");
    }
}

int main()
{
    testParams(); testBasicNote(); testWaves(); testUnison(); testFilters(); testCrossMod(); testModMatrix(); testVoiceModes(); testRetriggerNoClick(); testArpHoldStopsWithTransport(); testArp(); testFx(); testPresets(); testSampleRates(); testFuzz();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
