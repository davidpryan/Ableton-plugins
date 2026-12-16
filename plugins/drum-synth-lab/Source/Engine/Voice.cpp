#include "Voice.h"
#include <algorithm>
#include <cmath>

namespace dsl
{
namespace
{
constexpr double kTwoPi = 6.283185307179586;
constexpr float kPi = 3.14159265f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

// Per-sample multiplier that reaches -60 dB after `ms`.
inline float decayCoef(float ms, float sr)
{
    const float n = std::max(1.0f, ms * 0.001f * sr);
    return std::exp(-6.9077553f / n);
}
// Per-sample multiplier for a time constant of `ms`.
inline float tauCoef(float ms, float sr)
{
    const float n = std::max(1.0f, ms * 0.001f * sr);
    return std::exp(-1.0f / n);
}

inline float sine(double phase) { return (float) std::sin(kTwoPi * phase); }
inline float square(double phase) { return phase - std::floor(phase) < 0.5 ? 1.0f : -1.0f; }
inline float tri(double phase)
{
    const float f = (float) (phase - std::floor(phase));
    return 4.0f * std::abs(f - 0.5f) - 1.0f;
}
inline void advance(double& ph, float hz, float sr)
{
    ph += (double) hz / (double) sr;
    if (ph >= 1.0) ph -= std::floor(ph);
}
inline float shape(float x, float amount) // gentle waveshaping, peak-normalised
{
    if (amount <= 0.001f) return x;
    const float g = 1.0f + amount * 3.0f;
    return std::tanh(x * g) / std::tanh(g);
}
} // namespace

VoiceSettings settingsFromValues(const float* v, int slot)
{
    VoiceSettings s;
    s.model = std::clamp((int) std::lround(v[slotParam(slot, S_MODEL)]), 0, kNumModels - 1);
    s.tune = v[slotParam(slot, S_TUNE)];
    s.decayMs = v[slotParam(slot, S_DECAY)];
    s.punch = v[slotParam(slot, S_PUNCH)] * 0.01f;
    s.sweepMs = v[slotParam(slot, S_SWEEP)];
    s.tone = v[slotParam(slot, S_TONE)] * 0.01f;
    s.click = v[slotParam(slot, S_CLICK)] * 0.01f;
    s.noise = v[slotParam(slot, S_NOISE)] * 0.01f;
    s.drive = v[slotParam(slot, S_DRIVE)] * 0.01f;
    return s;
}

void Svf::set(float fc, float q, float sr)
{
    fc = clampf(fc, 10.0f, sr * 0.45f);
    g = std::tan(kPi * fc / sr);
    k = 1.0f / std::max(0.05f, q);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

void Svf::process(float x)
{
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    bp = v1;
    lp = v2;
    hp = x - k * v1 - v2;
}

float Voice::noiseSample()
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (float) (int32_t) rng * (1.0f / 2147483648.0f);
}

void Voice::start(const VoiceSettings& s, float sampleRate, float velocity, float pitchRatio, float glideFromRatio, float glideMs)
{
    set = s;
    set.tone = clampf(set.tone, -1, 1);
    set.punch = clampf(set.punch, 0, 1);
    set.click = clampf(set.click, 0, 1);
    set.noise = clampf(set.noise, 0, 1);
    set.drive = clampf(set.drive, 0, 1);
    set.decayMs = clampf(set.decayMs, 5, 8000);
    set.sweepMs = clampf(set.sweepMs, 1, 1000);
    sr = std::max(8000.0f, sampleRate);
    vel = clampf(velocity, 0, 1);
    isActive = true;
    isFading = false;
    fade = 1.0f;
    t = 0;
    rng = 0x9e3779b9u ^ (uint32_t) (pitchRatio * 7919.0f) ^ (uint32_t) (velocity * 104729.0f) ^ (uint32_t) set.model * 2654435761u;
    if (rng == 0) rng = 1;

    f0 = modelBaseHz(set.model) * std::pow(2.0f, set.tune / 12.0f);
    targetRatio = pitchRatio;
    ratio = glideMs > 0.0f && glideFromRatio > 0.0f ? glideFromRatio : pitchRatio;
    glideCoef = glideMs > 0.0f ? 1.0f - tauCoef(glideMs * 0.35f, sr) : 1.0f;

    for (auto& p : ph) p = 0;
    f1.reset(); f2.reset(); f3.reset(); f4.reset();
    lpState = 0;

    pitchEnv = 1.0f;
    pitchCoef = tauCoef(set.sweepMs, sr);
    amp = 1.0f;
    ampCoef = decayCoef(set.decayMs, sr);
    amp2 = 1.0f;
    amp2Coef = ampCoef;
    attack = 0.0f;
    attackInc = 1.0f / std::max(1.0f, 0.0006f * sr);
    clickEnv = 1.0f;
    clickCoef = tauCoef(1.5f, sr);
    noiseEnv = 1.0f;
    noiseCoef = decayCoef(std::max(10.0f, set.decayMs * 0.3f), sr);
    modEnv = 1.0f;
    modCoef = tauCoef(25.0f, sr);
    tailEnv = 0.0f;
    burstEnv = 0.0f;
    burstsLeft = 0;

    driveGain = 1.0f + set.drive * set.drive * 12.0f;
    driveNorm = 1.0f / std::tanh(driveGain);

    const float tone = set.tone;
    const float brightness = std::pow(2.0f, tone * 1.5f);
    lpCoef = 1.0f;

    switch (set.model)
    {
        case M_KICK:
            f1.set(4000.0f * brightness, 0.8f, sr);          // click band
            f2.set(1800.0f * brightness, 0.7f, sr);          // noise layer
            noiseCoef = decayCoef(std::max(10.0f, set.decayMs * 0.18f), sr);
            break;
        case M_KICK808:
            f1.set(2600.0f * brightness, 0.6f, sr);
            clickCoef = tauCoef(0.7f, sr);
            lpCoef = 1.0f - std::exp(-kTwoPi * clampf(900.0f * std::pow(2.0f, tone * 2.5f), 60.0f, sr * 0.45f) / sr);
            break;
        case M_KICK909:
            f1.set(5000.0f * brightness, 0.7f, sr);
            f2.set(2500.0f * brightness, 0.6f, sr);
            clickCoef = tauCoef(3.0f, sr);
            noiseCoef = decayCoef(std::max(10.0f, set.decayMs * 0.12f), sr);
            break;
        case M_SNARE808:
            ampCoef = decayCoef(set.decayMs * 0.55f, sr);
            amp2Coef = decayCoef(set.decayMs * 0.35f, sr);
            noiseCoef = decayCoef(set.decayMs, sr);
            f1.set(1400.0f * brightness, 0.7f, sr);          // noise high-pass
            f2.set(9000.0f * brightness, 0.5f, sr);          // noise low-pass
            clickCoef = tauCoef(0.8f, sr);
            break;
        case M_SNARE909:
            ampCoef = decayCoef(set.decayMs * 0.45f, sr);
            amp2Coef = decayCoef(set.decayMs * 0.3f, sr);
            noiseCoef = decayCoef(set.decayMs, sr);
            f1.set(900.0f * brightness, 0.6f, sr);
            f2.set(7500.0f * brightness, 0.5f, sr);
            f3.set(3500.0f * brightness, 0.9f, sr);          // click band
            clickCoef = tauCoef(2.0f, sr);
            break;
        case M_CLAP:
            f1.set(f0 * brightness, 1.6f, sr);
            f2.set(f0 * 2.2f * brightness, 1.2f, sr);
            burstsLeft = 2 + (int) std::lround(set.punch * 4.0f);
            burstGap = std::max<int64_t>(1, (int64_t) (set.sweepMs * 0.25f * 0.001f * sr));
            nextBurst = 0;
            burstCoef = tauCoef(2.4f, sr);
            tailCoef = decayCoef(set.decayMs, sr);
            clickCoef = tauCoef(1.0f, sr);
            break;
        case M_HAT:
        {
            static const float base[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
            const float k = std::pow(2.0f, set.tune / 12.0f);
            for (int i = 0; i < 6; ++i) hatHz[i] = base[i] * k;
            f1.set(7800.0f * std::pow(2.0f, tone * 0.8f), 1.4f, sr);   // band-pass
            f2.set(6500.0f * std::pow(2.0f, tone * 0.8f), 0.7f, sr);   // high-pass
            f3.set(8000.0f * std::pow(2.0f, tone * 0.8f), 0.7f, sr);   // noise high-pass
            amp2Coef = tauCoef(1.5f + (1.0f - set.punch) * 6.0f, sr);  // attack spike
            clickCoef = tauCoef(0.5f, sr);
            break;
        }
        case M_TOM:
            f1.set(2500.0f * brightness, 0.7f, sr);
            f2.set(f0 * 4.0f * brightness, 0.8f, sr);
            noiseCoef = decayCoef(std::max(10.0f, set.decayMs * 0.25f), sr);
            break;
        case M_RIM:
            ampCoef = decayCoef(set.decayMs * 0.25f, sr);
            amp2Coef = decayCoef(set.decayMs * 0.15f, sr);
            f1.set(5000.0f * brightness, 0.7f, sr);
            clickCoef = tauCoef(0.4f, sr);
            break;
        case M_COWBELL:
            f1.set(f0 * 3.3f * brightness, 1.3f, sr);
            f2.set(f0 * 1.6f, 0.7f, sr);
            amp2Coef = tauCoef(4.0f + (1.0f - set.punch) * 30.0f, sr);
            break;
        case M_CLAVE:
            ampCoef = decayCoef(set.decayMs * 0.2f, sr);
            f1.set(4000.0f * brightness, 0.7f, sr);
            clickCoef = tauCoef(0.3f, sr);
            break;
        case M_LOGDRUM:
            attackInc = 1.0f / std::max(1.0f, 0.0012f * sr);
            modCoef = tauCoef(10.0f + (1.0f - set.punch) * 40.0f, sr);
            f1.set(1300.0f * brightness, 1.2f, sr);         // knock
            f2.set(f0 * 6.0f * brightness, 0.7f, sr);        // breath
            clickCoef = tauCoef(2.5f, sr);
            noiseCoef = decayCoef(std::max(10.0f, set.decayMs * 0.15f), sr);
            break;
        default: break;
    }
}

void Voice::glideTo(float pitchRatio, float glideMs)
{
    targetRatio = pitchRatio;
    glideCoef = glideMs > 0.0f ? 1.0f - tauCoef(glideMs * 0.35f, sr) : 1.0f;
}

void Voice::release()
{
    if (!isActive || isFading) return;
    isFading = true;
    fadeDec = 1.0f / std::max(1.0f, 0.004f * sr);
}

float Voice::renderSample(float bend)
{
    ratio += (targetRatio - ratio) * glideCoef;
    const float r = ratio * bend;
    const float tone = set.tone;
    const float punch = set.punch;
    const float clickAmt = set.click * (0.6f + 0.4f * vel);
    float out = 0.0f;

    if (attack < 1.0f) attack = std::min(1.0f, attack + attackInc);

    switch (set.model)
    {
        case M_KICK:
        {
            const float f = f0 * r * (1.0f + punch * 7.0f * pitchEnv);
            advance(ph[0], f, sr);
            advance(ph[1], 1800.0f, sr);
            float body = shape(sine(ph[0]), std::max(0.0f, tone));
            if (tone < 0) body = sine(ph[0]); // purer below centre; the click and noise darken instead
            const float n = noiseSample();
            f1.process(n);
            f2.process(n);
            const float click = clickEnv * (0.6f * f1.bp * 2.0f + 0.5f * sine(ph[1]));
            out = amp * body * attack + click * clickAmt * 0.9f + f2.lp * noiseEnv * set.noise * 0.6f;
            break;
        }
        case M_KICK808:
        {
            const float f = f0 * r * (1.0f + punch * 1.2f * pitchEnv);
            advance(ph[0], f, sr);
            float body = sine(ph[0]);
            if (tone > 0) body = shape(body, tone * 0.6f);
            lpState += (body - lpState) * (tone < 0 ? lpCoef : 1.0f);
            body = tone < 0 ? lpState * 1.15f : body;
            const float n = noiseSample();
            f1.process(n);
            const float click = clickEnv * (f1.lp * 1.5f + 0.4f);
            out = amp * body * attack + click * clickAmt * 0.5f + f1.lp * noiseEnv * set.noise * 0.08f;
            break;
        }
        case M_KICK909:
        {
            const float f = f0 * r * (1.0f + punch * 10.0f * pitchEnv);
            advance(ph[0], f, sr);
            const float body = shape(sine(ph[0]), 0.5f + std::max(0.0f, tone) * 0.5f);
            const float n = noiseSample();
            f1.process(n);
            f2.process(n);
            const float click = clickEnv * (f1.lp * 1.4f + (t < (int64_t) (0.0015f * sr) ? 0.6f : 0.0f));
            out = amp * body * attack + click * clickAmt * 0.6f + f2.lp * noiseEnv * set.noise * 0.5f;
            break;
        }
        case M_SNARE808:
        {
            const float pe = 1.0f + punch * 0.5f * pitchEnv;
            advance(ph[0], f0 * r * pe, sr);
            advance(ph[1], f0 * r * 1.84f * pe, sr);
            const float body = 0.6f * amp * sine(ph[0]) + 0.45f * amp2 * sine(ph[1]);
            const float n = noiseSample();
            f1.process(n);
            f2.process(f1.hp);
            const float snappy = 0.25f + 0.85f * set.noise;
            out = body * attack * (1.0f - set.noise * 0.35f) + f2.lp * noiseEnv * snappy * 0.9f + clickEnv * clickAmt * f1.hp * 0.8f;
            break;
        }
        case M_SNARE909:
        {
            const float pe = 1.0f + punch * 1.5f * pitchEnv;
            advance(ph[0], f0 * r * pe, sr);
            advance(ph[1], f0 * r * 1.62f * pe, sr);
            const float body = 0.6f * amp * shape(tri(ph[0]), 0.3f) + 0.4f * amp2 * sine(ph[1]);
            const float n = noiseSample();
            f1.process(n);
            f2.process(f1.hp);
            f3.process(n);
            const float snappy = 0.3f + 0.9f * set.noise;
            out = body * attack * (1.0f - set.noise * 0.3f) + f2.lp * noiseEnv * snappy * 0.8f + clickEnv * clickAmt * f3.bp * 1.6f;
            break;
        }
        case M_CLAP:
        {
            if (burstsLeft > 0 && t >= nextBurst)
            {
                burstEnv = 1.0f;
                --burstsLeft;
                nextBurst = t + burstGap;
                if (burstsLeft == 0) tailEnv = 1.0f;
            }
            const float n = noiseSample();
            f1.process(n);
            f2.process(n);
            const float band = f1.bp * 1.8f + f2.bp * 0.6f;
            const float env = std::max(burstEnv, tailEnv * 0.75f);
            out = band * env * (1.0f - set.noise * 0.4f) + n * env * set.noise * 0.35f + clickEnv * clickAmt * f2.bp * 0.8f;
            burstEnv *= burstCoef;
            tailEnv *= tailCoef;
            amp = std::max(burstsLeft > 0 ? 1.0f : 0.0f, std::max(burstEnv, tailEnv));
            break;
        }
        case M_HAT:
        {
            float sq = 0.0f;
            for (int i = 0; i < 6; ++i)
            {
                advance(ph[i], hatHz[i] * r, sr);
                sq += square(ph[i]);
            }
            sq *= (1.0f / 6.0f);
            f1.process(sq);
            f2.process(f1.bp);
            const float n = noiseSample();
            f3.process(n);
            const float metal = f2.hp * 5.5f;
            const float env = amp * (0.7f + 0.3f * amp2);
            out = (metal * (1.0f - set.noise * 0.7f) + f3.hp * set.noise * 1.4f) * env * attack + clickEnv * clickAmt * f3.hp * 0.9f;
            break;
        }
        case M_TOM:
        {
            const float f = f0 * r * (1.0f + punch * 1.0f * pitchEnv);
            advance(ph[0], f, sr);
            const float body = shape(sine(ph[0]), std::max(0.0f, tone) * 0.7f);
            const float n = noiseSample();
            f1.process(n);
            f2.process(n);
            out = amp * body * attack + clickEnv * clickAmt * f1.bp * 1.2f + f2.lp * noiseEnv * set.noise * 0.3f;
            break;
        }
        case M_RIM:
        {
            advance(ph[0], f0 * r, sr);
            advance(ph[1], f0 * r * 0.29f, sr);
            const float hi = 0.5f + 0.5f * tone;
            float ping = amp * sine(ph[0]) * (0.4f + 0.6f * hi) + amp2 * sine(ph[1]) * (1.0f - 0.7f * hi);
            ping = shape(ping, punch);
            const float n = noiseSample();
            f1.process(n);
            out = ping * 0.8f + clickEnv * (clickAmt + 0.2f) * f1.hp * 1.2f + f1.hp * amp2 * set.noise * 0.15f;
            break;
        }
        case M_COWBELL:
        {
            advance(ph[0], f0 * r, sr);
            advance(ph[1], f0 * r * 1.48f, sr);
            const float sq = 0.5f * (square(ph[0]) + square(ph[1]));
            f1.process(sq);
            f2.process(sq);
            const float env = 0.45f * amp + 0.55f * amp * amp2;
            const float n = noiseSample();
            out = (f1.bp * 1.5f + f2.lp * 0.35f) * env * attack + clickEnv * clickAmt * n * 0.3f + n * amp2 * set.noise * 0.1f;
            break;
        }
        case M_CLAVE:
        {
            const float f = f0 * r * (1.0f + punch * 0.3f * pitchEnv);
            advance(ph[0], f, sr);
            advance(ph[1], f * 1.93f, sr);
            const float body = sine(ph[0]) + std::max(0.0f, tone) * 0.35f * sine(ph[1]);
            const float n = noiseSample();
            f1.process(n);
            out = amp * body * attack * 0.85f + clickEnv * clickAmt * f1.hp * 0.7f + f1.hp * amp * set.noise * 0.08f;
            break;
        }
        case M_LOGDRUM:
        {
            const float f = f0 * r * (1.0f + punch * 0.8f * pitchEnv);
            advance(ph[0], f, sr);
            advance(ph[1], f * 1.5f, sr);
            const float index = (1.2f + 1.4f * std::max(-0.8f, tone)) * modEnv;
            const float carrier = (float) std::sin(kTwoPi * ph[0] + index * std::sin(kTwoPi * ph[1]));
            const float body = 0.78f * carrier + 0.22f * tri(ph[0]);
            const float n = noiseSample();
            f1.process(n);
            f2.process(n);
            out = amp * body * attack + clickEnv * clickAmt * f1.bp * 1.5f + f2.lp * noiseEnv * set.noise * 0.25f;
            break;
        }
        default: break;
    }

    // envelopes
    pitchEnv *= pitchCoef;
    if (set.model != M_CLAP) amp *= ampCoef;
    amp2 *= amp2Coef;
    clickEnv *= clickCoef;
    noiseEnv *= noiseCoef;
    modEnv *= modCoef;

    if (set.drive > 0.001f) out = std::tanh(out * driveGain) * driveNorm;
    return out * vel;
}

void Voice::render(float* out, int n, float bend)
{
    if (!isActive) return;
    for (int i = 0; i < n; ++i)
    {
        float s = renderSample(bend);
        if (isFading)
        {
            fade -= fadeDec;
            if (fade <= 0.0f) { isActive = false; return; }
            s *= fade;
        }
        out[i] += s;
        ++t;
    }
    // finished once every layer has died away
    const bool quiet = amp < 2.0e-4f && clickEnv < 1.0e-3f && noiseEnv < 1.0e-3f;
    if (quiet && t > (int64_t) (0.004f * sr)) isActive = false;
    if (t > (int64_t) (12.0f * sr)) isActive = false;
}
} // namespace dsl
