#include "Features.h"
#include "Dsp.h"
#include <algorithm>
#include <cmath>

namespace sm
{
std::array<float, kFeatureDims> Features::vector() const
{
    std::array<float, kFeatureDims> v {};
    v[0] = std::log2(std::max(centroid, 20.0f));
    v[1] = std::log2(std::max(spread, 20.0f));
    v[2] = flatness;
    v[3] = std::log2(std::max(rolloff, 20.0f));
    v[4] = low; v[5] = lowMid; v[6] = mid; v[7] = high;
    v[8] = std::log2(std::max(decay, 0.005f));
    v[9] = std::log2(std::max(length, 0.005f));
    for (int b = 0; b < kNumBands; ++b) v[10 + b] = bands[b] / 20.0f;
    return v;
}

Features analyse(const SampleData& s, double maxSeconds)
{
    const int n = s.frames();
    std::vector<float> mono((size_t) n);
    for (int i = 0; i < n; ++i)
        mono[(size_t) i] = 0.5f * (s.left[(size_t) i] + (s.right.empty() ? s.left[(size_t) i] : s.right[(size_t) i]));
    return analyse(mono.data(), n, s.sampleRate, maxSeconds);
}

Features analyse(const float* in, int numSamples, double sr, double maxSeconds)
{
    Features f;
    if (in == nullptr || numSamples < 16 || sr < 1000) return f;

    // Resample to 32 kHz (linear) so every number means the same thing at any file rate.
    const double tr = 32000.0;
    const int srcN = std::min(numSamples, (int) (maxSeconds * sr));
    const int n = std::max(16, (int) ((double) srcN * tr / sr));
    std::vector<float> x((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double p = (double) i * sr / tr;
        const int i0 = std::min((int) p, srcN - 1), i1 = std::min(i0 + 1, srcN - 1);
        const double fr = p - i0;
        float v = (float) (in[i0] * (1.0 - fr) + in[i1] * fr);
        x[(size_t) i] = std::isfinite(v) ? v : 0.0f;
    }

    // Trim leading silence (below -60 dB of peak) so attack times are comparable.
    float pk = 0;
    for (float v : x) pk = std::max(pk, std::fabs(v));
    if (pk < 1e-5f) return f;
    int start = 0;
    while (start < n - 1 && std::fabs(x[(size_t) start]) < pk * 0.001f) ++start;
    x.erase(x.begin(), x.begin() + start);
    const int len = (int) x.size();
    f.peak = pk;

    double sumSq = 0; int zc = 0;
    for (int i = 0; i < len; ++i)
    {
        sumSq += (double) x[(size_t) i] * x[(size_t) i];
        if (i > 0 && ((x[(size_t) i] >= 0) != (x[(size_t) i - 1] >= 0))) ++zc;
    }

    // Envelope in 2 ms frames (RMS).
    const int hop = 64; // 2 ms at 32 kHz
    std::vector<float> env;
    for (int i = 0; i + hop <= len; i += hop)
    {
        double e = 0;
        for (int k = 0; k < hop; ++k) e += (double) x[(size_t) (i + k)] * x[(size_t) (i + k)];
        env.push_back((float) std::sqrt(e / hop));
    }
    if (env.empty()) env.push_back(pk);
    const int peakIdx = (int) (std::max_element(env.begin(), env.end()) - env.begin());
    const float envPk = env[(size_t) peakIdx];
    f.attack = (float) peakIdx * hop / (float) tr;
    int i20 = peakIdx, i40 = peakIdx;
    // Use the last frame above the threshold, so a sound with several hits (a clap) counts its tail.
    for (int i = (int) env.size() - 1; i >= peakIdx; --i) if (env[(size_t) i] > envPk * 0.1f) { i20 = i; break; }
    for (int i = (int) env.size() - 1; i >= peakIdx; --i) if (env[(size_t) i] > envPk * 0.01f) { i40 = i; break; }
    f.decay = (float) (i20 - peakIdx + 1) * hop / (float) tr;
    f.length = (float) (i40 + 1) * hop / (float) tr;

    // Onsets in the first 60 ms: local maxima that rise at least 3 dB above the preceding dip.
    {
        const int lim = std::min((int) env.size(), 30);
        float dip = env[0]; int count = 0; bool rising = true;
        for (int i = 1; i < lim; ++i)
        {
            if (env[(size_t) i] < dip) dip = env[(size_t) i];
            if (rising && env[(size_t) i] < env[(size_t) i - 1])
            {
                if (env[(size_t) i - 1] > dip * 1.41f && env[(size_t) i - 1] > envPk * 0.2f) ++count;
                rising = false; dip = env[(size_t) i];
            }
            else if (! rising && env[(size_t) i] > env[(size_t) i - 1]) rising = true;
        }
        f.onsets = std::max(1, count);
    }

    // Spectrum: energy-weighted average of 2048-point frames over the audible part (max 400 ms).
    const int N = 2048;
    std::vector<double> mag(N / 2 + 1, 0.0);
    std::vector<std::complex<double>> buf((size_t) N);
    const int specEnd = std::min(len, std::max(N, (int) (std::min(f.length, 0.4f) * tr)));
    int frames = 0;
    for (int s0 = 0; s0 < specEnd; s0 += N / 2)
    {
        double e = 0;
        for (int k = 0; k < N; ++k)
        {
            const int idx = s0 + k;
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * k / (N - 1));
            const double v = idx < len ? x[(size_t) idx] : 0.0;
            buf[(size_t) k] = { v * w, 0.0 };
            e += v * v;
        }
        if (e < 1e-12 && frames > 0) break;
        fft(buf);
        for (int k = 0; k <= N / 2; ++k) mag[(size_t) k] += std::norm(buf[(size_t) k]);
        ++frames;
    }
    const double binHz = tr / N;
    double tot = 0, wsum = 0, logSum = 0, linSum = 0;
    int cnt = 0;
    for (int k = 1; k <= N / 2; ++k)
    {
        const double p = mag[(size_t) k];
        tot += p;
        wsum += p * k * binHz;
        logSum += std::log(p + 1e-20);
        linSum += p;
        ++cnt;
    }
    if (tot <= 1e-20) return f;
    f.centroid = (float) (wsum / tot);
    double var = 0;
    for (int k = 1; k <= N / 2; ++k) var += mag[(size_t) k] * std::pow(k * binHz - f.centroid, 2.0);
    f.spread = (float) std::sqrt(var / tot);
    f.flatness = (float) (std::exp(logSum / cnt) / (linSum / cnt));
    double acc = 0;
    for (int k = 1; k <= N / 2; ++k) { acc += mag[(size_t) k]; if (acc >= 0.85 * tot) { f.rolloff = (float) (k * binHz); break; } }
    double lo = 0, lm = 0, md = 0, hi = 0, domP = 0; int domK = 1;
    for (int k = 1; k <= N / 2; ++k)
    {
        const double hz = k * binHz, p = mag[(size_t) k];
        if (hz < 150) lo += p; else if (hz < 800) lm += p; else if (hz < 4000) md += p; else hi += p;
        if (hz >= 25 && hz < 1000 && p > domP) { domP = p; domK = k; }
    }
    f.low = (float) (lo / tot); f.lowMid = (float) (lm / tot); f.mid = (float) (md / tot); f.high = (float) (hi / tot);
    f.dominant = (float) (domK * binHz);

    // 12 log-spaced bands from 40 Hz to 16 kHz.
    double bandE[kNumBands] = {};
    for (int k = 1; k <= N / 2; ++k)
    {
        const double hz = k * binHz;
        if (hz < 40 || hz >= 16000) continue;
        int b = (int) (std::log(hz / 40.0) / std::log(16000.0 / 40.0) * kNumBands);
        b = std::min(std::max(b, 0), kNumBands - 1);
        bandE[b] += mag[(size_t) k];
    }
    double maxB = 1e-20;
    for (double e : bandE) maxB = std::max(maxB, e);
    for (int b = 0; b < kNumBands; ++b)
        f.bands[(size_t) b] = (float) std::max(-60.0, 10.0 * std::log10(bandE[b] / maxB + 1e-12));

    f.rms = (float) std::sqrt(sumSq / std::max(1, std::min(len, (int) (f.length * tr) + 1)));
    f.zcr = (float) zc / ((float) len / (float) tr);
    f.valid = true;
    return f;
}
} // namespace sm
