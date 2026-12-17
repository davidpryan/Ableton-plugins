// Console channel colour: input transformer, amplifier stage, output transformer, channel tolerances,
// crosstalk and noise floor. Four desk voicings. ConsoleChannel is mono and reusable on its own
// (Console Strip puts one in every channel); ConsoleUnit wraps a stereo pair with crosstalk.
#pragma once
#include "AnalogDsp.h"
#include "Tube.h"

namespace analog
{
// Iron-core transformer: the core saturates on flux, which follows the integral of the voltage,
// so the low end distorts first while the top stays clean. Also a gentle low-frequency hysteresis lag.
struct Transformer
{
    OnePole flux, lag;
    float amount = 0.0f; // 0..1
    void prepare(double fs, double fluxHz = 110.0) { flux.setCutoff(fluxHz, fs); lag.setCutoff(fluxHz * 0.5, fs); }
    void reset() { flux.reset(); lag.reset(); }
    inline float process(float x)
    {
        if (amount <= 0.0f) return x;
        const float lf = flux.lp(x);
        const float k = 0.25f + 1.6f * amount;
        const float sat = std::tanh(lf * k) / k;
        // the saturated low end lags slightly behind (core hysteresis), which adds the odd 3rd harmonic warmth
        const float l2 = lag.lp(sat - lf);
        return x + (sat - lf) + 0.15f * amount * l2;
    }
};

class ConsoleChannel
{
public:
    enum Model { BritishN, BritishE, AmericanA, TubeDesk, kNumModels };
    static const char* modelName(int m)
    {
        static const char* n[] = { "British N", "British E", "American A", "Tube Desk" };
        return n[std::clamp(m, 0, kNumModels - 1)];
    }

    // index: channel number (seeds the tolerance spread); variance: 0..1
    void prepare(double sampleRate, int index)
    {
        fs = sampleRate; chan = index;
        Rng r((uint32_t) (0xC0FFEEu + 7919u * (uint32_t) index));
        tolDrive = r.next(); tolFreq = r.next(); tolAsym = r.next();
        inX.prepare(fs, 120.0); outX.prepare(fs, 90.0);
        dcBlock.setCutoff(6.0, fs);
        noise = PinkNoise((uint32_t) (4242u + 31u * (uint32_t) index));
        tube.prepare(fs);
        applied = -1;
        setModel(model, variance);
        reset();
    }
    void reset() { inX.reset(); outX.reset(); dcBlock.reset(); loEq.reset(); hiEq.reset(); topLp.reset(); slewPrev = 0; tube.reset(); }

    void setModel(int m, float var)
    {
        if (m == applied && var == variance) return;
        model = std::clamp(m, 0, kNumModels - 1); variance = std::clamp(var, 0.0f, 1.0f);
        const float fT = 1.0f + 0.08f * variance * tolFreq;
        driveTol = dbToGain(0.5f * variance * tolDrive);
        asymTol = 0.04f * variance * tolAsym;
        switch (model)
        {
            case BritishN:
                inX.amount = 0.55f; outX.amount = 0.65f; bias = 0.18f; headroom = 1.6f; slew = 0.0f;
                loEq.lowShelf(70.0 * fT, 0.7, 0.7, fs); hiEq.highShelf(14000.0 * fT, 0.7, 0.4, fs); topLp.lowpass(std::min(26000.0 * fT, fs * 0.45), 0.65, fs);
                break;
            case BritishE:
                inX.amount = 0.15f; outX.amount = 0.0f; bias = 0.03f; headroom = 1.25f; slew = 90000.0f;
                loEq.lowShelf(40.0 * fT, 0.7, -0.3, fs); hiEq.highShelf(9000.0 * fT, 0.7, 0.9, fs); topLp.lowpass(std::min(40000.0 * fT, fs * 0.45), 0.7, fs);
                break;
            case AmericanA:
                inX.amount = 0.35f; outX.amount = 0.45f; bias = 0.08f; headroom = 1.4f; slew = 140000.0f;
                loEq.peak(110.0 * fT, 0.8, 0.6, fs); hiEq.peak(2500.0 * fT, 0.6, 0.4, fs); topLp.lowpass(std::min(30000.0 * fT, fs * 0.45), 0.7, fs);
                break;
            case TubeDesk:
            default:
            {
                inX.amount = 0.45f; outX.amount = 0.6f; bias = 0.0f; headroom = 1.0f; slew = 0.0f;
                loEq.lowShelf(80.0 * fT, 0.7, 0.8, fs); hiEq.highShelf(12000.0 * fT, 0.7, -0.6, fs); topLp.lowpass(std::min(18000.0 * fT, fs * 0.45), 0.6, fs);
                TubeUnit::Params tp; tp.model = TubeUnit::Line12AT7; tp.bias = 0.1f; tp.sag = 0.25f;
                tube.setParams(tp);
                break;
            }
        }
        if (applied != model) { applied = model; reset(); }
    }

    // drive: linear. noiseLevel: 0..1. Unity gain at low level, partial makeup when driven.
    inline float process(float x, float drive, float noiseLevel)
    {
        const float g = drive * driveTol;
        float u = inX.process(x * g);
        float y;
        switch (model)
        {
            case BritishN:
            {
                // class-A discrete: biased, even-heavy soft clip
                const float b = bias + asymTol, tb = std::tanh(b);
                y = headroom * (std::tanh(u / headroom + b) - tb) / (1.0f - tb * tb);
                break;
            }
            case BritishE:
            {
                // IC op-amp: clean until the rails, then a firm knee, plus slew-rate limiting on fast edges
                const float v = u / headroom + bias + asymTol;
                y = headroom * (kneeCurve(v, 5.0f) - kneeCurve(bias + asymTol, 5.0f));
                y = slewLimit(y);
                break;
            }
            case AmericanA:
            {
                // discrete op-amp: punchy cubic with a little asymmetry, moderately fast
                const float v = clampf(u / headroom * (2.0f / 3.0f) + (bias + asymTol) * 0.5f, -1.0f, 1.0f);
                const float v0 = clampf((bias + asymTol) * 0.5f, -1.0f, 1.0f);
                y = headroom * 1.5f * ((v - v * v * v / 3.0f) - (v0 - v0 * v0 * v0 / 3.0f));
                y = slewLimit(y);
                break;
            }
            case TubeDesk:
            default: y = tube.processChannel(chan & 1, u, 1.0f); break;
        }
        y = outX.process(y);
        y = loEq.process(y);
        y = hiEq.process(y);
        y = topLp.process(y);
        y -= dcBlock.lp(y);
        y *= (g > 1.0f ? 1.0f / std::sqrt(g) : 1.0f / std::max(g, 1.0e-3f));
        if (noiseLevel > 0.0f) y += noise.next() * 5.0e-5f * noiseLevel;
        return y;
    }

    // Static curve for displays (amp stage only)
    static float previewCurve(int m, float x)
    {
        switch (m)
        {
            case BritishN: { const float tb = std::tanh(0.18f); return 1.6f * (std::tanh(x / 1.6f + 0.18f) - tb) / (1.0f - tb * tb); }
            case BritishE: return 1.25f * (kneeCurve(x / 1.25f + 0.03f, 5.0f) - kneeCurve(0.03f, 5.0f));
            case AmericanA:
            {
                const float v = clampf(x / 1.4f * (2.0f / 3.0f) + 0.04f, -1.0f, 1.0f), v0 = 0.04f;
                return 1.4f * 1.5f * ((v - v * v * v / 3.0f) - (v0 - v0 * v0 * v0 / 3.0f));
            }
            default: return TriodeTable::get(TriodeType::T12AT7).shape(x * 1.4f, -2.0f) / 1.4f;
        }
    }

private:
    inline float slewLimit(float y)
    {
        if (slew <= 0.0f) return y;
        const float maxStep = slew / (float) fs;
        const float d = clampf(y - slewPrev, -maxStep, maxStep);
        slewPrev += d;
        return slewPrev;
    }

    double fs = 48000.0;
    int chan = 0, model = BritishN, applied = -1;
    float variance = 0.3f, tolDrive = 0, tolFreq = 0, tolAsym = 0, driveTol = 1, asymTol = 0;
    float bias = 0.1f, headroom = 1.5f, slew = 0.0f, slewPrev = 0.0f;
    Transformer inX, outX;
    Biquad loEq, hiEq, topLp;
    OnePole dcBlock;
    PinkNoise noise;
    TubeUnit tube;
};

class ConsoleUnit
{
public:
    struct Params
    {
        int model = ConsoleChannel::BritishN;
        float crosstalk = 0.2f; // 0..1
        float variance = 0.3f;  // 0..1
        float noise = 0.0f;     // 0..1
    };
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        ch[0].prepare(fs, 0); ch[1].prepare(fs, 1);
        for (auto& x : xt) x.setCutoff(900.0, fs);
        setParams(p);
        reset();
    }
    void reset() { ch[0].reset(); ch[1].reset(); xt[0].reset(); xt[1].reset(); }
    void setParams(const Params& np)
    {
        p = np;
        ch[0].setModel(p.model, p.variance);
        ch[1].setModel(p.model, p.variance);
        xtGain = p.crosstalk > 0.0f ? dbToGain(-54.0f + 24.0f * p.crosstalk) : 0.0f;
    }
    inline void process(float& l, float& r, float drive, bool mono)
    {
        float a = ch[0].process(l, drive, p.noise);
        if (mono) { l = r = a; return; }
        float b = ch[1].process(r, drive, p.noise);
        if (xtGain > 0.0f)
        {
            // crosstalk rises with frequency (capacitive coupling between adjacent channels)
            const float ha = xt[0].hp(a), hb = xt[1].hp(b);
            a += xtGain * hb; b += xtGain * ha;
        }
        l = a; r = b;
    }

private:
    Params p;
    double fs = 48000.0;
    ConsoleChannel ch[2];
    OnePole xt[2];
    float xtGain = 0.0f;
};
} // namespace analog
