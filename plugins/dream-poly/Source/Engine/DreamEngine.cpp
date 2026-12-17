#include "DreamEngine.h"
#include <algorithm>

namespace dream {

static inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float flush (float v) { return (std::fabs (v) < 1e-20f) ? 0.f : v; }
static constexpr int kSub = 8; // control-rate block (samples)

// ------------------------------------------------------------------------------------------------
static float ladderN (float* s, int N, float x, float g, float k, float drive, bool asym)
{
    const float G = g / (1.f + g), beta = 1.f / (1.f + g);
    float pw[4] = { 1.f, G, G * G, G * G * G };
    float S = 0.f;
    for (int i = 0; i < N; ++i) S += pw[N - 1 - i] * s[i];
    S *= beta;
    const float GN = pw[N - 1] * G;
    float u = (x - k * S) / (1.f + k * GN);
    const float d = 1.f + drive * 3.f;
    u = asym ? (std::tanh (u * d + 0.2f) - std::tanh (0.2f)) / d : std::tanh (u * d) / d;
    float in = u;
    for (int i = 0; i < N; ++i)
    {
        const float v = (in - s[i]) * G;
        const float y = v + s[i];
        s[i] = flush (y + v);
        in = y;
    }
    return in;
}

float Engine::Filt::process (float x, float g, float res, float drive, int model, float morph)
{
    float out = 0.f;
    switch ((FilterModel) model)
    {
        case FilterModel::Ladder24: out = ladderN (s, 4, x, g, res * 4.1f, drive, false); break;
        case FilterModel::Diode18:  out = ladderN (s, 3, x, g, res * 8.2f, drive, true) * 1.15f; break;
        case FilterModel::OTA12:    out = ladderN (s, 2, x, g, res * 3.6f, drive, false); break;
        case FilterModel::SVF:
        case FilterModel::MS20:
        {
            const bool ms = model == (int) FilterModel::MS20;
            const float d = 1.f + drive * 3.f + (ms ? 1.5f : 0.f);
            if (ms)
            {
                // gentle high-pass in front, as in the MS-20 style filter
                const float g0 = std::min (g * 0.3f, 0.012f), a = g0 / (1.f + g0);
                const float v = (x - hpState) * a;
                hpState = flush (hpState + 2.f * v);
                x = x - (hpState - v);
            }
            x = std::tanh (x * d) / d;
            const float k = ms ? std::max (0.02f, 2.f - 2.f * res) : 2.f - 2.f * res * 0.97f;
            const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2;
            float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            if (ms) v1 = std::tanh (v1 * 1.5f) / 1.5f;
            ic1 = flush (2.f * v1 - ic1); ic2 = flush (2.f * v2 - ic2);
            const float lp = v2, bp = v1 * std::min (k, 1.f) * 1.4f, hp = x - k * v1 - v2;
            if (model == (int) FilterModel::MS20) out = lp * 1.2f;
            else if (morph < 0.5f) out = lp + (bp - lp) * (morph * 2.f);
            else out = bp + (hp - bp) * ((morph - 0.5f) * 2.f);
            break;
        }
    }
    if (! std::isfinite (out)) { reset(); return 0.f; }
    return out;
}

// Classic voice-model filters -------------------------------------------------------------------
// Jupiter: IR3109-style 4 x OTA cascade, feedback and output taken from a blend of the 2-pole and 4-pole taps.
static float otaSlope (float* s, float x, float g, float res, float drive, float c)
{
    const float G = g / (1.f + g), beta = 1.f / (1.f + g);
    const float G2 = G * G, G4 = G2 * G2;
    const float S2 = beta * (G * s[0] + s[1]);
    const float S4 = beta * (G2 * G * s[0] + G2 * s[1] + G * s[2] + s[3]);
    const float Gm = (1.f - c) * G2 + c * G4, Sm = (1.f - c) * S2 + c * S4;
    const float k = res * (2.6f * (1.f - c) + 4.15f * c);
    float u = (x - k * Sm) / (1.f + k * Gm);
    const float d = 1.f + drive * 2.5f;
    u = std::tanh (u * d) / d;
    float in = u, y2 = 0.f;
    for (int i = 0; i < 4; ++i)
    {
        const float v = (in - s[i]) * G;
        const float y = v + s[i];
        s[i] = flush (y + v);
        in = y;
        if (i == 1) y2 = y;
    }
    // the 2-pole tap loses less level at resonance; balance the two so the slope knob is not a volume knob
    return ((1.f - c) * y2 * (1.f + res * 0.35f) + c * in * (1.f + res * 0.6f));
}

float Engine::Filt::processClassic (float x, float g, float res, float drive, int vm, float ch, float gHp)
{
    float out = 0.f;
    switch ((VoiceModel) vm)
    {
        case VoiceModel::Jupiter:
            out = otaSlope (s, x, g, res, drive, ch);
            break;
        case VoiceModel::Prophet:
            // CEM3320-style ladder: slightly asymmetric input stage, no bass compensation at high resonance
            out = ladderN (s, 4, x, g, res * 4.3f, drive * 0.8f + 0.1f, true) * 1.1f;
            break;
        case VoiceModel::OB:
        case VoiceModel::CS:
        {
            if (vm == (int) VoiceModel::CS)
            {
                // series 12 dB resonant high-pass in front of the low-pass
                const float kh = 1.25f;
                const float b1 = 1.f / (1.f + gHp * (gHp + kh)), b2 = gHp * b1, b3 = gHp * b2;
                const float w3 = x - h2;
                const float w1 = b1 * h1 + b2 * w3;
                const float w2 = h2 + b2 * h1 + b3 * w3;
                h1 = flush (2.f * w1 - h1); h2 = flush (2.f * w2 - h2);
                x = x - kh * w1 - w2;
            }
            const float d = 1.f + drive * 2.5f;
            x = std::tanh (x * d) / d;
            // SEM never quite self-oscillates; the CS low-pass can sing
            const float k = vm == (int) VoiceModel::OB ? 2.f - 1.93f * res : std::max (0.03f, 2.f - 2.f * res);
            const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2;
            float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            v1 = std::tanh (v1 * 0.7f) / 0.7f;
            ic1 = flush (2.f * v1 - ic1); ic2 = flush (2.f * v2 - ic2);
            const float lp = v2, hp = x - k * v1 - v2;
            if (vm == (int) VoiceModel::CS) { out = lp * 1.25f; break; }
            // SEM mode: LP -> notch -> BP -> HP
            const float notch = lp + hp, bp = v1 * std::min (k, 1.f) * 1.3f;
            const float m = clampf (ch, 0.f, 1.f) * 3.f;
            if (m < 1.f)      out = lp + (notch - lp) * m;
            else if (m < 2.f) out = notch + (bp - notch) * (m - 1.f);
            else              out = bp + (hp - bp) * (m - 2.f);
            out *= 1.2f;
            break;
        }
        case VoiceModel::Dream: break;
    }
    if (! std::isfinite (out)) { reset(); return 0.f; }
    return out;
}

bool Engine::HalfBand::push (float x, float& out)
{
    // 33-tap windowed-sinc half-band low-pass (cut-off fs/4), computed once
    static const std::array<float, 33> h = []
    {
        std::array<float, 33> t {};
        double sum = 0.0;
        for (int i = 0; i < 33; ++i)
        {
            const int k = i - 16;
            const double sinc = k == 0 ? 0.5 : std::sin (kPi * k / 2.0) / (kPi * k);
            const double w = 0.42 - 0.5 * std::cos (2.0 * kPi * i / 32.0) + 0.08 * std::cos (4.0 * kPi * i / 32.0);
            t[(size_t) i] = (float) (sinc * w); sum += t[(size_t) i];
        }
        for (auto& v : t) v = (float) (v / sum);
        return t;
    }();
    buf[pos] = x;
    pos = (pos + 1) & 63;
    phase = ! phase;
    if (! phase) return false;
    float acc = 0.f;
    for (int i = 0; i < 33; ++i) acc += h[(size_t) i] * buf[(pos - 1 - i) & 63];
    out = acc;
    return true;
}

void Engine::Biquad::setHighPass (double sr, double fc, double q)
{
    const double w = 2.0 * kPi * fc / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
    b0 = (float) ((1.0 + c) * 0.5 / a0); b1 = (float) (-(1.0 + c) / a0); b2 = b0;
    a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
}

void Engine::Biquad::setLowShelf (double sr, double fc, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * fc / sr, c = std::cos (w), s = std::sin (w);
    const double al = s / 2.0 * std::sqrt (2.0), tsa = 2.0 * std::sqrt (A) * al;
    const double a0 = (A + 1) + (A - 1) * c + tsa;
    b0 = (float) ((A * ((A + 1) - (A - 1) * c + tsa)) / a0);
    b1 = (float) ((2 * A * ((A - 1) - (A + 1) * c)) / a0);
    b2 = (float) ((A * ((A + 1) - (A - 1) * c - tsa)) / a0);
    a1 = (float) ((-2 * ((A - 1) + (A + 1) * c)) / a0);
    a2 = (float) (((A + 1) + (A - 1) * c - tsa) / a0);
}

void Engine::Chorus::prepare (double sr)
{
    int n = 256;
    while (n < (int) (sr * 0.03)) n <<= 1;
    buf.assign ((size_t) n, 0.f);
    mask = n - 1;
    clear();
}

void Engine::Chorus::clear()
{
    std::fill (buf.begin(), buf.end(), 0.f);
    w = 0; ph1 = ph2 = 0.0;
    lpL[0] = lpL[1] = lpR[0] = lpR[1] = 0.f;
    depth1 = depth2 = fast = mixSm = 0.f;
}

// ------------------------------------------------------------------------------------------------
Engine::Engine() { prepare (44100.0); }

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 1000.0 ? sampleRate : 44100.0;
    chorus.prepare (sr);
    reset();
}

void Engine::reset()
{
    for (size_t i = 0; i < voice.size(); ++i)
    {
        Voice v;
        v.driftOffset = rndBi() * 3.f;
        v.phase = (double) (rnd() >> 8) / 16777216.0;
        // voice cards: fixed per voice slot (like the hardware), from a hash so the main random
        // sequence (and so the 1.0 Dream voice) is unchanged
        auto card = [i] (uint32_t salt)
        {
            uint32_t h = (uint32_t) (i + 1) * 2654435761u ^ salt * 2246822519u;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
            return (float) (h >> 8) / 8388608.f - 1.f;
        };
        v.cardCut = card (1); v.cardEnv = card (2); v.cardDet = card (3); v.cardDet2 = card (4); v.cardGain = card (5);
        voice[i] = v;
    }
    chanPress = 0.f;
    monoStack.clear(); pedalHeld.clear(); keysDown.clear(); arpHeld.clear(); arpSeq.clear(); arpSounding.clear();
    arpRunning = false; arpGateOpen = false; arpLatched = false; lastArpOn = st.arpOn; lastArpHold = st.arpHold;
    sustainDown = false; bend = 0.f; wheel = 0.f;
    for (int i = 0; i < 16; ++i) { chBend[i] = 0.f; chPress[i] = 0.f; chSlide[i] = 0.5f; }
    for (auto& hb : hbA) hb.reset();
    for (auto& hb : hbB) hb.reset();
    for (auto& d : delayBuf) for (auto& v : d) v = 0.f;
    delayPos = 0; lastOs = -1;
    cutoffSm = st.cutoff; resSm = st.resonance; volSm = st.volume;
    hpfL.reset(); hpfCurrent = -1; lfoPhase = 0.f; lfoValue = 0.f; shValue = 0.f;
    chorus.clear(); peak = 0.f; ageCounter = 0;
}

void Engine::setTransport (double newBpm, double ppq, bool playing, bool haveHost)
{
    bpm = (newBpm > 20.0 && newBpm < 400.0) ? newBpm : 120.0;
    // Host transport stopped: drop notes latched by Arp Hold (keys still physically held keep
    // playing) so a held arp doesn't run on forever after the user presses Stop.
    if (haveHost && prevPlaying && ! playing && st.arpOn && st.arpHold)
    {
        arpHeld = keysDown;
        rebuildArpSequence();
        clearArpSounding();
        arpRunning = false;
    }
    hostPresent = haveHost;
    hostPlaying = playing;
    if (haveHost && playing)
        beatPos = ppq;
    lastHostPpq = ppq;
    prevPlaying = playing;
}

int Engine::activeVoices() const
{
    int n = 0;
    for (auto& v : voice) if (v.active) ++n;
    return n;
}

// ------------------------------------------------------------------------------------------------
// notes
void Engine::pitchBend (float v) { bend = clampf (v, -1.f, 1.f); }
void Engine::modWheel (float v) { wheel = clampf (v, 0.f, 1.f); }

void Engine::sustainPedal (bool down)
{
    if (down == sustainDown) return;
    sustainDown = down;
    if (! down)
    {
        auto copy = pedalHeld;
        pedalHeld.clear();
        for (int n : copy) synthNoteOffRaw (n);
    }
}

void Engine::noteOn (int note, float vel, int channel)
{
    vel = clampf (vel, 0.f, 1.f);
    if (vel <= 0.f) { noteOff (note); return; }
    pendingChannel = channel < 0 ? 0 : (channel > 15 ? 15 : channel);
    if (st.mpe && pendingChannel > 0)
    {
        chPress[pendingChannel] = 0.f;      // fresh note: expression starts from rest
    }
    userNoteOn (note, vel);
    pendingChannel = 0;
}

void Engine::setNoteBend (int ch, float v) { if (ch >= 0 && ch < 16) chBend[ch] = clampf (v, -1.f, 1.f); }
void Engine::setNotePressure (int ch, float v) { if (ch >= 0 && ch < 16) chPress[ch] = clampf (v, 0.f, 1.f); }
void Engine::setNoteSlide (int ch, float v) { if (ch >= 0 && ch < 16) chSlide[ch] = clampf (v, 0.f, 1.f); }

void Engine::noteOff (int note) { userNoteOff (note); }

void Engine::aftertouch (float v) { chanPress = clampf (v, 0.f, 1.f); }

void Engine::polyPressure (int note, float v)
{
    v = clampf (v, 0.f, 1.f);
    for (auto& vc : voice)
        if (vc.active && vc.note == note) vc.polyPress = v;
}

void Engine::allNotesOff()
{
    keysDown.clear(); arpHeld.clear(); arpSeq.clear(); arpSounding.clear(); monoStack.clear(); pedalHeld.clear();
    arpRunning = false; arpGateOpen = false;
    for (auto& v : voice) if (v.active) releaseVoice (v);
}

void Engine::userNoteOn (int note, float vel)
{
    const bool wasEmpty = keysDown.empty();
    keysDown.erase (std::remove_if (keysDown.begin(), keysDown.end(), [note] (const HeldNote& h) { return h.note == note; }), keysDown.end());
    keysDown.push_back ({ note, vel });
    if (st.arpOn)
    {
        if (st.arpHold && wasEmpty) arpHeld.clear();
        arpHeld.erase (std::remove_if (arpHeld.begin(), arpHeld.end(), [note] (const HeldNote& h) { return h.note == note; }), arpHeld.end());
        arpHeld.push_back ({ note, vel });
        rebuildArpSequence();
    }
    else
        synthNoteOn (note, vel);
}

void Engine::userNoteOff (int note)
{
    keysDown.erase (std::remove_if (keysDown.begin(), keysDown.end(), [note] (const HeldNote& h) { return h.note == note; }), keysDown.end());
    if (st.arpOn)
    {
        if (! st.arpHold)
        {
            arpHeld.erase (std::remove_if (arpHeld.begin(), arpHeld.end(), [note] (const HeldNote& h) { return h.note == note; }), arpHeld.end());
            rebuildArpSequence();
        }
    }
    else if (sustainDown)
        pedalHeld.push_back (note);
    else
        synthNoteOffRaw (note);
}

void Engine::synthNoteOn (int note, float vel)
{
    pedalHeld.erase (std::remove (pedalHeld.begin(), pedalHeld.end(), note), pedalHeld.end());
    const int nv = std::max (1, std::min (st.voices, kMaxVoices));
    if (st.mode == (int) PlayMode::Poly)
    {
        Voice* v = allocate (note);
        startVoice (*v, note, vel, true, 0.f, 0.f, true);
        return;
    }
    // mono / unison: note stack, last-note priority
    const bool anyGate = ! monoStack.empty();
    monoStack.erase (std::remove_if (monoStack.begin(), monoStack.end(), [note] (const HeldNote& h) { return h.note == note; }), monoStack.end());
    monoStack.push_back ({ note, vel });
    (void) nv;
    monoRetarget (! (anyGate && st.monoLegato));
}

void Engine::monoRetarget (bool retrigger)
{
    const int n = (st.mode == (int) PlayMode::Mono) ? 1 : std::max (1, std::min (st.voices, kMaxVoices));
    if (monoStack.empty())
    {
        for (auto& v : voice) if (v.active && v.gate) releaseVoice (v);
        return;
    }
    const HeldNote top = monoStack.back();
    for (int i = 0; i < kMaxVoices; ++i)
    {
        Voice& v = voice[(size_t) i];
        if (i >= n) { if (v.active && v.gate) releaseVoice (v); continue; }
        const float x = n > 1 ? (float) i / (float) (n - 1) * 2.f - 1.f : 0.f;
        const float det = x * st.unisonDetune * 0.5f;
        const float pan = x * st.stereoSpread;
        if (retrigger || ! v.active || ! v.gate)
            startVoice (v, top.note, top.vel, true, det, pan, true);
        else
        {
            v.note = top.note; v.vel = top.vel; v.detuneCents = det; v.pan = pan;
        }
    }
    lastNoteSemis = (float) top.note;
}

void Engine::synthNoteOffRaw (int note)
{
    if (st.mode == (int) PlayMode::Poly)
    {
        for (auto& v : voice)
            if (v.active && v.gate && v.note == note) releaseVoice (v);
        return;
    }
    const bool wasTop = ! monoStack.empty() && monoStack.back().note == note;
    monoStack.erase (std::remove_if (monoStack.begin(), monoStack.end(), [note] (const HeldNote& h) { return h.note == note; }), monoStack.end());
    if (monoStack.empty() || wasTop)
        monoRetarget (! st.monoLegato);
}

Engine::Voice* Engine::allocate (int note)
{
    const int nv = std::max (1, std::min (st.voices, kMaxVoices));
    // same note still ringing: reuse
    for (int i = 0; i < nv; ++i)
        if (voice[(size_t) i].active && voice[(size_t) i].note == note) return &voice[(size_t) i];
    for (int i = 0; i < nv; ++i)
        if (! voice[(size_t) i].active) return &voice[(size_t) i];
    Voice* best = nullptr;
    for (int i = 0; i < nv; ++i)             // oldest releasing voice
    {
        Voice& v = voice[(size_t) i];
        if (! v.gate && (best == nullptr || v.age < best->age)) best = &v;
    }
    if (best) return best;
    for (int i = 0; i < nv; ++i)             // oldest held voice
    {
        Voice& v = voice[(size_t) i];
        if (best == nullptr || v.age < best->age) best = &v;
    }
    return best;
}

void Engine::startVoice (Voice& v, int note, float vel, bool retrigger, float detune, float pan, bool glideFromLast)
{
    const bool fresh = ! v.active;
    v.note = note; v.vel = vel; v.age = ++ageCounter;
    v.gate = true; v.active = true; v.detuneCents = detune; v.pan = pan;
    v.channel = st.mpe && st.mode == (int) PlayMode::Poly ? pendingChannel : 0;
    if (fresh)
    {
        v.filt.reset(); v.fEnv.kill(); v.aEnv.kill(); v.hpState = 0.f; v.phase2 = 0.0;
        v.phase = (double) (rnd() >> 8) / 16777216.0;
        v.driftNow = v.driftTarget = 0.f;
        if (st.voiceModel != (int) VoiceModel::Dream)   // free-running analog oscillators
            v.phaseB = (double) (rnd() >> 8) / 16777216.0;
    }
    if (fresh || retrigger) v.polyPress = 0.f;
    if (glideFromLast && st.glide > 0.001f && lastNoteSemis > 0.f)
        v.curSemis = fresh || st.mode == (int) PlayMode::Poly ? lastNoteSemis : v.curSemis;
    else if (fresh || st.glide <= 0.001f)
        v.curSemis = (float) note;
    if (retrigger)
    {
        v.fEnv.gateOn(); v.aEnv.gateOn();
        v.lfoFade = 0.f;
        v.lfoFadeInc = st.lfoDelay > 0.002f ? (float) (1.0 / (st.lfoDelay * sr)) : 1.f;
        if (st.lfoDelay <= 0.002f) v.lfoFade = 1.f;
    }
    lastNoteSemis = (float) note;
}

void Engine::releaseVoice (Voice& v)
{
    v.gate = false;
    v.fEnv.gateOff();
    v.aEnv.gateOff();
}

// ------------------------------------------------------------------------------------------------
// arpeggiator
void Engine::rebuildArpSequence()
{
    arpSeq.clear();
    std::vector<HeldNote> base = arpHeld;
    const int mode = st.arpMode;
    if (mode != (int) ArpMode::AsPlayed)
        std::sort (base.begin(), base.end(), [] (const HeldNote& a, const HeldNote& b) { return a.note < b.note; });
    const int oct = std::max (1, std::min (st.arpOctaves, 4));
    if (mode == (int) ArpMode::Chord)
    {
        arpSeq = base; // chord: whole set is played each step, octave handled in the trigger
    }
    else
    {
        for (int o = 0; o < oct; ++o)
            for (auto& h : base)
                if (h.note + 12 * o <= 127) arpSeq.push_back ({ h.note + 12 * o, h.vel });
        if (mode == (int) ArpMode::Down)
            std::reverse (arpSeq.begin(), arpSeq.end());
        else if (mode == (int) ArpMode::UpDown && arpSeq.size() > 2)
        {
            const size_t n = arpSeq.size();
            for (size_t i = n - 2; i >= 1; --i) { arpSeq.push_back (arpSeq[i]); if (i == 1) break; }
        }
    }
    if (arpIndex >= (int) arpSeq.size()) arpIndex = 0;
    arpLastMode = mode; arpLastOct = oct;
}

void Engine::clearArpSounding()
{
    for (int n : arpSounding) synthNoteOffRaw (n);
    arpSounding.clear();
    arpGateOpen = false;
}

void Engine::arpStop()
{
    clearArpSounding();
    arpRunning = false;
    arpIndex = 0;
}

void Engine::arpStart (double beatNow)
{
    arpRunning = true;
    arpIndex = 0; arpDir = 1;
    const double step = arpStepBeats (st.arpRate);
    if (hostPresent && hostPlaying)
    {
        const long k = (long) std::ceil (beatNow / step - 1e-6);
        arpStepCount = k;
        nextTrigBeat = (double) k * step + ((k & 1) ? st.arpSwing * step : 0.0);
    }
    else
    {
        arpStepCount = 0;
        nextTrigBeat = beatNow;
    }
}

void Engine::arpTick (double b)
{
    // state transitions
    if (st.arpOn != lastArpOn)
    {
        lastArpOn = st.arpOn;
        if (st.arpOn)
        {
            monoStack.clear(); pedalHeld.clear();
            for (auto& v : voice) if (v.active && v.gate) releaseVoice (v);
            arpHeld = keysDown;
            rebuildArpSequence();
        }
        else
        {
            arpStop();
            arpHeld.clear();
            for (auto& k : keysDown) synthNoteOn (k.note, k.vel);
        }
    }
    if (! st.arpOn) return;
    if (st.arpHold != lastArpHold)
    {
        lastArpHold = st.arpHold;
        if (! st.arpHold) { arpHeld = keysDown; rebuildArpSequence(); }
    }
    if (st.arpMode != arpLastMode || std::max (1, std::min (st.arpOctaves, 4)) != arpLastOct) rebuildArpSequence();

    if (arpHeld.empty())
    {
        if (arpRunning) arpStop();
        return;
    }
    if (! arpRunning) arpStart (b);

    const double step = arpStepBeats (st.arpRate);
    // transport jumped (loop, locate, start/stop): re-align
    if (nextTrigBeat > b + step * 2.5 || b > nextTrigBeat + step * 2.5)
    {
        clearArpSounding();
        arpStart (b);
    }

    if (arpGateOpen && b >= gateOffBeat)
        clearArpSounding();

    int guard = 0;
    while (b >= nextTrigBeat && guard++ < 8)
    {
        clearArpSounding();
        if (arpSeq.empty()) break;
        const double sw = clampf (st.arpSwing, 0.f, 0.6f);
        const double interval = step * ((arpStepCount & 1) ? (1.0 - sw) : (1.0 + sw));
        const int oct = std::max (1, std::min (st.arpOctaves, 4));
        if (st.arpMode == (int) ArpMode::Chord)
        {
            const int shift = 12 * (int) (arpStepCount % oct);
            for (auto& h : arpSeq)
                if (h.note + shift <= 127) { synthNoteOn (h.note + shift, h.vel); arpSounding.push_back (h.note + shift); }
        }
        else
        {
            int idx = arpIndex % (int) arpSeq.size();
            if (st.arpMode == (int) ArpMode::Random) idx = (int) (rnd() >> 8) % (int) arpSeq.size();
            const HeldNote h = arpSeq[(size_t) idx];
            synthNoteOn (h.note, h.vel);
            arpSounding.push_back (h.note);
            arpIndex = (idx + 1) % (int) arpSeq.size();
        }
        arpGateOpen = true;
        gateOffBeat = nextTrigBeat + clampf (st.arpGate, 0.05f, 1.f) * interval * 0.98;
        nextTrigBeat += interval;
        ++arpStepCount;
    }
}

// ------------------------------------------------------------------------------------------------
// dsp helpers
float Engine::polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.f;
}

float Engine::envCoef (float seconds, double sr)
{
    return (float) (1.0 - std::exp (-1.0 / (std::max (0.0005, (double) seconds) * sr)));
}

void Engine::updateEnv (Env& e, float cA, float cD, float s, float cR, bool)
{
    switch (e.stage)
    {
        case Env::Idle: e.v = 0.f; break;
        case Env::Attack:
            e.v += (1.3f - e.v) * cA;
            if (e.v >= 1.f) { e.v = 1.f; e.stage = Env::Decay; }
            break;
        case Env::Decay:
            e.v += (s - e.v) * cD;
            if (std::fabs (e.v - s) < 1e-4f) { e.v = s; e.stage = Env::Sustain; }
            break;
        case Env::Sustain: e.v += (s - e.v) * 0.01f; break;
        case Env::Release:
            e.v -= e.v * cR;
            if (e.v < 1e-4f) { e.v = 0.f; e.stage = Env::Idle; }
            break;
    }
}

float Engine::lfoStep (double dt)
{
    lfoPhase += (float) dt;
    bool wrapped = false;
    if (lfoPhase >= 1.f) { lfoPhase -= std::floor (lfoPhase); wrapped = true; }
    if (wrapped) shValue = rndBi();
    const float p = lfoPhase;
    switch ((LfoWave) st.lfoWave)
    {
        case LfoWave::Triangle:    return 4.f * std::fabs (p - 0.5f) - 1.f;
        case LfoWave::Sine:        return std::sin (2.f * (float) kPi * p);
        case LfoWave::Square:      return p < 0.5f ? 1.f : -1.f;
        case LfoWave::SampleHold:  return shValue;
        case LfoWave::RampDown:    return 1.f - 2.f * p;
    }
    return 0.f;
}

void Engine::updateHpf()
{
    if (hpfCurrent == st.hpf) return;
    hpfCurrent = st.hpf;
    switch ((HpfMode) st.hpf)
    {
        case HpfMode::Boost: hpfL.setLowShelf (sr, 120.0, 5.0); break;
        case HpfMode::Flat:  hpfL.setIdentity(); break;
        case HpfMode::Mid:   hpfL.setHighPass (sr, 250.0, 0.707); break;
        case HpfMode::High:  hpfL.setHighPass (sr, 700.0, 0.707); break;
    }
}

void Engine::processChorus (float& l, float& r)
{
    Chorus& c = chorus;
    float tR1 = 0.f, tD1 = 0.f, tR2 = 0.f, tD2 = 0.f, tMix = 0.f;
    const bool m1 = st.chorus == (int) ChorusMode::I || st.chorus == (int) ChorusMode::IandII;
    const bool m2 = st.chorus == (int) ChorusMode::II || st.chorus == (int) ChorusMode::IandII;
    const bool mF = st.chorus == (int) ChorusMode::IandII;
    (void) m1; (void) m2;
    // Juno-style: I slow, II slower-but-deeper, I+II fast and shallow (vibrato-like)
    float rate = 0.513f, depthMs = 1.4f;
    if (st.chorus == (int) ChorusMode::II) { rate = 0.863f; depthMs = 1.9f; }
    else if (mF) { rate = 9.75f; depthMs = 0.35f; }
    if (st.chorus != (int) ChorusMode::Off) { tR1 = rate; tD1 = depthMs; tMix = st.chorusMix; }
    (void) tR2; (void) tD2;

    c.rate1 += (tR1 > 0.f ? tR1 - c.rate1 : 0.f) * 0.0004f;
    c.depth1 += (tD1 - c.depth1) * 0.0004f;
    c.mixSm += (tMix - c.mixSm) * 0.0008f;
    if (c.mixSm < 1e-4f && tMix < 1e-6f) c.mixSm = 0.f;

    c.ph1 += (double) c.rate1 / sr;
    if (c.ph1 >= 1.0) c.ph1 -= 1.0;
    const float tri = (float) (4.0 * std::fabs (c.ph1 - 0.5) - 1.0);

    const float mono = 0.5f * (l + r);
    c.buf[(size_t) c.w] = mono;
    const float centre = (float) (0.0035 * sr);
    const float dMs = (float) (0.001 * sr);
    const float dL = centre + tri * c.depth1 * dMs, dR = centre - tri * c.depth1 * dMs;
    auto read = [&] (float d)
    {
        const float pos = (float) c.w - d;
        int i0 = (int) std::floor (pos);
        const float fr = pos - (float) i0;
        const int a = i0 & c.mask, b = (i0 + 1) & c.mask;
        return c.buf[(size_t) a] * (1.f - fr) + c.buf[(size_t) b] * fr;
    };
    float wl = read (dL), wr = read (dR);
    // BBD-ish tone: two one-pole low-passes + a little soft saturation
    const float lpa = 1.f - std::exp (-2.f * (float) kPi * 8500.f / (float) sr);
    c.lpL[0] += (wl - c.lpL[0]) * lpa; c.lpL[1] += (c.lpL[0] - c.lpL[1]) * lpa; wl = std::tanh (c.lpL[1] * 1.2f) / 1.2f;
    c.lpR[0] += (wr - c.lpR[0]) * lpa; c.lpR[1] += (c.lpR[0] - c.lpR[1]) * lpa; wr = std::tanh (c.lpR[1] * 1.2f) / 1.2f;
    c.w = (c.w + 1) & c.mask;

    const float m = c.mixSm;
    l = l * (1.f - 0.4f * m) + wl * 0.8f * m;
    r = r * (1.f - 0.4f * m) + wr * 0.8f * m;
}

// ------------------------------------------------------------------------------------------------
// Classic voice models: two oscillators, the model's modulation path and filter, per-voice cards.
void Engine::renderClassicVoice (Voice& v, size_t vi, int pos, int sub, int os, double srO, float nyqO, float* vl, float* vr,
                                 float cFA, float cFD, float cFR, float cAA, float cAD, float cAR, float aSus, float res)
{
    const int vm = st.voiceModel;
    const bool jup = vm == (int) VoiceModel::Jupiter, pro = vm == (int) VoiceModel::Prophet;
    const bool ob = vm == (int) VoiceModel::OB, cs = vm == (int) VoiceModel::CS;
    const float vint = clampf (st.vintage, 0.f, 1.f);
    const float ch = clampf (st.modelChar, 0.f, 1.f);
    const float xm = clampf (st.xmod, 0.f, 1.f);
    const float touch = clampf (st.touch, 0.f, 1.f);
    const float lvl2 = clampf (st.osc2Level, 0.f, 1.f);
    const int w2 = std::max (0, std::min (st.osc2Wave, 4));

    if (st.glide > 0.001f)
    {
        const float a = 1.f - std::exp (-4.f * (float) sub / (st.glide * (float) sr));
        v.curSemis += ((float) v.note - v.curSemis) * a;
    }
    else v.curSemis = (float) v.note;

    if (((ageCounter + vi * 7 + (uint64_t) pos) & 0x3ff) == 0) v.driftTarget = rndBi();
    v.driftNow += (v.driftTarget - v.driftNow) * 0.002f;
    // VCO models drift more than the Juno DCO; the OB's discrete VCOs most of all
    const float driftCents = (v.driftNow * 6.f + v.driftOffset) * st.drift * (ob ? 2.2f : (cs ? 1.4f : 1.7f));

    v.lfoFade = std::min (1.f, v.lfoFade + v.lfoFadeInc * (float) sub);
    const float lfoV = lfoValue * v.lfoFade;
    const int mch = st.mpe ? v.channel : 0;
    const float press = std::max (st.mpe && mch > 0 ? 0.f : chanPress, v.polyPress);
    // CS-style touch: aftertouch also deepens the vibrato
    const float vibSemis = lfoV * (st.lfoPitch + wheel * 0.8f + (cs ? press * touch * 0.6f : 0.f));
    const float mpeBend = (st.mpe && mch > 0) ? chBend[mch] * st.mpeBendRange : 0.f;
    const float mpePress = (st.mpe && mch > 0) ? chPress[mch] * st.mpePressure : 0.f;
    const float mpeSlide = (st.mpe && mch > 0) ? (chSlide[mch] - 0.5f) * 2.f * st.mpeSlide : 0.f;
    const float octShift = (st.range == 0) ? -12.f : (st.range == 2 ? 12.f : 0.f);
    const float common = v.curSemis + octShift + st.tuneCents * 0.01f + (v.detuneCents + driftCents) * 0.01f
                         + bend * st.bendRange + mpeBend + vibSemis;
    const float semis1 = common + v.cardDet * vint * 0.05f;
    const float semis2 = common + st.osc2Semi + st.osc2Fine * 0.01f + v.cardDet2 * vint * 0.05f;
    const double inc1Base = std::min (0.45, 440.0 * std::pow (2.0, ((double) semis1 - 69.0) / 12.0) / srO);
    const double incB = std::min (0.45, 440.0 * std::pow (2.0, ((double) semis2 - 69.0) / 12.0) / srO);

    const float pwBase = clampf (st.pulseWidth + lfoV * st.pwmDepth * 0.42f, 0.05f, 0.95f);

    // filter cutoff (control rate)
    float oct = st.filterEnv * v.fEnv.v * 5.f
              + (st.lfoFilter + wheel * 1.0f) * lfoV
              + st.keyTrack * ((float) v.note - 60.f) / 12.f
              + st.velFilter * (v.vel - 0.5f) * 3.f
              + mpePress + mpeSlide
              + v.cardCut * vint * 0.35f
              + press * touch * (cs ? 2.5f : 1.5f)
              + (cs ? touch * (v.vel - 0.5f) * 2.f : 0.f);   // CS initial-touch brilliance
    float fc = cutoffSm * std::exp2 (oct);
    fc = clampf (fc, 20.f, std::min (20000.f, nyqO));
    const float g = (float) std::tan (kPi * (double) fc / srO);
    const float gMax = (float) std::tan (kPi * 0.45);
    float gHp = 0.f;
    if (cs)
    {
        const float fh = clampf (20.f * std::exp2 (ch * 7.f + st.keyTrack * ((float) v.note - 60.f) / 12.f), 15.f, nyqO * 0.8f);
        gHp = (float) std::tan (kPi * (double) fh / srO);
    }

    // Prophet Poly-Mod destination weights: Freq A -> PW A -> Filter
    const float wFreq = pro ? std::max (0.f, 1.f - 2.f * ch) : 0.f;
    const float wPw = pro ? 1.f - std::fabs (2.f * ch - 1.f) : 0.f;
    const float wFilt = pro ? std::max (0.f, 2.f * ch - 1.f) : 0.f;

    // voice card: envelope speed and level
    const float envScale = 1.f / (1.f + v.cardEnv * vint * 0.18f);
    const float fa = std::min (1.f, cFA * envScale), fd = std::min (1.f, cFD * envScale), fr = std::min (1.f, cFR * envScale);
    const float aa = std::min (1.f, cAA * envScale), ad = std::min (1.f, cAD * envScale), ar = std::min (1.f, cAR * envScale);
    const float velGain = 1.f - st.velAmp + st.velAmp * v.vel;
    const float trem = 1.f - st.lfoAmp * (0.5f + 0.5f * lfoV);
    const float cardGain = 1.f + v.cardGain * vint * 0.11f;
    const float touchAmp = 1.f + (cs ? press * touch * 0.25f : 0.f);
    const float modelGain = jup ? 1.0f : (pro ? 0.95f : (ob ? 1.25f : 1.0f));
    const float gl = std::cos ((v.pan + 1.f) * (float) kPi * 0.25f) * 1.4142f;
    const float gr = std::sin ((v.pan + 1.f) * (float) kPi * 0.25f) * 1.4142f;
    const float osInv = 1.f / (float) os;

    for (int i = 0; i < sub; ++i)
    {
        updateEnv (v.fEnv, fa, fd, st.fS, fr);
        updateEnv (v.aEnv, aa, ad, aSus, ar);
        const float ampNow = v.aEnv.v * velGain * trem * cardGain * touchAmp * 1.6f;
        // filter env -> osc 1 pitch (Prophet: the Poly-Mod envelope source, sent to the PM destination)
        const float envMod = st.modEnv * v.fEnv.v;
        const double envF = (! pro && std::fabs (envMod) > 1e-5f) ? (double) std::exp2 (envMod * 2.f) : 1.0;
        float acc = 0.f;

        for (int o = 0; o < os; ++o)
        {
            // --- oscillator 2 / Osc B
            const double pB = v.phaseB;
            float b = 0.f;
            switch ((Osc2Wave) w2)
            {
                case Osc2Wave::Saw:      b = (float) (2.0 * pB - 1.0 - polyBlep (pB, incB)); break;
                case Osc2Wave::Pulse:
                {
                    double q = pB - 0.5; if (q < 0.0) q += 1.0;
                    b = (pB < 0.5 ? 1.f : -1.f) + polyBlep (pB, incB) - polyBlep (q, incB);
                    break;
                }
                case Osc2Wave::Triangle: b = (float) (4.0 * std::fabs (pB - 0.5) - 1.0); break;
                case Osc2Wave::Sine:     b = std::sin (2.f * (float) kPi * (float) pB); break;
                case Osc2Wave::Noise:    b = rndBi(); break;
            }

            // --- osc 1 frequency, pulse width and filter modulation
            double inc1 = inc1Base * envF;
            float pw = pwBase, gNow = g;
            if ((jup || ob) && xm > 0.0005f)
                inc1 *= (double) std::exp2 (xm * 3.f * b);                  // cross-mod: VCO2 -> VCO1 FM
            else if (pro)
            {
                // Poly-Mod sources: Osc B (audio rate, up to +-4 oct on Freq A) and the filter envelope (+-2 oct)
                const float pmB = xm * b, pm = pmB + envMod;
                if (std::fabs (pm) > 1e-5f)
                {
                    if (wFreq > 0.f) inc1 *= (double) std::exp2 ((pmB * 4.f + envMod * 2.f) * wFreq);
                    if (wPw > 0.f) pw = clampf (pw + pm * wPw * 0.45f, 0.03f, 0.97f);
                    if (wFilt > 0.f) gNow = std::min (gMax, g * std::exp2 ((pmB * 4.f + envMod * 3.f) * wFilt));
                }
            }
            inc1 = std::min (0.45, std::max (1.0e-7, inc1));

            // --- osc 1
            const double p = v.phase;
            float s1 = 0.f;
            if (st.saw > 0.001f)
            {
                float sw = (float) (2.0 * p - 1.0 - polyBlep (p, inc1));
                if (pro || ob) sw -= 0.12f * sw * sw * sw;                   // VCO ramp curvature
                s1 += st.saw * sw;
            }
            if (st.pulse > 0.001f)
            {
                double q = p - pw; if (q < 0.0) q += 1.0;
                float pu = p < pw ? 1.f : -1.f;
                pu += polyBlep (p, inc1) - polyBlep (q, inc1);
                s1 += st.pulse * pu;
            }
            float s = s1 + lvl2 * b;
            if (cs && xm > 0.0005f)
            {
                // with saw and pulse both off, the ring modulator still gets a raw ramp from osc 1
                const float ring = (st.saw <= 0.001f && st.pulse <= 0.001f ? (float) (2.0 * p - 1.0) : s1) * b * 1.5f;
                s = s * (1.f - xm) + ring * xm;                             // ring modulator
            }
            if (st.sub > 0.001f)
            {
                const float sg = v.subState ? 1.f : -1.f;
                s += st.sub * (st.osc1Sync ? sg : sg + (p < 0.5 ? sg : -sg) * polyBlep (p, inc1));
            }
            if (st.noise > 0.001f) s += st.noise * rndBi();

            // --- advance (osc 1 hard-synced to osc 2 when Sync is on)
            v.phase += inc1;
            if (v.phase >= 1.0) { v.phase -= std::floor (v.phase); if (! st.osc1Sync) v.subState = ! v.subState; }
            v.phaseB += incB;
            if (v.phaseB >= 1.0)
            {
                v.phaseB -= 1.0;
                if (st.osc1Sync)
                {
                    v.phase = (v.phaseB / incB) * inc1;
                    if (v.phase >= 1.0) v.phase -= std::floor (v.phase);
                    v.subState = ! v.subState;
                }
            }

            acc += v.filt.processClassic (s * 0.3f * modelGain, gNow, res, st.drive, vm, ch, gHp);
        }
        const float out = acc * osInv * ampNow;
        for (int o = 0; o < os; ++o)
        {
            vl[i * os + o] += out * gl;
            vr[i * os + o] += out * gr;
        }
    }
}

// ------------------------------------------------------------------------------------------------
void Engine::render (float* left, float* right, int n)
{
    updateHpf();
    const int osIdx = std::max (0, std::min (st.oversample, 2));
    const int os = 1 << osIdx;
    if (osIdx != lastOs)
    {
        for (auto& hb : hbA) hb.reset();
        for (auto& hb : hbB) hb.reset();
        for (auto& d : delayBuf) for (auto& v : d) v = 0.f;
        lastOs = osIdx;
    }
    const int alignDelay = osIdx == 0 ? kLatencySamples : (osIdx == 1 ? kLatencySamples - 8 : 0);
    const double srO = sr * os;
    const float nyqO = (float) (srO * 0.45);

    int pos = 0;
    while (pos < n)
    {
        const int sub = std::min (kSub, n - pos);
        const double dtBeats = bpm / 60.0 * (double) sub / sr;

        // arp / transport (host ppq is re-synced every block)
        beatPos += dtBeats;
        arpTick (beatPos);

        // global controls
        cutoffSm += (st.cutoff - cutoffSm) * 0.2f;
        resSm += (st.resonance - resSm) * 0.2f;
        volSm += (st.volume - volSm) * 0.1f;
        lfoValue = lfoStep ((double) st.lfoRate * sub / sr);

        const float cFA = envCoef (st.fA / 1.47f, sr), cFD = envCoef (st.fD / 4.6f, sr), cFR = envCoef (st.fR / 4.6f, sr);
        const float aAt = st.gateMode ? 0.002f : st.aA, aDt = st.gateMode ? 0.01f : st.aD, aRt = st.gateMode ? 0.006f : st.aR;
        const float aSus = st.gateMode ? 1.f : st.aS;
        const float cAA = envCoef (aAt / 1.47f, sr), cAD = envCoef (aDt / 4.6f, sr), cAR = envCoef (aRt / 4.6f, sr);
        const float res = clampf (resSm, 0.f, 1.f);
        const bool ladderModel = st.filterModel <= (int) FilterModel::OTA12;
        const float resComp = ladderModel ? 1.f + res * 0.5f : 1.f;
        const float octShift = (st.range == 0) ? -12.f : (st.range == 2 ? 12.f : 0.f);
        const int model = std::max (0, std::min (st.oscModel, 3));
        const float shape = clampf (st.oscShape, 0.f, 1.f);

        float vl[kSub * 4] = {}, vr[kSub * 4] = {};
        const bool classic = st.voiceModel > (int) VoiceModel::Dream && st.voiceModel <= (int) VoiceModel::CS;
        for (size_t vi = 0; vi < voice.size(); ++vi)
        {
            Voice& v = voice[vi];
            if (! v.active) continue;
            if (classic)
            {
                renderClassicVoice (v, vi, pos, sub, os, srO, nyqO, vl, vr, cFA, cFD, cFR, cAA, cAD, cAR, aSus, res);
                if (v.aEnv.stage == Env::Idle && ! v.gate) { v.active = false; v.aEnv.kill(); v.fEnv.kill(); }
                continue;
            }

            if (st.glide > 0.001f)
            {
                const float a = 1.f - std::exp (-4.f * (float) sub / (st.glide * (float) sr));
                v.curSemis += ((float) v.note - v.curSemis) * a;
            }
            else v.curSemis = (float) v.note;

            if (((ageCounter + vi * 7 + (uint64_t) pos) & 0x3ff) == 0) v.driftTarget = rndBi();
            v.driftNow += (v.driftTarget - v.driftNow) * 0.002f;
            const float driftCents = (v.driftNow * 6.f + v.driftOffset) * st.drift * (model == (int) OscModel::VCO ? 2.5f : 1.f);

            v.lfoFade = std::min (1.f, v.lfoFade + v.lfoFadeInc * (float) sub);
            const float lfoV = lfoValue * v.lfoFade;
            const float vibSemis = lfoV * (st.lfoPitch + wheel * 0.8f);
            const int ch = st.mpe ? v.channel : 0;
            const float mpeBend = (st.mpe && ch > 0) ? chBend[ch] * st.mpeBendRange : 0.f;
            const float mpePress = (st.mpe && ch > 0) ? chPress[ch] * st.mpePressure : 0.f;
            const float mpeSlide = (st.mpe && ch > 0) ? (chSlide[ch] - 0.5f) * 2.f * st.mpeSlide : 0.f;
            const float semis = v.curSemis + octShift + st.tuneCents * 0.01f + (v.detuneCents + driftCents) * 0.01f
                                + bend * st.bendRange + mpeBend + vibSemis;
            const double freq = 440.0 * std::pow (2.0, ((double) semis - 69.0) / 12.0);
            const double inc = std::min (0.45, freq / srO);
            const double ratio = model == (int) OscModel::Sync ? std::pow (2.0, (double) shape * 3.0) : (model == (int) OscModel::DCO ? 1.0052 : 1.0);
            const double inc2 = std::min (0.45, inc * ratio);

            const float pw = clampf (st.pulseWidth + lfoV * st.pwmDepth * 0.42f, 0.05f, 0.95f);

            float oct = st.filterEnv * v.fEnv.v * 5.f
                      + (st.lfoFilter + wheel * 1.0f) * lfoV
                      + st.keyTrack * ((float) v.note - 60.f) / 12.f
                      + st.velFilter * (v.vel - 0.5f) * 3.f
                      + mpePress + mpeSlide;
            float fc = cutoffSm * std::exp2 (oct);
            fc = clampf (fc, 20.f, std::min (20000.f, nyqO));
            const float g = (float) std::tan (kPi * (double) fc / srO);

            const float velGain = 1.f - st.velAmp + st.velAmp * v.vel;
            const float trem = 1.f - st.lfoAmp * (0.5f + 0.5f * lfoV);
            const float gl = std::cos ((v.pan + 1.f) * (float) kPi * 0.25f) * 1.4142f;
            const float gr = std::sin ((v.pan + 1.f) * (float) kPi * 0.25f) * 1.4142f;
            const float fmIndex = shape * 5.f;

            for (int i = 0; i < sub; ++i)
            {
                updateEnv (v.fEnv, cFA, cFD, st.fS, cFR);
                updateEnv (v.aEnv, cAA, cAD, aSus, cAR);
                const float ampNow = v.aEnv.v * velGain * trem * 1.6f;
                float acc = 0.f;

                for (int o = 0; o < os; ++o)
                {
                    const double p = v.phase;
                    float s = 0.f;
                    switch ((OscModel) model)
                    {
                        case OscModel::DCO:
                        case OscModel::VCO:
                        {
                            if (st.saw > 0.001f)
                            {
                                float sw = (float) (2.0 * p - 1.0 - polyBlep (p, inc));
                                if (model == (int) OscModel::VCO) sw = sw - 0.18f * sw * sw * sw;   // analog slope curvature
                                s += st.saw * sw;
                            }
                            if (st.pulse > 0.001f)
                            {
                                double q = p - pw; if (q < 0.0) q += 1.0;
                                float pu = p < pw ? 1.f : -1.f;
                                pu += polyBlep (p, inc) - polyBlep (q, inc);
                                s += st.pulse * pu;
                            }
                            if (model == (int) OscModel::DCO && shape > 0.001f)
                            {
                                const double p2 = v.phase2;
                                s += shape * 0.7f * (float) (2.0 * p2 - 1.0 - polyBlep (p2, inc2));
                            }
                            else if (model == (int) OscModel::VCO && shape > 0.001f)
                                s += shape * 0.9f * (float) (4.0 * std::fabs (p - 0.5) - 1.0);
                            break;
                        }
                        case OscModel::Sync:
                        {
                            const double p2 = v.phase2;
                            if (st.saw > 0.001f) s += st.saw * (float) (2.0 * p2 - 1.0 - polyBlep (p2, inc2));
                            if (st.pulse > 0.001f)
                            {
                                double q = p2 - pw; if (q < 0.0) q += 1.0;
                                float pu = p2 < pw ? 1.f : -1.f;
                                pu += polyBlep (p2, inc2) - polyBlep (q, inc2);
                                s += st.pulse * pu;
                            }
                            break;
                        }
                        case OscModel::DigitalFM:
                        {
                            const float mod = std::sin (2.f * (float) kPi * (float) v.phase2);
                            if (st.saw > 0.001f) s += st.saw * 1.2f * std::sin (2.f * (float) kPi * (float) p + fmIndex * mod);
                            if (st.pulse > 0.001f)
                            {
                                double q = p - pw; if (q < 0.0) q += 1.0;
                                float pu = p < pw ? 1.f : -1.f;
                                pu += polyBlep (p, inc) - polyBlep (q, inc);
                                s += st.pulse * pu;
                            }
                            break;
                        }
                    }
                    if (st.sub > 0.001f)
                    {
                        const float sg = v.subState ? 1.f : -1.f;
                        s += st.sub * (sg + (p < 0.5 ? sg : -sg) * polyBlep (p, inc));
                    }
                    if (st.noise > 0.001f) s += st.noise * rndBi();

                    v.phase += inc;
                    bool wrapped = false;
                    if (v.phase >= 1.0) { v.phase -= 1.0; v.subState = ! v.subState; wrapped = true; }
                    v.phase2 += (model == (int) OscModel::DigitalFM ? inc : inc2);
                    if (v.phase2 >= 1.0) v.phase2 -= 1.0;
                    if (wrapped && model == (int) OscModel::Sync) v.phase2 = (v.phase / inc) * inc2;

                    acc += v.filt.process (s * 0.35f * resComp, g, res, st.drive, st.filterModel, st.filterMorph);
                }
                const float out = acc / (float) os * ampNow;
                for (int o = 0; o < os; ++o)
                {
                    vl[i * os + o] += out * gl;
                    vr[i * os + o] += out * gr;
                }
            }
            if (v.aEnv.stage == Env::Idle && ! v.gate)
            {
                v.active = false;
                v.aEnv.kill(); v.fEnv.kill();
            }
        }

        for (int i = 0; i < sub; ++i)
        {
            float lr[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float* src = ch == 0 ? vl : vr;
                float y = 0.f;
                if (os == 1) y = src[i];
                else if (os == 2)
                {
                    float o;
                    for (int k = 0; k < 2; ++k) if (hbB[ch].push (src[i * 2 + k], o)) y = o;
                }
                else
                {
                    float o, m;
                    for (int k = 0; k < 4; ++k)
                        if (hbA[ch].push (src[i * 4 + k], m))
                            if (hbB[ch].push (m, o)) y = o;
                }
                // fixed-latency alignment
                delayBuf[ch][delayPos & 31] = y;
                lr[ch] = delayBuf[ch][(delayPos - alignDelay) & 31];
            }
            ++delayPos;
            float l = lr[0], r = lr[1];
            l = hpfL.process (0, l); r = hpfL.process (1, r);
            processChorus (l, r);
            l = std::tanh (l * volSm * 0.9f);
            r = std::tanh (r * volSm * 0.9f);
            if (! std::isfinite (l)) l = 0.f;
            if (! std::isfinite (r)) r = 0.f;
            left[pos + i] = l; right[pos + i] = r;
            const float a = std::max (std::fabs (l), std::fabs (r));
            peak = std::max (a, peak * 0.9995f);
        }
        pos += sub;
    }
}

} // namespace dream
