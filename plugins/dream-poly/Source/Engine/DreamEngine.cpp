#include "DreamEngine.h"
#include <algorithm>

namespace dream {

static inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float flush (float v) { return (std::fabs (v) < 1e-20f) ? 0.f : v; }
static constexpr int kSub = 8; // control-rate block (samples)

// ------------------------------------------------------------------------------------------------
float Engine::Ladder::process (float x, float g, float k, float drive)
{
    const float G = g / (1.f + g), G2 = G * G, G4 = G2 * G2, beta = 1.f / (1.f + g);
    const float S = beta * (G * G2 * s[0] + G2 * s[1] + G * s[2] + s[3]);
    float u = (x - k * S) / (1.f + k * G4);
    const float d = 1.f + drive * 3.f;
    u = std::tanh (u * d) / d;
    float in = u;
    for (int i = 0; i < 4; ++i)
    {
        const float v = (in - s[i]) * G;
        const float y = v + s[i];
        s[i] = flush (y + v);
        in = y;
    }
    if (! std::isfinite (in)) { reset(); return 0.f; }
    return in;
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
        voice[i] = v;
    }
    monoStack.clear(); pedalHeld.clear(); keysDown.clear(); arpHeld.clear(); arpSeq.clear(); arpSounding.clear();
    arpRunning = false; arpGateOpen = false; arpLatched = false; lastArpOn = st.arpOn; lastArpHold = st.arpHold;
    sustainDown = false; bend = 0.f; wheel = 0.f;
    cutoffSm = st.cutoff; resSm = st.resonance; volSm = st.volume;
    hpfL.reset(); hpfCurrent = -1; lfoPhase = 0.f; lfoValue = 0.f; shValue = 0.f;
    chorus.clear(); peak = 0.f; ageCounter = 0;
}

void Engine::setTransport (double newBpm, double ppq, bool playing, bool haveHost)
{
    bpm = (newBpm > 20.0 && newBpm < 400.0) ? newBpm : 120.0;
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

void Engine::noteOn (int note, float vel)
{
    vel = clampf (vel, 0.f, 1.f);
    if (vel <= 0.f) { noteOff (note); return; }
    userNoteOn (note, vel);
}

void Engine::noteOff (int note) { userNoteOff (note); }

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
    if (fresh)
    {
        v.ladder.reset(); v.fEnv.kill(); v.aEnv.kill(); v.hpState = 0.f;
        v.phase = (double) (rnd() >> 8) / 16777216.0;
        v.driftNow = v.driftTarget = 0.f;
    }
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
void Engine::render (float* left, float* right, int n)
{
    updateHpf();
    const float nyq = (float) (sr * 0.45);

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
        const float lfoRaw = lfoStep ((double) st.lfoRate * sub / sr);
        lfoValue = lfoRaw;

        // per-voice setup (control rate)
        const float cFA = envCoef (st.fA / 1.47f, sr), cFD = envCoef (st.fD / 4.6f, sr), cFR = envCoef (st.fR / 4.6f, sr);
        const float aAt = st.gateMode ? 0.002f : st.aA, aDt = st.gateMode ? 0.01f : st.aD, aRt = st.gateMode ? 0.006f : st.aR;
        const float aSus = st.gateMode ? 1.f : st.aS;
        const float cAA = envCoef (aAt / 1.47f, sr), cAD = envCoef (aDt / 4.6f, sr), cAR = envCoef (aRt / 4.6f, sr);
        const float k = clampf (resSm, 0.f, 1.f) * 4.1f;
        const float resComp = 1.f + resSm * 0.5f;
        const float octShift = (st.range == 0) ? -12.f : (st.range == 2 ? 12.f : 0.f);

        float vl[kSub] = {}, vr[kSub] = {};
        for (size_t vi = 0; vi < voice.size(); ++vi)
        {
            Voice& v = voice[vi];
            if (! v.active) continue;

            // glide
            if (st.glide > 0.001f)
            {
                const float a = 1.f - std::exp (-4.f * (float) sub / (st.glide * (float) sr));
                v.curSemis += ((float) v.note - v.curSemis) * a;
            }
            else v.curSemis = (float) v.note;

            // drift: slow random walk
            if (((ageCounter + vi * 7 + (uint64_t) pos) & 0x3ff) == 0) v.driftTarget = rndBi();
            v.driftNow += (v.driftTarget - v.driftNow) * 0.002f;
            const float driftCents = (v.driftNow * 6.f + v.driftOffset) * st.drift;

            v.lfoFade = std::min (1.f, v.lfoFade + v.lfoFadeInc * (float) sub);
            const float lfoV = lfoValue * v.lfoFade;
            const float vibSemis = lfoV * (st.lfoPitch + wheel * 0.8f);
            const float semis = v.curSemis + octShift + st.tuneCents * 0.01f + (v.detuneCents + driftCents) * 0.01f
                                + bend * st.bendRange + vibSemis;
            const double freq = 440.0 * std::pow (2.0, ((double) semis - 69.0) / 12.0);
            const double inc = std::min (0.45, freq / sr);

            const float pw = clampf (st.pulseWidth + lfoV * st.pwmDepth * 0.42f, 0.05f, 0.95f);

            // filter coefficients (control rate, using envelope value at start of block)
            float oct = st.filterEnv * v.fEnv.v * 5.f
                      + (st.lfoFilter + wheel * 1.0f) * lfoV
                      + st.keyTrack * ((float) v.note - 60.f) / 12.f
                      + st.velFilter * (v.vel - 0.5f) * 3.f;
            float fc = cutoffSm * std::exp2 (oct);
            fc = clampf (fc, 20.f, std::min (20000.f, nyq));
            const float g = (float) std::tan (kPi * (double) fc / sr);

            const float velGain = 1.f - st.velAmp + st.velAmp * v.vel;
            const float trem = 1.f - st.lfoAmp * (0.5f + 0.5f * lfoV);
            const float gl = std::cos ((v.pan + 1.f) * (float) kPi * 0.25f) * 1.4142f;
            const float gr = std::sin ((v.pan + 1.f) * (float) kPi * 0.25f) * 1.4142f;

            for (int i = 0; i < sub; ++i)
            {
                updateEnv (v.fEnv, cFA, cFD, st.fS, cFR);
                updateEnv (v.aEnv, cAA, cAD, aSus, cAR);

                const double p = v.phase;
                float s = 0.f;
                if (st.saw > 0.001f)
                    s += st.saw * (float) (2.0 * p - 1.0 - polyBlep (p, inc));
                if (st.pulse > 0.001f)
                {
                    double q = p - pw; if (q < 0.0) q += 1.0;
                    float pu = p < pw ? 1.f : -1.f;
                    pu += polyBlep (p, inc) - polyBlep (q, inc);
                    s += st.pulse * pu;
                }
                if (st.sub > 0.001f)
                {
                    const float sg = v.subState ? 1.f : -1.f;
                    const float sq = sg + (p < 0.5 ? sg : -sg) * polyBlep (p, inc);
                    s += st.sub * sq;
                }
                if (st.noise > 0.001f) s += st.noise * rndBi();

                v.phase += inc;
                if (v.phase >= 1.0) { v.phase -= 1.0; v.subState = ! v.subState; }

                const float y = v.ladder.process (s * 0.35f * resComp, g, k, st.drive);
                const float out = y * v.aEnv.v * velGain * trem * 1.6f;
                vl[i] += out * gl;
                vr[i] += out * gr;
            }
            if (v.aEnv.stage == Env::Idle && ! v.gate)
            {
                v.active = false;
                v.aEnv.kill(); v.fEnv.kill();
            }
        }

        for (int i = 0; i < sub; ++i)
        {
            float l = vl[i], r = vr[i];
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
