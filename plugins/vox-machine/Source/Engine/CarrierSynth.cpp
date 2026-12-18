#include "CarrierSynth.h"

namespace vm::dsp
{
void CarrierSynth::prepare (double sampleRate)
{
    sr = sampleRate;
    setSettings (settings);
    reset();
}

void CarrierSynth::reset()
{
    for (auto& v : voices)
    {
        v.active = v.releasing = false;
        v.env = 0;
        v.note = -1;
    }
    controlCountdown = 0;
    followMode = false;
}

void CarrierSynth::setSettings (const CarrierSettings& s)
{
    const bool layoutChanged = s.unison != settings.unison || s.width != settings.width || s.detuneCents != settings.detuneCents;
    settings = s;
    settings.unison = std::max (1, std::min (kMaxUnison, s.unison));

    attackStep = 1.0f / std::max (1.0f, 0.001f * settings.attackMs * (float) sr);
    releaseCoef = std::exp (-6.9f / std::max (1.0f, 0.001f * settings.releaseMs * (float) sr)); // -60 dB over release time
    glideCoef = onePoleCoef (settings.glideMs * 0.35f, sr / kControlRate);

    const float sl = clampf (settings.stackLevel, 0.0f, 1.0f);
    numLayers = 1;
    layerSemis = { 0, 0, 0 };
    layerGain = { 1, 0, 0 };
    auto add = [this] (float semis, float g) { layerSemis[(size_t) numLayers] = semis; layerGain[(size_t) numLayers] = g; ++numLayers; };
    switch (settings.stack)
    {
        case 1: add (12, sl); break;
        case 2: add (-12, sl); break;
        case 3: add (12, sl); add (-12, sl); break;
        case 4: add (7, sl); break;
        case 5: add (12, sl); add (7, sl * 0.8f); break;
        default: break;
    }
    float sumSq = 0;
    for (int l = 0; l < numLayers; ++l) sumSq += layerGain[(size_t) l] * layerGain[(size_t) l];
    voiceNorm = 1.0f / std::sqrt (std::max (1.0e-3f, sumSq * (float) settings.unison));

    if (layoutChanged) layoutUnison();
}

void CarrierSynth::layoutUnison()
{
    const int u = settings.unison;
    for (auto& v : voices)
        for (int l = 0; l < kMaxLayers; ++l)
            for (int i = 0; i < kMaxUnison; ++i)
            {
                auto& o = v.osc[(size_t) l][(size_t) i];
                const float pos = (u <= 1) ? 0.0f : ((float) i / (float) (u - 1)) * 2.0f - 1.0f;
                o.detune = pos * settings.detuneCents + (float) l * 1.3f;
                // alternate sides so a 2-voice stack spreads left/right, layers mirror
                float pan = clampf (pos * settings.width * ((l & 1) ? -1.0f : 1.0f), -1.0f, 1.0f);
                if (u <= 1 && l > 0) pan = settings.width * 0.5f * ((l & 1) ? -1.0f : 1.0f);
                o.panL = std::sqrt (0.5f * (1.0f - pan));
                o.panR = std::sqrt (0.5f * (1.0f + pan));
            }
}

void CarrierSynth::startVoice (Voice& v, float pitch, int note, float velocity, bool glideFromLast)
{
    const bool wasSilent = ! v.active;
    v.active = true;
    v.releasing = false;
    v.note = note;
    v.velocity = 0.35f + 0.65f * clampf (velocity, 0.0f, 1.0f);
    v.target = pitch;
    if (wasSilent)
    {
        v.pitch = (glideFromLast && settings.glideMs > 0.5f) ? lastPitch : pitch;
        v.env = 0;
        for (auto& layer : v.osc)
            for (auto& o : layer)
            {
                o.phase = rng.unipolar();
                o.vibPhase = rng.unipolar();
                o.vibRate = 4.6f + 1.4f * rng.unipolar();
                o.drift = o.driftTarget = 0;
                o.inc = o.incTarget = 0;
                o.incStep = 0;
            }
    }
    v.age = ++ageCounter;
    lastPitch = pitch;
    controlCountdown = 0; // refresh increments now
}

void CarrierSynth::noteOn (int note, float velocity01)
{
    if (followMode) { for (auto& v : voices) v.releasing = true; followMode = false; }
    // retrigger a voice already on this note
    for (auto& v : voices)
        if (v.active && v.note == note) { startVoice (v, (float) note, note, velocity01, false); return; }

    Voice* pick = nullptr;
    for (auto& v : voices)
        if (! v.active) { pick = &v; break; }
    if (pick == nullptr) // steal: prefer the oldest releasing voice, else the oldest
    {
        for (auto& v : voices)
            if (v.releasing && (pick == nullptr || v.age < pick->age)) pick = &v;
        if (pick == nullptr)
            for (auto& v : voices)
                if (pick == nullptr || v.age < pick->age) pick = &v;
    }
    startVoice (*pick, (float) note, note, velocity01, true);
}

void CarrierSynth::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.note == note) v.releasing = true;
}

void CarrierSynth::allNotesOff()
{
    for (auto& v : voices)
        if (v.active) v.releasing = true;
}

void CarrierSynth::setFollow (const float* notes, int count, bool gate)
{
    if (! followMode)
    {
        for (auto& v : voices) if (v.active) v.releasing = true;
        followMode = true;
    }
    count = std::min (count, kMaxVoices);
    for (int i = 0; i < kMaxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        if (gate && i < count)
        {
            if (! v.active || v.releasing)
            {
                const bool wasActive = v.active;
                startVoice (v, notes[i], -1 - i, 0.85f, false);
                if (wasActive) v.target = notes[i]; // legato from the release tail
            }
            else
                v.target = notes[i];
        }
        else if (v.active)
            v.releasing = true;
    }
}

inline float CarrierSynth::oscSample (Osc& o, float dt) const
{
    const float t = o.phase;
    float y;
    switch (settings.wave)
    {
        case 1: // square
        {
            float t2 = t + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f;
            y = (t < 0.5f ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (t2, dt);
            break;
        }
        case 2: // buzz: narrow pulse = saw(t) - saw(t + pw), rich and flat like a talkbox driver
        {
            constexpr float pw = 0.12f;
            float t2 = t + pw; if (t2 >= 1.0f) t2 -= 1.0f;
            const float s1 = 2.0f * t - 1.0f - polyBlep (t, dt);
            const float s2 = 2.0f * t2 - 1.0f - polyBlep (t2, dt);
            y = (s1 - s2) * 1.1f; // zero-mean pulse train
            break;
        }
        case 3: // hybrid saw + square
        {
            float t2 = t + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f;
            const float saw = 2.0f * t - 1.0f - polyBlep (t, dt);
            const float sq = (t < 0.5f ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (t2, dt);
            y = 0.65f * saw + 0.45f * sq;
            break;
        }
        default:
            y = 2.0f * t - 1.0f - polyBlep (t, dt);
            break;
    }
    o.phase += dt;
    if (o.phase >= 1.0f) o.phase -= 1.0f;
    return y;
}

void CarrierSynth::render (float* left, float* right, float* level, int numSamples)
{
    const float nyquistInc = 0.45f;
    const float vibDepth = settings.vibrato * 0.28f;   // semitones
    const float driftDepth = settings.vibrato * 0.10f; // semitones
    const float controlDt = (float) kControlRate / (float) sr;
    // Follow mode always glides a little so tracked pitch changes don't click
    const float glideK = followMode ? std::max (glideCoef, onePoleCoef (25.0f * 0.35f, sr / kControlRate)) : glideCoef;
    const int u = settings.unison;

    for (int n = 0; n < numSamples; ++n)
    {
        if (controlCountdown <= 0)
        {
            controlCountdown = kControlRate;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                v.pitch = v.target + (v.pitch - v.target) * glideK;
                for (int l = 0; l < numLayers; ++l)
                    for (int i = 0; i < u; ++i)
                    {
                        auto& o = v.osc[(size_t) l][(size_t) i];
                        o.vibPhase += o.vibRate * controlDt;
                        if (o.vibPhase >= 1.0f) o.vibPhase -= 1.0f;
                        if (rng.unipolar() < controlDt * 3.0f) o.driftTarget = rng.bipolar();
                        o.drift += (o.driftTarget - o.drift) * controlDt * 2.0f;
                        const float semis = v.pitch + (float) (settings.octave * 12) + layerSemis[(size_t) l] + bendSemis
                                            + o.detune * 0.01f + vibDepth * std::sin (kTwoPi * o.vibPhase) + driftDepth * o.drift;
                        const float hz = 440.0f * std::exp2 ((semis - 69.0f) / 12.0f);
                        o.incTarget = std::min (nyquistInc, hz / (float) sr);
                        if (o.inc <= 0.0f) o.inc = o.incTarget;
                        o.incStep = (o.incTarget - o.inc) / (float) kControlRate;
                    }
            }
        }
        --controlCountdown;

        float l = 0, r = 0, lev = 0;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            if (v.releasing)
            {
                v.env *= releaseCoef;
                if (v.env < 1.0e-4f) { v.active = false; v.releasing = false; v.env = 0; continue; }
            }
            else if (v.env < 1.0f)
                v.env = std::min (1.0f, v.env + attackStep);

            const float g = v.env * v.velocity;
            float vl = 0, vr = 0;
            for (int li = 0; li < numLayers; ++li)
            {
                const float lg = layerGain[(size_t) li];
                for (int i = 0; i < u; ++i)
                {
                    auto& o = v.osc[(size_t) li][(size_t) i];
                    o.inc += o.incStep;
                    const float s = oscSample (o, o.inc) * lg;
                    vl += s * o.panL;
                    vr += s * o.panR;
                }
            }
            l += vl * g;
            r += vr * g;
            lev = std::max (lev, g);
        }
        const float scale = voiceNorm * 0.5f;
        const float nz = settings.noise * lev * 0.6f;
        left[n] += l * scale + nz * rng.bipolar();
        right[n] += r * scale + nz * rng.bipolar();
        if (level != nullptr) level[n] = lev;
    }
}

int CarrierSynth::activeVoiceCount() const
{
    int c = 0;
    for (auto& v : voices) c += v.active ? 1 : 0;
    return c;
}

int CarrierSynth::soundingNotes (int* out, int maxOut) const
{
    int c = 0;
    for (auto& v : voices)
        if (v.active && ! v.releasing && c < maxOut) out[c++] = (int) std::lround (v.target + (float) settings.octave * 12);
    return c;
}
} // namespace vm::dsp
