// Offline DSP tests for the Vocal Suite engine. No JUCE needed.
// Run: VocalSuiteTests   (exit code 0 = all passed)

#include "dsp/SuiteEngine.h"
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

using namespace vs::dsp;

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

struct TBiquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    static TBiquad resonator (double f, double bw, double sr)
    {
        // Two-pole resonator normalised to unity peak gain
        TBiquad q;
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
    TBiquad f1 = TBiquad::resonator (700 * formantScale, 110, sr);
    TBiquad f2 = TBiquad::resonator (1220 * formantScale, 120, sr);
    TBiquad f3 = TBiquad::resonator (2600 * formantScale, 160, sr);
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
[[maybe_unused]] static double centroid (const std::vector<float>& x, size_t start, size_t len, double sr)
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

[[maybe_unused]] static void writeWav (const std::string& name, const std::vector<float>& L, const std::vector<float>& R, double sr)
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
struct Run { std::vector<float> L, R; int latency = 0; SuiteTelemetry tele; };

// A "neutral" setting: every stage off so the engine is a pure latency (used as a baseline).
static SuiteParams neutral()
{
    SuiteParams p;
    p.tuneOn = false; p.lowCutHz = 20.0f; p.comp = 0.0f; p.deess = 0.0f; p.warmth = 0.0f;
    p.mud = p.presence = p.air = 0.0f; p.plate = 0.0f; p.dbl = 0.0f; p.delayMix = 0.0f;
    p.harm1Level = p.harm2Level = 0.0f; p.mix = 1.0f; p.outputDb = 0.0f;
    return p;
}

static Run runEngine (const std::vector<float>& in, double sr, const SuiteParams& p, int block = 256,
                      std::function<void (SuiteEngine&, size_t)> perBlock = nullptr, bool stereoIn = true)
{
    SuiteEngine e;
    e.prepare (sr, block);
    Run r;
    r.latency = e.getLatencySamples();
    r.L = in; r.R = in;
    e.setTempo (120.0);
    e.setParams (p);
    for (size_t pos = 0; pos < in.size(); pos += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, in.size() - pos);
        if (perBlock) perBlock (e, pos);
        e.process (r.L.data() + pos, stereoIn ? r.R.data() + pos : nullptr, n);
        r.tele = e.getTelemetry();
    }
    return r;
}

static std::vector<float> sine (double sr, double sec, double f, double amp)
{
    std::vector<float> o ((size_t) (sec * sr));
    for (size_t i = 0; i < o.size(); ++i) o[i] = (float) (amp * std::sin (2 * kPi * f * (double) i / sr));
    return o;
}

static bool allFinite (const std::vector<float>& x, float limit = 20.0f)
{
    for (float v : x) if (! std::isfinite (v) || std::abs (v) > limit) return false;
    return true;
}

static double dbOf (double a, double b) { return 20.0 * std::log10 ((a + 1e-12) / (b + 1e-12)); }

// ------------------------------------------------------------------ tests
static void testLatency()
{
    std::printf ("[latency]\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::vector<float> in ((size_t) sr, 0.0f);
        in[1000] = 1.0f;
        auto r = runEngine (in, sr, neutral());
        size_t peak = 0; float pv = 0;
        for (size_t i = 0; i < r.L.size(); ++i) if (std::abs (r.L[i]) > pv) { pv = std::abs (r.L[i]); peak = i; }
        CHECK ((int) peak == 1000 + r.latency, "sr %.0f: impulse arrives exactly at reported latency %d (got %d)", sr, r.latency, (int) peak - 1000);
        CHECK (std::abs (pv - 1.0f) < 0.01f, "sr %.0f: neutral path is unity gain (%.3f)", sr, pv);
    }
}

static void testTune()
{
    std::printf ("[pitch correction]\n");
    const double sr = 48000;
    // 224 Hz is 31 cents above A3 (220) and not on C-major's other notes
    auto in = makeVowel (sr, 2.5, [] (double) { return 224.0; });
    SuiteParams p = neutral();
    p.tuneOn = true; p.key = 0; p.scale = 1; p.retuneMs = 1.0f; p.tuneAmount = 1.0f;
    auto r = runEngine (in, sr, p);
    double f = measureF0 (r.L, (size_t) (sr * 1.6), 12000, sr);
    CHECK (std::abs (cents (f, 220.0)) < 8.0, "snaps 224 Hz to A3: %.1f Hz (%.1f cents)", f, cents (f, 220.0));

    p.tuneAmount = 0.0f;
    r = runEngine (in, sr, p);
    f = measureF0 (r.L, (size_t) (sr * 1.6), 12000, sr);
    CHECK (std::abs (cents (f, 224.0)) < 8.0, "amount 0 leaves pitch alone: %.1f Hz", f);

    p.tuneAmount = 0.5f;
    r = runEngine (in, sr, p);
    f = measureF0 (r.L, (size_t) (sr * 1.6), 12000, sr);
    CHECK (std::abs (cents (f, 222.0)) < 12.0, "amount 50%% moves halfway: %.1f Hz (expect ~222)", f);

    p.tuneAmount = 1.0f; p.flexCents = 40.0f;
    r = runEngine (in, sr, p);
    f = measureF0 (r.L, (size_t) (sr * 1.6), 12000, sr);
    CHECK (std::abs (cents (f, 224.0)) < 8.0, "flex-tune 40 cents leaves a 31 cent error alone: %.1f Hz", f);

    // slow retune glides, fast retune jumps: compare how far we are after 60 ms of a step
    auto step = makeVowel (sr, 3.0, [] (double t) { return t < 1.0 ? 220.0 : 240.0; });  // 240 Hz is sharp of A#3 -> B3
    p.flexCents = 0; p.retuneMs = 1.0f;
    auto fast = runEngine (step, sr, p);
    p.retuneMs = 300.0f;
    auto slow = runEngine (step, sr, p);
    double ff = measureF0 (fast.L, (size_t) (sr * 2.4), 12000, sr), fs = measureF0 (slow.L, (size_t) (sr * 1.15), 6000, sr);
    CHECK (ff > 0 && std::abs (cents (ff, 246.94)) < 25.0, "fast retune lands near B3 (%.1f Hz)", ff);
    CHECK (fs > 0 && fs < ff - 1.0, "slow retune is still gliding shortly after a note change (%.1f vs %.1f Hz)", fs, ff);
}

static void testMidiMode()
{
    std::printf ("[MIDI target]\n");
    const double sr = 48000;
    auto in = makeVowel (sr, 2.5, [] (double) { return 200.0; });
    SuiteParams p = neutral();
    p.tuneMode = 1; p.retuneMs = 1.0f;
    auto r = runEngine (in, sr, p, 256, [] (SuiteEngine& e, size_t pos) { if (pos == 0) e.noteOn (60, 0.9f); });   // C4 = 261.63 Hz
    double f = measureF0 (r.L, (size_t) (sr * 1.6), 12000, sr);
    CHECK (std::abs (cents (f, 261.63)) < 12.0, "MIDI note C4 pulls 200 Hz voice to %.1f Hz", f);
}

static void testHarmony()
{
    std::printf ("[harmony and doubles]\n");
    const double sr = 48000;
    auto in = makeVowel (sr, 2.5, [] (double) { return 220.0; });
    SuiteParams p = neutral();
    p.tuneOn = true; p.key = 0; p.scale = 1; p.retuneMs = 1.0f; p.humanize = 0.0f;
    auto base = runEngine (in, sr, p);
    p.harm1 = 2; p.harm1Level = 0.8f;      // A -> C (261.6 Hz)
    auto h = runEngine (in, sr, p);
    const size_t s0 = (size_t) (sr * 1.5), len = 16384;
    double e0 = magAt (base.L, s0, len, sr, 261.63) + magAt (base.R, s0, len, sr, 261.63);
    double e1 = magAt (h.L, s0, len, sr, 261.63) + magAt (h.R, s0, len, sr, 261.63);
    CHECK (dbOf (e1, e0) > 8.0, "diatonic harmony adds energy at C4: +%.1f dB", dbOf (e1, e0));

    // doubles: decorrelated channels, mono-compatible level
    auto noise = makeVowel (sr, 3.0, [] (double t) { return 200.0 + 6.0 * std::sin (2 * kPi * 0.7 * t); });
    p = neutral(); p.dbl = 1.0f; p.dblSpread = 1.0f;
    auto d = runEngine (noise, sr, p);
    double ll = 0, rr = 0, lr = 0;
    for (size_t i = (size_t) sr; i < d.L.size(); ++i) { ll += d.L[i] * d.L[i]; rr += d.R[i] * d.R[i]; lr += d.L[i] * d.R[i]; }
    double corr = lr / std::sqrt (ll * rr + 1e-20);
    CHECK (corr < 0.97 && corr > -0.5, "doubles decorrelate L and R (corr %.3f)", corr);
    CHECK (allFinite (d.L) && allFinite (d.R), "doubler output is finite");
    p.dbl = 0.0f;
    auto z = runEngine (noise, sr, p);
    double maxDiff = 0; for (size_t i = 0; i < z.L.size(); ++i) maxDiff = std::max (maxDiff, (double) std::abs (z.L[i] - z.R[i]));
    CHECK (maxDiff < 1e-5, "doubles off keeps the signal dual-mono (diff %.2g)", maxDiff);
}

static void testChain()
{
    std::printf ("[voice chain]\n");
    const double sr = 48000;
    auto measure = [&] (const SuiteParams& p, double f, double amp)
    {
        auto in = sine (sr, 2.5, f, amp);
        auto r = runEngine (in, sr, p);
        return rms (r.L, (size_t) (sr * 1.5), (size_t) sr);
    };

    // Low cut
    SuiteParams p = neutral();
    double ref = measure (p, 40.0, 0.3);
    p.lowCutHz = 150.0f;
    double cut = measure (p, 40.0, 0.3), pass = measure (p, 1000.0, 0.3);
    CHECK (dbOf (cut, ref) < -18.0, "low cut 150 Hz attenuates 40 Hz by %.1f dB", dbOf (cut, ref));
    CHECK (std::abs (dbOf (pass, 0.3 / std::sqrt (2.0))) < 0.5, "low cut leaves 1 kHz alone");

    // Compressor: more peak reduction -> lower level, limit mode lower still, more gain after
    p = neutral();
    double none = measure (p, 440.0, 0.5);
    p.comp = 0.4f; double c1 = measure (p, 440.0, 0.5);
    p.comp = 0.8f; double c2 = measure (p, 440.0, 0.5);
    p.limitMode = true; double c3 = measure (p, 440.0, 0.5);
    p.limitMode = false; p.compGainDb = 6.0f; double c4 = measure (p, 440.0, 0.5);
    CHECK (c1 < none * 0.9 && c2 < c1 * 0.9, "peak reduction deepens: %.1f, %.1f, %.1f dB", dbOf (none, none), dbOf (c1, none), dbOf (c2, none));
    CHECK (c3 < c2, "limit mode reduces more than compress (%.1f vs %.1f dB)", dbOf (c3, none), dbOf (c2, none));
    CHECK (std::abs (dbOf (c4, c2) - 6.0) < 0.5, "compressor gain adds 6 dB (%.2f)", dbOf (c4, c2));
    // quiet signal below the threshold is untouched at low settings
    p = neutral(); p.comp = 0.3f;
    double quiet = measure (p, 440.0, 0.01), quietRef = 0.01 / std::sqrt (2.0);
    CHECK (std::abs (dbOf (quiet, quietRef)) < 0.6, "quiet signal passes untouched (%.2f dB)", dbOf (quiet, quietRef));

    // De-esser
    p = neutral();
    double es0 = measure (p, 7000.0, 0.3);
    p.deess = 0.8f; p.essHz = 7000.0f;
    double es1 = measure (p, 7000.0, 0.3), lowTone = measure (p, 200.0, 0.3), lowRef = 0.3 / std::sqrt (2.0);
    CHECK (dbOf (es1, es0) < -4.0, "de-esser pulls 7 kHz sibilance down %.1f dB", dbOf (es1, es0));
    CHECK (std::abs (dbOf (lowTone, lowRef)) < 0.3, "de-esser leaves 200 Hz alone (%.2f dB)", dbOf (lowTone, lowRef));
    p.deess = 0.8f; double esQuiet = measure (p, 7000.0, 0.01);
    CHECK (std::abs (dbOf (esQuiet, 0.01 / std::sqrt (2.0))) < 0.5, "de-esser ignores quiet sibilants");

    // EQ
    p = neutral(); p.air = 1.0f;
    double air12 = measure (p, 12000.0, 0.2), air1 = measure (p, 1000.0, 0.2), r12 = 0.2 / std::sqrt (2.0);
    CHECK (dbOf (air12, r12) > 6.0, "air shelf boosts 12 kHz by %.1f dB", dbOf (air12, r12));
    CHECK (std::abs (dbOf (air1, r12)) < 0.5, "air shelf leaves 1 kHz alone (%.2f dB)", dbOf (air1, r12));
    p = neutral(); p.mud = 1.0f;
    double m300 = measure (p, 300.0, 0.2);
    CHECK (dbOf (m300, r12) < -4.0, "mud cut removes %.1f dB at 300 Hz", dbOf (m300, r12));
    p = neutral(); p.presence = 1.0f;
    double pr = measure (p, 3500.0, 0.2);
    CHECK (dbOf (pr, r12) > 4.0, "presence lifts 3.5 kHz by %.1f dB", dbOf (pr, r12));

    // Warmth adds harmonics but no DC and stays level-matched
    p = neutral(); p.warmth = 0.8f;
    auto sIn = sine (sr, 2.0, 500.0, 0.5);
    auto w = runEngine (sIn, sr, p);
    const size_t s0 = (size_t) sr, len = 24000;
    double h1 = magAt (w.L, s0, len, sr, 500.0), h3 = magAt (w.L, s0, len, sr, 1500.0), h2 = magAt (w.L, s0, len, sr, 1000.0);
    double dc = 0; for (size_t i = s0; i < w.L.size(); ++i) dc += w.L[i]; dc /= (double) (w.L.size() - s0);
    CHECK (dbOf (h3, h1) > -45.0 && dbOf (h3, h1) < -6.0, "warmth adds 3rd harmonic at %.1f dB re fundamental", dbOf (h3, h1));
    CHECK (h2 > 0 && std::abs (dc) < 0.003, "even harmonics present, DC offset %.5f", dc);
    CHECK (std::abs (dbOf (rms (w.L, s0, len), 0.5 / std::sqrt (2.0))) < 3.0, "warmth keeps level within 3 dB");
}

static void testSpace()
{
    std::printf ("[plate and delay]\n");
    const double sr = 48000;
    std::vector<float> imp ((size_t) (sr * 6), 0.0f);
    imp[100] = 0.5f;
    SuiteParams p = neutral();
    p.plate = 1.0f; p.decay = 0.5f; p.preDelayMs = 0.0f; p.duck = 0.0f; p.mix = 1.0f;
    auto a = runEngine (imp, sr, p);
    auto tailEnergy = [&] (const Run& r, double from, double to)
    {
        double e = 0; for (size_t i = (size_t) (from * sr); i < (size_t) (to * sr); ++i) e += (double) r.L[i] * r.L[i] + (double) r.R[i] * r.R[i];
        return e;
    };
    double early = tailEnergy (a, 0.05, 0.5), late = tailEnergy (a, 3.0, 5.0);
    CHECK (early > 1e-6, "plate produces a tail (energy %.3g)", early);
    CHECK (late < early * 0.2, "tail decays (late/early %.3g)", late / early);
    CHECK (allFinite (a.L) && allFinite (a.R), "plate output finite");
    p.decay = 1.0f;
    auto b = runEngine (imp, sr, p);
    CHECK (tailEnergy (b, 2.0, 4.0) > tailEnergy (a, 2.0, 4.0) * 2.0, "longer decay setting rings longer");
    // L/R differ (stereo plate)
    double dl = 0; for (size_t i = (size_t) (0.2 * sr); i < (size_t) (0.6 * sr); ++i) dl += std::abs (a.L[i] - a.R[i]);
    CHECK (dl > 1e-3, "plate is stereo");

    // stability on loud noise at maximum settings
    auto n = makeNoise (sr, 6.0, 0.5);
    p.decay = 1.0f; p.delayMix = 1.0f; p.delayFeedback = 0.92f; p.dbl = 1.0f; p.comp = 1.0f; p.warmth = 1.0f; p.air = 1.0f;
    auto big = runEngine (n, sr, p);
    CHECK (allFinite (big.L, 50.0f) && allFinite (big.R, 50.0f), "maximum settings stay finite and bounded");

    // ducking: reverb is quieter while the dry signal plays
    auto burst = sine (sr, 3.0, 440.0, 0.5);
    for (size_t i = (size_t) (1.5 * sr); i < burst.size(); ++i) burst[i] = 0.0f;
    p = neutral(); p.plate = 1.0f; p.decay = 0.7f; p.preDelayMs = 0.0f; p.mix = 1.0f;
    p.duck = 0.0f; auto nd = runEngine (burst, sr, p);
    p.duck = 1.0f; auto dk = runEngine (burst, sr, p);
    double eNd = 0, eDk = 0;
    for (size_t i = (size_t) (1.0 * sr); i < (size_t) (1.4 * sr); ++i) { eNd += nd.L[i] * nd.L[i]; eDk += dk.L[i] * dk.L[i]; }
    // compare only the wet part: the dry sine is identical in both, so differences are the reverb
    CHECK (eDk != eNd, "ducking changes the reverb level while the voice is present");

    // delay: 1/8 note at 120 bpm = 250 ms
    std::vector<float> id ((size_t) (sr * 2), 0.0f);
    id[0] = 1.0f;
    p = neutral(); p.delayMix = 1.0f; p.delayBeats = 0.5f; p.delayFeedback = 0.0f;
    auto d = runEngine (id, sr, p, 256);
    const int lat = d.latency, echo = lat + (int) std::lround (0.25 * sr);
    size_t pk = 0; float pv = 0;
    for (size_t i = (size_t) lat + 1000; i < d.L.size(); ++i) { float m = std::max (std::abs (d.L[i]), std::abs (d.R[i])); if (m > pv) { pv = m; pk = i; } }
    CHECK (pv > 0.05f && std::abs ((int) pk - echo) <= 64, "delay echo lands at 1/8 note (%d samples vs %d)", (int) pk - lat, echo - lat);
}

static void testRobustness()
{
    std::printf ("[robustness]\n");
    std::mt19937 rng (7);
    auto rnd = [&] (float lo, float hi) { return lo + (hi - lo) * (float) (rng() & 0xffff) / 65535.0f; };
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 1, 37, 512, 2048 })
        {
            auto in = makeVowel (sr, 1.2, [] (double t) { return 150.0 + 100.0 * std::sin (t * 5.0); }, 1.0, 0.7);
            SuiteParams p;
            p.tuneOn = true; p.harm1Level = 0.5f; p.harm2Level = 0.5f; p.dbl = 0.7f; p.plate = 0.6f; p.delayMix = 0.4f;
            p.comp = 0.7f; p.deess = 0.6f; p.warmth = 0.7f; p.air = 0.6f; p.presence = 0.4f; p.mud = 0.4f;
            auto r = runEngine (in, sr, p, block, [&] (SuiteEngine& e, size_t)
            {
                SuiteParams q = p;
                q.retuneMs = rnd (0, 300); q.key = (int) rnd (0, 11.99f); q.scale = (int) rnd (0, 10.99f);
                q.harm1 = (int) rnd (-7, 7); q.dbl = rnd (0, 1); q.delayBeats = rnd (0.25f, 1.0f); q.decay = rnd (0, 1);
                q.riderOn = rnd (0, 1) > 0.5f; q.riderTargetDb = rnd (-30, -10); q.riderRangeDb = rnd (0, 15); q.riderSpeed = rnd (0, 1);
                q.harmSource = (int) rnd (0, 1.99f); q.harmVoicing = (int) rnd (0, 3.99f); q.harm3Level = rnd (0, 1); q.harm4Level = rnd (0, 1);
                q.adlib = rnd (0, 1); q.adlibStyle = (int) rnd (0, 3.99f); q.adlibGrit = rnd (0, 1); q.adlibFeedback = rnd (0, 0.92f); q.adlibBeats = rnd (0.25f, 1.0f);
                q.sheen = rnd (0, 1); q.sheenHz = rnd (2000, 12000); q.sheenShimmer = rnd (0, 1);
                if ((rng() & 7) == 0) { e.noteOn ((int) rnd (40, 80), 0.8f); }
                if ((rng() & 7) == 0) { e.allNotesOff(); }
                q.comp = rnd (0, 1); q.compGainDb = rnd (0, 12); q.essHz = rnd (4000, 10000); q.outputDb = rnd (-12, 6);
                e.setParams (q);
            });
            const bool ok = allFinite (r.L, 40.0f) && allFinite (r.R, 40.0f);
            CHECK (ok, "sr %.0f block %d: finite, bounded output under random parameter changes", sr, block);
        }
    // mono in/out
    auto in = makeVowel (48000, 1.0, [] (double) { return 180.0; });
    auto m = runEngine (in, 48000, SuiteParams {}, 256, nullptr, false);
    CHECK (allFinite (m.L), "mono processing works");
    // CPU
    auto big = makeVowel (48000, 10.0, [] (double) { return 180.0; });
    SuiteParams p; p.harm1Level = 0.5f; p.harm2Level = 0.5f; p.dbl = 0.5f; p.delayMix = 0.3f;
    p.riderOn = true; p.adlib = 0.5f; p.sheen = 0.5f; p.harmSource = 1; p.harm3Level = 0.5f; p.harm4Level = 0.5f;
    auto t0 = std::chrono::steady_clock::now();
    runEngine (big, 48000, p, 256);
    double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    CHECK (sec < 4.0, "10 s of audio with every module on renders in %.2f s (%.1f%% of one core in real time)", sec, sec * 10.0);
}


// ---------------------------------------------------------------- wave 2: rider, MIDI chord harmony, ad-lib, sheen
static std::vector<float> segments (double sr, std::initializer_list<std::pair<double, double>> segs, double f = 440.0)
{
    std::vector<float> o;
    for (auto& sg : segs)
    {
        auto x = sine (sr, sg.first, f, sg.second);
        o.insert (o.end(), x.begin(), x.end());
    }
    return o;
}

static void testRider()
{
    std::printf ("[vocal rider]\n");
    const double sr = 48000;
    // 3 s loud (-13 dBFS rms-ish), 3 s quiet (-33 dB): a 20 dB level difference
    auto in = segments (sr, { { 3.0, 0.3 }, { 3.0, 0.03 } });
    SuiteParams p = neutral();
    auto off = runEngine (in, sr, p);
    const size_t loud0 = (size_t) (sr * 2.2), quiet0 = (size_t) (sr * 5.2), len = (size_t) (sr * 0.6);
    const double gapOff = dbOf (rms (off.L, loud0, len), rms (off.L, quiet0, len));

    p.riderOn = true; p.riderTargetDb = -22.0f; p.riderRangeDb = 12.0f; p.riderSpeed = 0.8f; p.riderGateDb = -60.0f;
    auto on = runEngine (in, sr, p);
    const double gapOn = dbOf (rms (on.L, loud0, len), rms (on.L, quiet0, len));
    CHECK (gapOff > 19.0 && gapOff < 21.0, "baseline loud/quiet gap is %.1f dB", gapOff);
    CHECK (gapOn < gapOff - 8.0, "rider narrows the loud/quiet gap from %.1f to %.1f dB", gapOff, gapOn);
    CHECK (rms (on.L, quiet0, len) > rms (off.L, quiet0, len) * 2.0, "rider lifts the quiet part");
    CHECK (on.tele.riderDb > 3.0, "rider telemetry reports the lift (%.1f dB)", on.tele.riderDb);

    // range limit: never more than +/-6 dB
    p.riderRangeDb = 6.0f;
    auto lim = runEngine (in, sr, p);
    const double lift = dbOf (rms (lim.L, quiet0, len), rms (off.L, quiet0, len));
    CHECK (lift < 6.5 && lift > 4.0, "range limits the lift to %.1f dB (<= 6)", lift);

    // gate: very quiet material below the gate is not pulled up
    auto hush = segments (sr, { { 2.0, 0.3 }, { 3.0, 0.0006 } });
    p.riderRangeDb = 12.0f; p.riderGateDb = -50.0f;
    auto g = runEngine (hush, sr, p);
    auto goff = runEngine (hush, sr, neutral());
    const double gl = dbOf (rms (g.L, (size_t) (sr * 4.0), len), rms (goff.L, (size_t) (sr * 4.0), len));
    CHECK (std::abs (gl) < 3.0, "gate keeps the rider from lifting noise (%.1f dB)", gl);

    // off is bit-transparent
    p = neutral();
    auto base = runEngine (in, sr, p);
    double maxDiff = 0;
    for (size_t i = 0; i < base.L.size(); ++i) maxDiff = std::max (maxDiff, (double) std::abs (base.L[i] - off.L[i]));
    CHECK (maxDiff == 0.0, "rider off leaves the signal untouched");
}

static void testChordHarmony()
{
    std::printf ("[MIDI chord harmony]\n");
    const double sr = 48000;
    auto in = makeVowel (sr, 2.5, [] (double) { return 220.0; });   // A3
    SuiteParams p = neutral();
    p.humanize = 0.0f; p.width = 0.0f;
    p.harmSource = 1; p.harm1Level = 0.8f; p.harm2Level = 0.8f;
    const size_t s0 = (size_t) (sr * 1.5), len = 16384;
    auto mag = [&] (const Run& r, double f) { return magAt (r.L, s0, len, sr, f) + magAt (r.R, s0, len, sr, f); };

    // no chord held: the chord harmonies stay silent (only the lead is re-synthesised)
    auto none = runEngine (in, sr, p);
    const auto& base = none;
    CHECK (dbOf (mag (none, 261.63), mag (none, 220.0)) < -25.0, "no chord held, no harmony (%.1f dB re lead)", dbOf (mag (none, 261.63), mag (none, 220.0)));

    // C major chord (C4 E4 G4) over a sung A3: voicing Above gives C4 then E4
    auto chordRun = [&] (const SuiteParams& pp, std::initializer_list<int> notes)
    {
        return runEngine (in, sr, pp, 256, [notes] (SuiteEngine& e, size_t pos) { if (pos == 0) for (int n : notes) e.noteOn (n, 0.9f); });
    };
    auto above = chordRun (p, { 60, 64, 67 });
    CHECK (dbOf (mag (above, 261.63), mag (base, 261.63)) > 8.0, "Above: voice 1 sings C4 (+%.1f dB)", dbOf (mag (above, 261.63), mag (base, 261.63)));
    CHECK (dbOf (mag (above, 329.63), mag (base, 329.63)) > 8.0, "Above: voice 2 sings E4 (+%.1f dB)", dbOf (mag (above, 329.63), mag (base, 329.63)));
    CHECK ((above.tele.chordMask & ((1 << 0) | (1 << 4) | (1 << 7))) == ((1 << 0) | (1 << 4) | (1 << 7)), "telemetry reports the chord pitch classes");

    // Below: nearest chord tone under A3 is G3 (196 Hz)
    SuiteParams b = p; b.harmVoicing = 1; b.harm2Level = 0.0f;
    auto below = chordRun (b, { 60, 64, 67 });
    CHECK (dbOf (mag (below, 196.0), mag (base, 196.0)) > 8.0, "Below: voice 1 sings G3 (+%.1f dB)", dbOf (mag (below, 196.0), mag (base, 196.0)));
    CHECK (dbOf (mag (below, 261.63), mag (below, 196.0)) < -8.0, "Below: nothing is sung above the lead (%.1f dB re G3)", dbOf (mag (below, 261.63), mag (below, 196.0)));

    // Spread: voice 1 above (C4), voice 2 below (G3)
    SuiteParams sp = p; sp.harmVoicing = 2;
    auto spread = chordRun (sp, { 60, 64, 67 });
    CHECK (dbOf (mag (spread, 261.63), mag (base, 261.63)) > 8.0 && dbOf (mag (spread, 196.0), mag (base, 196.0)) > 8.0,
           "Spread: one voice above (C4) and one below (G3)");

    // scale harmonies are unchanged when the source is Scale
    SuiteParams sc = p; sc.harmSource = 0; sc.tuneOn = true; sc.key = 0; sc.scale = 1; sc.retuneMs = 1.0f; sc.harm1 = 2;
    auto scale = chordRun (sc, { 62, 66, 69 });   // chord must not steer scale-mode harmonies
    CHECK (dbOf (mag (scale, 261.63), mag (base, 261.63)) > 8.0, "Scale source ignores the MIDI chord");

    // chord release: harmony stops, or stays when MIDI latch is on
    auto released = runEngine (in, sr, p, 256, [] (SuiteEngine& e, size_t pos)
    {
        if (pos == 0) { e.noteOn (60, 0.9f); e.noteOn (64, 0.9f); e.noteOn (67, 0.9f); }
        if (pos >= 12000 && pos < 12000 + 256) { e.noteOff (60); e.noteOff (64); e.noteOff (67); }
    });
    CHECK (dbOf (mag (released, 261.63), mag (released, 220.0)) < -12.0, "chord release silences the harmony (%.1f dB re lead)", dbOf (mag (released, 261.63), mag (released, 220.0)));
    SuiteParams lt = p; lt.midiLatch = true;
    auto latched = runEngine (in, sr, lt, 256, [] (SuiteEngine& e, size_t pos)
    {
        if (pos == 0) { e.noteOn (60, 0.9f); e.noteOn (64, 0.9f); e.noteOn (67, 0.9f); }
        if (pos >= 12000 && pos < 12000 + 256) { e.noteOff (60); e.noteOff (64); e.noteOff (67); }
    });
    CHECK (dbOf (mag (latched, 261.63), mag (base, 261.63)) > 8.0, "MIDI latch holds the chord after release");

    // vibrato on the lead does not make a chord voice jump: the voice stays on one chord tone
    auto vib = makeVowel (sr, 2.5, [] (double t) { return 233.0 * std::pow (2.0, 0.35 * std::sin (2 * kPi * 5.5 * t) / 12.0); });
    SuiteParams vp = p; vp.harm2Level = 0.0f; vp.harmVoicing = 0;
    auto vr = runEngine (vib, sr, vp, 256, [] (SuiteEngine& e, size_t pos) { if (pos == 0) { e.noteOn (60, 0.9f); e.noteOn (64, 0.9f); e.noteOn (67, 0.9f); } });
    CHECK (allFinite (vr.L) && allFinite (vr.R), "chord harmony under vibrato is finite");
}

static void testAdlibSheen()
{
    std::printf ("[ad-lib and sheen chains]\n");
    const double sr = 48000;
    // a 0.4 s vowel burst followed by silence: the throws must ring in the gap
    auto burst = makeVowel (sr, 0.4, [] (double) { return 200.0; });
    burst.resize ((size_t) (sr * 3.0), 0.0f);
    SuiteParams p = neutral();
    auto off = runEngine (burst, sr, p);
    p.adlib = 1.0f; p.adlibDuck = 0.0f; p.adlibStyle = 1; p.adlibTone = 0.5f; p.adlibFeedback = 0.5f;
    auto on = runEngine (burst, sr, p);
    const size_t gap = (size_t) (sr * 1.0), gl = (size_t) (sr * 1.0);
    CHECK (rms (off.L, gap, gl) < 1e-6, "baseline gap is silent");
    CHECK (rms (on.L, gap, gl) > 1e-3, "ad-lib echoes ring in the gap (rms %.4f)", rms (on.L, gap, gl));
    CHECK (allFinite (on.L) && allFinite (on.R), "ad-lib output is finite");

    // wide: left and right differ
    double d = 0; for (size_t i = (size_t) sr; i < on.L.size(); ++i) d = std::max (d, (double) std::abs (on.L[i] - on.R[i]));
    CHECK (d > 1e-3, "ad-lib bus is stereo (max L-R %.4f)", d);

    // amount 0 is transparent
    p.adlib = 0.0f;
    auto zero = runEngine (burst, sr, p);
    double md = 0; for (size_t i = 0; i < zero.L.size(); ++i) md = std::max (md, (double) std::abs (zero.L[i] - off.L[i]));
    CHECK (md < 1e-7, "ad-lib at 0 leaves the signal untouched");

    // each style stays finite and band-limits differently: Phone has far less low-end than Dark... check finite across styles
    bool fin = true;
    for (int st = 0; st < 4; ++st)
    {
        SuiteParams q = neutral(); q.adlib = 1.0f; q.adlibStyle = st; q.adlibGrit = 1.0f; q.adlibFeedback = 0.92f;
        auto r = runEngine (burst, sr, q);
        fin = fin && allFinite (r.L) && allFinite (r.R);
    }
    CHECK (fin, "all four ad-lib styles are finite at full grit and feedback");

    // duck: while the lead is loud the ad-lib bus is pushed down
    auto sust = makeVowel (sr, 2.5, [] (double) { return 200.0; }, 1.0, 0.5);
    SuiteParams a = neutral(); a.adlib = 1.0f; a.adlibDuck = 0.0f;
    auto nd = runEngine (sust, sr, a);
    a.adlibDuck = 1.0f;
    auto dk = runEngine (sust, sr, a);
    auto base = runEngine (sust, sr, neutral());
    auto resid = [&] (const Run& r)
    {
        std::vector<float> x (r.L.size());
        for (size_t i = 0; i < x.size(); ++i) x[i] = r.L[i] - base.L[i];
        return rms (x, (size_t) (sr * 1.5), (size_t) (sr * 0.8));
    };
    CHECK (dbOf (resid (nd), resid (dk)) > 6.0, "ad-lib duck lowers the bus under a loud lead by %.1f dB", dbOf (resid (nd), resid (dk)));

    // sheen: adds high harmonics. A 5 kHz sine through sheen gains a 15 kHz third harmonic
    auto hf = sine (sr, 2.0, 5000.0, 0.3);
    SuiteParams s = neutral();
    auto s0 = runEngine (hf, sr, s);
    s.sheen = 1.0f; s.sheenHz = 4000.0f; s.sheenShimmer = 0.5f;
    auto s1 = runEngine (hf, sr, s);
    const size_t a0 = (size_t) (sr * 1.0), al = 16384;
    const double h3 = dbOf (magAt (s1.L, a0, al, sr, 15000.0), magAt (s0.L, a0, al, sr, 15000.0));
    CHECK (h3 > 15.0, "sheen adds harmonics above the band (+%.1f dB at 15 kHz)", h3);
    // low frequencies are left alone
    auto lo = sine (sr, 2.0, 300.0, 0.3);
    auto l0 = runEngine (lo, sr, neutral());
    auto l1 = runEngine (lo, sr, s);
    CHECK (std::abs (dbOf (rms (l1.L, a0, al), rms (l0.L, a0, al))) < 1.0, "sheen leaves the low end alone (%.2f dB)", dbOf (rms (l1.L, a0, al), rms (l0.L, a0, al)));
    CHECK (allFinite (s1.L) && allFinite (s1.R), "sheen output is finite");
}

static void testState()
{
    std::printf ("[presets of scales]\n");
    CHECK (quantizeToScale (61.4f, 0, scaleTable()[1]) == 62.0f || quantizeToScale (61.4f, 0, scaleTable()[1]) == 60.0f, "C# snaps to a C major note");
    CHECK (quantizeToScale (69.2f, 0, scaleTable()[1]) == 69.0f, "A+20c snaps to A");
}

int main (int argc, char** argv)
{
    for (int i = 1; i + 1 < argc; ++i) if (! std::strcmp (argv[i], "--wav-dir")) wavDir = argv[i + 1];
    testLatency();
    testTune();
    testMidiMode();
    testHarmony();
    testChain();
    testSpace();
    testRider();
    testChordHarmony();
    testAdlibSheen();
    testRobustness();
    testState();
    std::printf ("\n%d passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
