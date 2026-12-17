// FX X-Ray analysis engine: JUCE-free so it can be unit tested on its own.
// One Side analyses one signal (spectrum, stereo, transients, level); the plug-in runs two of them
// (Before and After) and compares them.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace xr
{
constexpr int kBands = 96;      // log-spaced, 20 Hz to 20 kHz
constexpr int kFft = 8192;      // 5.9 Hz bins at 48 kHz, so the low bands are resolved
constexpr int kHop = 1024;
constexpr int kGonio = 96;      // goniometer points per side
constexpr float kFloor = -120.f;
constexpr float kRefRmsDb = -18.f;   // gain-staging reference level (0 VU on most plug-in models)

inline float toDb (float x) { return 20.f * std::log10 (std::max (x, 1e-6f)); }
inline float powToDb (float p) { return 10.f * std::log10 (std::max (p, 1e-12f)); }
inline float bandFreq (int b) { return 20.f * std::pow (1000.f, ((float) b + 0.5f) / (float) kBands); }

struct Fft
{
    int n = 0;
    std::vector<float> c, s;
    std::vector<int> rev;
    void init (int N)
    {
        n = N; c.resize ((size_t) N / 2); s.resize ((size_t) N / 2); rev.assign ((size_t) N, 0);
        for (int i = 0; i < N / 2; ++i) { c[(size_t) i] = (float) std::cos (6.283185307179586 * i / N); s[(size_t) i] = (float) -std::sin (6.283185307179586 * i / N); }
        int bits = 0; while ((1 << bits) < N) ++bits;
        for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
    }
    void run (float* re, float* im) const
    {
        for (int i = 0; i < n; ++i) { int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const float wr = c[(size_t) (k * step)], wi = s[(size_t) (k * step)];
                    const int a = i + k, b = a + half;
                    const float tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                }
        }
    }
};

// 8192-point Hann FFT folded into 96 log bands. 0 dB = a full-scale sine.
class Spectrum
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate; fft.init (kFft);
        win.resize (kFft); double sum = 0;
        for (int i = 0; i < kFft; ++i) { win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (6.283185307179586 * i / kFft)); sum += win[(size_t) i]; }
        norm = (float) (2.0 / sum);
        ring.assign (kFft, 0.f); re.assign (kFft, 0.f); im.assign (kFft, 0.f); mag.assign (kFft / 2 + 1, 0.f);
        const float binHz = (float) sr / kFft, top = std::min (20000.f, 0.49f * (float) sr);
        for (int b = 0; b < kBands; ++b)
        {
            const float lo = 20.f * std::pow (1000.f, (float) b / kBands), hi = std::min (top, 20.f * std::pow (1000.f, (float) (b + 1) / kBands));
            const float lb = lo / binHz, hb = hi / binHz;
            lo_[b] = (int) std::ceil (lb); hi_[b] = (int) std::floor (hb);
            centre[b] = bandFreq (b) / binHz;
            beyond[b] = lo >= top;
        }
        reset();
    }
    void reset() { std::fill (ring.begin(), ring.end(), 0.f); wr = 0; since = 0; for (auto& v : db) v = kFloor; }
    void push (float x)
    {
        ring[(size_t) wr] = x; wr = (wr + 1) % kFft;
        if (++since >= kHop) { since = 0; frame(); }
    }
    float db[kBands] {};
private:
    void frame()
    {
        for (int i = 0; i < kFft; ++i) { re[(size_t) i] = ring[(size_t) ((wr + i) % kFft)] * win[(size_t) i]; im[(size_t) i] = 0.f; }
        fft.run (re.data(), im.data());
        for (int k = 0; k <= kFft / 2; ++k) mag[(size_t) k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]) * norm;
        for (int b = 0; b < kBands; ++b)
        {
            float m = 0.f;
            if (beyond[b]) m = 0.f;
            else if (hi_[b] >= lo_[b]) { for (int k = lo_[b]; k <= hi_[b]; ++k) m = std::max (m, mag[(size_t) k]); }
            else
            {
                const int k0 = std::min ((int) centre[b], kFft / 2 - 1); const float t = centre[b] - (float) k0;
                m = mag[(size_t) k0] * (1.f - t) + mag[(size_t) k0 + 1] * t;
            }
            const float raw = toDb (m);
            if (raw > db[b]) db[b] += (raw - db[b]) * 0.7f; else db[b] = std::max (raw, db[b] - 1.5f);
        }
    }
    double sr = 48000.0;
    Fft fft;
    std::vector<float> win, ring, re, im, mag;
    float norm = 1.f, centre[kBands] {};
    int lo_[kBands] {}, hi_[kBands] {}, wr = 0, since = 0;
    bool beyond[kBands] {};
};

// Phase correlation, width and a goniometer ring (x = side, y = mid).
class StereoMeter
{
public:
    void prepare (double sr)
    {
        k = std::exp (-1.0 / (0.3 * sr)); stride = std::max (1, (int) (sr / 4800.0));
        reset();
    }
    void reset() { sLL = sRR = sLR = sMM = sSS = 0.0; pos = 0; cnt = 0; gonio.fill (0.f); }
    void push (float l, float r)
    {
        const float m = 0.5f * (l + r), s = 0.5f * (l - r);
        const double a = 1.0 - k;
        sLL = k * sLL + a * l * l; sRR = k * sRR + a * r * r; sLR = k * sLR + a * l * r; sMM = k * sMM + a * m * m; sSS = k * sSS + a * s * s;
        if (++cnt >= stride) { cnt = 0; gonio[(size_t) pos * 2] = s; gonio[(size_t) pos * 2 + 1] = m; pos = (pos + 1) % kGonio; }
    }
    float correlation() const { const double d = std::sqrt (sLL * sRR); return d < 1e-12 ? 1.f : (float) std::max (-1.0, std::min (1.0, sLR / d)); }
    float width() const { const double t = sMM + sSS; return t < 1e-12 ? 0.f : (float) (100.0 * sSS / t); }   // side energy, percent
    float balance() const { return sLL < 1e-12 && sRR < 1e-12 ? 0.f : powToDb ((float) sLL) - powToDb ((float) sRR); }   // dB, + = left heavy
    std::array<float, kGonio * 2> gonio {};
    int pos = 0;
private:
    double k = 0.99, sLL = 0, sRR = 0, sLR = 0, sMM = 0, sSS = 0;
    int stride = 10, cnt = 0;
};

// How much of the signal is attack: fast envelope minus slow envelope, averaged (dB).
class TransientMeter
{
public:
    void prepare (double sr)
    {
        aF = (float) std::exp (-1.0 / (0.0005 * sr)); rF = (float) std::exp (-1.0 / (0.080 * sr));
        aS = (float) std::exp (-1.0 / (0.020 * sr));  rS = (float) std::exp (-1.0 / (0.080 * sr));
        sm = (float) std::exp (-1.0 / (0.4 * sr)); reset();
    }
    void reset() { fast = slow = punch = 0.f; }
    void push (float x)
    {
        const float a = std::fabs (x);
        fast = a + (a > fast ? aF : rF) * (fast - a);
        slow = a + (a > slow ? aS : rS) * (slow - a);
        const float d = fast > 1e-5f ? std::max (0.f, toDb (fast) - toDb (slow)) : 0.f;
        punch = sm * punch + (1.f - sm) * d;
    }
    float punchDb() const { return punch; }
private:
    float aF = 0, rF = 0, aS = 0, rS = 0, sm = 0, fast = 0, slow = 0, punch = 0;
};

// Peak (with a 12 dB/s fall) and 300 ms RMS, both in dBFS.
class LevelMeter
{
public:
    void prepare (double sr) { k = std::exp (-1.0 / (0.3 * sr)); fall = (float) std::pow (10.0, -12.0 / 20.0 / sr); reset(); }
    void reset() { ms = 0.0; pk = 0.f; }
    void push (float l, float r)
    {
        pk = std::max (std::max (std::fabs (l), std::fabs (r)), pk * fall);
        ms = k * ms + (1.0 - k) * 0.5 * ((double) l * l + (double) r * r);
    }
    float peakDb() const { return std::max (kFloor, toDb (pk)); }
    float rmsDb() const { return std::max (kFloor, powToDb ((float) ms)); }
private:
    double k = 0.99, ms = 0.0; float fall = 0.9999f, pk = 0.f;
};

struct Stats
{
    float band[kBands];
    float gonio[kGonio * 2];
    float corr = 1.f, width = 0.f, balance = 0.f, punch = 0.f, crest = 0.f, peak = kFloor, rms = kFloor;
    int gonioPos = 0;
    bool valid = false;
    Stats() { std::fill (band, band + kBands, kFloor); std::fill (gonio, gonio + kGonio * 2, 0.f); }
};

class Side
{
public:
    void prepare (double sr) { spec.prepare (sr); st.prepare (sr); tr.prepare (sr); lv.prepare (sr); }
    void reset() { spec.reset(); st.reset(); tr.reset(); lv.reset(); }
    void push (float l, float r)
    {
        spec.push (0.5f * (l + r)); st.push (l, r); tr.push (0.5f * (l + r)); lv.push (l, r);
    }
    Stats stats() const
    {
        Stats s;
        std::copy (spec.db, spec.db + kBands, s.band);
        std::copy (st.gonio.begin(), st.gonio.end(), s.gonio); s.gonioPos = st.pos;
        s.corr = st.correlation(); s.width = st.width(); s.balance = st.balance();
        s.punch = tr.punchDb(); s.peak = lv.peakDb(); s.rms = lv.rmsDb(); s.crest = std::max (0.f, s.peak - s.rms);
        s.valid = s.rms > -100.f;
        return s;
    }
private:
    Spectrum spec; StereoMeter st; TransientMeter tr; LevelMeter lv;
};

// ---- gain staging ----
enum class GainState { Silent, Quiet, Healthy, Hot, Clipping };
inline GainState gainState (float rmsDb, float peakDb)
{
    if (rmsDb < -80.f) return GainState::Silent;
    if (peakDb > -0.3f) return GainState::Clipping;
    if (rmsDb > -10.f) return GainState::Hot;
    if (rmsDb < -30.f) return GainState::Quiet;
    return GainState::Healthy;
}
inline const char* gainStateName (GainState g)
{
    switch (g) { case GainState::Silent: return "No signal"; case GainState::Quiet: return "Quiet"; case GainState::Healthy: return "Healthy";
                 case GainState::Hot: return "Hot"; case GainState::Clipping: break; }
    return "Clipping risk";
}
inline float gainToReference (float rmsDb) { return kRefRmsDb - rmsDb; }   // trim (dB) that lands the RMS on the -18 dBFS reference

// ---- time calculator ----
struct NoteRow { const char* name; double beats; };
inline const NoteRow* noteRows (int& count)
{
    static const NoteRow rows[] = { { "1/1", 4.0 }, { "1/2", 2.0 }, { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 }, { "1/64", 0.0625 } };
    count = 7; return rows;
}
// kind: 0 straight, 1 dotted, 2 triplet
inline double noteMs (double bpm, double beats, int kind)
{
    const double f = kind == 1 ? 1.5 : kind == 2 ? 2.0 / 3.0 : 1.0;
    return 60000.0 / std::max (1.0, bpm) * beats * f;
}
inline double msToHz (double ms) { return ms > 0.0 ? 1000.0 / ms : 0.0; }
inline double barMs (double bpm) { return noteMs (bpm, 4.0, 0); }
inline std::string fmtMs (double ms)
{
    char b[32];
    if (ms >= 1000.0) std::snprintf (b, sizeof b, "%.2f s", ms / 1000.0);
    else if (ms >= 100.0) std::snprintf (b, sizeof b, "%.0f ms", ms);
    else std::snprintf (b, sizeof b, "%.1f ms", ms);
    return b;
}

// ---- before/after comparison: plain-language findings ----
inline float groupMean (const Stats& s, float f0, float f1)
{
    float sum = 0.f; int n = 0;
    for (int b = 0; b < kBands; ++b) { const float f = bandFreq (b); if (f >= f0 && f < f1) { sum += std::max (s.band[b], -90.f); ++n; } }
    return n ? sum / (float) n : kFloor;
}
inline std::vector<std::string> verdicts (const Stats& before, const Stats& after)
{
    std::vector<std::string> out;
    char b[200];
    if (! after.valid) { out.push_back ("No signal on the After input yet. Play something."); return out; }
    if (! before.valid) { out.push_back ("Route the pre-FX signal into the sidechain, or press Capture to freeze a Before."); return out; }
    const float dLevel = after.rms - before.rms;
    if (std::fabs (dLevel) >= 1.f)
    {
        std::snprintf (b, sizeof b, "After is %.1f dB %s. Switch on Level Match before judging: louder always sounds better.", std::fabs (dLevel), dLevel > 0 ? "louder" : "quieter");
        out.push_back (b);
    }
    struct G { const char* name; float f0, f1; } groups[] = { { "lows (under 150 Hz)", 20.f, 150.f }, { "mids (150 Hz to 2 kHz)", 150.f, 2000.f }, { "highs (above 2 kHz)", 2000.f, 20001.f } };
    for (auto& g : groups)
    {
        const float d = groupMean (after, g.f0, g.f1) - groupMean (before, g.f0, g.f1) - dLevel;   // relative to the overall level change
        if (std::fabs (d) >= 2.f)
        {
            std::snprintf (b, sizeof b, "The %s are %.1f dB %s relative to the rest of the sound.", g.name, std::fabs (d), d > 0 ? "stronger" : "weaker");
            out.push_back (b);
        }
    }
    if (after.corr < 0.f && before.corr >= 0.f)
        out.push_back ("Phase warning: the left and right channels now cancel (negative correlation). Check the sound in mono.");
    else if (std::fabs (after.width - before.width) >= 8.f)
    {
        std::snprintf (b, sizeof b, "Stereo image got %s: side energy %.0f%% to %.0f%%.", after.width > before.width ? "wider" : "narrower", before.width, after.width);
        out.push_back (b);
    }
    const float dPunch = after.punch - before.punch;
    if (std::fabs (dPunch) >= 0.8f && std::max (after.punch, before.punch) > 0.5f)
    {
        std::snprintf (b, sizeof b, "Transients %s by %.1f dB of punch.", dPunch > 0 ? "sharpened" : "softened", std::fabs (dPunch));
        out.push_back (b);
    }
    const float dCrest = after.crest - before.crest;
    if (std::fabs (dCrest) >= 1.5f)
    {
        std::snprintf (b, sizeof b, "Crest factor %s %.1f dB (%s dynamics).", dCrest > 0 ? "up" : "down", std::fabs (dCrest), dCrest > 0 ? "more" : "less");
        out.push_back (b);
    }
    if (after.peak > -0.3f) out.push_back ("The After peak is at full scale: lower the output of this effect to keep headroom for the next one.");
    if (out.empty()) out.push_back ("Before and After are very close. Nothing major changed.");
    if (out.size() > 5) out.resize (5);
    return out;
}
} // namespace xr
