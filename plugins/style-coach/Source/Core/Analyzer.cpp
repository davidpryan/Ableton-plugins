#include "Analyzer.h"
#include <numeric>

namespace sc
{
namespace
{
constexpr double kAbsGate = -70.0;
inline double msToLufs (double ms) { return ms > 1.0e-30 ? -0.691 + 10.0 * std::log10 (ms) : kSilenceDb; }
inline double lufsToMs (double l) { return std::pow (10.0, (l + 0.691) / 10.0); }
constexpr int kRecentBlocks = 100;   // 10 s of 100 ms sub-blocks
constexpr int kRecentSt = 600;       // 60 s of short-term values for the recent loudness range
}

//==============================================================================
void Analyzer::LoudnessHist::add (double ms)
{
    const double l = msToLufs (ms);
    if (l < kAbsGate) return;
    const int b = std::clamp ((int) ((l - kAbsGate) * 10.0), 0, kBins - 1);
    count[(size_t) b] += 1; power[(size_t) b] += ms;
}

double Analyzer::LoudnessHist::integrated (double relGate) const
{
    double c = 0, p = 0;
    for (int b = 0; b < kBins; ++b) { c += count[(size_t) b]; p += power[(size_t) b]; }
    if (c <= 0) return kSilenceDb;
    const double gate = msToLufs (p / c) + relGate;
    const int first = std::clamp ((int) std::ceil ((gate - kAbsGate) * 10.0), 0, kBins);
    c = 0; p = 0;
    for (int b = first; b < kBins; ++b) { c += count[(size_t) b]; p += power[(size_t) b]; }
    return c > 0 ? msToLufs (p / c) : kSilenceDb;
}

double Analyzer::LoudnessHist::range() const
{
    double c = 0, p = 0;
    for (int b = 0; b < kBins; ++b) { c += count[(size_t) b]; p += power[(size_t) b]; }
    if (c <= 0) return 0;
    const double gate = msToLufs (p / c) - 20.0;
    const int first = std::clamp ((int) std::ceil ((gate - kAbsGate) * 10.0), 0, kBins);
    double n = 0;
    for (int b = first; b < kBins; ++b) n += count[(size_t) b];
    if (n < 2) return 0;
    auto percentile = [&] (double q)
    {
        const double target = q * n;
        double acc = 0;
        for (int b = first; b < kBins; ++b)
        {
            acc += count[(size_t) b];
            if (acc >= target) return kAbsGate + (b + 0.5) * 0.1;
        }
        return kAbsGate + (kBins - 0.5) * 0.1;
    };
    return std::max (0.0, percentile (0.95) - percentile (0.10));
}

double Analyzer::gatedIntegrated (const std::deque<double>& blocks)
{
    double p = 0; int c = 0;
    for (double ms : blocks) if (msToLufs (ms) >= kAbsGate) { p += ms; ++c; }
    if (c == 0) return kSilenceDb;
    const double gate = msToLufs (p / c) - 10.0;
    p = 0; c = 0;
    for (double ms : blocks) if (msToLufs (ms) >= gate && msToLufs (ms) >= kAbsGate) { p += ms; ++c; }
    return c > 0 ? msToLufs (p / c) : kSilenceDb;
}

double Analyzer::rangeFrom (const std::deque<double>& st)
{
    std::vector<double> v;
    double p = 0; int c = 0;
    for (double ms : st) if (msToLufs (ms) >= kAbsGate) { p += ms; ++c; }
    if (c < 2) return 0;
    const double gate = msToLufs (p / c) - 20.0;
    for (double ms : st) { const double l = msToLufs (ms); if (l >= gate && l >= kAbsGate) v.push_back (l); }
    if (v.size() < 2) return 0;
    std::sort (v.begin(), v.end());
    auto at = [&] (double q) { return v[(size_t) std::clamp ((int) std::lround (q * (double) (v.size() - 1)), 0, (int) v.size() - 1)]; };
    return std::max (0.0, at (0.95) - at (0.10));
}

//==============================================================================
Analyzer::Analyzer() { prepare (48000.0); }

void Analyzer::prepare (double sampleRate)
{
    fs = sampleRate > 1000 ? sampleRate : 48000.0;

    // K-weighting for any sample rate (BS.1770 pre-filter + RLB high-pass, analytic form)
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (kPi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        for (auto& b : kPre)
            b.setNormalised (Vh + Vb * K / Q + K * K, 2.0 * (K * K - Vh), Vh - Vb * K / Q + K * K,
                             a0, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (kPi * f0 / fs);
        for (auto& b : kRlb)
            b.setNormalised (1.0, -2.0, 1.0, 1.0 + K / Q + K * K, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);
    }

    subLen = std::max (1, (int) std::lround (fs * 0.1));

    // true-peak interpolator: 48-tap windowed sinc, 4 phases of 12 taps
    tpTaps.assign (48, 0.0);
    for (int n = 0; n < 48; ++n)
    {
        const double t = (n - 23.5) / 4.0;
        const double sinc = std::abs (t) < 1e-12 ? 1.0 : std::sin (kPi * t) / (kPi * t);
        const double w = 0.42 - 0.5 * std::cos (2 * kPi * (n + 0.5) / 48.0) + 0.08 * std::cos (4 * kPi * (n + 0.5) / 48.0);
        tpTaps[(size_t) n] = sinc * w;
    }
    for (int p = 0; p < 4; ++p)
    {
        double s = 0;
        for (int j = 0; j < 12; ++j) s += tpTaps[(size_t) (p + 4 * j)];
        for (int j = 0; j < 12; ++j) tpTaps[(size_t) (p + 4 * j)] /= s;
    }

    // spectrum
    fftSize = 1024;
    while (fftSize < (int) (fs / 3.0)) fftSize <<= 1;
    hop = fftSize / 2;
    fft.prepare (fftSize);
    fftIn.assign ((size_t) fftSize, 0.0);
    fftBuf.assign ((size_t) fftSize, {});
    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i) window[(size_t) i] = 0.5 - 0.5 * std::cos (2 * kPi * i / fftSize);
    binBand.assign ((size_t) fftSize / 2, -1);
    for (int k = 1; k < fftSize / 2; ++k)
    {
        const double f = k * fs / fftSize;
        for (int b = 0; b < kNumBands; ++b)
        {
            const double c = bandCentreHz (b), lo = c * std::pow (2.0, -1.0 / 6.0), hi = c * std::pow (2.0, 1.0 / 6.0);
            if (f >= lo && f < hi) { binBand[(size_t) k] = b; break; }
        }
    }
    recentAlphaFrame = 1.0 - std::exp (-((double) hop / fs) / 10.0);
    recentAlphaBlock = 1.0 - std::exp (-0.1 / 10.0);

    for (int i = 0; i < 2; ++i)
    {
        lowL[i].lowPass (fs, kWidthSplitLowHz);  lowR[i].lowPass (fs, kWidthSplitLowHz);
        highL[i].highPass (fs, std::min (kWidthSplitHighHz, fs * 0.45)); highR[i].highPass (fs, std::min (kWidthSplitHighHz, fs * 0.45));
    }
    reset();
}

void Analyzer::reset()
{
    totalFrames = 0;
    for (auto* b : { &kPre[0], &kPre[1], &kRlb[0], &kRlb[1], &lowL[0], &lowL[1], &lowR[0], &lowR[1],
                     &highL[0], &highL[1], &highR[0], &highR[1] })
        b->reset();
    subPos = 0; subSum = 0;
    subBlocks.clear(); recentBlocks.clear(); recentSt.clear(); recentStMax.clear();
    histInt.clear(); histSt.clear();
    momentary = shortTerm = maxSt = maxStRecent = kSilenceDb;
    for (auto& h : tpHist) h.fill (0.0);
    tpPos = 0; tpMax = spMax = tpBlock = spBlock = 0;
    recentTp.clear(); recentSp.clear();
    nearFullRun[0] = nearFullRun[1] = 0;
    block.clear(); total.clear(); recent.clear();
    fftPos = 0; std::fill (fftIn.begin(), fftIn.end(), 0.0);
    bandSum.fill (0); bandRecent.fill (0);
}

void Analyzer::process (const float* L, const float* R, int n)
{
    if (L == nullptr) return;
    for (int i = 0; i < n; ++i)
        processSample ((double) L[i], R != nullptr ? (double) R[i] : (double) L[i]);
}

void Analyzer::processSample (double l, double r)
{
    ++totalFrames;

    // loudness
    const double kl = kRlb[0].process (kPre[0].process (l));
    const double kr = kRlb[1].process (kPre[1].process (r));
    subSum += kl * kl + kr * kr;

    // level, DC, clipping
    block.sq += 0.5 * (l * l + r * r);
    block.dc += 0.5 * (l + r);
    block.frames += 1;
    const double al = std::abs (l), ar = std::abs (r);
    spBlock = std::max (spBlock, std::max (al, ar));
    const double x[2] = { l, r };
    for (int c = 0; c < 2; ++c)
    {
        if (std::abs (x[c]) >= 0.9988) { if (++nearFullRun[c] == 3) block.clips += 1; }
        else nearFullRun[c] = 0;
    }

    // true peak
    if (tpEnabled)
    {
        tpPos = (tpPos + 11) % 12;          // newest sample goes to index tpPos, older ones follow
        tpHist[0][(size_t) tpPos] = l; tpHist[1][(size_t) tpPos] = r;
        for (int c = 0; c < 2; ++c)
        {
            const auto& h = tpHist[(size_t) c];
            for (int p = 0; p < 4; ++p)
            {
                double y = 0;
                for (int j = 0; j < 12; ++j) y += tpTaps[(size_t) (p + 4 * j)] * h[(size_t) ((tpPos + j) % 12)];
                tpBlock = std::max (tpBlock, std::abs (y));
            }
        }
    }

    // stereo bands
    const double lL = lowL[1].process (lowL[0].process (l)), lR = lowR[1].process (lowR[0].process (r));
    const double hL = highL[1].process (highL[0].process (l)), hR = highR[1].process (highR[0].process (r));
    const double mL = l - lL - hL, mR = r - lR - hR;
    const double bl[3] = { lL, mL, hL }, br[3] = { lR, mR, hR };
    for (int b = 0; b < kNumWidthBands; ++b)
    {
        const double M = 0.5 * (bl[b] + br[b]), S = 0.5 * (bl[b] - br[b]);
        block.eM[(size_t) b] += M * M; block.eS[(size_t) b] += S * S;
    }
    block.LL += l * l; block.RR += r * r; block.LR += l * r;
    block.lLL += lL * lL; block.lRR += lR * lR; block.lLR += lL * lR;

    // spectrum of the mid signal
    fftIn[(size_t) fftPos++] = 0.5 * (l + r);
    if (fftPos >= fftSize)
    {
        runFft();
        std::copy (fftIn.begin() + hop, fftIn.end(), fftIn.begin());
        fftPos = fftSize - hop;
    }

    if (++subPos >= subLen) endSubBlock();
}

void Analyzer::endSubBlock()
{
    const double ms = subSum / subLen;
    subSum = 0; subPos = 0;
    subBlocks.push_back (ms);
    while (subBlocks.size() > 30) subBlocks.pop_front();

    const size_t nb = subBlocks.size();
    if (nb >= 4)
    {
        const double m4 = (subBlocks[nb - 1] + subBlocks[nb - 2] + subBlocks[nb - 3] + subBlocks[nb - 4]) / 4.0;
        momentary = msToLufs (m4);
        histInt.add (m4);
        recentBlocks.push_back (m4);
        while ((int) recentBlocks.size() > kRecentBlocks) recentBlocks.pop_front();
    }
    if (nb >= 30)
    {
        const double st = std::accumulate (subBlocks.begin(), subBlocks.end(), 0.0) / 30.0;
        shortTerm = msToLufs (st);
        histSt.add (st);
        maxSt = std::max (maxSt, shortTerm);
        recentSt.push_back (st);
        while ((int) recentSt.size() > kRecentSt) recentSt.pop_front();
        recentStMax.push_back (shortTerm);
        while ((int) recentStMax.size() > kRecentBlocks) recentStMax.pop_front();
    }

    tpMax = std::max (tpMax, tpBlock); spMax = std::max (spMax, spBlock);
    recentTp.push_back (tpEnabled ? tpBlock : spBlock); recentSp.push_back (spBlock);
    while ((int) recentTp.size() > kRecentBlocks) recentTp.pop_front();
    while ((int) recentSp.size() > kRecentBlocks) recentSp.pop_front();
    tpBlock = spBlock = 0;

    total.addScaled (block, 1.0);
    recent.scale (1.0 - recentAlphaBlock);
    recent.addScaled (block, recentAlphaBlock);
    block.clear();
}

void Analyzer::runFft()
{
    for (int i = 0; i < fftSize; ++i) fftBuf[(size_t) i] = { fftIn[(size_t) i] * window[(size_t) i], 0.0 };
    fft.forward (fftBuf.data());
    std::array<double, kNumBands> pw {};
    for (int k = 1; k < fftSize / 2; ++k)
    {
        const int b = binBand[(size_t) k];
        if (b >= 0) pw[(size_t) b] += std::norm (fftBuf[(size_t) k]);
    }
    for (int b = 0; b < kNumBands; ++b)
    {
        bandSum[(size_t) b] += pw[(size_t) b];
        bandRecent[(size_t) b] = bandRecent[(size_t) b] * (1.0 - recentAlphaFrame) + pw[(size_t) b] * recentAlphaFrame;
    }
}

Snapshot Analyzer::snapshot (bool useRecent) const
{
    Snapshot s;
    const double secs = secondsAnalysed();
    s.seconds = useRecent ? std::min (secs, 10.0) : secs;
    s.valid = secs >= 3.0;
    s.momentary = momentary;
    s.shortTerm = shortTerm;

    if (useRecent)
    {
        s.integrated = gatedIntegrated (recentBlocks);
        s.lra = rangeFrom (recentSt);
        s.maxShortTerm = recentStMax.empty() ? kSilenceDb : *std::max_element (recentStMax.begin(), recentStMax.end());
        double tp = 0, sp = 0;
        for (double v : recentTp) tp = std::max (tp, v);
        for (double v : recentSp) sp = std::max (sp, v);
        s.truePeak = gainToDb (std::max (tp, tpBlock));
        s.samplePeak = gainToDb (std::max (sp, spBlock));
    }
    else
    {
        s.integrated = histInt.integrated (-10.0);
        s.lra = histSt.range();
        s.maxShortTerm = maxSt;
        s.truePeak = gainToDb (std::max (tpEnabled ? std::max (tpMax, tpBlock) : 0.0, std::max (spMax, spBlock)));
        s.samplePeak = gainToDb (std::max (spMax, spBlock));
    }

    const Acc& a = useRecent ? recent : total;
    const double frames = std::max (1.0, a.frames);
    s.rms = powerToDb (a.sq / frames);
    s.dcOffset = a.dc / frames;
    s.crest = s.samplePeak > kSilenceDb + 1 && s.rms > kSilenceDb + 1 ? s.samplePeak - s.rms : 0.0;
    s.plr = s.integrated > kAbsGate ? s.truePeak - s.integrated : 0.0;
    s.clipsPerMinute = a.clips / std::max (frames / fs / 60.0, 1.0 / 60.0);

    const auto& bp = useRecent ? bandRecent : bandSum;
    const double totalP = std::accumulate (bp.begin(), bp.end(), 0.0);
    if (totalP > 0)
    {
        for (int b = 0; b < kNumBands; ++b) s.bands[(size_t) b] = powerToDb (bp[(size_t) b] / totalP, -200.0);
        normaliseDb (s.bands);
    }
    s.broad = broadFromBands (s.bands);

    double mAll = 0, sAll = 0;
    for (int b = 0; b < kNumWidthBands; ++b)
    {
        const double m = a.eM[(size_t) b], sd = a.eS[(size_t) b];
        s.width[(size_t) b] = (m + sd) > 1.0e-20 ? 100.0 * sd / (m + sd) : 0.0;
        mAll += m; sAll += sd;
    }
    s.widthAll = (mAll + sAll) > 1.0e-20 ? 100.0 * sAll / (mAll + sAll) : 0.0;
    s.correlation = (a.LL > 1e-20 && a.RR > 1e-20) ? a.LR / std::sqrt (a.LL * a.RR) : 1.0;
    s.lowCorrelation = (a.lLL > 1e-20 && a.lRR > 1e-20) ? a.lLR / std::sqrt (a.lLL * a.lRR) : 1.0;
    return s;
}
}
