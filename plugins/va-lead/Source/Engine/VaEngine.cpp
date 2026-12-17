#include "VaEngine.h"

namespace va
{
namespace
{
inline float lfoWave(int shape, float ph, float sh, float nxt)
{
    switch (shape)
    {
        case LS_SINE: return std::sin(kTwoPi * ph);
        case LS_TRI: return 1.f - 4.f * std::fabs(ph - 0.5f);
        case LS_SAWUP: return 2.f * ph - 1.f;
        case LS_SAWDN: return 1.f - 2.f * ph;
        case LS_SQUARE: return ph < 0.5f ? 1.f : -1.f;
        case LS_SH: return sh;
        default: { const float t = ph * ph * (3.f - 2.f * ph); return sh + (nxt - sh) * t; }
    }
}
inline float pitchMod(float sum) { return (sum < 0 ? -1.f : 1.f) * sum * sum * 24.f; }
const double kArpStepBeats[10] = { 1.0, 2.0 / 3.0, 0.5, 0.75, 1.0 / 3.0, 0.25, 0.375, 1.0 / 6.0, 0.125, 1.0 / 12.0 };
} // namespace

VaEngine::VaEngine()
{
    const auto d = defaultValues();
    std::copy(d.begin(), d.end(), p);
    rng.seed(0xC0FFEEu);
    for (int i = 0; i < kMaxVoices; ++i) voices[i].rng.seed(0x1234567u + 7919u * (unsigned) i);
    // worst case: 128 held notes x 4 octaves, up/down roughly doubles it
    noteStack.reserve(128); held.reserve(128);
    arpBase.reserve(128); arpUp.reserve(512); seq.reserve(1024); arpToPlay.reserve(512);
    arpPrevNotes.reserve(16); arpNewNotes.reserve(512);
}

void VaEngine::prepare(double sampleRate, int maxBlock)
{
    sr = (float) sampleRate;
    envReady = false;
    mixL.assign((size_t) std::max(maxBlock, kCtl) + kCtl, 0.f);
    mixR = mixL;
    fx.prepare(sampleRate);
    reset();
}

void VaEngine::reset()
{
    for (auto& v : voices)
    {
        v.active = false; v.gate = false;
        for (auto& e : v.env) { e.stage = Envelope::Idle; e.level = 0.f; }
        for (auto& f : v.filt) f.reset();
        for (int o = 0; o < kNumOsc; ++o) for (int u = 0; u < kMaxUni; ++u) v.ph[o][u] = v.rng.uni();
    }
    fx.reset();
    noteStack.clear(); held.clear(); seq.clear();
    arpNumPlaying = 0; arpBeat = 0.0; arpStep = 0; arpSeqPos = 0; arpDir = 1; arpOffBeat = -1.0; arpWasOn = false; arpActive = false;
    sustainDown = false; masterSmooth = p[G_GAIN];
    std::fill(std::begin(scopeBuf), std::end(scopeBuf), 0.f);
}

void VaEngine::setParams(const float* all)
{
    // refresh envelope coefficients only when they changed
    bool changed[kNumEnv] = {};
    for (int e = 0; e < kNumEnv; ++e)
        for (int k = 0; k < 4; ++k) if (p[envP(e, k)] != all[envP(e, k)]) changed[e] = true;
    std::copy(all, all + kNumParams, p);
    for (int e = 0; e < kNumEnv; ++e)
        if (changed[e] || !envReady)
            for (auto& v : voices) v.env[e].set(p[envP(e, E_A)], p[envP(e, E_D)], p[envP(e, E_S)], p[envP(e, E_R)], sr);
    envReady = true;
}

void VaEngine::setTransport(double b, double ppq, bool playing)
{
    bpm = b > 1.0 ? b : 120.0;
    hostPpq = ppq;
    // host transport stopped: drop notes latched by Arp Hold once no key is physically down,
    // so a held arp doesn't keep running after the user presses Stop
    if (prevHostPlaying && !playing && p[kArpBase + A_ON] > 0.5f && p[kArpBase + A_HOLD] > 0.5f && arpLastHeldCount == 0)
    {
        held.clear(); arpHeldRelease = false;
        arpStopNote();
    }
    prevHostPlaying = playing;
    hostPlaying = playing;
    fx.setTempo(bpm);
}

int VaEngine::activeVoices() const
{
    int c = 0;
    for (auto& v : voices) c += v.active ? 1 : 0;
    return c;
}

// ------------------------------------------------------------------ notes

void VaEngine::noteOn(int note, float vel)
{
    if (p[kArpBase + A_ON] > 0.5f)
    {
        if (p[kArpBase + A_HOLD] > 0.5f && arpHeldRelease) held.clear();
        arpHeldRelease = false;
        for (auto it = held.begin(); it != held.end(); ++it) if (it->note == note) { held.erase(it); break; }
        held.push_back({ note, vel });
        arpLastHeldCount++;
        return;
    }
    handleNoteOn(note, vel);
}

void VaEngine::noteOff(int note)
{
    if (p[kArpBase + A_ON] > 0.5f)
    {
        arpLastHeldCount = std::max(0, arpLastHeldCount - 1);
        if (p[kArpBase + A_HOLD] > 0.5f) { if (arpLastHeldCount == 0) arpHeldRelease = true; return; }
        held.erase(std::remove_if(held.begin(), held.end(), [note](const HeldNote& h) { return h.note == note; }), held.end());
        return;
    }
    handleNoteOff(note);
}

void VaEngine::allNotesOff()
{
    held.clear(); noteStack.clear(); arpLastHeldCount = 0; arpHeldRelease = false;
    arpStopNote();
    for (auto& v : voices) if (v.active) releaseVoice(v);
}

void VaEngine::setSustainPedal(bool down)
{
    sustainDown = down;
    if (!down) for (auto& v : voices) if (v.active && v.sustained) { v.sustained = false; releaseVoice(v); }
}

VaEngine::Voice* VaEngine::allocate()
{
    const int limit = std::min(kMaxVoices, std::max(1, (int) std::lround(p[G_VOICES])));
    for (int i = 0; i < limit; ++i) if (!voices[i].active) return &voices[i];
    Voice* best = nullptr;
    for (int i = 0; i < limit; ++i)
        if (!voices[i].gate && (!best || voices[i].age < best->age)) best = &voices[i];
    if (best) return best;
    for (int i = 0; i < limit; ++i) if (!best || voices[i].age < best->age) best = &voices[i];
    return best;
}

void VaEngine::startVoice(Voice& v, int note, float vel, bool legato)
{
    const bool wasActive = v.active;
    v.note = note; v.vel = vel; v.target = (float) note; v.age = ++ageCounter; v.gate = true; v.sustained = false;
    if (!legato)
    {
        if (!wasActive) v.cur = (float) note;
        v.rnd = v.rng.bi();
        // Only reset oscillator phase when the voice is silent: jumping the phase of a voice that is still
        // sounding (voice steal, mono retrigger) puts a step in the waveform and clicks.
        const bool silent = !wasActive || v.env[0].level < 1.0e-3f;
        for (int o = 0; o < kNumOsc; ++o)
        {
            const int mode = (int) std::lround(p[oscP(o, O_RETRIG)]);
            for (int u = 0; u < kMaxUni; ++u)
            {
                v.uniOff[o][u] = v.rng.bi();
                if (!silent) continue;
                if (mode == R_RETRIG) v.ph[o][u] = p[oscP(o, O_PHASE)] / 360.f;
                else if (mode == R_RANDOM) v.ph[o][u] = v.rng.uni();
            }
        }
        for (int l = 0; l < kNumLfo; ++l)
        {
            const bool retrig = p[lfoP(l, L_RETRIG)] > 0.5f;
            v.lfoPh[l] = retrig ? 0.f : globalLfoPh[l];
            v.lfoSh[l] = v.rng.bi(); v.lfoNext[l] = v.rng.bi(); v.lfoAge[l] = 0.f;
        }
        if (!wasActive) for (auto& f : v.filt) f.reset();
        for (int e = 0; e < kNumEnv; ++e)
        {
            if (!wasActive) v.env[e].level = 0.f;
            v.env[e].gate(true);
        }
        v.active = true;
    }
    else
    {
        v.active = true;
        for (auto& e : v.env) if (e.stage == Envelope::Release || e.stage == Envelope::Idle) e.gate(true);
    }
}

void VaEngine::releaseVoice(Voice& v)
{
    v.gate = false;
    for (auto& e : v.env) e.gate(false);
}

void VaEngine::handleNoteOn(int note, float vel)
{
    const int mode = (int) std::lround(p[G_MODE]);
    if (mode == VM_POLY)
    {
        for (auto& v : voices) if (v.active && v.gate && v.note == note) { releaseVoice(v); }
        Voice* v = allocate();
        if (!v) return;
        // glide from the most recent note when portamento is on
        const bool glide = p[G_PORTA] > 0.5f && p[G_PORTAMODE] < 0.5f;
        float from = (float) note;
        if (glide) { unsigned long long newest = 0; for (auto& o : voices) if (o.active && o.age > newest && &o != v) { newest = o.age; from = o.cur; } }
        const bool wasActive = v->active;
        startVoice(*v, note, vel, false);
        if (!wasActive && glide) v->cur = from;
        return;
    }
    // mono / legato
    noteStack.erase(std::remove(noteStack.begin(), noteStack.end(), note), noteStack.end());
    noteStack.push_back(note);
    Voice& v = voices[0];
    for (int i = 1; i < kMaxVoices; ++i) if (voices[i].active && voices[i].gate) releaseVoice(voices[i]);
    const bool legatoNow = v.active && v.gate;
    if (legatoNow && mode == VM_LEGATO) { startVoice(v, note, vel, true); }
    else
    {
        const float prev = v.cur;
        const bool glide = p[G_PORTA] > 0.5f && (p[G_PORTAMODE] < 0.5f || legatoNow);
        startVoice(v, note, vel, false);
        if (glide) v.cur = prev;
    }
}

void VaEngine::handleNoteOff(int note)
{
    const int mode = (int) std::lround(p[G_MODE]);
    if (mode == VM_POLY)
    {
        for (auto& v : voices)
            if (v.active && v.gate && v.note == note)
            {
                if (sustainDown) v.sustained = true; else releaseVoice(v);
                v.gate = sustainDown ? true : v.gate;
            }
        return;
    }
    noteStack.erase(std::remove(noteStack.begin(), noteStack.end(), note), noteStack.end());
    Voice& v = voices[0];
    if (!v.active) return;
    if (!noteStack.empty())
    {
        if (v.note == note) startVoice(v, noteStack.back(), v.vel, mode == VM_LEGATO);
    }
    else if (v.note == note || true)
    {
        if (sustainDown) v.sustained = true; else releaseVoice(v);
    }
}

// ------------------------------------------------------------------ arpeggiator

void VaEngine::arpStopNote()
{
    for (int i = 0; i < arpNumPlaying; ++i) handleNoteOff(arpPlaying[i]);
    arpNumPlaying = 0;
    arpOffBeat = -1.0;
}

void VaEngine::arpBuildSequence()
{
    seq.clear();
    if (held.empty()) return;
    const int mode = (int) std::lround(p[kArpBase + A_MODE]);
    const int octs = std::max(1, (int) std::lround(p[kArpBase + A_OCT]));
    auto& base = arpBase;
    base = held;
    if (mode != AM_ASPLAYED) std::sort(base.begin(), base.end(), [](const HeldNote& a, const HeldNote& b) { return a.note < b.note; });
    auto& up = arpUp;
    up.clear();
    for (int o = 0; o < octs; ++o) for (auto& h : base) { if (h.note + 12 * o <= 127) up.push_back({ h.note + 12 * o, h.vel }); }
    switch (mode)
    {
        case AM_UP: case AM_ASPLAYED: case AM_RANDOM: case AM_CHORD: seq = up; break;
        case AM_DOWN: seq.assign(up.rbegin(), up.rend()); break;
        case AM_UPDOWN: case AM_DOWNUP:
        {
            auto& a = up;
            if (mode == AM_DOWNUP) std::reverse(a.begin(), a.end());
            seq = a;
            for (int i = (int) a.size() - 2; i >= 1; --i) seq.push_back(a[(size_t) i]);
            break;
        }
        case AM_CONVERGE:
        {
            size_t lo = 0, hi = up.size();
            bool fromLow = true;
            while (lo < hi) { seq.push_back(fromLow ? up[lo++] : up[--hi]); fromLow = !fromLow; }
            break;
        }
    }
}

void VaEngine::arpTick(int n)
{
    const bool on = p[kArpBase + A_ON] > 0.5f;
    if (!on)
    {
        if (arpWasOn) { arpStopNote(); arpWasOn = false; }
        arpActive = false;
        return;
    }
    arpActive = true;
    const int rateIdx = std::min(9, std::max(0, (int) std::lround(p[kArpBase + A_RATE])));
    const double stepBeats = kArpStepBeats[rateIdx];
    const double dBeat = (double) n * bpm / (60.0 * (double) sr);
    const double prev = arpBeat;
    if (!arpWasOn) { arpWasOn = true; arpBeat = hostPlaying ? hostPpq : 0.0; arpStep = (long long) std::floor(arpBeat / stepBeats) - 1; arpSeqPos = 0; arpDir = 1; arpNumPlaying = 0; arpOffBeat = -1.0; }
    else if (hostPlaying) arpBeat = hostPpq; else arpBeat += dBeat;
    const double now = arpBeat, end = now + dBeat;
    (void) prev;
    if (now < arpBeat - 1e-9) {}
    // note-off
    if (arpNumPlaying > 0 && arpOffBeat >= 0.0 && now >= arpOffBeat) arpStopNote();

    const int steps = std::max(1, (int) std::lround(p[kArpBase + A_STEPS]));
    const float swing = p[kArpBase + A_SWING];
    const long long k0 = (long long) std::floor(now / stepBeats) - 1, k1 = (long long) std::floor(end / stepBeats);
    for (long long k = std::max(k0, arpStep + 1); k <= k1; ++k)
    {
        const double t = (double) k * stepBeats + ((k & 1) ? (double) swing * stepBeats * 0.5 : 0.0);
        if (t < now - 1e-9 || t >= end - 1e-9) { if (t < now - 1e-9) arpStep = std::max(arpStep, k); continue; }
        arpStep = k;
        const int ps = (int) (((k % steps) + steps) % steps);
        arpStepShown = ps;
        const bool tie = arpNumPlaying > 0 && p[laneP(LN_GATE, ps)] > 1.f; (void) tie;
        auto& prevNotes = arpPrevNotes;
        prevNotes.assign(arpPlaying, arpPlaying + arpNumPlaying);
        const bool prevTied = !prevNotes.empty() && arpOffBeat > t;
        if (!prevTied) arpStopNote();
        arpBuildSequence();
        if (seq.empty() || p[laneP(LN_ON, ps)] < 0.5f) continue;
        const int mode = (int) std::lround(p[kArpBase + A_MODE]);
        const int tr = (int) std::lround(p[laneP(LN_TRANS, ps)]);
        const float laneVel = p[laneP(LN_VEL, ps)];
        const float hum = p[kArpBase + A_HUMAN];
        auto& toPlay = arpToPlay;
        toPlay.clear();
        if (mode == AM_CHORD)
        {
            const int octs = std::max(1, (int) std::lround(p[kArpBase + A_OCT]));
            const int shift = 12 * (int) (arpSeqPos % octs);
            for (auto& h : held) toPlay.push_back({ h.note + shift, h.vel });
            ++arpSeqPos;
        }
        else
        {
            size_t idx;
            if (mode == AM_RANDOM) idx = (size_t) (rng.uni() * (float) seq.size()) % seq.size();
            else idx = (size_t) (arpSeqPos % (int) seq.size());
            toPlay.push_back(seq[idx]);
            ++arpSeqPos;
        }
        auto& newNotes = arpNewNotes;
        newNotes.clear();
        for (auto& h : toPlay)
        {
            const int nn = std::min(127, std::max(0, h.note + tr));
            float vel = clampf(h.vel * (0.25f + 0.75f * laneVel) * (1.f + hum * 0.3f * rng.bi()), 0.02f, 1.f);
            handleNoteOn(nn, vel);
            newNotes.push_back(nn);
        }
        for (int old : prevNotes) if (prevTied) handleNoteOff(old);
        arpNumPlaying = (int) std::min<size_t>(newNotes.size(), 16);
        for (int i = 0; i < arpNumPlaying; ++i) arpPlaying[i] = newNotes[(size_t) i];
        const double gateBeats = stepBeats * (double) p[kArpBase + A_GATE] * (double) p[laneP(LN_GATE, ps)];
        arpOffBeat = t + std::max(0.02 * stepBeats, gateBeats);
    }
    if (hostPlaying) hostPpq += dBeat;
}

// ------------------------------------------------------------------ rendering

void VaEngine::render(float* L, float* R, int n)
{
    int done = 0;
    while (done < n)
    {
        const int chunk = std::min(kCtl, n - done);
        arpTick(chunk);
        float* oL = L + done; float* oR = R + done;
        for (int i = 0; i < chunk; ++i) { oL[i] = 0.f; oR[i] = 0.f; }
        for (auto& v : voices)
            if (v.active) renderVoice(v, chunk, oL, oR);
        for (int l = 0; l < kNumLfo; ++l)
        {
            const float rate = p[lfoP(l, L_RATE)];
            const int sync = (int) std::lround(p[lfoP(l, L_SYNC)]);
            const float hz = sync > 0 ? (float) (bpm / 60.0) / syncBeats(sync) : rate;
            globalLfoPh[l] += hz * (float) chunk / sr;
            globalLfoPh[l] -= std::floor(globalLfoPh[l]);
        }
        done += chunk;
    }
    // master gain and effects
    const float target = p[G_GAIN] * p[G_GAIN] * 1.4f;
    for (int i = 0; i < n; ++i)
    {
        masterSmooth += (target - masterSmooth) * 0.002f;
        L[i] *= masterSmooth; R[i] *= masterSmooth;
    }
    fx.process(L, R, n, p);
    float pk = 0.f;
    for (int i = 0; i < n; ++i)
    {
        pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
        scopeBuf[scopeW] = 0.5f * (L[i] + R[i]);
        scopeW = (scopeW + 1) % kScopeSize;
    }
    outputPeak = std::max(pk, outputPeak * 0.995f);
}

void VaEngine::renderVoice(Voice& v, int n, float* outL, float* outR)
{
    // ---- LFOs
    float src[MS_COUNT] = {};
    for (int l = 0; l < kNumLfo; ++l)
    {
        const int shape = (int) std::lround(p[lfoP(l, L_SHAPE)]);
        const float phOff = p[lfoP(l, L_PHASE)] / 360.f;
        float ph = v.lfoPh[l] + phOff; ph -= std::floor(ph);
        const float fade = p[lfoP(l, L_FADE)];
        const float fm = fade > 1.f ? clampf(v.lfoAge[l] / fade, 0.f, 1.f) : 1.f;
        src[MS_LFO1 + l] = lfoWave(shape, ph, v.lfoSh[l], v.lfoNext[l]) * fm;
    }
    for (int e = 0; e < 3; ++e) { float x = 0.f; for (int i = 0; i < n; ++i) x = v.env[e + 1].tick(); v.envMod[e] = x; src[MS_ENV1 + e] = x; }
    src[MS_VEL] = v.vel; src[MS_KEY] = (v.cur - 60.f) / 60.f; src[MS_MODWHEEL] = modWheel; src[MS_AFTER] = aftertouch;
    src[MS_BEND] = bend; src[MS_RANDOM] = v.rnd; src[MS_CONST] = 1.f;

    // ---- mod matrix
    float dst[MD_COUNT] = {};
    for (int s = 0; s < kNumModSlots; ++s)
    {
        const int si = (int) std::lround(p[modP(s, M_SRC)]), di = (int) std::lround(p[modP(s, M_DST)]);
        if (si <= 0 || di <= 0 || si >= MS_COUNT || di >= MD_COUNT) continue;
        float amt = p[modP(s, M_AMT)];
        const int via = (int) std::lround(p[modP(s, M_VIA)]);
        if (via > 0 && via < MS_COUNT) amt *= src[via];
        dst[di] += src[si] * amt;
    }

    // ---- advance LFOs (rate modulation applied for the next block)
    for (int l = 0; l < kNumLfo; ++l)
    {
        const int sync = (int) std::lround(p[lfoP(l, L_SYNC)]);
        float hz = sync > 0 ? (float) (bpm / 60.0) / syncBeats(sync) : p[lfoP(l, L_RATE)];
        hz *= std::exp2(dst[MD_LFO1RATE + l - 0] * 3.f);
        v.lfoPh[l] += hz * (float) n / sr; v.lfoAge[l] += 1000.f * (float) n / sr;
        if (v.lfoPh[l] >= 1.f)
        {
            v.lfoPh[l] -= std::floor(v.lfoPh[l]);
            v.lfoSh[l] = v.lfoNext[l]; v.lfoNext[l] = v.rng.bi();
        }
    }

    // ---- glide
    const float porta = p[G_PORTA];
    if (porta > 0.5f && v.cur != v.target) { const float c = 1.f - std::exp(-(float) n / (porta * 0.001f * sr * 0.35f)); v.cur += (v.target - v.cur) * c; if (std::fabs(v.target - v.cur) < 0.001f) v.cur = v.target; }
    else v.cur = v.target;

    // analog drift
    v.driftT += (float) n / sr;
    if (v.driftT > 0.25f) { v.driftT = 0.f; v.drift += (v.rng.bi() * 6.f - v.drift) * 0.3f; }
    const float driftSt = v.drift * p[G_DRIFT] * 0.01f;

    const float bendSt = bend * p[G_BEND];
    const float tuneSt = p[G_TUNE] / 100.f;
    const float pitchAll = pitchMod(dst[MD_PITCH]);

    // ---- oscillators (render into part buffers)
    float partL[2][kCtl] = {}, partR[2][kCtl] = {};
    float modMono[kCtl] = {}; unsigned char wrapFlag[kCtl] = {};
    for (int part = 0; part < 2; ++part)
    {
        const int xmode = (int) std::lround(p[partP(part, PT_XMODE)]);
        float xamt = clampf(p[partP(part, PT_XAMT)] + dst[MD_XMOD_A + part] * 0.5f, 0.f, 1.f);
        const float partVol = p[partP(part, PT_VOL)] * clampf(1.f + dst[MD_LEVEL_A + part], 0.f, 2.f);
        const float pan = clampf(p[partP(part, PT_PAN)], -1.f, 1.f);
        const float pitchPart = pitchMod(dst[MD_PITCH_A + part]);
        const bool useCross = xmode != X_OFF && xamt > 0.001f;
        for (int wi = 0; wi < 2; ++wi)
        {
            const int w = 1 - wi;   // modulator (osc 2 of the part) first, then the carrier
            const int o = part * 2 + w;
            const bool isMod = (w == 1 && useCross);
            const float level = p[oscP(o, O_LEVEL)];
            if (level < 0.0005f && !isMod) continue;
            const int wave = (int) std::lround(p[oscP(o, O_WAVE)]);
            const int N = wave == W_NOISE ? 1 : std::min(kMaxUni, std::max(1, (int) std::lround(p[oscP(o, O_UNI)])));
            const float st = (float) (12 * (int) std::lround(p[oscP(o, O_OCT)]) + (int) std::lround(p[oscP(o, O_SEMI)])) + p[oscP(o, O_FINE)] / 100.f
                             + v.cur + tuneSt + bendSt + driftSt + pitchAll + pitchPart;
            float carrierBoost = 0.f;
            if (w == 0 && useCross && xmode == X_SYNC) carrierBoost = xamt * 36.f;
            const float baseHz = midiToHz(st + carrierBoost);
            const float detune = clampf(p[oscP(o, O_DETUNE)] + dst[MD_DETUNE] * 0.5f, 0.f, 1.f);
            const float cents = std::pow(detune, 1.5f) * 90.f;
            const float spread = p[oscP(o, O_SPREAD)];
            const float pw = clampf(p[oscP(o, O_PW)] + dst[MD_PW] * 0.45f, 0.02f, 0.98f);
            const float opan = clampf(p[oscP(o, O_PAN)], -1.f, 1.f);
            float dt[kMaxUni], gl[kMaxUni], gr[kMaxUni];
            const float norm = level * partVol / std::sqrt((float) N) * 0.5f;
            for (int u = 0; u < N; ++u)
            {
                const float pos = N > 1 ? 2.f * (float) u / (float) (N - 1) - 1.f : 0.f;
                const float c = pos * cents + v.uniOff[o][u] * cents * 0.04f;
                dt[u] = clampf(baseHz * std::exp2(c / 1200.f) / sr, 1e-5f, 0.45f);
                const float pp = clampf(opan + pos * spread * (u & 1 ? -1.f : 1.f) * (1.f - std::fabs(opan)), -1.f, 1.f);
                const float ang = (pp * 0.5f + 0.5f) * kPi * 0.5f;
                gl[u] = std::cos(ang) * norm * 1.4142f; gr[u] = std::sin(ang) * norm * 1.4142f;
            }
            const float pg = std::cos((pan * 0.5f + 0.5f) * kPi * 0.5f) * 1.4142f, pgR = std::sin((pan * 0.5f + 0.5f) * kPi * 0.5f) * 1.4142f;
            const float fmIdx = xamt * 2.5f;
            for (int i = 0; i < n; ++i)
            {
                float accL = 0.f, accR = 0.f, mono = 0.f;
                const bool doSync = (w == 0 && useCross && xmode == X_SYNC && wrapFlag[i]);
                for (int u = 0; u < N; ++u)
                {
                    float& phr = v.ph[o][u];
                    if (doSync) phr = 0.f;
                    float ph = phr;
                    if (w == 0 && useCross && xmode == X_FM) { ph += modMono[i] * fmIdx; ph -= std::floor(ph); }
                    float s;
                    switch (wave)
                    {
                        case W_SINE: s = std::sin(kTwoPi * ph); break;
                        case W_TRI: s = 1.f - 4.f * std::fabs(ph - 0.5f); break;
                        case W_SAW: s = 2.f * ph - 1.f - 2.f * polyBlep(ph, dt[u]); break;
                        case W_PULSE:
                        {
                            float t2 = ph - pw; if (t2 < 0.f) t2 += 1.f;
                            s = (ph < pw ? 1.f : -1.f) + 2.f * polyBlep(ph, dt[u]) - 2.f * polyBlep(t2, dt[u]) - (2.f * pw - 1.f);
                            break;
                        }
                        default: s = v.rng.bi(); break;
                    }
                    const float before = phr;
                    phr += dt[u]; if (phr >= 1.f) phr -= 1.f;
                    if (w == 1 && u == 0 && phr < before) wrapFlag[i] = 1; else if (w == 1 && u == 0) wrapFlag[i] = 0;
                    accL += s * gl[u]; accR += s * gr[u]; mono += s;
                }
                if (isMod) modMono[i] = mono / (float) N;
                if (w == 0 && useCross)
                {
                    if (xmode == X_RING) { const float m = modMono[i]; accL *= (1.f - xamt) + xamt * m; accR *= (1.f - xamt) + xamt * m; }
                    else if (xmode == X_AM) { const float m = 0.5f * (1.f + modMono[i]); accL *= (1.f - xamt) + xamt * m; accR *= (1.f - xamt) + xamt * m; }
                }
                if (isMod) { /* the modulator stays audible according to its own level */ if (level < 0.0005f) { accL = accR = 0.f; } }
                partL[part][i] += accL * pg; partR[part][i] += accR * pgR;
            }
        }
        if (xmode != X_OFF) { /* wrapFlag only meaningful within a part */ std::fill(std::begin(wrapFlag), std::end(wrapFlag), (unsigned char) 0); }
        std::fill(std::begin(modMono), std::end(modMono), 0.f);
    }

    // ---- filters
    const int route = (int) std::lround(p[G_FILTROUTE]);
    for (int f = 0; f < kNumFilt; ++f)
    {
        const float oct = p[filtP(f, F_ENV)] * v.envMod[0] * 6.f + p[filtP(f, F_KEY)] * (v.cur - 60.f) / 12.f
                          + (v.vel - 0.5f) * 2.f * p[filtP(f, F_VEL)] * 3.f
                          + (dst[MD_CUT1 + f] + dst[MD_CUT12]) * 5.f;
        const float fc = p[filtP(f, F_CUT)] * std::exp2(oct);
        const float res = clampf(p[filtP(f, F_RES)] + dst[MD_RES1 + f] * 0.5f, 0.f, 1.f);
        const float drv = clampf(p[filtP(f, F_DRIVE)] + dst[MD_DRIVE1 + f] * 0.5f, 0.f, 1.f);
        v.filt[f].set((int) std::lround(p[filtP(f, F_TYPE)]), fc, res, drv, sr);
    }
    const float velGain = 1.f - p[envP(0, E_VEL)] * (1.f - v.vel);
    const float ampMod = clampf(1.f + dst[MD_AMP], 0.f, 2.f);
    const float vpan = clampf(dst[MD_PAN], -1.f, 1.f);
    const float pl = std::cos((vpan * 0.5f + 0.5f) * kPi * 0.5f) * 1.4142f, pr = std::sin((vpan * 0.5f + 0.5f) * kPi * 0.5f) * 1.4142f;
    float peak = 0.f;
    for (int i = 0; i < n; ++i)
    {
        float yl, yr;
        const float aL = partL[0][i], aR = partR[0][i], bL = partL[1][i], bR = partR[1][i];
        switch (route)
        {
            case RT_SPLIT: yl = v.filt[0].tick(aL, 0) + v.filt[1].tick(bL, 0); yr = v.filt[0].tick(aR, 1) + v.filt[1].tick(bR, 1); break;
            case RT_SERIAL: yl = v.filt[1].tick(v.filt[0].tick(aL + bL, 0), 0); yr = v.filt[1].tick(v.filt[0].tick(aR + bR, 1), 1); break;
            case RT_DUAL: yl = (v.filt[0].tick(aL + bL, 0) + v.filt[1].tick(aL + bL, 0)) * 0.7f; yr = (v.filt[0].tick(aR + bR, 1) + v.filt[1].tick(aR + bR, 1)) * 0.7f; break;
            default: yl = v.filt[0].tick(aL + bL, 0); yr = v.filt[0].tick(aR + bR, 1); break;
        }
        const float e = v.env[0].tick();
        const float g = e * velGain * ampMod * 0.5f;
        yl = sanitize(yl) * g * pl; yr = sanitize(yr) * g * pr;
        outL[i] += yl; outR[i] += yr;
        peak = std::max(peak, e);
    }
    lastAmpEnv = peak;
    if (!v.env[0].active()) v.active = false;
}
} // namespace va
