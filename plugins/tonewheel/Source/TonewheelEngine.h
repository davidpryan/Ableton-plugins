#pragma once
// JUCE-free DSP for Tonewheel: drawbar tonewheel organ, key click, percussion,
// vibrato/chorus scanner, preamp drive and a rotary (Leslie-style) speaker.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tw
{
constexpr int NumDrawbars = 9;
constexpr double kPi = 3.14159265358979323846;

// Drawbar footages: 16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'
inline const char* drawbarName (int i)
{
    static const char* n[NumDrawbars] = { "16'", "5 1/3'", "8'", "4'", "2 2/3'", "2'", "1 3/5'", "1 1/3'", "1'" };
    return n[i];
}
constexpr double kRatio[NumDrawbars] = { 0.5, 1.5, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0 };

enum Perc { PercOff = 0, Perc2nd, Perc3rd };
enum Vib { VibOff = 0, V1, V2, V3, C1, C2, C3, NumVib };
enum Speed { Stop = 0, Slow, Fast };

struct Params
{
    int draw[NumDrawbars] = { 8, 8, 8, 0, 0, 0, 0, 0, 0 };
    int perc = PercOff;
    bool percSlow = false, percSoft = false;
    int vib = VibOff;
    float click = 0.3f;     // 0..1
    float drive = 0.2f;     // 0..1
    bool rotary = true;
    int speed = Slow;
    float hornDb = 0.f, drumDb = 0.f;   // -12..+6
    float width = 0.7f;     // 0..1 mic spread
    float rotMix = 1.f;     // 0..1
    float outDb = 0.f;
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (bool high, double fc, double fs, double q = 0.70710678)
    {
        const double w = 2.0 * kPi * fc / fs, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        const double a0 = 1.0 + al;
        a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0;
        if (high) { b0 = (1.0 + c) * 0.5 / a0; b1 = -(1.0 + c) / a0; b2 = b0; }
        else      { b0 = (1.0 - c) * 0.5 / a0; b1 = (1.0 - c) / a0;  b2 = b0; }
    }
    void reset() { z1 = z2 = 0; }
    float process (float xf)
    {
        const double x = xf, y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y;
        return (float) y;
    }
};

// Fractional delay line (linear interpolation).
struct Delay
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int size) { int n = 1; while (n < size) n <<= 1; buf.assign ((size_t) n, 0.f); mask = n - 1; w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    float read (float d) const   // d in samples (>= 1)
    {
        const float p = (float) w - 1.f - d;
        const int i = (int) std::floor (p); const float f = p - (float) i;
        return buf[(size_t) (i & mask)] * (1.f - f) + buf[(size_t) ((i + 1) & mask)] * f;
    }
};

struct Rotor
{
    double speed = 0, phase = 0;   // Hz, cycles
    void update (double target, double tau, double fs)
    {
        speed += (target - speed) * (1.0 - std::exp (-1.0 / (tau * fs)));
        phase += speed / fs; phase -= std::floor (phase);
    }
};

class Organ
{
public:
    std::atomic<float> outPeak { 0.f }, hornHz { 0.f }, drumHz { 0.f }, hornPhase { 0.f }, drumPhase { 0.f };

    void prepare (double rate)
    {
        fs = rate;
        const int maxD = (int) (0.01 * fs) + 8;
        for (auto& d : hornDl) d.prepare (maxD);
        for (auto& d : drumDl) d.prepare (maxD);
        vibDl.prepare ((int) (0.01 * fs) + 8);
        lo[0][0].set (false, 800.0, fs); lo[0][1].set (false, 800.0, fs);
        hi[0][0].set (true, 800.0, fs);  hi[0][1].set (true, 800.0, fs);
        for (int n = 0; n < 128; ++n)
        {
            const double f0 = 440.0 * std::pow (2.0, (n - 69) / 12.0);
            for (int d = 0; d < NumDrawbars; ++d)
            {
                double f = f0 * kRatio[d];
                while (f < 32.7) f *= 2.0;      // bass foldback
                while (f > 7040.0) f *= 0.5;    // treble foldback
                inc[n][d] = f / fs;
            }
        }
        for (int i = 0; i <= kTab; ++i) tab[i] = (float) std::sin (2.0 * kPi * i / kTab);
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v = Voice();
        for (auto& d : hornDl) d.reset();
        for (auto& d : drumDl) d.reset();
        vibDl.reset();
        for (auto& r : lo) for (auto& b : r) b.reset();
        for (auto& r : hi) for (auto& b : r) b.reset();
        percEnv = 0; vibPh = 0; rotMixS = 0; modFast = false;
        horn = Rotor(); drum = Rotor();
        peakHold = 0;
    }

    void setParams (const Params& np)
    {
        p = np;
        for (int d = 0; d < NumDrawbars; ++d)
        {
            const int l = std::clamp (p.draw[d], 0, 8);
            gain[d] = l == 0 ? 0.f : (float) std::pow (10.0, (l - 8) * 3.0 / 20.0);
        }
    }

    void noteOn (int n)
    {
        if (n < 0 || n > 127) return;
        bool anyHeld = false;
        for (auto& v : voices) anyHeld = anyHeld || v.held;
        if (! anyHeld) percEnv = 1.f;          // single-trigger percussion
        auto& v = voices[n];
        if (! v.active) for (auto& ph : v.ph) ph = 0.0;
        v.active = v.held = true; v.click = 1.f;
    }
    void noteOff (int n) { if (n >= 0 && n < 128) voices[n].held = false; }
    void allNotesOff() { for (auto& v : voices) v.held = false; }
    void modWheel (float v) { modFast = v >= 0.5f; }

    void process (float* L, float* R, int n)
    {
        const bool percOn = p.perc != PercOff;
        const double percTau = p.percSlow ? 0.35 : 0.12;
        const float percK = (float) std::exp (-1.0 / (percTau * fs));
        const float percLvl = p.percSoft ? 1.1f : 2.f;
        const int percIdx = p.perc == Perc2nd ? 3 : 4;
        const float attStep = (float) (1.0 / (0.002 * fs)), relStep = (float) (1.0 / (0.006 * fs));
        const float clickK = (float) std::exp (-1.0 / (0.003 * fs));
        const float master = 0.11f;
        const float outG = (float) std::pow (10.0, p.outDb / 20.0);
        const float g = 1.f + p.drive * 8.f, comp = 1.f / (1.f + p.drive * 1.2f);
        const float vibDepthMs[NumVib] = { 0.f, 0.07f, 0.14f, 0.25f, 0.07f, 0.14f, 0.25f };
        const bool chorus = p.vib >= C1;
        const float vibRate = 6.8f;
        const double vibInc = vibRate / fs;

        int rotTarget = p.speed;
        if (p.speed == Slow && modFast) rotTarget = Fast;
        const double hornT = rotTarget == Stop ? 0.0 : rotTarget == Slow ? 0.8 : 6.7;
        const double drumT = rotTarget == Stop ? 0.0 : rotTarget == Slow ? 0.67 : 6.0;
        const float mixT = p.rotary ? p.rotMix : 0.f;
        const float hornG = (float) std::pow (10.0, p.hornDb / 20.0), drumG = (float) std::pow (10.0, p.drumDb / 20.0);
        const float ang = p.width * (float) (kPi * 0.5);
        const float hornBase = (float) (0.0012 * fs), hornDepth = (float) (0.0009 * fs);
        const float drumBase = (float) (0.0012 * fs), drumDepth = (float) (0.0005 * fs);
        const float hornAmt = 0.65f, drumAmt = 0.4f;

        float peak = 0.f;
        for (int i = 0; i < n; ++i)
        {
            // ---- tonewheel generator ----
            float sum = 0.f, percSum = 0.f;
            for (int k = 0; k < 128; ++k)
            {
                auto& v = voices[k];
                if (! v.active) continue;
                if (v.held) v.env = std::min (1.f, v.env + attStep);
                else { v.env -= relStep; if (v.env <= 0.f) { v.env = 0.f; v.active = false; v.click = 0.f; continue; } }
                float s = 0.f;
                for (int d = 0; d < NumDrawbars; ++d)
                {
                    double& ph = v.ph[d];
                    if (gain[d] > 0.f && ! (percOn && d == 8)) s += gain[d] * sine (ph);
                    if (percOn && d == percIdx) percSum += v.env * sine (ph);
                    ph += inc[k][d]; if (ph >= 1.0) ph -= 1.0;
                }
                sum += s * v.env;
                if (v.click > 1e-4f)
                {
                    sum += v.click * p.click * 4.f * noise();
                    v.click *= clickK;
                }
            }
            sum += percSum * percEnv * percLvl;
            percEnv *= percK;
            float x = sum * master;

            // ---- vibrato / chorus scanner ----
            if (p.vib != VibOff)
            {
                vibDl.push (x);
                const float lfo = (float) std::sin (2.0 * kPi * vibPh);
                const float d = (float) (0.0008 * fs) + vibDepthMs[p.vib] * 0.001f * (float) fs * (0.5f + 0.5f * lfo) + 1.f;
                const float wet = vibDl.read (d);
                x = chorus ? 0.5f * (x + wet) : wet;
            }
            vibPh += vibInc; vibPh -= std::floor (vibPh);

            // ---- preamp drive ----
            x = std::tanh (x * g) * comp * 3.f;

            // ---- rotary speaker ----
            horn.update (hornT, hornT > horn.speed ? 0.6 : 1.2, fs);
            drum.update (drumT, drumT > drum.speed ? 2.0 : 3.5, fs);
            rotMixS += (mixT - rotMixS) * 0.002f;

            float outL = x, outR = x;
            if (rotMixS > 1e-4f)
            {
                const float h = hi[0][1].process (hi[0][0].process (x)) * hornG;
                const float dr = lo[0][1].process (lo[0][0].process (x)) * drumG;
                hornDl[0].push (h); hornDl[1].push (h); drumDl[0].push (dr); drumDl[1].push (dr);
                float rl = 0.f, rr = 0.f;
                for (int c = 0; c < 2; ++c)
                {
                    const float off = c == 0 ? -ang : ang;
                    const float th = (float) (2.0 * kPi * horn.phase) + off;
                    const float td = (float) (2.0 * kPi * drum.phase) + off;
                    const float hv = hornDl[(size_t) c].read (hornBase + hornDepth * 0.5f * (1.f - std::cos (th)))
                                     * (1.f - hornAmt * 0.5f * (1.f - std::cos (th)));
                    const float dv = drumDl[(size_t) c].read (drumBase + drumDepth * 0.5f * (1.f - std::cos (td)))
                                     * (1.f - drumAmt * 0.5f * (1.f - std::cos (td)));
                    (c == 0 ? rl : rr) = hv + dv;
                }
                outL = x * (1.f - rotMixS) + rl * rotMixS;
                outR = x * (1.f - rotMixS) + rr * rotMixS;
            }
            outL *= outG; outR *= outG;
            if (! std::isfinite (outL) || ! std::isfinite (outR)) { outL = outR = 0.f; needsReset = true; }
            L[i] = outL; if (R) R[i] = outR;
            peak = std::max (peak, std::max (std::fabs (outL), std::fabs (outR)));
        }
        if (needsReset) { needsReset = false; reset(); for (int i = 0; i < n; ++i) { L[i] = 0.f; if (R) R[i] = 0.f; } }
        outPeak.store (peak); hornHz.store ((float) horn.speed); drumHz.store ((float) drum.speed);
        hornPhase.store ((float) horn.phase); drumPhase.store ((float) drum.phase);
    }

private:
    static constexpr int kTab = 4096;
    struct Voice { bool active = false, held = false; float env = 0.f, click = 0.f; double ph[NumDrawbars] = {}; };

    float sine (double ph) const
    {
        const double x = ph * kTab; const int i = (int) x; const float f = (float) (x - i);
        return tab[i] + (tab[i + 1] - tab[i]) * f;
    }
    float noise() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; const float w = (float) (int32_t) rng * (1.f / 2147483648.f); const float y = w - lastNoise; lastNoise = w; return y * 0.5f; }

    double fs = 44100;
    Params p;
    float gain[NumDrawbars] = {};
    double inc[128][NumDrawbars] = {};
    float tab[kTab + 1] = {};
    std::array<Voice, 128> voices;
    float percEnv = 0.f, rotMixS = 0.f, peakHold = 0.f, lastNoise = 0.f;
    double vibPh = 0;
    bool modFast = false, needsReset = false;
    uint32_t rng = 0x1234567u;
    Delay vibDl, hornDl[2], drumDl[2];
    Biquad lo[1][2], hi[1][2];
    Rotor horn, drum;
};
} // namespace tw
