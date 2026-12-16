#include "SynthEngine.h"
#include <cstring>

namespace seed
{
namespace
{
constexpr float kTwoPi = 6.28318530718f;

inline float polyBlep(double t, double dt)
{
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

inline double wrap01(double p) { return p - std::floor(p); }

inline float shapeSample(int which, double p, double dt)
{
    switch (which)
    {
        case 0: return std::sin(kTwoPi * (float) p);
        case 1: return 1.0f - 4.0f * std::fabs((float) wrap01(p + 0.25) - 0.5f);
        case 2: return (float) (2.0 * p - 1.0) - polyBlep(p, dt);
        default:
        {
            float sq = p < 0.5 ? 1.0f : -1.0f;
            sq += polyBlep(p, dt);
            sq -= polyBlep(wrap01(p + 0.5), dt);
            return sq;
        }
    }
}

// Morph sine -> triangle -> saw -> square.
inline float morphOsc(float w, double p, double dt)
{
    const float pos = clamp01(w) * 3.0f;
    const int i = std::min(2, (int) pos);
    const float f = pos - (float) i;
    if (f < 0.002f) return shapeSample(i, p, dt);
    if (f > 0.998f) return shapeSample(i + 1, p, dt);
    return shapeSample(i, p, dt) * (1.0f - f) + shapeSample(i + 1, p, dt) * f;
}

inline float fastTanh(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float coefForTime(float seconds, double sr)
{
    // exponential segment reaching -40 dB after `seconds`
    const double tau = std::max(1.0e-4, (double) seconds / 4.6);
    return (float) std::exp(-1.0 / (tau * sr));
}

const float kFdnMs[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.9f, 67.7f, 73.9f };
const float kApMs[4] = { 4.7f, 3.6f, 12.7f, 9.3f };
} // namespace

void SynthEngine::prepare(double sampleRate, int maxBlockSize)
{
    sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    maxBlock = std::max(16, maxBlockSize);
    lfoBuf.assign((size_t) maxBlock, 0.0f);
    mixL.assign((size_t) maxBlock, 0.0f);
    mixR.assign((size_t) maxBlock, 0.0f);
    for (auto& b : chorusBuf) b.assign((size_t) (0.05 * sr) + 8, 0.0f);
    for (auto& b : delayBuf) b.assign((size_t) (1.05 * sr) + 8, 0.0f);
    for (auto& b : fdnBuf) b.assign((size_t) (0.12 * sr) + 8, 0.0f);
    for (int i = 0; i < 4; ++i) apBuf[i].assign((size_t) (kApMs[i] * 0.001 * sr) + 2, 0.0f);
    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices) v = Voice {};
    for (auto& b : chorusBuf) std::fill(b.begin(), b.end(), 0.0f);
    for (auto& b : delayBuf) std::fill(b.begin(), b.end(), 0.0f);
    for (auto& b : fdnBuf) std::fill(b.begin(), b.end(), 0.0f);
    for (auto& b : apBuf) std::fill(b.begin(), b.end(), 0.0f);
    chorusPos = delayPos = 0;
    for (int i = 0; i < kFdn; ++i) { fdnPos[i] = 0; fdnLp[i] = 0; }
    for (int i = 0; i < 4; ++i) apPos[i] = 0;
    delayTimeSmooth = -1;
    delayLp[0] = delayLp[1] = 0;
    dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0;
    lfoPhase = 0; lfoHold = lfoHoldTarget = lfoSmooth = 0;
    chorusPhase[0] = 0; chorusPhase[1] = 0.37;
    sustainDown = false;
    bendSemis = 0;
    gainSmooth = -1;
    noiseState = 22222;
    ageCounter = 0;
}

float SynthEngine::noise()
{
    noiseState = noiseState * 1664525u + 1013904223u;
    return (float) (int32_t) noiseState * (1.0f / 2147483648.0f);
}

void SynthEngine::computeDerived()
{
    const auto& g = patch;
    d.w1 = g[Osc1Wave];
    d.w2 = g[Osc2Wave];
    d.lvl2 = g[Osc2Level];
    d.fm = map::fmIndex(g[FmAmount]);
    d.sub = g[SubLevel] * g[SubLevel];
    d.noise = g[NoiseLevel] * g[NoiseLevel];
    const float c = g[NoiseColour];
    d.noiseA = 0.01f + 0.99f * c * c;
    d.noiseGain = 1.0f + (1.0f - c) * 3.0f;
    d.fold = g[Fold];
    d.semi1 = map::oscSemitones(g[Osc1Pitch], tonalMode);
    d.semi2 = map::oscSemitones(g[Osc2Pitch], tonalMode);
    d.detune = map::detuneCents(g[Detune]) / 100.0f;
    d.pitchEnv = tonalMode ? map::pitchEnvSemis(g[PitchEnv]) * 0.5f : map::pitchEnvSemis(g[PitchEnv]);
    d.pitchCoef = coefForTime(map::pitchDecaySec(g[PitchDecay]), sr);
    d.vibrato = map::vibratoSemis(g[Vibrato]);
    d.ftype = g[FilterType];
    d.cutoff = map::cutoffHz(g[Cutoff]);
    d.res = map::resonance(g[Resonance]);
    d.k = 2.0f - 2.0f * d.res;
    d.drive = map::driveGain(g[Drive]);
    d.driveComp = 1.0f / (0.7f + 0.3f * std::sqrt(d.drive));
    d.keyTrack = g[KeyTrack];
    d.filterEnv = map::filterEnvOct(g[FilterEnv]);
    d.atkInc = (float) (1.0 / (map::attackSec(g[AmpAttack]) * sr));
    d.decCoef = coefForTime(map::decaySec(g[AmpDecay]), sr);
    d.sustain = g[AmpSustain];
    d.relCoef = coefForTime(map::releaseSec(g[AmpRelease]), sr);
    d.modAtkInc = (float) (1.0 / (map::attackSec(g[ModAttack]) * sr));
    d.modDecCoef = coefForTime(map::decaySec(g[ModDecay]), sr);
    d.fmEnv = map::fmEnvIndex(g[FmEnv]);
    d.lfoInc = (float) (map::lfoHz(g[LfoRate]) / sr);
    d.lfoShape = g[LfoShape];
    d.lfoFilter = g[LfoFilter] * g[LfoFilter] * 3.0f;
    d.lfoAmp = g[LfoAmp];
    d.lfoFm = g[LfoFm] * 4.0f;
    d.spread = g[Spread];
    d.mixGain = 1.0f / (1.0f + 0.6f * (d.lvl2 + d.sub + d.noise));
    d.chorus = g[Chorus];
    d.delayMix = g[DelayMix] * g[DelayMix] * 0.7f;
    d.delaySamples = (float) (map::delayMs(g[DelayTime]) * 0.001 * sr);
    d.delayFb = map::delayFeedback(g[DelayFeedback]);
    d.reverbMix = g[ReverbMix];
    d.reverbSize = g[ReverbSize];
}

void SynthEngine::noteOn(int note, float velocity01)
{
    Voice* target = nullptr;
    for (auto& v : voices)
        if (v.active && v.note == note) { target = &v; break; }
    if (target == nullptr)
        for (auto& v : voices)
            if (!v.active) { target = &v; break; }
    if (target == nullptr)
    {
        // steal: prefer released voices, then the oldest
        uint32_t best = 0xffffffffu;
        for (auto& v : voices)
        {
            const uint32_t score = v.age + (v.envStage == 2 ? 0u : 0x80000000u);
            if (score < best || target == nullptr) { best = score; target = &v; }
        }
    }
    const bool wasActive = target->active;
    Voice& v = *target;
    v.active = true;
    v.held = true;
    v.sustained = false;
    v.note = note;
    v.vel = clamp01(velocity01);
    v.age = ++ageCounter;
    v.envStage = 0;
    v.modStage = 0;
    v.modEnv = 0;
    v.pitchEnvLevel = 1.0f;
    if (!wasActive)
    {
        v.env = 0;
        v.p1 = v.p2 = v.psub = 0;
        v.ic1[0] = v.ic1[1] = v.ic2[0] = v.ic2[1] = 0;
        v.noiseLp = 0;
        v.cutSmooth = -1;
    }
}

void SynthEngine::noteOff(int note)
{
    for (auto& v : voices)
        if (v.active && v.held && v.note == note)
        {
            v.held = false;
            if (sustainDown) v.sustained = true;
            else v.envStage = 2;
        }
}

void SynthEngine::setSustain(bool down)
{
    sustainDown = down;
    if (!down)
        for (auto& v : voices)
            if (v.active && v.sustained) { v.sustained = false; v.envStage = 2; }
}

void SynthEngine::allNotesOff(bool hard)
{
    for (auto& v : voices)
    {
        if (hard) v.active = false;
        else if (v.active) { v.held = false; v.sustained = false; v.envStage = 2; }
    }
}

int SynthEngine::activeVoices() const
{
    int n = 0;
    for (auto& v : voices) n += v.active ? 1 : 0;
    return n;
}

void SynthEngine::renderVoice(Voice& v, float* L, float* R, int n, const float* lfo)
{
    const float nyq = (float) (sr * 0.45);
    const float baseNote = (float) v.note + bendSemis;
    const float vibDepth = d.vibrato + modWheel * 0.5f;
    const float velGain = (1.0f - velSens) + velSens * v.vel * v.vel;
    const float lvl2 = d.lvl2;
    const float sp = d.spread;
    const float pl1 = 1.0f, pr1 = 1.0f - sp, pl2 = 1.0f - sp, pr2 = 1.0f;
    const float keyOct = d.keyTrack * ((float) v.note - 60.0f) / 12.0f;

    for (int i = 0; i < n; ++i)
    {
        // envelopes
        if (v.envStage == 0)
        {
            v.env += d.atkInc;
            if (v.env >= 1.0f) { v.env = 1.0f; v.envStage = 1; }
        }
        else if (v.envStage == 1)
            v.env = d.sustain + (v.env - d.sustain) * d.decCoef;
        else
        {
            v.env *= d.relCoef;
            if (v.env < 1.0e-4f) { v.active = false; break; }
        }
        if (v.modStage == 0)
        {
            v.modEnv += d.modAtkInc;
            if (v.modEnv >= 1.0f) { v.modEnv = 1.0f; v.modStage = 1; }
        }
        else
            v.modEnv *= d.modDecCoef;
        v.pitchEnvLevel *= d.pitchCoef;

        const float lf = lfo[i];
        const float pitchMod = d.pitchEnv * v.pitchEnvLevel + vibDepth * lf;
        const float n1 = baseNote + d.semi1 + pitchMod - d.detune * 0.5f;
        const float n2 = baseNote + d.semi2 + pitchMod + d.detune * 0.5f;
        const double f1 = std::min(nyq, 440.0f * std::exp2((n1 - 69.0f) / 12.0f));
        const double f2 = std::min(nyq, 440.0f * std::exp2((n2 - 69.0f) / 12.0f));
        const double dt1 = std::max(1.0e-6, f1 / sr), dt2 = std::max(1.0e-6, f2 / sr);

        const float o2 = morphOsc(d.w2, v.p2, dt2);
        const float fmI = std::max(0.0f, std::min(12.0f, d.fm + d.fmEnv * v.modEnv + d.lfoFm * lf));
        const double ph1 = fmI > 0.0f ? wrap01(v.p1 + fmI * o2 * 0.15915) : v.p1;
        const float o1 = morphOsc(d.w1, ph1, std::min(0.45, dt1 * (1.0 + fmI * 0.5)));
        const float sub = std::sin(kTwoPi * (float) v.psub);

        v.p1 = wrap01(v.p1 + dt1);
        v.p2 = wrap01(v.p2 + dt2);
        v.psub = wrap01(v.psub + dt1 * 0.5);

        const float wn = noise();
        v.noiseLp += d.noiseA * (wn - v.noiseLp);
        const float nz = v.noiseLp * d.noiseGain * d.noise;
        const float common = sub * d.sub + nz;

        float x[2] = { (o1 * pl1 + o2 * lvl2 * pl2 + common) * d.mixGain,
                       (o1 * pr1 + o2 * lvl2 * pr2 + common) * d.mixGain };

        // filter cutoff, updated every 16 samples (smoothed)
        if ((i & 15) == 0)
        {
            const float oct = keyOct + d.filterEnv * v.modEnv + d.lfoFilter * lf;
            float fc = d.cutoff * std::exp2(oct);
            fc = std::max(20.0f, std::min(nyq, fc));
            if (v.cutSmooth < 0) v.cutSmooth = fc;
            v.cutSmooth += 0.5f * (fc - v.cutSmooth);
            v.g = std::tan(3.14159265f * v.cutSmooth / (float) sr);
        }
        const float g = v.g, k = d.k;
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float t = d.ftype;
        const float lpW = t < 0.5f ? 1.0f - 2.0f * t : 0.0f;
        const float bpW = t < 0.5f ? 2.0f * t : 2.0f - 2.0f * t;
        const float hpW = t < 0.5f ? 0.0f : 2.0f * t - 1.0f;
        const float bpNorm = std::max(k, 0.35f);

        for (int c = 0; c < 2; ++c)
        {
            float s = x[c];
            if (d.fold > 0.001f)
                s = (1.0f - d.fold) * s + d.fold * std::sin(s * (1.0f + 4.0f * d.fold) * 1.5707963f);
            s = fastTanh(s * d.drive) * d.driveComp;
            const float v3 = s - v.ic2[c];
            const float v1 = a1 * v.ic1[c] + g * a1 * v3;
            const float v2 = v.ic2[c] + g * v1;
            v.ic1[c] = 2.0f * v1 - v.ic1[c];
            v.ic2[c] = 2.0f * v2 - v.ic2[c];
            const float hp = s - k * v1 - v2;
            x[c] = lpW * v2 + bpW * v1 * bpNorm + hpW * hp;
        }

        const float trem = 1.0f - d.lfoAmp * (0.5f + 0.5f * lf);
        const float amp = v.env * velGain * trem * 0.7f;
        L[i] += x[0] * amp;
        R[i] += x[1] * amp;
    }
}

void SynthEngine::processFx(float* L, float* R, int n)
{
    // chorus
    if (d.chorus > 0.001f)
    {
        const int size = (int) chorusBuf[0].size();
        const float base = (float) (0.012 * sr), depth = (float) (0.004 * sr);
        const double inc0 = 0.61 / sr, inc1 = 0.83 / sr;
        const float wet = d.chorus * 0.8f, dry = 1.0f - d.chorus * 0.35f;
        for (int i = 0; i < n; ++i)
        {
            chorusBuf[0][(size_t) chorusPos] = L[i];
            chorusBuf[1][(size_t) chorusPos] = R[i];
            float out[2];
            for (int c = 0; c < 2; ++c)
            {
                const float del = base + depth * std::sin(kTwoPi * (float) chorusPhase[c]);
                float rp = (float) chorusPos - del;
                while (rp < 0) rp += (float) size;
                const int i0 = (int) rp;
                const float fr = rp - (float) i0;
                const int i1 = (i0 + 1) % size;
                out[c] = chorusBuf[c][(size_t) i0] * (1.0f - fr) + chorusBuf[c][(size_t) i1] * fr;
            }
            chorusPhase[0] = wrap01(chorusPhase[0] + inc0);
            chorusPhase[1] = wrap01(chorusPhase[1] + inc1);
            L[i] = L[i] * dry + out[1] * wet;
            R[i] = R[i] * dry + out[0] * wet;
            if (++chorusPos >= size) chorusPos = 0;
        }
    }

    // ping-pong delay
    if (d.delayMix > 0.0005f)
    {
        const int size = (int) delayBuf[0].size();
        if (delayTimeSmooth < 0) delayTimeSmooth = d.delaySamples;
        for (int i = 0; i < n; ++i)
        {
            delayTimeSmooth += 0.0005f * (d.delaySamples - delayTimeSmooth);
            float rp = (float) delayPos - delayTimeSmooth;
            while (rp < 0) rp += (float) size;
            const int i0 = (int) rp;
            const float fr = rp - (float) i0;
            const int i1 = (i0 + 1) % size;
            const float rl = delayBuf[0][(size_t) i0] * (1.0f - fr) + delayBuf[0][(size_t) i1] * fr;
            const float rr = delayBuf[1][(size_t) i0] * (1.0f - fr) + delayBuf[1][(size_t) i1] * fr;
            delayLp[0] += 0.45f * (rl - delayLp[0]);
            delayLp[1] += 0.45f * (rr - delayLp[1]);
            const float in = (L[i] + R[i]) * 0.5f;
            delayBuf[0][(size_t) delayPos] = in + delayLp[1] * d.delayFb;
            delayBuf[1][(size_t) delayPos] = delayLp[0] * d.delayFb;
            L[i] += rl * d.delayMix;
            R[i] += rr * d.delayMix;
            if (++delayPos >= size) delayPos = 0;
        }
    }
    else
        delayTimeSmooth = -1;

    // FDN reverb
    if (d.reverbMix > 0.001f)
    {
        const float scale = 0.4f + d.reverbSize * 1.1f;
        const float rt60 = 0.4f + d.reverbSize * d.reverbSize * 7.0f;
        int len[kFdn];
        float gain[kFdn];
        for (int j = 0; j < kFdn; ++j)
        {
            len[j] = std::max(8, std::min((int) fdnBuf[j].size() - 2, (int) (kFdnMs[j] * 0.001f * scale * (float) sr)));
            gain[j] = std::pow(10.0f, -3.0f * ((float) len[j] / (float) sr) / rt60);
        }
        const float wet = d.reverbMix * 0.6f, dry = 1.0f - d.reverbMix * 0.4f;
        for (int i = 0; i < n; ++i)
        {
            float in = (L[i] + R[i]) * 0.5f;
            for (int a = 0; a < 4; ++a)
            {
                auto& b = apBuf[a];
                const int sz = (int) b.size();
                const float del = b[(size_t) apPos[a]];
                const float w = in + 0.6f * del;
                b[(size_t) apPos[a]] = w;
                in = del - 0.6f * w;
                if (++apPos[a] >= sz) apPos[a] = 0;
            }
            float out[kFdn];
            float sum = 0;
            for (int j = 0; j < kFdn; ++j)
            {
                const int sz = (int) fdnBuf[j].size();
                int rp = fdnPos[j] - len[j];
                if (rp < 0) rp += sz;
                const float s = fdnBuf[j][(size_t) rp];
                fdnLp[j] += 0.55f * (s - fdnLp[j]);
                out[j] = fdnLp[j] * gain[j];
                sum += out[j];
            }
            const float h = sum * (2.0f / kFdn);
            float wl = 0, wr = 0;
            for (int j = 0; j < kFdn; ++j)
            {
                const int sz = (int) fdnBuf[j].size();
                fdnBuf[j][(size_t) fdnPos[j]] = out[j] - h + ((j & 1) ? -in : in) * 0.5f;
                if (++fdnPos[j] >= sz) fdnPos[j] = 0;
                if (j & 1) wr += out[j]; else wl += out[j];
            }
            L[i] = L[i] * dry + wl * wet * 0.5f;
            R[i] = R[i] * dry + wr * wet * 0.5f;
        }
    }
}

void SynthEngine::render(float* left, float* right, int numSamples)
{
    computeDerived();
    int done = 0;
    while (done < numSamples)
    {
        const int n = std::min(maxBlock, numSamples - done);
        float* L = left + done;
        float* R = right + done;
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);

        // shared LFO
        const int shape = std::min(3, (int) (d.lfoShape * 4.0f));
        for (int i = 0; i < n; ++i)
        {
            lfoPhase += d.lfoInc;
            if (lfoPhase >= 1.0)
            {
                lfoPhase -= 1.0;
                lfoHoldTarget = noise();
            }
            const float p = (float) lfoPhase;
            float v;
            switch (shape)
            {
                case 0: v = std::sin(kTwoPi * p); break;
                case 1: v = 1.0f - 4.0f * std::fabs(p - 0.5f); break;
                case 2: v = p < 0.5f ? 1.0f : -1.0f; break;
                default: v = lfoHoldTarget; break;
            }
            lfoSmooth += 0.01f * (v - lfoSmooth);
            lfoBuf[(size_t) i] = shape == 0 || shape == 1 ? v : lfoSmooth;
        }

        for (auto& v : voices)
            if (v.active) renderVoice(v, L, R, n, lfoBuf.data());

        if (fxOn) processFx(L, R, n);

        const float target = std::pow(10.0f, volumeDb / 20.0f);
        if (gainSmooth < 0) gainSmooth = target;
        for (int i = 0; i < n; ++i)
        {
            gainSmooth += 0.002f * (target - gainSmooth);
            float s[2] = { L[i] * gainSmooth, R[i] * gainSmooth };
            for (int c = 0; c < 2; ++c)
            {
                const float y = s[c] - dcX[c] + 0.9995f * dcY[c];
                dcX[c] = s[c];
                dcY[c] = std::fabs(y) < 1.0e-20f ? 0.0f : y;
                s[c] = fastTanh(y);
                if (!std::isfinite(s[c])) s[c] = 0.0f;
            }
            L[i] = s[0];
            R[i] = s[1];
        }
        done += n;
    }
    // recover from any numerical blow-up in the feedback paths
    for (int c = 0; c < 2; ++c)
        if (!std::isfinite(dcY[c])) { reset(); break; }
}

void renderNote(SynthEngine& engine, const Genome& g, bool tonal, float midiNote, int totalSamples,
                int holdSamples, std::vector<float>& outMono)
{
    engine.reset();
    engine.setPatch(g, tonal);
    engine.setVolumeDb(0.0f);
    outMono.assign((size_t) std::max(0, totalSamples), 0.0f);
    const int note = std::max(0, std::min(127, (int) std::lround(midiNote)));
    engine.noteOn(note, 0.8f);
    std::vector<float> l(512), r(512);
    int pos = 0;
    bool released = false;
    while (pos < totalSamples)
    {
        int n = std::min(512, totalSamples - pos);
        if (!released && pos < holdSamples) n = std::min(n, holdSamples - pos);
        if (!released && pos >= holdSamples) { engine.noteOff(note); released = true; }
        engine.render(l.data(), r.data(), n);
        for (int i = 0; i < n; ++i) outMono[(size_t) (pos + i)] = 0.5f * (l[(size_t) i] + r[(size_t) i]);
        pos += n;
    }
}
} // namespace seed
