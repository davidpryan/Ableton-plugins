#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Filter Lab DSP: multimode state-variable filter with envelope follower, LFO and
// step-sequencer modulation, input drive, and radio / phone / megaphone voicings.
// Plain float maths with no JUCE dependency so it can be unit-tested without a host.
namespace filterlab
{
constexpr int MaxSteps = 16;
constexpr double kPi = 3.14159265358979323846;
constexpr float ModOctaves = 6.f;       // cutoff swing at 100% modulation amount

enum Mode { LowPass = 0, HighPass, BandPass, Notch, Peak, NumModes };
enum Voice { VoiceOff = 0, Radio, Telephone, WalkieTalkie, Megaphone, TinySpeaker, NumVoices };
enum LfoShape { Sine = 0, Triangle, Saw, Square, SampleHold, NumShapes };

// Note lengths in quarter-note beats. Used for the LFO cycle (synced) and the sequencer step.
constexpr int NumDivs = 8;
constexpr double kDivBeats[NumDivs] = { 4.0, 2.0, 1.0, 0.5, 0.25, 1.0 / 3.0, 1.0 / 6.0, 0.125 };
inline const char* const* divNames()
{
    static const char* const n[NumDivs] = { "1 bar", "1/2", "1/4", "1/8", "1/16", "1/8T", "1/16T", "1/32" };
    return n;
}

struct Params
{
    int mode = LowPass;
    int slope24 = 0;            // 0 = 12 dB/oct, 1 = 24 dB/oct
    float cutoff = 1000.f;      // Hz
    float res = 0.3f;           // 0..1
    float drive = 0.f;          // 0..1, saturation before the filter
    // envelope follower
    float envAmt = 0.f;         // -1..1
    float envAttackMs = 5.f, envReleaseMs = 120.f, envSensDb = 12.f;
    // LFO
    float lfoAmt = 0.f;         // 0..1
    float lfoRate = 1.f;        // Hz (free)
    int lfoSync = 0;            // 1 = lock to host tempo
    int lfoDiv = 2;             // index into kDivBeats
    int lfoShape = Sine;
    float lfoStereo = 0.f;      // 0..1, phase offset between left and right (0..180 deg)
    // step sequencer
    float seqAmt = 0.f;         // -1..1
    int seqDiv = 4;
    int seqSteps = 8;           // 2..16
    float seqGlide = 0.2f;      // 0..1
    float steps[MaxSteps] = { 1, 0.2f, 0.6f, 0.2f, 0.9f, 0.2f, 0.5f, 0.3f, 1, 0.2f, 0.6f, 0.2f, 0.9f, 0.2f, 0.5f, 0.3f };
    // voicing and mix
    int voice = VoiceOff;
    float voiceAmt = 1.f;       // 0..1 blend of the voiced signal
    float mix = 1.f;            // 0..1
    // host timing
    double bpm = 120.0;
    double ppq = -1.0;          // < 0 when the host gives no position (the engine free-runs)
};

// ---- building blocks ---------------------------------------------------------

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
        a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
    }
    void lowpass (double sr, double f, double q)
    {
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double sr, double f, double q)
    {
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peaking (double sr, double f, double q, double dB)
    {
        const double A = std::pow (10.0, dB / 40.0), w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Zavalishin topology-preserving-transform state-variable filter.
struct Svf
{
    float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
    void reset() { ic1 = ic2 = 0; }
    void setCoeffs (float g, float kk)
    {
        k = kk; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    float process (float x, int mode, float res)
    {
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        const float lp = v2, bp = v1, hp = x - k * v1 - v2;
        switch (mode)
        {
            case LowPass:  return lp;
            case HighPass: return hp;
            case BandPass: return k * bp;           // unity gain at the centre
            case Notch:    return lp + hp;
            default:       return x + k * bp * (4.f * res); // Peak: a resonant bell that is flat at res = 0
        }
    }
};

inline float resToDamping (float res) { return 1.4f * (1.f - res) + 0.04f; }

// Magnitude response (linear) of the filter section at `freq`, for the editor display.
inline float magnitudeAt (int mode, bool slope24, float cutoff, float res, float freq, double sr)
{
    const double wc = std::tan (kPi * std::min ((double) cutoff, sr * 0.45) / sr);
    const double wf = std::tan (kPi * std::min ((double) freq, sr * 0.49) / sr);
    const double w = wf / wc, k = resToDamping (res);
    const double re = 1.0 - w * w, im = k * w;                  // D(jw) = 1 - w^2 + j k w
    const double den = std::sqrt (re * re + im * im);
    double m;
    switch (mode)
    {
        case LowPass:  m = 1.0 / den; break;
        case HighPass: m = (w * w) / den; break;
        case BandPass: m = (k * w) / den; break;
        case Notch:    m = std::fabs (1.0 - w * w) / den; break;
        default:
        {   // Peak: (D + 4 res k jw) / D
            const double nim = im + 4.0 * res * k * w;
            m = std::sqrt (re * re + nim * nim) / den;
            break;
        }
    }
    return (float) (slope24 ? m * m : m);
}

// ---- engine -------------------------------------------------------------------

class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c) { svf[c][0].reset(); svf[c][1].reset(); for (auto& b : vb[c]) b.reset(); }
        env = 0.f; lfoPhase = 0.f; freeBeat = 0.0; seqVal = 0.f; seqIdx = 0; lastVoice = -1;
        shVal[0] = shVal[1] = 0.f; lastShStep = -1;
        lc = -1.f; resS = 0.3f; driveS = 0.f; first = true;
        outCutoff = 1000.f;
    }

    void process (float* L, float* R, int n, bool stereo, const Params& p)
    {
        if (p.voice != lastVoice) configureVoice (p.voice);
        const int chs = stereo ? 2 : 1;
        const double beatsPerSample = p.bpm / (60.0 * sr);
        double beat = p.ppq >= 0.0 ? p.ppq : freeBeat;
        const float sens = std::pow (10.f, p.envSensDb / 20.f);
        const float aA = 1.f - std::exp (-1.f / (std::max (0.05f, p.envAttackMs) * 0.001f * (float) sr));
        const float aR = 1.f - std::exp (-1.f / (std::max (1.f, p.envReleaseMs) * 0.001f * (float) sr));
        const int steps = std::max (2, std::min (MaxSteps, p.seqSteps));
        const double stepBeats = kDivBeats[std::max (0, std::min (NumDivs - 1, p.seqDiv))];
        const double lfoBeats = kDivBeats[std::max (0, std::min (NumDivs - 1, p.lfoDiv))];
        const float maxCut = (float) std::min (20000.0, sr * 0.45);
        const float vAmt = p.voice == VoiceOff ? 0.f : std::max (0.f, std::min (1.f, p.voiceAmt));

        for (int i = 0; i < n;)
        {
            const int m = std::min (Chunk, n - i);
            // envelope follower over the chunk (peak of both channels, ahead of the filter)
            for (int j = 0; j < m; ++j)
            {
                float x = std::fabs (L[i + j]);
                if (stereo) x = std::max (x, std::fabs (R[i + j]));
                x *= sens;
                env += (x - env) * (x > env ? aA : aR);
            }
            const float envDb = 20.f * std::log10 (std::max (env, 1e-6f));
            const float envN = std::max (0.f, std::min (1.f, 1.f + envDb / 40.f));

            // step sequencer
            const long long stepNo = (long long) std::floor (beat / stepBeats);
            seqIdx = (int) (((stepNo % steps) + steps) % steps);
            const float target = std::max (0.f, std::min (1.f, p.steps[seqIdx]));
            const double stepSec = stepBeats * 60.0 / std::max (20.0, p.bpm);
            const float tau = (float) (p.seqGlide * stepSec * 0.8 + 0.0015);
            const float chunkSec = (float) m / (float) sr;
            seqVal += (target - seqVal) * (1.f - std::exp (-chunkSec / tau));

            // LFO
            float ph;
            if (p.lfoSync) ph = (float) (beat / lfoBeats - std::floor (beat / lfoBeats));
            else { lfoPhase += p.lfoRate * chunkSec; lfoPhase -= std::floor (lfoPhase); ph = lfoPhase; }
            float lfo[2];
            const long long shStep = p.lfoSync ? (long long) std::floor (beat / lfoBeats)
                                               : (long long) std::floor (lfoCycles + (lfoPhase < prevLfoPhase ? 1 : 0));
            if (! p.lfoSync) { if (lfoPhase < prevLfoPhase) lfoCycles += 1.0; prevLfoPhase = lfoPhase; }
            if (shStep != lastShStep) { lastShStep = shStep; shVal[0] = rnd(); shVal[1] = p.lfoStereo > 0.01f ? rnd() : shVal[0]; }
            for (int c = 0; c < 2; ++c)
            {
                float q = ph + p.lfoStereo * 0.5f * (float) c; q -= std::floor (q);
                switch (p.lfoShape)
                {
                    case Sine:     lfo[c] = std::sin (6.2831853f * q); break;
                    case Triangle: lfo[c] = q < 0.5f ? 4.f * q - 1.f : 3.f - 4.f * q; break;
                    case Saw:      lfo[c] = 2.f * q - 1.f; break;
                    case Square:   lfo[c] = q < 0.5f ? 1.f : -1.f; break;
                    default:       lfo[c] = shVal[c]; break;
                }
            }

            // parameter smoothing (control rate)
            const float lt = std::log2 (std::max (20.f, std::min (20000.f, p.cutoff)));
            if (first) { lc = lt; resS = p.res; driveS = p.drive; first = false; }
            lc += (lt - lc) * 0.25f; resS += (p.res - resS) * 0.25f; driveS += (p.drive - driveS) * 0.25f;
            const float k = resToDamping (resS);
            const float dg = 1.f + driveS * 15.f;
            const float dNorm = driveS < 0.001f ? 1.f : 0.5f / std::tanh (dg * 0.5f);

            float cutNow[2];
            for (int c = 0; c < chs; ++c)
            {
                const float mod = ModOctaves * (p.envAmt * envN + p.lfoAmt * lfo[c] + p.seqAmt * seqVal);
                float f = std::exp2 (lc + std::max (-8.f, std::min (8.f, mod)));
                f = std::max (20.f, std::min (maxCut, f));
                cutNow[c] = f;
                const float g = (float) std::tan (kPi * f / sr);
                svf[c][0].setCoeffs (g, k); svf[c][1].setCoeffs (g, k);
            }
            outCutoff = cutNow[0];

            float* d[2] = { L, R };
            for (int c = 0; c < chs; ++c)
            {
                float* x = d[c] + i;
                for (int j = 0; j < m; ++j)
                {
                    const float dry = x[j];
                    float s = dry;
                    if (driveS >= 0.001f) s = std::tanh (s * dg) * dNorm;
                    s = svf[c][0].process (s, p.mode, resS);
                    if (p.slope24) s = svf[c][1].process (s, p.mode, resS);
                    if (vAmt > 0.f) s += (voiceProcess (c, s) - s) * vAmt;
                    x[j] = dry + (s - dry) * p.mix;
                }
            }
            beat += beatsPerSample * m;
            i += m;
        }
        if (p.ppq < 0.0) freeBeat = beat;
        // keep the free-running clock from growing without bound
        if (freeBeat > 1.0e6) freeBeat = std::fmod (freeBeat, 64.0);
    }

    float getCutoff() const { return outCutoff; }
    int getStep() const { return seqIdx; }
    float getEnvelope() const { return env; }

private:
    static constexpr int Chunk = 8;

    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffff) / 8388608.f - 1.f; }

    // Voicings: hiss, band-limiting, a presence peak and a clip stage, all fixed per voice.
    struct VoiceSpec { float hp, lp, pkF, pkQ, pkDb, drive, hiss; int lpStages; };
    static VoiceSpec specFor (int v)
    {
        switch (v)
        {
            case Radio:        return { 280.f, 4800.f, 1900.f, 0.8f, 6.f, 1.6f, 0.003f, 2 };
            case Telephone:    return { 350.f, 3300.f, 1100.f, 1.2f, 5.f, 2.5f, 0.0f, 2 };
            case WalkieTalkie: return { 520.f, 3000.f, 2300.f, 2.0f, 9.f, 6.0f, 0.006f, 2 };
            case Megaphone:    return { 750.f, 3800.f, 2500.f, 1.5f, 10.f, 9.0f, 0.0f, 2 };
            default:           return { 650.f, 7500.f, 3600.f, 1.0f, 4.f, 1.3f, 0.0f, 1 };
        }
    }
    void configureVoice (int v)
    {
        lastVoice = v;
        if (v == VoiceOff) return;
        const auto s = specFor (v);
        for (int c = 0; c < 2; ++c)
        {
            vb[c][0].highpass (sr, s.hp, 0.707); vb[c][0].reset();
            vb[c][1].lowpass (sr, std::min ((double) s.lp, sr * 0.45), 0.707); vb[c][1].reset();
            vb[c][2].lowpass (sr, std::min ((double) s.lp, sr * 0.45), 0.707); vb[c][2].reset();
            vb[c][3].peaking (sr, s.pkF, s.pkQ, s.pkDb); vb[c][3].reset();
        }
    }
    // returns the voiced version of x
    float voiceProcess (int c, float x)
    {
        const auto s = specFor (lastVoice);
        float v = x;
        if (s.hiss > 0.f) v += rnd() * s.hiss;
        v = vb[c][0].process (v);
        v = vb[c][1].process (v);
        if (s.lpStages > 1) v = vb[c][2].process (v);
        v = vb[c][3].process (v);
        const float g = s.drive;
        return std::tanh (v * g) / std::tanh (g * 0.5f) * 0.5f;
    }

    double sr = 44100.0;
    Svf svf[2][2];
    Biquad vb[2][4];
    float env = 0.f, lfoPhase = 0.f, prevLfoPhase = 0.f, seqVal = 0.f, lc = 10.f, resS = 0.3f, driveS = 0.f;
    float shVal[2] = { 0, 0 };
    double freeBeat = 0.0, lfoCycles = 0.0;
    long long lastShStep = -1;
    int seqIdx = 0, lastVoice = -1;
    bool first = true;
    float outCutoff = 1000.f;
    uint32_t rng = 0x1234567u;
};
} // namespace filterlab
