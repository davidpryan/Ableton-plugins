// Align engine: JUCE-free so it can be unit tested on its own.
//
//  - Delay: a ring buffer read at fractional delays with a 16-tap windowed-sinc interpolator.
//  - Allpass: RBJ second-order allpass (phase rotation around a centre frequency).
//  - analysePhase(): one-shot multi-mic analysis of a captured main/reference pair. GCC-PHAT
//    cross-correlation finds the delay to sub-sample precision and the polarity; a grid search
//    then tries an allpass that lines up the remaining frequency-dependent phase.
//  - TimingAligner: real-time, lookahead alignment of a vocal double to a lead. It compares
//    six-band log-energy envelopes of the two signals frame by frame, picks the offset with the
//    lowest cost (with a smoothness penalty), and glides a variable delay towards it.
//
// Sign convention everywhere: a positive offset means the main (the signal being aligned)
// arrives LATER than the reference, so it has to move earlier.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace al
{
constexpr double kTwoPi = 6.283185307179586;
constexpr int kTaps = 16;                 // sinc interpolator length
constexpr int kPhases = 512;              // fractional positions in the table
constexpr int kPad = kTaps / 2;           // extra delay the interpolator needs to stay causal
constexpr double kPhaseLookSec = 0.025;   // Phase mode: shifts of +/-25 ms (about 8.5 m of mic distance)
constexpr double kTimingLookSec = 0.2;    // Timing mode lookahead
constexpr float kSpeedOfSoundCmPerMs = 34.3f;

inline float toDb (float x) { return 20.f * std::log10 (std::max (x, 1e-7f)); }

// ---------------------------------------------------------------------------------------------
struct SincTable
{
    float t[kPhases + 1][kTaps];
    SincTable()
    {
        const double cutoff = 0.94;   // slightly below Nyquist keeps the passband ripple low
        for (int p = 0; p <= kPhases; ++p)
        {
            const double f = (double) p / kPhases;
            double sum = 0;
            for (int k = 0; k < kTaps; ++k)
            {
                const double x = (double) (k - (kTaps / 2 - 1)) - f;   // taps sit at -7..8 around the read point
                const double s = std::abs (x) < 1e-9 ? cutoff : std::sin (kTwoPi * 0.5 * cutoff * x) / (kTwoPi * 0.5 * x);
                const double u = x / (kTaps / 2 + 0.5);                // Blackman window over the span
                const double w = std::abs (u) >= 1.0 ? 0.0 : 0.42 + 0.5 * std::cos (kTwoPi * 0.5 * u) + 0.08 * std::cos (kTwoPi * u);
                t[p][k] = (float) (s * w);
                sum += s * w;
            }
            for (int k = 0; k < kTaps; ++k) t[p][k] = (float) (t[p][k] / sum);
        }
    }
    static const SincTable& get() { static const SincTable s; return s; }
};

// Value of x at fractional index pos (x[i] for integer pos), zero outside 0..n-1.
inline float interpAt (const float* x, int n, double pos)
{
    const auto& T = SincTable::get();
    const double fl = std::floor (pos);
    const int i = (int) fl;
    const int ph = (int) std::lround ((pos - fl) * kPhases);
    float acc = 0.f;
    for (int k = 0; k < kTaps; ++k)
    {
        const int j = i + k - (kTaps / 2 - 1);
        if (j >= 0 && j < n) acc += x[j] * T.t[ph][k];
    }
    return acc;
}

// ---------------------------------------------------------------------------------------------
class Delay
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + kTaps * 2 + 4) size <<= 1;
        buf.assign ((size_t) size, 0.f); mask = size - 1; w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); w = 0; }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // The sample pushed d samples ago (d may be fractional). Actual delay is d + kPad.
    float read (double d) const
    {
        const auto& T = SincTable::get();
        const double pos = std::max (0.0, d) + kPad;
        const double fl = std::floor (pos);
        const int i = (int) fl;
        // Back-index b is the sample pushed b samples before the newest one. In forward time the read
        // point sits (1 - frac) after the sample at back-index i + 1, so use that phase of the table.
        const int ph = (int) std::lround ((1.0 - (pos - fl)) * kPhases);
        float acc = 0.f;
        const int newest = (w - 1) & mask;
        for (int k = 0; k < kTaps; ++k)
        {
            const int back = i + 1 + (kTaps / 2 - 1) - k;   // k = 0 -> i + 8 (oldest) ... k = 15 -> i - 7
            acc += buf[(size_t) ((newest - back) & mask)] * T.t[ph][k];
        }
        return acc;
    }
    float readInt (int d) const { return buf[(size_t) ((w - 1 - d - kPad) & mask)]; }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

// ---------------------------------------------------------------------------------------------
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void setAllpass (double sr, double f, double q)
    {
        const double w0 = kTwoPi * std::min (f, 0.45 * sr) / sr, alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0), a0 = 1.0 + alpha;
        b0 = (float) ((1.0 - alpha) / a0); b1 = (float) (-2.0 * c / a0); b2 = 1.f; a1 = b1; a2 = b0;
    }
    void setBandpass (double sr, double f, double q)
    {
        const double w0 = kTwoPi * std::min (f, 0.45 * sr) / sr, alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0), a0 = 1.0 + alpha;
        b0 = (float) (alpha / a0); b1 = 0.f; b2 = (float) (-alpha / a0); a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - alpha) / a0);
    }
    void setHighpass (double sr, double f, double q)
    {
        const double w0 = kTwoPi * std::min (f, 0.45 * sr) / sr, alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0), a0 = 1.0 + alpha;
        b0 = (float) ((1.0 + c) / 2.0 / a0); b1 = (float) (-(1.0 + c) / a0); b2 = b0; a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - alpha) / a0);
    }
};

// Phase (degrees, wrapped to -180..180) of the second-order allpass at frequency f.
inline float allpassPhaseDeg (double sr, double fc, double q, double f)
{
    const double w0 = kTwoPi * std::min (fc, 0.45 * sr) / sr, alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0);
    const double b0 = 1 - alpha, b1 = -2 * c, b2 = 1 + alpha;
    const double w = kTwoPi * f / sr;
    // H = (b0 + b1 z^-1 + b2 z^-2) / (b2 + b1 z^-1 + b0 z^-2)
    const double nr = b0 + b1 * std::cos (w) + b2 * std::cos (2 * w), ni = -(b1 * std::sin (w) + b2 * std::sin (2 * w));
    const double dr = b2 + b1 * std::cos (w) + b0 * std::cos (2 * w), di = -(b1 * std::sin (w) + b0 * std::sin (2 * w));
    double ph = std::atan2 (ni, nr) - std::atan2 (di, dr);
    while (ph > kTwoPi / 2) ph -= kTwoPi;
    while (ph < -kTwoPi / 2) ph += kTwoPi;
    return (float) (ph * 360.0 / kTwoPi);
}

// ---------------------------------------------------------------------------------------------
struct Fft
{
    int n = 0;
    std::vector<double> c, s;
    std::vector<int> rev;
    void init (int N)
    {
        n = N; c.resize ((size_t) N / 2); s.resize ((size_t) N / 2); rev.assign ((size_t) N, 0);
        for (int i = 0; i < N / 2; ++i) { c[(size_t) i] = std::cos (kTwoPi * i / N); s[(size_t) i] = -std::sin (kTwoPi * i / N); }
        int bits = 0; while ((1 << bits) < N) ++bits;
        for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
    }
    void run (double* re, double* im, bool inverse = false) const
    {
        for (int i = 0; i < n; ++i) { int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
        const double sg = inverse ? -1.0 : 1.0;
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const double wr = c[(size_t) (k * step)], wi = sg * s[(size_t) (k * step)];
                    const int a = i + k, b = a + half;
                    const double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                }
        }
    }
};

inline float correlation (const float* a, const float* b, int n)
{
    double ab = 0, aa = 0, bb = 0;
    for (int i = 0; i < n; ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
    return aa > 1e-12 && bb > 1e-12 ? (float) (ab / std::sqrt (aa * bb)) : 0.f;
}

// ---------------------------------------------------------------------------------------------
constexpr int kCurve = 241;   // cross-correlation display points across -maxLag..+maxLag
constexpr int kWave = 240;    // waveform overlay points

struct PhaseResult
{
    bool valid = false, flip = false, outOfRange = false, apUse = false;
    double lag = 0;              // samples; positive = main arrives later than the reference
    double maxLag = 0;           // search range used (samples), for the display
    float peak = 0;              // GCC-PHAT peak height (0..1, a confidence)
    float corrRaw = 0;           // correlation before Align (zero lag, as recorded)
    float corrAligned = 0;       // after delay + polarity
    float corrFinal = 0;         // after delay + polarity + allpass (same as corrAligned without allpass)
    float apFreq = 200.f, apQ = 0.7f;
    float curve[kCurve] {};
    float wRef[kWave] {}, wRaw[kWave] {}, wAligned[kWave] {};
    float waveMs = 0;            // span of the waveform overlay
};

// main and ref are mono, n samples, recorded at the same time. maxLagSec bounds the search.
inline PhaseResult analysePhase (const float* mainIn, const float* refIn, int n, double sr, double maxLagSec)
{
    PhaseResult res;
    const int maxLag = std::max (1, (int) std::lround (maxLagSec * sr));
    res.maxLag = maxLag;
    if (n < 4 * maxLag || n < 1024) return res;

    // gentle high-pass (30 Hz) removes DC and rumble that would smear the correlation
    std::vector<float> m ((size_t) n), r ((size_t) n);
    {
        Biquad hm, hr; hm.setHighpass (sr, 30.0, 0.707); hr.setHighpass (sr, 30.0, 0.707);
        for (int i = 0; i < n; ++i) { m[(size_t) i] = hm.process (mainIn[i]); r[(size_t) i] = hr.process (refIn[i]); }
    }
    double em = 0, er = 0;
    for (int i = 0; i < n; ++i) { em += (double) m[(size_t) i] * m[(size_t) i]; er += (double) r[(size_t) i] * r[(size_t) i]; }
    if (em / n < 1e-9 || er / n < 1e-9) return res;   // below about -90 dBFS RMS: nothing to analyse

    res.corrRaw = correlation (m.data(), r.data(), n);

    // GCC with partial PHAT weighting (beta 0.8): sharp peak but still robust to noise
    int N = 1; while (N < 2 * n) N <<= 1;
    Fft fft; fft.init (N);
    std::vector<double> mr ((size_t) N, 0.0), mi ((size_t) N, 0.0), rr ((size_t) N, 0.0), ri ((size_t) N, 0.0);
    for (int i = 0; i < n; ++i) { mr[(size_t) i] = m[(size_t) i]; rr[(size_t) i] = r[(size_t) i]; }
    fft.run (mr.data(), mi.data()); fft.run (rr.data(), ri.data());
    for (int k = 0; k < N; ++k)
    {
        // M * conj(R)
        const double xr = mr[(size_t) k] * rr[(size_t) k] + mi[(size_t) k] * ri[(size_t) k];
        const double xi = mi[(size_t) k] * rr[(size_t) k] - mr[(size_t) k] * ri[(size_t) k];
        const double mag = std::sqrt (xr * xr + xi * xi);
        const double wgt = mag > 1e-20 ? 1.0 / std::pow (mag, 0.8) : 0.0;
        mr[(size_t) k] = xr * wgt; mi[(size_t) k] = xi * wgt;
    }
    fft.run (mr.data(), mi.data(), true);
    auto cc = [&] (int lag) { return mr[(size_t) ((lag % N + N) % N)]; };   // peaks at lag where m[t + lag] ~ r[t]

    int best = 0; double bestAbs = -1;
    for (int l = -maxLag; l <= maxLag; ++l) if (std::abs (cc (l)) > bestAbs) { bestAbs = std::abs (cc (l)); best = l; }
    double zeroAbs = 0, sumAbs = 0;
    for (int l = -maxLag; l <= maxLag; ++l) sumAbs += std::abs (cc (l));
    zeroAbs = sumAbs / (2 * maxLag + 1);
    res.peak = (float) std::clamp ((bestAbs - zeroAbs) / std::max (bestAbs, 1e-20), 0.0, 1.0);
    res.flip = cc (best) < 0;

    // parabolic refinement on the signed (polarity-corrected) curve
    double frac = 0;
    if (best > -maxLag && best < maxLag)
    {
        const double sg = res.flip ? -1.0 : 1.0;
        const double y0 = sg * cc (best - 1), y1 = sg * cc (best), y2 = sg * cc (best + 1);
        const double den = y0 - 2 * y1 + y2;
        if (std::abs (den) > 1e-20) frac = std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5);
    }
    res.lag = best + frac;
    res.outOfRange = std::abs (best) >= maxLag - 1;

    // display curve: signed, normalised to the peak, binned with max-abs
    for (int c = 0; c < kCurve; ++c)
    {
        const int a = -maxLag + (int) std::floor ((double) c * (2 * maxLag + 1) / kCurve);
        const int b = std::max (a, -maxLag + (int) std::floor ((double) (c + 1) * (2 * maxLag + 1) / kCurve) - 1);
        double v = 0;
        for (int l = a; l <= b; ++l) if (std::abs (cc (l)) > std::abs (v)) v = cc (l);
        res.curve[c] = (float) (v / bestAbs);
    }

    // aligned main: m shifted earlier by lag, polarity applied
    const int lo = maxLag + kTaps, hi = n - maxLag - kTaps, len = hi - lo;
    std::vector<float> al ((size_t) len), rv ((size_t) len);
    const float sg = res.flip ? -1.f : 1.f;
    for (int i = 0; i < len; ++i) { al[(size_t) i] = sg * interpAt (m.data(), n, lo + i + res.lag); rv[(size_t) i] = r[(size_t) (lo + i)]; }
    res.corrAligned = correlation (al.data(), rv.data(), len);
    res.corrFinal = res.corrAligned;

    // allpass search: 2nd-order allpass on the aligned main, 30 Hz to 3 kHz, three widths.
    // Polarity is re-decided together with the allpass (a low allpass can flip the top end).
    {
        float bestC = res.corrAligned; bool bestFlip = false; float bf = 0, bq = 0;
        std::vector<float> y ((size_t) len);
        const float qs[] = { 0.5f, 0.8f, 1.4f };
        for (int fi = 0; fi < 40; ++fi)
        {
            const double f = 30.0 * std::pow (100.0, fi / 39.0);
            if (f > 0.4 * sr) break;
            for (float q : qs)
            {
                Biquad ap; ap.setAllpass (sr, f, q);
                for (int i = 0; i < len; ++i) y[(size_t) i] = ap.process (al[(size_t) i]);
                const float c = correlation (y.data(), rv.data(), len);
                if (c > bestC) { bestC = c; bestFlip = false; bf = (float) f; bq = q; }
                if (-c > bestC) { bestC = -c; bestFlip = true; bf = (float) f; bq = q; }
            }
        }
        if (bf > 0 && bestC > res.corrAligned + 0.03f)
        {
            res.apUse = true; res.apFreq = bf; res.apQ = bq; res.corrFinal = bestC;
            if (bestFlip) res.flip = ! res.flip;
        }
    }

    // waveform overlay around the loudest moment of the reference
    {
        int pk = lo; float pv = 0;
        for (int i = lo; i < hi; ++i) if (std::abs (r[(size_t) i]) > pv) { pv = std::abs (r[(size_t) i]); pk = i; }
        const int span = std::max ((int) (0.006 * sr), (int) (std::abs (res.lag) * 2.5));
        const int start = std::clamp (pk - span / 4, lo, std::max (lo, hi - span));
        res.waveMs = (float) (1000.0 * span / sr);
        Biquad ap; if (res.apUse) ap.setAllpass (sr, res.apFreq, res.apQ);
        const float fs = res.flip ? -1.f : 1.f;
        // run the allpass in from the start of the aligned region so it is settled
        std::vector<float> fin ((size_t) span);
        for (int i = lo; i < start + span; ++i)
        {
            float v = fs * interpAt (m.data(), n, i + res.lag);
            if (res.apUse) v = ap.process (v);
            if (i >= start) fin[(size_t) (i - start)] = v;
        }
        float mr_ = 1e-9f, mm_ = 1e-9f, ma_ = 1e-9f;
        for (int p = 0; p < kWave; ++p)
        {
            const double t = (double) p / (kWave - 1) * (span - 1);
            res.wRef[p] = interpAt (r.data(), n, start + t);
            res.wRaw[p] = interpAt (m.data(), n, start + t);
            res.wAligned[p] = interpAt (fin.data(), span, t);
            mr_ = std::max (mr_, std::abs (res.wRef[p])); mm_ = std::max (mm_, std::abs (res.wRaw[p])); ma_ = std::max (ma_, std::abs (res.wAligned[p]));
        }
        for (int p = 0; p < kWave; ++p) { res.wRef[p] /= mr_; res.wRaw[p] /= mm_; res.wAligned[p] /= ma_; }
    }
    res.valid = true;
    return res;
}

// ---------------------------------------------------------------------------------------------
class TimingAligner
{
public:
    static constexpr int kBands = 6;
    static constexpr int kRing = 256;          // frames kept (power of two)
    static constexpr double kHopSec = 0.005;
    static constexpr double kHalfWinSec = 0.05;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        hop = std::max (16, (int) std::lround (kHopSec * sr));
        look = (int) std::lround (kTimingLookSec * sr);
        lookF = look / hop;
        halfW = (int) std::lround (kHalfWinSec / kHopSec);
        const double fc[kBands] = { 150, 400, 1000, 2500, 5000, 9000 };
        for (int b = 0; b < kBands; ++b) { fm[b].setBandpass (sr, fc[b], 1.2); fr[b].setBandpass (sr, fc[b], 1.2); }
        reset();
    }
    void reset()
    {
        for (int b = 0; b < kBands; ++b) { fm[b].reset(); fr[b].reset(); am[b] = ar[b] = 0; }
        for (auto& f : em) f.fill (-70.f);
        for (auto& f : er) f.fill (-70.f);
        frame = 0; inHop = 0; kPrev = 0; target = delay = look; raw = 0; conf = 0; actM.fill (0.f); actR.fill (0.f);
    }
    void setParams (float maxShiftMs, float strength01, float responseMs)
    {
        maxK = std::clamp ((int) std::lround (maxShiftMs / 1000.0 / kHopSec), 1, lookF - halfW - 1);
        strength = std::clamp (strength01, 0.f, 1.f);
        smooth = 1.0 - std::exp (-1.0 / (std::max (1.f, responseMs) * 0.001 * sr));
    }
    int latency() const { return look; }

    // One analysis sample each of main and reference (mono). Returns the delay to read the main at.
    double push (float m, float r)
    {
        for (int b = 0; b < kBands; ++b)
        {
            const float ym = fm[b].process (m), yr = fr[b].process (r);
            am[b] += ym * ym; ar[b] += yr * yr;
        }
        if (++inHop >= hop) endFrame();

        // Glide towards the target. Where the main is silent at the read point the delay can jump
        // (nothing to hear); elsewhere it is capped at 3% speed (about half a semitone of momentary
        // pitch change while it moves).
        const int rf = frame - 1 - (int) (delay / hop);
        const bool silent = std::max ({ actM[(size_t) ((rf - 1) & (kRing - 1))], actM[(size_t) (rf & (kRing - 1))], actM[(size_t) ((rf + 1) & (kRing - 1))] }) < 0.02f;
        const double step = (target - delay) * smooth;
        const double cap = silent ? 8.0 : 0.03;
        delay += std::clamp (step, -cap, cap);
        return delay;
    }
    double delaySamples() const { return delay; }
    float rawOffsetMs() const { return (float) (raw * 1000.0 / sr); }               // detected
    float appliedOffsetMs() const { return (float) ((look - delay) * 1000.0 / sr); } // applied now
    float confidence() const { return conf; }

private:
    void endFrame()
    {
        const int idx = frame & (kRing - 1);
        float totM = 0, totR = 0;
        for (int b = 0; b < kBands; ++b)
        {
            em[(size_t) idx][(size_t) b] = std::max (-70.f, 10.f * std::log10 (std::max (am[b] / hop, 1e-12f)));
            er[(size_t) idx][(size_t) b] = std::max (-70.f, 10.f * std::log10 (std::max (ar[b] / hop, 1e-12f)));
            totM += am[b]; totR += ar[b]; am[b] = ar[b] = 0;
        }
        actM[(size_t) idx] = std::clamp ((10.f * std::log10 (std::max (totM / hop, 1e-12f)) + 60.f) / 25.f, 0.f, 1.f);
        actR[(size_t) idx] = std::clamp ((10.f * std::log10 (std::max (totR / hop, 1e-12f)) + 60.f) / 25.f, 0.f, 1.f);
        inHop = 0;
        ++frame;
        if (frame > lookF + halfW + 2) estimate();
    }

    void estimate()
    {
        const int t = frame - 1 - lookF;   // the frame now reaching the output
        auto E = [] (const std::vector<std::array<float, kBands>>& v, int f, int b) { return v[(size_t) (f & (kRing - 1))][(size_t) b]; };

        float wsum = 0;
        float w[64];
        for (int j = -halfW; j <= halfW; ++j) wsum += (w[j + halfW] = std::max (actR[(size_t) ((t + j) & (kRing - 1))], 0.f));
        if (wsum < 3.f) { conf = 0; return; }   // the lead is (mostly) silent here: hold the last offset

        float meanR[kBands];
        for (int b = 0; b < kBands; ++b) { float s = 0; for (int j = -halfW; j <= halfW; ++j) s += E (er, t + j, b); meanR[b] = s / (2 * halfW + 1); }

        float cost[256];
        double csum = 0;
        for (int k = -maxK; k <= maxK; ++k)
        {
            float meanM[kBands];
            for (int b = 0; b < kBands; ++b) { float s = 0; for (int j = -halfW; j <= halfW; ++j) s += E (em, t + k + j, b); meanM[b] = s / (2 * halfW + 1); }
            float c = 0, ws = 0;
            for (int j = -halfW; j <= halfW; ++j)
            {
                const float wj = std::max (w[j + halfW], actM[(size_t) ((t + k + j) & (kRing - 1))]);
                float d = 0;
                for (int b = 0; b < kBands; ++b)
                {
                    const float x = (E (em, t + k + j, b) - meanM[b]) - (E (er, t + j, b) - meanR[b]);
                    d += x * x;
                }
                c += wj * d; ws += wj;
            }
            cost[k + maxK] = c / std::max (ws, 1e-3f) / kBands;
            csum += cost[k + maxK];
        }
        const float mean = (float) (csum / (2 * maxK + 1));
        const float lambda = 0.25f * mean;
        int bk = 0; float bc = 1e30f, bareMin = 1e30f;
        for (int k = -maxK; k <= maxK; ++k)
        {
            const float c = cost[k + maxK] + lambda * (float) std::abs (k - kPrev) / (float) maxK;
            bareMin = std::min (bareMin, cost[k + maxK]);
            if (c < bc) { bc = c; bk = k; }
        }
        conf = mean > 1e-6f ? std::clamp ((mean - cost[bk + maxK]) / mean, 0.f, 1.f) : 0.f;
        if (conf < 0.2f) return;   // ambiguous: keep the previous offset
        double frac = 0;
        if (bk > -maxK && bk < maxK)
        {
            const double y0 = cost[bk - 1 + maxK], y1 = cost[bk + maxK], y2 = cost[bk + 1 + maxK], den = y0 - 2 * y1 + y2;
            if (den > 1e-9) frac = std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5);
        }
        kPrev = bk;
        raw = (bk + frac) * hop;
        target = look - strength * raw;
    }

    double sr = 48000.0;
    int hop = 240, look = 9600, lookF = 40, halfW = 10, maxK = 12;
    float strength = 1.f;
    double smooth = 0.001;
    Biquad fm[kBands], fr[kBands];
    float am[kBands] {}, ar[kBands] {};
    std::vector<std::array<float, kBands>> em = std::vector<std::array<float, kBands>> (kRing), er = std::vector<std::array<float, kBands>> (kRing);
    std::array<float, kRing> actM {}, actR {};
    int frame = 0, inHop = 0, kPrev = 0;
    double target = 0, delay = 0, raw = 0;
    float conf = 0;
};
} // namespace al
