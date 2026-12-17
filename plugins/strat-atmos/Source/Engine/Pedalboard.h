// 1.1 pedalboard: fuzz, overdrive and chorus stomp boxes in front of the amp, in a selectable
// order. Runs at the 4x oversampled rate, after the 1.0 drive pedal. Pure C++.
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace sa
{
// ---------------------------------------------------------------- fuzz
// Muff: four-transistor sustainer. Two cascaded clipping stages with diode pairs, each band-limited,
//   then the passive tone control that blends a low-pass and a high-pass (the scooped mids).
// Face: two-transistor germanium fuzz. Asymmetric, the bias sags with level so it sputters as notes
//   decay, and it cleans up when you play softly (or roll the guitar volume back).
// Octave: full-wave rectifier in front of the fuzz, which puts an octave up on top of the note.
class FuzzPedal
{
public:
    void prepare(double fsOver) { fs = fsOver; configured = false; configure(model, sustain, tone, volume); reset(); }
    void reset()
    {
        inHp.reset(); s1Hp.reset(); s1Lp.reset(); s2Hp.reset(); s2Lp.reset(); toneLp.reset(); toneHp.reset(); dc.reset(); outLp.reset();
        env = 0;
    }
    void configure(int m, float sus, float tn, float volDb)
    {
        if (configured && m == model && sus == sustain && tn == tone && volDb == volume) return;
        configured = true;
        model = m; sustain = sus; tone = tn; volume = volDb;
        const float s01 = clampf(sus / 10.0f, 0, 1);
        tone01 = clampf(tn / 10.0f, 0, 1);
        switch (m)
        {
            case FZ_Face:
                inHp.highpass(fs, 120); // low input impedance loads the pickup and thins the lows
                gain = dbToGain(10 + 34 * s01);
                s1Lp.lowpass(fs, 7000);
                toneLp.lowpass(fs, 1800 + 9000 * tone01 * tone01);
                outTrim = 0.22f;
                break;
            case FZ_Octave:
                inHp.highpass(fs, 90);
                gain = dbToGain(14 + 30 * s01);
                s1Lp.lowpass(fs, 5000);
                s2Lp.lowpass(fs, 9000);
                toneLp.lowpass(fs, 1500 + 8000 * tone01);
                outTrim = 0.15f;
                break;
            case FZ_Muff:
            default:
                inHp.highpass(fs, 60);
                gain = dbToGain(8 + 22 * s01); // per clipping stage
                s1Hp.highpass(fs, 100); s1Lp.lowpass(fs, 5500);
                s2Hp.highpass(fs, 100); s2Lp.lowpass(fs, 5000);
                // the tone control blends a ~1 kHz low-pass and a ~1 kHz high-pass, which scoops the mids
                toneLp.lowpass(fs, 900);
                toneHp.highpass(fs, 1100);
                outTrim = 0.16f;
                break;
        }
        dc.highpass(fs, 12);
        outLp.lowpass(fs, 14000);
        out = dbToGain(volDb);
        envAtt = (float) std::exp(-1.0 / (0.002 * fs));
        envRel = (float) std::exp(-1.0 / (0.06 * fs));
    }

    inline float process(float x)
    {
        switch (model)
        {
            case FZ_Face:
            {
                x = inHp.process(x);
                const float a = std::abs(x);
                env = a > env ? a + envAtt * (env - a) : a + envRel * (env - a);
                // bias moves towards cut-off as the level drops, so decaying notes sputter; soft playing
                // stays under the knee and cleans up
                const float level = std::min(1.0f, env * 6.0f);
                const float bias = 0.45f * (1.0f - level);
                const float g = gain * (0.35f + 0.65f * level);
                float y = fastTanh(x * g + bias) - fastTanh(bias);
                y = y > 0 ? y : y * 0.75f; // asymmetric germanium pair
                y = dc.process(s1Lp.process(y));
                return toneLp.process(y) * outTrim * out;
            }
            case FZ_Octave:
            {
                x = inHp.process(x);
                const float a = std::abs(x);
                env = a > env ? a + envAtt * (env - a) : a + envRel * (env - a);
                // full-wave rectified (octave up) blended with the note, then clipped
                const float rect = a - env * 0.64f; // remove the rectifier's DC, roughly
                const float pre = s1Lp.process(0.35f * x + 1.4f * rect);
                float y = fastTanh(pre * gain);
                y = dc.process(s2Lp.process(y));
                return toneLp.process(y) * outTrim * out;
            }
            case FZ_Muff:
            default:
            {
                x = inHp.process(x);
                float y = s1Lp.process(s1Hp.process(x) * gain);
                y = diodePair(y);
                y = s2Lp.process(s2Hp.process(y) * gain);
                y = diodePair(y);
                y = dc.process(y);
                const float lo = toneLp.process(y), hi = toneHp.process(y);
                y = lo * (1.0f - tone01) + hi * tone01 * 1.6f;
                return outLp.process(y) * outTrim * out;
            }
        }
    }

private:
    static inline float diodePair(float v) { return fastTanh(v * 1.4f) * 0.7f; } // silicon pair to ground

    double fs = 192000;
    bool configured = false;
    int model = FZ_Muff;
    float sustain = 6, tone = 5, volume = 0, tone01 = 0.5f;
    float gain = 1, out = 1, outTrim = 0.5f, env = 0, envAtt = 0, envRel = 0;
    OnePole inHp, s1Hp, s1Lp, s2Hp, s2Lp, toneLp, toneHp, dc, outLp;
};

// ---------------------------------------------------------------- overdrive
// Screamer: mid-hump overdrive. Only the mids above ~720 Hz reach the soft diodes in the feedback
//   loop, the clean signal is added back, then the tone filter.
// Klone: transparent overdrive. A clean path whose share falls as the drive rises, blended with a
//   hard-clipped (germanium-diode) dirty path, then a treble shelf.
// Tight Boost: clean boost with a sweepable low cut (Tone) and a little op-amp squash, for
//   tightening a high-gain amp.
class OverdrivePedal
{
public:
    void prepare(double fsOver) { fs = fsOver; configured = false; configure(model, drive, tone, level); reset(); }
    void reset() { hp.reset(); clipHp.reset(); toneLp.reset(); dirtyLp.reset(); shelf.reset(); boostHp.reset(); mid.reset(); }
    void configure(int m, float d, float tn, float lvlDb)
    {
        if (configured && m == model && d == drive && tn == tone && lvlDb == level) return;
        configured = true;
        model = m; drive = d; tone = tn; level = lvlDb;
        const float d01 = clampf(d / 10.0f, 0, 1), t01 = clampf(tn / 10.0f, 0, 1);
        switch (m)
        {
            case OD_Klone:
                hp.highpass(fs, 30);
                gain = dbToGain(8 + 38 * d01);
                cleanMix = 0.9f * (1.0f - d01) + 0.15f;
                dirtyLp.lowpass(fs, 6500);
                clipHp.highpass(fs, 160);
                shelf.highShelf(fs, 1800, -6 + 14 * t01, 0.7);
                outTrim = 0.29f;
                break;
            case OD_Boost:
                gain = dbToGain(20 * d01);
                // Tone sweeps the low cut from 60 Hz to 900 Hz
                boostHp.highpass(fs, 60.0 * std::pow(15.0, (double) t01), 0.7);
                outTrim = 1.0f;
                break;
            case OD_Screamer:
            default:
                hp.highpass(fs, 25);
                clipHp.highpass(fs, 720);
                gain = dbToGain(4 + 37 * d01);
                mid.peak(fs, 720, 0.6, 2.5);
                toneLp.lowpass(fs, 700 + 5500 * t01 * t01);
                dirtyLp.lowpass(fs, 9000);
                outTrim = 0.67f;
                break;
        }
        out = dbToGain(lvlDb);
    }

    inline float process(float x)
    {
        switch (model)
        {
            case OD_Klone:
            {
                x = hp.process(x);
                float dirty = dirtyLp.process(clipHp.process(x) * gain);
                dirty = clampf(dirty, -0.9f, 0.9f);
                dirty = dirty - dirty * dirty * dirty * 0.2f; // round the germanium corners
                const float y = cleanMix * x + 0.45f * dirty;
                return shelf.process(y) * outTrim * out;
            }
            case OD_Boost:
            {
                const float y = boostHp.process(x) * gain;
                return softSat(y) * outTrim * out;
            }
            case OD_Screamer:
            default:
            {
                x = hp.process(x);
                const float c = dirtyLp.process(clipHp.process(x) * gain);
                const float clipped = fastTanh(c * 1.3f) * 0.32f; // diode pair in the feedback loop
                const float y = mid.process(x + clipped);
                return toneLp.process(y) * outTrim * out;
            }
        }
    }

private:
    static inline float softSat(float v) { return v > 1.5f || v < -1.5f ? fastTanh(v * 0.667f) * 1.5f : v - v * v * v * 0.02f; }

    double fs = 192000;
    bool configured = false;
    int model = OD_Screamer;
    float drive = 4, tone = 5, level = 0;
    float gain = 1, out = 1, outTrim = 1, cleanMix = 0.5f;
    OnePole hp, clipHp, toneLp, dirtyLp;
    Biquad shelf, boostHp, mid;
};

// ---------------------------------------------------------------- chorus pedal (mono, bucket-brigade style)
// Chorus: one BBD voice (5 to 14 ms, triangle LFO) mixed 50/50 with the dry signal.
// Vibrato: the delayed voice only, which bends the pitch instead of doubling it.
// Tone sets the BBD's anti-alias low-pass, so low settings sound darker and older.
class ChorusPedal
{
public:
    void prepare(double fsOver)
    {
        fs = fsOver;
        dl.prepare((int) (0.03 * fs) + 8);
        depthS.setTime(fs, 0.03); depthS.snap(depth);
        configured = false;
        configure(model, rate, depth, tone);
        reset();
    }
    void reset() { dl.reset(); bbdLp1.reset(); bbdLp2.reset(); phase = 0; }
    void configure(int m, float rateHz, float depth01, float tone01)
    {
        model = m; rate = rateHz; depth = depth01;
        inc = rateHz / (float) fs;
        depthS.target = depth01;
        if (configured && tone01 == tone) return;
        configured = true;
        tone = tone01;
        const double lp = 2500.0 * std::pow(4.0, (double) tone01); // 2.5 k .. 10 k
        bbdLp1.lowpass(fs, lp, 0.6);
        bbdLp2.lowpass(fs, lp * 1.3, 0.9);
    }
    inline float process(float x)
    {
        dl.push(x);
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        const float tri = phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase; // -1..1
        const float d = depthS.next();
        const bool vib = model == PC_Vibrato;
        const float centreMs = vib ? 6.0f : 9.0f;
        const float swingMs = (vib ? 4.5f : 4.0f) * d;
        const float wet = bbdLp2.process(bbdLp1.process(dl.read((centreMs + swingMs * tri) * 0.001f * (float) fs)));
        return vib ? wet : 0.7f * (x + wet);
    }

private:
    double fs = 192000;
    bool configured = false;
    int model = PC_Chorus;
    float rate = 0.8f, depth = 0.5f, tone = 0.5f, phase = 0, inc = 0;
    DelayLine dl;
    Biquad bbdLp1, bbdLp2;
    Smoother depthS;
};

struct PedalboardSettings
{
    bool fuzzOn = false;
    int fuzzModel = FZ_Muff;
    float fuzzSustain = 6, fuzzTone = 5, fuzzVolumeDb = 0;
    bool odOn = false;
    int odModel = OD_Screamer;
    float odDrive = 4, odTone = 5, odLevelDb = 0;
    bool chorusOn = false;
    int chorusModel = PC_Chorus;
    float chorusRate = 0.8f, chorusDepth = 0.5f, chorusTone = 0.5f;
    int order = BO_FuzzOdChorus;
};

// Each pedal fades in and out over a few ms when switched, so stomping doesn't click.
class Pedalboard
{
public:
    void prepare(double fsOver)
    {
        fs = fsOver;
        fuzz.prepare(fs); od.prepare(fs); chorus.prepare(fs);
        for (auto& f : fade) { f.setTime(fs, 0.006); }
        fade[0].snap(s.fuzzOn ? 1.0f : 0.0f);
        fade[1].snap(s.odOn ? 1.0f : 0.0f);
        fade[2].snap(s.chorusOn ? 1.0f : 0.0f);
        reset();
    }
    void reset() { fuzz.reset(); od.reset(); chorus.reset(); }
    void configure(const PedalboardSettings& n)
    {
        // a pedal switched on after it has fully faded out starts from a clean state (no stale delay
        // or filter memory from the last time it was on)
        if (n.fuzzOn && fade[0].cur <= 1.0e-6) fuzz.reset();
        if (n.odOn && fade[1].cur <= 1.0e-6) od.reset();
        if (n.chorusOn && fade[2].cur <= 1.0e-6) chorus.reset();
        s = n;
        fuzz.configure(n.fuzzModel, n.fuzzSustain, n.fuzzTone, n.fuzzVolumeDb);
        od.configure(n.odModel, n.odDrive, n.odTone, n.odLevelDb);
        chorus.configure(n.chorusModel, n.chorusRate, n.chorusDepth, n.chorusTone);
        fade[0].target = n.fuzzOn ? 1.0f : 0.0f;
        fade[1].target = n.odOn ? 1.0f : 0.0f;
        fade[2].target = n.chorusOn ? 1.0f : 0.0f;
    }
    // true while any pedal is on or still fading out; when false, process() would pass x through
    bool active() const
    {
        return s.fuzzOn || s.odOn || s.chorusOn || fade[0].cur > 1.0e-6 || fade[1].cur > 1.0e-6 || fade[2].cur > 1.0e-6;
    }

    inline float process(float x)
    {
        static const int orders[kNumBoardOrders][3] = { { 0, 1, 2 }, { 1, 0, 2 }, { 2, 0, 1 } };
        const int* o = orders[std::min(std::max(s.order, 0), kNumBoardOrders - 1)];
        for (int k = 0; k < 3; ++k) x = stage(o[k], x);
        return x;
    }

private:
    inline float stage(int which, float x)
    {
        const float w = fade[which].next();
        if (w <= 1.0e-6f) return x;
        const float y = which == 0 ? fuzz.process(x) : which == 1 ? od.process(x) : chorus.process(x);
        return w >= 1.0f - 1.0e-6f ? y : x + w * (y - x);
    }

    double fs = 192000;
    PedalboardSettings s;
    FuzzPedal fuzz;
    OverdrivePedal od;
    ChorusPedal chorus;
    Smoother fade[3];
};
} // namespace sa
