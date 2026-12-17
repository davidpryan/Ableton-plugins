// Limiter and Meters - metering and mix-check analysis (JUCE-free).
//   * ITU-R BS.1770-4 K-weighted loudness: momentary, short-term, integrated (gated), loudness range, true peak
//   * stereo field: correlation, width, balance, mono-sum loss, low-end mono compatibility
//   * FFT spectrum analyser
//   * streaming / broadcast loudness targets and the pass-warn-fail mix-check panels with fix-it tips
#pragma once
#include "Limiter.h"
#include <cstdio>
#include <string>

namespace lm
{
constexpr float kSilenceDb = -120.f;
inline float energyToLufs (double e) { return e > 1e-12 ? (float) (-0.691 + 10.0 * std::log10 (e)) : kSilenceDb; }

// ---------------------------------------------------------------- biquad (double precision)
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
    static Biquad lowpass (double fs, double f0, double q)
    {
        const double w = 2.0 * 3.14159265358979323846 * f0 / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        Biquad b; b.b0 = (1.0 - c) / 2.0 / a0; b.b1 = (1.0 - c) / a0; b.b2 = b.b0; b.a1 = -2.0 * c / a0; b.a2 = (1.0 - al) / a0; return b;
    }
};

// ---------------------------------------------------------------- K weighting (BS.1770-4, any sample rate)
struct KWeight
{
    Biquad shelf, hp;
    void prepare (double fs)
    {
        const double pi = 3.14159265358979323846;
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (pi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (pi * f0 / fs), a0 = 1.0 + K / Q + K * K;
            hp.b0 = 1.0 / a0 * 1.0; hp.b1 = -2.0 / a0; hp.b2 = 1.0 / a0;
            hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
            // libebur128 keeps the numerator 1,-2,1 un-normalised; the overall gain is then a0-independent
            hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        }
        reset();
    }
    void reset() { shelf.reset(); hp.reset(); }
    double process (double x) { return hp.process (shelf.process (x)); }
};

// ---------------------------------------------------------------- loudness histograms
struct LoudHist
{
    static constexpr int kBins = 900;                 // 0.1 LU bins, -70 .. +20 LUFS
    double cnt[kBins] {}, en[kBins] {};
    double total = 0.0, energy = 0.0;
    void clear() { std::fill (cnt, cnt + kBins, 0.0); std::fill (en, en + kBins, 0.0); total = energy = 0.0; }
    static int binOf (float l) { return (int) std::floor ((l + 70.f) * 10.f); }
    static float lowerEdge (int b) { return (float) b * 0.1f - 70.f; }
    void add (float lufs, double e)
    {
        if (lufs < -70.f) return;
        const int b = std::min (kBins - 1, std::max (0, binOf (lufs)));
        cnt[b] += 1.0; en[b] += e; total += 1.0; energy += e;
    }
    // mean energy of all entries >= threshold
    bool gatedMean (float thr, double& meanE) const
    {
        double c = 0, e = 0;
        for (int b = std::max (0, binOf (thr)); b < kBins; ++b) { c += cnt[b]; e += en[b]; }
        if (c <= 0) return false;
        meanE = e / c;
        return true;
    }
    float percentile (float thr, double q) const   // q in 0..1 over entries >= thr
    {
        double c = 0; const int b0 = std::max (0, binOf (thr));
        for (int b = b0; b < kBins; ++b) c += cnt[b];
        if (c <= 0) return kSilenceDb;
        double acc = 0; const double target = q * (c - 1.0);
        for (int b = b0; b < kBins; ++b) { acc += cnt[b]; if (acc > target) return lowerEdge (b) + 0.05f; }
        return lowerEdge (kBins - 1);
    }
};

// ---------------------------------------------------------------- loudness meter
class LoudnessMeter
{
public:
    void prepare (double rate)
    {
        sr = rate; hop = std::max (1, (int) std::lround (rate * 0.1));
        for (auto& k : kw) k.prepare (rate);
        tp.setFactor (4);
        reset();
    }
    void reset()
    {
        for (auto& k : kw) k.reset();
        accL = accR = 0.0; cnt = 0; nBlocks = 0;
        std::fill (blk, blk + 30, 0.0);
        hI.clear(); hS.clear();
        mom = sh = integ = lra = kSilenceDb; maxMom = maxSh = kSilenceDb;
        peak = 0.f; truePk = 0.f;
        for (auto& h : th) std::fill (h, h + 16, 0.f);
        ip[0] = ip[1] = 0.f; lastMomBlock = lastShBlock = 0.0; samples = 0;
    }

    void process (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float xl = l[i], xr = r ? r[i] : l[i];
            // BS.1770: sum over the channels present. A mono input is one channel (counting it twice reads 3 LU hot)
            const double kl = kw[0].process (xl);
            accL += kl * kl;
            if (r) { const double kr = kw[1].process (xr); accR += kr * kr; }
            peak = std::max (peak, std::max (std::fabs (xl), std::fabs (xr)));
            const float xs[2] = { xl, xr };
            for (int c = 0; c < 2; ++c)
            {
                std::memmove (th[c], th[c] + 1, sizeof (float) * 15);
                th[c][15] = xs[c];
                const float s0 = std::fabs (th[c][TruePeak::K - 1 + 0]);
                const float ic = tp.intervalPeak (th[c]);
                truePk = std::max (truePk, std::max (s0, std::max (ic, ip[c])));
                ip[c] = ic;
            }
            if (++cnt == hop) { endBlock(); cnt = 0; }
        }
        samples += n;
    }

    float momentary() const { return mom; }
    float shortTerm() const { return sh; }
    float integrated() const { return integ; }
    float range() const { return lra; }
    float maxMomentary() const { return maxMom; }
    float maxShortTerm() const { return maxSh; }
    float samplePeakDb() const { return peak > 0.f ? linToDb (peak) : kSilenceDb; }
    float truePeakDb() const { return truePk > 0.f ? linToDb (truePk) : kSilenceDb; }
    double seconds() const { return (double) samples / sr; }
    // PLR: peak to loudness ratio
    float plr() const { return (integ > kSilenceDb + 1.f && truePk > 0.f) ? truePeakDb() - integ : 0.f; }

private:
    void endBlock()
    {
        const double z = (accL + accR) / hop;   // channel-weighted mean square of this 100 ms block
        accL = accR = 0.0;
        for (int i = 29; i > 0; --i) blk[i] = blk[i - 1];
        blk[0] = z; ++nBlocks;
        if (nBlocks >= 1)
        {
            // momentary may use fewer blocks until 400 ms are available
            const int m = std::min (4, nBlocks); double e = 0; for (int i = 0; i < m; ++i) e += blk[i];
            e /= 4.0; mom = energyToLufs (e); maxMom = std::max (maxMom, mom);
            if (nBlocks >= 4) hI.add (mom, e);
        }
        if (nBlocks >= 30)
        {
            double e = 0; for (int i = 0; i < 30; ++i) e += blk[i]; e /= 30.0;
            sh = energyToLufs (e); maxSh = std::max (maxSh, sh); hS.add (sh, e);
        }
        else
        {
            double e = 0; for (int i = 0; i < nBlocks; ++i) e += blk[i]; e /= 30.0; sh = energyToLufs (e);
        }
        // integrated (two-stage gate)
        if (hI.total > 0)
        {
            const float rel = energyToLufs (hI.energy / hI.total) - 10.f;
            double me; if (hI.gatedMean (rel, me)) integ = energyToLufs (me);
        }
        if (hS.total > 0)
        {
            const float rel = energyToLufs (hS.energy / hS.total) - 20.f;
            const float lo = hS.percentile (rel, 0.10), hi = hS.percentile (rel, 0.95);
            lra = std::max (0.f, hi - lo);
        }
    }

    double sr = 48000.0;
    int hop = 4800, cnt = 0, nBlocks = 0;
    KWeight kw[2];
    double accL = 0, accR = 0, blk[30] {};
    LoudHist hI, hS;
    float mom = kSilenceDb, sh = kSilenceDb, integ = kSilenceDb, lra = kSilenceDb, maxMom = kSilenceDb, maxSh = kSilenceDb;
    float peak = 0.f, truePk = 0.f;
    TruePeak tp;
    float th[2][16] {};
    float ip[2] {};
    double lastMomBlock = 0, lastShBlock = 0;
    long long samples = 0;
};

// ---------------------------------------------------------------- stereo field meter
class StereoMeter
{
public:
    static constexpr int kGonio = 512;
    void prepare (double rate)
    {
        sr = rate;
        for (int c = 0; c < 2; ++c) { lp[c][0] = Biquad::lowpass (rate, 120.0, 0.7071); lp[c][1] = Biquad::lowpass (rate, 120.0, 0.7071); }
        fastCoef = (float) (1.0 - std::exp (-1.0 / (0.4 * rate)));
        reset();
    }
    void reset()
    {
        ll = rr = lr = mm = ss = lowMM = lowSS = lowLL = lowRR = lowLR = 0.0;
        fll = frr = flr = 0.0; gonioPos = 0; decim = 0;
        for (auto& g : gonio) g = 0.f;
        for (auto& f : lp) for (auto& b : f) b.reset();
    }
    void process (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const double a = l[i], b = r ? r[i] : l[i];
            ll += a * a; rr += b * b; lr += a * b;
            const double m = 0.5 * (a + b), s = 0.5 * (a - b);
            mm += m * m; ss += s * s;
            fll += fastCoef * (a * a - fll); frr += fastCoef * (b * b - frr); flr += fastCoef * (a * b - flr);
            double la = lp[0][1].process (lp[0][0].process (a)), lb = lp[1][1].process (lp[1][0].process (b));
            lowLL += la * la; lowRR += lb * lb; lowLR += la * lb;
            const double lm = 0.5 * (la + lb), ls = 0.5 * (la - lb);
            lowMM += lm * lm; lowSS += ls * ls;
            if (++decim >= 64)
            {
                decim = 0;
                gonio[(size_t) (2 * (gonioPos & (kGonio - 1)))] = (float) (m * 1.4142); gonio[(size_t) (2 * (gonioPos & (kGonio - 1)) + 1)] = (float) (s * 1.4142);
                ++gonioPos;
            }
        }
    }
    static float corr (double xy, double xx, double yy) { const double d = std::sqrt (xx * yy); return d > 1e-14 ? (float) std::max (-1.0, std::min (1.0, xy / d)) : 0.f; }
    float correlationFast() const { return corr (flr, fll, frr); }
    float correlation() const { return corr (lr, ll, rr); }
    float lowCorrelation() const { return corr (lowLR, lowLL, lowRR); }
    float balanceDb() const { return (ll > 1e-14 && rr > 1e-14) ? (float) (10.0 * std::log10 (ll / rr)) : 0.f; }
    // level of the mono sum relative to the average of L and R (0 dB = fully mono compatible)
    float monoLossDb() const { const double avg = 0.5 * (ll + rr); return (avg > 1e-14 && mm > 1e-16) ? (float) (10.0 * std::log10 (mm / avg)) : (avg > 1e-14 ? -60.f : 0.f); }
    float widthPct() const { const double t = mm + ss; return t > 1e-14 ? (float) (100.0 * ss / t) : 0.f; }
    // side energy below 120 Hz relative to mid energy there (more negative = more mono bass)
    float lowSideDb() const { return (lowMM + lowSS > 1e-12) ? (float) std::max (-60.0, std::min (60.0, 10.0 * std::log10 ((lowSS + 1e-16) / (lowMM + 1e-16)))) : -60.f; }
    bool hasLow() const { return lowMM + lowSS > 1e-9; }
    bool hasSignal() const { return ll + rr > 1e-9; }
    const float* gonioPoints() const { return gonio; }
    int gonioWrite() const { return gonioPos; }
private:
    double sr = 48000.0;
    double ll = 0, rr = 0, lr = 0, mm = 0, ss = 0, lowMM = 0, lowSS = 0, lowLL = 0, lowRR = 0, lowLR = 0;
    double fll = 0, frr = 0, flr = 0; float fastCoef = 0.0001f;
    Biquad lp[2][2];
    float gonio[kGonio * 2] {};
    int gonioPos = 0, decim = 0;
};

// ---------------------------------------------------------------- spectrum analyser
class Spectrum
{
public:
    static constexpr int kFft = 4096, kBinsOut = kFft / 2 + 1, kHop = 1024;
    Spectrum()
    {
        win.resize (kFft); cosT.resize (kFft / 2); sinT.resize (kFft / 2); rev.resize (kFft);
        for (int i = 0; i < kFft; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0 * 3.14159265358979323846 * i / kFft);
        for (int i = 0; i < kFft / 2; ++i) { cosT[(size_t) i] = (float) std::cos (2.0 * 3.14159265358979323846 * i / kFft); sinT[(size_t) i] = (float) -std::sin (2.0 * 3.14159265358979323846 * i / kFft); }
        for (int i = 0; i < kFft; ++i) { int r = 0, x = i; for (int b = 0; b < 12; ++b) { r = (r << 1) | (x & 1); x >>= 1; } rev[(size_t) i] = r; }
        reset();
    }
    void reset() { std::fill (buf, buf + kFft, 0.f); fill = 0; for (auto& d : db) d = -120.f; for (auto& d : hold) d = -120.f; }
    void push (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            buf[fill] = r ? 0.5f * (l[i] + r[i]) : l[i];
            if (++fill == kFft) { fill = kFft - kHop; analyse(); std::memmove (buf, buf + kHop, sizeof (float) * (kFft - kHop)); }
        }
    }
    const float* levels() const { return db; }     // dB, kBinsOut entries
    const float* peaks() const { return hold; }
private:
    void analyse()
    {
        float re[kFft], im[kFft];
        for (int i = 0; i < kFft; ++i) { re[rev[(size_t) i]] = buf[i] * win[(size_t) i]; im[rev[(size_t) i]] = 0.f; }
        for (int len = 2; len <= kFft; len <<= 1)
        {
            const int half = len / 2, step = kFft / len;
            for (int i = 0; i < kFft; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = cosT[(size_t) (j * step)], wi = sinT[(size_t) (j * step)];
                    const float xr = re[i + j + half] * wr - im[i + j + half] * wi, xi = re[i + j + half] * wi + im[i + j + half] * wr;
                    re[i + j + half] = re[i + j] - xr; im[i + j + half] = im[i + j] - xi;
                    re[i + j] += xr; im[i + j] += xi;
                }
        }
        const float norm = 4.f / (float) kFft;     // Hann: amplitude of a full-scale sine -> ~0 dB
        for (int k = 0; k < kBinsOut; ++k)
        {
            const float m = std::sqrt (re[k] * re[k] + im[k] * im[k]) * norm;
            const float d = std::max (-120.f, 20.f * std::log10 (m + 1e-9f));
            db[k] = d > db[k] ? d : db[k] + 0.35f * (d - db[k]);
            hold[k] = d > hold[k] ? d : hold[k] - 0.15f;
        }
    }
    std::vector<float> win, cosT, sinT; std::vector<int> rev;
    float buf[kFft] {}; int fill = 0;
    float db[kBinsOut] {}, hold[kBinsOut] {};
};

// ---------------------------------------------------------------- loudness targets
struct Target { const char* name; float lufs; float tp; float maxLra; const char* note; };
inline const std::vector<Target>& targets()
{
    static const std::vector<Target> t = {
        { "Spotify",               -14.f, -1.f, 0.f,  "Normalises to about -14 LUFS" },
        { "Apple Music",           -16.f, -1.f, 0.f,  "Sound Check targets about -16 LUFS" },
        { "YouTube",               -14.f, -1.f, 0.f,  "Turns louder masters down to about -14 LUFS" },
        { "Amazon Music",          -14.f, -2.f, 0.f,  "About -14 LUFS, keep peaks at -2 dBTP" },
        { "Tidal",                 -14.f, -1.f, 0.f,  "About -14 LUFS" },
        { "Deezer",                -15.f, -1.f, 0.f,  "About -15 LUFS" },
        { "SoundCloud",            -14.f, -1.f, 0.f,  "No fixed normalisation; -14 is a safe level" },
        { "Loud master (CD/club)",  -9.f, -0.3f, 0.f, "Loud, un-normalised release" },
        { "EBU R128 broadcast",    -23.f, -1.f, 20.f, "-23 LUFS +-0.5, true peak -1 dBTP, LRA about 20 LU or less" },
        { "ATSC A/85 (US TV)",     -24.f, -2.f, 20.f, "-24 LKFS +-2, true peak -2 dBTP" },
        { "Podcast",               -16.f, -1.f, 0.f,  "-16 LUFS stereo (-19 mono) is common" },
        { "Custom",                -14.f, -1.f, 0.f,  "Uses the custom target values" },
    };
    return t;
}

// ---------------------------------------------------------------- streaming normalisation preview
// What each service does to a finished master. Approximate published behaviour; services change it from time to time.
enum class NormMode { DownOnly = 0, UpAndDown = 1, None = 2 };
struct StreamPlatform { const char* name; float lufs; float tp; NormMode mode; const char* note; };
inline const std::vector<StreamPlatform>& streamPlatforms()
{
    static const std::vector<StreamPlatform> t = {
        { "Spotify",      -14.f, -1.f, NormMode::UpAndDown, "Normal setting. Quiet tracks are turned up as far as peaks allow; Loud setting is about -11 LUFS." },
        { "Apple Music",  -16.f, -1.f, NormMode::UpAndDown, "Sound Check, about -16 LUFS. Moves loud and quiet tracks toward the target." },
        { "YouTube",      -14.f, -1.f, NormMode::DownOnly,  "Turns louder uploads down. Quiet uploads are left alone." },
        { "Amazon Music", -14.f, -2.f, NormMode::DownOnly,  "About -14 LUFS, peaks to -2 dBTP. Only turns tracks down." },
        { "Tidal",        -14.f, -1.f, NormMode::DownOnly,  "About -14 LUFS when normalisation is on. Only turns tracks down." },
        { "Deezer",       -15.f, -1.f, NormMode::UpAndDown, "About -15 LUFS." },
        { "SoundCloud",   -14.f, -1.f, NormMode::None,      "No fixed loudness normalisation. Your master plays at the level you made it." },
    };
    return t;
}

struct StreamResult
{
    float gainDb = 0.f;       // gain the service applies (negative = turned down)
    float lufsAfter = kSilenceDb, tpAfter = kSilenceDb;
    bool peakLimited = false; // wanted to turn up, but the true peak stopped it
    bool valid = false;
};

inline StreamResult streamPreview (const StreamPlatform& pf, float integrated, float truePeakDb)
{
    StreamResult r;
    if (integrated <= kSilenceDb + 1.f) return r;
    r.valid = true;
    const float want = pf.lufs - integrated;
    float g = 0.f;
    if (pf.mode == NormMode::UpAndDown) g = want;
    else if (pf.mode == NormMode::DownOnly) g = std::min (want, 0.f);
    if (g > 0.f && truePeakDb > kSilenceDb + 1.f)
    {
        const float room = std::max (0.f, pf.tp - truePeakDb);   // turn up only until the peak reaches the platform limit
        if (g > room) { g = room; r.peakLimited = true; }
    }
    r.gainDb = g;
    r.lufsAfter = integrated + g;
    r.tpAfter = truePeakDb > kSilenceDb + 1.f ? truePeakDb + g : kSilenceDb;
    return r;
}

// ---------------------------------------------------------------- mix-check panels
enum class Status { Waiting = 0, Pass = 1, Warn = 2, Fail = 3 };

struct Measurements
{
    float truePeakDb = kSilenceDb, samplePeakDb = kSilenceDb;
    float integrated = kSilenceDb, shortTermMax = kSilenceDb, lra = 0.f, plr = 0.f;
    float correlation = 0.f, monoLossDb = 0.f, lowSideDb = -60.f, lowCorrelation = 1.f, widthPct = 0.f;
    float avgGrDb = 0.f;
    double seconds = 0.0;
    bool hasLow = false;
};

struct Panel { Status status = Status::Waiting; std::string title, value, detail, tip; };

inline std::string fmt (const char* f, double a = 0, double b = 0, double c = 0)
{
    char buf[256]; std::snprintf (buf, sizeof buf, f, a, b, c); return buf;
}

inline std::array<Panel, 5> evaluateMix (const Measurements& m, float tgtLufs, float tgtTp, float maxLra, bool targetIsBroadcast)
{
    std::array<Panel, 5> p;
    const char* titles[5] = { "True peak", "Loudness", "Dynamic range", "Stereo field", "Low-end mono" };
    for (int i = 0; i < 5; ++i) p[(size_t) i].title = titles[i];
    const bool have = m.seconds >= 3.0 && m.integrated > kSilenceDb + 1.f;
    const char* wait = "Play your track through the plug-in to measure it.";

    // 1 true peak
    {
        auto& q = p[0];
        if (m.truePeakDb <= kSilenceDb + 1.f) { q.detail = wait; }
        else
        {
            q.value = fmt ("%.1f dBTP", m.truePeakDb);
            const float over = m.truePeakDb - tgtTp;
            q.detail = fmt ("Limit %.1f dBTP", tgtTp);
            if (m.samplePeakDb >= -0.01f) { q.status = Status::Fail; q.detail += "; samples hit 0 dBFS (clipping)"; q.tip = "The signal reaches digital full scale. Lower the Ceiling or turn the Gain down until the true peak is under " + fmt ("%.1f", tgtTp) + " dBTP."; }
            else if (over <= 0.05f) { q.status = Status::Pass; q.tip = "Peaks are at the limit (" + fmt ("%.1f", tgtTp) + " dBTP). Nothing to fix."; }
            else if (over > 0.3f) { q.status = Status::Fail; q.tip = "Peaks are " + fmt ("%.1f", over) + " dB over the limit and can distort after lossy encoding. Set the Ceiling to " + fmt ("%.1f", tgtTp) + " dBTP and keep True Peak on."; }
            else if (over > 0.f) { q.status = Status::Warn; q.tip = "Just over the limit. Lower the Ceiling by " + fmt ("%.1f", over + 0.1) + " dB."; }
            else { q.status = Status::Pass; q.tip = "Peaks are inside the limit with " + fmt ("%.1f", -over) + " dB to spare."; }
        }
    }
    // 2 loudness
    {
        auto& q = p[1];
        if (! have) q.detail = wait;
        else
        {
            const float diff = m.integrated - tgtLufs;
            q.value = fmt ("%.1f LUFS", m.integrated);
            q.detail = fmt ("Target %.1f LUFS (", tgtLufs) + (diff >= 0 ? "+" : "") + fmt ("%.1f", diff) + " LU)";
            const float ad = std::fabs (diff), tol = targetIsBroadcast ? 1.0f : 1.5f;
            if (ad <= tol) { q.status = Status::Pass; q.tip = "On target. The platform will leave your level essentially unchanged."; }
            else
            {
                q.status = ad <= 3.f ? Status::Warn : Status::Fail;
                if (diff > 0) q.tip = "Louder than the target: the platform will turn you down " + fmt ("%.1f", diff) + " dB. Lower the Gain by about " + fmt ("%.1f", diff) + " dB, or press Apply target to do it for you.";
                else q.tip = "Quieter than the target by " + fmt ("%.1f", -diff) + " dB. Raise the Gain by about " + fmt ("%.1f", -diff) + " dB, or press Apply target. Watch the dynamic range panel as you push.";
            }
        }
    }
    // 3 dynamic range
    {
        auto& q = p[2];
        if (! have) q.detail = wait;
        else
        {
            q.value = fmt ("PLR %.1f LU", m.plr);
            q.detail = fmt ("Loudness range %.1f LU", m.lra);
            if (targetIsBroadcast && maxLra > 0.f && m.lra > maxLra) { q.status = Status::Fail; q.tip = "Loudness range is above " + fmt ("%.0f", maxLra) + " LU. Use some compression, or ride the faders, to even out loud and quiet sections."; }
            else if (m.plr < 6.f) { q.status = Status::Fail; q.tip = "Peak-to-loudness is very low, so the master is over-limited. Reduce the Gain by " + fmt ("%.1f", 8.0 - m.plr) + " dB or ease off compression earlier in the chain."; }
            else if (m.plr < 8.f) { q.status = Status::Warn; q.tip = "Quite dense. The limiter is working hard (" + fmt ("%.1f", -m.avgGrDb) + " dB average reduction). A little less Gain keeps more punch."; }
            else if (m.plr > 20.f) { q.status = Status::Warn; q.tip = "Very dynamic for a master. That suits quiet music, but check that quiet passages stay audible when played back softly."; }
            else { q.status = Status::Pass; q.tip = "Healthy dynamics. Loud sections still have room to hit hard."; }
        }
    }
    // 4 stereo field
    {
        auto& q = p[3];
        if (m.seconds < 3.0 || m.integrated <= kSilenceDb + 1.f) q.detail = wait;
        else
        {
            q.value = fmt ("Corr %+.2f", m.correlation);
            q.detail = fmt ("Mono sum %+.1f dB, width %.0f%%", m.monoLossDb, m.widthPct);
            if (m.correlation < -0.2f || m.monoLossDb < -6.f) { q.status = Status::Fail; q.tip = "Strong phase cancellation: the mix will lose level and body in mono. Check for inverted polarity on a track, wide stereo effects or chorus on bass, and narrow them."; }
            else if (m.correlation < 0.f || m.monoLossDb < -3.f) { q.status = Status::Warn; q.tip = "Some content cancels in mono. Narrow wide pads or stereo delays, or pan layered sounds less extremely."; }
            else { q.status = Status::Pass; q.tip = "Good mono compatibility. The stereo image holds up on phones and club systems."; }
        }
    }
    // 5 low-end mono
    {
        auto& q = p[4];
        if (m.seconds < 3.0 || ! m.hasLow) q.detail = m.seconds < 3.0 ? wait : "Not enough low-frequency content to judge.";
        else
        {
            q.value = fmt ("Side %.0f dB", m.lowSideDb);
            q.detail = fmt ("Below 120 Hz, correlation %+.2f", m.lowCorrelation);
            if (m.lowSideDb > -6.f || m.lowCorrelation < 0.5f) { q.status = Status::Fail; q.tip = "The bass is wide or out of phase. Make everything below about 120 Hz mono (a Utility with Bass Mono, or a mid-side EQ high-passing the sides)."; }
            else if (m.lowSideDb > -12.f || m.lowCorrelation < 0.8f) { q.status = Status::Warn; q.tip = "Some stereo energy in the low end. Mono the sub, kick and bass layers, or high-pass the side channel near 120 Hz."; }
            else { q.status = Status::Pass; q.tip = "Bass is centred and mono-safe."; }
        }
    }
    return p;
}
} // namespace lm
