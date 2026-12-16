#include "FieldEngine.h"

namespace fr
{
void FieldEngine::Reverb::prepare (float sr)
{
    static const int combLen[4] = { 1116, 1188, 1277, 1356 }, apLen[2] = { 556, 441 };
    const float k = sr / 44100.f;
    for (int c = 0; c < 2; ++c)
    {
        for (int i = 0; i < 4; ++i)
        {
            comb[c][i].buf.assign ((size_t) std::max (8, (int) ((float) (combLen[i] + c * 23) * k)), 0.f);
            comb[c][i].pos = 0; comb[c][i].lp = 0.f;
        }
        for (int i = 0; i < 2; ++i) { ap[c][i].buf.assign ((size_t) std::max (8, (int) ((float) (apLen[i] + c * 11) * k)), 0.f); ap[c][i].pos = 0; }
    }
}

void FieldEngine::Reverb::process (float inL, float inR, float& outL, float& outR)
{
    const float in[2] = { inL * 0.2f, inR * 0.2f };
    float out[2];
    for (int c = 0; c < 2; ++c)
    {
        float acc = 0.f;
        for (int i = 0; i < 4; ++i)
        {
            auto& cb = comb[c][i];
            const float y = cb.buf[(size_t) cb.pos];
            cb.lp += (y - cb.lp) * (1.f - damp);
            cb.buf[(size_t) cb.pos] = in[c] + cb.lp * feedback;
            if (++cb.pos >= (int) cb.buf.size()) cb.pos = 0;
            acc += y;
        }
        for (int i = 0; i < 2; ++i)
        {
            auto& a = ap[c][i];
            const float bufOut = a.buf[(size_t) a.pos];
            a.buf[(size_t) a.pos] = acc + bufOut * 0.5f;
            acc = bufOut - acc;
            if (++a.pos >= (int) a.buf.size()) a.pos = 0;
        }
        out[c] = acc;
    }
    outL = out[0]; outR = out[1];
}

FieldEngine::FieldEngine()
{
    for (auto& l : layerLevel) l.store (0.f);
    for (int i = 0; i < kNumParams; ++i) p[i] = paramTable()[i].defV;
}

void FieldEngine::prepare (double sampleRate)
{
    sr = (float) sampleRate;
    smoothA = 1.f - std::exp (-1.f / (0.05f * sr));
    rain.prepare (sr); street.prepare (sr); room.prepare (sr); crowd.prepare (sr);
    reverb.prepare (sr);
    movementNoise.set (0.07f, sr);
    for (int c = 0; c < 2; ++c) toneLp[c].setCutoff (800.f, sr);
    reset ((uint32_t) std::max (1, (int) p[p_seed]));
    snapLayers = true;
}

void FieldEngine::reset (uint32_t seed)
{
    lastSeed = (int) seed;
    rng.seed (seed * 7919u + 13u);
    rain.reset (seed * 4u + 1u); street.reset (seed * 4u + 2u); room.reset (seed * 4u + 3u); crowd.reset (seed * 4u + 4u);
    reverb.prepare (sr);
    movementNoise.reset();
    for (int c = 0; c < 2; ++c)
    {
        for (int k = 0; k < 2; ++k) muffleLp[c][k].reset();
        toneLp[c].reset(); hp[c].reset(); lp[c].reset();
    }
    for (int i = 0; i < 4; ++i) { levelSmooth[i] = 0.f; gLayer[i] = p[p_rain + i]; }
    lastLow = lastHigh = lastMuffle = -1.f;
}

void FieldEngine::setParams (const float* v)
{
    for (int i = 0; i < kNumParams; ++i) p[i] = clampf (v[i], paramTable()[i].minV, paramTable()[i].maxV);
    if ((int) p[p_seed] != lastSeed) reset ((uint32_t) p[p_seed]);
    if (snapLayers) { for (int i = 0; i < 4; ++i) gLayer[i] = p[p_rain + i]; snapLayers = false; }
    rain.set (p[p_rainIntensity], (int) (p[p_rainSurface] + 0.5f), p[p_rainDistance], p[p_thunder]);
    street.set (p[p_trafficDensity], p[p_trafficDistance], p[p_horns]);
    room.set ((int) (p[p_humFreq] + 0.5f), p[p_hum], p[p_aircon], p[p_creaks]);
    crowd.set (p[p_crowdDensity], p[p_crowdDistance], p[p_crowdPitch], p[p_crowdSwell]);
    if (p[p_lowcut] != lastLow) { for (auto& f : hp) f.setHighPass (sr, p[p_lowcut]); lastLow = p[p_lowcut]; }
    if (p[p_highcut] != lastHigh) { for (auto& f : lp) f.setLowPass (sr, p[p_highcut]); lastHigh = p[p_highcut]; }
    if (p[p_muffle] != lastMuffle)
    {
        const float fc = 18000.f * std::pow (500.f / 18000.f, p[p_muffle]);
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 2; ++k) muffleLp[c][k].setCutoff (fc, sr);
        lastMuffle = p[p_muffle];
    }
}

void FieldEngine::process (float* L, float* R, int n)
{
    const float outG = dbToGain (p[p_output]);
    const float tiltLo = dbToGain (-6.f * p[p_tone]), tiltHi = dbToGain (6.f * p[p_tone]);
    const float space = p[p_space], movement = p[p_movement], muffle = p[p_muffle], width = p[p_width];
    float sumSq[4] = { 0, 0, 0, 0 }, peak = 0.f;

    for (int i = 0; i < n; ++i)
    {
        for (int k = 0; k < 4; ++k) gLayer[k] += (p[p_rain + k] - gLayer[k]) * smoothA;
        float rl, rr, sl, sr_, ol, orr, cl, cr;
        rain.tick (rl, rr); street.tick (sl, sr_); room.tick (ol, orr); crowd.tick (cl, cr);
        rl *= gLayer[0]; rr *= gLayer[0]; sl *= gLayer[1]; sr_ *= gLayer[1];
        ol *= gLayer[2]; orr *= gLayer[2]; cl *= gLayer[3]; cr *= gLayer[3];
        sumSq[0] += rl * rl + rr * rr; sumSq[1] += sl * sl + sr_ * sr_; sumSq[2] += ol * ol + orr * orr; sumSq[3] += cl * cl + cr * cr;

        // outdoor layers can be heard through a wall or window; room tone stays inside
        float outL = rl + sl + cl, outR = rr + sr_ + cr;
        if (muffle > 0.f)
        {
            outL = muffleLp[0][1].lp (muffleLp[0][0].lp (outL)) * (1.f - 0.4f * muffle);
            outR = muffleLp[1][1].lp (muffleLp[1][0].lp (outR)) * (1.f - 0.4f * muffle);
        }
        outL += ol; outR += orr;

        // slow gusts of overall level
        const float mv = clampf (1.f + movement * 0.35f * movementNoise.process (rng), 0.3f, 1.8f);
        outL *= mv; outR *= mv;

        if (space > 0.f)
        {
            float wl, wr; reverb.process (outL, outR, wl, wr);
            outL = outL * (1.f - 0.3f * space) + wl * space * 1.6f;
            outR = outR * (1.f - 0.3f * space) + wr * space * 1.6f;
        }
        // tone tilt around 800 Hz
        const float lowL = toneLp[0].lp (outL), lowR = toneLp[1].lp (outR);
        outL = lowL * tiltLo + (outL - lowL) * tiltHi; outR = lowR * tiltLo + (outR - lowR) * tiltHi;
        outL = lp[0].process (hp[0].process (outL)); outR = lp[1].process (hp[1].process (outR));
        const float m = 0.5f * (outL + outR), s = 0.5f * (outL - outR) * width;
        outL = (m + s) * outG; outR = (m - s) * outG;
        // safety: soft ceiling at about -0.4 dBFS
        auto soft = [] (float x) { const float a = std::fabs (x); if (a <= 0.8f) return x; const float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f); return x < 0.f ? -y : y; };
        outL = soft (outL); outR = soft (outR);
        L[i] = outL; R[i] = outR;
        peak = std::max (peak, std::max (std::fabs (outL), std::fabs (outR)));
    }
    if (n > 0)
        for (int k = 0; k < 4; ++k)
        {
            const float rms = std::sqrt (sumSq[k] / (2.f * (float) n));
            levelSmooth[k] += (rms - levelSmooth[k]) * 0.4f;
            layerLevel[k].store (levelSmooth[k]);
        }
    masterLevel.store (peak);
}
} // namespace fr
