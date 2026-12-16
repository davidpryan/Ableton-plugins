#pragma once
// STFT stage (2048 / 75% overlap, sqrt-Hann) used for (a) spectral dynamics bands and
// (b) the 32-band sidechain "spacer" (Trackspacer-style ducking). Latency = N when active.
#include "EngineTypes.h"
#include "Fft.h"
#include <atomic>
#include <vector>

namespace prism
{
class SpectralStage
{
public:
    static constexpr int N = 2048, H = 512, NB = N / 2 + 1;
    static constexpr int latency = N;

    SpectralStage()
    {
        fft.init (N);
        win.resize (N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = (float) std::sqrt (0.5 - 0.5 * std::cos (2.0 * kPi * i / N));
        winSum = 0; for (float w : win) winSum += w;
        for (auto& g : spacerGr) g.store (0.f);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // reserve the per-band buffers so the audio thread never allocates when a spectral band is switched on
        for (int b = 0; b < kBands; ++b) { bandState[b].reserve (NB); bandAmt[b].reserve (NB); weight[b].reserve (NB); }
        reset();
        // spacer band edges (log, 20 Hz .. 20 kHz)
        for (int b = 0; b <= kSpacerBands; ++b) edge[b] = 20.0 * std::pow (1000.0, b / (double) kSpacerBands);
        for (int k = 0; k < NB; ++k)
        {
            const double f = k * fs / N;
            int bnd = -1;
            for (int b = 0; b < kSpacerBands; ++b) if (f >= edge[b] && f < edge[b + 1]) { bnd = b; break; }
            binBand[k] = bnd;
        }
    }

    void reset()
    {
        for (int c = 0; c < 4; ++c) { inRing[c].assign (N, 0.f); }
        outAcc[0].assign (N, 0.f); outAcc[1].assign (N, 0.f);
        wr = 0;
        for (auto& v : bandState) v.clear();
        for (auto& v : bandAmt) v.clear();
        for (auto& l : spLevel) l = -120.f;
        for (auto& l : spRed) l = 0.f;
    }

    // in-place on L/R. sc may be null (spacer then idles).
    void process (float* L, float* R, const float* scL, const float* scR, int n,
                  const BandParams* bands, const SpacerParams& sp, bool spectralOn, bool spacerOn)
    {
        params = bands; spacer = &sp; useSpectral = spectralOn; useSpacer = spacerOn; haveSc = scL != nullptr;
        for (int i = 0; i < n; ++i)
        {
            inRing[0][(size_t) wr] = L[i];
            inRing[1][(size_t) wr] = R[i];
            inRing[2][(size_t) wr] = scL ? scL[i] : 0.f;
            inRing[3][(size_t) wr] = scR ? scR[i] : 0.f;
            L[i] = outAcc[0][(size_t) wr];
            R[i] = outAcc[1][(size_t) wr];
            outAcc[0][(size_t) wr] = 0.f; outAcc[1][(size_t) wr] = 0.f;
            wr = (wr + 1) % N;
            if (wr % H == 0) frame();
        }
    }

    std::atomic<float> spacerGr[kSpacerBands];

private:
    using Cx = std::complex<float>;

    static void split (const Cx* z, Cx* a, Cx* b)
    {
        for (int k = 0; k < NB; ++k)
        {
            const Cx zk = z[k], zn = std::conj (z[(N - k) % N]);
            a[k] = (zk + zn) * 0.5f;
            const Cx d = (zk - zn) * 0.5f;     // = j * B
            b[k] = Cx (d.imag(), -d.real());   // d / j
        }
    }
    void analyse (int ch0, Cx* a, Cx* b)
    {
        for (int i = 0; i < N; ++i)
        {
            const size_t idx = (size_t) ((wr + i) % N);
            z[i] = Cx (win[(size_t) i] * inRing[ch0][idx], win[(size_t) i] * inRing[ch0 + 1][idx]);
        }
        fft.forward (z);
        split (z, a, b);
    }

    float binToLevel (float magSq) const
    {
        const float m = 2.f * std::sqrt (magSq) / (float) winSum;
        return 20.f * std::log10 (std::max (1e-7f, m));
    }

    void frame()
    {
        Cx XL[NB], XR[NB];
        analyse (0, XL, XR);
        bool needMs = false;
        float gL[NB], gR[NB], gM[NB], gS[NB];
        for (int k = 0; k < NB; ++k) gL[k] = gR[k] = gM[k] = gS[k] = 1.f;

        const float hopSec = (float) H / (float) fs;
        auto coef = [&] (float ms) { return std::exp (-hopSec / std::max (1e-4f, ms * 0.001f)); };

        if (useSpectral)
        {
            Cx XM[NB], XS[NB];
            bool haveMs = false;
            for (int bi = 0; bi < kBands; ++bi)
            {
                const BandParams& b = params[bi];
                if (! b.on || b.dyn != DynKind::Spectral) continue;
                if (bandState[bi].empty()) { bandState[bi].assign (NB, -120.f); bandAmt[bi].assign (NB, 0.f); weight[bi].clear(); }
                if (weight[bi].empty() || wFreq[bi] != b.freq || wQ[bi] != b.q || wType[bi] != (int) b.type)
                {
                    BandParams wp = b; if (! typeHasGain (wp.type)) wp.type = BandType::Bell;
                    const SectionList L = designBand (wp, 12.0);
                    weight[bi].assign (NB, 0.f);
                    for (int k = 1; k < NB; ++k)
                        weight[bi][(size_t) k] = (float) std::clamp (listMagDb (L, k * fs / N, fs, true) / 12.0, 0.0, 1.0);
                    wFreq[bi] = b.freq; wQ[bi] = b.q; wType[bi] = (int) b.type;
                }
                const bool ms = (b.place == Place::Mid || b.place == Place::Side);
                if (ms && ! haveMs)
                {
                    for (int k = 0; k < NB; ++k) { XM[k] = 0.5f * (XL[k] + XR[k]); XS[k] = 0.5f * (XL[k] - XR[k]); }
                    haveMs = true;
                }
                const float ca = coef (b.atk), cr = coef (b.rel);
                const float kneeDb = 8.f;
                for (int k = 1; k < NB; ++k)
                {
                    const float w = weight[bi][(size_t) k];
                    if (w < 0.01f) { bandAmt[bi][(size_t) k] *= cr; continue; }
                    float mag2;
                    switch (b.place)
                    {
                        case Place::Left:  mag2 = std::norm (XL[k]); break;
                        case Place::Right: mag2 = std::norm (XR[k]); break;
                        case Place::Mid:   mag2 = std::norm (XM[k]); break;
                        case Place::Side:  mag2 = std::norm (XS[k]); break;
                        default:           mag2 = 0.5f * (std::norm (XL[k]) + std::norm (XR[k])); break;
                    }
                    const float lvl = binToLevel (mag2);
                    float amt = std::clamp ((lvl - b.thr + kneeDb * 0.5f) / kneeDb, 0.f, 1.f);
                    if (b.below) amt = 1.f - amt;
                    float& st = bandAmt[bi][(size_t) k];
                    st = amt > st ? amt + (st - amt) * ca : amt + (st - amt) * cr;
                    const float gdb = b.range * w * st;
                    const float g = std::pow (10.f, gdb / 20.f);
                    switch (b.place)
                    {
                        case Place::Left:  gL[k] *= g; break;
                        case Place::Right: gR[k] *= g; break;
                        case Place::Mid:   gM[k] *= g; needMs = true; break;
                        case Place::Side:  gS[k] *= g; needMs = true; break;
                        default:           gL[k] *= g; gR[k] *= g; break;
                    }
                }
            }
        }

        if (useSpacer && spacer->on)
        {
            float red[kSpacerBands];
            for (auto& r : red) r = 0.f;
            if (haveSc)
            {
                Cx SL[NB], SR[NB];
                analyse (2, SL, SR);
                double pw[kSpacerBands] = {};
                for (int k = 1; k < NB; ++k)
                {
                    const int bnd = binBand[k];
                    if (bnd < 0) continue;
                    float p;
                    if (spacer->scMode == 1)      p = std::norm (0.5f * (SL[k] + SR[k]));
                    else if (spacer->scMode == 2) p = std::norm (0.5f * (SL[k] - SR[k]));
                    else                          p = 0.5f * (std::norm (SL[k]) + std::norm (SR[k]));
                    const float m = 2.f / (float) winSum;
                    pw[bnd] += (double) (p * m * m);
                }
                const float ca = coef (spacer->atk), cr = coef (spacer->rel);
                for (int b = 0; b < kSpacerBands; ++b)
                {
                    const double f = spacerCenter (b);
                    const double hp = spacer->scHp, lp = spacer->scLp;
                    const double w = 1.0 / std::sqrt (1.0 + std::pow (hp / f, 4.0)) / std::sqrt (1.0 + std::pow (f / lp, 4.0));
                    float lvl = (float) (10.0 * std::log10 (std::max (1e-14, pw[b])) + 20.0 * std::log10 (std::max (1e-6, w)));
                    float& st = spLevel[b];
                    st = lvl > st ? lvl + (st - lvl) * ca : lvl + (st - lvl) * cr;
                    float x = std::clamp ((st - spacer->thr) / std::max (1.f, spacer->range), 0.f, 1.f);
                    x = x * x * (3.f - 2.f * x);
                    red[b] = spacer->depth * spacer->amount * spacer->band[b] * x;
                }
            }
            else for (auto& l : spLevel) l = -120.f;
            for (int b = 0; b < kSpacerBands; ++b) spacerGr[b].store (red[b], std::memory_order_relaxed);
            // per-bin interpolation (log freq) of the band reductions
            const double l0 = std::log2 (spacerCenter (0)), l1 = std::log2 (spacerCenter (kSpacerBands - 1));
            for (int k = 1; k < NB; ++k)
            {
                const double f = std::max (1.0, k * fs / N);
                double pos = (std::log2 (f) - l0) / (l1 - l0) * (kSpacerBands - 1);
                pos = std::clamp (pos, 0.0, (double) kSpacerBands - 1.0001);
                const int i0 = (int) pos; const double fr = pos - i0;
                const float rdb = (float) (red[i0] * (1.0 - fr) + red[i0 + 1] * fr);
                if (rdb <= 0.001f) continue;
                const float g = std::pow (10.f, -rdb / 20.f);
                if (spacer->target == 0) { gL[k] *= g; gR[k] *= g; }
                else if (spacer->target == 1) { gM[k] *= g; needMs = true; }
                else { gS[k] *= g; needMs = true; }
            }
        }

        // smooth gains across frequency a little
        auto smooth = [] (float* g)
        {
            float prev = g[0];
            for (int k = 1; k < NB - 1; ++k) { const float cur = g[k]; g[k] = 0.25f * prev + 0.5f * cur + 0.25f * g[k + 1]; prev = cur; }
        };
        smooth (gL); smooth (gR);
        if (needMs) { smooth (gM); smooth (gS); }

        if (needMs)
        {
            for (int k = 0; k < NB; ++k)
            {
                Cx m = 0.5f * (XL[k] + XR[k]) * gM[k], s = 0.5f * (XL[k] - XR[k]) * gS[k];
                XL[k] = m + s; XR[k] = m - s;
            }
        }
        for (int k = 0; k < NB; ++k) { XL[k] *= gL[k]; XR[k] *= gR[k]; }

        // synthesis: Z = XL + j XR (full Hermitian-extended spectra)
        for (int k = 0; k < NB; ++k)
        {
            const Cx a = XL[k], b = XR[k];
            z[k] = a + Cx (-b.imag(), b.real());
            if (k > 0 && k < N / 2) z[N - k] = std::conj (a) + Cx (b.imag(), b.real());
        }
        fft.inverse (z);
        const float sc = 0.5f / (float) N;
        for (int i = 0; i < N; ++i)
        {
            const size_t idx = (size_t) ((wr + i) % N);
            outAcc[0][idx] += z[i].real() * sc * win[(size_t) i];
            outAcc[1][idx] += z[i].imag() * sc * win[(size_t) i];
        }
    }

    Fft fft;
    std::vector<float> win;
    double winSum = 1.0, fs = 48000.0, edge[kSpacerBands + 1] {};
    int binBand[NB] {};
    std::vector<float> inRing[4], outAcc[2];
    int wr = 0;
    Cx z[N];
    const BandParams* params = nullptr;
    const SpacerParams* spacer = nullptr;
    bool useSpectral = false, useSpacer = false, haveSc = false;
    std::vector<float> bandState[kBands], bandAmt[kBands], weight[kBands];
    float wFreq[kBands] {}, wQ[kBands] {};
    int wType[kBands] {};
    float spLevel[kSpacerBands] {}, spRed[kSpacerBands] {};
};
} // namespace prism
