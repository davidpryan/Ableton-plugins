// Engine tests for Physical Strings. Plain C++, returns non-zero on failure.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <vector>
#include "Engine/StringsEngine.h"
#include "Presets.h"

using namespace ps;
static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const char* modelName(int m) { return modelNames()[(size_t) m].c_str(); }
static bool isModalModel(int m) { return m == M_MusicBox || m == M_Kalimba || m == M_Marimba; }

static EngineParams paramsWith(std::initializer_list<std::pair<int, float>> overrides)
{
    auto v = defaultValues();
    v[P_REVERB] = 0; // dry unless a test asks for the room
    for (auto& o : overrides) v[(size_t) o.first] = o.second;
    return EngineParams::fromValues(v.data());
}

struct Render { std::vector<float> l, r; };

static void run(StringsEngine& e, Render& out, size_t frames, int block = 256)
{
    const size_t start = out.l.size();
    out.l.resize(start + frames); out.r.resize(start + frames);
    for (size_t i = 0; i < frames; i += (size_t) block)
    {
        const int n = (int) std::min<size_t>((size_t) block, frames - i);
        e.process(out.l.data() + start + i, out.r.data() + start + i, n);
    }
}

static std::vector<float> mono(const Render& r)
{
    std::vector<float> m(r.l.size());
    for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (r.l[i] + r.r[i]);
    return m;
}
static double rms(const std::vector<float>& x, size_t a, size_t n)
{
    double s = 0; n = std::min(n, x.size() - std::min(a, x.size()));
    for (size_t i = a; i < a + n; ++i) s += (double) x[i] * x[i];
    return n ? std::sqrt(s / (double) n) : 0;
}
static float peak(const Render& r)
{
    float p = 0;
    for (size_t i = 0; i < r.l.size(); ++i) p = std::max(p, std::max(std::abs(r.l[i]), std::abs(r.r[i])));
    return p;
}
static bool finite(const Render& r)
{
    for (size_t i = 0; i < r.l.size(); ++i) if (!std::isfinite(r.l[i]) || !std::isfinite(r.r[i])) return false;
    return true;
}
// fundamental estimate by normalised autocorrelation in [fmin, fmax]
static double pitchOf(const std::vector<float>& x, size_t a, size_t n, double fs, double fmin, double fmax)
{
    const int lagMin = (int) (fs / fmax), lagMax = (int) (fs / fmin);
    std::vector<double> c((size_t) lagMax + 2, 0.0);
    for (int lag = lagMin; lag <= lagMax + 1; ++lag)
    {
        double s = 0, e1 = 0, e2 = 0;
        for (size_t i = a; i < a + n; ++i) { s += (double) x[i] * x[i + (size_t) lag]; e1 += (double) x[i] * x[i]; e2 += (double) x[i + (size_t) lag] * x[i + (size_t) lag]; }
        c[(size_t) lag] = s / std::sqrt(e1 * e2 + 1e-20);
    }
    double gmax = 0; for (int lag = lagMin; lag <= lagMax; ++lag) gmax = std::max(gmax, c[(size_t) lag]);
    int bestLag = -1;
    for (int lag = lagMin + 1; lag <= lagMax; ++lag)
        if (c[(size_t) lag] > 0.9 * gmax && c[(size_t) lag] >= c[(size_t) lag - 1] && c[(size_t) lag] >= c[(size_t) lag + 1]) { bestLag = lag; break; }
    if (bestLag < 0) return 0;
    const double y0 = c[(size_t) bestLag - 1], y1 = c[(size_t) bestLag], y2 = c[(size_t) bestLag + 1];
    const double d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-20);
    return fs / ((double) bestLag + d);
}
// brightness: RMS frequency estimate from the first difference
static double brightness(const std::vector<float>& x, size_t a, size_t n, double fs)
{
    double num = 0, den = 0;
    for (size_t i = a + 1; i < a + n && i < x.size(); ++i) { const double d = x[i] - x[i - 1]; num += d * d; den += (double) x[i] * x[i]; }
    return std::sqrt(num / (den + 1e-20)) * fs / (2 * kPi);
}
// magnitude of one frequency (Goertzel), normalised by length
static double toneMag(const std::vector<float>& x, size_t a, size_t n, double f, double fs)
{
    const double w = kTwoPi * f / fs, c = 2 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = a; i < a + n; ++i)
    {
        const double hann = 0.5 - 0.5 * std::cos(kTwoPi * (double) (i - a) / (double) n);
        const double s0 = x[i] * hann + c * s1 - s2; s2 = s1; s1 = s0;
    }
    return std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / (double) n;
}

// frequency of the strongest component within +-60 cents of fc
static double peakFreq(const std::vector<float>& x, size_t a, size_t n, double fc, double fs)
{
    double best = 0, bestF = fc;
    for (double c = -60; c <= 60; c += 0.5)
    {
        const double f = fc * std::pow(2.0, c / 1200.0);
        const double m = toneMag(x, a, n, f, fs);
        if (m > best) { best = m; bestF = f; }
    }
    return bestF;
}
// level of a modal instrument's first overtone relative to its fundamental
static double overtoneRatio(int model, const std::vector<float>& x, size_t a, size_t n, double f0, double fs)
{
    const double ratio = model == M_MusicBox ? 6.267 : model == M_Kalimba ? 5.93 : 3.99;
    return toneMag(x, a, n, f0 * ratio, fs) / (toneMag(x, a, n, f0, fs) + 1e-12);
}

static Render pluck(int model, int note, float vel, std::initializer_list<std::pair<int, float>> extra, double secs, double fs = 48000)
{
    StringsEngine e; e.prepare(fs, 512);
    auto v = defaultValues();
    v[P_REVERB] = 0; v[P_MODEL] = (float) model; v[P_DRIFT] = 0;
    for (auto& o : extra) v[(size_t) o.first] = o.second;
    e.setParams(EngineParams::fromValues(v.data()));
    Render out;
    e.noteOn(note, vel);
    run(e, out, (size_t) (secs * fs));
    return out;
}

//==============================================================================
static void testEveryModelSounds()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int m = 0; m < kNumModels; ++m)
        {
            StringsEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m } }));
            Render out;
            for (int note : { 24, 36, 48, 60, 72, 84, 96, 108 })
            {
                e.noteOn(note, 0.8f);
                run(e, out, (size_t) (0.15 * fs));
                e.noteOff(note);
            }
            run(e, out, (size_t) (0.5 * fs));
            CHECK(finite(out), "%s fs %.0f: non-finite output", modelName(m), fs);
            const float p = peak(out);
            CHECK(p > 0.05f && p < 1.0f, "%s fs %.0f: peak %.4f out of range", modelName(m), fs, p);
        }
}

static void testLevelsBalanced()
{
    // one mezzo-forte middle-C note should land in a similar loudness range for every instrument
    double lo = 1e9, hi = 0;
    for (int m = 0; m < kNumModels; ++m)
    {
        auto out = pluck(m, 60, 0.7f, {}, 0.6);
        const double r = rms(mono(out), 0, (size_t) (0.5 * 48000));
        std::printf("  level %-10s rms %.4f peak %.3f\n", modelName(m), r, peak(out));
        lo = std::min(lo, r); hi = std::max(hi, r);
    }
    CHECK(hi / lo < 4.5, "instrument levels too far apart: %.4f to %.4f", lo, hi);
}

static void testPitch()
{
    const double fs = 48000;
    for (int m = 0; m < kNumModels; ++m)
        for (int note : { 45, 57, 69, 76 })
        {
            auto out = pluck(m, note, 0.6f, { { P_CHARACTER, 0 }, { P_NOISE, 0 }, { P_BODY, 0 } }, 0.7);
            const double expect = 440.0 * std::pow(2.0, (note - 69) / 12.0);
            // modal instruments are inharmonic: check the fundamental mode itself
            const double f = isModalModel(m) ? peakFreq(mono(out), (size_t) (0.1 * fs), 16384, expect, fs)
                                             : pitchOf(mono(out), (size_t) (0.15 * fs), 4096, fs, expect * 0.7, expect * 1.4);
            const double cents = 1200.0 * std::log2(f / expect);
            CHECK(std::abs(cents) < 6.0, "%s note %d: pitch %.2f Hz, expected %.2f (%.1f cents)", modelName(m), note, f, expect, cents);
        }
    // the jawari bridge must not pull the tanpura out of tune
    for (int note : { 48, 55, 60 })
    {
        auto out = pluck(M_Tanpura, note, 0.8f, { { P_CHARACTER, 90 }, { P_NOISE, 0 } }, 1.2);
        const double expect = 440.0 * std::pow(2.0, (note - 69) / 12.0);
        const double f = pitchOf(mono(out), (size_t) (0.6 * fs), 8192, fs, expect * 0.7, expect * 1.4);
        const double cents = 1200.0 * std::log2(f / expect);
        CHECK(std::abs(cents) < 10.0, "tanpura jawari note %d: %.1f cents off", note, cents);
    }
}

static void testTuneAndBend()
{
    const double fs = 48000;
    StringsEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_TUNE, 50 } }));
    CHECK(std::abs(1200 * std::log2(e.noteFrequency(69) / 440.0) - 50) < 0.1, "tune: %.3f", e.noteFrequency(69));
    for (int m : { M_Kalimba, M_Harp })
    {
        StringsEngine b; b.prepare(fs, 512);
        b.setParams(paramsWith({ { P_MODEL, (float) m }, { P_CHARACTER, 0 }, { P_NOISE, 0 } }));
        b.pitchBend(16383);
        Render out; b.noteOn(57, 0.7f); run(b, out, (size_t) (0.6 * fs));
        const double expect = 220.0 * std::pow(2.0, 2.0 * 8191.0 / 8192.0 / 12.0);
        const double f = pitchOf(mono(out), (size_t) (0.15 * fs), 4096, fs, expect * 0.7, expect * 1.4);
        CHECK(std::abs(1200 * std::log2(f / expect)) < 6, "%s bend: %.2f Hz, expected %.2f", modelName(m), f, expect);
    }
}

static void testVelocityAndHardness()
{
    const double fs = 48000;
    for (int m = 0; m < kNumModels; ++m)
    {
        double prevRms = 0, prevBright = 0;
        for (float v : { 0.2f, 0.5f, 0.95f })
        {
            auto x = mono(pluck(m, 60, v, { { P_NOISE, 0 }, { P_CHARACTER, 0 } }, 0.3));
            const double r = rms(x, 0, (size_t) (0.25 * fs));
            const double b = brightness(x, 0, (size_t) (0.08 * fs), fs);
            CHECK(r > prevRms * 1.2, "%s: louder velocity should be louder (%.5f vs %.5f)", modelName(m), r, prevRms);
            CHECK(b >= prevBright * 0.98, "%s: harder playing should be brighter (%.0f vs %.0f)", modelName(m), b, prevBright);
            prevRms = r; prevBright = b;
        }
        auto soft = mono(pluck(m, 60, 0.7f, { { P_HARDNESS, 0 }, { P_NOISE, 0 }, { P_CHARACTER, 0 } }, 0.2));
        auto hard = mono(pluck(m, 60, 0.7f, { { P_HARDNESS, 100 }, { P_NOISE, 0 }, { P_CHARACTER, 0 } }, 0.2));
        const double bs = brightness(soft, 0, (size_t) (0.08 * fs), fs), bh = brightness(hard, 0, (size_t) (0.08 * fs), fs);
        CHECK(bh > bs * 1.25, "%s: hardness should brighten (%.0f vs %.0f)", modelName(m), bh, bs);
    }
}

static void testDecayAndDamping()
{
    const double fs = 48000;
    for (int m = 0; m < kNumModels; ++m)
    {
        auto shortD = mono(pluck(m, 60, 0.7f, { { P_DECAY, 40 }, { P_NOISE, 0 } }, 1.5));
        auto longD = mono(pluck(m, 60, 0.7f, { { P_DECAY, 250 }, { P_NOISE, 0 } }, 1.5));
        const double a = rms(shortD, (size_t) (1.2 * fs), (size_t) (0.25 * fs)) / (rms(shortD, 0, (size_t) (0.1 * fs)) + 1e-12);
        const double b = rms(longD, (size_t) (1.2 * fs), (size_t) (0.25 * fs)) / (rms(longD, 0, (size_t) (0.1 * fs)) + 1e-12);
        CHECK(b > a * 2.0, "%s: more decay should ring longer (%.4f vs %.4f)", modelName(m), b, a);

        auto lowDamp = mono(pluck(m, 60, 0.7f, { { P_DAMPING, 0 }, { P_NOISE, 0 }, { P_CHARACTER, 0 } }, 0.8));
        auto highDamp = mono(pluck(m, 60, 0.7f, { { P_DAMPING, 100 }, { P_NOISE, 0 }, { P_CHARACTER, 0 } }, 0.8));
        double bl, bh;
        if (isModalModel(m))
        {
            bl = overtoneRatio(m, lowDamp, (size_t) (0.1 * fs), 16384, 261.63, fs);
            bh = overtoneRatio(m, highDamp, (size_t) (0.1 * fs), 16384, 261.63, fs);
        }
        else
        {
            bl = brightness(lowDamp, (size_t) (0.4 * fs), (size_t) (0.3 * fs), fs);
            bh = brightness(highDamp, (size_t) (0.4 * fs), (size_t) (0.3 * fs), fs);
        }
        CHECK(bh < bl * 0.85, "%s: damping should darken the tail (%.0f vs %.0f)", modelName(m), bh, bl);
    }
}

static void testReleaseRingAndPedal()
{
    const double fs = 48000;
    for (int m = 0; m < kNumModels; ++m)
    {
        // Ring (default): key up leaves the note ringing
        {
            StringsEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_NOISE, 0 }, { P_DECAY, 200 } }));
            Render out; e.noteOn(60, 0.8f); run(e, out, (size_t) (0.2 * fs));
            const double held = rms(mono(out), (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            e.noteOff(60); run(e, out, (size_t) (0.3 * fs));
            const double after = rms(mono(out), out.l.size() - (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            CHECK(after > held * 0.15, "%s: ring mode should keep ringing after key up (%.5f vs %.5f)", modelName(m), after, held);
        }
        // Release time: key up damps the note
        {
            StringsEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_NOISE, 0 }, { P_RELEASE, 100 } }));
            Render out; e.noteOn(60, 0.8f); run(e, out, (size_t) (0.2 * fs));
            const double held = rms(mono(out), (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            e.noteOff(60); run(e, out, (size_t) (0.8 * fs));
            const double after = rms(mono(out), out.l.size() - (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            CHECK(after < held * 0.01, "%s: release should damp (%.6f vs %.6f)", modelName(m), after, held);
            CHECK(e.activeVoices() == 0, "%s: %d voices still active after release", modelName(m), e.activeVoices());
        }
        // Sustain pedal holds a damped note until it lifts
        {
            StringsEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_NOISE, 0 }, { P_RELEASE, 100 }, { P_DECAY, 200 } }));
            Render out; e.controller(64, 127);
            e.noteOn(60, 0.8f); run(e, out, (size_t) (0.2 * fs));
            const double held = rms(mono(out), (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            e.noteOff(60); run(e, out, (size_t) (0.3 * fs));
            const double sustained = rms(mono(out), out.l.size() - (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            CHECK(sustained > held * 0.15, "%s: pedal should sustain (%.5f vs %.5f)", modelName(m), sustained, held);
            e.controller(64, 0); run(e, out, (size_t) (0.8 * fs));
            const double after = rms(mono(out), out.l.size() - (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            CHECK(after < held * 0.01, "%s: pedal up should damp (%.6f)", modelName(m), after);
        }
    }
}

static void testCharacterControls()
{
    const double fs = 48000;
    // music box: a second detuned tooth makes the note beat
    {
        auto plain = mono(pluck(M_MusicBox, 72, 0.7f, { { P_CHARACTER, 0 }, { P_NOISE, 0 }, { P_DECAY, 300 } }, 2.0));
        auto shim = mono(pluck(M_MusicBox, 72, 0.7f, { { P_CHARACTER, 100 }, { P_NOISE, 0 }, { P_DECAY, 300 } }, 2.0));
        auto wobble = [&](const std::vector<float>& x)
        {
            // spread of the 20 ms RMS envelope around a smooth decay
            std::vector<double> envs;
            for (size_t a = (size_t) (0.2 * fs); a + 960 < x.size(); a += 960) envs.push_back(std::log(rms(x, a, 960) + 1e-9));
            double dev = 0;
            for (size_t i = 1; i + 1 < envs.size(); ++i) dev += std::abs(envs[i] - 0.5 * (envs[i - 1] + envs[i + 1]));
            return dev / (double) envs.size();
        };
        const double wp = wobble(plain), ws = wobble(shim);
        CHECK(ws > wp * 3 && ws > 0.01, "music box shimmer should beat (%.4f vs %.4f)", ws, wp);
    }
    // kalimba: buzz adds high-frequency rattle
    {
        auto plain = mono(pluck(M_Kalimba, 60, 0.9f, { { P_CHARACTER, 0 }, { P_NOISE, 0 } }, 0.4));
        auto buzz = mono(pluck(M_Kalimba, 60, 0.9f, { { P_CHARACTER, 100 }, { P_NOISE, 0 } }, 0.4));
        const double bp = brightness(plain, (size_t) (0.05 * fs), (size_t) (0.2 * fs), fs);
        const double bb = brightness(buzz, (size_t) (0.05 * fs), (size_t) (0.2 * fs), fs);
        CHECK(bb > bp * 1.4, "kalimba buzz should add rattle (%.0f vs %.0f)", bb, bp);
    }
    // harp: wire strings are brighter and their partials stretch sharp (stiffness)
    {
        auto gut = mono(pluck(M_Harp, 45, 0.7f, { { P_CHARACTER, 0 }, { P_NOISE, 0 } }, 1.0));
        auto wire = mono(pluck(M_Harp, 45, 0.7f, { { P_CHARACTER, 100 }, { P_NOISE, 0 } }, 1.0));
        const double f0 = 110.0;
        // the 8th harmonic: find where its energy actually sits
        auto peakNear = [&](const std::vector<float>& x, double fc)
        {
            double best = 0, bestF = fc;
            for (double f = fc * 0.97; f <= fc * 1.06; f += 0.5)
            {
                const double mag = toneMag(x, (size_t) (0.1 * fs), 32768, f, fs);
                if (mag > best) { best = mag; bestF = f; }
            }
            return bestF;
        };
        const double hg = peakNear(gut, 8 * f0), hw = peakNear(wire, 8 * f0);
        CHECK(hw > hg * 1.0015, "harp wire should stretch the partials sharp (8th at %.1f vs %.1f Hz)", hw, hg);
        CHECK(brightness(wire, (size_t) (0.3 * fs), (size_t) (0.3 * fs), fs) > brightness(gut, (size_t) (0.3 * fs), (size_t) (0.3 * fs), fs),
              "harp wire should ring brighter");
    }
    // marimba: the tube resonator sustains the fundamental
    {
        auto dry = mono(pluck(M_Marimba, 55, 0.7f, { { P_CHARACTER, 0 }, { P_NOISE, 0 } }, 1.2));
        auto tube = mono(pluck(M_Marimba, 55, 0.7f, { { P_CHARACTER, 100 }, { P_NOISE, 0 } }, 1.2));
        const double f0 = 196.0;
        const double d = toneMag(dry, (size_t) (0.6 * fs), 16384, f0, fs), t = toneMag(tube, (size_t) (0.6 * fs), 16384, f0, fs);
        CHECK(t > d * 2.0, "marimba resonator should sustain the fundamental (%.6f vs %.6f)", t, d);
    }
    // tanpura: the jawari bridge keeps the sound bright and buzzing long after the pluck
    {
        auto plain = mono(pluck(M_Tanpura, 48, 0.8f, { { P_CHARACTER, 0 }, { P_NOISE, 0 } }, 2.5));
        auto jaw = mono(pluck(M_Tanpura, 48, 0.8f, { { P_CHARACTER, 100 }, { P_NOISE, 0 } }, 2.5));
        // harmonics 10 to 20 relative to harmonics 1 to 5, a second and a half after the pluck
        auto upper = [&](const std::vector<float>& x)
        {
            const double f0 = 130.81;
            double lo = 0, hi = 0;
            for (int k = 1; k <= 5; ++k) lo += toneMag(x, (size_t) (1.5 * fs), 16384, f0 * k, fs);
            for (int k = 10; k <= 20; ++k) hi += toneMag(x, (size_t) (1.5 * fs), 16384, f0 * k, fs);
            return hi / (lo + 1e-12);
        };
        const double bp = upper(plain), bj = upper(jaw);
        std::printf("  tanpura harmonics 10-20 after 1.5 s: plain %.3f, jawari %.3f\n", bp, bj);
        CHECK(bj > bp * 2.0, "jawari should keep the upper harmonics buzzing (%.3f vs %.3f)", bj, bp);
    }
}

static void testPosition()
{
    const double fs = 48000;
    for (int m = 0; m < kNumModels; ++m)
    {
        auto a = mono(pluck(m, 60, 0.7f, { { P_POSITION, 0 }, { P_NOISE, 0 }, { P_CHARACTER, 0 } }, 0.4));
        auto b = mono(pluck(m, 60, 0.7f, { { P_POSITION, 100 }, { P_NOISE, 0 }, { P_CHARACTER, 0 } }, 0.4));
        const double ba = isModalModel(m) ? overtoneRatio(m, a, 0, 16384, 261.63, fs) : brightness(a, 0, (size_t) (0.2 * fs), fs);
        const double bb = isModalModel(m) ? overtoneRatio(m, b, 0, 16384, 261.63, fs) : brightness(b, 0, (size_t) (0.2 * fs), fs);
        CHECK(std::abs(std::log(bb / ba)) > 0.15, "%s: position should change the tone (%.0f vs %.0f)", modelName(m), ba, bb);
    }
}

static void testDrone()
{
    const double fs = 48000;
    StringsEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_MODEL, M_Tanpura }, { P_DRONE, 1 }, { P_DRONERATE, 2.0f } }));
    Render out;
    e.noteOn(60, 0.8f);
    CHECK(e.droneRunning() && e.droneRoot() == 60, "drone should start on a held key");
    run(e, out, (size_t) (0.05 * fs));
    float lv[128];
    e.noteLevels(lv);
    CHECK(lv[55] > 0 && lv[60] == 0, "first drone string should be Pa (G below C) and the key itself silent");
    run(e, out, (size_t) (1.5 * fs));
    e.noteLevels(lv);
    CHECK(lv[55] > 0 && lv[60] > 0 && lv[48] > 0, "all drone strings should ring within one cycle");
    CHECK(e.activeVoices() == 4, "drone should use one voice per string, got %d", e.activeVoices());
    run(e, out, (size_t) (4.0 * fs)); // two more cycles: strings are re-plucked, not stacked
    CHECK(e.activeVoices() == 4, "re-plucked drone strings should reuse their voices, got %d", e.activeVoices());
    CHECK(finite(out) && peak(out) < 1.0f, "drone output out of range: %.3f", peak(out));
    const double during = rms(mono(out), out.l.size() - (size_t) (1.0 * fs), (size_t) (1.0 * fs));
    CHECK(during > 0.01, "drone too quiet: %.5f", during);

    // a lower key moves the root
    e.noteOn(57, 0.8f);
    run(e, out, (size_t) (2.2 * fs));
    CHECK(e.droneRoot() == 57, "lowest held key should set the root (%d)", e.droneRoot());
    e.noteLevels(lv);
    CHECK(lv[52] > 0, "drone should follow the new root (Pa of A = E)");
    e.noteOff(57);
    e.noteOff(60);
    CHECK(!e.droneRunning(), "drone should stop when no key is held");

    // Ma tuning and the sustain pedal latch
    StringsEngine m; m.prepare(fs, 512);
    m.setParams(paramsWith({ { P_MODEL, M_Harp }, { P_DRONE, 1 }, { P_DRONETUNING, 1 }, { P_RELEASE, 200 } }));
    Render o2;
    m.controller(64, 127);
    m.noteOn(62, 0.7f);
    run(m, o2, (size_t) (0.05 * fs));
    m.noteLevels(lv);
    CHECK(lv[55] > 0, "Ma tuning: first string should be G below D");
    m.noteOff(62);
    CHECK(m.droneRunning(), "sustain pedal should keep the drone going");
    m.controller(64, 0);
    CHECK(!m.droneRunning(), "pedal up should stop the drone");
    run(m, o2, (size_t) (1.5 * fs));
    CHECK(m.activeVoices() == 0, "released drone strings should be damped, %d left", m.activeVoices());

    // turning the drone off mid-cycle stops it
    StringsEngine t; t.prepare(fs, 512);
    t.setParams(paramsWith({ { P_DRONE, 1 } }));
    t.noteOn(60, 0.7f);
    Render o3; run(t, o3, (size_t) (0.5 * fs));
    t.setParams(paramsWith({ { P_DRONE, 0 } }));
    CHECK(!t.droneRunning(), "switching the drone off should stop it");
}

static void testPolyphonyAndRestrike()
{
    const double fs = 48000;
    StringsEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_MODEL, M_Harp }, { P_POLY, 0 } }));
    Render out;
    for (int i = 0; i < 20; ++i) { e.noteOn(40 + i * 2, 0.7f); run(e, out, 512); }
    run(e, out, 2048);
    CHECK(e.activeVoices() <= 8, "polyphony 8 exceeded: %d", e.activeVoices());
    CHECK(finite(out), "stealing produced non-finite output");

    for (int m = 0; m < kNumModels; ++m)
    {
        StringsEngine r; r.prepare(fs, 512);
        r.setParams(paramsWith({ { P_MODEL, (float) m } }));
        Render o;
        for (int i = 0; i < 6; ++i) { r.noteOn(64, 0.8f); run(r, o, 4096); r.noteOff(64); run(r, o, 2048); }
        CHECK(r.activeVoices() == 1, "%s: re-striking one key should reuse its voice (%d)", modelName(m), r.activeVoices());
        CHECK(finite(o) && peak(o) < 1.0f, "%s: re-strike peak %.3f", modelName(m), peak(o));
    }
}

static void testStability()
{
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> u(0, 1);
    const auto& defs = paramDefs();
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int trial = 0; trial < 10; ++trial)
        {
            auto v = defaultValues();
            for (size_t i = 0; i < v.size(); ++i)
            {
                v[i] = defs[i].min + u(rng) * (defs[i].max - defs[i].min);
                if (defs[i].kind != ParamKind::Float) v[i] = std::round(v[i]);
            }
            if (trial < kNumModels) { v[P_MODEL] = (float) trial; v[P_CHARACTER] = 100; v[P_DECAY] = 400; v[P_DAMPING] = 0; v[P_LEVEL] = 0; }
            StringsEngine e; e.prepare(fs, 1024);
            e.setParams(EngineParams::fromValues(v.data()));
            Render out;
            for (int k = 0; k < 12; ++k)
            {
                const int note = 24 + (int) (u(rng) * 84);
                e.noteOn(note, 0.3f + 0.7f * u(rng));
                if (k % 3 == 0) e.pitchBend((int) (u(rng) * 16383));
                run(e, out, (size_t) (0.07 * fs), 1 + (int) (u(rng) * 1000));
                if (k % 2) e.noteOff(note);
            }
            run(e, out, (size_t) (1.5 * fs));
            CHECK(finite(out), "fs %.0f trial %d: non-finite", fs, trial);
            CHECK(peak(out) < 4.0f, "fs %.0f trial %d (model %d): peak %.3f", fs, trial, (int) v[P_MODEL], peak(out));
        }
}

static void testSilence()
{
    StringsEngine e; e.prepare(48000, 512);
    e.setParams(paramsWith({ { P_REVERB, 80 } }));
    Render out; run(e, out, 48000);
    CHECK(peak(out) == 0.0f, "engine should be silent without notes (%.8f)", peak(out));
    // and voices free themselves once quiet
    StringsEngine f; f.prepare(48000, 512);
    f.setParams(paramsWith({ { P_MODEL, M_MusicBox }, { P_NOISE, 0 }, { P_DECAY, 20 } }));
    f.noteOn(84, 0.8f);
    Render o; run(f, o, 48000 * 4);
    CHECK(f.activeVoices() == 0, "decayed voices should free themselves (%d)", f.activeVoices());
}

static void testPresets()
{
    const double fs = 48000;
    const auto& ps = factoryPresets();
    CHECK(ps.size() >= 30, "expected 30+ factory presets, have %zu", ps.size());
    for (size_t i = 0; i < ps.size(); ++i)
    {
        const auto vals = presetValues(ps[i]);
        CHECK(vals.size() == (size_t) kNumParams, "preset %s: wrong value count", ps[i].name.c_str());
        for (const auto& kv : ps[i].values) CHECK(paramIndex(kv.first) >= 0, "preset %s: unknown id %s", ps[i].name.c_str(), kv.first.c_str());
        StringsEngine e; e.prepare(fs, 512);
        e.setParams(EngineParams::fromValues(vals.data()));
        Render out;
        for (int note : { 48, 55, 60, 67, 72 }) { e.noteOn(note, 0.8f); run(e, out, (size_t) (0.25 * fs)); }
        run(e, out, (size_t) (1.5 * fs));
        for (int note : { 48, 55, 60, 67, 72 }) e.noteOff(note);
        run(e, out, (size_t) (0.5 * fs));
        const float p = peak(out);
        CHECK(finite(out) && p > 0.03f && p < 1.0f, "preset %s: peak %.4f", ps[i].name.c_str(), p);
    }
}

static void testCpu()
{
    const double fs = 48000;
    double worst = 1e9;
    for (int m = 0; m < kNumModels; ++m)
    {
        StringsEngine e; e.prepare(fs, 512);
        e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_REVERB, 30 }, { P_DECAY, 400 }, { P_POLY, 2 }, { P_CHARACTER, 60 } }));
        for (int i = 0; i < 32; ++i) e.noteOn(36 + i * 2, 0.7f);
        std::vector<float> l(512), r(512);
        const auto t0 = std::chrono::steady_clock::now();
        const int blocks = (int) (4.0 * fs / 512);
        for (int b = 0; b < blocks; ++b) e.process(l.data(), r.data(), 512);
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const double x = 4.0 / secs;
        std::printf("  cpu %-10s 32 voices: %.1fx realtime\n", modelName(m), x);
        worst = std::min(worst, x);
    }
    CHECK(worst > 3.0, "too slow: %.2fx realtime", worst);
}

int main()
{
    testEveryModelSounds();
    testLevelsBalanced();
    testPitch();
    testTuneAndBend();
    testVelocityAndHardness();
    testDecayAndDamping();
    testReleaseRingAndPedal();
    testCharacterControls();
    testPosition();
    testDrone();
    testPolyphonyAndRestrike();
    testStability();
    testSilence();
    testPresets();
    testCpu();
    if (failures == 0) std::printf("All Physical Strings engine tests passed\n");
    else std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
