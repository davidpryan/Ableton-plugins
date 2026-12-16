#include "DrumSynth.h"
#include <algorithm>
#include <cmath>

namespace dsl
{
namespace
{
inline float dbToGain(float db) { return db <= -59.9f ? 0.0f : std::pow(10.0f, db / 20.0f); }
} // namespace

void DrumSynth::prepare(double sampleRate, int maxBlock)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    const size_t m = (size_t) std::max(1, maxBlock);
    mono.assign(m, 0.0f);
    busL.assign(m, 0.0f);
    busR.assign(m, 0.0f);
    pending.reserve(512);
    if (vals.empty()) vals = defaultValues();
    reset();
}

void DrumSynth::reset()
{
    for (auto& slot : voices)
        for (auto& v : slot) v = Voice();
    for (auto& a : activity) a.store(0);
    held.fill(false);
    heldCount = 0;
    bend = 1.0f;
    lastRatio = 1.0f;
    compEnv = 0.0f;
    pending.clear();
    gainL.fill(0.0f);
    gainR.fill(0.0f);
    outGain = vals.empty() ? 1.0f : dbToGain(vals[(size_t) globalParam(G_OUTPUT)]);
}

void DrumSynth::setParams(const float* values)
{
    if (vals.size() != (size_t) kNumParams) vals.assign((size_t) kNumParams, 0.0f);
    std::copy(values, values + kNumParams, vals.begin());
}

void DrumSynth::addEvent(int offset, const SynthEvent& e)
{
    if (pending.size() < 4096) pending.push_back({ std::max(0, offset), e });
}

int DrumSynth::activeVoices() const
{
    int c = 0;
    for (const auto& slot : voices)
        for (const auto& v : slot) c += v.active() ? 1 : 0;
    return c;
}

void DrumSynth::triggerSlot(int slot, float velocity, float ratio, int note, bool chromatic)
{
    if (slot < 0 || slot >= kNumSlots) return;
    const float* v = vals.data();
    const float velSens = v[globalParam(G_VELSENS)] * 0.01f;
    const float vel = (1.0f - velSens) + velSens * velocity;
    const float glideMs = chromatic ? v[globalParam(G_GLIDE)] : 0.0f;
    auto& pool = voices[(size_t) slot];

    // choke groups: a hit silences the other slots in its group
    const int choke = (int) std::lround(v[slotParam(slot, S_CHOKE)]);
    if (choke > 0)
        for (int s = 0; s < kNumSlots; ++s)
            if (s != slot && (int) std::lround(v[slotParam(s, S_CHOKE)]) == choke)
                for (auto& vc : voices[(size_t) s]) vc.release();

    const VoiceSettings set = settingsFromValues(v, slot);

    if (chromatic && glideMs > 0.0f)
    {
        // mono with glide: slide a held note without retriggering, otherwise retrigger from the last pitch
        int sounding = -1;
        for (int i = 0; i < kVoicesPerSlot; ++i)
            if (pool[(size_t) i].active() && !pool[(size_t) i].fading()) { sounding = i; break; }
        int heldChromatic = 0;
        for (int n = kChromaticBaseNote; n < 128; ++n) heldChromatic += held[(size_t) n] ? 1 : 0;
        const bool legato = sounding >= 0 && heldChromatic > 1;
        if (legato)
        {
            pool[(size_t) sounding].glideTo(ratio, glideMs);
            voiceNote[(size_t) slot][(size_t) sounding] = note;
            lastRatio = ratio;
            return;
        }
        const float from = sounding >= 0 ? pool[(size_t) sounding].currentRatio() : lastRatio;
        for (auto& vc : pool) vc.release();
        for (int i = 0; i < kVoicesPerSlot; ++i)
            if (!pool[(size_t) i].active())
            {
                pool[(size_t) i].start(set, (float) sr, vel, ratio, from, glideMs);
                voiceNote[(size_t) slot][(size_t) i] = note;
                voiceVel[(size_t) slot][(size_t) i] = vel;
                break;
            }
        lastRatio = ratio;
        return;
    }

    // drum hits retrigger (the old hit fades out); chromatic notes without glide are polyphonic
    if (!chromatic)
        for (auto& vc : pool) vc.release();

    int idx = -1;
    for (int i = 0; i < kVoicesPerSlot; ++i)
        if (!pool[(size_t) i].active()) { idx = i; break; }
    if (idx < 0)
    {
        // steal the oldest
        int64_t oldest = -1;
        for (int i = 0; i < kVoicesPerSlot; ++i)
            if (pool[(size_t) i].age() > oldest) { oldest = pool[(size_t) i].age(); idx = i; }
    }
    if (chromatic)
    {
        // keep one voice free for the next hit so a steal never clicks
        int activeCount = 0;
        for (auto& vc : pool) activeCount += vc.active() && !vc.fading() ? 1 : 0;
        if (activeCount >= kVoicesPerSlot - 2)
        {
            int64_t oldest = -1; int o = -1;
            for (int i = 0; i < kVoicesPerSlot; ++i)
                if (i != idx && pool[(size_t) i].active() && !pool[(size_t) i].fading() && pool[(size_t) i].age() > oldest) { oldest = pool[(size_t) i].age(); o = i; }
            if (o >= 0) pool[(size_t) o].release();
        }
    }
    pool[(size_t) idx].start(set, (float) sr, vel, ratio, 0.0f, 0.0f);
    voiceNote[(size_t) slot][(size_t) idx] = note;
    voiceVel[(size_t) slot][(size_t) idx] = vel;
    if (chromatic) lastRatio = ratio;
}

void DrumSynth::handle(const SynthEvent& e)
{
    const float* v = vals.data();
    switch (e.type)
    {
        case SynthEvent::NoteOn:
        {
            if (e.b <= 0.0f) { handle({ SynthEvent::NoteOff, e.a, 0.0f }); return; }
            const int note = std::clamp(e.a, 0, 127);
            if (!held[(size_t) note]) { held[(size_t) note] = true; ++heldCount; }
            const int chromSlot = (int) std::lround(v[globalParam(G_CHROMATIC)]) - 1;
            for (int s = 0; s < kNumSlots; ++s)
                if ((int) std::lround(v[slotParam(s, S_NOTE)]) == note && !(s == chromSlot && note >= kChromaticBaseNote))
                    triggerSlot(s, e.b, 1.0f, note, false);
            if (chromSlot >= 0 && note >= kChromaticBaseNote)
                triggerSlot(chromSlot, e.b, std::pow(2.0f, (float) (note - kChromaticBaseNote) / 12.0f), note, true);
            break;
        }
        case SynthEvent::NoteOff:
        {
            const int note = std::clamp(e.a, 0, 127);
            if (held[(size_t) note]) { held[(size_t) note] = false; heldCount = std::max(0, heldCount - 1); }
            // legato: falling back to a still-held note glides back to it
            const int chromSlot = (int) std::lround(v[globalParam(G_CHROMATIC)]) - 1;
            const float glideMs = v[globalParam(G_GLIDE)];
            if (chromSlot >= 0 && glideMs > 0.0f && heldCount > 0)
            {
                int back = -1;
                for (int n = 127; n >= kChromaticBaseNote; --n)
                    if (held[(size_t) n]) { back = n; break; }
                auto& pool = voices[(size_t) chromSlot];
                for (int i = 0; i < kVoicesPerSlot; ++i)
                    if (back >= 0 && pool[(size_t) i].active() && !pool[(size_t) i].fading() && voiceNote[(size_t) chromSlot][(size_t) i] == note)
                    {
                        const float r = std::pow(2.0f, (float) (back - kChromaticBaseNote) / 12.0f);
                        pool[(size_t) i].glideTo(r, glideMs);
                        voiceNote[(size_t) chromSlot][(size_t) i] = back;
                        lastRatio = r;
                    }
            }
            break;
        }
        case SynthEvent::PitchBend:
            bend = std::pow(2.0f, std::clamp(e.b, -1.0f, 1.0f) * 2.0f / 12.0f);
            break;
        case SynthEvent::AllOff:
            for (auto& slot : voices)
                for (auto& vc : slot) vc.release();
            held.fill(false);
            heldCount = 0;
            break;
        case SynthEvent::SlotHit:
            triggerSlot(e.a, e.b, 1.0f, -1, false);
            break;
    }
}

void DrumSynth::renderSegment(int start, int n)
{
    if (n <= 0) return;
    const float* v = vals.data();
    const int chromSlot = (int) std::lround(v[globalParam(G_CHROMATIC)]) - 1;
    const float smooth = 1.0f - std::exp(-1.0f / (0.01f * (float) sr));
    float* L = busL.data() + start;
    float* R = busR.data() + start;
    for (int s = 0; s < kNumSlots; ++s)
    {
        const float lvl = dbToGain(v[slotParam(s, S_LEVEL)]);
        const float pan = std::clamp(v[slotParam(s, S_PAN)] * 0.01f, -1.0f, 1.0f);
        const float angle = (pan + 1.0f) * 0.25f * 3.14159265f;
        const float tl = lvl * std::cos(angle) * 1.41421356f, tr = lvl * std::sin(angle) * 1.41421356f;
        bool any = false;
        for (auto& vc : voices[(size_t) s]) any = any || vc.active();
        if (!any)
        {
            gainL[(size_t) s] = tl; gainR[(size_t) s] = tr;
            continue;
        }
        std::fill(mono.begin(), mono.begin() + n, 0.0f);
        const float b = s == chromSlot ? bend : 1.0f;
        for (auto& vc : voices[(size_t) s]) vc.render(mono.data(), n, b);
        float gl = gainL[(size_t) s], gr = gainR[(size_t) s], peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            gl += (tl - gl) * smooth;
            gr += (tr - gr) * smooth;
            L[i] += mono[(size_t) i] * gl;
            R[i] += mono[(size_t) i] * gr;
            peak = std::max(peak, std::abs(mono[(size_t) i]));
        }
        gainL[(size_t) s] = gl; gainR[(size_t) s] = gr;
        const float prev = activity[(size_t) s].load(std::memory_order_relaxed);
        activity[(size_t) s].store(std::max(peak * lvl, prev), std::memory_order_relaxed);
    }
}

void DrumSynth::process(float* left, float* right, int n)
{
    if (vals.size() != (size_t) kNumParams) vals = defaultValues();
    if ((size_t) n > busL.size())
    {
        busL.resize((size_t) n); busR.resize((size_t) n); mono.resize((size_t) n);
    }
    std::fill(busL.begin(), busL.begin() + n, 0.0f);
    std::fill(busR.begin(), busR.begin() + n, 0.0f);

    std::stable_sort(pending.begin(), pending.end(), [](const Pending& a, const Pending& b) { return a.offset < b.offset; });
    int pos = 0;
    for (const auto& p : pending)
    {
        const int at = std::min(p.offset, n);
        renderSegment(pos, at - pos);
        pos = std::max(pos, at);
        handle(p.e);
    }
    pending.clear();
    renderSegment(pos, n - pos);

    // bus: drive, compressor, output
    const float* v = vals.data();
    const float drive = v[globalParam(G_DRIVE)] * 0.01f;
    const float comp = v[globalParam(G_COMP)] * 0.01f;
    const float targetOut = dbToGain(v[globalParam(G_OUTPUT)]);
    const float dGain = 1.0f + drive * drive * 8.0f, dNorm = 1.0f / std::tanh(dGain);
    const float thresh = dbToGain(-6.0f - comp * 20.0f);
    const float ratio = 1.0f + comp * 5.0f;
    const float att = 1.0f - std::exp(-1.0f / (0.003f * (float) sr));
    const float rel = 1.0f - std::exp(-1.0f / (0.12f * (float) sr));
    const float makeup = dbToGain(comp * 5.0f);
    const float smooth = 1.0f - std::exp(-1.0f / (0.02f * (float) sr));
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float l = busL[(size_t) i], r = busR[(size_t) i];
        if (drive > 0.001f) { l = std::tanh(l * dGain) * dNorm; r = std::tanh(r * dGain) * dNorm; }
        if (comp > 0.001f)
        {
            const float lev = std::max(std::abs(l), std::abs(r));
            compEnv += (lev - compEnv) * (lev > compEnv ? att : rel);
            float g = 1.0f;
            if (compEnv > thresh) g = std::pow(compEnv / thresh, 1.0f / ratio - 1.0f);
            l *= g * makeup; r *= g * makeup;
        }
        outGain += (targetOut - outGain) * smooth;
        l *= outGain; r *= outGain;
        // safety net: never pass NaN/inf or runaway levels to the host
        if (!std::isfinite(l) || !std::isfinite(r)) { l = r = 0.0f; reset(); }
        l = std::clamp(l, -4.0f, 4.0f);
        r = std::clamp(r, -4.0f, 4.0f);
        left[i] = l;
        right[i] = r;
        peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
    }
    outPeak.store(std::max(peak, outPeak.load(std::memory_order_relaxed)), std::memory_order_relaxed);
}

void DrumSynth::renderPreview(const float* values, int slot, float sampleRate, float* out, int n, float velocity)
{
    std::fill(out, out + n, 0.0f);
    Voice v;
    v.start(settingsFromValues(values, slot), sampleRate, velocity, 1.0f, 0.0f, 0.0f);
    const int block = 256;
    for (int i = 0; i < n && v.active(); i += block)
        v.render(out + i, std::min(block, n - i));
}
} // namespace dsl
