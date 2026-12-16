#include "Analysis.h"
#include "Modules.h"

namespace mma
{
void Analyzer::prepare(double sampleRate)
{
    fs = sampleRate;
    win.resize(kN);
    for (int i = 0; i < kN; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos(2.0 * kPi * i / kN));
    bufL.assign(kN, 0.0f); bufR.assign(kN, 0.0f);
    xl.assign(kN, {}); xr.assign(kN, {});
    power.assign(kN / 2 + 1, 0.0);
    prevMag.assign(kN / 2 + 1, -120.0);
    scratchDb.assign(kN / 2 + 1, 0.0f); scratchOut.assign(kN / 2 + 1, 0.0f);
    lowL.lowpass(120.0, 0.7071, fs); lowR.lowpass(120.0, 0.7071, fs);
    loud.prepare(fs);
    start();
}

void Analyzer::start()
{
    fill = 0; samples = 0; frames = 0;
    std::fill(power.begin(), power.end(), 0.0);
    std::fill(prevMag.begin(), prevMag.end(), -120.0);
    for (int b = 0; b < 4; ++b) { sideE[b] = midE[b] = bandMs[b] = 0; }
    centroidNum = centroidDen = peakSum = 0;
    fluxMean = 0; onsets = 0; sinceOnset = 100;
    lowLL = lowRR = lowLR = 0;
    lowL.reset(); lowR.reset();
    loud.reset();
}

void Analyzer::push(const float* l, const float* r, int n)
{
    loud.process(l, r, n);
    for (int i = 0; i < n; ++i)
    {
        const double a = lowL.process(l[i]), b = lowR.process(r[i]);
        lowLL += a * a; lowRR += b * b; lowLR += a * b;
        bufL[(size_t) fill] = l[i]; bufR[(size_t) fill] = r[i];
        if (++fill == kN)
        {
            frame();
            std::copy(bufL.begin() + kHop, bufL.end(), bufL.begin());
            std::copy(bufR.begin() + kHop, bufR.end(), bufR.begin());
            fill = kN - kHop;
        }
    }
    samples += n;
}

void Analyzer::frame()
{
    double w2 = 0;
    for (int i = 0; i < kN; ++i)
    {
        xl[(size_t) i] = { bufL[(size_t) i] * win[(size_t) i], 0.0f };
        xr[(size_t) i] = { bufR[(size_t) i] * win[(size_t) i], 0.0f };
        w2 += (double) win[(size_t) i] * win[(size_t) i];
    }
    fft.perform(xl.data(), false);
    fft.perform(xr.data(), false);
    const int bins = kN / 2 + 1;
    const double norm = 2.0 / ((double) kN * w2);
    // skip silence
    double total = 0;
    for (int k = 1; k < bins - 1; ++k) total += 0.5 * (std::norm(xl[(size_t) k]) + std::norm(xr[(size_t) k])) * norm;
    if (total < 1e-7) return;
    ++frames;
    const double binHz = fs / kN;
    double flux = 0;
    for (int k = 1; k < bins - 1; ++k)
    {
        const auto L = xl[(size_t) k], R = xr[(size_t) k];
        const double pm = std::norm(0.5f * (L + R)) * norm, ps = std::norm(0.5f * (L - R)) * norm;
        const double p = 0.5 * (std::norm(L) + std::norm(R)) * norm;
        power[(size_t) k] += p;
        const double f = k * binHz;
        const int b = widthBandFor(f, xover);
        midE[b] += pm; sideE[b] += ps; bandMs[b] += p;
        centroidNum += f * p; centroidDen += p;
        const double mag = 10.0 * std::log10(p + 1e-14);
        scratchDb[(size_t) k] = (float) mag;
        if (f < 8000.0) flux += std::max(0.0, mag - prevMag[(size_t) k]);
        prevMag[(size_t) k] = mag;
    }
    scratchDb[0] = scratchDb[1]; scratchDb[(size_t) bins - 1] = scratchDb[(size_t) bins - 2];
    // onsets: spectral flux above its running mean
    flux /= (double) bins;
    if (frames > 2 && flux > fluxMean * 1.6 + 0.3 && sinceOnset >= 2) { ++onsets; sinceOnset = 0; }
    else ++sinceOnset;
    fluxMean += 0.1 * (flux - fluxMean);
    // narrow peaks: how far bins stick out above a third-octave envelope
    ResonanceParams rp; rp.depth = 1.0f / 1.2f; rp.selectivity = 0.6f; rp.sharpness = 1.0f; rp.loHz = 150; rp.hiHz = 12000;
    ResonanceSuppressor::computeTargetReduction(scratchDb.data(), bins, binHz, rp, scratchOut.data(), scratchSc);
    double e2 = 0; int cnt = 0;
    for (int k = 0; k < bins; ++k)
    {
        const double f = k * binHz;
        if (f < 150 || f > 12000) continue;
        e2 += (double) scratchOut[(size_t) k] * scratchOut[(size_t) k]; ++cnt;
    }
    peakSum += cnt > 0 ? std::sqrt(e2 / cnt) : 0.0;
}

LearnStats Analyzer::finish() const
{
    LearnStats s;
    s.seconds = (double) samples / fs;
    if (frames < 2) return s;
    s.valid = true;
    const double binHz = fs / kN;
    const int bins = kN / 2 + 1;
    for (int b = 0; b < kThirdOctBands; ++b)
    {
        const double lo = thirdOctHz(b) / std::pow(2.0, 1.0 / 6.0), hi = thirdOctHz(b) * std::pow(2.0, 1.0 / 6.0);
        double e = 0;
        int k0 = std::max(1, (int) std::floor(lo / binHz)), k1 = std::min(bins - 2, (int) std::ceil(hi / binHz));
        for (int k = k0; k <= k1; ++k)
        {
            const double f = k * binHz;
            // fractional edge weights keep narrow low bands smooth
            const double wlo = std::clamp((f + binHz * 0.5 - lo) / binHz, 0.0, 1.0), whi = std::clamp((hi - (f - binHz * 0.5)) / binHz, 0.0, 1.0);
            e += power[(size_t) k] * std::min(wlo, whi);
        }
        s.bandDb[b] = (float) (10.0 * std::log10(e / frames + 1e-14));
    }
    for (int b = 0; b < 4; ++b)
    {
        s.width[b] = midE[b] > 1e-12 ? (float) std::sqrt(sideE[b] / midE[b]) : 0.0f;
        s.bandRmsDb[b] = (float) (10.0 * std::log10(bandMs[b] / frames + 1e-14));
    }
    s.centroidHz = centroidDen > 0 ? (float) (centroidNum / centroidDen) : 1000.0f;
    s.onsetsPerSec = (float) (onsets / std::max(0.1, frames * (double) kHop / fs));
    s.peakiness = (float) (peakSum / frames);
    s.lowMonoCorrelation = (lowLL > 1e-12 && lowRR > 1e-12) ? (float) (lowLR / std::sqrt(lowLL * lowRR)) : 1.0f;
    s.lufs = loud.integrated();
    s.truePeakDb = loud.truePeakDb();
    s.lra = loud.range();
    s.plr = loud.plr();
    return s;
}

LearnStats analyseBuffer(const float* l, const float* r, int n, double fs)
{
    Analyzer a;
    a.prepare(fs);
    for (int i = 0; i < n; i += 4096) a.push(l + i, r + i, std::min(4096, n - i));
    return a.finish();
}
} // namespace mma
