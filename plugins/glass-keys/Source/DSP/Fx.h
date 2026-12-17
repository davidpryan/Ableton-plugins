// Glass Keys - effects: stereo chorus and ping-pong delay (reverb is juce::Reverb in the processor).
#pragma once
#include "Patch.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace gk
{
class Chorus
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int n = (int) (sr * 0.05) + 8;
        for (auto& b : buf) b.assign ((size_t) n, 0.f);
        w = 0; phase = 0.f; mixSm = 0.f; cleared = true;
    }
    void process (float* L, float* R, int n, float mix, float rate, float depth)
    {
        if (mix <= 0.0001f && mixSm <= 0.0001f)
        {
            // bypassed: clear once so re-enabling doesn't replay stale audio
            if (! cleared) { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); cleared = true; }
            mixSm = 0.f;
            phase += rate * (float) n / (float) sr; phase -= std::floor (phase); return;
        }
        cleared = false;
        const int size = (int) buf[0].size();
        const float mixK = 1.f - std::exp (-1.f / (0.02f * (float) sr));
        const float baseMs = 9.f, depthMs = 1.0f + 5.f * depth;
        for (int i = 0; i < n; ++i)
        {
            buf[0][(size_t) w] = L[i]; buf[1][(size_t) w] = R[i];
            float wl = 0.f, wr = 0.f;
            for (int v = 0; v < 2; ++v)
            {
                const float ph = phase + (v == 0 ? 0.f : 0.5f);
                const float l1 = std::sin (6.2831853f * ph), l2 = std::sin (6.2831853f * (ph + 0.25f));
                const float dl = (baseMs + depthMs * l1) * 0.001f * (float) sr;
                const float dr = (baseMs + depthMs * l2) * 0.001f * (float) sr;
                wl += read (0, dl, size) * 0.5f; wr += read (1, dr, size) * 0.5f;
            }
            mixSm += (mix - mixSm) * mixK;   // smoothed: no zipper noise when Mix is automated
            const float m = mixSm;
            L[i] = L[i] * (1.f - 0.35f * m) + wl * m * 0.9f;
            R[i] = R[i] * (1.f - 0.35f * m) + wr * m * 0.9f;
            if (++w >= size) w = 0;
            phase += rate / (float) sr; if (phase >= 1.f) phase -= 1.f;
        }
    }
private:
    float read (int ch, float delay, int size) const
    {
        float rp = (float) w - delay; while (rp < 0.f) rp += (float) size;
        int i0 = (int) rp; const float f = rp - (float) i0; if (i0 >= size) i0 -= size;
        const int i1 = (i0 + 1 >= size) ? 0 : i0 + 1;
        return buf[ch][(size_t) i0] * (1.f - f) + buf[ch][(size_t) i1] * f;
    }
    double sr = 44100;
    std::vector<float> buf[2];
    int w = 0; float phase = 0.f, mixSm = 0.f;
    bool cleared = true;
};

class PingPongDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int n = (int) (sr * 1.2) + 8;
        for (auto& b : buf) b.assign ((size_t) n, 0.f);
        w = 0; lpL = lpR = 0.f; time = -1.f; mixSm = 0.f; peakTail = 0.f; cleared = true;
    }
    void process (float* L, float* R, int n, float mix, float timeSec, float fb)
    {
        if (mix <= 0.0001f && mixSm <= 0.0001f && peakTail < 1e-5f)
        {
            // idle: clear the (1.2 s) buffer once, not on every block
            if (! cleared) { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); lpL = lpR = 0.f; cleared = true; }
            mixSm = 0.f;
            return;
        }
        cleared = false;
        const int size = (int) buf[0].size();
        const float mixK = 1.f - std::exp (-1.f / (0.02f * (float) sr));
        if (time < 0.f) time = timeSec;
        const float lp = 0.55f;
        float pk = 0.f;
        for (int i = 0; i < n; ++i)
        {
            time += (timeSec - time) * 0.0005f;
            float rp = (float) w - time * (float) sr; while (rp < 0.f) rp += (float) size;
            int i0 = (int) rp; const float f = rp - (float) i0; if (i0 >= size) i0 -= size;
            const int i1 = (i0 + 1 >= size) ? 0 : i0 + 1;
            const float dl = buf[0][(size_t) i0] * (1.f - f) + buf[0][(size_t) i1] * f;
            const float dr = buf[1][(size_t) i0] * (1.f - f) + buf[1][(size_t) i1] * f;
            lpL += lp * (dl - lpL); lpR += lp * (dr - lpR);
            // ping-pong: input feeds left, feedback crosses channels
            const float mono = 0.5f * (L[i] + R[i]);
            buf[0][(size_t) w] = mono + lpR * fb;
            buf[1][(size_t) w] = lpL * fb;
            mixSm += (mix - mixSm) * mixK;
            L[i] += dl * mixSm; R[i] += dr * mixSm;
            pk = std::max (pk, std::fabs (dl) + std::fabs (dr));
            if (++w >= size) w = 0;
        }
        peakTail = pk;
    }
private:
    double sr = 44100;
    std::vector<float> buf[2];
    int w = 0; float lpL = 0, lpR = 0, time = -1.f, peakTail = 0.f, mixSm = 0.f;
    bool cleared = true;
};
} // namespace gk
