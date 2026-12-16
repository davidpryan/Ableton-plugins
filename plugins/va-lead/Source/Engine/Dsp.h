// Small DSP building blocks (JUCE-free).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace va
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain(float db) { return std::pow(10.f, db * 0.05f); }
inline float fastTanh(float x)
{
    if (x > 3.f) return 1.f;
    if (x < -3.f) return -1.f;
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}
inline float semisToRatio(float st) { return std::exp2(st * (1.f / 12.f)); }
inline float midiToHz(float n) { return 440.f * std::exp2((n - 69.f) * (1.f / 12.f)); }
inline float sanitize(float x) { return std::isfinite(x) ? x : 0.f; }

// PolyBLEP residual for a unit step at phase 0, phase increment dt.
inline float polyBlep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t v) { s = v ? v : 1u; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.f / 16777216.f); }       // [0,1)
    float bi() { return uni() * 2.f - 1.f; }                                  // [-1,1)
};

struct OnePole
{
    float a = 0.f, z = 0.f;
    void setCutoff(float hz, float sr) { a = 1.f - std::exp(-kTwoPi * clampf(hz, 1.f, sr * 0.45f) / sr); }
    float lp(float x) { z += a * (x - z); return z; }
    void reset() { z = 0.f; }
};

// Zero-delay-feedback state variable filter (Zavalishin TPT)
struct Svf
{
    float s1 = 0.f, s2 = 0.f;
    float lp = 0.f, bp = 0.f, hp = 0.f;
    void reset() { s1 = s2 = 0.f; }
    static void coeffs(float cutoffHz, float k, float sr, float& g, float& a1)
    {
        g = std::tan(kPi * clampf(cutoffHz, 15.f, sr * 0.47f) / sr);
        a1 = 1.f / (1.f + g * (g + k));
    }
    void process(float x, float g, float k, float a1)
    {
        hp = (x - (g + k) * s1 - s2) * a1;
        const float v1 = g * hp;
        bp = v1 + s1;
        s1 = bp + v1;
        const float v2 = g * bp;
        lp = v2 + s2;
        s2 = lp + v2;
    }
};

// Four-pole nonlinear ladder (zero-delay feedback)
struct Ladder
{
    float s[4] = { 0, 0, 0, 0 };
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.f; }
    float process(float x, float g, float k)
    {
        const float G = g / (1.f + g);
        const float G2 = G * G, G4 = G2 * G2;
        const float inv = 1.f / (1.f + g);
        const float z1 = s[0] * inv, z2 = s[1] * inv, z3 = s[2] * inv, z4 = s[3] * inv;
        const float S = G2 * G * z1 + G2 * z2 + G * z3 + z4;
        float u = (x - k * S) / (1.f + k * G4);
        u = fastTanh(u);
        float in = u;
        for (int i = 0; i < 4; ++i)
        {
            const float v = (in - s[i] * inv) * G;
            const float y = v + s[i] * inv;
            s[i] = y + v;
            in = y;
        }
        return in;
    }
};

// Feedback comb filter with fractional delay
struct Comb
{
    std::vector<float> buf = std::vector<float>(16384, 0.f);
    int w = 0;
    void reset() { std::fill(buf.begin(), buf.end(), 0.f); w = 0; }
    float process(float x, float delaySamples, float fb)
    {
        const int N = (int) buf.size();
        delaySamples = clampf(delaySamples, 2.f, (float) N - 4.f);
        float r = (float) w - delaySamples;
        if (r < 0.f) r += (float) N;
        const int i0 = (int) r;
        const float f = r - (float) i0;
        const int i1 = (i0 + 1) % N;
        const float d = buf[(size_t) i0] * (1.f - f) + buf[(size_t) i1] * f;
        const float y = x + fb * d;
        buf[(size_t) w] = fastTanh(y);
        w = (w + 1) % N;
        return y * 0.5f;
    }
};

// Stereo voice filter: all filter types, cutoff / resonance / drive set per control block.
struct VoiceFilter
{
    Svf a[2], b[2], f1[2], f2[2], f3[2];
    Ladder lad[2];
    Comb comb[2];
    int type = 1;
    float g = 0.1f, a1 = 1.f, k = 1.f, kB = 1.f, a1B = 1.f, drive = 1.f, res = 0.f, cutoff = 1000.f;
    float vg[3], va1[3], vk, vgain[3];
    float lastOut[2] = { 0, 0 };
    float sr = 44100.f;

    void reset() { for (int c = 0; c < 2; ++c) { a[c].reset(); b[c].reset(); f1[c].reset(); f2[c].reset(); f3[c].reset(); lad[c].reset(); comb[c].reset(); } }

    void set(int t, float cutHz, float r, float drv, float sampleRate)
    {
        type = t; sr = sampleRate; res = clampf(r, 0.f, 1.f); cutoff = clampf(cutHz, 18.f, sr * 0.45f);
        drive = 1.f + clampf(drv, 0.f, 1.f) * 9.f;
        const float kRes = 2.f - 1.96f * std::sqrt(res);       // Q from 0.5 up to ~25
        switch (type)
        {
            case 0: case 2: case 4: case 6: Svf::coeffs(cutoff, kRes, sr, g, a1); k = kRes; break;
            case 1: case 3: case 5:
                Svf::coeffs(cutoff, 1.5f, sr, g, a1); k = 1.5f;                       // stage 1: gentle
                Svf::coeffs(cutoff, std::max(0.08f, kRes * 0.8f), sr, g, a1B); kB = std::max(0.08f, kRes * 0.8f);
                a1 = 1.f / (1.f + g * (g + k));
                break;
            case 7: g = std::tan(kPi * clampf(cutoff, 15.f, sr * 0.45f) / sr); k = 4.f * res * 0.98f; break;
            case 8: break;
            case 9:
            {
                static const float F[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 350, 1700, 2700 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
                static const float A[5][3] = { { 1.f, 0.6f, 0.3f }, { 1.f, 0.5f, 0.35f }, { 1.f, 0.45f, 0.3f }, { 1.f, 0.5f, 0.2f }, { 1.f, 0.3f, 0.15f } };
                float pos = std::log(cutoff / 20.f) / std::log(1000.f) * 4.f;   // 0..4 across A E I O U
                pos = clampf(pos, 0.f, 3.999f);
                const int i = (int) pos; const float fr = pos - (float) i;
                vk = 2.f - 1.9f * res;
                for (int j = 0; j < 3; ++j)
                {
                    const float fc = F[i][j] + (F[i + 1][j] - F[i][j]) * fr;
                    vgain[j] = A[i][j] + (A[i + 1][j] - A[i][j]) * fr;
                    Svf::coeffs(fc, vk * (j == 0 ? 0.5f : 0.7f), sr, vg[j], va1[j]);
                }
                break;
            }
        }
    }

    float tick(float x, int c)
    {
        x = drive > 1.001f ? fastTanh(x * drive) / fastTanh(drive * 0.7f + 0.3f) * 0.8f : x;
        switch (type)
        {
            case 0: a[c].process(x, g, k, a1); return a[c].lp;
            case 2: a[c].process(x, g, k, a1); return a[c].bp * (k > 0.1f ? std::min(k, 2.f) : 0.1f);
            case 4: a[c].process(x, g, k, a1); return a[c].hp;
            case 6: a[c].process(x, g, k, a1); return a[c].lp + a[c].hp;
            case 1: { a[c].process(x, g, k, a1); b[c].process(a[c].lp, g, kB, a1B); return b[c].lp; }
            case 3: { a[c].process(x, g, k, a1); b[c].process(a[c].bp * 1.5f, g, kB, a1B); return b[c].bp * std::min(kB, 2.f); }
            case 5: { a[c].process(x, g, k, a1); b[c].process(a[c].hp, g, kB, a1B); return b[c].hp; }
            case 7: return lad[c].process(x, g, k) * (1.f + 0.6f * res * 4.f * 0.25f);
            case 8: return comb[c].process(x, sr / cutoff, res * 0.96f);
            case 9:
            {
                f1[c].process(x, vg[0], vk * 0.5f, va1[0]);
                f2[c].process(x, vg[1], vk * 0.7f, va1[1]);
                f3[c].process(x, vg[2], vk * 0.7f, va1[2]);
                return (f1[c].bp * vgain[0] + f2[c].bp * vgain[1] + f3[c].bp * vgain[2]) * 1.5f;
            }
        }
        return x;
    }
};

// Analog-style ADSR
struct Envelope
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float level = 0.f;
    float aCoef = 1.f, dCoef = 0.f, rCoef = 0.f, sus = 0.7f;

    void set(float attackMs, float decayMs, float sustain, float releaseMs, float sr)
    {
        sus = clampf(sustain, 0.f, 1.f);
        aCoef = attackMs < 0.5f ? 1.f : 1.f - std::exp(-1.f / (attackMs * 0.001f * sr / 1.47f * 1.f));
        dCoef = 1.f - std::exp(-4.6f / std::max(1.f, decayMs * 0.001f * sr));
        rCoef = 1.f - std::exp(-4.6f / std::max(1.f, releaseMs * 0.001f * sr));
    }
    void gate(bool on, bool retrigFromZero = false)
    {
        if (on) { stage = Attack; if (retrigFromZero) level = 0.f; }
        else if (stage != Idle) stage = Release;
    }
    float tick()
    {
        switch (stage)
        {
            case Idle: return 0.f;
            case Attack: level += (1.3f - level) * aCoef; if (level >= 1.f) { level = 1.f; stage = Decay; } break;
            case Decay: level += (sus - level) * dCoef; if (std::fabs(level - sus) < 1e-5f) { level = sus; stage = Sustain; } break;
            case Sustain: level = sus; break;
            case Release: level += (0.f - level) * rCoef; if (level < 1e-5f) { level = 0.f; stage = Idle; } break;
        }
        return level;
    }
    bool active() const { return stage != Idle; }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0.f; }
    void setPeak(float f, float q, float gainDb, float sr)
    {
        const float A = std::pow(10.f, gainDb / 40.f), w = kTwoPi * clampf(f, 20.f, sr * 0.45f) / sr, al = std::sin(w) / (2.f * q), c = std::cos(w);
        const float a0 = 1.f + al / A;
        b0 = (1.f + al * A) / a0; b1 = -2.f * c / a0; b2 = (1.f - al * A) / a0; a1 = -2.f * c / a0; a2 = (1.f - al / A) / a0;
    }
    void setLowShelf(float f, float gainDb, float sr)
    {
        const float A = std::pow(10.f, gainDb / 40.f), w = kTwoPi * f / sr, c = std::cos(w), s = std::sin(w);
        const float al = s / 2.f * std::sqrt(2.f), sq = 2.f * std::sqrt(A) * al;
        const float a0 = (A + 1.f) + (A - 1.f) * c + sq;
        b0 = A * ((A + 1.f) - (A - 1.f) * c + sq) / a0; b1 = 2.f * A * ((A - 1.f) - (A + 1.f) * c) / a0; b2 = A * ((A + 1.f) - (A - 1.f) * c - sq) / a0;
        a1 = -2.f * ((A - 1.f) + (A + 1.f) * c) / a0; a2 = ((A + 1.f) + (A - 1.f) * c - sq) / a0;
    }
    void setHighShelf(float f, float gainDb, float sr)
    {
        const float A = std::pow(10.f, gainDb / 40.f), w = kTwoPi * f / sr, c = std::cos(w), s = std::sin(w);
        const float al = s / 2.f * std::sqrt(2.f), sq = 2.f * std::sqrt(A) * al;
        const float a0 = (A + 1.f) - (A - 1.f) * c + sq;
        b0 = A * ((A + 1.f) + (A - 1.f) * c + sq) / a0; b1 = -2.f * A * ((A - 1.f) + (A + 1.f) * c) / a0; b2 = A * ((A + 1.f) + (A - 1.f) * c - sq) / a0;
        a1 = 2.f * ((A - 1.f) - (A + 1.f) * c) / a0; a2 = ((A + 1.f) - (A - 1.f) * c - sq) / a0;
    }
    float process(float x, int c)
    {
        const float y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return y;
    }
    // magnitude response at frequency f (for the UI curve)
    float magnitude(float f, float sr) const
    {
        const float w = kTwoPi * f / sr;
        const float c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w);
        const float nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const float dr = 1.f + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        return std::sqrt((nr * nr + ni * ni) / std::max(1e-12f, dr * dr + di * di));
    }
};
} // namespace va
