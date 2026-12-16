#pragma once
// The four procedural ambience layers. Everything is synthesised from noise and
// simple oscillators; random events come from a seeded generator so a scene repeats.
#include "Dsp.h"

namespace fr
{
// ------------------------------------------------------------------ rain
class RainLayer
{
public:
    void prepare (float rate) { sr = rate; gust.set (0.25f, sr); thunderMod.set (6.f, sr); }
    void reset (uint32_t seed)
    {
        rng.seed (seed);
        for (auto& d : drops) d.on = false;
        for (auto& t : rumbles) t.on = false;
        for (int c = 0; c < 2; ++c) { hpf[c].reset(); bp[c].reset(); lpWash[c].reset(); washHp[c].reset(); pink[c].reset(); brown[c].reset(); rumbleLp[c].reset(); distLp[c][0].reset(); distLp[c][1].reset(); }
        gust.reset(); thunderMod.reset(); lastSurface = -1; lastDistance = -1.f;
    }
    void set (float intensity_, int surface_, float distance_, float thunder_)
    {
        intensity = clampf (intensity_, 0.f, 1.f); surface = std::max (0, std::min (3, surface_));
        distance = clampf (distance_, 0.f, 1.f); thunder = clampf (thunder_, 0.f, 1.f);
        if (surface != lastSurface)
        {
            lastSurface = surface;
            const Surf& s = surf[surface];
            for (int c = 0; c < 2; ++c) { bp[c].set (s.center, s.q, sr); hpf[c].setCutoff (s.hpFreq, sr); }
            for (int c = 0; c < 2; ++c) { lpWash[c].setCutoff (s.washFreq, sr); washHp[c].setCutoff (350.f, sr); }
        }
        if (distance != lastDistance)
        {
            lastDistance = distance;
            const float fc = 14000.f * std::pow (1000.f / 14000.f, distance);
            for (int c = 0; c < 2; ++c) for (int k = 0; k < 2; ++k) distLp[c][k].setCutoff (fc, sr);
        }
        rate = 3.f + 220.f * std::pow (intensity, 1.3f);
        rumbleLp[0].setCutoff (150.f, sr); rumbleLp[1].setCutoff (150.f, sr);
    }
    void tick (float& oL, float& oR)
    {
        const Surf& s = surf[surface];
        const float gm = 1.f + 0.1f * gust.process (rng);
        const float bedLevel = 1.2f * std::pow (intensity, 1.4f) * s.bedGain * gm;
        float out[2];
        for (int c = 0; c < 2; ++c)
        {
            const float w = rng.bi();
            float bed = bp[c].process (hpf[c].hp (w)) * bedLevel;
            bed += lpWash[c].lp (washHp[c].hp (rng.bi())) * 0.5f * intensity * s.washGain;
            out[c] = bed;
        }
        // drops
        if (rng.uni() < rate / sr) spawnDrop();
        for (auto& d : drops)
        {
            if (! d.on) continue;
            float v = std::sin (d.ph) * d.env;
            if (d.click > 0) { v += rng.bi() * d.env * 0.8f; --d.click; }
            v *= d.amp;
            out[0] += v * d.gl; out[1] += v * d.gr;
            d.ph += d.inc; d.inc *= d.incMul; if (d.ph > kTwoPi) d.ph -= kTwoPi;
            d.env *= d.dec; if (d.env < 0.003f) d.on = false;
        }
        // thunder
        if (thunder > 0.f && rng.uni() < thunder * 0.05f / sr) spawnRumble();
        const float tm = clampf (0.7f + 0.3f * thunderMod.process (rng), 0.15f, 1.3f);
        for (int c = 0; c < 2; ++c) rumbleN[c] = rumbleLp[c].lp (brown[c].process (rng.bi())) * 6.f;
        for (auto& t : rumbles)
        {
            if (! t.on) continue;
            const float e = t.age < t.att ? (t.age / t.att) * (t.age / t.att) : std::exp (-(t.age - t.att) / t.tau);
            out[0] += rumbleN[0] * e * tm * t.amp; out[1] += rumbleN[1] * e * tm * t.amp;
            t.age += 1.f / sr; if (t.age > t.att + t.tau * 7.f) t.on = false;
        }
        const float dg = 1.f - 0.55f * distance;
        for (int c = 0; c < 2; ++c) out[c] = distLp[c][1].lp (distLp[c][0].lp (out[c])) * dg;
        oL = out[0]; oR = out[1];
    }

private:
    struct Surf { float center, q, hpFreq, washFreq, washGain, bedGain, fLo, fHi, decayMs; bool rising; };
    // Window, Roof, Leaves, Puddle
    static constexpr Surf surf[4] = {
        { 4200.f, 0.6f,  700.f, 1800.f, 0.9f, 0.9f, 2500.f, 7000.f,  5.f, false },
        { 2600.f, 0.9f,  500.f, 1200.f, 1.0f, 1.1f,  900.f, 2600.f,  9.f, false },
        { 6200.f, 0.5f, 1500.f, 2500.f, 0.7f, 0.8f, 3500.f, 9000.f,  3.f, false },
        { 1800.f, 0.8f,  300.f,  900.f, 1.1f, 0.9f,  500.f, 1600.f, 16.f, true  } };
    struct Drop { bool on = false; float ph = 0, inc = 0, incMul = 1, env = 0, dec = 0, amp = 0, gl = .7f, gr = .7f; int click = 0; };
    struct Rumble { bool on = false; float age = 0, att = 1, tau = 1, amp = 0; };

    void spawnDrop()
    {
        for (auto& d : drops)
        {
            if (d.on) continue;
            const Surf& s = surf[surface];
            const float f = s.fLo * std::pow (s.fHi / s.fLo, rng.uni());
            const float ms = s.decayMs * rng.range (0.6f, 1.5f);
            d.on = true; d.ph = 0.f; d.inc = kTwoPi * f / sr; d.env = 1.f;
            d.dec = std::exp (-1.f / (sr * ms * 0.001f * 0.35f));
            d.incMul = s.rising ? std::pow (1.6f, 1.f / (sr * ms * 0.001f)) : 1.f;
            d.amp = std::min (0.55f, 0.04f + rng.expo (0.12f));
            d.click = (int) (0.0005f * sr);
            equalPowerPan (rng.uni(), d.gl, d.gr);
            return;
        }
    }
    void spawnRumble()
    {
        for (auto& t : rumbles)
        {
            if (t.on) continue;
            t.on = true; t.age = 0.f; t.att = rng.range (0.3f, 1.1f); t.tau = rng.range (0.8f, 1.8f);
            t.amp = (0.35f + 0.65f * thunder) * rng.range (0.6f, 1.f);
            return;
        }
    }

    float sr = 44100.f, intensity = 0.5f, distance = 0.f, thunder = 0.f, rate = 50.f, lastDistance = -1.f;
    int surface = 0, lastSurface = -1;
    Rng rng;
    OnePole hpf[2], lpWash[2], washHp[2], rumbleLp[2], distLp[2][2];
    Svf bp[2];
    PinkNoise pink[2];
    BrownNoise brown[2];
    SlowNoise gust, thunderMod;
    float rumbleN[2] = { 0.f, 0.f };
    Drop drops[64];
    Rumble rumbles[2];
};

// ------------------------------------------------------------------ street
class StreetLayer
{
public:
    void prepare (float rate) { sr = rate; gust.set (0.18f, sr); }
    void reset (uint32_t seed)
    {
        rng.seed (seed);
        for (auto& c : cars) { c.on = false; c.bp.reset(); c.eng.reset(); }
        for (auto& h : horns) h.on = false;
        for (int c = 0; c < 2; ++c) { brown[c].reset(); rumbleLp[c].reset(); pink[c].reset(); washBp[c].reset(); distLp[c][0].reset(); distLp[c][1].reset(); }
        gust.reset(); lastDistance = -1.f;
    }
    void set (float density_, float distance_, float horns_)
    {
        density = clampf (density_, 0.f, 1.f); distance = clampf (distance_, 0.f, 1.f); hornAmt = clampf (horns_, 0.f, 1.f);
        if (distance != lastDistance)
        {
            lastDistance = distance;
            const float fc = 9000.f * std::pow (450.f / 9000.f, distance);
            for (int c = 0; c < 2; ++c) for (int k = 0; k < 2; ++k) distLp[c][k].setCutoff (fc, sr);
            for (int c = 0; c < 2; ++c) { rumbleLp[c].setCutoff (320.f, sr); washBp[c].set (900.f, 0.5f, sr); }
        }
    }
    void tick (float& oL, float& oR)
    {
        float out[2];
        const float gm = 1.f + 0.25f * gust.process (rng);
        for (int c = 0; c < 2; ++c)
        {
            float v = rumbleLp[c].lp (brown[c].process (rng.bi())) * 3.5f;
            v += washBp[c].process (pink[c].process (rng.bi())) * 0.35f;
            out[c] = v * (0.12f + 0.4f * density) * gm;
        }
        if (rng.uni() < (0.04f + 0.5f * density) / sr) spawnCar();
        if (hornAmt > 0.f && rng.uni() < hornAmt * 0.1f * (0.3f + density) / sr) spawnHorn();
        for (auto& c : cars)
        {
            if (! c.on) continue;
            const float x = c.t / c.dur;
            const float sn = std::sin (kPi * x), env = sn * sn;
            const float sm = x * x * (3.f - 2.f * x);
            const float ratio = lerpf (1.08f, 0.86f, sm);
            if ((c.ctl++ & 15) == 0) c.bp.set (c.f0 * ratio, 1.1f, sr);
            const float tyre = c.bp.process (rng.bi());
            c.ph += c.engF * ratio / sr; if (c.ph >= 1.f) c.ph -= 1.f;
            const float eng = c.eng.lp (2.f * c.ph - 1.f);
            const float v = (tyre * 1.1f + eng * 1.2f) * env * c.amp;
            float gl, gr; equalPowerPan (lerpf (c.p0, c.p1, sm), gl, gr);
            out[0] += v * gl; out[1] += v * gr;
            c.t += 1.f / sr; if (c.t >= c.dur) c.on = false;
        }
        for (auto& h : horns)
        {
            if (! h.on) continue;
            const float e = std::min (h.t / 0.015f, 1.f) * std::min ((h.dur - h.t) / 0.08f, 1.f);
            h.p1 += h.f / sr; h.p2 += h.f * h.ratio / sr;
            if (h.p1 >= 1.f) h.p1 -= 1.f;
            if (h.p2 >= 1.f) h.p2 -= 1.f;
            float v = (2.f * h.p1 - 1.f) + (2.f * h.p2 - 1.f);
            v = h.lp2.lp (h.lp1.lp (v)) * e * h.amp;
            out[0] += v * h.gl; out[1] += v * h.gr;
            h.t += 1.f / sr; if (h.t >= h.dur) h.on = false;
        }
        const float dg = 1.f - 0.55f * distance;
        for (int c = 0; c < 2; ++c) out[c] = distLp[c][1].lp (distLp[c][0].lp (out[c])) * dg;
        oL = out[0]; oR = out[1];
    }

private:
    struct Car { bool on = false; float t = 0, dur = 4, f0 = 900, p0 = 0, p1 = 1, amp = 0, engF = 80, ph = 0; int ctl = 0; Svf bp; OnePole eng; };
    struct Horn { bool on = false; float t = 0, dur = .5f, f = 400, ratio = 1.25f, amp = 0, gl = .7f, gr = .7f, p1 = 0, p2 = 0; OnePole lp1, lp2; };

    void spawnCar()
    {
        for (auto& c : cars)
        {
            if (c.on) continue;
            c.on = true; c.t = 0.f; c.dur = rng.range (3.f, 8.f); c.f0 = rng.range (500.f, 1500.f);
            const bool ltr = rng.uni() < 0.5f;
            c.p0 = ltr ? rng.range (0.f, 0.15f) : rng.range (0.85f, 1.f); c.p1 = 1.f - c.p0;
            c.amp = 0.12f + 0.3f * rng.uni() * rng.uni();
            c.engF = rng.range (45.f, 110.f); c.ph = rng.uni(); c.ctl = 0;
            c.eng.setCutoff (320.f, sr); c.bp.reset(); c.eng.reset();
            return;
        }
    }
    void spawnHorn()
    {
        for (auto& h : horns)
        {
            if (h.on) continue;
            h.on = true; h.t = 0.f; h.dur = rng.range (0.25f, 1.1f); h.f = rng.range (330.f, 520.f);
            h.ratio = rng.uni() < 0.5f ? 1.25f : 1.5f; h.p1 = rng.uni(); h.p2 = rng.uni();
            h.amp = 0.07f * (1.f - 0.7f * distance); equalPowerPan (rng.uni(), h.gl, h.gr);
            h.lp1.setCutoff (1800.f, sr); h.lp2.setCutoff (1800.f, sr); h.lp1.reset(); h.lp2.reset();
            return;
        }
    }

    float sr = 44100.f, density = 0.5f, distance = 0.4f, hornAmt = 0.f, lastDistance = -1.f;
    Rng rng;
    BrownNoise brown[2]; PinkNoise pink[2];
    OnePole rumbleLp[2], distLp[2][2];
    Svf washBp[2];
    SlowNoise gust;
    Car cars[8];
    Horn horns[3];
};

// ------------------------------------------------------------------ room tone
class RoomLayer
{
public:
    void prepare (float rate) { sr = rate; breath.set (0.12f, sr); flutter.set (0.5f, sr); }
    void reset (uint32_t seed)
    {
        rng.seed (seed);
        for (auto& c : creaks) c.on = false;
        for (auto& t : ticks) t.on = false;
        for (int c = 0; c < 2; ++c) { pink[c].reset(); acBp[c].reset(); acLp[c].reset(); floorLp[c].reset(); }
        for (int k = 0; k < 5; ++k) humPh[k] = rng.uni();
        breath.reset(); flutter.reset(); tickBp.reset();
    }
    void set (int humFreq_, float hum_, float aircon_, float creaks_)
    {
        humHz = humFreq_ == 1 ? 60.f : 50.f; hum = clampf (hum_, 0.f, 1.f);
        aircon = clampf (aircon_, 0.f, 1.f); creakAmt = clampf (creaks_, 0.f, 1.f);
        for (int c = 0; c < 2; ++c) { acBp[c].set (260.f, 0.6f, sr); acLp[c].setCutoff (2600.f, sr); floorLp[c].setCutoff (5000.f, sr); }
        tickBp.set (1400.f, 1.5f, sr);
    }
    void tick (float& oL, float& oR)
    {
        static const float amps[5] = { 1.f, 0.45f, 0.3f, 0.2f, 0.1f };
        float h = 0.f;
        const float fl = 1.f + 0.03f * flutter.process (rng);
        for (int k = 0; k < 5; ++k)
        {
            humPh[k] += (double) (humHz * (float) (k + 1)) / (double) sr;
            if (humPh[k] >= 1.0) humPh[k] -= 1.0;
            h += amps[k] * std::sin ((float) (humPh[k] * 6.283185307179586));
        }
        h *= 0.045f * hum * fl;
        const float br = clampf (0.8f + 0.2f * breath.process (rng), 0.2f, 1.4f);
        float out[2];
        for (int c = 0; c < 2; ++c)
        {
            const float p = pink[c].process (rng.bi());
            float ac = acBp[c].process (p) * 1.4f + acLp[c].lp (p) * 0.5f;
            ac *= aircon * br * 0.9f;
            out[c] = h + ac + floorLp[c].lp (p) * 0.05f;
        }
        if (creakAmt > 0.f)
        {
            if (rng.uni() < creakAmt * 0.25f / sr) spawnCreak();
            if (rng.uni() < creakAmt * 0.5f / sr) spawnTick();
        }
        for (auto& c : creaks)
        {
            if (! c.on) continue;
            const float x = c.t / c.dur, env = std::sin (kPi * x);
            if ((c.ctl++ & 15) == 0) c.bp.set (lerpf (c.f0, c.f1, x), 9.f, sr);
            c.saw += c.rate / sr; if (c.saw >= 1.f) c.saw -= 1.f;
            const float g = c.saw < 0.25f ? rng.bi() : 0.f;
            const float v = c.bp.process (g) * env * c.amp * 3.f;
            out[0] += v * c.gl; out[1] += v * c.gr;
            c.t += 1.f / sr; if (c.t >= c.dur) c.on = false;
        }
        for (auto& t : ticks)
        {
            if (! t.on) continue;
            const float v = tickBp.process (rng.bi() * t.env) * t.amp;
            out[0] += v * t.gl; out[1] += v * t.gr;
            t.env *= t.dec; if (t.env < 0.01f) t.on = false;
        }
        oL = out[0] * 1.6f; oR = out[1] * 1.6f;
    }

private:
    struct Creak { bool on = false; float t = 0, dur = .2f, f0 = 400, f1 = 500, amp = 0, gl = .7f, gr = .7f, saw = 0, rate = 50; int ctl = 0; Svf bp; };
    struct Tick { bool on = false; float env = 0, dec = .99f, amp = 0, gl = .7f, gr = .7f; };

    void spawnCreak()
    {
        for (auto& c : creaks)
        {
            if (c.on) continue;
            c.on = true; c.t = 0.f; c.dur = rng.range (0.08f, 0.6f); c.f0 = rng.range (250.f, 900.f);
            c.f1 = c.f0 * rng.range (0.6f, 1.6f); c.rate = rng.range (25.f, 90.f); c.saw = 0.f; c.ctl = 0;
            c.amp = rng.range (0.2f, 0.6f); equalPowerPan (rng.uni(), c.gl, c.gr); c.bp.reset();
            return;
        }
    }
    void spawnTick()
    {
        for (auto& t : ticks)
        {
            if (t.on) continue;
            t.on = true; t.env = 1.f; t.dec = std::exp (-1.f / (sr * 0.0015f)); t.amp = rng.range (0.1f, 0.4f);
            equalPowerPan (rng.uni(), t.gl, t.gr);
            return;
        }
    }

    float sr = 44100.f, humHz = 50.f, hum = 0.5f, aircon = 0.4f, creakAmt = 0.2f;
    Rng rng;
    double humPh[5] = { 0, 0, 0, 0, 0 };
    PinkNoise pink[2];
    Svf acBp[2], tickBp;
    OnePole acLp[2], floorLp[2];
    SlowNoise breath, flutter;
    Creak creaks[3];
    Tick ticks[4];
};

// ------------------------------------------------------------------ crowd
class CrowdLayer
{
public:
    static constexpr int kVoices = 24;
    void prepare (float rate) { sr = rate; swellNoise.set (0.2f, sr); }
    void reset (uint32_t seed)
    {
        rng.seed (seed);
        for (int i = 0; i < kVoices; ++i) initVoice (voices[i]);
        for (int c = 0; c < 2; ++c) { pink[c].reset(); murBp[c].reset(); distLp[c][0].reset(); distLp[c][1].reset(); }
        swellNoise.reset(); lastDistance = -1.f;
    }
    void set (float density_, float distance_, float pitch_, float swell_)
    {
        density = clampf (density_, 0.f, 1.f); distance = clampf (distance_, 0.f, 1.f);
        pitch = clampf (pitch_, 0.f, 1.f); swell = clampf (swell_, 0.f, 1.f);
        if (distance != lastDistance)
        {
            lastDistance = distance;
            const float fc = 7000.f * std::pow (700.f / 7000.f, distance);
            for (int c = 0; c < 2; ++c) { for (int k = 0; k < 2; ++k) distLp[c][k].setCutoff (fc, sr); murBp[c].set (750.f, 0.7f, sr); }
        }
    }
    void tick (float& oL, float& oR)
    {
        const float count = density * (float) kVoices;
        float l = 0.f, r = 0.f;
        for (int i = 0; i < kVoices; ++i)
        {
            Voice& v = voices[i];
            const float gt = clampf (count - (float) i, 0.f, 1.f);
            v.gate += (gt - v.gate) * 0.0005f * (44100.f / sr);
            if (v.gate < 0.0005f && gt == 0.f) continue;
            const float s = voiceTick (v);
            l += s * v.gl * v.gate; r += s * v.gr * v.gate;
        }
        const float sw = clampf (1.f + swell * 0.9f * swellNoise.process (rng), 0.25f, 2.2f);
        const float norm = 0.8f * sw;
        float out[2] = { l * norm, r * norm };
        for (int c = 0; c < 2; ++c)
        {
            const float mur = murBp[c].process (pink[c].process (rng.bi())) * 0.15f * std::sqrt (density) * sw;
            out[c] += mur;
            out[c] = distLp[c][1].lp (distLp[c][0].lp (out[c])) * (1.f - 0.5f * distance);
        }
        oL = out[0]; oR = out[1];
    }

private:
    struct Voice
    {
        float ph = 0, f0 = 150, f0T = 150, base = 150, env = 0, envT = 0, amp = 0.7f, gl = .7f, gr = .7f, gate = 0, vt = 1;
        float form[3] = { 500, 1500, 2500 }, formT[3] = { 500, 1500, 2500 };
        int timer = 1, burstLeft = 0, ctl = 0; bool pausing = true;
        Svf bp[3];
    };
    static constexpr float vowels[7][3] = { { 800, 1200, 2500 }, { 500, 1900, 2600 }, { 300, 2300, 3000 }, { 500, 900, 2400 },
                                            { 350, 700, 2400 }, { 700, 1700, 2500 }, { 500, 1400, 2400 } };

    void initVoice (Voice& v)
    {
        v = Voice();
        v.vt = rng.range (0.88f, 1.15f); v.amp = rng.range (0.5f, 1.f);
        equalPowerPan (rng.uni(), v.gl, v.gr);
        v.base = rng.range (0.8f, 1.3f);               // per-voice multiplier, scaled by 'pitch' on use
        v.ph = rng.uni(); v.timer = 1 + (int) (rng.uni() * sr * 1.5f); v.burstLeft = rng.index (6);
        v.pausing = false; v.ctl = rng.index (16);
        for (int k = 0; k < 3; ++k) { v.form[k] = v.formT[k] = vowels[0][k] * v.vt; v.bp[k].reset(); }
        v.f0 = v.f0T = 150.f * v.base;
    }
    void nextSegment (Voice& v)
    {
        if (v.burstLeft <= 0)
        {
            if (! v.pausing)   // a phrase just ended: pause before the next one
            {
                v.pausing = true; v.envT = 0.f; v.timer = (int) ((0.25f + rng.expo (0.9f)) * sr);
                return;
            }
            v.pausing = false; v.burstLeft = 2 + rng.index (7);
        }
        const float baseHz = lerpf (95.f, 235.f, pitch) * v.base;
        const int vi = rng.index (7);
        for (int k = 0; k < 3; ++k) v.formT[k] = vowels[vi][k] * v.vt;
        v.f0T = baseHz * rng.range (0.85f, 1.2f);
        v.envT = rng.range (0.35f, 1.f);
        v.timer = (int) (rng.range (0.09f, 0.24f) * sr);
        --v.burstLeft;
    }
    float voiceTick (Voice& v)
    {
        if (--v.timer <= 0) nextSegment (v);
        v.env += (v.envT - v.env) * (1.f - std::exp (-1.f / (0.015f * sr)));
        const float fa = 1.f - std::exp (-1.f / (0.03f * sr));
        for (int k = 0; k < 3; ++k) v.form[k] += (v.formT[k] - v.form[k]) * fa;
        v.f0 += (v.f0T - v.f0) * fa;
        if ((v.ctl++ & 15) == 0)
            for (int k = 0; k < 3; ++k) v.bp[k].set (v.form[k], k == 0 ? 6.f : 9.f, sr);
        v.ph += v.f0 / sr; if (v.ph >= 1.f) v.ph -= 1.f;
        const float src = (1.f - 2.f * v.ph) * 0.6f + rng.bi() * 0.25f;
        const float o = v.bp[0].process (src) + 0.7f * v.bp[1].process (src) + 0.35f * v.bp[2].process (src);
        return o * v.env * v.amp;
    }

    float sr = 44100.f, density = 0.5f, distance = 0.4f, pitch = 0.5f, swell = 0.3f, lastDistance = -1.f;
    Rng rng;
    Voice voices[kVoices];
    PinkNoise pink[2];
    Svf murBp[2];
    OnePole distLp[2][2];
    SlowNoise swellNoise;
};
} // namespace fr
