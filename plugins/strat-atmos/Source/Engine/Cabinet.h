// Speaker cabinet impulse responses. The built-in cabinets are generated from a model of the
// speaker (resonance, cone break-up, roll-off), the cabinet (open or closed back) and the
// microphone (position on the cone, distance, floor bounce and room), so no audio files ship
// with the plug-in. User impulse responses can be loaded too. Pure C++.
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace sa
{
struct CabPeak { float hz, q, db; };

struct CabDef
{
    float resHz, resQ, resDb;   // speaker resonance in the box
    float hpHz, hpQ;            // low-frequency limit of the box
    float lpHz;                 // on-axis upper roll-off (two 2nd-order sections)
    bool openBack;
    float backDelayMs;          // open-back rear wave reaching the mic
    CabPeak peaks[5];
    uint32_t seed;              // cone break-up detail
};

inline const CabDef& cabDef(int c)
{
    static const CabDef defs[kNumCabTypes] = {
        {}, // off
        // 1x12 open back: airy, loose low end, a presence lift
        { 105, 1.4f, 4, 75, 0.6f, 5600, true, 1.2f, { { 400, 1.2f, -2.5f }, { 1500, 1.0f, 2 }, { 2600, 2.0f, 4 }, { 4200, 3, 2.5f }, { 220, 1.5f, 1.5f } }, 11u },
        // 2x12 open back: fuller, slightly darker, wider resonance
        { 95, 1.2f, 4.5f, 68, 0.6f, 5200, true, 1.6f, { { 350, 1.0f, -2 }, { 1200, 1.2f, 1.5f }, { 2300, 1.8f, 3.5f }, { 3600, 3, 2 }, { 180, 1.3f, 2 } }, 23u },
        // 4x12 closed back: tight thump, scooped low mids, strong upper mids
        { 110, 2.0f, 6, 85, 0.9f, 5000, false, 0, { { 500, 1.0f, -4 }, { 900, 2.0f, 1 }, { 2000, 1.6f, 4.5f }, { 3200, 2.5f, 3 }, { 140, 1.8f, 2.5f } }, 37u },
        // 1x10 small combo: boxy, small, bright mids, little bass
        { 150, 1.5f, 3, 120, 0.7f, 6000, true, 0.8f, { { 600, 1.4f, 2.5f }, { 1100, 1.5f, 2 }, { 2900, 2.2f, 4 }, { 4800, 3, 2 }, { 300, 1.2f, -1.5f } }, 41u },
        // 2x12 alnico: chimey, soft mids, glassy top
        { 100, 1.3f, 3.5f, 72, 0.6f, 6400, true, 1.4f, { { 450, 1.0f, -3 }, { 1300, 1.0f, -1 }, { 3000, 1.6f, 5 }, { 5000, 2.5f, 3 }, { 200, 1.4f, 1 } }, 53u },
        // 4x10 bass: deep, extended low end, softer top
        { 60, 1.2f, 4, 40, 0.8f, 4200, false, 0, { { 250, 1.0f, 1.5f }, { 700, 1.4f, -2 }, { 1600, 1.6f, 2.5f }, { 2800, 2.0f, 1.5f }, { 90, 1.2f, 2 } }, 67u },
        {}, // user
    };
    return defs[std::min(std::max(c, 0), kNumCabTypes - 1)];
}

// builds a built-in cabinet IR at sample rate fs. mic and distance are 0..1.
inline std::vector<float> buildCabinetIR(int cab, float mic, float distance, double fs)
{
    const CabDef& d = cabDef(cab);
    const int len = (int) std::ceil(0.09 * fs);
    std::vector<float> ir((size_t) len, 0.0f);
    if (cab <= C_Off || cab >= C_User) { ir.assign(1, 1.0f); return ir; }

    mic = clampf(mic, 0, 1);
    distance = clampf(distance, 0, 1);

    // impulse plus the delayed copies the microphone hears
    std::vector<float> excite((size_t) len, 0.0f);
    excite[0] = 1.0f;
    auto addTap = [&](double ms, float g)
    {
        const double pos = ms * 0.001 * fs;
        const int i = (int) pos;
        const float f = (float) (pos - i);
        if (i + 1 < len) { excite[(size_t) i] += g * (1 - f); excite[(size_t) (i + 1)] += g * f; }
    };
    // floor bounce: the path difference grows with distance
    addTap(0.15 + 2.2 * distance, 0.15f + 0.35f * distance);
    // open-back rear wave (inverted), more audible off-axis and further away
    if (d.openBack) addTap(d.backDelayMs + 0.6 * distance, -(0.12f + 0.18f * mic + 0.15f * distance));
    // room reflections, only once the mic moves back
    Rng rng;
    rng.s = d.seed * 2654435761u + 7u;
    const int nRefl = 14;
    for (int k = 0; k < nRefl; ++k)
    {
        const double t = 3.0 + 55.0 * std::pow((k + 0.5 + 0.4 * rng.next()) / nRefl, 1.3);
        const float g = distance * distance * 0.55f * std::exp(-(float) t / 28.0f) * (rng.next() > 0 ? 1.0f : -1.0f);
        addTap(t, g);
    }

    // filter chain: box, resonance, colour peaks, break-up, mic roll-off, proximity
    std::vector<Biquad> chain;
    Biquad b;
    b.highpass(fs, d.hpHz, d.hpQ); chain.push_back(b);
    b.highpass(fs, d.hpHz * (d.openBack ? 1.1 : 0.8), 0.6); chain.push_back(b);
    b.peak(fs, d.resHz, d.resQ, d.resDb); chain.push_back(b);
    for (const auto& p : d.peaks) { b.peak(fs, p.hz, p.q, p.db); chain.push_back(b); }
    // cone break-up: narrow peaks and dips between 2 and 8 kHz, stronger off-axis
    for (int k = 0; k < 6; ++k)
    {
        const double hz = 2000.0 * std::pow(4.0, (k + 0.5 + 0.35 * rng.next()) / 6.0);
        const double db = (k % 2 == 0 ? 1 : -1) * (2.0 + 3.0 * std::abs(rng.next())) * (0.6 + 0.6 * mic);
        b.peak(fs, hz, 4.0 + 3.0 * std::abs(rng.next()), db);
        chain.push_back(b);
    }
    // microphone position: the cap moves from the dust cap (bright) to the cone edge (dark)
    const double lp = d.lpHz * (1.25 - 0.62 * mic) * (1.0 - 0.18 * distance);
    b.lowpass(fs, lp, 0.75); chain.push_back(b);
    b.lowpass(fs, lp * 1.35, 0.6); chain.push_back(b);
    b.peak(fs, 3500, 1.0, 2.5 * (1.0 - mic) - 1.0); chain.push_back(b); // centre-cap "fizz"
    b.lowShelf(fs, 180, 4.0 * (1.0 - distance) * (1.0 - distance) - 1.0, 0.7); chain.push_back(b); // proximity effect
    b.lowpass(fs, std::min(19000.0, fs * 0.45), 0.707); chain.push_back(b);

    for (int i = 0; i < len; ++i)
    {
        float x = excite[(size_t) i];
        for (auto& f : chain) x = f.process(x);
        ir[(size_t) i] = x;
    }
    // fade the tail
    const int fade = len / 3;
    for (int i = 0; i < fade; ++i)
    {
        const float w = 0.5f + 0.5f * std::cos((float) kPi * (float) i / (float) fade);
        ir[(size_t) (len - fade + i)] *= w;
    }
    return ir;
}

// resamples a loaded IR to fs, trims silence, limits length to maxSeconds
inline std::vector<float> prepareUserIR(const std::vector<float>& src, double srcRate, double fs, double maxSeconds = 1.0)
{
    if (src.empty() || srcRate <= 0) return { 1.0f };
    const double ratio = srcRate / fs;
    const int maxLen = (int) (maxSeconds * fs);
    const int outLen = std::min(maxLen, (int) std::floor((double) (src.size() - 1) / ratio) + 1);
    std::vector<float> out((size_t) std::max(1, outLen), 0.0f);
    for (int i = 0; i < outLen; ++i)
    {
        const double p = i * ratio;
        const int k = (int) p;
        const float f = (float) (p - k);
        const float a = src[(size_t) std::min<size_t>((size_t) k, src.size() - 1)];
        const float c = src[(size_t) std::min<size_t>((size_t) k + 1, src.size() - 1)];
        out[(size_t) i] = a + (c - a) * f;
    }
    // trim the quiet tail
    float peak = 0;
    for (float v : out) peak = std::max(peak, std::abs(v));
    if (peak <= 0) return { 1.0f };
    int last = (int) out.size() - 1;
    while (last > 64 && std::abs(out[(size_t) last]) < peak * 1.0e-4f) --last;
    out.resize((size_t) last + 1);
    const int fade = std::min(256, (int) out.size() / 4);
    for (int i = 0; i < fade; ++i) out[out.size() - 1 - (size_t) i] *= (float) i / (float) fade;
    return out;
}

// scales an IR so a broadband signal keeps roughly the same level (energy normalisation)
inline void normaliseIR(std::vector<float>& ir, float targetEnergy = 0.35f)
{
    double e = 0;
    for (float v : ir) e += (double) v * v;
    if (e <= 1.0e-12) return;
    const float g = (float) std::sqrt(targetEnergy / e);
    for (auto& v : ir) v *= g;
}

// magnitude response (dB) of an IR at the given frequencies, for the display
inline std::vector<float> irResponseDb(const std::vector<float>& ir, double fs, const std::vector<float>& freqs)
{
    std::vector<float> out;
    out.reserve(freqs.size());
    const size_t n = std::min<size_t>(ir.size(), (size_t) (0.1 * fs));
    for (float f : freqs)
    {
        const double w = 2 * kPi * f / fs;
        double re = 0, im = 0;
        // direct DFT at a single frequency (Goertzel would also do; n is a few thousand at most)
        double cr = 1, ci = 0;
        const double sr = std::cos(w), si = -std::sin(w);
        for (size_t i = 0; i < n; ++i)
        {
            re += ir[i] * cr; im += ir[i] * ci;
            const double nr = cr * sr - ci * si;
            ci = cr * si + ci * sr;
            cr = nr;
        }
        out.push_back((float) (10.0 * std::log10(re * re + im * im + 1.0e-12)));
    }
    return out;
}
} // namespace sa
