// Offline DSP tests for the Ghost Voice engine. No JUCE needed.
// Run: GhostVoiceTests [--wav-dir DIR]   (exit code 0 = all passed)

#include "dsp/GhostVoiceEngine.h"
#include "dsp/Scales.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace gv::dsp;

static int failures = 0, passes = 0;
static std::string wavDir;
constexpr double kPi = 3.14159265358979323846;

#define CHECK(cond, ...)                                               \
    do {                                                               \
        if (cond) { ++passes; std::printf ("  PASS  "); }              \
        else      { ++failures; std::printf ("  FAIL  "); }            \
        std::printf (__VA_ARGS__);                                     \
        std::printf ("\n");                                            \
    } while (0)

// ------------------------------------------------------------------ signal generation
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    static Biquad resonator (double f, double bw, double sr)
    {
        // Two-pole resonator normalised to unity peak gain
        Biquad q;
        double r = std::exp (-kPi * bw / sr);
        double th = 2.0 * kPi * f / sr;
        q.a1 = -2.0 * r * std::cos (th);
        q.a2 = r * r;
        q.b0 = (1.0 - r);
        return q;
    }
    double process (double x)
    {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Vowel /a/: band-limited glottal pulse train through three formant resonators.
static std::vector<float> makeVowel (double sr, double seconds, std::function<double (double)> f0OfT,
                                     double formantScale = 1.0, double amp = 0.3)
{
    const size_t N = (size_t) (seconds * sr);
    std::vector<float> out (N);
    Biquad f1 = Biquad::resonator (700 * formantScale, 110, sr);
    Biquad f2 = Biquad::resonator (1220 * formantScale, 120, sr);
    Biquad f3 = Biquad::resonator (2600 * formantScale, 160, sr);
    double phase = 0.0;
    for (size_t i = 0; i < N; ++i)
    {
        double t = (double) i / sr;
        double f0 = f0OfT (t);
        phase += f0 / sr;
        phase -= std::floor (phase);
        // Additive band-limited glottal source with -12 dB/oct roll-off
        double src = 0.0;
        int maxH = (int) std::min (60.0, (sr * 0.45) / f0);
        for (int h = 1; h <= maxH; ++h)
            src += std::sin (2.0 * kPi * h * phase) / (double) h * (h == 1 ? 1.0 : 1.0 / std::sqrt ((double) h));
        double y = f1.process (src) * 1.0 + f2.process (src) * 0.6 + f3.process (src) * 0.3;
        out[i] = (float) y;
    }
    double peak = 1e-9;
    for (float v : out) peak = std::max (peak, (double) std::abs (v));
    for (float& v : out) v = (float) (v / peak * amp);
    return out;
}

static std::vector<float> makeNoise (double sr, double seconds, double amp, unsigned seed = 1)
{
    std::mt19937 rng (seed);
    std::normal_distribution<float> d (0.0f, (float) amp);
    std::vector<float> out ((size_t) (seconds * sr));
    for (auto& v : out) v = d (rng);
    return out;
}

// ------------------------------------------------------------------ analysis
// Independent f0 estimate: normalised autocorrelation over a long window.
static double measureF0 (const std::vector<float>& x, size_t start, size_t len, double sr, double fmin = 50, double fmax = 1500)
{
    if (start + len + (size_t) (sr / fmin) + 2 > x.size()) return 0.0;
    int lagMin = (int) (sr / fmax), lagMax = (int) (sr / fmin);
    std::vector<double> nac ((size_t) lagMax + 2, 0.0);
    for (int lag = lagMin; lag <= lagMax + 1; ++lag)
    {
        double num = 0, e1 = 0, e2 = 0;
        for (size_t i = 0; i < len; ++i)
        {
            double a = x[start + i], b = x[start + i + (size_t) lag];
            num += a * b; e1 += a * a; e2 += b * b;
        }
        nac[(size_t) lag] = num / std::sqrt (e1 * e2 + 1e-20);
    }
    // First peak above 0.85 * global max (avoids sub-harmonics)
    double gmax = 0;
    for (int lag = lagMin + 1; lag <= lagMax; ++lag) gmax = std::max (gmax, nac[(size_t) lag]);
    for (int lag = lagMin + 1; lag <= lagMax; ++lag)
    {
        if (nac[(size_t) lag] > nac[(size_t) lag - 1] && nac[(size_t) lag] >= nac[(size_t) lag + 1] && nac[(size_t) lag] > 0.85 * gmax)
        {
            double a = nac[(size_t) lag - 1], b = nac[(size_t) lag], c = nac[(size_t) lag + 1];
            double d = a - 2 * b + c;
            double sh = std::abs (d) > 1e-12 ? 0.5 * (a - c) / d : 0.0;
            return sr / ((double) lag + sh);
        }
    }
    return 0.0;
}

static double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

static double rms (const std::vector<float>& x, size_t start, size_t len)
{
    double s = 0;
    len = std::min (len, x.size() - start);
    for (size_t i = 0; i < len; ++i) s += (double) x[start + i] * x[start + i];
    return std::sqrt (s / (double) std::max<size_t> (1, len));
}

// Spectral centroid of a segment (Hann windowed DFT up to 5 kHz, coarse bins).
static double centroid (const std::vector<float>& x, size_t start, size_t len, double sr)
{
    double num = 0, den = 0;
    for (double f = 100; f < 5000; f += 25)
    {
        double re = 0, im = 0;
        for (size_t i = 0; i < len; ++i)
        {
            double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) (len - 1));
            double ph = 2 * kPi * f * (double) i / sr;
            re += x[start + i] * w * std::cos (ph);
            im -= x[start + i] * w * std::sin (ph);
        }
        double mag = std::sqrt (re * re + im * im);
        num += f * mag; den += mag;
    }
    return num / (den + 1e-20);
}

// Magnitude at one frequency (Goertzel-style DFT bin), normalised.
static double magAt (const std::vector<float>& x, size_t start, size_t len, double sr, double f)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < len; ++i)
    {
        double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) (len - 1));
        double ph = 2 * kPi * f * (double) i / sr;
        re += x[start + i] * w * std::cos (ph);
        im -= x[start + i] * w * std::sin (ph);
    }
    return std::sqrt (re * re + im * im) / (double) len;
}

static void writeWav (const std::string& name, const std::vector<float>& L, const std::vector<float>& R, double sr)
{
    if (wavDir.empty()) return;
    std::string path = wavDir + "/" + name + ".wav";
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return;
    uint32_t n = (uint32_t) L.size(), dataBytes = n * 4, srI = (uint32_t) sr, byteRate = srI * 4;
    uint16_t ch = 2, bits = 16, align = 4, fmt = 1;
    uint32_t riff = 36 + dataBytes, fmtLen = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f);
    std::fwrite (&fmtLen, 4, 1, f); std::fwrite (&fmt, 2, 1, f); std::fwrite (&ch, 2, 1, f);
    std::fwrite (&srI, 4, 1, f); std::fwrite (&byteRate, 4, 1, f); std::fwrite (&align, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f); std::fwrite (&dataBytes, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t l = (int16_t) std::lround (std::clamp (L[i], -1.0f, 1.0f) * 32767.0f);
        int16_t r = (int16_t) std::lround (std::clamp (R[i], -1.0f, 1.0f) * 32767.0f);
        std::fwrite (&l, 2, 1, f); std::fwrite (&r, 2, 1, f);
    }
    std::fclose (f);
}

// ------------------------------------------------------------------ runner
struct Run { std::vector<float> L, R; int latency; };

static Run runEngine (const std::vector<float>& input, double sr, const EngineParams& p, int block = 256,
                      std::function<void (GhostVoiceEngine&, size_t)> perBlock = nullptr)
{
    GhostVoiceEngine e;
    e.prepare (sr, std::max (block, 2048));
    e.setParams (p);
    e.reset();
    Run r;
    r.latency = e.getLatencySamples();
    r.L = input;
    r.R = input;
    size_t pos = 0;
    std::mt19937 rng (7);
    while (pos < input.size())
    {
        int b = block > 0 ? block : (int) (rng() % 2048) + 1;
        int num = (int) std::min<size_t> ((size_t) b, input.size() - pos);
        if (perBlock) perBlock (e, pos);
        e.setParams (p);
        e.process (r.L.data() + pos, r.R.data() + pos, num);
        pos += (size_t) num;
    }
    return r;
}

static bool allFinite (const std::vector<float>& x)
{
    for (float v : x) if (! std::isfinite (v)) return false;
    return true;
}

// Measure f0 in several windows after settling; returns worst error in cents.
static double worstPitchError (const Run& r, double sr, double expectHz, double fromSec, double toSec, double* meanHz = nullptr)
{
    double worst = 0, sum = 0; int cnt = 0;
    size_t len = (size_t) (0.06 * sr);
    for (double t = fromSec; t + 0.1 < toSec; t += 0.1)
    {
        size_t st = (size_t) (t * sr) + (size_t) r.latency;
        double f = measureF0 (r.L, st, len, sr);
        double c = f > 0 ? std::abs (cents (f, expectHz)) : 9999.0;
        worst = std::max (worst, c);
        if (f > 0) { sum += f; ++cnt; }
    }
    if (meanHz) *meanHz = cnt ? sum / cnt : 0;
    return worst;
}

// ------------------------------------------------------------------ tests
static void testTranspose (double sr)
{
    std::printf ("Transpose @ %.0f Hz\n", sr);
    const double f0 = 196.0; // G3
    auto vowel = makeVowel (sr, 2.0, [&] (double) { return f0; });
    for (float semis : { 0.0f, 3.0f, 7.0f, 12.0f, -5.0f, -12.0f, 19.0f, -19.0f })
    {
        EngineParams p;
        p.pitchSemis = semis;
        auto r = runEngine (vowel, sr, p);
        double expect = f0 * std::exp2 (semis / 12.0);
        double mean = 0;
        double err = worstPitchError (r, sr, expect, 0.4, 1.9, &mean);
        CHECK (err < 12.0 && allFinite (r.L), "pitch %+5.1f st -> %.2f Hz (want %.2f), worst %.1f cents", semis, mean, expect, err);
        if (semis == 7.0f && sr == 48000.0) writeWav ("transpose_plus7", r.L, r.R, sr);
    }
}

static void testFormantIndependence (double sr)
{
    std::printf ("Formant shift keeps pitch @ %.0f Hz\n", sr);
    const double f0 = 165.0;
    auto vowel = makeVowel (sr, 2.0, [&] (double) { return f0; });
    EngineParams base;
    auto r0 = runEngine (vowel, sr, base);
    size_t st = (size_t) (1.0 * sr) + (size_t) r0.latency, len = (size_t) (0.1 * sr);
    double c0 = centroid (r0.L, st, len, sr);
    for (float fs : { 5.0f, -5.0f, 10.0f })
    {
        EngineParams p;
        p.formantSemis = fs;
        auto r = runEngine (vowel, sr, p);
        double err = worstPitchError (r, sr, f0, 0.4, 1.9);
        double c = centroid (r.L, st, len, sr);
        double ratio = c / c0, want = std::exp2 (fs / 12.0);
        bool movedRightWay = fs > 0 ? ratio > 1.0 + 0.4 * (want - 1.0) : ratio < 1.0 - 0.4 * (1.0 - want);
        CHECK (err < 12.0, "formant %+5.1f st keeps f0 within %.1f cents", fs, err);
        CHECK (movedRightWay, "formant %+5.1f st moves spectral centroid x%.2f (ideal x%.2f)", fs, ratio, want);
        if (fs == 5.0f && sr == 48000.0) writeWav ("formant_plus5", r.L, r.R, sr);
    }
    // Link: formant follows pitch -> centroid moves with pitch
    EngineParams pl; pl.pitchSemis = 7.0f; pl.link = true;
    auto rl = runEngine (vowel, sr, pl);
    double ratio = centroid (rl.L, st, len, sr) / c0;
    CHECK (ratio > 1.2, "Link: +7 st also raises formants (centroid x%.2f)", ratio);
}

static void testRobot (double sr)
{
    std::printf ("Robot mode @ %.0f Hz\n", sr);
    // Input glides 180 -> 280 Hz with vibrato; robot must hold C3 (130.81 Hz)
    auto vowel = makeVowel (sr, 2.0, [] (double t) { return 180.0 + 50.0 * t + 6.0 * std::sin (2 * kPi * 5.5 * t); });
    EngineParams p; p.mode = 2; p.robotNote = 48;
    auto r = runEngine (vowel, sr, p);
    double err = worstPitchError (r, sr, 130.81, 0.4, 1.9);
    CHECK (err < 12.0, "robot holds C3 against a gliding, vibrato input (worst %.1f cents)", err);
    if (sr == 48000.0) writeWav ("robot_c3", r.L, r.R, sr);
}

static void testQuantize (double sr)
{
    std::printf ("Quantize mode @ %.0f Hz\n", sr);
    // 226 Hz is ~+46 cents above A3 (220). C major: nearest scale note A3.
    auto vowel = makeVowel (sr, 2.0, [] (double) { return 226.0; });
    EngineParams p; p.mode = 1; p.key = 0; p.scale = 1; p.retuneMs = 0.0f;
    auto r = runEngine (vowel, sr, p);
    double err = worstPitchError (r, sr, 220.0, 0.4, 1.9);
    CHECK (err < 12.0, "226 Hz snaps to A3 in C major (worst %.1f cents)", err);

    // 240 Hz: nearest chromatic note A#3 (233.1), but A# is not in C major -> B3 (246.9) or A3?
    // 240 Hz = A3 + 149 cents; B3 is 51 cents away, A3 149 -> expect B3.
    auto v2 = makeVowel (sr, 2.0, [] (double) { return 240.0; });
    auto r2 = runEngine (v2, sr, p);
    double err2 = worstPitchError (r2, sr, 246.94, 0.4, 1.9);
    CHECK (err2 < 12.0, "240 Hz snaps to B3 (not A#) in C major (worst %.1f cents)", err2);

    // Transpose + quantize: +2 st from 226 Hz (~B3 +46c) -> B3 in C major
    p.pitchSemis = 2.0f;
    auto r3 = runEngine (vowel, sr, p);
    double err3 = worstPitchError (r3, sr, 246.94, 0.4, 1.9);
    CHECK (err3 < 12.0, "Quantize with +2 st transpose lands on B3 (worst %.1f cents)", err3);
}

static void testMidi (double sr)
{
    std::printf ("MIDI mode @ %.0f Hz\n", sr);
    auto vowel = makeVowel (sr, 2.5, [] (double) { return 200.0; });
    EngineParams p; p.mode = 3; p.retuneMs = 0.0f;
    auto r = runEngine (vowel, sr, p, 256, [&] (GhostVoiceEngine& e, size_t pos)
    {
        if (pos == 0) e.noteOn (60, 1.0f);               // C4 261.63
        if (pos == (size_t) (1.2 * sr) / 256 * 256) { e.noteOff (60); e.noteOn (67, 1.0f); } // G4 392
    });
    double e1 = worstPitchError (r, sr, 261.63, 0.3, 1.1);
    double e2 = worstPitchError (r, sr, 392.0, 1.45, 2.4);
    CHECK (e1 < 12.0, "voice follows MIDI C4 (worst %.1f cents)", e1);
    CHECK (e2 < 12.0, "voice follows MIDI G4 after note change (worst %.1f cents)", e2);

    // No note held -> behaves like Transpose (pitch 0 = unchanged)
    EngineParams p2; p2.mode = 3; p2.retuneMs = 0.0f;
    auto r2 = runEngine (vowel, sr, p2);
    double e3 = worstPitchError (r2, sr, 200.0, 0.4, 2.3);
    CHECK (e3 < 12.0, "with no MIDI notes the voice keeps its own pitch (worst %.1f cents)", e3);
    if (sr == 48000.0) writeWav ("midi_c4_g4", r.L, r.R, sr);
}

static void testLayers (double sr)
{
    std::printf ("Octave and harmony layers @ %.0f Hz\n", sr);
    const double f0 = 220.0;
    auto vowel = makeVowel (sr, 2.0, [&] (double) { return f0; });
    EngineParams p0;
    auto r0 = runEngine (vowel, sr, p0);
    EngineParams p; p.octDown = 1.0f; p.humanize = 0.0f;
    auto r = runEngine (vowel, sr, p);
    size_t st = (size_t) (1.0 * sr) + (size_t) r.latency, len = (size_t) (0.2 * sr);
    double sub0 = magAt (r0.L, st, len, sr, f0 / 2), sub1 = magAt (r.L, st, len, sr, f0 / 2);
    CHECK (sub1 > 8.0 * sub0 + 1e-6, "Octave Down adds energy at f0/2 (%.4f vs %.4f)", sub1, sub0);

    EngineParams h; h.harm1Level = 1.0f; h.harm1 = 4; h.scale = 1; h.key = 9; h.humanize = 0.0f; h.width = 1.0f;
    // A major-ish context: A3 + 4 scale steps in C major from A = E4 (329.6)
    auto rh = runEngine (vowel, sr, h);
    double fifth = magAt (rh.L, st, len, sr, 329.63), base5 = magAt (r0.L, st, len, sr, 329.63);
    CHECK (fifth > 3.0 * base5, "Harmony +4 steps (A3 in A major -> E4) adds 329.6 Hz (%.4f vs %.4f)", fifth, base5);
    // Width pans harmony 1 left: left channel should have more 329.6 Hz than right
    double lMag = magAt (rh.L, st, len, sr, 329.63), rMag = magAt (rh.R, st, len, sr, 329.63);
    CHECK (lMag > 1.5 * rMag, "Width pans Harmony 1 to the left (L %.4f vs R %.4f)", lMag, rMag);
    if (sr == 48000.0) writeWav ("harmony", rh.L, rh.R, sr);
}

static void testUnvoicedAndSilence (double sr)
{
    std::printf ("Unvoiced, silence, extremes @ %.0f Hz\n", sr);
    auto noise = makeNoise (sr, 1.5, 0.1);
    EngineParams p; p.pitchSemis = 12.0f; p.formantSemis = 4.0f;
    auto r = runEngine (noise, sr, p);
    double inR = rms (noise, (size_t) (0.5 * sr), (size_t) (0.5 * sr));
    double outR = rms (r.L, (size_t) (0.5 * sr) + (size_t) r.latency, (size_t) (0.5 * sr));
    double db = 20 * std::log10 (outR / inR);
    CHECK (std::abs (db) < 4.0 && allFinite (r.L), "breath/noise passes through at similar level (%.1f dB)", db);

    std::vector<float> silence ((size_t) sr, 0.0f);
    EngineParams all; all.octDown = all.octUp = all.harm1Level = all.harm2Level = 1.0f; all.reverb = 0.5f;
    all.drive = 0.5f; all.harmonics = 0.5f; all.bend = 0.5f; all.alpha = 0.5f;
    auto rs = runEngine (silence, sr, all);
    double sR = rms (rs.L, 0, rs.L.size());
    CHECK (sR < 1e-6 && allFinite (rs.L), "silence in -> silence out with everything on (rms %.2e)", sR);

    // Full-scale square wave with everything on: must stay finite and bounded
    std::vector<float> loud ((size_t) sr);
    for (size_t i = 0; i < loud.size(); ++i) loud[i] = ((i / 100) & 1) ? 1.0f : -1.0f;
    auto rl = runEngine (loud, sr, all);
    float peak = 0; for (float v : rl.L) peak = std::max (peak, std::abs (v));
    CHECK (allFinite (rl.L) && peak < 8.0f, "full-scale input with every effect stays finite (peak %.2f)", peak);
}

static void testBlockSizeIndependence (double sr)
{
    std::printf ("Block-size independence @ %.0f Hz\n", sr);
    auto vowel = makeVowel (sr, 1.5, [] (double t) { return 150.0 + 40.0 * t; });
    EngineParams p; p.pitchSemis = 5.0f; p.formantSemis = -2.0f; p.octUp = 0.5f;
    auto ref = runEngine (vowel, sr, p, 512);
    for (int b : { 32, 64, 128, 1024, 2048, 0 /* random */ })
    {
        auto r = runEngine (vowel, sr, p, b);
        double maxDiff = 0;
        for (size_t i = 0; i < ref.L.size(); ++i) maxDiff = std::max (maxDiff, (double) std::abs (ref.L[i] - r.L[i]));
        CHECK (maxDiff < 1e-4, "block %s gives the same output as 512 (max diff %.2e)", b ? std::to_string (b).c_str() : "random", maxDiff);
    }
}

static void testLatencyAndMix (double sr)
{
    std::printf ("Latency and dry/wet alignment @ %.0f Hz\n", sr);
    std::vector<float> click ((size_t) sr, 0.0f);
    click[1000] = 1.0f;
    EngineParams p; p.mix = 0.0f;
    auto r = runEngine (click, sr, p);
    size_t peakAt = 0; float pk = 0;
    for (size_t i = 0; i < r.L.size(); ++i) if (std::abs (r.L[i]) > pk) { pk = std::abs (r.L[i]); peakAt = i; }
    CHECK ((int) peakAt - 1000 == r.latency, "dry path delayed by exactly the reported latency (%d samples = %.1f ms)",
           (int) peakAt - 1000, 1000.0 * r.latency / sr);

    // Wet (pitch 0) lines up with the dry signal: cross-correlation peak near zero lag
    auto vowel = makeVowel (sr, 1.5, [] (double) { return 180.0; });
    EngineParams w;
    auto rw = runEngine (vowel, sr, w);
    size_t st = (size_t) (0.6 * sr), len = (size_t) (0.3 * sr);
    // Periodic signal: lags are only meaningful within half a period
    int T = (int) (sr / 180.0);
    int bestLag = 0; double best = -1;
    for (int lag = -T / 2; lag <= T / 2; ++lag)
    {
        double c = 0;
        for (size_t i = 0; i < len; ++i) c += (double) vowel[st + i] * rw.L[st + i + (size_t) r.latency + (size_t) lag];
        if (c > best) { best = c; bestLag = lag; }
    }
    double c0 = 0, e1 = 0, e2 = 0;
    for (size_t i = 0; i < len; ++i)
    {
        double a = vowel[st + i], b = rw.L[st + i + (size_t) r.latency];
        c0 += a * b; e1 += a * a; e2 += b * b;
    }
    double ncc = c0 / std::sqrt (e1 * e2 + 1e-20);
    CHECK (std::abs (bestLag) <= 3 && ncc > 0.9, "wet at 0 st is phase-aligned with dry (lag %d samples, correlation %.3f)", bestLag, ncc);
    double inR = rms (vowel, st, len), outR = rms (rw.L, st + (size_t) r.latency, len);
    CHECK (std::abs (20 * std::log10 (outR / inR)) < 1.5, "unity settings keep the level (%.2f dB)", 20 * std::log10 (outR / inR));
}

static void testFreeze (double sr)
{
    std::printf ("Freeze @ %.0f Hz\n", sr);
    auto vowel = makeVowel (sr, 1.0, [] (double) { return 220.0; });
    std::vector<float> input (vowel);
    input.resize ((size_t) (3.0 * sr), 0.0f); // silence after 1 s
    EngineParams p; p.freeze = false; p.freezeBeats = 1.0f;
    bool engaged = false;
    GhostVoiceEngine e;
    e.prepare (sr, 512);
    e.setTempo (120.0);
    e.setParams (p);
    e.reset();
    std::vector<float> L (input), R (input);
    for (size_t pos = 0; pos < input.size(); pos += 256)
    {
        int num = (int) std::min<size_t> (256, input.size() - pos);
        if (! engaged && pos >= (size_t) (0.8 * sr)) { p.freeze = true; engaged = true; }
        e.setParams (p);
        e.process (L.data() + pos, R.data() + pos, num);
    }
    Run r { L, R, e.getLatencySamples() };
    double tail = rms (L, (size_t) (2.0 * sr), (size_t) (0.5 * sr));
    double f = measureF0 (L, (size_t) (2.2 * sr), (size_t) (0.06 * sr), sr);
    CHECK (tail > 0.02, "frozen voice keeps sounding after the input stops (rms %.3f)", tail);
    CHECK (f > 0 && std::abs (cents (f, 220.0)) < 15.0, "frozen loop keeps the pitch (%.1f Hz)", f);
    CHECK (e.getTelemetry().frozen, "telemetry reports frozen");
    if (sr == 48000.0) writeWav ("freeze", L, R, sr);
}

static void testCharacter (double sr)
{
    std::printf ("Character (alpha, harmonics, bend) @ %.0f Hz\n", sr);
    const double f0 = 200.0;
    auto vowel = makeVowel (sr, 1.5, [&] (double) { return f0; });
    EngineParams base;
    auto r0 = runEngine (vowel, sr, base);
    size_t st = (size_t) (0.8 * sr) + (size_t) r0.latency, len = (size_t) (0.2 * sr);

    EngineParams odd; odd.harmonics = -1.0f;
    auto ro = runEngine (vowel, sr, odd);
    double h2o = magAt (ro.L, st, len, sr, 2 * f0), h2 = magAt (r0.L, st, len, sr, 2 * f0);
    CHECK (h2o < 0.35 * h2, "Harmonics -100%% (odd) removes the 2nd harmonic (%.4f vs %.4f)", h2o, h2);

    EngineParams even; even.harmonics = 1.0f;
    auto re = runEngine (vowel, sr, even);
    double h1e = magAt (re.L, st, len, sr, f0), h1 = magAt (r0.L, st, len, sr, f0);
    CHECK (h1e < 0.35 * h1, "Harmonics +100%% (even) removes the fundamental (%.4f vs %.4f)", h1e, h1);

    EngineParams al; al.alpha = 0.8f;
    auto ra = runEngine (vowel, sr, al);
    double err = worstPitchError (ra, sr, f0, 0.4, 1.4);
    double cdiff = centroid (ra.L, st, len, sr) / centroid (r0.L, st, len, sr);
    CHECK (err < 15.0 && std::abs (cdiff - 1.0) > 0.05, "Alpha changes timbre (centroid x%.2f) but keeps pitch (%.1f cents)", cdiff, err);

    EngineParams bd; bd.bend = 1.0f;
    auto rb = runEngine (vowel, sr, bd);
    CHECK (allFinite (rb.L) && rms (rb.L, st, len) > 0.3 * rms (r0.L, st, len), "Bend stays stable and keeps level");
}


// Sung phrase: vowels with vibrato and jitter, separated by breathy consonant noise.
// Checks pitch in the vowel centres and that transitions don't create clicks or level spikes.
static void testPhrase (double sr)
{
    std::printf ("Sung phrase with breaths @ %.0f Hz\n", sr);
    std::mt19937 rng (3);
    std::normal_distribution<double> jit (0.0, 1.0);
    const double notes[] = { 220.0, 246.94, 196.0, 261.63 };
    std::vector<float> x;
    for (double f0 : notes)
    {
        auto cons = makeNoise (sr, 0.08, 0.05, (unsigned) f0);
        x.insert (x.end(), cons.begin(), cons.end());
        auto v = makeVowel (sr, 0.5, [&] (double t) { return f0 * (1.0 + 0.012 * std::sin (2 * kPi * 5.2 * t)) * (1.0 + 0.002 * jit (rng)); });
        for (size_t i = 0; i < v.size(); ++i)
        {
            double env = std::min (1.0, std::min ((double) i / (0.03 * sr), (double) (v.size() - i) / (0.03 * sr)));
            x.push_back ((float) (v[i] * env + 0.01 * jit (rng)));   // light breath noise on top
        }
    }
    EngineParams p; p.pitchSemis = 7.0f; p.formantSemis = -2.0f;
    auto r = runEngine (x, sr, p);
    const size_t seg = (size_t) (0.08 * sr) + (size_t) (0.5 * sr);
    double worst = 0;
    for (int k = 0; k < 4; ++k)
    {
        size_t centre = (size_t) k * seg + (size_t) (0.08 * sr) + (size_t) (0.2 * sr);
        double f = measureF0 (r.L, centre + (size_t) r.latency, (size_t) (0.06 * sr), sr);
        double want = notes[k] * std::exp2 (7.0 / 12.0);
        worst = std::max (worst, f > 0 ? std::abs (cents (f, want)) : 9999.0);
    }
    CHECK (worst < 30.0, "each sung note lands a fifth up, vibrato included (worst %.1f cents off the centre pitch)", worst);

    // Click detector: biggest jump in a 1 ms RMS envelope, relative to the input's
    auto envJump = [&] (const std::vector<float>& y, size_t off)
    {
        size_t w = (size_t) (0.001 * sr);
        double prev = -1, worstJump = 0;
        for (size_t i = off; i + w < y.size() && i < off + x.size() - w; i += w)
        {
            double e = rms (y, i, w);
            if (prev >= 0) worstJump = std::max (worstJump, std::abs (e - prev));
            prev = e;
        }
        return worstJump;
    };
    double jin = envJump (x, 0), jout = envJump (r.L, (size_t) r.latency);
    CHECK (jout < 2.5 * jin, "no clicks at breath/vowel transitions (largest 1 ms level jump %.3f vs input %.3f)", jout, jin);
    if (sr == 48000.0) { writeWav ("phrase_in", x, x, sr); writeWav ("phrase_plus7", r.L, r.R, sr); }
}


// ------------------------------------------------------------------ wave 2
static double crest (const std::vector<float>& x, size_t start, size_t len)
{
    double pk = 0;
    len = std::min (len, x.size() - start);
    for (size_t i = 0; i < len; ++i) pk = std::max (pk, (double) std::abs (x[start + i]));
    return pk / (rms (x, start, len) + 1e-12);
}

static void testHyper (double sr)
{
    std::printf ("Hyper chain @ %.0f Hz\n", sr);
    auto vowel = makeVowel (sr, 2.0, [] (double) { return 196.0; });
    const size_t st = (size_t) (1.0 * sr) + (size_t) GhostVoiceEngine::latencySamplesFor (sr), len = (size_t) (0.5 * sr);

    EngineParams base;
    auto r0 = runEngine (vowel, sr, base);

    EngineParams off = base; off.hyperCrush = off.hyperShine = off.hyperSmash = 1.0f; off.hyper = 0.0f;
    auto rOff = runEngine (vowel, sr, off);
    bool same = rOff.L.size() == r0.L.size();
    for (size_t i = 0; same && i < r0.L.size(); ++i) same = rOff.L[i] == r0.L[i];
    CHECK (same, "Hyper = 0 is a bit-exact bypass even with every stage up");

    EngineParams cr = base; cr.hyper = 1.0f; cr.hyperCrush = 1.0f; cr.hyperShine = 0.0f; cr.hyperSmash = 0.0f;
    auto rc = runEngine (vowel, sr, cr);
    std::vector<float> vals;
    for (size_t i = st; i < st + len; ++i) vals.push_back (rc.L[i]);
    std::sort (vals.begin(), vals.end());
    vals.erase (std::unique (vals.begin(), vals.end()), vals.end());
    CHECK (vals.size() <= 20 && allFinite (rc.L), "Crush quantises to a handful of levels (%zu distinct values)", vals.size());

    EngineParams sh = base; sh.hyper = 1.0f; sh.hyperCrush = 0.0f; sh.hyperShine = 1.0f; sh.hyperSmash = 0.0f;
    auto rs = runEngine (vowel, sr, sh);
    double c0 = centroid (r0.L, st, len, sr), c1 = centroid (rs.L, st, len, sr);
    CHECK (c1 > c0 * 1.05 && allFinite (rs.L), "Shine brightens the voice (centroid %.0f Hz -> %.0f Hz)", c0, c1);

    EngineParams sm = base; sm.hyper = 1.0f; sm.hyperCrush = 0.0f; sm.hyperShine = 0.0f; sm.hyperSmash = 1.0f;
    auto rm = runEngine (vowel, sr, sm);
    double k0 = crest (r0.L, st, len), k1 = crest (rm.L, st, len);
    CHECK (k1 < k0 * 0.9 && allFinite (rm.L), "Smash flattens the waveform (crest %.2f -> %.2f)", k0, k1);

    EngineParams all = base; all.hyper = 1.0f; all.hyperCrush = all.hyperShine = all.hyperSmash = 1.0f; all.drive = 1.0f;
    auto ra = runEngine (makeNoise (sr, 1.0, 0.5), sr, all);
    double pk = 0; for (float v : ra.L) pk = std::max (pk, (double) std::abs (v));
    CHECK (allFinite (ra.L) && pk < 8.0, "full chain on loud noise stays finite and bounded (peak %.2f)", pk);
}

static void testRiser (double sr)
{
    std::printf ("Pitch riser @ %.0f Hz\n", sr);
    const double f0 = 196.0;
    auto vowel = makeVowel (sr, 4.0, [&] (double) { return f0; });
    EngineParams p; p.riserOn = true; p.riserBeats = 4.0f; p.riserDepth = 12.0f; p.riserSwell = 0.0f;
    // 4 beats at the engine's default 120 bpm = 2 s ramp
    auto r = runEngine (vowel, sr, p);
    for (double t : { 0.6, 1.0, 1.4 })
    {
        const double expect = f0 * std::exp2 (12.0 * (t / 2.0) / 12.0);
        size_t stt = (size_t) ((t - 0.03) * sr) + (size_t) r.latency;
        double f = measureF0 (r.L, stt, (size_t) (0.06 * sr), sr);
        CHECK (f > 0 && std::abs (cents (f, expect)) < 70.0, "t=%.1fs riser pitch %.1f Hz (want %.1f), %.0f cents off", t, f, expect, f > 0 ? cents (f, expect) : 9999.0);
    }
    double fTop = measureF0 (r.L, (size_t) (2.6 * sr) + (size_t) r.latency, (size_t) (0.06 * sr), sr);
    CHECK (std::abs (cents (fTop, f0 * 2.0)) < 40.0, "ramp holds one octave up at the top (%.1f Hz)", fTop);

    // Release: switch off at 2.5 s, pitch is back home well before 3.5 s
    {
        GhostVoiceEngine e; e.prepare (sr, 2048); e.setParams (p); e.reset();
        std::vector<float> L = vowel, R = vowel;
        size_t pos = 0;
        while (pos < L.size())
        {
            EngineParams q = p; q.riserOn = (double) pos / sr < 2.5;
            e.setParams (q);
            int num = (int) std::min<size_t> (256, L.size() - pos);
            e.process (L.data() + pos, R.data() + pos, num);
            pos += (size_t) num;
        }
        double f = measureF0 (L, (size_t) (3.5 * sr) + (size_t) e.getLatencySamples(), (size_t) (0.06 * sr), sr);
        CHECK (std::abs (cents (f, f0)) < 30.0, "releasing the riser returns to the original pitch (%.1f Hz)", f);
    }

    // Swell opens reverb and harmonies: louder tail energy than with swell 0
    EngineParams s1 = p; s1.riserSwell = 1.0f; s1.riserDepth = 0.0f;
    EngineParams s0 = s1; s0.riserSwell = 0.0f;
    auto a = runEngine (vowel, sr, s1), b = runEngine (vowel, sr, s0);
    size_t at = (size_t) (2.2 * sr);
    CHECK (allFinite (a.L) && rms (a.L, at, (size_t) (0.5 * sr)) > 1.05 * rms (b.L, at, (size_t) (0.5 * sr)),
           "Swell adds level at the top of the ramp (%.4f vs %.4f)", rms (a.L, at, (size_t) (0.5 * sr)), rms (b.L, at, (size_t) (0.5 * sr)));
}

static void testHarmonizer (double sr)
{
    std::printf ("Harmonizer mode @ %.0f Hz\n", sr);
    const double f0 = 220.0;
    auto vowel = makeVowel (sr, 2.0, [&] (double) { return f0; });
    EngineParams p0; p0.mode = 4; p0.key = 9; p0.scale = 1; p0.humanize = 0.0f;
    auto r0 = runEngine (vowel, sr, p0);
    double lead = 0;
    double err = worstPitchError (r0, sr, f0, 0.5, 1.9, &lead);
    CHECK (err < 15.0, "lead stays on the sung scale note (%.2f Hz, worst %.1f cents)", lead, err);

    EngineParams h = p0; h.harm1Level = 1.0f; h.harm1 = 4; h.width = 1.0f;
    auto rh = runEngine (vowel, sr, h);
    size_t st = (size_t) (1.0 * sr) + (size_t) rh.latency, len = (size_t) (0.2 * sr);
    double e5 = magAt (rh.L, st, len, sr, 329.63), b5 = magAt (r0.L, st, len, sr, 329.63);
    CHECK (e5 > 3.0 * b5, "Harmonizer adds the fifth above (%.4f vs %.4f)", e5, b5);

    EngineParams ns = p0; ns.harmLeadSnap = false; ns.pitchSemis = 3.0f;
    auto rn = runEngine (vowel, sr, ns);
    double m = 0; double e2 = worstPitchError (rn, sr, f0 * std::exp2 (3.0 / 12.0), 0.5, 1.9, &m);
    CHECK (e2 < 15.0, "Lead Snap off transposes freely (%.2f Hz, worst %.1f cents)", m, e2);

    EngineParams hf = h; hf.harmFormantSemis = 6.0f;
    auto rf = runEngine (vowel, sr, hf);
    CHECK (allFinite (rf.L) && rms (rf.L, st, len) > 0.01, "harmony formant offset renders cleanly");
}

static void testCpu()
{
    std::printf ("CPU\n");
    const double sr = 48000.0;
    auto vowel = makeVowel (sr, 10.0, [] (double t) { return 150.0 + 60.0 * std::sin (t); });
    EngineParams p; p.pitchSemis = 5; p.formantSemis = 3; p.octDown = p.octUp = p.harm1Level = p.harm2Level = 0.8f;
    p.harmonics = 0.4f; p.alpha = 0.3f; p.bend = 0.4f; p.drive = 0.4f; p.reverb = 0.4f; p.lowCutHz = 150; p.highCutHz = 9000;
    auto t0 = std::chrono::steady_clock::now();
    auto r = runEngine (vowel, sr, p, 128);
    double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    double pct = 100.0 * secs / 10.0;
    CHECK (pct < 10.0, "worst-case settings use %.2f%% of one core in real time (10 s of audio in %.3f s)", pct, secs);
}

int main (int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
        if (std::strcmp (argv[i], "--wav-dir") == 0 && i + 1 < argc) wavDir = argv[++i];

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        testTranspose (sr);
        testFormantIndependence (sr);
        testRobot (sr);
        testQuantize (sr);
        testMidi (sr);
        testLayers (sr);
        testUnvoicedAndSilence (sr);
        testLatencyAndMix (sr);
        testFreeze (sr);
        testCharacter (sr);
        testPhrase (sr);
        testHyper (sr);
        testRiser (sr);
        testHarmonizer (sr);
    }
    testBlockSizeIndependence (48000.0);
    testCpu();

    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
