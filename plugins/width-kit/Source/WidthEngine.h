#pragma once
// Width Kit DSP core. No JUCE dependency so it can be unit-tested stand-alone.
// Signal flow: widener (micro-pitch or Haas) -> mid/side gains -> 3-band imager -> mono-below -> mono check.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace widthkit
{
constexpr float kPi = 3.14159265358979f;

enum Widener { WidenerOff = 0, MicroPitch, Haas, NumWideners };

struct Params
{
    int widener = WidenerOff;
    float amount = 0.5f;       // 0..1 wet amount of the widener
    float detuneCents = 8.f;   // micro-pitch: L goes up, R goes down by this many cents (0..30)
    float haasMs = 12.f;       // Haas delay time (1..30 ms)
    int haasSide = 1;          // 0 = delay the left channel, 1 = delay the right channel
    float midDb = 0.f, sideDb = 0.f;
    float widthLo = 1.f, widthMid = 1.f, widthHi = 1.f; // 0 = mono, 1 = unchanged, 2 = double
    float xoverLo = 200.f, xoverHi = 3000.f;
    float monoBelow = 0.f;     // Hz; <= 20 means off
    bool mono = false;         // sum to mono (compatibility check)
    float outDb = 0.f;
};

inline float dbToGain (float db) { return std::pow (10.f, db / 20.f); }

// 2nd-order Butterworth biquad (transposed direct form II)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void set (int type, float f, double sr) // 0 lowpass, 1 highpass, 2 allpass
    {
        f = std::min (f, (float) (sr * 0.45)); f = std::max (f, 5.f);
        const float w = 2.f * kPi * f / (float) sr, c = std::cos (w), s = std::sin (w), al = s / 1.41421356f, a0 = 1.f + al;
        a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
        if (type == 0) { b0 = (1.f - c) * 0.5f / a0; b1 = (1.f - c) / a0; b2 = b0; }
        else if (type == 1) { b0 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; b2 = b0; }
        else { b0 = (1.f - al) / a0; b1 = -2.f * c / a0; b2 = 1.f; }
    }
};

// Linkwitz-Riley 4th order split (two cascaded Butterworth stages per branch)
struct LR4
{
    Biquad lp1, lp2, hp1, hp2, ap;
    void setFreq (float f, double sr) { lp1.set (0, f, sr); lp2.set (0, f, sr); hp1.set (1, f, sr); hp2.set (1, f, sr); ap.set (2, f, sr); }
    void reset() { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); ap.reset(); }
    void split (float x, float& lo, float& hi) { lo = lp2.process (lp1.process (x)); hi = hp2.process (hp1.process (x)); }
    float allpass (float x) { return ap.process (x); } // matches the phase of lo + hi (a Butterworth allpass at the same frequency)
};

// Two-head crossfading delay-line pitch shifter, for tiny detunes.
class MicroShifter
{
public:
    void prepare (double sr)
    {
        sampleRate = sr; window = std::max (64.f, (float) (0.030 * sr));
        buf.assign ((size_t) (window * 2.f) + 16, 0.f); wr = 0; phase = 0.f;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); phase = 0.f; wr = 0; }
    float process (float x, float cents)
    {
        const size_t n = buf.size();
        buf[wr] = x;
        const float ratio = std::pow (2.f, cents / 1200.f);
        phase += (1.f - ratio) / window;      // delay drifts at (1 - ratio) samples per sample
        phase -= std::floor (phase);
        const float p2 = phase + 0.5f - std::floor (phase + 0.5f);
        const float d1 = phase * window + 2.f, d2 = p2 * window + 2.f;
        const float g1 = std::sin (kPi * phase), g2 = std::sin (kPi * p2);
        const float y = read (d1) * g1 + read (d2) * g2; // equal-power crossfade (the heads are uncorrelated on music)
        wr = (wr + 1) % n;
        return y;
    }
private:
    float read (float d) const
    {
        const int i = (int) d; const float f = d - (float) i;
        // 4-point Hermite
        const float xm1 = bufAt (i - 1), x0 = bufAt (i), x1 = bufAt (i + 1), x2 = bufAt (i + 2);
        const float c0 = x0, c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }
    float bufAt (int d) const { const size_t n = buf.size(); return buf[(wr + n - (size_t) std::max (d, 0) % n) % n]; }
    std::vector<float> buf; size_t wr = 0; float phase = 0.f, window = 1323.f; double sampleRate = 44100;
};

class Engine
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        shL.prepare (sr); shR.prepare (sr);
        haasBuf.assign ((size_t) (0.040 * sr) + 8, 0.f); haasWr = 0; haasDelaySm = 0.f;
        for (auto& f : lo1) f.reset();
        for (auto& f : hi1) f.reset();
        for (auto& f : mb) f.reset();
        corrLR = corrLL = corrRR = 0.f; monoAmt = 0.f;
        lastLo = lastHi = lastMono = -1.f;
    }

    // Processes in place. Returns nothing; metering values are read through getCorrelation().
    void process (float* l, float* r, int n, const Params& p)
    {
        if (p.xoverLo != lastLo || p.xoverHi != lastHi)
        {
            const float hiF = std::max (p.xoverHi, p.xoverLo * 1.5f);
            for (int c = 0; c < 2; ++c) { lo1[c].setFreq (p.xoverLo, sampleRate); hi1[c].setFreq (hiF, sampleRate); }
            lastLo = p.xoverLo; lastHi = p.xoverHi;
        }
        const bool monoBelowOn = p.monoBelow > 20.f;
        if (p.monoBelow != lastMono) { for (int c = 0; c < 2; ++c) mb[c].setFreq (std::max (p.monoBelow, 20.f), sampleRate); lastMono = p.monoBelow; }

        const float amt = p.amount;
        const float midG = dbToGain (p.midDb), sideG = dbToGain (p.sideDb), outG = dbToGain (p.outDb);
        const float haasTarget = std::min (std::max (p.haasMs, 0.f) * 0.001f * (float) sampleRate, (float) haasBuf.size() - 4.f);
        const float smCoef = 1.f - std::exp (-1.f / (0.02f * (float) sampleRate));
        const float gCoef = 1.f - std::exp (-1.f / (0.02f * (float) sampleRate));
        const float corrCoef = 1.f - std::exp (-1.f / (0.3f * (float) sampleRate));

        for (int i = 0; i < n; ++i)
        {
            float L = l[i], R = r[i];

            // 1. widener
            if (p.widener == MicroPitch)
            {
                const float wl = shL.process (L, p.detuneCents), wr = shR.process (R, -p.detuneCents);
                L += (wl - L) * amt; R += (wr - R) * amt;
            }
            else
            {   // Haas: always keep the delay line running so switching is click-free
                const size_t hn = haasBuf.size();
                haasBuf[haasWr] = p.haasSide == 0 ? L : R;
                haasDelaySm += (haasTarget - haasDelaySm) * smCoef;
                const float d = std::max (haasDelaySm, 1.f);
                const int di = (int) d; const float f = d - (float) di;
                const float a = haasBuf[(haasWr + hn - (size_t) di) % hn], b = haasBuf[(haasWr + hn - (size_t) (di + 1)) % hn];
                const float del = a + (b - a) * f;
                haasWr = (haasWr + 1) % hn;
                if (p.widener == Haas)
                {
                    if (p.haasSide == 0) L += (del - L) * amt; else R += (del - R) * amt;
                }
            }

            // 2. mid / side gains
            float m = (L + R) * 0.5f * midG, s = (L - R) * 0.5f * sideG;
            L = m + s; R = m - s;

            // 3. three-band imager
            {
                float inL[2] = { L, R }, out[2];
                const float w[3] = { p.widthLo, p.widthMid, p.widthHi };
                for (int c = 0; c < 2; ++c)
                {
                    float lowB, rest, midB, highB;
                    lo1[c].split (inL[c], lowB, rest);
                    hi1[c].split (rest, midB, highB);
                    lowB = hi1[c].allpass (lowB);   // keep the three bands phase-aligned when summed
                    bandL[c][0] = lowB; bandL[c][1] = midB; bandL[c][2] = highB;
                }
                out[0] = out[1] = 0.f;
                for (int b = 0; b < 3; ++b)
                {
                    const float bm = (bandL[0][b] + bandL[1][b]) * 0.5f, bs = (bandL[0][b] - bandL[1][b]) * 0.5f * w[b];
                    out[0] += bm + bs; out[1] += bm - bs;
                }
                L = out[0]; R = out[1];
            }

            // 4. mono below
            if (monoBelowOn)
            {
                float lowL, highL, lowR, highR;
                mb[0].split (L, lowL, highL); mb[1].split (R, lowR, highR);
                const float lm = (lowL + lowR) * 0.5f;
                L = lm + highL; R = lm + highR;
            }

            // 5. mono check
            const float target = p.mono ? 1.f : 0.f;
            monoAmt += (target - monoAmt) * gCoef;
            if (monoAmt > 0.0001f) { const float mm = (L + R) * 0.5f; L += (mm - L) * monoAmt; R += (mm - R) * monoAmt; }

            L *= outG; R *= outG;
            l[i] = L; r[i] = R;

            corrLR += (L * R - corrLR) * corrCoef; corrLL += (L * L - corrLL) * corrCoef; corrRR += (R * R - corrRR) * corrCoef;
        }
    }

    // Phase correlation, -1 (out of phase) .. +1 (mono)
    float getCorrelation() const { const float d = std::sqrt (corrLL * corrRR); return d > 1e-9f ? std::min (1.f, std::max (-1.f, corrLR / d)) : 1.f; }

private:
    double sampleRate = 44100;
    MicroShifter shL, shR;
    std::vector<float> haasBuf; size_t haasWr = 0; float haasDelaySm = 0.f;
    LR4 lo1[2], hi1[2], mb[2];
    float bandL[2][3] {};
    float corrLR = 0, corrLL = 0, corrRR = 0, monoAmt = 0.f;
    float lastLo = -1, lastHi = -1, lastMono = -1;
};
} // namespace widthkit
