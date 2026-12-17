// Tape machine: record EQ, magnetic hysteresis, playback EQ, head bump, gap loss, wow and flutter, hiss.
// Four machine voicings and four tape speeds. Stereo, one transport (wow and flutter are shared by both
// channels, as on a real deck). Wow and flutter need a short delay line, so the machine has a constant
// latency of latencySamples() at the base rate: report it to the host.
#pragma once
#include "AnalogDsp.h"
#include "Hysteresis.h"
#include "Tube.h"

namespace analog
{
struct TapeMachineDef
{
    const char* name;
    float hDrive, hSat, widthOffset; // hysteresis voicing
    float bumpDb, bumpQ, bumpScale;  // head bump: gain, Q, multiplier on the speed's bump frequency
    float hfScale, hfQ;              // gap loss: multiplier on the speed's cut-off, resonance
    float emphDb;                    // record pre-emphasis (undone on playback)
    float lowCutHz;
    float wowScale, flutterScale;
    float noiseDb;                   // hiss at 100 % noise, 15 ips
    float valve;                     // 0..1 tube record amplifier colour
    float azimuthMs;                 // right-channel head offset
    float trimDb;                    // input calibration (how hot the machine is aligned)
};

class TapeMachine
{
public:
    enum Machine { Studio2Track, British4Track, ValveMaster, CassetteDeck, kNumMachines };
    enum Speed { Ips3_75, Ips7_5, Ips15, Ips30, kNumSpeeds };

    static const TapeMachineDef& def(int m)
    {
        static const TapeMachineDef d[kNumMachines] = {
            //  name               hDrv  hSat  wOff   bump  Q     bScl  hf    hfQ   emph lowcut wow  flut  noise  valve azim    trim
            { "Studio 2-Track",  0.45f, 0.55f, -0.10f, 1.8f, 1.1f, 1.00f, 1.15f, 0.75f, 6.0f, 18.0f, 0.6f, 0.5f, -72.0f, 0.0f, 0.000f, 0.0f },
            { "British 4-Track", 0.65f, 0.40f,  0.10f, 3.0f, 0.9f, 0.85f, 0.80f, 0.90f, 8.0f, 30.0f, 1.2f, 1.2f, -64.0f, 0.3f, 0.010f, 2.0f },
            { "Valve Master",    0.55f, 0.50f,  0.00f, 2.4f, 1.0f, 1.10f, 0.95f, 0.80f, 7.0f, 25.0f, 0.8f, 0.9f, -66.0f, 0.7f, 0.005f, 1.0f },
            { "Cassette Deck",   0.80f, 0.30f,  0.15f, 2.0f, 0.8f, 0.70f, 0.55f, 0.60f, 10.0f, 40.0f, 2.0f, 2.5f, -56.0f, 0.0f, 0.030f, 3.0f },
        };
        return d[std::clamp(m, 0, kNumMachines - 1)];
    }
    static const char* speedName(int s)
    {
        static const char* n[] = { "3.75 ips", "7.5 ips", "15 ips", "30 ips" };
        return n[std::clamp(s, 0, kNumSpeeds - 1)];
    }

    struct Params
    {
        int machine = Studio2Track;
        int speed = Ips15;
        float bias = 0.0f;    // -1 under-biased (gritty) .. +1 over-biased (clean, dull)
        float wow = 0.0f;     // 0..1
        float flutter = 0.0f; // 0..1
        float noise = 0.0f;   // 0..1
    };

    static constexpr double kBaseDelaySec = 0.004;
    static constexpr int kWidthSteps = 9;

    TapeMachine()
    {
        (void) calibration(); // build the gain tables off the audio thread
        (void) TriodeTable::get(TriodeType::T12AX7);
    }

    // baseRate: host sample rate; factor: oversampling factor the machine runs at
    void prepare(double baseRate, int factor)
    {
        rate = baseRate * std::max(1, factor);
        fac = std::max(1, factor);
        baseDelay = (int) std::lround(kBaseDelaySec * baseRate);
        delayOs = (double) baseDelay * fac;
        for (int c = 0; c < 2; ++c)
        {
            dl[c].setMaxDelay((int) (delayOs * 2.0 + 16));
            hyst[c].prepare(rate);
            valve[c].prepare(rate);
            TriodeStage::Settings s; s.type = TriodeType::T12AX7; s.biasV = -1.3f; s.inputVolts = 0.6f; s.sag = 0.2f; s.millerHz = 20000.0f;
            valve[c].set(s);
        }
        wowDrift.setCutoff(0.4, rate);
        configured = false;
        setParams(p);
        reset();
    }
    int latencySamples() const { return baseDelay; }

    // clearDelay = false keeps the wow/flutter delay line, so a unit switched in mid-stream starts with audio
    void reset(bool clearDelay = true)
    {
        for (int c = 0; c < 2; ++c)
        {
            if (clearDelay) dl[c].reset();
            hyst[c].reset(); valve[c].reset();
            pre[c].reset(); de[c].reset(); bump[c].reset(); dip[c].reset(); gap[c].reset(); lowCut[c].reset(); biasEq[c].reset();
            noiseLp[c].reset(); noise[c].reset();
        }
        wowPhase = 0; flutPhase1 = 0; flutPhase2 = 0; wowDrift.reset(); driftTarget = 0; driftCount = 0;
    }

    void setParams(const Params& np)
    {
        const bool eq = !configured || np.machine != p.machine || np.speed != p.speed || np.bias != p.bias;
        p = np;
        if (!eq) return;
        configured = true;
        const auto& m = def(p.machine);
        static const float bumpHz[] = { 32.0f, 48.0f, 70.0f, 110.0f };
        static const float gapHz[] = { 8000.0f, 13000.0f, 18000.0f, 24000.0f };
        static const float emphHz[] = { 1500.0f, 2500.0f, 3200.0f, 4500.0f };
        static const float emphScale[] = { 1.35f, 1.15f, 1.0f, 0.8f };
        static const float noiseOff[] = { 9.0f, 4.0f, 0.0f, -3.0f };
        const int s = std::clamp(p.speed, 0, kNumSpeeds - 1);
        const double ny = rate * 0.45;
        for (int c = 0; c < 2; ++c)
        {
            pre[c].highShelf(emphHz[s], 0.6, m.emphDb * emphScale[s], rate);
            de[c].highShelf(emphHz[s], 0.6, -m.emphDb * emphScale[s], rate);
            const double bf = bumpHz[s] * m.bumpScale;
            bump[c].peak(bf, m.bumpQ, m.bumpDb, rate);
            dip[c].peak(bf * 2.2, 1.2, -0.35 * m.bumpDb, rate);
            const double g = std::min((double) gapHz[s] * m.hfScale * (1.0 - 0.12 * std::max(0.0f, p.bias)), ny);
            gap[c].lowpass(g, m.hfQ, rate);
            noiseLp[c].lowpass(std::min(g * 0.8, ny), 0.6, rate);
            lowCut[c].highpass(m.lowCutHz, 0.6, rate);
            biasEq[c].highShelf(6000.0, 0.7, -3.0 * p.bias, rate);
        }
        noiseGain = dbToGain(m.noiseDb + noiseOff[s]);
        speedWow = 1.0f + 0.35f * (2 - s); // slower tape wanders more
        hp.drive = m.hDrive; hp.sat = m.hSat;
        hp.width = std::clamp(0.45 + m.widthOffset - 0.3 * p.bias, 0.05, 0.75);
        for (auto& h : hyst) h.setParams(hp);
        invG0 = (float) (1.0 / gainFor(p.machine, hp.width));
        biasDrive = dbToGain(-5.0f * p.bias);
    }

    // drive: linear gain into the tape. Returns processed samples in place. Unity gain at low level.
    inline void process(float& l, float& r, float drive, bool mono)
    {
        const auto& m = def(p.machine);
        // transport: wow (slow sine + random drift) and flutter (two faster components)
        wowPhase += 0.55 / rate; if (wowPhase >= 1.0) wowPhase -= 1.0;
        flutPhase1 += 6.8 / rate; if (flutPhase1 >= 1.0) flutPhase1 -= 1.0;
        flutPhase2 += 11.3 / rate; if (flutPhase2 >= 1.0) flutPhase2 -= 1.0;
        if (--driftCount <= 0) { driftTarget = rng.next(); driftCount = (int) (rate * 0.7); }
        const float drift = wowDrift.lp(driftTarget);
        const double wowDev = 0.008 * p.wow * m.wowScale * speedWow;          // peak speed deviation
        const double flutDev = 0.0012 * p.flutter * m.flutterScale;
        const double wowAmp = wowDev / (2.0 * kPi * 0.55) * rate;              // in samples
        const double flutAmp = flutDev / (2.0 * kPi * 8.0) * rate;
        double mod = wowAmp * (0.75 * std::sin(2.0 * kPi * wowPhase) + 0.6 * drift)
                   + flutAmp * (0.7 * std::sin(2.0 * kPi * flutPhase1) + 0.3 * std::sin(2.0 * kPi * flutPhase2));
        mod = std::clamp(mod, -delayOs + 2.0, delayOs - 2.0);
        const float g0 = drive * dbToGain(m.trimDb);
        const float makeup = (g0 > 1.0f ? 1.0f / std::sqrt(g0) : 1.0f / std::max(g0, 1.0e-3f)) / biasDrive;
        const float g = g0 * biasDrive; // an under-biased tape is driven harder into the curve
        const double az = m.azimuthMs * 0.001 * rate;
        dl[0].push(l);
        l = channel(0, dl[0].read(delayOs + mod), g, makeup, m);
        if (mono) { r = l; return; }
        dl[1].push(r);
        r = channel(1, dl[1].read(delayOs + mod + std::min(az, delayOs - 2.0 - std::abs(mod))), g, makeup, m);
    }

    // Keep the delay line filled while another unit is running (see reset(false))
    inline void feed(float l, float r) { dl[0].push(l); dl[1].push(r); }

    // Signal delayed by the machine's latency (for a dry path that must line up with the tape output)
    inline float dryDelayed(int c) const { return dl[c].readInt((size_t) delayOs); }

    // Static curve for displays
    static float previewCurve(int machine, float x)
    {
        const auto& m = def(machine);
        HysteresisParams h; h.drive = m.hDrive; h.sat = m.hSat; h.width = 0.45 + m.widthOffset;
        return (float) (Hysteresis::anhysteretic(h, x * dbToGain(m.trimDb)) / gainFor(machine, h.width) / dbToGain(m.trimDb));
    }

private:
    inline float channel(int c, float x, float g, float makeup, const TapeMachineDef& m)
    {
        float u = x * g;
        if (m.valve > 0.0f) u += m.valve * (valve[c].process(u, 1.0f) - u);
        u = pre[c].process(u);
        float y = hyst[c].process(u) * invG0;
        y = de[c].process(y);
        y = biasEq[c].process(y);
        y = bump[c].process(y);
        y = dip[c].process(y);
        y = gap[c].process(y);
        y *= makeup;
        if (p.noise > 0.0f) y += noiseLp[c].process(noise[c].next()) * noiseGain * p.noise;
        return lowCut[c].process(y);
    }

    struct Calibration { double g[kNumMachines][kWidthSteps]; };
    static const Calibration& calibration()
    {
        static const Calibration cal = []
        {
            Calibration k {};
            for (int mi = 0; mi < kNumMachines; ++mi)
                for (int w = 0; w < kWidthSteps; ++w)
                {
                    HysteresisParams h; h.drive = def(mi).hDrive; h.sat = def(mi).hSat; h.width = widthAt(w);
                    k.g[mi][w] = Hysteresis::smallSignalGain(h);
                }
            return k;
        }();
        return cal;
    }
    static double widthAt(int i) { return 0.05 + 0.7 * i / (kWidthSteps - 1); }
    static double gainFor(int machine, double width)
    {
        const auto& k = calibration();
        const double pos = std::clamp((width - 0.05) / 0.7, 0.0, 1.0) * (kWidthSteps - 1);
        const int i = std::min((int) pos, kWidthSteps - 2);
        const double t = pos - i;
        const int mi = std::clamp(machine, 0, kNumMachines - 1);
        return k.g[mi][i] + t * (k.g[mi][i + 1] - k.g[mi][i]);
    }

    Params p;
    HysteresisParams hp;
    bool configured = false;
    double rate = 192000.0, delayOs = 768.0;
    int fac = 4, baseDelay = 192;
    FracDelay dl[2];
    Hysteresis hyst[2];
    TriodeStage valve[2];
    Biquad pre[2], de[2], bump[2], dip[2], gap[2], lowCut[2], biasEq[2], noiseLp[2];
    PinkNoise noise[2] { PinkNoise(1234u), PinkNoise(98765u) };
    float invG0 = 1.0f, noiseGain = 0.0f, speedWow = 1.0f, biasDrive = 1.0f;
    double wowPhase = 0, flutPhase1 = 0, flutPhase2 = 0;
    OnePole wowDrift; float driftTarget = 0; int driftCount = 0; Rng rng { 777u };
};
} // namespace analog
