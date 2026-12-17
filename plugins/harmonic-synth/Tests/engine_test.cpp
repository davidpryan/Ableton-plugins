// JUCE-free tests for the Harmonic Synth engine. Build: g++ -std=c++17 -O2 -ISource Tests/engine_test.cpp
#include "HarmonicEngine.h"
#include "Resynth.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <functional>

using namespace hs;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static Params defaults() { float v[NumParams]; defaultValues (v); return paramsFromValues (v); }
static double db (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }

static double rms (const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > x.size()) to = x.size();
    double a = 0; for (size_t i = from; i < to; ++i) a += (double) x[i] * x[i];
    return std::sqrt (a / (double) std::max<size_t> (1, to - from));
}

static double peakAbs (const std::vector<float>& x) { double m = 0; for (float v : x) m = std::max (m, (double) std::fabs (v)); return m; }
static bool finite (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }

// level of a sine at frequency f in x[from .. from+len) (Hann window)
static double level (const std::vector<float>& x, double fs, double f, size_t from, size_t len)
{
    std::vector<float> w; double ws = 0;
    detail::hann (w, (int) len, ws);
    return detail::toneLevel (x.data() + from, w.data(), (int) len, ws, f, fs);
}

static double estimateFreq (const std::vector<float>& x, double fs, size_t from)
{
    double first = -1, last = -1; int n = 0;
    for (size_t i = from + 1; i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0) first = t; else ++n;
            last = t;
        }
    return n > 0 ? fs * n / (last - first) : 0;
}

struct Rig
{
    Synth s; double fs; Params p; Transport t;
    explicit Rig (double rate = 48000) : fs (rate) { s.prepare (rate); p = defaults(); p.width = 0; p.filtType = FiltOff; s.setParams (p); }
    void set() { s.setParams (p); }
    void spectra (int a, int b) { const auto x = makeShape (a), y = makeShape (b); s.setSpectrum (0, x.data()); s.setSpectrum (1, y.data()); }
    std::vector<float> run (double seconds, int block = 256, std::vector<float>* right = nullptr)
    {
        const int samples = (int) (seconds * fs);
        std::vector<float> L ((size_t) samples), R ((size_t) samples);
        for (int pos = 0; pos < samples; pos += block)
        {
            const int n = std::min (block, samples - pos);
            s.setParams (p);
            s.beginBlock (t);
            s.process (L.data() + pos, R.data() + pos, n);
            if (t.playing) t.ppq += n * t.bpm / 60.0 / fs;
        }
        if (right) *right = R;
        return L;
    }
};

static void testShapes()
{
    for (int sh = 0; sh < NumShapes; ++sh)
    {
        const auto a = makeShape (sh);
        float mx = 0; bool ok = true;
        for (float v : a) { mx = std::max (mx, v); ok = ok && v >= 0 && v <= 1 && std::isfinite (v); }
        CHECK (ok && std::fabs (mx - 1.f) < 1e-6f, "shape %s range (max %f)", shapeName (sh), mx);
        CHECK (findShape (shapeName (sh)) == sh, "shape name lookup %d", sh);
    }
    const auto saw = makeShape (ShSaw), sq = makeShape (ShSquare);
    CHECK (std::fabs (saw[4] - 0.2f) < 1e-6f && sq[1] == 0 && std::fabs (sq[2] - 1.f / 3.f) < 1e-6f, "saw/square series");
    for (int t = 0; t < NumTables; ++t)
    {
        const auto tb = makeTable (t);
        float mx = 0; bool ok = tb.frames == kMaxFrames && (int) tb.amps.size() == kMaxFrames * kPartials;
        for (float v : tb.amps) { mx = std::max (mx, v); ok = ok && v >= 0 && v <= 1; }
        CHECK (ok && mx > 0.99f, "table %s", tableName (t));
    }
}

static void testText()
{
    const auto a = makeShape (ShStrings);
    float b[kPartials];
    CHECK (parseSpectrum (spectrumToString (a.data()).c_str(), b), "parse spectrum");
    float err = 0; for (int n = 0; n < kPartials; ++n) err = std::max (err, std::fabs (a[(size_t) n] - b[n]));
    CHECK (err < 1e-4f, "spectrum round trip err %g", err);
    CHECK (parseSpectrum ("Square", b) && b[1] == 0 && b[2] > 0.3f, "spectrum by shape name");
    CHECK (parseSpectrum ("0.5 2 -1 nan", b) && b[0] == 0.5f && b[1] == 1.f && b[2] == 0 && b[4] == 0, "spectrum clamps");
    CHECK (! parseSpectrum ("", b), "empty spectrum");

    const auto t = makeTable (TbVowels);
    const auto t2 = parseTable (tableToString (t).c_str());
    float te = 0; for (size_t i = 0; i < t.amps.size(); ++i) te = std::max (te, std::fabs (t.amps[i] - t2.amps[i]));
    CHECK (t2.frames == t.frames && std::fabs (t2.frameSec - t.frameSec) < 1e-6f && te < 1e-4f, "table round trip");
    CHECK (parseTable ("table:Sweep").frames == kMaxFrames, "table by name");
    CHECK (parseTable ("garbage").frames == 0 && parseTable ("99 0.1 0 | 1 2").frames == 0, "bad table rejected");
}

static void testFilter()
{
    CHECK (std::fabs (filterGainDb (FiltLP, 1000, 0, 50)) < 0.3, "LP passband %f", filterGainDb (FiltLP, 1000, 0, 50));
    const float s = filterGainDb (FiltLP, 1000, 0, 4000) - filterGainDb (FiltLP, 1000, 0, 8000);
    CHECK (s > 22 && s < 26, "LP slope %f dB/oct", s);
    CHECK (std::fabs (filterGainDb (FiltHP, 1000, 0, 20000)) < 0.3, "HP passband");
    const float hs_ = filterGainDb (FiltHP, 1000, 0, 250) - filterGainDb (FiltHP, 1000, 0, 125);
    CHECK (hs_ > 22 && hs_ < 26, "HP slope %f", hs_);
    CHECK (std::fabs (filterGainDb (FiltBP, 1000, 0.5f, 1000)) < 0.01, "BP peak 0 dB");
    float best = -1e9, bestF = 0;
    for (float f = 500; f < 2000; f *= 1.003f) { const float d = filterGainDb (FiltLP, 1000, 0.9f, f); if (d > best) { best = d; bestF = f; } }
    CHECK (std::fabs (bestF / 1000 - 1) < 0.05 && best > 8, "LP resonance at %f Hz, %f dB", bestF, best);
    CHECK (filterGain (FiltComb, 500, 0.5f, 1000) > 0.99f && filterGain (FiltComb, 500, 0.5f, 750) < 0.1f, "comb peaks and notches");
    CHECK (filterGain (FiltOff, 100, 1, 10000) == 1.f, "off");
}

static void testPitchAndHarmonics()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Rig r (fs);
        r.spectra (ShSine, ShSine);
        r.s.noteOn (69, 1.f);
        auto x = r.run (0.5);
        const double f = estimateFreq (x, fs, (size_t) (0.1 * fs));
        CHECK (std::fabs (f / 440.0 - 1) < 3e-4, "A4 at %.0f Hz: %f", fs, f);
    }
    Rig r;
    r.spectra (ShSaw, ShSaw);
    r.s.noteOn (57, 1.f);
    auto x = r.run (0.6);
    const size_t from = (size_t) (0.2 * r.fs), len = (size_t) (0.3 * r.fs);
    const double h1 = level (x, r.fs, 220, from, len);
    double worst = 0;
    for (int h = 2; h <= 16; ++h) worst = std::max (worst, std::fabs (db (level (x, r.fs, 220.0 * h, from, len) / h1) - db (1.0 / h)));
    CHECK (worst < 0.3, "saw harmonics within %f dB", worst);

    // stereo width: L and R carry the same partials at different levels, the fundamental stays centred
    r.p.width = 1; r.s.allNotesOff (true); r.set(); r.s.noteOn (57, 1.f);
    std::vector<float> R;
    x = r.run (0.6, 256, &R);
    CHECK (std::fabs (db (level (x, r.fs, 220, from, len) / level (R, r.fs, 220, from, len))) < 0.1, "fundamental centred");
    CHECK (std::fabs (db (level (x, r.fs, 440, from, len) / level (R, r.fs, 440, from, len))) > 3, "partial 2 panned");
}

static void testAntiAlias()
{
    Rig r (44100);
    r.spectra (ShSaw, ShSaw);
    r.s.noteOn (108, 1.f);   // C8, 4186 Hz: harmonic 6 would be 25.1 kHz and fold back to 19.0 kHz
    auto x = r.run (0.4);
    const size_t from = (size_t) (0.1 * r.fs), len = (size_t) (0.25 * r.fs);
    const double h1 = level (x, r.fs, 4186.01, from, len);
    const double alias = level (x, r.fs, 44100 - 6 * 4186.01, from, len);
    CHECK (db (alias / h1) < -80, "aliased partial at %f dB", db (alias / h1));
    CHECK (db (level (x, r.fs, 4 * 4186.01, from, len) / h1) > -20, "harmonic 4 kept");
}

static void testShaping()
{
    const size_t from = 9600, len = 14400;
    auto harmonic = [&] (Rig& r, int h) { r.s.allNotesOff (true); r.set(); r.s.noteOn (57, 1.f); auto x = r.run (0.6); return level (x, r.fs, 220.0 * h * (h > 0 ? 1 : 1), from, len); };
    {
        Rig r; r.spectra (ShSine, ShSaw);
        r.p.morph = 0; const double a2 = harmonic (r, 2) / harmonic (r, 1);
        r.p.morph = 1; const double b2 = harmonic (r, 2) / harmonic (r, 1);
        r.p.morph = 0.5f; const double c2 = harmonic (r, 2) / harmonic (r, 1);
        CHECK (a2 < 1e-3 && std::fabs (db (b2) - db (0.5)) < 0.3 && c2 > 0.1 && c2 < 0.5, "morph h2: %f %f %f", a2, b2, c2);
    }
    {
        Rig r; r.spectra (ShSaw, ShSaw);
        r.p.oddEven = 1;
        const double h1 = harmonic (r, 1), h2 = harmonic (r, 2), h3 = harmonic (r, 3);
        CHECK (h3 / h1 < 1e-3 && std::fabs (db (h2 / h1) - db (0.5)) < 0.3, "even only (fundamental kept)");
        r.p.oddEven = -1;
        CHECK (harmonic (r, 2) / harmonic (r, 1) < 1e-3, "odd only");
        r.p.oddEven = 0; r.p.tilt = 6.0206f;
        CHECK (std::fabs (db (harmonic (r, 4) / harmonic (r, 1))) < 0.3, "+6 dB/oct tilt makes a saw flat");
        r.p.tilt = 0; r.p.partials = 5;
        CHECK (harmonic (r, 6) / harmonic (r, 1) < 1e-3 && harmonic (r, 5) / harmonic (r, 1) > 0.15, "partial count");
    }
    {
        Rig r; r.spectra (ShSaw, ShSaw);
        r.p.stretch = 0.2f; r.set(); r.s.noteOn (57, 1.f);
        auto x = r.run (0.6);
        const double f2 = 220.0 * partialRatio (1, 0.2f);
        const double h1 = level (x, r.fs, 220, from, len);
        CHECK (std::fabs (db (level (x, r.fs, f2, from, len) / h1) - db (0.5)) < 0.5 && level (x, r.fs, 440, from, len) / h1 < 0.05,
               "stretched partial 2 at %f Hz", f2);
    }
    {
        Rig r; r.spectra (ShSaw, ShSaw);
        r.p.damping = 0.8f; r.set(); r.s.noteOn (57, 1.f);
        auto x = r.run (1.0);
        const double early = level (x, r.fs, 220 * 8, 2400, 4800) / level (x, r.fs, 220, 2400, 4800);
        const double late = level (x, r.fs, 220 * 8, 33600, 4800) / level (x, r.fs, 220, 33600, 4800);
        CHECK (db (late / early) < -20, "damping: partial 8 falls %f dB more than the fundamental", db (late / early));
    }
    {
        Rig r; r.spectra (ShSaw, ShSaw);
        r.p.filtType = FiltLP; r.p.cutoff = 1000; r.p.reso = 0; r.p.keyTrack = 0;
        r.set(); r.s.noteOn (57, 1.f);
        auto x = r.run (0.6);
        const double got = db (level (x, r.fs, 2200, from, len) / level (x, r.fs, 220, from, len)) - db (0.1);
        const double want = filterGainDb (FiltLP, 1000, 0, 2200) - filterGainDb (FiltLP, 1000, 0, 220);
        CHECK (std::fabs (got - want) < 0.5, "spectral LP at h10: %f vs %f dB", got, want);
    }
    {
        // the normalisation keeps a sine and a saw within 1.5 dB
        Rig a; a.spectra (ShSine, ShSine); a.s.noteOn (57, 1.f); auto xa = a.run (0.5);
        Rig b; b.spectra (ShSaw, ShSaw); b.s.noteOn (57, 1.f); auto xb = b.run (0.5);
        const double d = db (rms (xb, 4800) / rms (xa, 4800));
        CHECK (std::fabs (d) < 1.5, "sine vs saw level %f dB", d);
        CHECK (std::fabs (db (rms (xa, 4800)) - (db (kLevel / std::sqrt (2.0)) - 6)) < 0.5, "voice level %f dBFS", db (rms (xa, 4800)));
    }
}

static void testVoices()
{
    {
        Rig r; r.spectra (ShSaw, ShSaw);
        for (int i = 0; i < 24; ++i) r.s.noteOn (40 + i, 0.8f);
        auto x = r.run (0.3);
        CHECK (finite (x) && r.s.activeVoices.load() == kVoices, "voice cap %d", r.s.activeVoices.load());
        for (int i = 0; i < 24; ++i) r.s.noteOff (40 + i);
        r.p.ampR = 50; x = r.run (0.5);
        CHECK (r.s.activeVoices.load() == 0 && rms (x, x.size() - 2000) < 1e-6, "release frees voices");
    }
    {
        // no clicks when a sounding voice is stolen or retriggered
        Rig r; r.spectra (ShSine, ShSine);
        r.s.noteOn (60, 1.f); auto a = r.run (0.2);
        r.s.noteOn (60, 1.f); auto b = r.run (0.05);
        double jump = std::fabs (b[0] - a.back());
        for (size_t i = 1; i < b.size(); ++i) jump = std::max (jump, (double) std::fabs (b[i] - b[i - 1]));
        CHECK (jump < 0.05, "retrigger step %f", jump);
    }
    {
        Rig r; r.spectra (ShSine, ShSine);
        r.p.voiceMode = Legato; r.p.glideMs = 100; r.set();
        r.s.noteOn (57, 1.f); r.run (0.2);
        r.s.noteOn (69, 1.f);
        auto x = r.run (0.8);
        const double fMid = estimateFreq (std::vector<float> (x.begin(), x.begin() + 2400), r.fs, 0);
        const double fEnd = estimateFreq (x, r.fs, (size_t) (0.5 * r.fs));
        CHECK (fMid > 225 && fMid < 430 && std::fabs (fEnd / 440 - 1) < 1e-3, "legato glide %f -> %f", fMid, fEnd);
        r.s.noteOff (69); x = r.run (0.3);
        CHECK (std::fabs (estimateFreq (x, r.fs, (size_t) (0.25 * r.fs)) / 220 - 1) < 2e-3, "falls back to the held note");
        CHECK (r.s.activeVoices.load() == 1, "mono uses one voice");
    }
    {
        Rig r; r.spectra (ShSine, ShSine);
        r.s.noteOn (69, 1.f); r.s.pitchBend (1.f);
        auto x = r.run (0.4);
        CHECK (std::fabs (estimateFreq (x, r.fs, 4800) / (440 * std::pow (2.0, 2.0 / 12)) - 1) < 5e-4, "bend +2 st");
    }
    {
        Rig r; r.spectra (ShSine, ShSine);
        r.p.ampR = 30; r.set();
        r.s.sustain (true); r.s.noteOn (60, 1.f); r.run (0.1); r.s.noteOff (60);
        auto x = r.run (0.3);
        CHECK (rms (x, x.size() - 2000) > 0.05, "sustain pedal holds");
        r.s.sustain (false); x = r.run (0.3);
        CHECK (rms (x, x.size() - 2000) < 1e-5, "pedal up releases");
    }
}

static std::vector<float> synthNote (double fs, double f0, double seconds, std::function<double (int, double)> amp)
{
    std::vector<float> x ((size_t) (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / fs;
        double v = 0;
        for (int h = 1; h <= 40 && f0 * h < 0.45 * fs; ++h) v += amp (h, t) * std::sin (6.283185307179586 * f0 * h * t + 0.7 * h);
        x[i] = (float) (0.3 * v);
    }
    return x;
}

static void testAnalysis()
{
    const double fs = 44100, f0 = 196.3;
    auto amp = [] (int h, double t) { return std::pow ((double) h, -1.3) * std::exp (-t * (0.8 + 0.25 * h)); };
    auto x = synthNote (fs, f0, 1.5, amp);
    // a little silence before and after
    x.insert (x.begin(), 4410, 0.f); x.insert (x.end(), 4410, 0.f);
    const auto r = analyse (x.data(), (int) x.size(), fs);
    CHECK (r.ok, "analysis failed: %s", r.error);
    if (! r.ok) return;
    CHECK (std::fabs (r.f0 / f0 - 1) < 5e-4, "f0 %f vs %f", r.f0, f0);
    CHECK (std::fabs (r.startSec - 0.1) < 0.02, "trimmed start %f", r.startSec);
    CHECK (r.table.frames >= 16, "frames %d", r.table.frames);
    std::printf ("  analysed %.2f Hz, %d frames of %.0f ms\n", r.f0, r.table.frames, r.table.frameSec * 1000);
    double worst = 0;
    const int k = 3;
    const double tk = (k + 0.5) * r.table.frameSec;
    for (int h = 2; h <= 30; ++h)
    {
        const double want = db (amp (h, tk) / amp (1, tk));
        const double got = db (r.table.at (k, h - 1) / r.table.at (k, 0));
        if (want > -60) worst = std::max (worst, std::fabs (got - want));
    }
    CHECK (worst < 1.0, "harmonic levels within %f dB", worst);
    CHECK (r.table.at (r.table.frames - 1, 0) < r.table.at (0, 0) * 0.5f, "decay captured");

    // octave-safe on a note whose fundamental is weak
    auto weak = synthNote (fs, 110, 1.0, [] (int h, double) { return h == 1 ? 0.15 : 1.0 / h; });
    const auto rw = analyse (weak.data(), (int) weak.size(), fs);
    CHECK (rw.ok && std::fabs (rw.f0 / 110 - 1) < 1e-3, "weak fundamental: %f", rw.f0);

    std::vector<float> silent (44100, 0.f);
    CHECK (! analyse (silent.data(), (int) silent.size(), fs).ok, "silence rejected");
    CHECK (! analyse (silent.data(), 100, fs).ok, "too short rejected");

    // round trip: play the table back at the analysed pitch and analyse the result again
    Rig rig (fs);
    rig.s.setTable (r.table);
    rig.p.source = 1; rig.p.scan = 1; rig.p.velAmp = 0;
    rig.set();
    rig.s.noteOn (55, 1.f);   // G3 = 196.0 Hz
    auto y = rig.run (1.2);
    CHECK (finite (y) && peakAbs (y) < 1.0, "resynth render peak %f", peakAbs (y));
    const auto r2 = analyse (y.data(), (int) y.size(), fs);
    CHECK (r2.ok && std::fabs (r2.f0 / noteHz (55) - 1) < 1e-3, "re-analysed pitch %f", r2.f0);
    if (r2.ok)
    {
        double w2 = 0;
        for (int h = 2; h <= 12; ++h)
        {
            const double a = db (r.table.at (2, h - 1) / r.table.at (2, 0));
            const double b = db (r2.table.at (2, h - 1) / r2.table.at (2, 0));
            if (a > -50) w2 = std::max (w2, std::fabs (a - b));
        }
        CHECK (w2 < 2.0, "round trip harmonic levels within %f dB", w2);
    }

    // scan position follows time
    Rig sc (fs);
    sc.s.setTable (makeTable (TbSweep));
    sc.p.source = 1; sc.p.scan = 0.5f; sc.set();
    sc.s.noteOn (60, 1.f); sc.run (0.5);
    const float want = 0.5f * 0.5f / makeTable (TbSweep).frameSec;
    CHECK (std::fabs (sc.s.liveFrame.load() - want) < 0.3f, "scan frame %f vs %f", sc.s.liveFrame.load(), want);
    sc.p.scanLoop = true; sc.run (3.0);
    CHECK (sc.s.liveFrame.load() < kMaxFrames, "loop wraps (%f)", sc.s.liveFrame.load());
}

static void testPresetsAndExtremes()
{
    const auto& specs = paramSpecs();
    CHECK ((int) specs.size() == NumParams, "param table size");
    for (const auto& pr : getFactoryPresets())
    {
        bool ok = true;
        for (auto& kv : pr.values)
        {
            const int k = findParam (kv.first);
            if (k < 0 || kv.second < specs[(size_t) k].min || kv.second > specs[(size_t) k].max) { ok = false; std::printf ("  bad value %s in %s\n", kv.first, pr.name); }
        }
        float a[kPartials], b[kPartials];
        ok = ok && parseSpectrum (pr.specA, a) && parseSpectrum (pr.specB, b);
        if (pr.table != nullptr) ok = ok && parseTable (pr.table).frames > 0;
        CHECK (ok, "preset %s", pr.name);
        for (double fs : { 44100.0, 192000.0 })
        {
            float v[NumParams]; defaultValues (v);
            for (auto& kv : pr.values) if (const int k = findParam (kv.first); k >= 0) v[k] = kv.second;
            Rig r (fs);
            r.p = paramsFromValues (v);
            r.s.setSpectrum (0, a); r.s.setSpectrum (1, b);
            if (pr.table) r.s.setTable (parseTable (pr.table));
            r.set();
            for (int nt : { 36, 48, 60, 64, 67, 84 }) r.s.noteOn (nt, 0.9f);
            auto x = r.run (1.0, 512);
            CHECK (finite (x) && rms (x) > 1e-3 && peakAbs (x) < 1.6, "preset %s at %.0f Hz: rms %f peak %f", pr.name, fs, rms (x), peakAbs (x));
        }
    }

    // every parameter at its min and max, and random settings
    uint32_t seed = 99;
    auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) / 16777216.f; };
    for (int trial = 0; trial < 40; ++trial)
    {
        float v[NumParams];
        for (int k = 0; k < NumParams; ++k)
        {
            const auto& s = specs[(size_t) k];
            v[k] = trial == 0 ? s.min : trial == 1 ? s.max : s.min + (s.max - s.min) * rnd();
        }
        v[pVolume] = -6;
        const double fs = trial % 3 == 0 ? 44100 : trial % 3 == 1 ? 96000 : 192000;
        Rig r (fs);
        r.p = paramsFromValues (v);
        r.s.setTable (makeTable (trial % NumTables));
        r.spectra (trial % NumShapes, (trial * 7) % NumShapes);
        r.set();
        for (int nt : { 0, 24, 60, 100, 127 }) r.s.noteOn (nt, rnd());
        r.s.pitchBend (rnd() * 2 - 1); r.s.modWheel (rnd());
        auto x = r.run (0.4, trial % 2 ? 1 + trial : 512);
        for (int nt : { 0, 24, 60, 100, 127 }) r.s.noteOff (nt);
        auto y = r.run (0.2, 64);
        CHECK (finite (x) && finite (y) && peakAbs (x) < 4, "extreme settings trial %d (peak %f)", trial, peakAbs (x));
    }
}

int main()
{
    std::printf ("Harmonic Synth engine tests\n");
    testShapes();
    testText();
    testFilter();
    testPitchAndHarmonics();
    testAntiAlias();
    testShaping();
    testVoices();
    testAnalysis();
    testPresetsAndExtremes();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
