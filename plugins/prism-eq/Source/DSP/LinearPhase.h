#pragma once
// Linear-phase path: zero-phase kernel design from the analog band responses + a uniformly
// partitioned stereo (mid/side domain) convolver with crossfaded kernel swaps.
#include "EngineTypes.h"
#include "Fft.h"
#include <vector>
#include <memory>
#include <atomic>

namespace prism
{
struct KernelJob
{
    BandParams slots[kSlots];
    float gainDb[kSlots] {};     // effective gain per slot
    double fs = 48000.0;
    int taps = 4096;
};

// kernel[o][i]: taps from M/S input i to L/R output o
struct KernelSet
{
    int taps = 0;
    std::vector<float> k[2][2];
};

class KernelDesigner
{
public:
    static bool slotActive (const BandParams& b, float gain)
    {
        if (! b.on) return false;
        if (typeHasGain (b.type)) return std::fabs (gain) > 0.005f;
        return true;
    }

    void design (const KernelJob& job, KernelSet& out)
    {
        const int K = job.taps, Nk = 2 * K, bins = Nk / 2 + 1;
        if (fft.getSize() != Nk) { fft.init (Nk); buf.assign ((size_t) Nk, {}); }
        for (auto& g : grp) g.assign ((size_t) bins, 0.0);
        for (int s = 0; s < kSlots; ++s)
        {
            const auto& b = job.slots[s];
            if (! slotActive (b, job.gainDb[s])) continue;
            const SectionList L = designBand (b, job.gainDb[s]);
            int gi = 0;
            switch (b.place) { case Place::Stereo: gi = 0; break; case Place::Left: gi = 1; break; case Place::Right: gi = 2; break;
                               case Place::Mid: gi = 3; break; case Place::Side: gi = 4; break; }
            auto& G = grp[gi];
            const double df = job.fs / Nk;
            const bool brick = L.brickwall;
            const double lo = std::log2 (std::max (1.0, (double) b.freq));
            for (int i = 0; i < bins; ++i)
            {
                const double f = std::max (df * 0.25, i * df);
                double db;
                if (brick)
                {
                    const double x = std::log2 (f) - lo;       // octaves from corner
                    const double w = 1.0 / 14.0;
                    double a;
                    if (b.type == BandType::LowCut) a = x >= 0 ? 1.0 : (x <= -w ? 0.0 : 0.5 * (1.0 + std::cos (kPi * (-x) / w)));
                    else                            a = x <= 0 ? 1.0 : (x >= w ? 0.0 : 0.5 * (1.0 + std::cos (kPi * x / w)));
                    db = 20.0 * std::log10 (std::max (1e-6, a));
                }
                else db = listMagDb (L, f, job.fs, true);
                G[(size_t) i] += db;
            }
        }
        out.taps = K;
        // Build 4 time-domain kernels. L' = HsHl (M+S)-path, R' = HsHr (M-S)-path; M/S bands scale M and S first.
        // kLM = HsHl*Hm, kLS = HsHl*Hsd, kRM = HsHr*Hm, kRS = -HsHr*Hsd
        auto make = [&] (std::vector<float>& dst, int a, int b2, double sign)
        {
            for (int i = 0; i < bins; ++i)
            {
                const double db = grp[0][(size_t) i] + grp[(size_t) a][(size_t) i] + grp[(size_t) b2][(size_t) i];
                const double amp = std::pow (10.0, std::max (-160.0, db) / 20.0) * sign;
                buf[(size_t) i] = { amp, 0.0 };
                if (i > 0 && i < Nk / 2) buf[(size_t) (Nk - i)] = { amp, 0.0 };
            }
            fft.inverse (buf.data());
            dst.assign ((size_t) K, 0.f);
            for (int j = 0; j < K; ++j)
            {
                const int idx = ((j - K / 2) % Nk + Nk) % Nk;
                const double w = 0.42 - 0.5 * std::cos (2.0 * kPi * (j + 0.5) / K) + 0.08 * std::cos (4.0 * kPi * (j + 0.5) / K);
                dst[(size_t) j] = (float) (buf[(size_t) idx].real() / Nk * w);
            }
        };
        make (out.k[0][0], 1, 3, 1.0);    // L from M : Hs*Hl*Hm
        make (out.k[0][1], 1, 4, 1.0);    // L from S : Hs*Hl*Hsd
        make (out.k[1][0], 2, 3, 1.0);
        make (out.k[1][1], 2, 4, -1.0);
    }

private:
    FftD fft;
    std::vector<std::complex<double>> buf;
    std::vector<double> grp[5];
};

// Uniformly partitioned convolver working in the M/S domain: inputs (L,R) -> (M,S) -> kernels -> (L,R).
// Kernels are prepared off the audio thread (fillFromSet) and handed over through a small lock-free pool.
class MsConvolver
{
public:
    static constexpr int P = 256;      // hop / partition size
    static constexpr int F = 2 * P;
    static constexpr int NB = P + 1;
    using Cx = std::complex<float>;

    void prepare (int maxTaps)
    {
        fft.init (F);
        maxParts = (maxTaps + P - 1) / P;
        for (int c = 0; c < 2; ++c) x[c].assign ((size_t) maxParts * NB, Cx());
        for (auto& pk : pool)
        {
            for (int o = 0; o < 2; ++o) for (int i = 0; i < 2; ++i) pk.k[o][i].assign ((size_t) maxParts * NB, Cx());
            pk.state.store (0);
            pk.parts = 1;
        }
        Y0.resize (NB); Y1.resize (NB); Z0.resize (NB); Z1.resize (NB);
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (x[c].begin(), x[c].end(), Cx());
            inBuf[c].assign (F, 0.f); outBuf[c].assign (P, 0.f);
        }
        ring = 0; pos = 0;
        // release everything the audio thread owned
        for (auto& pk : pool) if (pk.state.load() == 3) pk.state.store (0);
        cur = -1; pend = -1;
    }

    // ---- worker thread side ----
    int acquireFree()
    {
        for (int i = 0; i < 3; ++i)
        {
            int e = 0;
            if (pool[i].state.compare_exchange_strong (e, 1)) return i;
        }
        for (int i = 0; i < 3; ++i)   // replace a ready-but-unconsumed kernel with the newer one
        {
            int e = 2;
            if (pool[i].state.compare_exchange_strong (e, 1)) return i;
        }
        return -1;
    }
    void fillFromSet (int idx, const KernelSet& ks, FftT<float>& wfft, std::vector<Cx>& tmpw)
    {
        auto& pk = pool[idx];
        const int parts = std::min (maxParts, (ks.taps + P - 1) / P);
        pk.parts = parts;
        tmpw.resize (F);
        for (int o = 0; o < 2; ++o)
            for (int i = 0; i < 2; ++i)
                for (int p = 0; p < parts; ++p)
                {
                    for (int n = 0; n < F; ++n)
                    {
                        const int k = p * P + n;
                        tmpw[(size_t) n] = (n < P && k < ks.taps) ? Cx (ks.k[o][i][(size_t) k], 0.f) : Cx();
                    }
                    wfft.forward (tmpw.data());
                    for (int b = 0; b < NB; ++b) pk.k[o][i][(size_t) (p * NB + b)] = tmpw[(size_t) b];
                }
    }
    void publish (int idx) { pool[idx].state.store (2); }
    void discard (int idx) { pool[idx].state.store (0); }
    int maxPartitions() const { return maxParts; }

    // ---- audio thread ----
    bool hasKernel() const { return cur >= 0; }
    static int latency (int taps) { return P + taps / 2; }

    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), sd = 0.5f * (l[i] - r[i]);
            inBuf[0][(size_t) (P + pos)] = m;
            inBuf[1][(size_t) (P + pos)] = sd;
            l[i] = outBuf[0][(size_t) pos];
            r[i] = outBuf[1][(size_t) pos];
            if (++pos == P) { hop(); pos = 0; }
        }
    }

private:
    struct PartKernel
    {
        std::vector<Cx> k[2][2];
        int parts = 1;
        std::atomic<int> state { 0 };   // 0 free, 1 building, 2 ready, 3 used by audio thread
    };

    void accumulate (const PartKernel& pk, Cx* A0, Cx* A1)
    {
        for (int b = 0; b < NB; ++b) { A0[b] = {}; A1[b] = {}; }
        for (int p = 0; p < pk.parts; ++p)
        {
            const int xr = ((ring - p) % maxParts + maxParts) % maxParts;
            const Cx* XM = &x[0][(size_t) xr * NB];
            const Cx* XS = &x[1][(size_t) xr * NB];
            const Cx* k00 = &pk.k[0][0][(size_t) p * NB];
            const Cx* k01 = &pk.k[0][1][(size_t) p * NB];
            const Cx* k10 = &pk.k[1][0][(size_t) p * NB];
            const Cx* k11 = &pk.k[1][1][(size_t) p * NB];
            for (int b = 0; b < NB; ++b)
            {
                A0[b] += XM[b] * k00[b] + XS[b] * k01[b];
                A1[b] += XM[b] * k10[b] + XS[b] * k11[b];
            }
        }
    }
    void toTime (const Cx* Y, float* dst)
    {
        for (int b = 0; b < NB; ++b) tmp[(size_t) b] = Y[b];
        for (int b = 1; b < P; ++b) tmp[(size_t) (F - b)] = std::conj (Y[b]);
        fft.inverse (tmp);
        for (int n = 0; n < P; ++n) dst[n] = tmp[P + n].real() * (1.0f / F);
    }
    void hop()
    {
        ring = (ring + 1) % maxParts;
        for (int c = 0; c < 2; ++c)
        {
            for (int n = 0; n < F; ++n) tmp[(size_t) n] = { inBuf[c][(size_t) n], 0.f };
            fft.forward (tmp);
            for (int b = 0; b < NB; ++b) x[c][(size_t) ring * NB + b] = tmp[(size_t) b];
            for (int n = 0; n < P; ++n) inBuf[c][(size_t) n] = inBuf[c][(size_t) (P + n)];
        }
        if (pend < 0)
            for (int i = 0; i < 3; ++i)
            {
                int e = 2;
                if (pool[i].state.compare_exchange_strong (e, 3)) { if (cur < 0) cur = i; else pend = i; break; }
            }
        if (cur < 0) { std::fill (outBuf[0].begin(), outBuf[0].end(), 0.f); std::fill (outBuf[1].begin(), outBuf[1].end(), 0.f); return; }
        float o0[P], o1[P];
        accumulate (pool[cur], Y0.data(), Y1.data());
        toTime (Y0.data(), o0); toTime (Y1.data(), o1);
        if (pend >= 0)
        {
            accumulate (pool[pend], Z0.data(), Z1.data());
            float p0[P], p1[P];
            toTime (Z0.data(), p0); toTime (Z1.data(), p1);
            for (int n = 0; n < P; ++n)
            {
                const float t = (n + 0.5f) / P;
                o0[n] += (p0[n] - o0[n]) * t;
                o1[n] += (p1[n] - o1[n]) * t;
            }
            pool[cur].state.store (0);
            cur = pend; pend = -1;
        }
        for (int n = 0; n < P; ++n) { outBuf[0][(size_t) n] = o0[n]; outBuf[1][(size_t) n] = o1[n]; }
    }

    FftT<float> fft;
    int maxParts = 1, ring = 0, pos = 0, cur = -1, pend = -1;
    std::vector<Cx> x[2];
    PartKernel pool[3];
    std::vector<float> inBuf[2], outBuf[2];
    std::vector<Cx> Y0, Y1, Z0, Z1;
    Cx tmp[F];
};
} // namespace prism
