#include "PadEngine.h"
#include <algorithm>
#include <cmath>

namespace sm
{
void PadEngine::prepare(double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    reset();
}

void PadEngine::reset()
{
    for (auto& pv : voices) for (auto& v : pv) v = Voice();
    for (auto& v : preview) v = Voice();
}

bool PadEngine::anyVoiceActive() const
{
    for (auto& pv : voices) for (auto& v : pv) if (v.active) return true;
    for (auto& v : preview) if (v.active) return true;
    return false;
}

void PadEngine::start(Voice& v, const SampleData* s, const PadParams& p, float vel)
{
    v = Voice();
    if (s == nullptr || s->frames() < 2) return;
    v.s = s;
    v.active = true;
    v.reverse = p.reverse;
    const int frames = s->frames();
    const int startFrame = (int) (clampd(p.start, 0.0, 1.0) * 0.5 * frames);
    v.end = frames - 1;
    v.pos = p.reverse ? (double) (frames - 1 - startFrame) : (double) startFrame;
    v.inc = (s->sampleRate / sr) * std::pow(2.0, clampd(p.tune, -48.0, 48.0) / 12.0);
    const float velGain = 1.0f - p.velSens + p.velSens * vel * vel;
    const float g = (float) dbToGain(clampd(p.levelDb, -96.0, 12.0)) * velGain;
    const float pan = (float) clampd(p.pan, -1.0, 1.0);
    v.gainL = g * std::cos((pan + 1.0f) * 0.25f * (float) kPi) * 1.41421356f;
    v.gainR = g * std::sin((pan + 1.0f) * 0.25f * (float) kPi) * 1.41421356f;
    v.env = 1.0f;
    if (p.decay < 0.999f)
    {
        const double t = 0.02 * std::pow(200.0, clampd(p.decay, 0.0, 1.0)); // 20 ms .. 4 s to -60 dB
        v.envMul = (float) std::exp(-6.907755 / (t * sr));
    }
    else v.envMul = 1.0f;
    v.fade = 0.0f;
    v.fadeStep = (float) (1.0 / (0.0005 * sr)); // 0.5 ms click-free attack
    if (p.filter < -0.01f)
    {
        v.filterMode = 1;
        const double cut = 20000.0 * std::pow(100.0 / 20000.0, -p.filter); // 20 kHz .. 100 Hz
        v.svfL.set(cut, 0.8, sr); v.svfR.set(cut, 0.8, sr);
    }
    else if (p.filter > 0.01f)
    {
        v.filterMode = 2;
        const double cut = 20.0 * std::pow(5000.0 / 20.0, p.filter); // 20 Hz .. 5 kHz
        v.svfL.set(cut, 0.8, sr); v.svfR.set(cut, 0.8, sr);
    }
}

void PadEngine::render(Voice& v, float* l, float* r, int n, float& peak)
{
    if (! v.active || v.s == nullptr) return;
    const SampleData& s = *v.s;
    const float* L = s.left.data();
    const float* R = s.right.empty() ? s.left.data() : s.right.data();
    const int last = v.end;
    for (int i = 0; i < n; ++i)
    {
        const int i0 = (int) v.pos;
        if (i0 < 0 || i0 > last) { v.active = false; break; }
        const double fr = v.pos - i0;
        // 4-point Hermite interpolation.
        auto at = [last] (const float* d, int k) { return d[k < 0 ? 0 : (k > last ? last : k)]; };
        const int dir = v.reverse ? -1 : 1;
        const int im1 = i0 - dir, i1 = i0 + dir, i2 = i0 + 2 * dir;
        auto herm = [&] (const float* d)
        {
            const float y0 = at(d, im1), y1 = at(d, i0), y2 = at(d, i1), y3 = at(d, i2);
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            const float t = (float) fr;
            return ((c3 * t + c2) * t + c1) * t + y1;
        };
        double sl = herm(L), sr2 = herm(R);
        if (v.filterMode == 1) { sl = v.svfL.lp(sl); sr2 = v.svfR.lp(sr2); }
        else if (v.filterMode == 2) { sl = v.svfL.hp(sl); sr2 = v.svfR.hp(sr2); }
        v.fade += v.fadeStep;
        if (v.fade >= 1.0f) { v.fade = 1.0f; if (v.fadeStep > 0) v.fadeStep = 0; }
        if (v.fade <= 0.0f && v.fadeStep < 0) { v.active = false; break; }
        const float g = v.env * v.fade;
        const float ol = (float) sl * v.gainL * g, orr = (float) sr2 * v.gainR * g;
        l[i] += ol; r[i] += orr;
        peak = std::max(peak, std::max(std::fabs(ol), std::fabs(orr)));
        v.env *= v.envMul;
        if (v.env < 1e-4f) { v.active = false; break; }
        v.pos += v.reverse ? -v.inc : v.inc;
    }
}

void PadEngine::chokeGroup(int group, int exceptPad, const PadParams* params)
{
    if (group <= 0) return;
    for (int p = 0; p < kNumPads; ++p)
        if (p != exceptPad && params[p].choke == group)
            for (auto& v : voices[p])
                if (v.active) v.fadeStep = -(float) (1.0 / (0.004 * sr));
}

void PadEngine::process(float* outL, float* outR, int numSamples, const PadEvent* events, int numEvents,
                        const PadParams* params, float previewGainDb)
{
    // Voices whose sample was swapped out fade quickly (the old data stays alive for a while).
    for (int p = 0; p < kNumPads; ++p)
        for (auto& v : voices[p])
            if (v.active && v.s != slots[p].load() && v.fadeStep >= 0) v.fadeStep = -(float) (1.0 / (0.003 * sr));
    for (auto& v : preview)
        if (v.active && v.s != previewSlot.load() && v.fadeStep >= 0) v.fadeStep = -(float) (1.0 / (0.003 * sr));

    int pos = 0, e = 0;
    float peaks[kNumPads] = {};
    float prevPeak = 0;
    while (pos < numSamples)
    {
        const int next = e < numEvents ? std::min(numSamples, std::max(pos, events[e].offset)) : numSamples;
        if (next > pos)
        {
            for (int p = 0; p < kNumPads; ++p)
                for (auto& v : voices[p]) render(v, outL + pos, outR + pos, next - pos, peaks[p]);
            for (auto& v : preview) render(v, outL + pos, outR + pos, next - pos, prevPeak);
            pos = next;
        }
        while (e < numEvents && events[e].offset <= pos)
        {
            const PadEvent& ev = events[e++];
            if (ev.pad < 0)
            {
                // Preview: fade the current one, start the new one in the other slot.
                if (preview[0].active) preview[0].fadeStep = -(float) (1.0 / (0.003 * sr));
                std::swap(preview[0], preview[1]);
                PadParams pp; pp.levelDb = previewGainDb; pp.velSens = 0;
                start(preview[0], previewSlot.load(), pp, 1.0f);
                continue;
            }
            if (ev.pad >= kNumPads) continue;
            const PadParams& pp = params[ev.pad];
            if (pp.mute) continue;
            chokeGroup(pp.choke, ev.pad, params);
            auto& pv = voices[ev.pad];
            // Retrigger: the ringing voice fades over 3 ms while the new one starts.
            if (pv[0].active) pv[0].fadeStep = -(float) (1.0 / (0.003 * sr));
            std::swap(pv[0], pv[1]);
            start(pv[0], slots[ev.pad].load(), pp, std::clamp(ev.velocity, 0.0f, 1.0f));
        }
        if (pos >= numSamples) break;
    }
    for (int p = 0; p < kNumPads; ++p)
    {
        float cur = padPeak[p].load();
        while (peaks[p] > cur && ! padPeak[p].compare_exchange_weak(cur, peaks[p])) {}
    }
}
} // namespace sm
