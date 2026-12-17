// JUCE-free tests for the Transcribe Lab engine: FFT, theory, player (speed, pitch, loops),
// pitch readouts, and the analysis (tempo, beats, tuning, key, chords) on synthetic songs.
#include "Engine/Analysis.h"
#include "Engine/Dsp.h"
#include "Engine/Pitch.h"
#include "Engine/Player.h"
#include "Engine/Theory.h"
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace tl;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static double zeroCrossFreq (const std::vector<float>& x, size_t a, size_t b, double sr)
{
    double first = -1, last = -1; int count = 0;
    for (size_t i = a + 1; i < b && i < x.size(); ++i)
        if (x[i - 1] <= 0 && x[i] > 0)
        {
            const double t = (double) (i - 1) + x[i - 1] / (double) (x[i - 1] - x[i]);
            if (first < 0) first = t; else ++count;
            last = t;
        }
    return count > 0 ? sr * count / (last - first) : 0;
}
static double rms (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) (b - a));
}
static bool allFinite (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }

static std::vector<float> renderPlayer (Player& p, int total, std::vector<float>* right = nullptr, int block = 512)
{
    std::vector<float> L ((size_t) total), R ((size_t) total);
    for (int i = 0; i < total; i += block)
    {
        const int n = std::min (block, total - i);
        p.render (L.data() + i, R.data() + i, n);
    }
    if (right) *right = R;
    return L;
}

static void testFFT()
{
    FFT f (10);
    std::vector<cpx> d (1024), o (1024);
    std::mt19937 rng (3); std::uniform_real_distribution<float> u (-1, 1);
    for (auto& v : d) v = cpx (u (rng), 0);
    o = d;
    f.forward (d.data()); f.inverse (d.data());
    double err = 0; for (int i = 0; i < 1024; ++i) err = std::max (err, (double) std::abs (d[(size_t) i] / 1024.f - o[(size_t) i]));
    CHECK (err < 1e-4, "FFT round trip error %g", err);
    std::vector<cpx> s (1024);
    for (int i = 0; i < 1024; ++i) s[(size_t) i] = cpx ((float) std::cos (2 * kPi * 37 * i / 1024.0), 0);
    f.forward (s.data());
    CHECK (std::abs (s[37]) > 500 && std::abs (s[36]) < 1, "FFT bin 37");
}

static void testTheory()
{
    CHECK (chordName (0, 0, -1, false) == "C", "C");
    CHECK (chordName (9, 1, -1, false) == "Am", "Am");
    CHECK (chordName (7, 2, 11, false) == "G7/B", "G7/B: %s", chordName (7, 2, 11, false).c_str());
    CHECK (chordName (10, 3, -1, true) == "Bbmaj7", "Bbmaj7");
    CHECK (chordName (-1, 0, -1, false) == "N.C.", "N.C.");
    CHECK (romanNumeral (7, 2, 0, false) == "V7", "V7: %s", romanNumeral (7, 2, 0, false).c_str());
    CHECK (romanNumeral (9, 1, 0, false) == "vi", "vi");
    CHECK (romanNumeral (10, 0, 0, false) == "bVII", "bVII");
    CHECK (romanNumeral (11, 7, 0, false) == "viio", "viio: %s", romanNumeral (11, 7, 0, false).c_str());
    CHECK (romanNumeral (5, 0, 9, true) == "VI", "VI in A minor: %s", romanNumeral (5, 0, 9, true).c_str());
    CHECK (keyUsesFlats (5, false) && keyUsesFlats (2, true) && ! keyUsesFlats (7, false) && ! keyUsesFlats (4, true), "flat keys");
    std::array<float, 12> h {};
    for (int pc : { 0, 2, 4, 5, 7, 9, 11 }) h[(size_t) pc] = 1;
    h[0] = 3; h[7] = 2; h[4] = 1.5f;
    auto k = detectKey (h);
    CHECK (k.valid && k.root == 0 && ! k.minor, "key C major (%d %d)", k.root, k.minor);
    std::array<float, 12> m {};
    for (int pc : { 9, 11, 0, 2, 4, 5, 7 }) m[(size_t) pc] = 1;
    m[9] = 3; m[4] = 2; m[0] = 1.5f;
    k = detectKey (m);
    CHECK (k.valid && k.root == 9 && k.minor, "key A minor (%d %d)", k.root, k.minor);
    CHECK (keyName (k) == "A minor", "key name");
}

static std::vector<float> sine (double f, double sr, int n, float amp = 0.5f)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = amp * (float) std::sin (2 * kPi * f * i / sr);
    return v;
}

static void testPlayerDirect()
{
    const double sr = 48000;
    auto src = sine (440, sr, 96000);
    Player p; p.prepare (sr, 512);
    p.setSource (src.data(), src.data(), (int) src.size(), sr);
    p.start (0);
    auto out = renderPlayer (p, 48000);
    double err = 0; for (size_t i = 1000; i < 48000; ++i) err = std::max (err, (double) std::abs (out[i] - src[i]));
    CHECK (err < 1e-5, "direct playback is exact after the fade-in (err %g)", err);
    CHECK (! p.usingVocoder(), "direct mode at 100%%");
    CHECK (std::abs (p.playhead() - 48000) < 2, "direct playhead %f", p.playhead());
    // Clip at 44.1 kHz on a 48 kHz host keeps its pitch.
    auto src44 = sine (440, 44100, 88200);
    p.setSource (src44.data(), nullptr, (int) src44.size(), 44100);
    p.start (0);
    out = renderPlayer (p, 48000);
    const double f = zeroCrossFreq (out, 4000, 44000, sr);
    CHECK (std::abs (f - 440) < 1.0, "rate conversion keeps 440 Hz (got %.2f)", f);
    CHECK (std::abs (p.playhead() - 44100) < 4, "playhead in clip samples %f", p.playhead());
}

static void testPlayerStretch()
{
    const double sr = 48000;
    auto src = sine (440, sr, (int) sr * 4);
    Player p; p.prepare (sr, 512);
    p.setSource (src.data(), src.data(), (int) src.size(), sr);
    p.setSpeed (0.5);
    p.start (0);
    std::vector<float> R;
    auto out = renderPlayer (p, (int) sr * 2, &R);
    CHECK (p.usingVocoder(), "vocoder at 50%%");
    CHECK (allFinite (out), "finite output at 50%%");
    double f = zeroCrossFreq (out, 20000, 90000, sr);
    CHECK (std::abs (f - 440) < 2.0, "50%% speed keeps pitch (got %.2f Hz)", f);
    double level = rms (out, 20000, 90000);
    CHECK (std::abs (level - 0.3536) < 0.06, "50%% speed level %.3f", level);
    CHECK (std::abs (p.playhead() - sr) < 3000, "50%% speed: 2 s of output covers 1 s of source (playhead %.0f)", p.playhead());
    double lr = 0; for (size_t i = 20000; i < 90000; ++i) lr = std::max (lr, (double) std::abs (out[i] - R[i]));
    CHECK (lr < 1e-3, "mono source stays mono (%g)", lr);

    // Pitch up an octave at 100% speed.
    p.setSpeed (1.0); p.setPitch (2.0);
    p.start (0);
    out = renderPlayer (p, (int) sr * 2);
    f = zeroCrossFreq (out, 20000, 90000, sr);
    CHECK (std::abs (f - 880) < 4.0, "+12 semitones gives 880 Hz (got %.2f)", f);
    CHECK (std::abs (p.playhead() - 2 * sr) < 4000, "+12 keeps speed (playhead %.0f)", p.playhead());
    level = rms (out, 20000, 90000);
    CHECK (level > 0.25 && level < 0.45, "+12 level %.3f", level);

    // Down an octave, at 75% speed.
    p.setSpeed (0.75); p.setPitch (0.5);
    p.start (0);
    out = renderPlayer (p, (int) sr * 2);
    f = zeroCrossFreq (out, 20000, 90000, sr);
    CHECK (std::abs (f - 220) < 1.5, "-12 at 75%% gives 220 Hz (got %.2f)", f);
    CHECK (std::abs (p.playhead() - 1.5 * sr) < 4000, "75%% speed playhead %.0f", p.playhead());

    // A chord of three sines stays three sines (no strong spurious partials).
    std::vector<float> chord ((size_t) sr * 3);
    for (size_t i = 0; i < chord.size(); ++i)
        chord[i] = 0.2f * (float) (std::sin (2 * kPi * 261.63 * i / sr) + std::sin (2 * kPi * 329.63 * i / sr) + std::sin (2 * kPi * 392.0 * i / sr));
    p.setSource (chord.data(), nullptr, (int) chord.size(), sr);
    p.setSpeed (0.6); p.setPitch (1.0);
    p.start (0);
    out = renderPlayer (p, (int) sr * 3);
    KeySpectrum ks;
    auto keys = ks.analyse (out.data() + 60000, sr, 0);
    int lit = 0; for (int m = 21; m <= 108; ++m) if (keys[(size_t) (m - 21)] > 0.75f) ++lit;
    CHECK (keys[(size_t) (60 - 21)] > 0.8f && keys[(size_t) (64 - 21)] > 0.8f && keys[(size_t) (67 - 21)] > 0.8f, "C E G present after stretch");
    CHECK (lit <= 5, "few keys lit after stretching a triad (%d)", lit);
}

static void testPlayerLoop()
{
    const double sr = 48000;
    auto src = sine (330, sr, (int) sr * 4);
    Player p; p.prepare (sr, 256);
    p.setSource (src.data(), nullptr, (int) src.size(), sr);
    p.setLoop (true, sr * 1.0, sr * 1.5);
    p.start (sr * 1.0);
    renderPlayer (p, (int) sr * 2, nullptr, 256);
    CHECK (p.loops() >= 3 && p.loops() <= 4, "direct loop count %d", p.loops());
    const double ph = p.playhead();
    CHECK (ph >= sr * 1.0 - 1 && ph <= sr * 1.5 + 1, "direct playhead inside loop %.0f", ph);
    p.resetLoopCount();
    p.setSpeed (0.5);
    p.start (sr * 1.0);
    double lo = 1e9, hi = -1;
    std::vector<float> L (256), R (256);
    bool finite = true;
    for (int b = 0; b < 400; ++b)
    {
        p.render (L.data(), R.data(), 256);
        for (float v : L) if (! std::isfinite (v)) finite = false;
        if (b > 10) { lo = std::min (lo, p.playhead()); hi = std::max (hi, p.playhead()); }
    }
    CHECK (finite, "finite in vocoder loop");
    CHECK (p.loops() >= 2 && p.loops() <= 3, "vocoder loop count %d (2.1 s at 50%% is 1.05 s of a 0.5 s loop)", p.loops());
    CHECK (lo >= sr * 1.0 - 2 && hi <= sr * 1.5 + 2, "vocoder playhead stays in loop [%.0f, %.0f]", lo, hi);
    // Without a loop, playback finishes at the end.
    p.setLoop (false, 0, 0); p.setSpeed (1.0);
    p.start (sr * 3.5);
    renderPlayer (p, (int) sr);
    CHECK (p.finished(), "finishes at the end of the clip");
    // Seek while playing.
    p.start (0);
    renderPlayer (p, 4096);
    p.seek (sr * 2);
    renderPlayer (p, 4096);
    CHECK (std::abs (p.playhead() - (sr * 2 + 4096 - 256)) < 600, "seek lands near 2 s (%.0f)", p.playhead());
}

static void testReadouts()
{
    const double sr = 48000;
    std::vector<float> saw (4096);
    for (int i = 0; i < 4096; ++i) { double ph = std::fmod (220.0 * i / sr, 1.0); saw[(size_t) i] = (float) (0.5 * (2 * ph - 1)); }
    float clarity = 0;
    const float f = yinPitch (saw.data(), 2048, sr, clarity);
    CHECK (std::abs (f - 220) < 1.0, "YIN saw 220 Hz (%.2f)", f);
    CHECK (clarity > 0.8f, "YIN clarity %.2f", clarity);
    std::vector<float> noise (2048);
    std::mt19937 rng (5); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
    for (auto& v : noise) v = u (rng);
    const float fn = yinPitch (noise.data(), 2048, sr, clarity);
    CHECK (fn == 0 || clarity < 0.7f, "noise has no clear pitch (%.1f, %.2f)", fn, clarity);
    KeySpectrum ks;
    auto s = sine (440 * std::pow (2.0, 0.3 / 12), sr, KeySpectrum::N);   // A4 played 30 cents sharp
    auto keys = ks.analyse (s.data(), sr, 30.f);
    int best = 0; for (int i = 1; i < KeySpectrum::Keys; ++i) if (keys[(size_t) i] > keys[(size_t) best]) best = i;
    CHECK (best + 21 == 69, "key spectrum lights A4 (got %d)", best + 21);
    std::vector<float> silent (KeySpectrum::N, 0.f);
    keys = ks.analyse (silent.data(), sr, 0);
    float mx = 0; for (float v : keys) mx = std::max (mx, v);
    CHECK (mx == 0, "silence lights nothing");
}

// ---- synthetic songs ----
struct Song { std::vector<float> audio; double sr; };
struct ChordSpec { int root; int type; };

static void addTone (std::vector<float>& out, double sr, double start, double dur, double freq, float amp, int harmonics = 6)
{
    const int a = (int) (start * sr), n = (int) (dur * sr);
    for (int i = 0; i < n && a + i < (int) out.size(); ++i)
    {
        const double t = i / sr;
        const double env = std::min (1.0, t / 0.01) * std::exp (-1.2 * t) * std::min (1.0, (dur - t) / 0.02);
        double v = 0;
        for (int h = 1; h <= harmonics; ++h) v += std::sin (2 * kPi * freq * h * t + h) / h;
        out[(size_t) (a + i)] += (float) (amp * env * v);
    }
}
static void addKick (std::vector<float>& out, double sr, double start)
{
    const int a = (int) (start * sr);
    double ph = 0;
    for (int i = 0; i < (int) (0.25 * sr) && a + i < (int) out.size(); ++i)
    {
        const double t = i / sr, f = 50 + 90 * std::exp (-t * 30);
        ph += 2 * kPi * f / sr;
        out[(size_t) (a + i)] += (float) (0.8 * std::exp (-t * 14) * std::sin (ph));
    }
}
static void addHat (std::vector<float>& out, double sr, double start, std::mt19937& rng)
{
    std::uniform_real_distribution<float> u (-1, 1);
    const int a = (int) (start * sr);
    float hp = 0, prev = 0;
    for (int i = 0; i < (int) (0.05 * sr) && a + i < (int) out.size(); ++i)
    {
        const float x = u (rng); hp = 0.9f * (hp + x - prev); prev = x;
        out[(size_t) (a + i)] += 0.12f * (float) std::exp (-i / sr * 70) * hp;
    }
}

static Song makeSong (double bpm, const std::vector<ChordSpec>& prog, int repeats, double cents, double lead = 0.4)
{
    Song s; s.sr = 44100;
    const double beat = 60.0 / bpm, bar = 4 * beat;
    const double total = lead + bar * (double) prog.size() * repeats + 1.0;
    s.audio.assign ((size_t) (total * s.sr), 0.f);
    const double ref = 440.0 * std::pow (2.0, cents / 1200.0);
    auto hz = [&] (int midi) { return ref * std::pow (2.0, (midi - 69) / 12.0); };
    std::mt19937 rng (11);
    for (int r = 0; r < repeats; ++r)
        for (size_t c = 0; c < prog.size(); ++c)
        {
            const double t0 = lead + bar * (double) (r * (int) prog.size() + (int) c);
            const auto& ct = chordTypes()[(size_t) prog[c].type];
            // Chord: root position in the octave above middle C, voiced around C4.
            for (int b = 0; b < 4; b += 2)
                for (int i = 0; i < ct.count; ++i)
                {
                    int m = 60 + prog[c].root + ct.iv[i]; if (m > 72) m -= 12;
                    addTone (s.audio, s.sr, t0 + b * beat, 2 * beat, hz (m), 0.11f);
                }
            for (int b = 0; b < 4; ++b) addTone (s.audio, s.sr, t0 + b * beat, beat * 0.9, hz (36 + prog[c].root), 0.22f, 4);
            for (int b = 0; b < 4; ++b) { addKick (s.audio, s.sr, t0 + b * beat); addHat (s.audio, s.sr, t0 + (b + 0.5) * beat, rng); }
        }
    return s;
}

static int chordAccuracy (const Analysis& A, double bpm, const std::vector<ChordSpec>& prog, int repeats, double lead, int& bars, bool allowSevenths = false)
{
    const double bar = 240.0 / bpm; int ok = 0; bars = 0;
    for (int r = 0; r < repeats; ++r)
        for (size_t c = 0; c < prog.size(); ++c)
        {
            const double mid = lead + bar * ((double) (r * (int) prog.size() + (int) c) + 0.5);
            const int i = A.chordIndexAt (mid);
            ++bars;
            if (i < 0) continue;
            const auto& e = A.chords[(size_t) i];
            bool typeOk = e.type == prog[c].type;
            if (allowSevenths && prog[c].type == 2 && e.type == 0) typeOk = true;
            if (e.root == prog[c].root && typeOk) ++ok;
            else std::printf ("  bar %d: wanted %s, got %s\n", bars, chordName (prog[c].root, prog[c].type, -1, false).c_str(), chordName (e.root, e.type, e.bass, false).c_str());
        }
    return ok;
}

static void testAnalysisMajor (double cents)
{
    const double bpm = 120, lead = 0.4;
    const std::vector<ChordSpec> prog = { { 0, 0 }, { 7, 0 }, { 9, 1 }, { 5, 0 } };
    auto s = makeSong (bpm, prog, 3, cents, lead);
    std::atomic<float> prog01 { 0 };
    auto A = analyse (s.audio.data(), (int) s.audio.size(), s.sr, nullptr, &prog01);
    CHECK (A.valid, "analysis valid");
    CHECK (prog01.load() == 1.f, "progress reaches 1");
    CHECK (std::abs (A.bpm - bpm) < 1.5, "tempo %.2f (want %.0f)", A.bpm, bpm);
    CHECK (A.key.valid && A.key.root == 0 && ! A.key.minor, "key %s (want C major)", keyName (A.key).c_str());
    CHECK (std::abs (A.tuningCents - cents) < 6, "tuning %.1f cents (want %.0f)", A.tuningCents, cents);
    // Beats line up with the kicks.
    int near = 0, total = 0;
    for (int b = 0; b < 48; ++b)
    {
        const double t = lead + b * 60.0 / bpm; ++total;
        const int i = A.beatIndexAt (t + 0.06);
        if (i >= 0 && std::abs (A.beats[(size_t) i] - t) < 0.05) ++near;
    }
    CHECK (near >= total - 2, "beats on the kicks: %d of %d", near, total);
    int bars = 0;
    const int ok = chordAccuracy (A, bpm, prog, 3, lead, bars);
    CHECK (ok >= bars - 1, "chords right in %d of %d bars (tuning %+.0f c)", ok, bars, cents);
    // Bar lines: the first beat of each bar is a downbeat.
    const int bi = A.beatIndexAt (lead + 4 * 60.0 / bpm + 0.03);
    CHECK (bi >= 0 && A.isDownbeat (bi), "bar 2 starts on a downbeat (beat %d, downbeat phase %d)", bi, A.downbeat);
    // Key of a region: the last two bars (Am F) still say C major or A minor.
    auto rk = A.keyInRange (lead + 2 * 2.0, lead + 4 * 2.0);
    CHECK (rk.valid, "region key valid");
}

static void testAnalysisMinor()
{
    const double bpm = 96, lead = 0.25;
    const std::vector<ChordSpec> prog = { { 9, 1 }, { 2, 1 }, { 4, 2 }, { 9, 1 } };
    auto s = makeSong (bpm, prog, 3, 0, lead);
    auto A = analyse (s.audio.data(), (int) s.audio.size(), s.sr);
    CHECK (std::abs (A.bpm - bpm) < 1.5, "minor song tempo %.2f", A.bpm);
    CHECK (A.key.valid && A.key.root == 9 && A.key.minor, "minor song key %s (want A minor)", keyName (A.key).c_str());
    int bars = 0;
    const int ok = chordAccuracy (A, bpm, prog, 3, lead, bars, true);
    CHECK (ok >= bars - 1, "minor song chords right in %d of %d bars", ok, bars);
}

static void testTempoOnly()
{
    for (double bpm : { 90.0, 140.0, 75.0 })
    {
        std::vector<float> a ((size_t) (44100 * 20), 0.f);
        for (double t = 0.3; t < 19.5; t += 60.0 / bpm) addKick (a, 44100, t);
        auto A = analyse (a.data(), (int) a.size(), 44100);
        CHECK (std::abs (A.bpm - bpm) < 1.5, "kick-only tempo %.2f (want %.0f)", A.bpm, bpm);
    }
    std::vector<float> silence (44100 * 5, 0.f);
    auto A = analyse (silence.data(), (int) silence.size(), 44100);
    CHECK (A.valid && A.bpm == 0 && A.beats.empty(), "silence: no tempo");
    for (const auto& c : A.chords) CHECK (c.root < 0, "silence: no chords");
    auto tiny = analyse (silence.data(), 100, 44100);
    CHECK (tiny.valid, "very short clip is handled");
}

int main()
{
    testFFT();
    testTheory();
    testPlayerDirect();
    testPlayerStretch();
    testPlayerLoop();
    testReadouts();
    testAnalysisMajor (0);
    testAnalysisMajor (30);
    testAnalysisMinor();
    testTempoOnly();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
