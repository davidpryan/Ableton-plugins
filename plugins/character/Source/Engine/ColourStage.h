// Colour stage: one analog unit (tape, tube, console, inflator or destroy) from the shared analog
// library, placed before or after Character's bands. Runs at the oversampled rate.
#pragma once
#include "analog/Console.h"
#include "analog/Destroy.h"
#include "analog/Inflator.h"
#include "analog/TapeMachine.h"
#include "analog/Tube.h"
#include "Params.h"

namespace ch
{
struct ColourParams
{
    int type = CT_Off;
    bool pre = false;
    float driveDb = 0, mix = 1, trimDb = 0;
    analog::TapeMachine::Params tape;
    analog::TubeUnit::Params tube;
    analog::ConsoleUnit::Params console;
    analog::Inflator::Params inflator;
    analog::Destroyer::Params destroy;
};

class ColourStage
{
public:
    // baseRate: host rate; factor: oversampling factor
    void prepare(double baseRate, int factor)
    {
        base = baseRate; fac = factor; rate = baseRate * factor;
        tape.prepare(base, fac);
        tube.prepare(rate);
        console.prepare(rate);
        inflator.prepare(rate);
        destroy.prepare(rate, base);
        fadeStep = (float) (1.0 / (0.006 * rate));
        smooth = (float) std::exp(-1.0 / (0.015 * base));
        active = target = cfg.type; activePre = cfg.pre;
        fade = 1.0f;
        sDrive = analog::dbToGain(cfg.driveDb); sMix = cfg.mix; sTrim = analog::dbToGain(cfg.trimDb);
        applyUnitParams();
        reset();
    }
    void reset()
    {
        tape.reset(); tube.reset(); console.reset(); inflator.reset(); destroy.reset();
    }

    void setParams(const ColourParams& p)
    {
        cfg = p;
        target = p.type;
        applyUnitParams();
    }

    // latency in base-rate samples of the unit currently running
    int latency() const { return active == CT_Tape ? tape.latencySamples() : 0; }
    // latency of the unit that will be running once a pending switch completes
    int targetLatency() const { return target == CT_Tape ? tape.latencySamples() : 0; }
    bool runsPre() const { return activePre; }
    bool idle() const { return active == CT_Off && target == CT_Off && fade >= 1.0f; }

    // once per base-rate sample: parameter smoothing
    inline void tick()
    {
        const float k = smooth;
        const float d = analog::dbToGain(cfg.driveDb), t = analog::dbToGain(cfg.trimDb);
        sDrive = d + k * (sDrive - d);
        sMix = cfg.mix + k * (sMix - cfg.mix);
        sTrim = t + k * (sTrim - t);
    }

    // once per oversampled sample, at the stage's position (pre or post)
    inline void process(float& l, float& r, bool mono)
    {
        // a change of unit or position fades the unit out, switches, and fades it back in
        const bool switching = target != active || cfg.pre != activePre;
        if (switching)
        {
            // a switch that changes the latency fades the whole output, not just the unit, so the
            // jump in delay happens in silence
            if ((target == CT_Tape) != (active == CT_Tape)) wholeFade = true;
            fade -= fadeStep;
            if (fade <= 0.0f)
            {
                fade = 0.0f;
                active = target; activePre = cfg.pre;
                tube.reset(); console.reset(); inflator.reset(); destroy.reset();
                tape.reset(false);
            }
        }
        else if (fade < 1.0f) { fade = std::min(1.0f, fade + fadeStep); if (fade >= 1.0f) wholeFade = false; }
        else wholeFade = false;

        if (active == CT_Off && !wholeFade && !switching) return;
        const float inL = l, inR = mono ? l : r;
        if (active != CT_Tape) tape.feed(inL, inR);
        float wl = inL, wr = inR;
        const float drive = sDrive;
        switch (active)
        {
            case CT_Tape: tape.process(wl, wr, drive, mono); break;
            case CT_Tube: tube.process(wl, wr, drive, mono); break;
            case CT_Console: console.process(wl, wr, drive, mono); break;
            case CT_Inflator: inflator.process(wl, wr, drive, mono); break;
            case CT_Destroy: destroy.process(wl, wr, drive, mono); break;
            default: break;
        }
        // the tape's own dry signal must be delayed to line up with it
        const float dl = active == CT_Tape ? tape.dryDelayed(0) : inL;
        const float dr = active == CT_Tape ? (mono ? dl : tape.dryDelayed(1)) : inR;
        const float m = sMix * fade;
        float ol = dl + (wl * sTrim - dl) * m;
        float orr = dr + (wr * sTrim - dr) * m;
        if (wholeFade) { ol *= fade; orr *= fade; }
        level = std::max(level, std::abs(wl - dl));
        l = ol; if (!mono) r = orr;
    }

    float takeLevel() { const float v = level; level = 0.0f; return v; }

    // static curve of the selected unit for the display (drive in dB)
    static float preview(const ColourParams& p, float x)
    {
        const float g = analog::dbToGain(p.driveDb);
        switch (p.type)
        {
            case CT_Tape: return analog::TapeMachine::previewCurve(p.tape.machine, x * g) / std::sqrt(std::max(g, 1.0f)) * (g < 1.0f ? 1.0f / g : 1.0f);
            case CT_Tube:
            {
                const float bias = -1.5f * std::pow(2.0f, -p.tube.bias);
                const auto& t = analog::TriodeTable::get(p.tube.model == analog::TubeUnit::Line12AT7 ? analog::TriodeType::T12AT7 : analog::TriodeType::T12AX7);
                const float sw = 0.8f * g;
                return t.shape(x * sw, bias) / sw * (g > 1.0f ? std::sqrt(g) : 1.0f);
            }
            case CT_Console: return analog::ConsoleChannel::previewCurve(p.console.model, x * g) / std::max(std::sqrt(g), 1.0e-3f) * (g < 1.0f ? 1.0f / std::sqrt(g) : 1.0f);
            case CT_Inflator: return analog::inflate(x * g, p.inflator.effect, p.inflator.curve, p.inflator.clip) / g;
            case CT_Destroy: return analog::Destroyer::previewCurve(p.destroy, x * g) / std::sqrt(std::max(g, 1.0f));
            default: return x;
        }
    }

private:
    void applyUnitParams()
    {
        tape.setParams(cfg.tape);
        tube.setParams(cfg.tube);
        console.setParams(cfg.console);
        inflator.setParams(cfg.inflator);
        destroy.setParams(cfg.destroy);
    }

    ColourParams cfg;
    double base = 48000, rate = 192000;
    int fac = 4, active = CT_Off, target = CT_Off;
    bool activePre = false, wholeFade = false;
    float fade = 1.0f, fadeStep = 0.001f, smooth = 0.99f;
    float sDrive = 1, sMix = 1, sTrim = 1, level = 0;
    analog::TapeMachine tape;
    analog::TubeUnit tube;
    analog::ConsoleUnit console;
    analog::Inflator inflator;
    analog::Destroyer destroy;
};
} // namespace ch
