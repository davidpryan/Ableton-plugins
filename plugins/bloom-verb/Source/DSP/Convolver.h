#pragma once
#include "Primitives.h"
#include <memory>

namespace bloom
{
/** Pre-computed, immutable impulse response in partitioned-spectrum form. Built off the audio thread. */
struct ConvIR
{
    static constexpr int B = 512, FN = 1024, BINS = 513;
    int numTail = 0;                 // number of FFT partitions (k = 1..numTail)
    std::vector<float> head[2];      // first B taps, reversed (for a contiguous dot product)
    std::vector<float> spec[2];      // numTail * BINS * 2 floats (re, im)
    int lengthSamples = 0;

    static std::shared_ptr<const ConvIR> build (const std::vector<float>& L, const std::vector<float>& R)
    {
        auto ir = std::make_shared<ConvIR>();
        const std::vector<float>* src[2] = { &L, &R };
        const int len = (int) std::min (L.size(), R.size());
        ir->lengthSamples = len;
        ir->numTail = len > B ? (len - 1) / B : 0;     // partitions 1..numTail cover samples [B, (numTail+1)*B)
        static const FFT fft (FN);
        std::vector<std::complex<float>> tmp ((size_t) FN);
        for (int c = 0; c < 2; ++c)
        {
            const auto& h = *src[c];
            ir->head[c].assign ((size_t) B, 0.0f);
            for (int i = 0; i < B && i < len; ++i) ir->head[c][(size_t) (B - 1 - i)] = h[(size_t) i];
            ir->spec[c].assign ((size_t) ir->numTail * BINS * 2, 0.0f);
            for (int k = 1; k <= ir->numTail; ++k)
            {
                std::fill (tmp.begin(), tmp.end(), std::complex<float> (0, 0));
                for (int i = 0; i < B; ++i)
                {
                    const int idx = k * B + i;
                    if (idx < len) tmp[(size_t) i] = h[(size_t) idx];
                }
                fft.forward (tmp.data());
                float* o = ir->spec[c].data() + (size_t) (k - 1) * BINS * 2;
                for (int b = 0; b < BINS; ++b) { o[2 * b] = tmp[(size_t) b].real(); o[2 * b + 1] = tmp[(size_t) b].imag(); }
            }
        }
        return ir;
    }
};

/** Zero-latency uniform-partitioned convolver for one channel: direct-form head + FFT tail. */
class ConvChannel
{
public:
    void prepare (const ConvIR* ir)
    {
        const int B = ConvIR::B;
        hist.assign ((size_t) B * 2, 0.0f);
        inBlock.assign ((size_t) B, 0.0f);
        tailOut.assign ((size_t) B, 0.0f);
        overlap.assign ((size_t) B, 0.0f);
        const size_t slots = (size_t) std::max (1, ir ? ir->numTail : 1);
        fdl.assign (slots * ConvIR::BINS * 2, 0.0f);
        numSlots = (int) slots; headSlot = 0; p = 0;
        accRe.assign (ConvIR::BINS, 0.0f); accIm.assign (ConvIR::BINS, 0.0f);
        tmp.assign ((size_t) ConvIR::FN, std::complex<float> (0, 0));
    }

    inline float tick (const ConvIR& ir, int ch, float x)
    {
        const int B = ConvIR::B;
        hist[(size_t) p] = x; hist[(size_t) (p + B)] = x;
        const float* w = hist.data() + p + 1;
        const float* h = ir.head[ch].data();
        float acc0 = 0, acc1 = 0, acc2 = 0, acc3 = 0;
        for (int j = 0; j < B; j += 4)
        {
            acc0 += h[j] * w[j]; acc1 += h[j + 1] * w[j + 1];
            acc2 += h[j + 2] * w[j + 2]; acc3 += h[j + 3] * w[j + 3];
        }
        const float y = (acc0 + acc1) + (acc2 + acc3) + tailOut[(size_t) p];
        inBlock[(size_t) p] = x;
        if (++p == B) { p = 0; endBlock (ir, ch); }
        return y;
    }

private:
    void endBlock (const ConvIR& ir, int ch)
    {
        static const FFT fft (ConvIR::FN);
        const int B = ConvIR::B, BINS = ConvIR::BINS;
        if (ir.numTail == 0) { std::fill (tailOut.begin(), tailOut.end(), 0.0f); return; }
        for (int i = 0; i < B; ++i) { tmp[(size_t) i] = inBlock[(size_t) i]; tmp[(size_t) (i + B)] = 0; }
        fft.forward (tmp.data());
        headSlot = (headSlot + 1) % numSlots;
        float* slot = fdl.data() + (size_t) headSlot * BINS * 2;
        for (int b = 0; b < BINS; ++b) { slot[2 * b] = tmp[(size_t) b].real(); slot[2 * b + 1] = tmp[(size_t) b].imag(); }
        std::fill (accRe.begin(), accRe.end(), 0.0f); std::fill (accIm.begin(), accIm.end(), 0.0f);
        const float* spec = ir.spec[ch].data();
        float* ar = accRe.data(); float* ai = accIm.data();
        for (int k = 1; k <= ir.numTail; ++k)
        {
            const int s = ((headSlot - (k - 1)) % numSlots + numSlots) % numSlots;
            const float* X = fdl.data() + (size_t) s * BINS * 2;
            const float* H = spec + (size_t) (k - 1) * BINS * 2;
            for (int b = 0; b < BINS; ++b)
            {
                const float xr = X[2 * b], xi = X[2 * b + 1], hr = H[2 * b], hi = H[2 * b + 1];
                ar[b] += xr * hr - xi * hi;
                ai[b] += xr * hi + xi * hr;
            }
        }
        for (int b = 0; b < BINS; ++b) tmp[(size_t) b] = { ar[b], ai[b] };
        for (int b = 1; b < BINS - 1; ++b) tmp[(size_t) (ConvIR::FN - b)] = std::conj (tmp[(size_t) b]);
        tmp[(size_t) (BINS - 1)] = { tmp[(size_t) (BINS - 1)].real(), 0.0f };
        tmp[0] = { tmp[0].real(), 0.0f };
        fft.inverse (tmp.data());
        for (int i = 0; i < B; ++i)
        {
            tailOut[(size_t) i] = tmp[(size_t) i].real() + overlap[(size_t) i];
            overlap[(size_t) i] = tmp[(size_t) (i + B)].real();
        }
    }
    std::vector<float> hist, inBlock, tailOut, overlap, fdl, accRe, accIm;
    std::vector<std::complex<float>> tmp;
    int numSlots = 1, headSlot = 0, p = 0;
};

// ---------------------------------------------------------------------------------------------
// Synthetic impulse responses (original, procedurally generated; no sampled material).
// ---------------------------------------------------------------------------------------------
struct IRSpec { const char* name; float rt, preMs, hiStart, hiEnd, attackMs, erGain, erSpanMs; };
inline const IRSpec& irSpec (int type)
{
    static const IRSpec t[] = {
        { "Hall",       2.4f, 15, 12000, 1800, 40, 0.5f, 70 },
        { "Large Hall", 4.5f, 25, 10000, 1200, 80, 0.4f, 110 },
        { "Cathedral",  8.0f, 35,  8000,  900, 150, 0.35f, 160 },
        { "Plate",      2.0f,  0, 16000, 4000,   3, 0.0f, 1 },
        { "Chamber",    1.4f,  8,  7000, 1500,  15, 0.6f, 45 },
        { "Room",       0.5f,  3,  9000, 2500,   5, 0.9f, 25 },
        { "Dark Cloud", 6.0f, 20,  2000,  400, 120, 0.2f, 90 },
    };
    return t[std::max (0, std::min (6, type))];
}

inline void generateIR (int type, double sr, float stretch, float lengthFrac,
                        std::vector<float>& outL, std::vector<float>& outR)
{
    const IRSpec& s = irSpec (type);
    const float rt = s.rt * clampf (stretch, 0.25f, 4.0f);
    const int pre = (int) (s.preMs * 0.001 * sr);
    const int fullLen = (int) std::min (10.0 * sr, (double) (rt * 1.15f * (float) sr) + pre);
    const int len = std::max (ConvIR::B * 2, (int) ((float) fullLen * clampf (lengthFrac, 0.05f, 1.0f)));
    std::vector<float>* outs[2] = { &outL, &outR };
    for (int c = 0; c < 2; ++c)
    {
        auto& o = *outs[c];
        o.assign ((size_t) len, 0.0f);
        Rng rng (0x9E3779B9u * (uint32_t) (type + 1) + (uint32_t) c * 7919u);
        float lpz = 0, hpz = 0;
        const float hpA = std::exp (-kTwoPi * 60.0f / (float) sr);
        const float onsetA = std::exp (-1.0f / (0.001f * s.attackMs * (float) sr));
        float onset = 1.0f;     // decays toward 0 -> (1-onset) rises
        const float decayPerSample = std::pow (10.0f, -3.0f / (rt * (float) sr));
        float env = 1.0f;
        for (int i = pre; i < len; ++i)
        {
            const float t = (float) (i - pre) / (float) sr;
            const float fc = s.hiStart * std::pow (s.hiEnd / s.hiStart, std::min (1.0f, t / rt));
            const float a = std::exp (-kTwoPi * fc / (float) sr);
            lpz = rng.gaussian() * (1.0f - a) + a * lpz;
            hpz = lpz * (1.0f - hpA) + hpA * hpz;
            onset *= onsetA; env *= decayPerSample;
            o[(size_t) i] = (lpz - hpz) * env * (1.0f - onset);
        }
        // early reflections
        const int nEr = s.erGain > 0 ? 28 : 0;
        for (int k = 0; k < nEr; ++k)
        {
            const float u = rng.uniform();
            const int pos = pre + (int) ((0.002f + std::pow (u, 1.6f) * s.erSpanMs * 0.001f) * (float) sr);
            if (pos < len) o[(size_t) pos] += s.erGain * 0.6f * rng.bipolar() * std::pow (10.0f, -2.0f * (float) (pos - pre) / (float) sr / (s.erSpanMs * 0.001f) * 0.5f);
        }
        const int fade = std::min (len / 2, (int) (0.05 * sr));
        for (int i = 0; i < fade; ++i) o[(size_t) (len - 1 - i)] *= (float) i / (float) fade;
    }
    double e = 0; for (int i = 0; i < len; ++i) e += outL[(size_t) i] * outL[(size_t) i] + outR[(size_t) i] * outR[(size_t) i];
    const float g = e > 0 ? std::sqrt (0.35f * 2.0f / (float) e) : 1.0f;
    for (auto* o : outs) for (auto& v : *o) v *= g;
}

inline void normaliseIR (std::vector<float>& L, std::vector<float>& R, float energy = 0.35f)
{
    double e = 0; const size_t n = std::min (L.size(), R.size());
    for (size_t i = 0; i < n; ++i) e += L[i] * L[i] + R[i] * R[i];
    const float g = e > 0 ? std::sqrt (energy * 2.0f / (float) e) : 1.0f;
    for (auto& v : L) v *= g;
    for (auto& v : R) v *= g;
}
} // namespace bloom
