// Pedals, preamp, tone stack and power amp. All run at the 4x oversampled rate. Pure C++.
#pragma once
#include "Dsp.h"
#include "Params.h"
#include "ToneStack.h"

namespace sa
{
// ---------------------------------------------------------------- triode stage
// Asymmetric triode curve: soft grid-conduction limit on the positive side, a softer and lower
// cut-off limit on the negative side. Grid current shifts the bias with a slow envelope
// ("blocking"), which is what makes a driven amp compress and bloom.
inline float triode(float v)
{
    if (v >= 0.0f) return fastTanh(v);
    const float e = std::exp(std::max(v, -20.0f) * 1.6f);
    return (e - 1.0f) * 0.625f;
}

struct TriodeStage
{
    float gain = 1, bias = 0, blocking = 0.3f;
    OnePole couple, miller;
    float env = 0, envAtt = 0, envRel = 0;
    float offset = 0; // DC that the stage produces at rest, removed so stages stay centred

    void setup(double fs, float g, float b, float coupleHz, float millerHz, float block)
    {
        gain = g; bias = b; blocking = block;
        couple.highpass(fs, coupleHz);
        miller.lowpass(fs, millerHz);
        envAtt = (float) std::exp(-1.0 / (0.004 * fs));
        envRel = (float) std::exp(-1.0 / (0.12 * fs));
        offset = triode(bias);
    }
    void reset() { couple.reset(); miller.reset(); env = 0; }
    inline float process(float x)
    {
        x = couple.process(x) * gain;
        const float v = x + bias - env * blocking;
        const float drive = std::max(0.0f, v);
        env = drive > env ? drive + envAtt * (env - drive) : drive + envRel * (env - drive);
        const float y = -(triode(v) - offset); // inverting, like a common-cathode stage
        return miller.process(y);
    }
};

// ---------------------------------------------------------------- amp model definitions
struct AmpModelDef
{
    int stages;
    float preMinDb, preRangeDb; // gain knob range applied before the first stage
    float stageGain[4];
    float stageBias[4];
    float coupleHz[4];
    float millerHz[4];
    float blocking;
    int toneStack; // 0 fender, 1 blackface, 2 marshall, 3 vox, 4 bass
    float stackMakeupDb;
    float powerDriveDb;   // master at 10
    float powerAsym;      // class A asymmetry (0 = push-pull)
    float sagScale;
    float presenceHz;
    float depthDb;        // fixed low-end resonance boost of the power amp
    float brightHz;       // bright switch shelf frequency
    float inputHpHz;
    float outTrimDb;
    // 1.1: fixed preamp voicing peak between the gain stages and the tone stack (0 dB = none)
    float voiceHz, voiceQ, voiceDb;
};

inline const AmpModelDef& ampModelDef(int m)
{
    static const AmpModelDef defs[kNumAllAmpModels] = {
        // Clean: blackface-style American clean, lots of headroom, scooped
        { 2, -12, 30, { 2.0f, 1.6f, 1.0f }, { -0.25f, -0.2f, 0 }, { 20, 30, 0 }, { 14000, 12000, 0 }, 0.25f,
          1, 13, 9, 0.0f, 0.8f, 4200, 2.5f, 1400, 50, 2.5f, 0, 0, 0 },
        // Chime: class A top-boost, bright, compresses early in the power stage
        { 2, -8, 32, { 2.4f, 2.0f, 1.0f }, { -0.3f, -0.15f, 0 }, { 30, 50, 0 }, { 13000, 11000, 0 }, 0.35f,
          3, 16, 15, 0.22f, 1.3f, 3200, 1.0f, 2200, 70, -5.3f, 0, 0, 0 },
        // Blues: tweed, edge of break-up, fat mids, a lot of sag
        { 2, -6, 34, { 3.0f, 2.2f, 1.0f }, { -0.35f, -0.25f, 0 }, { 15, 25, 0 }, { 9000, 8000, 0 }, 0.45f,
          0, 9, 15, 0.08f, 1.6f, 3000, 2.0f, 1800, 40, -5.1f, 0, 0, 0 },
        // Crunch: British plexi-style, tight bass, upper-mid bite
        { 3, -4, 34, { 3.0f, 2.6f, 1.8f }, { -0.3f, -0.2f, -0.25f }, { 60, 120, 40 }, { 12000, 10000, 9000 }, 0.4f,
          2, 8, 14, 0.0f, 1.0f, 3500, 3.0f, 2500, 90, -9.2f, 0, 0, 0 },
        // Lead: cascaded high-gain, smooth sustain
        { 3, -4, 40, { 4.0f, 3.5f, 2.5f }, { -0.4f, -0.3f, -0.3f }, { 90, 160, 60 }, { 9000, 7500, 7000 }, 0.5f,
          2, 9, 12, 0.0f, 0.7f, 3800, 3.0f, 2800, 110, -13.8f, 0, 0, 0 },
        // Heavy: modern high-gain, very tight low end, more bottom in the power amp
        { 3, -2, 40, { 5.0f, 4.0f, 3.0f }, { -0.45f, -0.35f, -0.3f }, { 140, 220, 80 }, { 10000, 8000, 7500 }, 0.5f,
          2, 10, 12, 0.0f, 0.6f, 4500, 5.0f, 3200, 130, -15.7f, 0, 0, 0 },
        // Bass: big clean low end, gentle grit when pushed
        { 2, -10, 30, { 2.0f, 1.5f, 1.0f }, { -0.2f, -0.2f, 0 }, { 10, 15, 0 }, { 10000, 9000, 0 }, 0.2f,
          4, 9, 10, 0.0f, 1.0f, 2800, 3.0f, 1500, 25, -2.0f, 0, 0, 0 },

        // ---- 1.1 high-gain models: four cascaded stages, a voicing peak and their own power amps
        // US Modern: rectified American high gain. Loose, huge low end, scooped mids, tube-rectifier sag
        { 4, -4, 42, { 4.5f, 4.0f, 3.2f, 2.2f }, { -0.45f, -0.35f, -0.3f, -0.25f }, { 60, 110, 45, 30 }, { 9000, 7500, 7000, 8000 }, 0.5f,
          2, 10, 15, 0.0f, 1.5f, 4000, 6.0f, 3000, 70, -15.6f, 650, 0.8f, -3.5f },
        // Hot Rod: hot-rodded American lead channel. Aggressive upper mids, tight, a lot of preamp gain
        { 4, -2, 40, { 5.0f, 4.5f, 3.5f, 2.5f }, { -0.45f, -0.4f, -0.3f, -0.25f }, { 120, 200, 80, 40 }, { 8000, 7000, 6500, 7000 }, 0.55f,
          2, 10, 11, 0.0f, 0.6f, 4200, 4.0f, 3000, 120, -17.7f, 1800, 1.0f, 3.0f },
        // German: thick, smooth, saturated, a deep low end and a pushed midrange
        { 4, -4, 42, { 4.5f, 4.0f, 3.5f, 2.5f }, { -0.42f, -0.35f, -0.3f, -0.25f }, { 90, 150, 60, 40 }, { 7500, 6500, 6000, 6500 }, 0.45f,
          2, 9, 12, 0.05f, 0.8f, 3600, 5.0f, 2600, 100, -17.0f, 900, 0.7f, 2.0f },
        // Djent: ultra-tight, compressed, fast. Lows cut hard before the gain, clean power amp
        { 4, -2, 40, { 5.5f, 5.0f, 4.0f, 3.0f }, { -0.5f, -0.4f, -0.35f, -0.3f }, { 200, 300, 120, 60 }, { 10000, 9000, 8000, 9000 }, 0.6f,
          2, 10, 9, 0.0f, 0.3f, 4800, 4.0f, 3500, 180, -18.0f, 1400, 0.9f, 2.0f },
        // Brit Mod: a modded British master-volume amp with an extra gain stage. Raw upper-mid crunch-lead
        { 4, -4, 40, { 4.0f, 3.5f, 3.0f, 2.0f }, { -0.35f, -0.3f, -0.3f, -0.25f }, { 80, 150, 60, 40 }, { 11000, 9000, 8000, 9000 }, 0.45f,
          2, 8, 14, 0.0f, 1.0f, 3500, 3.0f, 2500, 100, -14.6f, 1100, 1.0f, 2.5f },
    };
    return defs[std::min(std::max(m, 0), kNumAllAmpModels - 1)];
}

struct AmpSettings
{
    int model = A_Clean;
    float gain = 4, bass = 5, mid = 5, treble = 5, presence = 5, master = 5, sag = 0.3f;
    bool bright = false;
    float depth = 5;  // 1.1: power-amp resonance (low end), 5 = the model's own
    float tight = 0;  // 1.1: 0..1, low cut in front of the preamp (0 = off)
};

class AmpSim
{
public:
    void prepare(double fsOver)
    {
        fs = fsOver;
        configured = false;
        configure(settings);
        reset();
    }
    void reset()
    {
        for (auto& s : stage) s.reset();
        stack.reset();
        tightHp.reset(); voice.reset();
        inputHp.reset(); brightShelf.reset(); presenceShelf.reset(); depthShelf.reset(); powerLp.reset(); dcBlock.reset();
        supplyEnv = 0;
    }

    // call at control rate; rebuilds coefficients when something changed
    void configure(const AmpSettings& s)
    {
        const bool modelChanged = !configured || s.model != settings.model;
        const bool toneChanged = modelChanged || s.bass != settings.bass || s.mid != settings.mid || s.treble != settings.treble;
        const bool voiceChanged = modelChanged || s.presence != settings.presence || s.bright != settings.bright || s.gain != settings.gain;
        const bool depthChanged = modelChanged || s.depth != settings.depth;
        const bool tightChanged = modelChanged || s.tight != settings.tight;
        settings = s;
        configured = true;
        const auto& d = ampModelDef(s.model);
        if (modelChanged)
        {
            for (int i = 0; i < 4; ++i)
                if (i < d.stages) stage[i].setup(fs, d.stageGain[i], d.stageBias[i], d.coupleHz[i], d.millerHz[i], d.blocking);
            inputHp.highpass(fs, d.inputHpHz);
            static const ToneStackComponents comps[5] = { toneStackFender(), toneStackBlackface(), toneStackMarshall(), toneStackVox(), toneStackBass() };
            stack.setComponents(comps[std::min(std::max(d.toneStack, 0), 4)]);
            useVoice = d.voiceDb != 0.0f;
            if (useVoice) voice.peak(fs, d.voiceHz, d.voiceQ, d.voiceDb);
            powerLp.lowpass(fs, 16000);
            dcBlock.highpass(fs, 8);
            supplyRel = (float) std::exp(-1.0 / (0.18 * fs));
            supplyAtt = (float) std::exp(-1.0 / (0.012 * fs));
        }
        if (depthChanged) depthShelf.lowShelf(fs, 110, d.depthDb + (s.depth - 5.0f) * 1.6f, 0.7);
        if (tightChanged)
        {
            useTight = s.tight > 0.001f;
            // 2nd-order low cut from 40 Hz to 420 Hz, like a tight switch or a boost pedal's low cut
            if (useTight) tightHp.highpass(fs, 40.0 * std::pow(10.5, (double) s.tight), 0.6);
        }
        if (toneChanged) stack.update(fs, s.bass / 10.0, s.mid / 10.0, s.treble / 10.0);
        if (voiceChanged)
        {
            // the bright cap's effect fades as the gain knob goes up, like on the real circuit
            const float brightDb = s.bright ? 9.0f * (1.0f - 0.7f * s.gain / 10.0f) : 0.0f;
            brightShelf.highShelf(fs, d.brightHz, brightDb, 0.7);
            presenceShelf.highShelf(fs, d.presenceHz, (s.presence - 5.0f) * 1.6f, 0.8);
        }
        preGain = dbToGain(d.preMinDb + d.preRangeDb * s.gain / 10.0f);
        stackMakeup = dbToGain(d.stackMakeupDb);
        powerDrive = dbToGain(d.powerDriveDb * (s.master / 10.0f) - 12.0f);
        powerAsym = d.powerAsym;
        sagAmount = s.sag * d.sagScale;
        outTrim = dbToGain(d.outTrimDb);
        numStages = d.stages;
    }

    inline float process(float x)
    {
        x = inputHp.process(x);
        if (useTight) x = tightHp.process(x);
        x *= preGain;
        x = brightShelf.process(x);
        for (int i = 0; i < numStages; ++i) x = stage[i].process(x);
        if (useVoice) x = voice.process(x);
        x = stack.process(x) * stackMakeup;

        // power amp with supply sag: a drawn-down supply lowers headroom
        const float headroom = 1.0f / (1.0f + sagAmount * 2.5f * supplyEnv);
        float p = x * powerDrive;
        p = depthShelf.process(p);
        const float u = p / headroom + powerAsym;
        float y = headroom * (fastTanh(u) - fastTanh(powerAsym));
        const float a = std::abs(y);
        supplyEnv = a > supplyEnv ? a + supplyAtt * (supplyEnv - a) : a + supplyRel * (supplyEnv - a);
        y = presenceShelf.process(y);
        y = powerLp.process(y);
        y = dcBlock.process(y);
        lastLevel = supplyEnv;
        return y * outTrim / std::max(0.05f, std::min(1.0f, powerDrive));
    }

    float driveMeter() const { return lastLevel; }

private:
    double fs = 192000;
    AmpSettings settings;
    bool configured = false;
    TriodeStage stage[4];
    ToneStack stack;
    Biquad brightShelf, presenceShelf, depthShelf, tightHp, voice;
    bool useTight = false, useVoice = false;
    OnePole inputHp, powerLp, dcBlock;
    float preGain = 1, stackMakeup = 1, powerDrive = 1, powerAsym = 0, sagAmount = 0, outTrim = 1;
    float supplyEnv = 0, supplyAtt = 0, supplyRel = 0, lastLevel = 0;
    int numStages = 2;
};

// ---------------------------------------------------------------- pedals
class Pedal
{
public:
    void prepare(double fsOver) { fs = fsOver; configured = false; configure(type, drive, tone, level); reset(); }
    void reset()
    {
        hp.reset(); clipHp.reset(); toneLp.reset(); gbwLp.reset(); dc.reset(); preLp.reset(); mid.reset();
        fuzzEnv = 0;
    }
    void configure(int t, float d, float tn, float lvlDb)
    {
        if (configured && t == type && d == drive && tn == tone && lvlDb == level) return;
        configured = true;
        type = t; drive = d; tone = tn; level = lvlDb;
        const float d01 = d / 10.0f, t01 = tn / 10.0f;
        switch (t)
        {
            case PD_Overdrive: // mid-hump overdrive: clean + clipped mids, then a treble roll-off
                hp.highpass(fs, 20);
                clipHp.highpass(fs, 720);
                gain = dbToGain(6 + 36 * d01);
                toneLp.lowpass(fs, 800 + 5200 * t01 * t01 + 300);
                mid.peak(fs, 900, 0.7, 3);
                gbwLp.lowpass(fs, 18000);
                break;
            case PD_Distortion: // op-amp hard clipper; bandwidth drops as gain rises
                hp.highpass(fs, 60);
                gain = dbToGain(10 + 44 * d01);
                gbwLp.lowpass(fs, 1000000.0 / std::max(1.0f, gain) + 1500);
                toneLp.lowpass(fs, 600 + 9000 * t01 * t01);
                mid.peak(fs, 1200, 0.8, 0);
                break;
            case PD_Fuzz: // biased germanium-style fuzz, gated and spitty at low input
                hp.highpass(fs, 80);
                preLp.lowpass(fs, 6000);
                gain = dbToGain(14 + 34 * d01);
                toneLp.lowpass(fs, 1200 + 7000 * t01);
                mid.peak(fs, 700, 0.6, -6 + 6 * t01); // classic big-muff-ish scoop at low tone
                gbwLp.lowpass(fs, 12000);
                break;
            default: break;
        }
        dc.highpass(fs, 10);
        out = dbToGain(lvlDb);
        fuzzAtt = (float) std::exp(-1.0 / (0.002 * fs));
        fuzzRel = (float) std::exp(-1.0 / (0.05 * fs));
    }
    bool active() const { return type != PD_Off; }

    inline float process(float x)
    {
        switch (type)
        {
            case PD_Overdrive:
            {
                x = hp.process(x);
                const float c = clipHp.process(x) * gain;
                const float clipped = fastTanh(c * 1.2f) * 0.3f; // diode pair in the feedback loop
                float y = x + clipped;
                y = mid.process(gbwLp.process(y));
                return toneLp.process(y) * out;
            }
            case PD_Distortion:
            {
                x = gbwLp.process(hp.process(x) * gain);
                const float y = clampf(x, -1.2f, 1.2f);
                const float soft = y - (y * y * y) / 4.32f; // smooth the corners a little
                return toneLp.process(soft) * 0.28f * out;
            }
            case PD_Fuzz:
            {
                x = preLp.process(hp.process(x));
                const float a = std::abs(x);
                fuzzEnv = a > fuzzEnv ? a + fuzzAtt * (fuzzEnv - a) : a + fuzzRel * (fuzzEnv - a);
                const float bias = 0.35f - 0.3f * std::min(1.0f, fuzzEnv * 8.0f); // bias moves with level
                float y = fastTanh(x * gain + bias) - fastTanh(bias);
                y = dc.process(y);
                y = mid.process(gbwLp.process(y));
                return toneLp.process(y) * 0.3f * out;
            }
            default: return x;
        }
    }

private:
    double fs = 192000;
    bool configured = false;
    int type = PD_Off;
    float drive = 5, tone = 5, level = 0;
    float gain = 1, out = 1, fuzzEnv = 0, fuzzAtt = 0, fuzzRel = 0;
    OnePole hp, clipHp, toneLp, gbwLp, dc, preLp;
    Biquad mid;
};
} // namespace sa
