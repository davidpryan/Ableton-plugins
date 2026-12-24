#include "Sampler.h"
#include <algorithm>
#include <cmath>

namespace ks
{
float velocityGain(float v, float response)
{
    v = std::clamp(v, 0.0f, 1.0f);
    response = std::clamp(response, -1.0f, 1.0f);
    const float shaped = v * std::sqrt(v);
    return response >= 0.0f ? 1.0f - response * (1.0f - shaped) : 1.0f + response * shaped;
}

double lengthSeconds(float length)
{
    return 0.01 * std::pow(600.0, (double) std::clamp(length, 0.0f, 1.0f));
}

void Channel::prepare(double sampleRate)
{
    sr = sampleRate;
    reset();
}

void Channel::reset()
{
    for (auto& v : voices) v = Voice {};
    fresh = true;
}

void Channel::fadeOut(Voice& v, float ms)
{
    if (v.sample != nullptr)
        v.fadeStep = std::max(v.fadeStep, 1.0f / std::max(1.0f, (float) (ms * 0.001 * sr)));
}

void Channel::trigger(const Sample* sample, const ChannelSettings& s, float velocity01, int gateSamples)
{
    // A channel is monophonic: the previous hit fades out underneath the new one.
    fadeOut(voices[current], 3.0f);
    current ^= 1;
    auto& v = voices[current];
    v = Voice {};
    if (sample == nullptr || sample->length() == 0) return;
    v.sample = sample;
    v.pos = std::clamp(s.start, 0.0f, 0.9f) * (double) sample->length();
    v.vel = velocityGain(velocity01, s.velocity);
    v.gated = s.gate;
    v.gate = gateSamples;
}

void Channel::release()
{
    if (voices[current].gated) fadeOut(voices[current], 12.0f);
}

void Channel::choke()
{
    for (auto& v : voices) fadeOut(v, 4.0f);
}

void Channel::render(float* left, float* right, int n, const ChannelSettings& s)
{
    if (! active()) { fresh = true; return; }
    const float level = s.levelDb <= -48.0f ? 0.0f : std::pow(10.0f, s.levelDb / 20.0f);
    const float angle = (std::clamp(s.pan, -1.0f, 1.0f) + 1.0f) * 0.78539816f;
    const float targetL = level * std::cos(angle) * 1.4142136f;
    const float targetR = level * std::sin(angle) * 1.4142136f;
    if (fresh) { gainL = targetL; gainR = targetR; fresh = false; }
    for (auto& v : voices)
        if (v.sample != nullptr) renderVoice(v, left, right, n, s, targetL, targetR);
    gainL = targetL;
    gainR = targetR;
}

void Channel::renderVoice(Voice& v, float* left, float* right, int n, const ChannelSettings& s, float toL, float toR)
{
    const Sample& smp = *v.sample;
    const int len = smp.length();
    const double inc = std::pow(2.0, s.pitch / 12.0) * smp.sampleRate / sr;
    const float envMul = s.length >= 0.999f ? 1.0f : (float) std::exp(-6.9077553 / (lengthSeconds(s.length) * sr));
    const float tone = std::clamp(s.tone, -1.0f, 1.0f);
    // negative: low-pass down to 300 Hz; positive: remove everything below up to 3 kHz
    const double cutoff = tone < 0.0f ? 18000.0 * std::pow(300.0 / 18000.0, -tone) : 40.0 * std::pow(75.0, tone);
    const float a = (float) (1.0 - std::exp(-6.283185307 * std::min(cutoff, sr * 0.45) / sr));
    const bool stereo = smp.stereo();

    auto read = [len](const std::vector<float>& d, double pos) {
        const int i = (int) pos;
        const float t = (float) (pos - i);
        auto at = [&d, len](int k) { return k >= 0 && k < len ? d[(size_t) k] : 0.0f; };
        const float y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    };

    for (int i = 0; i < n; ++i)
    {
        if (v.pos >= len || v.fade <= 0.0f || v.env < 1.0e-4f) { v.sample = nullptr; return; }
        if (v.gated && v.gate >= 0 && v.gate-- == 0) fadeOut(v, 12.0f);

        float l = read(smp.left, v.pos);
        float r = stereo ? read(smp.right, v.pos) : l;
        if (std::abs(tone) > 0.0f)
        {
            v.lpL += a * (l - v.lpL);
            v.lpR += a * (r - v.lpR);
            l = tone < 0.0f ? v.lpL : l - v.lpL;
            r = tone < 0.0f ? v.lpR : r - v.lpR;
        }
        const float g = v.env * v.fade * v.vel;
        const float t = (float) i / (float) n;
        left[i]  += l * g * (gainL + (toL - gainL) * t);
        right[i] += r * g * (gainR + (toR - gainR) * t);

        v.pos += inc;
        v.env *= envMul;
        v.fade -= v.fadeStep;
    }
}
} // namespace ks
