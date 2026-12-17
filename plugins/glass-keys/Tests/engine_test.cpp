// Glass Keys - engine tests (no JUCE).
#include "../Source/DSP/FmEngine.h"
#include "../Source/DSP/Dx7Import.h"
#include "../Source/Presets.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

using namespace gk;
static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const Preset& byName (const char* n)
{
    for (const auto& p : factoryPresets()) if (p.name == n) return p;
    std::printf ("missing preset %s\n", n); std::exit (2);
}
static const Patch& initPatch() { return byName ("Init (Simple Bell)").patch; }


// ---- DX7 test helpers: build VCED / VMEM data from a DxVoice the way a DX7 would send it ----
static void toVced (const DxVoice& v, uint8_t* d)
{
    for (int k = 0; k < 6; ++k)
    {
        const DxOp& o = v.op[5 - k]; uint8_t* s = d + k * 21;
        for (int i = 0; i < 4; ++i) { s[i] = (uint8_t) o.r[i]; s[4 + i] = (uint8_t) o.l[i]; }
        s[8] = (uint8_t) o.bp; s[9] = (uint8_t) o.ld; s[10] = (uint8_t) o.rd; s[11] = (uint8_t) o.lc; s[12] = (uint8_t) o.rc; s[13] = (uint8_t) o.rs;
        s[14] = (uint8_t) o.ams; s[15] = (uint8_t) o.kvs; s[16] = (uint8_t) o.ol; s[17] = (uint8_t) o.mode; s[18] = (uint8_t) o.fc; s[19] = (uint8_t) o.ff; s[20] = (uint8_t) o.det;
    }
    for (int i = 0; i < 4; ++i) { d[126 + i] = (uint8_t) v.pr[i]; d[130 + i] = (uint8_t) v.pl[i]; }
    d[134] = (uint8_t) v.alg; d[135] = (uint8_t) v.fb; d[136] = (uint8_t) v.oks; d[137] = (uint8_t) v.lfs; d[138] = (uint8_t) v.lfd; d[139] = (uint8_t) v.lpmd;
    d[140] = (uint8_t) v.lamd; d[141] = (uint8_t) v.lks; d[142] = (uint8_t) v.lfw; d[143] = (uint8_t) v.lpms; d[144] = (uint8_t) v.trnsp;
    for (int i = 0; i < 10; ++i) d[145 + i] = i < (int) v.name.size() ? (uint8_t) v.name[(size_t) i] : (uint8_t) ' ';
}
static void toVmem (const DxVoice& v, uint8_t* d)
{
    for (int k = 0; k < 6; ++k)
    {
        const DxOp& o = v.op[5 - k]; uint8_t* s = d + k * 17;
        for (int i = 0; i < 4; ++i) { s[i] = (uint8_t) o.r[i]; s[4 + i] = (uint8_t) o.l[i]; }
        s[8] = (uint8_t) o.bp; s[9] = (uint8_t) o.ld; s[10] = (uint8_t) o.rd;
        s[11] = (uint8_t) (o.lc | (o.rc << 2)); s[12] = (uint8_t) (o.rs | (o.det << 3)); s[13] = (uint8_t) (o.ams | (o.kvs << 2));
        s[14] = (uint8_t) o.ol; s[15] = (uint8_t) (o.mode | (o.fc << 1)); s[16] = (uint8_t) o.ff;
    }
    for (int i = 0; i < 4; ++i) { d[102 + i] = (uint8_t) v.pr[i]; d[106 + i] = (uint8_t) v.pl[i]; }
    d[110] = (uint8_t) v.alg; d[111] = (uint8_t) (v.fb | (v.oks << 3)); d[112] = (uint8_t) v.lfs; d[113] = (uint8_t) v.lfd; d[114] = (uint8_t) v.lpmd; d[115] = (uint8_t) v.lamd;
    d[116] = (uint8_t) (v.lks | (v.lfw << 1) | (v.lpms << 4)); d[117] = (uint8_t) v.trnsp;
    for (int i = 0; i < 10; ++i) d[118 + i] = i < (int) v.name.size() ? (uint8_t) v.name[(size_t) i] : (uint8_t) ' ';
}
static uint8_t dxChecksum (const uint8_t* d, size_t n) { int s = 0; for (size_t i = 0; i < n; ++i) s += d[i]; return (uint8_t) ((-s) & 0x7f); }
static std::vector<uint8_t> sysexSingle (const DxVoice& v, bool badSum = false)
{
    std::vector<uint8_t> m { 0xF0, 0x43, 0x00, 0x00, 0x01, 0x1B }; m.resize (6 + 155);
    toVced (v, m.data() + 6);
    m.push_back ((uint8_t) (dxChecksum (m.data() + 6, 155) ^ (badSum ? 1 : 0))); m.push_back (0xF7); return m;
}
static std::vector<uint8_t> sysexBank (const std::vector<DxVoice>& vs, bool badSum = false)
{
    std::vector<uint8_t> m { 0xF0, 0x43, 0x00, 0x09, 0x20, 0x00 }; m.resize (6 + 4096);
    for (size_t i = 0; i < 32; ++i) toVmem (vs[i % vs.size()], m.data() + 6 + i * 128);
    m.push_back ((uint8_t) (dxChecksum (m.data() + 6, 4096) ^ (badSum ? 1 : 0))); m.push_back (0xF7); return m;
}
static DxVoice sampleDxVoice (int alg, const char* name)
{
    DxVoice v; v.name = name; v.alg = alg; v.fb = 5; v.lfs = 35; v.lfd = 20; v.lpmd = 30; v.lamd = 40; v.lfw = 4; v.lpms = 3; v.trnsp = 24;
    for (int i = 0; i < 4; ++i) { v.pr[i] = 99; v.pl[i] = 50; }
    for (int o = 0; o < 6; ++o)
    {
        DxOp& x = v.op[o];
        x.r[0] = 95 - o; x.r[1] = 50 + o * 3; x.r[2] = 35; x.r[3] = 40; x.l[0] = 99; x.l[1] = 90 - o * 5; x.l[2] = 0; x.l[3] = 0;
        x.ol = 99 - o * 6; x.mode = 0; x.fc = o + 1; x.ff = (o * 13) % 100; x.det = 7 + (o % 3) - 1; x.ams = o % 4; x.kvs = o + 1; x.bp = 39;
    }
    v.op[2].mode = 1; v.op[2].fc = 6; v.op[2].ff = 50;
    return v;
}

struct Result { float peak = 0, rms = 0, diffRms = 0; bool finite = true; int tailVoices = 0; };

static Result renderNote (const Patch& p, int note, float vel, double holdSec, double totalSec, double sr = 48000.0)
{
    Engine e; e.prepare (sr);
    std::vector<float> L (256), R (256);
    Result r; double sum = 0, dsum = 0; long n = 0; float prev = 0;
    const long total = (long) (totalSec * sr), hold = (long) (holdSec * sr);
    long pos = 0; bool on = false, off = false;
    while (pos < total)
    {
        if (!on) { e.noteOn (note, vel, p); on = true; }
        if (!off && pos >= hold) { e.noteOff (note); off = true; }
        e.render (p, L.data(), R.data(), 256);
        for (int i = 0; i < 256; ++i)
        {
            const float x = std::fabs (L[(size_t) i]) > std::fabs (R[(size_t) i]) ? L[(size_t) i] : R[(size_t) i];
            if (!std::isfinite (x) || !std::isfinite (R[(size_t) i])) r.finite = false;
            r.peak = std::max (r.peak, std::fabs (x));
            sum += x * x; dsum += (x - prev) * (x - prev); prev = x; ++n;
        }
        pos += 256;
    }
    r.rms = (float) std::sqrt (sum / (double) n); r.diffRms = (float) std::sqrt (dsum / (double) n);
    r.tailVoices = e.activeVoices();
    return r;
}

int main()
{
    const auto& presets = factoryPresets();
    std::printf ("%zu factory presets, %d parameters\n", presets.size(), kNumParams);
    CHECK (presets.size() >= 30, "need at least 30 presets");

    // 1. every preset: finite, audible, bounded, and every voice eventually dies
    for (const auto& pr : presets)
        for (int note : { 36, 60, 96 })
        {
            const auto r = renderNote (pr.patch, note, 0.8f, 1.0, 3.0);
            CHECK (r.finite, "%s note %d not finite", pr.name.c_str(), note);
            CHECK (r.peak > 0.005f, "%s note %d silent (peak %g)", pr.name.c_str(), note, (double) r.peak);
            CHECK (r.peak < 1.6f, "%s note %d too loud (peak %g)", pr.name.c_str(), note, (double) r.peak);
        }
    for (const auto& pr : presets)
    {
        const auto r = renderNote (pr.patch, 60, 0.8f, 0.5, 40.0, 24000.0);
        CHECK (r.tailVoices == 0, "%s voice never finished after release", pr.name.c_str());
    }

    // 2. brightness macro raises high-frequency content
    {
        Patch lo = presets[0].patch, hi = presets[0].patch;
        lo.g (Bright) = 0.1f; hi.g (Bright) = 0.9f;
        const auto a = renderNote (lo, 60, 0.8f, 1.0, 1.5), b = renderNote (hi, 60, 0.8f, 1.0, 1.5);
        std::printf ("brightness: diff/rms low %.3f high %.3f\n", (double) (a.diffRms / a.rms), (double) (b.diffRms / b.rms));
        CHECK (b.diffRms / b.rms > a.diffRms / a.rms * 1.2f, "Brightness macro does not brighten");
    }
    // 3. decay macro lengthens tails
    {
        Patch s = presets[0].patch, l = presets[0].patch;
        s.g (Decay) = 0.1f; l.g (Decay) = 0.9f;
        const auto a = renderNote (s, 60, 0.8f, 0.2, 3.0), b = renderNote (l, 60, 0.8f, 0.2, 3.0);
        CHECK (b.rms > a.rms * 1.5f, "Decay macro does not lengthen tails (%g vs %g)", (double) a.rms, (double) b.rms);
    }
    // 4. velocity changes level
    {
        const auto a = renderNote (byName ("Glass Pluck").patch, 60, 0.3f, 0.5, 1.0), b = renderNote (byName ("Glass Pluck").patch, 60, 1.0f, 0.5, 1.0);
        CHECK (b.rms > a.rms, "velocity has no effect");
    }
    // 5. algorithm sanity: every algorithm and every waveform stays finite and audible
    for (int a = 0; a < kNumAlgos; ++a)
        for (int w = 0; w < 8; ++w)
        {
            Patch p = initPatch();
            p.g (Algo) = (float) a; p.g (Feedback) = 0.8f;
            for (int o = 0; o < 4; ++o) { p.op (o, OLevel) = 0.9f; p.op (o, OWave) = (float) w; p.op (o, OS) = 0.8f; }
            const auto r = renderNote (p, 60, 1.f, 0.5, 1.0);
            CHECK (r.finite && r.peak > 0.01f && r.peak < 2.5f, "algo %d wave %d bad (peak %g)", a, w, (double) r.peak);
        }
    // 6. polyphony cap and stealing
    {
        Engine e; e.prepare (48000); Patch p = byName ("Ice Choir").patch; std::vector<float> L (512), R (512);
        for (int n = 0; n < 24; ++n) e.noteOn (40 + n, 0.8f, p);
        e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == kMaxVoices, "expected %d voices, got %d", kMaxVoices, e.activeVoices());
        e.allNotesOff (true);
        CHECK (e.activeVoices() == 0, "panic did not clear voices");
    }
    // 7. mono legato keeps one voice
    {
        Engine e; e.prepare (48000); Patch p = initPatch(); p.g (Mono) = 1.f; p.g (Glide) = 0.05f;
        std::vector<float> L (512), R (512);
        e.noteOn (60, 0.8f, p); e.noteOn (64, 0.8f, p); e.noteOn (67, 0.8f, p);
        e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 1, "mono mode should use one voice, got %d", e.activeVoices());
        e.noteOff (67); e.noteOff (64); e.noteOff (60);
        for (int i = 0; i < 200; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 0, "mono voice did not release");
    }
    // 8. sustain pedal holds notes
    {
        Engine e; e.prepare (48000); Patch p = byName ("Mellow Rhodes").patch; std::vector<float> L (512), R (512);
        e.sustain (true); e.noteOn (60, 0.8f, p); e.noteOff (60);
        for (int i = 0; i < 200; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 1, "sustain pedal should hold the note");
        e.sustain (false);
        for (int i = 0; i < 400; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 0, "note should end after pedal release");
    }
    // 8b. notes held when Mono is switched on still get released (no stuck voices)
    {
        Engine e; e.prepare (48000); Patch p = byName ("Mellow Rhodes").patch; p.g (Mono) = 0.f; std::vector<float> L (512), R (512);
        e.noteOn (60, 0.8f, p); e.noteOn (64, 0.8f, p); e.noteOn (67, 0.8f, p);
        e.render (p, L.data(), R.data(), 512);
        p.g (Mono) = 1.f;
        e.noteOn (72, 0.8f, p);
        e.noteOff (60); e.noteOff (64); e.noteOff (67); e.noteOff (72);
        for (int i = 0; i < 400; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 0, "voices stuck after switching to mono: %d", e.activeVoices());
    }
    // 8c. mono legato note played while the pedal holds a released note survives pedal-up
    {
        Engine e; e.prepare (48000); Patch p = byName ("Mellow Rhodes").patch; p.g (Mono) = 1.f; std::vector<float> L (512), R (512);
        e.sustain (true); e.noteOn (60, 0.8f, p); e.noteOff (60);
        e.render (p, L.data(), R.data(), 512);
        e.noteOn (62, 0.8f, p);                 // key held
        e.sustain (false);
        for (int i = 0; i < 200; ++i) e.render (p, L.data(), R.data(), 512);
        CHECK (e.activeVoices() == 1, "held mono note was cut by pedal release");
    }
    // 9. random parameter stress with random notes at odd block sizes
    {
        std::mt19937 rng (7); std::uniform_real_distribution<float> u (0.f, 1.f);
        Engine e; e.prepare (44100); std::vector<float> L (1024), R (1024);
        bool ok = true; float peak = 0.f;
        for (int iter = 0; iter < 400; ++iter)
        {
            Patch p;
            for (int i = 0; i < kNumParams; ++i) { const auto& s = specs()[(size_t) i]; p.v[(size_t) i] = s.kind == ParamSpec::Float ? s.lo + u (rng) * (s.hi - s.lo) : (float) (int) std::lround (s.lo + u (rng) * (s.hi - s.lo)); }
            for (int k = 0; k < 4; ++k) e.noteOn (24 + (int) (u (rng) * 90), u (rng), p);
            if (u (rng) < 0.3f) e.pitchBend (u (rng) * 2 - 1);
            const int n = 1 + (int) (u (rng) * 1000);
            e.render (p, L.data(), R.data(), n);
            for (int i = 0; i < n; ++i) { if (!std::isfinite (L[(size_t) i]) || !std::isfinite (R[(size_t) i])) ok = false; peak = std::max (peak, std::fabs (L[(size_t) i])); }
            if (u (rng) < 0.3f) e.allNotesOff();
        }
        CHECK (ok, "random stress produced NaN/inf");
        CHECK (peak < 40.f, "random stress peak %g", (double) peak);
    }
    // 10. CPU: 16 voices of a dense patch must run well faster than real time
    {
        Engine e; e.prepare (48000); Patch p = presets[0].patch; p.g (FltType) = 2.f; std::vector<float> L (512), R (512);
        for (int n = 0; n < 16; ++n) e.noteOn (48 + n, 0.8f, p);
        for (int op = 0; op < 4; ++op) { p.op (op, OS) = 1.f; p.op (op, OLevel) = 0.8f; }
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 48000 / 512 * 5; ++i) e.render (p, L.data(), R.data(), 512);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 16 voices, 5 s of audio in %.3f s (%.1f%% of one core)\n", sec, sec / 5.0 * 100.0);
        CHECK (sec < 4.0, "16 voices too slow: %g s for 5 s of audio", sec);
    }
    // 10d. CPU, worst case: 16 voices of a DX algorithm with all six operators busy
    {
        Engine e; e.prepare (48000); Patch p = initPatch(); p.g (Algo) = (float) (kNumClassicAlgos + 0); p.g (FltType) = 2.f; std::vector<float> L (512), R (512);
        for (int op = 0; op < kNumOps; ++op) { p.op (op, OS) = 1.f; p.op (op, OLevel) = 0.8f; }
        for (int n = 0; n < 16; ++n) e.noteOn (48 + n, 0.8f, p);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 48000 / 512 * 5; ++i) e.render (p, L.data(), R.data(), 512);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU (6 operators): 16 voices, 5 s of audio in %.3f s (%.1f%% of one core)\n", sec, sec / 5.0 * 100.0);
        CHECK (sec < 4.0, "16 six-operator voices too slow: %g s for 5 s of audio", sec);
    }
    // 10b. band-limited saw/square: a high note must carry far less alias energy than a naive wave
    {
        Patch p = initPatch();
        p.g (Algo) = 9.f; p.op (0, OWave) = 6.f; p.op (0, OLevel) = 0.5f; p.op (0, OS) = 1.f; p.op (1, OLevel) = 0.f;
        for (int w : { 6, 7 })
        {
            p.op (0, OWave) = (float) w;
            Engine e; e.prepare (48000); std::vector<float> L (4096), R (4096);
            e.noteOn (100, 1.f, p); // ~2.6 kHz fundamental: harmonics above 24 kHz must be absent
            e.render (p, L.data(), R.data(), 4096); e.render (p, L.data(), R.data(), 4096);
            // energy at non-harmonic bins via DFT of the second block: sum power at frequencies midway between harmonics
            const double f0 = 440.0 * std::pow (2.0, (100 - 69) / 12.0);
            double harm = 0, between = 0;
            for (int h = 1; h <= 8; ++h)
                for (int mid = 0; mid < 2; ++mid)
                {
                    const double f = f0 * (h + (mid ? 0.5 : 0.0)); double re = 0, im = 0;
                    for (int i = 0; i < 4096; ++i) { const double ph = 6.283185307179586 * f * i / 48000.0; re += L[(size_t) i] * std::cos (ph); im += L[(size_t) i] * std::sin (ph); }
                    (mid ? between : harm) += re * re + im * im;
                }
            CHECK (between < harm * 1e-3, "wave %d leaks energy between harmonics (%g vs %g)", w, between, harm);
            float pk = 0; for (float x : L) pk = std::max (pk, std::fabs (x));
            std::printf ("wave %d peak %.3f\n", w, (double) pk); CHECK (pk > 0.05f && pk < 1.2f, "wave %d level off (%g)", w, (double) pk);
        }
    }
    // 10c. pitch envelope: first moments are higher in pitch than the settled tail
    {
        Patch p = initPatch(); p.g (Algo) = 9.f; p.op (1, OLevel) = 0.f; p.op (0, OS) = 1.f;
        auto zc = [&] (const Patch& pp, int skipBlocks)
        {
            Engine e; e.prepare (48000); std::vector<float> L (2400), R (2400);
            e.noteOn (60, 1.f, pp);
            for (int i = 0; i < skipBlocks; ++i) e.render (pp, L.data(), R.data(), 2400);
            e.render (pp, L.data(), R.data(), 2400);
            int z = 0; for (int i = 1; i < 2400; ++i) if ((L[(size_t) i - 1] < 0) != (L[(size_t) i] < 0)) ++z;
            return z;
        };
        const int base = zc (p, 0);
        p.g (PEnvAmt) = 12.f; p.g (PEnvTime) = 0.5f;
        const int early = zc (p, 0), late = zc (p, 30);
        std::printf ("pitch env zero crossings: base %d early %d late %d\n", base, early, late);
        CHECK (early > base * 1.5f, "pitch envelope did not raise initial pitch");
        CHECK (std::abs (late - base) <= base / 8 + 2, "pitch envelope did not settle");
    }
    // 11. parameter table integrity
    {
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& s = specs()[(size_t) i];
            CHECK (!s.id.empty() && !s.name.empty(), "param %d has no id/name", i);
            CHECK (s.def >= s.lo && s.def <= s.hi, "param %s default out of range", s.id.c_str());
            for (int j = i + 1; j < kNumParams; ++j) CHECK (s.id != specs()[(size_t) j].id, "duplicate id %s", s.id.c_str());
        }
        for (const auto& pr : presets)
            for (int i = 0; i < kNumParams; ++i)
            { const auto& s = specs()[(size_t) i]; CHECK (pr.patch.v[(size_t) i] >= s.lo - 1e-4f && pr.patch.v[(size_t) i] <= s.hi + 1e-4f, "preset %s param %s out of range (%g)", pr.name.c_str(), s.id.c_str(), (double) pr.patch.v[(size_t) i]); }
    }

    // 11. algorithm tables: classic set is untouched, DX set is well formed
    {
        CHECK (kNumAlgos == 43 && kNumClassicAlgos == 11 && kNumDxAlgos == 32, "algorithm counts");
        CHECK (std::string (algos()[0].name) == "Stack" && std::string (algos()[10].name) == "Cascade" && std::string (algos()[11].name) == "DX 1" && std::string (algos()[42].name) == "DX 32", "algorithm names");
        CHECK (specs()[Algo].choices.size() == (size_t) kNumAlgos && (int) specs()[Algo].def == 5, "algo param choices / default");
        for (int a = 0; a < kNumAlgos; ++a)
        {
            const AlgoDef& d = algos()[a];
            CHECK (d.carrier != 0, "algo %d has no carrier", a);
            CHECK ((d.fbOp < kNumOps) && (d.used >> d.fbOp & 1), "algo %d feedback op not in use", a);
            unsigned reach = d.carrier;
            for (int i = 0; i < kNumOps; ++i)
            {
                CHECK ((d.mod[i] & ((2u << i) - 1u)) == 0, "algo %d: operator %d is modulated by an equal or lower operator", a, i);
                CHECK (d.mod[i] < (1u << kNumOps), "algo %d mod mask out of range", a);
            }
            for (int pass = 0; pass < kNumOps; ++pass) for (int i = 0; i < kNumOps; ++i) if (reach >> i & 1) reach |= d.mod[i];
            CHECK (reach == d.used, "algo %d used mask mismatch", a);
            if (a < kNumClassicAlgos) CHECK ((d.used & 0x30) == 0, "classic algo %d must not use E/F", a);
            else CHECK ((d.used & 0x3f) == 0x3f, "DX algo %d should use all six operators (used 0x%x)", a, d.used);
        }
        // spot-check against the DX chart: alg 1 = [2>1] + [6>5>4>3], carriers 1,3; alg 32 = six carriers; alg 16 = three branches into 1
        const AlgoDef& d1 = algos()[kNumClassicAlgos + 0];
        CHECK (d1.carrier == 0x05 && d1.mod[0] == 0x02 && d1.mod[2] == 0x08 && d1.mod[3] == 0x10 && d1.mod[4] == 0x20 && d1.fbOp == 5, "DX 1 layout");
        CHECK (algos()[kNumClassicAlgos + 31].carrier == 0x3f && algos()[kNumClassicAlgos + 31].mod[0] == 0, "DX 32 layout");
        CHECK (algos()[kNumClassicAlgos + 15].carrier == 0x01 && algos()[kNumClassicAlgos + 15].mod[0] == 0x16, "DX 16 layout");
    }
    // 12. every algorithm (classic and DX) with both sine and non-sine waves, high feedback, six full-level operators
    for (int a = 0; a < kNumAlgos; ++a)
        for (int w : { 0, 6 })
        {
            Patch p = initPatch();
            p.g (Algo) = (float) a; p.g (Feedback) = 1.f; p.g (Bright) = 1.f;
            for (int o = 0; o < kNumOps; ++o) { p.op (o, OLevel) = 1.f; p.op (o, OWave) = (float) w; p.op (o, OS) = 0.8f; p.op (o, OCoarse) = (float) ((o * 5 + a) % 20); }
            for (int note : { 36, 84 })
            {
                const auto r = renderNote (p, note, 1.f, 0.4, 0.8);
                CHECK (r.finite && r.peak > 0.01f && r.peak < 3.5f, "algo %d wave %d note %d bad (peak %g)", a, w, note, (double) r.peak);
            }
        }
    // 13. operators E and F do nothing in the classic algorithms (old patches are unchanged), and everything in DX algorithms
    {
        for (int a : { 0, 5, 8, 10 })
        {
            Patch p = initPatch(); p.g (Algo) = (float) a;
            Patch q = p; q.op (4, OLevel) = 1.f; q.op (5, OLevel) = 1.f; q.op (4, OS) = 1.f; q.op (5, OS) = 1.f;
            Engine e1, e2; e1.prepare (48000); e2.prepare (48000);
            std::vector<float> L1 (512), R1 (512), L2 (512), R2 (512); e1.noteOn (60, 0.8f, p); e2.noteOn (60, 0.8f, q);
            double diff = 0;
            for (int b = 0; b < 8; ++b) { e1.render (p, L1.data(), R1.data(), 512); e2.render (q, L2.data(), R2.data(), 512); for (int i = 0; i < 512; ++i) diff += std::fabs (L1[(size_t) i] - L2[(size_t) i]); }
            CHECK (diff == 0.0, "classic algo %d is affected by operators E/F (diff %g)", a, diff);
        }
        // in DX 32 (six carriers) each operator adds its own partial: silencing any one operator changes the sound
        Patch full = initPatch(); full.g (Algo) = (float) (kNumClassicAlgos + 31);
        for (int o = 0; o < kNumOps; ++o) { full.op (o, OLevel) = 0.5f; full.op (o, OS) = 1.f; full.op (o, OCoarse) = (float) (o * 2); }
        const auto base = renderNote (full, 60, 1.f, 0.5, 0.5);
        for (int o = 0; o < kNumOps; ++o)
        {
            Patch q = full; q.op (o, OLevel) = 0.f;
            const auto r = renderNote (q, 60, 1.f, 0.5, 0.5);
            CHECK (std::fabs (r.rms - base.rms) > 0.002f, "operator %d is inaudible in DX 32 (%g vs %g)", o, (double) r.rms, (double) base.rms);
        }
    }
    // 13b. feedback acts on the operator the algorithm names: DX 1 feeds back op 6 (F), so muting F removes the effect
    {
        Patch p = initPatch(); p.g (Algo) = (float) (kNumClassicAlgos + 0); p.g (Bright) = 0.8f;
        for (int o = 0; o < kNumOps; ++o) { p.op (o, OLevel) = 0.6f; p.op (o, OS) = 1.f; }
        Patch a = p, b = p; a.g (Feedback) = 0.f; b.g (Feedback) = 1.f;
        const auto ra = renderNote (a, 60, 1.f, 0.5, 0.5), rb = renderNote (b, 60, 1.f, 0.5, 0.5);
        CHECK (std::fabs (rb.diffRms / rb.rms - ra.diffRms / ra.rms) > 0.02f * ra.diffRms / ra.rms, "feedback should change DX 1 (%g vs %g)", (double) (ra.diffRms / ra.rms), (double) (rb.diffRms / rb.rms));
        Patch c = a, d = b; c.op (5, OLevel) = 0.f; d.op (5, OLevel) = 0.f;
        const auto rc = renderNote (c, 60, 1.f, 0.5, 0.5), rd = renderNote (d, 60, 1.f, 0.5, 0.5);
        CHECK (std::fabs (rc.rms - rd.rms) < 1e-4f * (1.f + rc.rms), "feedback must be inert when the feedback operator is silent");
    }
    // 13c. transpose shifts pitch
    {
        Patch p = initPatch(); p.g (Algo) = 9.f; p.op (1, OLevel) = 0.f; p.op (0, OS) = 1.f; p.g (FltType) = 0.f;
        auto zc = [&] (const Patch& pp) { Engine e; e.prepare (48000); std::vector<float> L (4800), R (4800); e.noteOn (60, 1.f, pp); e.render (pp, L.data(), R.data(), 4800); e.render (pp, L.data(), R.data(), 4800);
            int z = 0; for (int i = 1; i < 4800; ++i) if ((L[(size_t) i - 1] < 0) != (L[(size_t) i] < 0)) ++z; return z; };
        const int base = zc (p); p.g (Transpose) = 12.f; const int up = zc (p);
        CHECK (up > base * 18 / 10 && up < base * 22 / 10, "transpose +12 should double the pitch (%d vs %d)", base, up);
    }
    // 14. extended ratio table still starts with the original 20 entries
    {
        const float orig[20] = { 0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f, 2.5f, 3.f, 3.5f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f, 10.f, 11.f, 12.f, 14.f, 16.f };
        for (int i = 0; i < 20; ++i) CHECK (ratioTable()[i] == orig[i], "ratio table entry %d changed", i);
        for (int i = 1; i < kNumRatios; ++i) CHECK (ratioTable()[i] > ratioTable()[i - 1], "ratio table not ascending at %d", i);
    }
    // 15. DX7 import: single voice, 32-voice bank, framing and checksum handling
    {
        const DxVoice v = sampleDxVoice (17, "TESTVOICE");
        auto one = importDx7 (sysexSingle (v).data(), 163);
        CHECK (one.error.empty() && one.voices.size() == 1 && one.checksumOk, "single voice import failed: %s", one.error.c_str());
        if (one.voices.size() == 1)
        {
            const DxVoice& g = one.voices[0];
            CHECK (g.name == "TESTVOICE" && g.alg == 17 && g.fb == 5 && g.lfs == 35 && g.lfw == 4 && g.lpms == 3 && g.trnsp == 24, "single voice globals");
            for (int o = 0; o < 6; ++o)
            {
                CHECK (g.op[o].ol == v.op[o].ol && g.op[o].fc == v.op[o].fc && g.op[o].ff == v.op[o].ff && g.op[o].det == v.op[o].det && g.op[o].mode == v.op[o].mode, "single op %d tuning", o);
                CHECK (g.op[o].ams == v.op[o].ams && g.op[o].kvs == v.op[o].kvs && g.op[o].r[0] == v.op[o].r[0] && g.op[o].l[1] == v.op[o].l[1], "single op %d env/sens", o);
            }
        }
        std::vector<DxVoice> vs; for (int i = 0; i < 32; ++i) { vs.push_back (sampleDxVoice (i, ("VOICE" + std::to_string (i)).c_str())); vs.back().fb = i % 8; }
        auto bank = importDx7 (sysexBank (vs).data(), 4104);
        CHECK (bank.error.empty() && bank.voices.size() == 32 && bank.checksumOk, "bank import failed: %s", bank.error.c_str());
        for (size_t i = 0; i < bank.voices.size(); ++i)
        {
            const DxVoice &g = bank.voices[i], &w = vs[i];
            CHECK (g.name == w.name && g.alg == w.alg && g.fb == w.fb && g.lfd == w.lfd && g.lpmd == w.lpmd && g.lamd == w.lamd, "bank voice %zu globals", i);
            for (int o = 0; o < 6; ++o)
                CHECK (g.op[o].ol == w.op[o].ol && g.op[o].fc == w.op[o].fc && g.op[o].ff == w.op[o].ff && g.op[o].det == w.op[o].det && g.op[o].mode == w.op[o].mode
                       && g.op[o].ams == w.op[o].ams && g.op[o].kvs == w.op[o].kvs && g.op[o].r[3] == w.op[o].r[3] && g.op[o].l[2] == w.op[o].l[2], "bank voice %zu op %d", i, o);
        }
        // packed and unpacked forms must agree
        uint8_t raw[155], packed[128]; toVced (v, raw); toVmem (v, packed);
        auto r1 = importDx7 (raw, 155), r2 = importDx7 (packed, 128);
        CHECK (r1.voices.size() == 1 && r2.voices.size() == 1 && r1.voices[0].alg == r2.voices[0].alg && r1.voices[0].op[3].ff == r2.voices[0].op[3].ff && r1.voices[0].name == r2.voices[0].name, "raw 155 / 128 byte voices disagree");
        // bad checksum is reported but the voices are still read
        auto bad = importDx7 (sysexSingle (v, true).data(), 163);
        CHECK (bad.voices.size() == 1 && ! bad.checksumOk, "bad checksum not flagged");
        // two messages in one file
        auto both = sysexSingle (v); auto b2 = sysexBank (vs); both.insert (both.end(), b2.begin(), b2.end());
        auto multi = importDx7 (both.data(), both.size());
        CHECK (multi.voices.size() == 33, "expected 33 voices from a two-message file, got %zu", multi.voices.size());
        // rejects: empty, wrong manufacturer, truncated, unknown size, text
        CHECK (! importDx7 (nullptr, 0).error.empty(), "empty input should error");
        auto wrongMaker = sysexSingle (v); wrongMaker[1] = 0x41;
        CHECK (importDx7 (wrongMaker.data(), wrongMaker.size()).voices.empty(), "non-Yamaha SysEx accepted");
        auto trunc = sysexBank (vs);
        for (size_t cut : { (size_t) 3, (size_t) 6, (size_t) 100, (size_t) 2000, trunc.size() - 2 })
            CHECK (importDx7 (trunc.data(), cut).voices.empty(), "truncated dump (%zu bytes) should not import", cut);
        const char* txt = "this is not a synth patch at all, just text";
        CHECK (importDx7 ((const uint8_t*) txt, std::strlen (txt)).voices.empty(), "text file accepted");
        // fuzz: random bytes and randomly corrupted dumps must never crash or read out of range (run under ASan in CI)
        std::mt19937 rng (3);
        for (int it = 0; it < 300; ++it)
        {
            auto buf = it % 2 ? sysexBank (vs) : sysexSingle (v);
            const int n = 1 + (int) (rng() % 40);
            for (int k = 0; k < n; ++k) buf[rng() % buf.size()] = (uint8_t) rng();
            if (it % 5 == 0) buf.resize (rng() % buf.size());
            auto r = importDx7 (buf.data(), buf.size());
            for (const auto& g : r.voices) { const Patch p = dxToPatch (g); for (int i = 0; i < kNumParams; ++i) { const auto& sp = specs()[(size_t) i]; CHECK (std::isfinite (p.v[(size_t) i]) && p.v[(size_t) i] >= sp.lo - 1e-4f && p.v[(size_t) i] <= sp.hi + 1e-4f, "fuzzed voice maps out of range: %s = %g", sp.id.c_str(), (double) p.v[(size_t) i]); } }
        }
    }
    // 16. DX voice -> Glass Keys mapping
    {
        DxVoice v = sampleDxVoice (4, "MAP");
        v.op[0].mode = 0; v.op[0].fc = 1; v.op[0].ff = 0; v.op[0].det = 7;       // ratio 1
        v.op[1].mode = 0; v.op[1].fc = 0; v.op[1].ff = 0; v.op[1].det = 7;       // ratio 0.5
        v.op[3].mode = 0; v.op[3].fc = 14; v.op[3].ff = 50; v.op[3].det = 7;     // ratio 21 (needs the extended table)
        v.op[2].mode = 1; v.op[2].fc = 2; v.op[2].ff = 0;                        // fixed 100 Hz
        v.fb = 7; v.trnsp = 12; v.lfw = 5; v.op[4].ol = 0;
        const Patch p = dxToPatch (v);
        CHECK ((int) p.g (Algo) == kNumClassicAlgos + 4, "algorithm mapping");
        CHECK (std::fabs (p.g (Feedback) - 1.f) < 1e-5f && (int) p.g (Transpose) == -12 && (int) p.g (LfoShape) == 4, "feedback / transpose / lfo shape mapping");
        CHECK (std::fabs (p.ratio (0) - 1.f) < 1e-3f && std::fabs (p.ratio (1) - 0.5f) < 1e-3f && std::fabs (p.ratio (3) - 21.f) < 0.05f, "ratio mapping %g %g %g", (double) p.ratio (0), (double) p.ratio (1), (double) p.ratio (3));
        CHECK (p.op (2, OFixed) > 0.5f && std::fabs (p.op (2, OFixedHz) - 100.f) < 0.5f, "fixed frequency mapping");
        CHECK (p.op (4, OLevel) == 0.f && p.op (0, OLevel) > 0.5f && p.op (0, OLevel) <= 1.f, "level mapping");
        for (int o = 0; o < 6; ++o) CHECK ((int) p.op (o, OWave) == 0, "DX operators are sine");
        // louder DX output level -> larger level; faster rate -> shorter time
        DxVoice w = sampleDxVoice (4, "LV"); w.op[0].ol = 60; DxVoice w2 = w; w2.op[0].ol = 90;
        CHECK (dxToPatch (w2).op (0, OLevel) > dxToPatch (w).op (0, OLevel), "level should rise with DX output level");
        w.op[0].r[3] = 90; w2.op[0].r[3] = 30;
        CHECK (dxToPatch (w).op (0, OR_) < dxToPatch (w2).op (0, OR_), "release should lengthen as the DX rate drops");
        // a whole imported bank renders finite, audible and ends; every algorithm is exercised
        std::vector<DxVoice> vs; for (int i = 0; i < 32; ++i) vs.push_back (sampleDxVoice (i, ("V" + std::to_string (i)).c_str()));
        auto bank = importDx7 (sysexBank (vs).data(), 4104);
        for (size_t i = 0; i < bank.voices.size(); ++i)
            for (int note : { 36, 72 })
            {
                const auto r = renderNote (dxToPatch (bank.voices[i]), note, 0.8f, 0.5, 2.0);
                CHECK (r.finite && r.peak > 0.002f && r.peak < 2.5f, "imported voice %zu note %d bad (peak %g)", i, note, (double) r.peak);
            }
        for (size_t i = 0; i < bank.voices.size(); i += 8)
        { const auto r = renderNote (dxToPatch (bank.voices[i]), 60, 0.8f, 0.3, 60.0, 24000.0); CHECK (r.tailVoices == 0, "imported voice %zu never finished", i); }
    }
    if (failures) { std::printf ("%d FAILURES\n", failures); return 1; }
    std::printf ("All engine tests passed\n");
    return 0;
}
