// Vacuum tube stages. Triodes use Koren's plate-current model solved against a resistive load line
// (B+ 250 V, 100k plate resistor) into a lookup table, so the curve, the bias point, grid conduction and
// cut-off all come from the tube itself. The stage adds grid blocking, power-supply sag, the coupling
// capacitor and Miller roll-off around the table.
#pragma once
#include <array>
#include "AnalogDsp.h"

namespace analog
{
enum class TriodeType { T12AX7, T12AT7, T12AU7 };

struct KorenTriode { double mu, ex, kg1, kp, kvb; };

inline KorenTriode korenConstants(TriodeType t)
{
    switch (t)
    {
        case TriodeType::T12AT7: return { 60.0, 1.35, 460.0, 300.0, 300.0 };
        case TriodeType::T12AU7: return { 21.5, 1.3, 1180.0, 84.0, 300.0 };
        case TriodeType::T12AX7:
        default: return { 100.0, 1.4, 1060.0, 600.0, 300.0 };
    }
}

// Plate voltage of a common-cathode stage versus grid voltage, tabulated.
class TriodeTable
{
public:
    static constexpr int kSize = 4096;
    static constexpr double kVMin = -12.0, kVMax = 6.0, kBPlus = 250.0, kRPlate = 100000.0;

    explicit TriodeTable(TriodeType type)
    {
        const auto k = korenConstants(type);
        for (int i = 0; i < kSize; ++i)
        {
            const double vin = kVMin + (kVMax - kVMin) * i / (kSize - 1);
            // grid conduction: the grid-cathode diode clamps positive swings through the source resistance
            const double vg = vin > 0.0 ? 0.6 * std::tanh(vin / 0.6) : vin;
            double lo = 0.0, hi = kBPlus;
            for (int it = 0; it < 60; ++it)
            {
                const double vp = 0.5 * (lo + hi);
                const double f = vp - kBPlus + kRPlate * plateCurrent(k, vg, vp);
                (f > 0.0 ? hi : lo) = vp;
            }
            table[(size_t) i] = (float) (0.5 * (lo + hi));
        }
    }

    // plate voltage for grid voltage v (linear interpolation, clamped to the table)
    inline float plate(float v) const
    {
        const float pos = (float) ((std::clamp((double) v, kVMin, kVMax) - kVMin) * (kSize - 1) / (kVMax - kVMin));
        const int i = std::min((int) pos, kSize - 2);
        const float t = pos - (float) i;
        return table[(size_t) i] + t * (table[(size_t) i + 1] - table[(size_t) i]);
    }
    // small-signal voltage gain magnitude at grid voltage v
    inline float gainAt(float v) const
    {
        const float h = 0.02f;
        return std::max(1.0e-3f, (plate(v - h) - plate(v + h)) / (2.0f * h));
    }

    static const TriodeTable& get(TriodeType t)
    {
        static const TriodeTable ax7(TriodeType::T12AX7), at7(TriodeType::T12AT7), au7(TriodeType::T12AU7);
        return t == TriodeType::T12AT7 ? at7 : t == TriodeType::T12AU7 ? au7 : ax7;
    }

    // Memoryless normalised curve: unity slope at the origin, non-inverting. x is in volts around the bias.
    inline float shape(float x, float biasV) const
    {
        const float p0 = plate(biasV);
        return (p0 - plate(biasV + x)) / gainAt(biasV);
    }

private:
    static double plateCurrent(const KorenTriode& k, double vg, double vp)
    {
        if (vp <= 0.0) return 0.0;
        const double arg = k.kp * (1.0 / k.mu + vg / std::sqrt(k.kvb + vp * vp));
        const double e1 = (vp / k.kp) * (arg > 30.0 ? arg : std::log1p(std::exp(arg)));
        return e1 > 0.0 ? 2.0 * std::pow(e1, k.ex) / k.kg1 : 0.0;
    }
    std::array<float, kSize> table {};
};

// Pentode-style hard knee with bias: odd and even harmonics, harder than a triode. Unity slope at 0.
inline float kneeCurve(float u, float p) { return u / std::pow(1.0f + std::pow(std::abs(u), p), 1.0f / p); }
inline float kneeSlope(float u, float p) { return std::pow(1.0f + std::pow(std::abs(u), p), -1.0f / p - 1.0f); }
inline float pentodeShape(float x, float bias) { return (kneeCurve(x + bias, 4.0f) - kneeCurve(bias, 4.0f)) / kneeSlope(bias, 4.0f); }

// One triode gain stage with dynamics. Mono; use one per channel.
class TriodeStage
{
public:
    struct Settings
    {
        TriodeType type = TriodeType::T12AX7;
        float biasV = -1.5f;     // grid bias (more negative = colder)
        float inputVolts = 0.8f; // grid swing in volts for a full-scale input at unity drive
        float sag = 0.3f;        // 0..1 power-supply sag and cathode bias shift
        float blocking = 0.5f;   // 0..1 grid-blocking bias shift after grid conduction
        float millerHz = 22000.0f;
        float couplingHz = 12.0f;
    };

    TriodeStage() : table(&TriodeTable::get(TriodeType::T12AX7)) {}

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        blkAtt = (float) std::exp(-1.0 / (0.002 * fs));
        blkRel = (float) std::exp(-1.0 / (0.120 * fs));
        sagEnv.setTimes(4.0, 90.0, fs);
        update();
        reset();
    }
    void set(const Settings& s)
    {
        const bool filt = s.millerHz != cfg.millerHz || s.couplingHz != cfg.couplingHz;
        cfg = s;
        table = &TriodeTable::get(s.type);
        if (filt) update();
    }
    void reset() { miller.reset(); coupling.reset(); blk = 0; sagEnv.reset(); }

    // x: signal, drive: linear gain into the grid. Unity gain at low level; louder when driven (partial makeup).
    inline float process(float x, float drive)
    {
        const float sw = cfg.inputVolts * drive;
        const float env = (float) sagEnv.env;
        const float bias = cfg.biasV - blk - 0.6f * cfg.sag * env;
        const float vin = bias + x * sw;
        if (vin > 0.0f) blk = vin * cfg.blocking + blkAtt * (blk - vin * cfg.blocking);
        else blk *= blkRel;
        blk = std::min(blk, 3.0f);
        float y = (table->plate(bias) - table->plate(vin)) / (table->gainAt(cfg.biasV) * std::max(sw, 1.0e-4f));
        sagEnv.process(y);
        y *= 1.0f / (1.0f + 0.25f * cfg.sag * env);
        y = miller.lp(y);
        y = coupling.hp(y);
        return y * (drive > 1.0f ? std::sqrt(drive) : 1.0f);
    }

private:
    void update() { miller.setCutoff(cfg.millerHz, fs); coupling.setCutoff(cfg.couplingHz, fs); }
    Settings cfg;
    const TriodeTable* table;
    double fs = 48000.0;
    OnePole miller, coupling;
    Envelope sagEnv;
    float blk = 0, blkAtt = 0.9f, blkRel = 0.999f;
};

// Tube colour unit: four voicings built from triode and pentode stages. Stereo.
class TubeUnit
{
public:
    enum Model { Preamp12AX7, Line12AT7, TwoStage, TriodePentode, kNumModels };
    static const char* modelName(int m)
    {
        static const char* n[] = { "12AX7 Preamp", "12AT7 Line", "Two Stage", "Triode + Pentode" };
        return n[std::clamp(m, 0, kNumModels - 1)];
    }

    struct Params
    {
        int model = Preamp12AX7;
        float bias = 0.0f; // -1 cold .. +1 hot
        float sag = 0.3f;  // 0..1
    };

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            a[c].prepare(fs); b[c].prepare(fs);
            inter[c].setCutoff(40.0, fs); interLp[c].setCutoff(12000.0, fs);
            pentLp[c].setCutoff(16000.0, fs); pentHp[c].setCutoff(10.0, fs);
            air[c].highShelf(9000.0, 0.7, 1.5, fs);
        }
        applied = -1;
        setParams(p);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) { a[c].reset(); b[c].reset(); inter[c].reset(); interLp[c].reset(); pentLp[c].reset(); pentHp[c].reset(); air[c].reset(); }
    }
    void setParams(const Params& np)
    {
        p = np;
        const float hot = p.bias; // -1..1
        TriodeStage::Settings sa, sb;
        sa.sag = sb.sag = p.sag;
        switch (p.model)
        {
            case Line12AT7:
                sa.type = TriodeType::T12AT7; sa.biasV = -2.2f * std::pow(2.0f, -hot); sa.inputVolts = 1.4f; sa.millerHz = 30000.0f; sa.blocking = 0.3f;
                break;
            case TwoStage:
                sa.type = TriodeType::T12AX7; sa.biasV = -1.5f * std::pow(2.0f, -hot); sa.inputVolts = 0.35f;
                sb.type = TriodeType::T12AX7; sb.biasV = -1.2f * std::pow(2.0f, -hot); sb.inputVolts = 0.9f; sb.millerHz = 16000.0f; sb.blocking = 0.7f;
                break;
            case TriodePentode:
                sa.type = TriodeType::T12AX7; sa.biasV = -1.4f * std::pow(2.0f, -hot); sa.inputVolts = 0.7f;
                break;
            case Preamp12AX7:
            default:
                sa.type = TriodeType::T12AX7; sa.biasV = -1.5f * std::pow(2.0f, -hot); sa.inputVolts = 0.8f;
                break;
        }
        pentBias = 0.12f + 0.12f * hot;
        for (int c = 0; c < 2; ++c) { a[c].set(sa); b[c].set(sb); }
        if (applied != p.model) { applied = p.model; reset(); }
    }

    inline float processChannel(int c, float x, float drive)
    {
        switch (p.model)
        {
            case TwoStage:
            {
                const float d1 = std::sqrt(drive);
                float y = a[c].process(x, d1);
                y = interLp[c].lp(inter[c].hp(y));
                return b[c].process(y, d1 * 1.3f) * 0.9f;
            }
            case TriodePentode:
            {
                const float t = a[c].process(x, drive);
                const float pd = 0.9f * drive;
                float pe = pentodeShape(x * pd, pentBias) / pd;
                pe = pentHp[c].hp(pentLp[c].lp(pe)) * (drive > 1.0f ? std::sqrt(drive) : 1.0f);
                return air[c].process(0.55f * t + 0.45f * pe);
            }
            default: return a[c].process(x, drive);
        }
    }
    inline void process(float& l, float& r, float drive, bool mono)
    {
        l = processChannel(0, l, drive);
        r = mono ? l : processChannel(1, r, drive);
    }

private:
    Params p;
    double fs = 48000.0;
    int applied = -1;
    float pentBias = 0.12f;
    TriodeStage a[2], b[2];
    OnePole inter[2], interLp[2], pentLp[2], pentHp[2];
    Biquad air[2];
};
} // namespace analog
