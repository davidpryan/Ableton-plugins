#include "KeysEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ru
{
EngineParams EngineParams::fromValues(const float* v)
{
    EngineParams p;
    p.model = std::min(kNumModels - 1, std::max(0, (int) (v[P_MODEL] + 0.5f)));
    p.felt = v[P_FELT] * 0.01f;
    p.hammer = v[P_HAMMER] * 0.01f;
    p.dynamics = v[P_DYNAMICS] * 0.01f;
    p.velCurve = v[P_VELCURVE] * 0.01f;
    p.decay = v[P_DECAY] * 0.01f;
    p.release = v[P_RELEASE] * 0.001f;
    p.mechanics = v[P_MECHANICS] * 0.01f;
    p.pedalNoise = v[P_PEDALNOISE] * 0.01f;
    p.resonance = v[P_RESONANCE] * 0.01f;
    p.tuneCents = v[P_TUNE];
    p.stretch = v[P_STRETCH] * 0.01f;
    p.detune = v[P_DETUNE] * 0.01f;
    p.mic = v[P_MIC] * 0.01f;
    p.roomSize = v[P_ROOMSIZE] * 0.01f;
    p.width = v[P_WIDTH] * 0.01f;
    p.tone = v[P_TONE] * 0.01f;
    p.drive = v[P_DRIVE] * 0.01f;
    p.tremRate = v[P_TREMRATE];
    p.tremDepth = v[P_TREMDEPTH] * 0.01f;
    p.tremMode = (int) (v[P_TREMMODE] + 0.5f);
    p.phaser = v[P_PHASER] * 0.01f;
    p.levelDb = v[P_LEVEL];
    p.polyphony = polyphonyFor(v[P_POLY]);
    return p;
}

static bool isPianoModel(int m) { return m == M_Upright || m == M_Felt || m == M_Samples; }

//==============================================================================
// Voice

void Voice::prepare(double sampleRate)
{
    sr = sampleRate;
    int n = 1;
    while (n < (int) (sr / 20.0) + 8) n <<= 1;
    line.assign((size_t) n, 0.0f);
    lineMask = n - 1;
    scratch.assign(256, 0.0f);
    dc.setup(sr, 18.0);
    active = false;
}

float Voice::level() const
{
    if (!active) return 0;
    float e = 0;
    switch (model)
    {
        case M_Clavi: { float m = 0; for (int i = 0; i < 64; ++i) m = std::max(m, std::abs(line[(size_t) ((linePos - i) & lineMask)])); e = m; break; }
        case M_Samples: e = sampleEnv * velocity; break;
        default: for (int k = 0; k < numOsc; ++k) e += std::abs(re[k]) + std::abs(im[k]); break;
    }
    return e * env * outGain;
}

void Voice::addOsc(double freq, double amp, double t60, double phase)
{
    if (numOsc >= kMaxOsc || freq <= 0 || freq >= 0.47 * sr) return;
    const double wv = kTwoPi * freq / sr;
    double r = std::pow(10.0, -3.0 / (std::max(0.005, t60) * sr));
    float c = (float) (r * std::cos(wv)), s = (float) (r * std::sin(wv));
    // keep the float rotation strictly contracting so long notes never grow
    const float mag = c * c + s * s;
    if (mag >= 0.9999999f) { const float k = std::sqrt(0.9999998f / mag); c *= k; s *= k; }
    re[numOsc] = (float) (amp * std::cos(phase));
    im[numOsc] = (float) (amp * std::sin(phase));
    cr[numOsc] = c; ci[numOsc] = s; w[numOsc] = (float) wv;
    ++numOsc;
}

void Voice::start(const Start& s)
{
    active = true;
    killing = false; damped = false; sustained = false; sostenuto = false;
    keyDown = !s.releaseSample; releaseVoice = s.releaseSample;
    note = s.note; model = s.model; velocity = s.velocity;
    env = 1; envMul = 1; envCount = 0;
    attackPos = 0;
    attackLen = (s.model == M_Upright || s.model == M_Felt) ? std::max(8, (int) (sr * (0.0012 + 0.003 * (1.0 - s.velocity))))
              : (s.model == M_Tine || s.model == M_Reed) ? std::max(4, (int) (sr * 0.0006)) : 0;
    outGain = s.gain;
    numOsc = numA = 0;
    dc.reset();
    freqHz = s.freq;

    // player's-eye stereo: low notes left, high notes right
    const float pan = clampf((float) (s.note - 64) / 44.0f, -1, 1) * 0.6f;
    const float a = (float) (0.25 * kPi * (1.0 + pan));
    gl = std::cos(a) * 1.4142f; gr = std::sin(a) * 1.4142f;

    if (s.model == M_Clavi) startClavi(s);
    else if (s.model == M_Samples)
    {
        zone = s.zone;
        pos = 0; sampleEnv = 1; sampleReleasing = false; sampleRelMul = 1;
        if (s.samples == nullptr || zone < 0 || zone >= (int) s.samples->zones.size()) { active = false; return; }
        const auto& z = s.samples->zones[(size_t) zone];
        const double semis = s.releaseSample ? 0.0 : (double) (s.note - z.root);
        const double cents = std::log2(std::max(1.0f, s.freq) / (440.0 * std::pow(2.0, (s.note - 69) / 12.0))) * 1200.0;
        inc = std::pow(2.0, (semis + (s.releaseSample ? 0.0 : cents / 100.0)) / 12.0) * z.sampleRate / sr;
        if (s.releaseSample) { gl = gr = 1.0f; }
    }
    else startAdditive(s);
}

static double inharmonicity(int note, bool upright)
{
    // log10(B) against key: wound bass strings, a dip in the tenor, stiff short treble strings
    const double x = (double) note;
    double lb;
    if (x < 48) lb = -3.35 + (x - 21) / 27.0 * (-3.95 + 3.35);
    else lb = -3.95 + (x - 48) / 60.0 * (-2.55 + 3.95);
    if (upright) lb += 0.18; // shorter strings
    return std::pow(10.0, lb);
}

void Voice::startAdditive(const Start& s)
{
    const double f0 = s.freq, nyq = 0.45 * sr;
    const double v = s.velocity;
    Noise rnd; rnd.seed(s.seed);
    double sumSq = 0;

    if (s.model == M_Upright || s.model == M_Felt)
    {
        const bool feltModel = s.model == M_Felt;
        const double felt = feltModel ? std::min(1.0, 0.45 + 0.55 * s.felt) : s.felt;
        const double hard = s.hammer * (1.0 - 0.35 * s.softPedal);
        const double B = inharmonicity(s.note, true);
        const double norm1 = std::sqrt(1.0 + B);
        double nc = (1.4 + 18.0 * std::pow(v, 1.3) * (0.35 + 1.3 * hard)) * (1.0 - 0.72 * felt);
        nc = std::max(1.0, nc);
        const double fcAbs = 300.0 + (900.0 + 7500.0 * v * (0.4 + hard)) * (1.0 - 0.7 * felt);
        const double x0 = 1.0 / (7.0 + 2.5 * clampf((float) (s.note - 21) / 87.0f, 0, 1)); // strike point
        double t60 = 22.0 * std::pow(f0 / 27.5, -0.62) * 0.85 * s.decay;
        if (feltModel) t60 *= 0.9;
        const double detCents = 0.25 + 3.0 * s.detune;
        double a1 = 0;
        for (int n = 1; n <= 64; ++n)
        {
            const double fn = n * f0 * std::sqrt(1.0 + B * n * n) / norm1;
            if (fn > nyq) break;
            const double comb = 0.12 + 0.88 * std::abs(std::sin(kPi * n * x0));
            const double rn = (double) n / nc, rf = fn / fcAbs;
            const double lp = 1.0 / (1.0 + rn * rn) / (1.0 + rf * rf);
            const double amp = comb * lp / std::pow((double) n, 0.55);
            if (n == 1) a1 = amp;
            if (amp < 2e-4 * a1) continue;
            const double hf = std::pow(fn / 3000.0, 1.5) * 1.5 * (1.0 + 1.5 * felt);
            const double t60n = t60 / (1.0 + hf + 0.03 * (n - 1));
            if (n <= 30 && numOsc + 2 <= kMaxOsc)
            {
                // two strings per note: a fast "prompt" decay and a slow, slightly detuned aftersound
                const double det = detCents * (0.4 + 0.6 * (0.5 + 0.5 * rnd.next())) * (rnd.next() > 0 ? 1 : -1);
                // quadratic phase spread: soundboard dispersion, keeps the attack crisp without a spike
                const double ph = 0.21 * (n - 1) * (n - 1);
                addOsc(fn, amp * 0.78, t60n * 0.3, ph);
                addOsc(fn * std::pow(2.0, det / 1200.0), amp * 0.32, t60n * 1.35, ph + 0.3 * rnd.next());
                sumSq += amp * amp * (0.78 * 0.78 + 0.32 * 0.32);
            }
            else if (numOsc < kMaxOsc)
            {
                addOsc(fn, amp, t60n * 0.5, 0.21 * (n - 1) * (n - 1));
                sumSq += amp * amp;
            }
        }
        const double rms = std::sqrt(std::max(1e-12, sumSq * 0.5));
        const double tilt = std::pow(f0 / 261.6, -0.04);
        outGain = (float) (s.gain * 0.13 / rms * tilt * (feltModel ? 0.8 : 1.0) * (1.0 - 0.25 * s.softPedal));
        return;
    }

    if (s.model == M_Tine)
    {
        double t60 = 14.0 * std::pow(f0 / 41.2, -0.55) * s.decay;
        // tine displacement (goes through the pickup)
        addOsc(f0, 1.0, t60, 0.0);
        addOsc(2.0 * f0, 0.04 + 0.04 * v, t60 * 0.35, 0.0);
        numA = numOsc;
        // cantilever bending modes of the tine: the metallic "bell" in the attack
        const double bell = (0.12 + 0.55 * v * v) * (0.5 + s.hammer);
        addOsc(6.267 * f0, bell * 0.5, 0.06 + 0.25 * std::pow(f0 / 100.0, -0.4), 0.0);
        addOsc(17.55 * f0, bell * 0.18, 0.025, 0.0);
        addOsc(3.0 * f0, 0.02 * v, t60 * 0.15, 0.0); // tone bar coupling
        drive = (float) (0.35 + 1.25 * v);
        c2 = (float) (0.12 + 0.9 * s.hammer);   // pickup offset: asymmetry, the "bark"
        c3 = -0.22f;
        // tame the nonlinearity in the top octaves to keep harmonics under Nyquist
        const float topScale = (float) std::min(1.0, 900.0 / f0);
        c2 *= topScale; c3 *= topScale;
        nlNorm = 1.0f / drive;
        outGain = (float) (s.gain * 0.32 * std::pow(f0 / 261.6, -0.1));
        return;
    }

    if (s.model == M_Reed)
    {
        double t60 = 6.0 * std::pow(f0 / 100.0, -0.5) * s.decay;
        const double nc = 1.5 + 9.0 * v * (0.5 + s.hammer);
        for (int n = 1; n <= 14; ++n)
        {
            const double fn = n * f0;
            if (fn > nyq) break;
            const double rn = (double) n / nc;
            const double amp = 1.0 / std::pow((double) n, 1.1) / (1.0 + rn * rn);
            addOsc(fn, amp, t60 / (1.0 + 0.45 * (n - 1)), 0.0);
            sumSq += amp * amp;
        }
        numA = numOsc;
        addOsc(4.93 * f0, (0.05 + 0.25 * v) * (0.5 + s.hammer), 0.035, 0.0); // reed clang
        const double rms = std::sqrt(std::max(1e-12, sumSq * 0.5));
        const double scale = 0.55 / rms;
        for (int k = 0; k < numA; ++k) { re[k] *= (float) scale; im[k] *= (float) scale; }
        drive = (float) (0.7 + 2.6 * v * (0.4 + s.hammer));
        bias = 0.28f;
        nlNorm = 1.0f / std::tanh(drive * 0.9f);
        outGain = (float) (s.gain * 0.17 * std::pow(f0 / 261.6, -0.08));
        return;
    }
}

void Voice::startClavi(const Start& s)
{
    const double f0 = std::max(25.0, std::min(4200.0, (double) s.freq));
    std::fill(line.begin(), line.end(), 0.0f);
    linePos = 0;
    const double period = sr / f0;
    // loop lowpass y = (1-b) x + b y1; brighter with velocity and hammer
    lpB = (float) clampf((float) (0.06 + 0.5 * (1.0 - s.hammer) * (1.0 - 0.6 * s.velocity)), 0.02f, 0.7f);
    const double wv = kTwoPi * f0 / sr;
    // phase delay of the one-pole at f0
    const double b = lpB;
    const double ph = std::atan2(b * std::sin(wv), 1.0 - b * std::cos(wv));
    const double lpDelay = ph / wv;
    double total = period - lpDelay - 1.0; // one sample for the read-before-write
    total = std::max(2.0, total);
    double whole = std::floor(total - 0.1);
    double frac = total - whole;
    if (frac < 0.1) { frac += 1.0; whole -= 1.0; }
    loopDelay = (float) whole;
    apCoef = (float) ((1.0 - frac) / (1.0 + frac));
    apZ = 0; apX1 = 0; lpZ = 0;
    const double t60 = 4.0 * std::pow(f0 / 80.0, -0.5) * s.decay;
    loopGain = targetLoopGain = (float) std::pow(0.001, 1.0 / (f0 * t60));
    // pickup: comb from the pickup's distance to the string end
    pickup = std::max(1, (int) (period * (0.06 + 0.3 * (1.0 - s.hammer))));
    // excitation: a short half-sine "tangent" pulse, narrower when played harder
    const int len = std::max(2, (int) (period * (0.04 + 0.18 * (1.0 - s.velocity))));
    // (written straight into the delay line: no temporary vector, this runs on the audio thread)
    double mean = 0;
    const int L = (int) loopDelay;
    const int pulse = std::min(len, L);
    for (int i = 0; i < pulse; ++i) mean += (float) std::sin(kPi * (i + 0.5) / len);
    mean /= L;
    for (int i = 0; i < L; ++i)
    {
        const float e = i < pulse ? (float) std::sin(kPi * (i + 0.5) / len) : 0.0f;
        line[(size_t) linePos] = e - (float) mean;
        linePos = (linePos + 1) & lineMask;
    }
    outGain = (float) (s.gain * 0.55);
}

void Voice::damp(float releaseSeconds)
{
    if (!active || damped) return;
    damped = true;
    const float rel = std::max(0.02f, releaseSeconds);
    switch (model)
    {
        case M_Upright: case M_Felt:
        {
            if (note >= 89) break; // the top of a piano has no dampers
            for (int k = 0; k < numOsc; ++k)
            {
                const double f = w[k] * sr / kTwoPi;
                const double t60 = rel / (1.0 + f / 1200.0);
                const double rRel = std::pow(10.0, -3.0 / (std::max(0.01, t60) * sr));
                const double rCur = std::sqrt((double) cr[k] * cr[k] + (double) ci[k] * ci[k]);
                if (rRel < rCur) { cr[k] = (float) (rRel * std::cos(w[k])); ci[k] = (float) (rRel * std::sin(w[k])); }
            }
            break;
        }
        case M_Tine: case M_Reed:
        {
            const double scale = model == M_Tine ? 0.6 : 0.4;
            for (int k = 0; k < numOsc; ++k)
            {
                const double rRel = std::pow(10.0, -3.0 / (std::max(0.01, rel * scale) * sr));
                const double rCur = std::sqrt((double) cr[k] * cr[k] + (double) ci[k] * ci[k]);
                if (rRel < rCur) { cr[k] = (float) (rRel * std::cos(w[k])); ci[k] = (float) (rRel * std::sin(w[k])); }
            }
            break;
        }
        case M_Clavi:
        {
            const double t = std::max(0.015, rel * 0.25);
            targetLoopGain = (float) std::pow(0.001, 1.0 / (freqHz * t));
            lpB = std::min(0.85f, lpB + 0.3f); // the yarn mute also darkens the string
            break;
        }
        case M_Samples:
            sampleReleasing = true;
            sampleRelMul = (float) std::pow(0.001, 1.0 / (rel * sr));
            break;
        default: break;
    }
}

void Voice::kill(float seconds)
{
    if (!active) return;
    killing = true;
    envCount = std::max(1, (int) (seconds * sr));
    envMul = (float) std::pow(0.001, 1.0 / envCount);
}

void Voice::cull()
{
    // drop finished partials from the linear group (keeps [0, numA) intact)
    for (int k = numOsc - 1; k >= numA; --k)
    {
        if (std::abs(re[k]) + std::abs(im[k]) < 2e-6f)
        {
            const int last = numOsc - 1;
            re[k] = re[last]; im[k] = im[last]; cr[k] = cr[last]; ci[k] = ci[last]; w[k] = w[last];
            --numOsc;
        }
    }
}

void Voice::renderAdditive(float* out, int n)
{
    float* __restrict R = re;
    float* __restrict I = im;
    const float* __restrict C = cr;
    const float* __restrict S = ci;
    const int nA = numA, nT = numOsc;
    const bool tine = model == M_Tine, reed = model == M_Reed;
    for (int i = 0; i < n; ++i)
    {
        float sumA = 0, sumB = 0;
        for (int k = 0; k < nA; ++k)
        {
            const float x = R[k] * C[k] - I[k] * S[k];
            const float y = R[k] * S[k] + I[k] * C[k];
            R[k] = x; I[k] = y; sumA += y;
        }
        for (int k = nA; k < nT; ++k)
        {
            const float x = R[k] * C[k] - I[k] * S[k];
            const float y = R[k] * S[k] + I[k] * C[k];
            R[k] = x; I[k] = y; sumB += y;
        }
        float o = sumB;
        if (tine)
        {
            const float s = sumA * drive;
            o += dc.process((s + c2 * s * s + c3 * s * s * s) * nlNorm);
        }
        else if (reed)
        {
            const float s = sumA * drive;
            o += dc.process((std::tanh(s + bias) - std::tanh(bias)) * nlNorm);
        }
        out[i] = o;
    }
    cull();
    if (numOsc == 0) active = false;
    else if (numA > 0 && numOsc == numA)
    {
        float m = 0;
        for (int k = 0; k < numA; ++k) m += std::abs(re[k]) + std::abs(im[k]);
        if (m < 4e-6f) active = false;
    }
}

void Voice::renderClavi(float* out, int n)
{
    const int D = (int) loopDelay;
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        loopGain += 0.02f * (targetLoopGain - loopGain);
        const float x = line[(size_t) ((linePos - 1 - D) & lineMask)];
        // fractional delay allpass
        const float ap = apCoef * x + apX1 - apCoef * apZ;
        apX1 = x; apZ = ap;
        lpZ = (1.0f - lpB) * ap + lpB * lpZ;
        const float y = lpZ * loopGain;
        line[(size_t) linePos] = y;
        linePos = (linePos + 1) & lineMask;
        const float o = y - line[(size_t) ((linePos - 1 - pickup) & lineMask)];
        out[i] = o;
        peak = std::max(peak, std::abs(y));
    }
    if (peak < 1e-5f && (damped || loopGain < 0.9f)) active = false;
    if (peak < 1e-6f) active = false;
}

void Voice::renderSample(float* out, int n, const SampleSet* set)
{
    if (set == nullptr || zone < 0 || zone >= (int) set->zones.size()) { active = false; std::fill(out, out + n, 0.0f); return; }
    const auto& z = set->zones[(size_t) zone];
    const int frames = z.frames();
    const float* L = z.left.data();
    const float* Rr = z.right.empty() ? nullptr : z.right.data();
    for (int i = 0; i < n; ++i)
    {
        const int ip = (int) pos;
        if (ip >= frames - 1) { active = false; std::fill(out + i, out + n, 0.0f); return; }
        const float f = (float) (pos - ip);
        auto at = [&](const float* d, int j) { return d[std::min(frames - 1, std::max(0, j))]; };
        auto herm = [&](const float* d)
        {
            const float xm = at(d, ip - 1), x0 = d[ip], x1 = at(d, ip + 1), x2 = at(d, ip + 2);
            const float c1 = 0.5f * (x1 - xm), c2v = xm - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3v = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
            return ((c3v * f + c2v) * f + c1) * f + x0;
        };
        float s = herm(L);
        if (Rr != nullptr) s = 0.5f * (s + herm(Rr));
        if (sampleReleasing) sampleEnv *= sampleRelMul;
        out[i] = s * sampleEnv;
        pos += inc;
    }
    if (sampleEnv < 1e-4f) active = false;
}

void Voice::render(float* l, float* r, int n, const SampleSet* set)
{
    if (!active) return;
    if ((int) scratch.size() < n) return; // never allocate on the audio thread; caller chunks blocks
    float* buf = scratch.data();
    switch (model)
    {
        case M_Clavi: renderClavi(buf, n); break;
        case M_Samples: renderSample(buf, n, set); break;
        default: renderAdditive(buf, n); break;
    }
    if (attackPos < attackLen)
    {
        // hammer contact time: a short raised-cosine onset instead of a hard edge
        for (int i = 0; i < n && attackPos < attackLen; ++i, ++attackPos)
            buf[i] *= 0.5f - 0.5f * std::cos((float) kPi * (float) attackPos / (float) attackLen);
    }
    const float a = outGain * gl, b = outGain * gr;
    if (killing)
    {
        for (int i = 0; i < n; ++i)
        {
            env *= envMul;
            l[i] += buf[i] * a * env; r[i] += buf[i] * b * env;
        }
        envCount -= n;
        if (envCount <= 0 || env < 1e-4f) active = false;
    }
    else
        for (int i = 0; i < n; ++i) { l[i] += buf[i] * a; r[i] += buf[i] * b; }
}

//==============================================================================
// Engine

KeysEngine::KeysEngine() { prepare(48000.0, 512); }

KeysEngine::~KeysEngine()
{
    delete samples;
    delete pendingSamples.exchange(nullptr);
    delete retiredSamples.exchange(nullptr);
}

void KeysEngine::prepare(double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    maxBlock = std::max(1, maxBlockSize);
    for (auto& v : voices) v.prepare(sr);
    busL.assign(256, 0.0f);
    busR.assign(256, 0.0f);
    room.prepare(sr);
    phaser.prepare(sr);
    roomLpL.lowpass(7000, 0.6, sr); roomLpR = roomLpL;
    busModel = -1; busFelt = -1; lastTone = 1e9f; lastRoomSize = -1; lastTuneForReson = 1e9f;
    reset();
    setParams(params);
}

void KeysEngine::reset()
{
    for (auto& v : voices) { v.kill(0.0f); v.note = -1; }
    for (auto& v : voices) if (v.isActive()) { float d[1] = { 0 }; v.render(d, d, 1, samples); }
    for (auto& b : bursts) b.active = false;
    for (auto* f : { &feltL, &feltR, &lowL, &lowR, &highL, &highR, &roomLpL, &roomLpR }) f->reset();
    for (auto& b : bodyL) b.reset();
    for (auto& b : bodyR) b.reset();
    for (auto& b : reson) b.reset();
    shaperL.reset(); shaperR.reset();
    room.clear();
    phaser.reset();
    sustain = sostenutoPedal = false;
    softPedal = 0;
    tremPhase = 0;
}

float KeysEngine::curvedVelocity(float v) const
{
    v = clampf(v, 0.0f, 1.0f);
    const float e = std::pow(2.0f, -params.velCurve * 1.5f); // positive curve = more sensitive
    return std::pow(v, e);
}

float KeysEngine::velocityGain(float v) const
{
    const float range = 8.0f + 40.0f * params.dynamics;
    return dbToGain(-range * (1.0f - v));
}

float KeysEngine::noteFrequency(int note) const
{
    const float x = (float) (note - 60) / 48.0f;
    const bool electric = params.model == M_Tine || params.model == M_Reed || params.model == M_Clavi;
    const float stretchCents = params.stretch * 28.0f * x * x * x * (electric ? 0.35f : 1.0f);
    return 440.0f * std::pow(2.0f, ((float) note - 69.0f) / 12.0f + (params.tuneCents + stretchCents) / 1200.0f);
}

void KeysEngine::setParams(const EngineParams& p)
{
    params = p;
    updateBusFilters();
    const int ramp = (int) (0.02 * sr);
    const float m = params.mic;
    closeGain.set(1.0f - 0.55f * m, ramp);
    roomGain.set(1.25f * m, ramp);
    driveAmt.set(params.drive, ramp);
    tremDepth.set(params.tremDepth, ramp);
    phaserMix.set(params.phaser, ramp);
    outGain.set(dbToGain(params.levelDb) * 0.5f, ramp);
    widthAmt.set(params.width, ramp);
    const bool piano = isPianoModel(params.model);
    resonGain.set(piano ? params.resonance : params.resonance * 0.3f, ramp);
}

void KeysEngine::updateBusFilters()
{
    const int m = params.model;
    const float felt = m == M_Felt ? std::min(1.0f, 0.45f + 0.55f * params.felt) : (isPianoModel(m) ? params.felt : 0.0f);
    if (m != busModel)
    {
        busModel = m;
        auto setBoth = [&](int i, auto fn) { fn(bodyL[(size_t) i]); fn(bodyR[(size_t) i]); };
        auto flat = [&](Biquad& b) { b.set(1, 0, 0, 1, 0, 0); };
        for (int i = 0; i < 4; ++i) setBoth(i, flat);
        switch (m)
        {
            case M_Upright: case M_Felt:
                setBoth(0, [&](Biquad& b) { b.peak(115, 1.0, 3.0, sr); });
                setBoth(1, [&](Biquad& b) { b.peak(250, 1.2, 2.0, sr); });
                setBoth(2, [&](Biquad& b) { b.peak(1800, 0.8, -2.0, sr); });
                setBoth(3, [&](Biquad& b) { b.highShelf(7500, -2.5, sr); });
                break;
            case M_Tine:
                setBoth(0, [&](Biquad& b) { b.peak(200, 0.9, 1.5, sr); });
                setBoth(1, [&](Biquad& b) { b.highShelf(6000, -4.0, sr); });
                setBoth(2, [&](Biquad& b) { b.highpass(35, 0.7, sr); });
                break;
            case M_Reed:
                setBoth(0, [&](Biquad& b) { b.peak(900, 0.7, 3.0, sr); });
                setBoth(1, [&](Biquad& b) { b.lowShelf(120, -2.0, sr); });
                setBoth(2, [&](Biquad& b) { b.highShelf(7000, -3.0, sr); });
                break;
            case M_Clavi:
                setBoth(0, [&](Biquad& b) { b.highpass(70, 0.7, sr); });
                setBoth(1, [&](Biquad& b) { b.peak(2500, 0.9, 3.0, sr); });
                setBoth(2, [&](Biquad& b) { b.lowShelf(200, -3.0, sr); });
                break;
            default: break;
        }
    }
    if (std::abs(felt - busFelt) > 1e-4f)
    {
        busFelt = felt;
        if (felt <= 0.001f) { feltL.set(1, 0, 0, 1, 0, 0); feltR = feltL; }
        else { feltL.lowpass(16000.0 * std::pow(0.12, (double) felt), 0.6, sr); feltR.b0 = feltL.b0; feltR.b1 = feltL.b1; feltR.b2 = feltL.b2; feltR.a1 = feltL.a1; feltR.a2 = feltL.a2; }
    }
    if (std::abs(params.tone - lastTone) > 1e-4f)
    {
        lastTone = params.tone;
        lowL.lowShelf(250, -params.tone * 5.0, sr);
        highL.highShelf(3000, params.tone * 8.0, sr);
        auto copy = [](const Biquad& s, Biquad& d) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; };
        copy(lowL, lowR); copy(highL, highR);
    }
    if (std::abs(params.roomSize - lastRoomSize) > 1e-4f) { lastRoomSize = params.roomSize; room.setSize(params.roomSize); }
    if (std::abs(params.tuneCents - lastTuneForReson) > 0.01f)
    {
        lastTuneForReson = params.tuneCents;
        for (int i = 0; i < 24; ++i)
        {
            const int note = 36 + i; // C2..B3: the open strings that ring when the dampers lift
            const double f = 440.0 * std::pow(2.0, (note - 69) / 12.0 + params.tuneCents / 1200.0);
            resonFreq[(size_t) i] = (float) f;
            // two-pole resonator, about 2.5 s ring
            const double rr = std::pow(10.0, -3.0 / (2.5 * sr));
            const double wv = kTwoPi * f / sr;
            reson[(size_t) i].set((1 - rr * rr) * 0.5, 0, -(1 - rr * rr) * 0.5, 1, -2 * rr * std::cos(wv), rr * rr);
        }
    }
}

int KeysEngine::activeVoices() const
{
    int c = 0;
    for (const auto& v : voices) if (v.isActive()) ++c;
    return c;
}

Voice* KeysEngine::allocVoice()
{
    int active = 0;
    for (auto& v : voices) if (v.isActive() && !v.killing) ++active;
    for (auto& v : voices) if (!v.isActive()) { if (active < params.polyphony) return &v; break; }
    // steal: released voices first (quietest), then the oldest held one
    Voice* best = nullptr; float bestScore = 1e30f;
    for (auto& v : voices)
    {
        if (!v.isActive() || v.killing) continue;
        const bool released = !v.keyDown && !v.sustained && !v.sostenuto;
        const float score = (released ? 0.0f : 1e6f) + (v.releaseVoice ? -1e3f : 0.0f) + v.level() * 100.0f + (float) (v.age % 1000000) * 1e-3f;
        if (score < bestScore) { bestScore = score; best = &v; }
    }
    if (best != nullptr) best->kill(0.006f);
    for (auto& v : voices) if (!v.isActive()) return &v;
    // every slot is busy fading: take the oldest fading one
    Voice* oldest = &voices[0];
    for (auto& v : voices) if (v.age < oldest->age) oldest = &v;
    return oldest;
}

void KeysEngine::startVoice(int note, float vel, bool releaseSample)
{
    Voice::Start s {};
    s.model = releaseSample ? M_Samples : params.model;
    s.note = note;
    s.velocity = vel;
    s.gain = velocityGain(vel);
    s.freq = noteFrequency(note);
    s.hammer = params.hammer;
    s.felt = params.felt;
    s.decay = params.decay;
    s.detune = params.detune;
    s.softPedal = softPedal;
    s.samples = samples;
    s.releaseSample = releaseSample;
    s.seed = 0x1234567u * (uint32_t) (note + 1) + (seedCounter++ & 7u) * 7919u;
    s.zone = -1;
    if (s.model == M_Samples)
    {
        if (samples == nullptr || samples->empty()) return;
        s.zone = releaseSample ? samples->releaseZoneFor(note) : samples->zoneFor(note, vel);
        if (s.zone < 0) return;
        if (releaseSample) s.gain *= 0.5f + params.mechanics;
    }
    Voice* v = allocVoice();
    v->start(s);
    v->age = ++ageCounter;
    v->note = releaseSample ? -1 - note : note;
}

void KeysEngine::burst(float freq, float q, float decaySeconds, float gain, int note)
{
    if (gain <= 1e-6f) return;
    NoiseBurst* slot = nullptr;
    for (auto& b : bursts) if (!b.active) { slot = &b; break; }
    if (slot == nullptr)
    {
        slot = &bursts[0];
        for (auto& b : bursts) if (b.env * b.gain < slot->env * slot->gain) slot = &b;
    }
    slot->active = true;
    slot->bp.reset();
    slot->bp.bandpass(freq, q, sr);
    slot->noise.seed(0xABCDEFu + (uint32_t) seedCounter++ * 2654435761u);
    slot->env = 1;
    slot->decayMul = (float) std::pow(0.001, 1.0 / (std::max(0.002f, decaySeconds) * sr));
    slot->gain = gain;
    const float pan = note < 0 ? 0.0f : clampf((float) (note - 64) / 44.0f, -1, 1) * 0.5f;
    const float a = (float) (0.25 * kPi * (1.0 + pan));
    slot->gl = std::cos(a) * 1.4142f; slot->gr = std::sin(a) * 1.4142f;
}

void KeysEngine::triggerKeyNoise(int note, float vel, bool on)
{
    const float mech = params.mechanics;
    if (mech <= 0) return;
    switch (params.model)
    {
        case M_Upright: case M_Felt:
        {
            const float felt = params.model == M_Felt ? 1.6f : 1.0f + params.felt;
            if (on)
            {
                burst(220, 1.0f, 0.03f, mech * (0.06f + 0.1f * vel) * vel * felt, note);
                burst(2600, 0.9f, 0.008f, mech * 0.025f * vel, note);
            }
            else if (note < 89)
            {
                burst(360, 1.1f, 0.045f, mech * 0.022f * felt, note);
                burst(950, 1.4f, 0.015f, mech * 0.012f * felt, note);
            }
            break;
        }
        case M_Samples:
            if (on) burst(220, 1.0f, 0.03f, mech * 0.03f * vel, note);
            break;
        case M_Tine:
            if (on) burst(1300, 1.2f, 0.007f, mech * 0.03f * vel, note);
            else burst(600, 1.0f, 0.02f, mech * 0.015f, note);
            break;
        case M_Reed:
            if (on) burst(2100, 1.0f, 0.006f, mech * 0.03f * vel, note);
            else burst(450, 1.0f, 0.02f, mech * 0.015f, note);
            break;
        case M_Clavi:
            if (on) burst(3200, 1.0f, 0.004f, mech * 0.03f * vel, note);
            else burst(1500, 1.3f, 0.025f, mech * 0.05f, note); // the famous key-off thwack
            break;
        default: break;
    }
}

void KeysEngine::noteOn(int note, float velocity01)
{
    if (note < 0 || note > 127) return;
    if (velocity01 <= 0) { noteOff(note); return; }
    const float vel = curvedVelocity(velocity01);
    // re-striking a ringing note: the hammer stops the old vibration
    for (auto& v : voices)
        if (v.isActive() && v.note == note && !v.killing) v.kill(0.012f);
    startVoice(note, vel, false);
    triggerKeyNoise(note, vel, true);
}

void KeysEngine::releaseVoice(Voice& v)
{
    v.damp(params.release);
    if (v.model == M_Samples && samples != nullptr && !v.releaseVoice)
        startVoice(v.note, v.velocity, true);
}

void KeysEngine::noteOff(int note)
{
    for (auto& v : voices)
    {
        if (!v.isActive() || v.note != note || !v.keyDown) continue;
        v.keyDown = false;
        if (sustain) { v.sustained = true; continue; }
        if (v.sostenuto) continue;
        if (!v.killing) { releaseVoice(v); triggerKeyNoise(note, v.velocity, false); }
    }
}

void KeysEngine::controller(int cc, int value)
{
    const bool down = value >= 64;
    if (cc == 64)
    {
        if (down == sustain) return;
        sustain = down;
        const float pn = params.pedalNoise * (isPianoModel(params.model) ? 1.0f : 0.4f);
        if (down)
        {
            burst(480, 0.5f, 0.28f, pn * 0.035f, -1);
            burst(120, 0.9f, 0.06f, pn * 0.05f, -1);
            for (auto& v : voices) if (v.isActive() && v.keyDown) v.sustained = true;
        }
        else
        {
            burst(200, 0.8f, 0.09f, pn * 0.05f, -1);
            burst(1400, 0.7f, 0.05f, pn * 0.012f, -1);
            for (auto& v : voices)
            {
                if (!v.isActive() || !v.sustained) continue;
                v.sustained = false;
                if (!v.keyDown && !v.sostenuto && !v.killing) releaseVoice(v);
            }
        }
    }
    else if (cc == 66)
    {
        if (down == sostenutoPedal) return;
        sostenutoPedal = down;
        for (auto& v : voices)
        {
            if (!v.isActive()) continue;
            if (down) { if (v.keyDown) v.sostenuto = true; }
            else if (v.sostenuto)
            {
                v.sostenuto = false;
                if (!v.keyDown && !v.sustained && !sustain && !v.killing) releaseVoice(v);
            }
        }
    }
    else if (cc == 67) softPedal = down ? 1.0f : 0.0f;
    else if (cc == 120 || cc == 123) allNotesOff();
}

void KeysEngine::allNotesOff()
{
    for (auto& v : voices) if (v.isActive()) { v.keyDown = false; v.sustained = false; v.sostenuto = false; v.kill(0.05f); }
    sustain = sostenutoPedal = false;
}

bool KeysEngine::offerSampleSet(SampleSet* set)
{
    collectGarbage();
    SampleSet* expected = nullptr;
    if (!pendingSamples.compare_exchange_strong(expected, set)) return false;
    return true;
}

void KeysEngine::collectGarbage()
{
    delete retiredSamples.exchange(nullptr);
}

void KeysEngine::process(float* outL, float* outR, int numSamples)
{
    std::fill(outL, outL + numSamples, 0.0f);
    std::fill(outR, outR + numSamples, 0.0f);

    // pick up a new sample set (only once the previous one was collected)
    if (pendingSamples.load() != nullptr && retiredSamples.load() == nullptr)
    {
        SampleSet* incoming = pendingSamples.exchange(nullptr);
        for (auto& v : voices) if (v.isActive() && v.model == M_Samples) { v.kill(0.0f); v.note = -1; }
        // voices using the old set must stop before it is freed: silence them now
        for (auto& v : voices) if (v.isActive() && v.model == M_Samples) { float d[1] = { 0 }; v.render(d, d, 1, samples); }
        retiredSamples.store(samples);
        samples = incoming;
    }

    const double tremInc = params.tremRate / sr;
    bool badOutput = false;
    int done = 0;
    while (done < numSamples)
    {
        const int n = std::min(256, numSamples - done);
        float* L = busL.data();
        float* R = busR.data();
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        for (auto& v : voices) if (v.isActive()) v.render(L, R, n, samples);
        for (auto& b : bursts)
        {
            if (!b.active) continue;
            for (int i = 0; i < n; ++i)
            {
                const float s = b.bp.process(b.noise.next()) * b.env * b.gain;
                b.env *= b.decayMul;
                L[i] += s * b.gl; R[i] += s * b.gr;
            }
            if (b.env < 1e-4f) b.active = false;
        }

        float* oL = outL + done;
        float* oR = outR + done;
        const bool useFelt = busFelt > 0.001f;
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            for (int k = 0; k < 4; ++k) { l = bodyL[(size_t) k].process(l); r = bodyR[(size_t) k].process(r); }
            if (useFelt) { l = feltL.process(l); r = feltR.process(r); }

            // sympathetic strings: ring when the dampers are lifted, faintly otherwise
            const float rg = resonGain.next() * (sustain ? 1.0f : 0.15f);
            if (rg > 1e-4f)
            {
                const float in = 0.5f * (l + r) * 0.35f;
                float ra = 0, rb = 0;
                for (int k = 0; k < 24; k += 2) { ra += reson[(size_t) k].process(in); rb += reson[(size_t) k + 1].process(in); }
                l += ra * rg; r += rb * rg;
            }
            else if (sustain || resonGain.target > 0)
            {
                for (int k = 0; k < 24; ++k) reson[(size_t) k].process(0.0f);
            }

            const float d = driveAmt.next();
            if (d > 0.001f)
            {
                const float g = 1.0f + 14.0f * d * d;
                const float mk = 1.0f / std::sqrt(g);
                l = l * (1 - d) + shaperL.process(l * g) * mk * d * 1.6f;
                r = r * (1 - d) + shaperR.process(r * g) * mk * d * 1.6f;
            }

            const float pm = phaserMix.next();
            if (pm > 0.001f) phaser.process(l, r, pm, 0.35f);

            const float td = tremDepth.next();
            tremPhase += tremInc; if (tremPhase >= 1) tremPhase -= 1;
            if (td > 0.001f)
            {
                const float s = (float) std::sin(kTwoPi * tremPhase);
                if (params.tremMode == 0) { const float g = 1.0f - td * 0.5f * (1.0f + s); l *= g; r *= g; }
                else { l *= 1.0f - td * 0.5f * (1.0f + s); r *= 1.0f - td * 0.5f * (1.0f - s); }
            }

            l = highL.process(lowL.process(l));
            r = highR.process(lowR.process(r));

            float wl, wr;
            room.process(roomLpL.process(l), roomLpR.process(r), wl, wr);
            const float cg = closeGain.next(), rgn = roomGain.next();
            l = l * cg + wl * rgn;
            r = r * cg + wr * rgn;

            const float wd = widthAmt.next();
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * wd;
            l = mid + side; r = mid - side;

            const float og = outGain.next();
            l *= og; r *= og;
            // gentle safety clip above -1 dBFS
            auto safe = [](float x) { const float a = std::abs(x); return a < 0.89f ? x : std::copysign(0.89f + 0.09f * std::tanh((a - 0.89f) / 0.09f), x); };
            l = safe(l); r = safe(r);
            if (!std::isfinite(l) || !std::isfinite(r)) { l = r = 0; badOutput = true; }
            oL[i] = l; oR[i] = r;
        }
        done += n;
    }

    // a NaN anywhere: reset rather than ring forever
    if (badOutput) reset();
}
} // namespace ru
