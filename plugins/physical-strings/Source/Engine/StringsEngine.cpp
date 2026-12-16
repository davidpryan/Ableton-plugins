#include "StringsEngine.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace ps
{
EngineParams EngineParams::fromValues(const float* v)
{
    EngineParams p;
    p.model = std::min(kNumModels - 1, std::max(0, (int) (v[P_MODEL] + 0.5f)));
    p.hardness = v[P_HARDNESS] * 0.01f;
    p.position = v[P_POSITION] * 0.01f;
    p.noise = v[P_NOISE] * 0.01f;
    p.velSens = v[P_VELSENS] * 0.01f;
    p.releaseSec = v[P_RELEASE] * 0.001f;
    p.ring = v[P_RELEASE] >= kReleaseRingMs - 1.0f;
    p.polyphony = polyphonyFor(v[P_POLY]);
    p.decay = v[P_DECAY] * 0.01f;
    p.damping = v[P_DAMPING] * 0.01f;
    p.character = v[P_CHARACTER] * 0.01f;
    p.body = v[P_BODY] * 0.01f;
    p.tuneCents = v[P_TUNE];
    p.drift = v[P_DRIFT] * 0.01f;
    p.drone = v[P_DRONE] > 0.5f;
    p.droneCycleSec = v[P_DRONERATE];
    p.droneTuning = std::min(3, std::max(0, (int) (v[P_DRONETUNING] + 0.5f)));
    p.reverb = v[P_REVERB] * 0.01f;
    p.roomSize = v[P_ROOMSIZE] * 0.01f;
    p.width = v[P_WIDTH] * 0.01f;
    p.spread = v[P_SPREAD] * 0.01f;
    p.tone = v[P_TONE] * 0.01f;
    p.levelDb = v[P_LEVEL];
    return p;
}

namespace
{
constexpr float kJawRest = -0.3f; // jawari allpass coefficient at rest
bool isModal(int model) { return model == M_MusicBox || model == M_Kalimba || model == M_Marimba; }

// Euler-Bernoulli beam mode shapes, normalised so the largest |value| along the beam is about 1.
// Clamped-free (cantilever: music-box tooth, kalimba tine), x = 0 at the clamp.
double cantileverShape(int k, double x)
{
    static const double beta[] = { 1.8751, 4.6941, 7.8548, 10.9955, 14.1372, 17.2788 };
    const double b = beta[std::min(k, 5)];
    const double s = (std::cosh(b) + std::cos(b)) / (std::sinh(b) + std::sin(b));
    const double bx = b * x;
    return 0.5 * (std::cosh(bx) - std::cos(bx) - s * (std::sinh(bx) - std::sin(bx)));
}
// Free-free bar (marimba), x in [0, 1].
double freeBarShape(int k, double x)
{
    static const double beta[] = { 4.7300, 7.8532, 10.9956, 14.1372, 17.2788 };
    const double b = beta[std::min(k, 4)];
    const double s = (std::cosh(b) - std::cos(b)) / (std::sinh(b) - std::sin(b));
    const double bx = b * x;
    return 0.5 * (std::cosh(bx) + std::cos(bx) - s * (std::sinh(bx) + std::sin(bx)));
}

float lerpLog(float a, float b, float t) { return a * std::pow(b / a, t); }

// Evens out loudness across the range (measured: one mezzo-forte note, 36 to 96).
float noteGain(int model, float freq)
{
    static const float below[kNumModels] = { -0.25f, 0.0f, 0.15f, 0.15f, 0.4f };
    static const float above[kNumModels] = { 0.0f, 0.3f, 0.35f, 0.45f, 0.45f };
    const float r = std::max(0.05f, freq / 262.0f);
    return std::pow(r, r < 1.0f ? below[model] : above[model]);
}

// Gentle safety limiter on the output: transparent below 0.8, never reaches 1.
float softLimit(float x)
{
    const float a = std::abs(x);
    if (a <= 0.8f) return x;
    const float y = 0.8f + 0.199f * std::tanh((a - 0.8f) / 0.199f);
    return x < 0 ? -y : y;
}
} // namespace

//==============================================================================
void Voice::prepare(double sampleRate)
{
    sr = sampleRate;
    int len = 1;
    while (len < (int) (sr / 18.0) + 16) len <<= 1;
    line.assign((size_t) len, 0.0f);
    lineMask = len - 1;
    linePos = 0;
    dc.setup(sr, 8.0);
    active = false;
}

void Voice::start(const Start& s)
{
    active = true;
    note = s.note; model = s.model;
    env = 1; envMul = 1; killing = damped = false;
    peak = 0; quietBlocks = 0; ageSamples = 0; lastNoise = 0;
    const float th = (std::max(-1.0f, std::min(1.0f, s.pan)) + 1.0f) * 0.25f * (float) kPi;
    gl = std::cos(th) * 1.41421356f; gr = std::sin(th) * 1.41421356f;
    noise.seed(s.seed);
    if (isModal(model)) setupModal(s);
    else setupString(s);
    setupExcitation(s);
}

void Voice::restrike(const Start& s)
{
    if (!active || killing || damped || s.model != model) { start(s); return; }
    if (!isModal(model))
    {
        // the finger or plectrum stops part of the old vibration before the new pluck
        const float keep = model == M_Tanpura ? 0.6f : 0.35f;
        for (auto& v : line) v *= keep;
        out1 *= keep;
    }
    ageSamples = 0; quietBlocks = 0;
    setupExcitation(s);
}

void Voice::setupExcitation(const Start& s)
{
    // contact time: soft to hard, per instrument (seconds)
    static const float softT[kNumModels] = { 0.0007f, 0.0018f, 0.0030f, 0.0040f, 0.0035f };
    static const float hardT[kNumModels] = { 0.00008f, 0.00025f, 0.00035f, 0.00035f, 0.00040f };
    // stiffer (higher) tines, bars and strings push back sooner, so contact gets shorter up the range
    const float noteT = std::max(0.3f, std::min(2.0f, std::sqrt(262.0f / std::max(20.0f, s.freq))));
    const float tc = lerpLog(softT[model], hardT[model], std::max(0.0f, std::min(1.0f, s.hardness))) * noteT;
    pulseLen = std::max(2, (int) std::lround(tc * sr));
    pulsePos = 0;
    if (isModal(model))
    {
        pulseAmp = (float) (kPi / (2.0 * pulseLen)) * s.gain; // unit area
        combLag = 0; combGain = 0;
    }
    else
    {
        pulseLen = std::max(std::min(pulseLen, (int) (period * 0.45f)), std::max(2, (int) (period * 0.06f)));
        pulseAmp = s.gain * std::max(0.5f, std::min(1.4f, std::sqrt(0.2f * period / (float) pulseLen)));
        const float posFrac = 0.04f + 0.46f * std::max(0.0f, std::min(1.0f, s.position));
        combLag = std::max(1, (int) std::lround(posFrac * period));
        combGain = 0.95f;
    }

    static const float noiseHz[kNumModels] = { 6500, 2600, 1900, 900, 3000 };
    static const float noiseSec[kNumModels] = { 0.004f, 0.012f, 0.018f, 0.007f, 0.014f };
    static const float noiseLvl[kNumModels] = { 0.9f, 0.6f, 0.45f, 0.9f, 0.5f };
    noiseBp.reset();
    noiseBp.bandpass(std::min((double) noiseHz[model] * (0.7 + 0.6 * s.hardness), 0.4 * sr), 1.1, sr);
    noiseEnv = s.noise * noiseLvl[model] * (0.25f + 0.75f * s.velocity);
    noiseMul = (float) std::exp(-6.907755 / (noiseSec[model] * sr));
    noiseExcite = isModal(model) ? 0.02f : 0.25f;
    noiseDirect = 0.35f;
}

void Voice::setupModal(const Start& s)
{
    bank.clear();
    fundMode = -1;
    buzz = 0; buzzEnv = 0; buzzBp.reset();
    const double f0 = s.freq;
    const double pos = std::max(0.0f, std::min(1.0f, s.position));
    const double c = std::max(0.0f, std::min(1.0f, s.character));
    const double d = std::max(0.0f, std::min(1.0f, s.damping));

    const double* ratios; const double* amps; int nm; double baseT60, noteExp, dampBase;
    static const double mbR[] = { 1.0, 6.267, 17.547, 34.386, 56.843, 84.91 };
    static const double mbA[] = { 1.0, 0.55, 0.30, 0.16, 0.08, 0.04 };
    static const double kaR[] = { 1.0, 5.93, 14.65, 27.2, 43.1 };
    static const double kaA[] = { 1.0, 0.7, 0.28, 0.1, 0.04 };
    static const double maR[] = { 1.0, 3.99, 9.95, 17.6, 27.1 };
    static const double maA[] = { 1.0, 0.55, 0.30, 0.12, 0.05 };
    if (model == M_MusicBox) { ratios = mbR; amps = mbA; nm = 6; baseT60 = 4.5; noteExp = 0.45; dampBase = 0.8; }
    else if (model == M_Kalimba) { ratios = kaR; amps = kaA; nm = 5; baseT60 = 3.6; noteExp = 0.45; dampBase = 0.8; }
    else { ratios = maR; amps = maA; nm = 5; baseT60 = 1.5; noteExp = 0.6; dampBase = 1.9; }

    double t60 = baseT60 * std::pow(262.0 / f0, noteExp) * s.decay;
    if (model == M_Marimba) t60 *= 1.0 + 1.3 * c; // tube resonator sustains the fundamental
    t60 = std::max(0.08, std::min(40.0, t60));
    const double dampK = dampBase * (0.1 + 2.25 * std::pow(d, 1.5));

    for (int k = 0; k < nm; ++k)
    {
        const double fk = f0 * ratios[k];
        if (fk >= 0.45 * sr) break;
        // where the pin, thumb or mallet meets the tooth, tine or bar
        double shape;
        if (model == M_Marimba) shape = std::abs(freeBarShape(k, 0.5 - 0.42 * pos)) * 0.95 + 0.05;
        else shape = std::abs(cantileverShape(k, 1.0 - 0.4 * pos)) + 0.03;
        double a = amps[k] * shape;
        double tk = t60 / (1.0 + dampK * std::pow(ratios[k] - 1.0, 0.8));
        // air and mounting losses: very high modes never ring long
        tk = std::min(tk, 9000.0 / fk + 0.05);
        if (k == 0 && model == M_Marimba) a *= 1.0 + 1.4 * c;
        if (model == M_MusicBox && k < 3 && c > 0.001)
        {
            // a second, slightly detuned tooth for the note: the shimmer of a double comb
            const double det = std::pow(2.0, (2.0 + 7.0 * c) / 1200.0);
            bank.addMode(fk * det, tk * 0.95, a * 0.85 * c, sr);
            a *= 1.0 - 0.3 * c;
        }
        const int idx = bank.addMode(fk, tk, a, sr);
        if (k == 0) fundMode = idx;
    }

    if (model == M_Kalimba && c > 0.001)
    {
        buzz = (float) c;
        buzzBp.bandpass(std::min(3400.0, 0.4 * sr), 1.4, sr);
    }
    static const float gains[kNumModels] = { 0.25f, 0.22f, 0.4f, 0.55f, 0.42f };
    outGain = gains[model];
}

void Voice::setupString(const Start& s)
{
    std::fill(line.begin(), line.end(), 0.0f);
    linePos = 0; out1 = 0; lpZ = 0; apX.fill(0); apY.fill(0); jawEnv = 0; jawAvg = 0; jawS.fill(0); dc.reset();
    freq = std::min(s.freq, (float) sr / 6.0f);
    period = (float) (sr / freq);
    const float c = std::max(0.0f, std::min(1.0f, s.character));
    const float d = std::max(0.0f, std::min(1.0f, s.damping));
    const float noteScale = std::min(1.0f, std::pow(262.0f / freq, 0.35f)); // treble strings lose less per period

    double t60;
    if (model == M_Harp)
    {
        loopA = (0.03f + 0.62f * d * d) * (1.0f - 0.5f * c) * noteScale;
        t60 = 4.5 * std::pow(262.0 / freq, 0.6) * (1.0 + 0.8 * c);
        apA = -c * std::max(0.2f, std::min(0.8f, 0.8f * std::pow(110.0f / freq, 0.35f)));
        jawari = 0;
    }
    else // tanpura
    {
        loopA = (0.01f + 0.45f * d * d) * noteScale;
        t60 = 12.0 * std::pow(130.0 / freq, 0.3) * (1.0 + 0.4 * c);
        apA = 0;
        jawari = c;
    }
    loopA = std::max(0.0f, std::min(0.8f, loopA));
    t60 = std::max(0.15, std::min(40.0, t60 * s.decay));

    const double w0 = kTwoPi * freq / sr;
    const std::complex<double> e1 = std::polar(1.0, -w0);
    auto allpassDelay = [&](double a)
    {
        const std::complex<double> h = (a + e1) / (1.0 + a * e1);
        double ph = -std::arg(h);
        if (ph < 0) ph += kTwoPi;
        return ph / w0;
    };
    const std::complex<double> hLoss = (1.0 - loopA) / (1.0 - (double) loopA * e1);
    const double pdLoss = -std::arg(hLoss) / w0;
    // keep the extra filter delay well inside one period, so high notes still tune
    while (apA < -0.01f && 4.0 * allpassDelay(apA) > 0.3 * period) apA *= 0.8f;
    jawRel = (float) std::exp(-1.0 / (0.08 * sr));
    if (jawari > 0 && 4.0 * allpassDelay(kJawRest) > 0.35 * period) jawari = 0; // too short a string to buzz
    const double pdAp = apA != 0 ? 4.0 * allpassDelay(apA) : 0.0;
    const double pdJaw = jawari > 0 ? 4.0 * allpassDelay(kJawRest) : 0.0;
    pdTotal = (float) (pdLoss + pdAp + pdJaw);
    const double perPeriod = std::pow(10.0, -3.0 / (freq * t60));
    loopG = (float) std::min(0.99995, perPeriod / std::abs(hLoss));
    lastPitch = -1.0f;
    updateStringTuning(1.0f);
    static const float gains[kNumModels] = { 0.25f, 0.22f, 0.4f, 0.55f, 0.42f };
    outGain = gains[model];
}

void Voice::updateStringTuning(float pitch)
{
    if (pitch == lastPitch) return;
    lastPitch = pitch;
    readDelay = std::max(1.2f, std::min((float) lineMask - 4.0f, period / pitch - 1.0f - pdTotal));
}

void Voice::damp(float releaseSeconds)
{
    damped = true;
    const float m = (float) std::exp(-6.907755 / (std::max(0.005f, releaseSeconds) * sr));
    envMul = std::min(envMul, m);
}

void Voice::kill(float seconds)
{
    killing = true;
    envMul = std::min(envMul, (float) std::exp(-6.907755 / (std::max(0.0005f, seconds) * sr)));
}

float Voice::excitation()
{
    float x = 0;
    if (pulsePos < pulseLen + combLag)
    {
        const float invL = (float) kPi / (float) pulseLen;
        if (pulsePos < pulseLen) x += pulseAmp * std::sin(((float) pulsePos + 0.5f) * invL);
        if (combGain > 0)
        {
            const int q = pulsePos - combLag;
            if (q >= 0 && q < pulseLen) x -= combGain * pulseAmp * std::sin(((float) q + 0.5f) * invL);
        }
        ++pulsePos;
    }
    lastNoise = 0;
    if (noiseEnv > 1e-5f)
    {
        lastNoise = noiseBp.process(noise.next()) * noiseEnv;
        noiseEnv *= noiseMul;
    }
    return x + lastNoise * noiseExcite;
}

float Voice::renderModalSample(float x)
{
    float y = bank.process(x);
    if (buzz > 0 && fundMode >= 0)
    {
        // a loose buzzer (beads, a rattling wire) touching the tine near its peaks
        const float a = bank.modeAmplitude(fundMode);
        const float f = bank.modeOutput(fundMode);
        const float gate = f > 0.55f * a ? 1.0f : 0.0f;
        const float drive = a / (a + 0.08f);
        buzzEnv += 0.05f * (gate * drive - buzzEnv);
        y += buzzBp.process(noise.next() * buzzEnv) * buzz * 0.9f;
    }
    return y;
}

float Voice::renderStringSample(float x, float rd)
{
    const int i = (int) rd;
    const float t = rd - (float) i;
    auto tap = [this](int k) { return line[(size_t) ((linePos - 1 - k) & lineMask)]; };
    const float x0 = tap(i - 1), x1 = tap(i), x2 = tap(i + 1), x3 = tap(i + 2);
    const float c0 = -t * (t - 1) * (t - 2) * (1.0f / 6.0f);
    const float c1 = (t + 1) * (t - 1) * (t - 2) * 0.5f;
    const float c2 = -(t + 1) * t * (t - 2) * 0.5f;
    const float c3 = (t + 1) * t * (t - 1) * (1.0f / 6.0f);
    const float y = c0 * x0 + c1 * x1 + c2 * x2 + c3 * x3;
    out1 = y;

    // frequency-dependent loss (one-pole lowpass) and per-period decay
    lpZ = (1.0f - loopA) * y + loopA * lpZ;
    float f = loopG * lpZ;
    if (apA != 0)
        for (int k = 0; k < 4; ++k)
        {
            const float v = apA * f + apX[(size_t) k] - apA * apY[(size_t) k];
            apX[(size_t) k] = f; apY[(size_t) k] = v;
            f = v;
        }
    if (jawari > 0)
    {
        // jawari: on its upswing the string wraps onto the broad curved bridge, which shortens its
        // speaking length in time with its own motion. That is a delay modulated by the string's
        // displacement, built from orthogonal first-order allpasses: they stay lossless however
        // fast the coefficient moves, so the buzz can be strong and the loop is still passive.
        // Displacement is taken relative to the current amplitude, so the buzz lasts through the
        // decay as it does on a well-set jawari, and its average is removed to hold the pitch.
        jawEnv = std::max(std::abs(y), jawEnv * jawRel);
        const float u = std::max(0.0f, y) / (jawEnv + 1e-4f);
        jawAvg += 0.0005f * (u - jawAvg);
        const float a = std::max(-0.9f, std::min(0.6f, kJawRest - 1.3f * jawari * (u - jawAvg)));
        const float kk = std::sqrt(1.0f - a * a);
        for (auto& st : jawS)
        {
            const float out = a * f + kk * st;
            st = kk * f - a * st;
            f = out;
        }
    }
    f = std::max(-4.0f, std::min(4.0f, f));
    line[(size_t) linePos] = f + x;
    linePos = (linePos + 1) & lineMask;
    return y;
}

void Voice::render(float* l, float* r, int n, float pitch)
{
    if (!active) return;
    const bool modal = isModal(model);
    if (modal) bank.setPitch(pitch);
    else updateStringTuning(pitch);

    float blockPeak = 0;
    for (int i = 0; i < n; ++i)
    {
        const float x = excitation();
        float y = modal ? renderModalSample(x) : dc.process(renderStringSample(x, readDelay));
        y = (y * outGain + lastNoise * noiseDirect) * env;
        env *= envMul;
        l[i] += y * gl;
        r[i] += y * gr;
        blockPeak = std::max(blockPeak, std::abs(y));
    }
    ageSamples += n;
    peak = std::max(blockPeak, peak * 0.97f);
    if (!std::isfinite(blockPeak)) { active = false; return; }
    if (killing && env < 1e-4f) { active = false; return; }
    const bool excitationDone = pulsePos >= pulseLen + combLag && noiseEnv < 1e-5f;
    if (excitationDone && ageSamples > (int) (0.03 * sr) && blockPeak < 2e-5f)
    {
        if (++quietBlocks * n > (int) (0.12 * sr)) active = false;
    }
    else quietBlocks = 0;
}

//==============================================================================
StringsEngine::StringsEngine() { busL.resize(512); busR.resize(512); }

void StringsEngine::prepare(double sampleRate, int block)
{
    sr = sampleRate;
    maxBlock = std::max(1, block);
    for (auto& v : voices) v.prepare(sr);
    room.prepare(sr);
    dcL.setup(sr, 10.0); dcR.setup(sr, 10.0);
    droneRnd.seed(0x51ed27u);
    driftRnd.seed(0x2468aceu);
    busModel = -1; busBody = -1; busTone = 1e9f; busRoom = -1;
    reverbMix.reset(params.reverb);
    outGain.reset(dbToGain(params.levelDb));
    widthAmt.reset(params.width);
    reset();
}

void StringsEngine::reset()
{
    for (auto& v : voices) v.stop();
    room.clear();
    for (auto* b : { &hpL, &hpR, &pk1L, &pk1R, &pk2L, &pk2R, &lowL, &lowR, &highL, &highR }) b->reset();
    dcL.reset(); dcR.reset();
    held.fill(false);
    sustain = false; bend = 0;
    droneOn = droneLatched = false; droneRootNote = -1; droneStep = 0; droneTimer = 0;
    driftPhase = 0; driftValue = driftTarget = 0; driftCount = 0;
}

void StringsEngine::setParams(const EngineParams& p)
{
    const bool droneWas = params.drone;
    params = p;
    if (droneWas != p.drone) updateDrone();
}

float StringsEngine::noteFrequency(int note) const
{
    return 440.0f * std::pow(2.0f, ((float) note - 69.0f) / 12.0f + params.tuneCents / 1200.0f);
}

Voice::Start StringsEngine::makeStart(int note, float vel, float detuneCents, float panOverride, bool usePan)
{
    Voice::Start s;
    s.model = params.model;
    s.note = note;
    s.freq = noteFrequency(note) * std::pow(2.0f, detuneCents / 1200.0f);
    s.velocity = vel;
    const float vs = params.velSens;
    s.gain = ((1.0f - vs) + vs * std::pow(std::max(0.0f, std::min(1.0f, vel)), 1.5f)) * noteGain(params.model, s.freq);
    s.hardness = std::max(0.0f, std::min(1.0f, params.hardness + (vel - 0.6f) * 0.5f * vs));
    s.position = params.position;
    s.decay = params.decay;
    s.damping = params.damping;
    s.character = params.character;
    s.noise = params.noise;
    s.pan = usePan ? panOverride : std::max(-1.0f, std::min(1.0f, (float) (note - 66) / 30.0f * params.spread));
    s.seed = (seedCounter++) * 2654435761u + 0x9e37u;
    return s;
}

Voice* StringsEngine::allocVoice()
{
    Voice* freeV = nullptr;
    int count = 0;
    for (auto& v : voices)
    {
        if (!v.isActive()) { if (freeV == nullptr) freeV = &v; }
        else if (!v.killing) ++count;
    }
    Voice* victim = nullptr;
    if (count >= params.polyphony || freeV == nullptr)
    {
        // steal: quietest released voice first, then the oldest
        float best = 1e30f;
        for (auto& v : voices)
            if (v.isActive() && !v.killing && !v.keyDown && v.level() < best) { best = v.level(); victim = &v; }
        if (victim == nullptr)
        {
            uint64_t oldest = UINT64_MAX;
            for (auto& v : voices)
                if (v.isActive() && !v.killing && v.age < oldest) { oldest = v.age; victim = &v; }
        }
        if (victim != nullptr && freeV != nullptr) victim->kill();
    }
    if (freeV != nullptr) return freeV;
    if (victim != nullptr) return victim;
    // every slot is fading out: take the quietest
    Voice* q = &voices[0];
    for (auto& v : voices) if (v.level() < q->level()) q = &v;
    return q;
}

void StringsEngine::playNote(int note, float vel, int droneString, float detuneCents)
{
    float pan = 0; bool usePan = false;
    if (droneString >= 0)
    {
        static const float dronePan[kNumDroneStrings] = { -0.55f, -0.15f, 0.15f, 0.55f };
        pan = dronePan[droneString] * (0.3f + 0.7f * params.spread);
        usePan = true;
    }
    const auto s = makeStart(note, vel, detuneCents, pan, usePan);
    for (auto& v : voices)
        if (v.isActive() && !v.killing && !v.damped && v.note == note && v.droneString == droneString && v.model == params.model)
        {
            v.restrike(s);
            v.age = ++ageCounter;
            v.keyDown = droneString < 0;
            v.sustained = false;
            return;
        }
    Voice* v = allocVoice();
    v->start(s);
    v->droneString = droneString;
    v->age = ++ageCounter;
    v->keyDown = droneString < 0;
    v->sustained = false;
}

void StringsEngine::releaseVoice(Voice& v)
{
    if (!params.ring) v.damp(params.releaseSec);
}

void StringsEngine::noteOn(int note, float velocity)
{
    if (note < 0 || note > 127) return;
    if (velocity <= 0) { noteOff(note); return; }
    held[(size_t) note] = true;
    heldVel[(size_t) note] = velocity;
    if (params.drone) { updateDrone(); return; }
    playNote(note, velocity, -1);
}

void StringsEngine::noteOff(int note)
{
    if (note < 0 || note > 127) return;
    held[(size_t) note] = false;
    for (auto& v : voices)
        if (v.isActive() && v.note == note && v.droneString < 0 && v.keyDown)
        {
            v.keyDown = false;
            if (sustain) v.sustained = true;
            else releaseVoice(v);
        }
    if (params.drone || droneOn) updateDrone();
}

void StringsEngine::controller(int cc, int value)
{
    if (cc == 64)
    {
        const bool down = value >= 64;
        if (sustain && !down)
            for (auto& v : voices)
                if (v.isActive() && v.sustained && !v.keyDown) { v.sustained = false; releaseVoice(v); }
        sustain = down;
        updateDrone();
    }
    else if (cc == 120 || cc == 123) allNotesOff();
}

void StringsEngine::pitchBend(int value14)
{
    bend = (float) (std::max(0, std::min(16383, value14)) - 8192) / 8192.0f * 2.0f;
}

void StringsEngine::allNotesOff()
{
    for (auto& v : voices) if (v.isActive()) v.kill(0.02f);
    held.fill(false);
    droneOn = droneLatched = false; droneRootNote = -1;
}

void StringsEngine::updateDrone()
{
    int root = -1;
    for (int i = 0; i < 128; ++i) if (held[(size_t) i]) { root = i; break; }
    if (!params.drone)
    {
        if (droneOn) stopDrone();
        return;
    }
    if (root >= 0)
    {
        if (!droneOn)
        {
            droneOn = true; droneLatched = true;
            droneStep = 0; droneTimer = 0;
            droneVel = heldVel[(size_t) root];
        }
        droneRootNote = root;
    }
    else if (!(sustain && droneLatched) && droneOn) stopDrone();
}

void StringsEngine::stopDrone()
{
    droneOn = droneLatched = false;
    droneRootNote = -1;
    for (auto& v : voices)
        if (v.isActive() && v.droneString >= 0) releaseVoice(v);
}

void StringsEngine::droneTick()
{
    static const float frac[kNumDroneStrings + 1] = { 0.0f, 0.22f, 0.44f, 0.66f, 1.0f };
    const int k = droneStep;
    const int offsets[kNumDroneStrings] = { droneFirstString(params.droneTuning), 0, 0, -12 };
    const float detune[kNumDroneStrings] = { 0.0f, -1.5f, 1.5f, 0.0f };
    const int n = std::max(0, std::min(127, droneRootNote + offsets[k]));
    const float r01 = 0.5f + 0.5f * droneRnd.next();
    playNote(n, std::max(0.05f, std::min(1.0f, droneVel * (0.86f + 0.14f * r01))), k, detune[k]);
    const double gap = (frac[k + 1] - frac[k]) * params.droneCycleSec + 0.008 * droneRnd.next();
    droneTimer += std::max(0.05, gap) * sr;
    droneStep = (k + 1) % kNumDroneStrings;
}

float StringsEngine::pitchFactor()
{
    float cents = bend * 100.0f;
    if (params.drift > 0.0001f)
        cents += params.drift * 16.0f * (0.55f * (float) std::sin(kTwoPi * driftPhase) + 0.45f * driftValue);
    return std::pow(2.0f, cents / 1200.0f);
}

void StringsEngine::updateBus()
{
    if (params.model != busModel || std::abs(params.body - busBody) > 1e-4f)
    {
        busModel = params.model; busBody = params.body;
        const double b = params.body;
        double hp, f1, q1, g1, f2, q2, g2;
        switch (busModel)
        {
            case M_MusicBox: hp = 170; f1 = 420; q1 = 1.3; g1 = 7; f2 = 1700; q2 = 1.4; g2 = 4; break;
            case M_Kalimba:  hp = 70;  f1 = 230; q1 = 2.0; g1 = 9; f2 = 950;  q2 = 1.5; g2 = 3; break;
            case M_Harp:     hp = 38;  f1 = 210; q1 = 0.9; g1 = 5; f2 = 600;  q2 = 1.2; g2 = 3; break;
            case M_Marimba:  hp = 32;  f1 = 140; q1 = 1.0; g1 = 3; f2 = 2400; q2 = 1.0; g2 = -3; break;
            default:         hp = 40;  f1 = 190; q1 = 1.0; g1 = 5; f2 = 1150; q2 = 2.0; g2 = 5; break;
        }
        hp = 30.0 + (hp - 30.0) * b;
        hpL.highpass(hp, 0.7, sr); hpR.highpass(hp, 0.7, sr);
        pk1L.peak(f1, q1, g1 * b, sr); pk1R.peak(f1, q1, g1 * b, sr);
        pk2L.peak(f2, q2, g2 * b, sr); pk2R.peak(f2, q2, g2 * b, sr);
    }
    if (std::abs(params.tone - busTone) > 1e-4f)
    {
        busTone = params.tone;
        lowL.lowShelf(250, -busTone * 6.0, sr); lowR.lowShelf(250, -busTone * 6.0, sr);
        highL.highShelf(3500, busTone * 9.0, sr); highR.highShelf(3500, busTone * 9.0, sr);
    }
    if (std::abs(params.roomSize - busRoom) > 1e-4f) { busRoom = params.roomSize; room.setSize(busRoom); }
}

void StringsEngine::process(float* l, float* r, int n)
{
    std::fill(l, l + n, 0.0f);
    std::fill(r, r + n, 0.0f);
    if (n <= 0) return;
    updateBus();
    reverbMix.set(params.reverb, n);
    outGain.set(dbToGain(params.levelDb), n);
    widthAmt.set(params.width, n);

    int pos = 0;
    while (pos < n)
    {
        const int chunk = std::min(32, n - pos);
        if (droneOn && droneRootNote >= 0)
            while (droneTimer <= 0) droneTick();

        driftPhase += chunk * 0.7 / sr;
        if (driftPhase >= 1) driftPhase -= 1;
        driftCount += chunk;
        if (driftCount > (int) (0.6 * sr)) { driftCount = 0; driftTarget = driftRnd.next(); }
        driftValue += (driftTarget - driftValue) * std::min(1.0f, (float) chunk / (float) (0.5 * sr));
        const float pf = pitchFactor();

        for (auto& v : voices)
            if (v.isActive()) v.render(l + pos, r + pos, chunk, pf);
        if (droneOn) droneTimer -= chunk;
        pos += chunk;
    }

    for (int i = 0; i < n; ++i)
    {
        float xl = highL.process(lowL.process(pk2L.process(pk1L.process(hpL.process(l[i])))));
        float xr = highR.process(lowR.process(pk2R.process(pk1R.process(hpR.process(r[i])))));
        float wl, wr;
        room.process(xl, xr, wl, wr);
        const float mix = reverbMix.next();
        xl = xl * (1.0f - 0.35f * mix) + wl * mix * 0.9f;
        xr = xr * (1.0f - 0.35f * mix) + wr * mix * 0.9f;
        const float m = 0.5f * (xl + xr), s = 0.5f * (xl - xr) * widthAmt.next();
        const float g = outGain.next();
        l[i] = softLimit(dcL.process((m + s) * g));
        r[i] = softLimit(dcR.process((m - s) * g));
    }
}

int StringsEngine::activeVoices() const
{
    int c = 0;
    for (const auto& v : voices) if (v.isActive() && !v.killing) ++c;
    return c;
}

void StringsEngine::noteLevels(float* out) const
{
    std::fill(out, out + 128, 0.0f);
    for (const auto& v : voices)
        if (v.isActive() && v.note >= 0 && v.note < 128) out[v.note] = std::max(out[v.note], v.level());
}
} // namespace ps
