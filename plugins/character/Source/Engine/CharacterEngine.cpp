#include "CharacterEngine.h"
#include "analog/Fuzz.h"
#include "analog/Inflator.h"
#include "analog/Tube.h"

namespace ch
{
namespace
{
const StyleDef kStyles[kNumStyles] = {
    //  name           curve       bias   hfDb  hfHz   lfDb  lfHz  postLp  sag   drive makeup
    { "Tape",        C_Knee,     0.05f, 4.0f, 3000, 1.5f, 90,  16000, 0.00f, 1.0f, 0.0f },
    { "Hot Tape",    C_Knee,     0.12f, 7.0f, 2500, 3.0f, 90,  12000, 0.10f, 1.6f, 0.0f },
    { "Tube Clean",  C_BiasTanh, 0.15f, 0.0f, 0,    0.0f, 0,   0,     0.15f, 0.8f, 0.0f },
    { "Tube Warm",   C_BiasTanh, 0.30f, -2.0f, 4000, 1.0f, 200, 14000, 0.30f, 1.0f, 0.0f },
    { "Triode",      C_BiasTanh, 0.45f, 0.0f, 0,    2.0f, 150, 10000, 0.45f, 1.3f, 0.5f },
    { "Pentode",     C_Pentode,  0.25f, 3.0f, 1500, 0.0f, 0,   12000, 0.25f, 1.5f, 0.0f },
    { "Console N",   C_Tanh,     0.08f, 2.0f, 6000, 4.0f, 150, 18000, 0.05f, 1.1f, 0.0f },
    { "Console E",   C_Knee,     0.18f, 5.0f, 4000, 0.0f, 0,   0,     0.05f, 1.0f, 0.0f },
    { "Transformer", C_Tanh,     0.02f, 0.0f, 0,    9.0f, 120, 0,     0.00f, 0.9f, 0.0f },
    { "Diode",       C_Diode,    0.00f, 0.0f, 0,    0.0f, 0,   9000,  0.00f, 1.4f, 2.0f },
    { "Transistor",  C_Cubic,    0.10f, 2.0f, 2000, 0.0f, 0,   0,     0.00f, 2.0f, 0.0f },
    { "Fuzz",        C_Fuzz,     0.30f, 0.0f, 0,   -6.0f, 200, 6000,  0.20f, 4.0f, -2.0f },
    { "Rectify",     C_Rectify,  0.00f, 0.0f, 0,    0.0f, 0,   0,     0.00f, 1.2f, 0.0f },
    { "Foldback",    C_Fold,     0.00f, 0.0f, 0,    0.0f, 0,   0,     0.00f, 1.5f, 0.0f },
    { "Crush",       C_Crush,    0.00f, 0.0f, 0,    0.0f, 0,   0,     0.00f, 1.0f, 0.0f },
    { "Smooth",      C_Smooth,   0.00f, 0.0f, 0,    0.0f, 0,   0,     0.00f, 1.0f, 0.0f },
    // wave 2
    { "Tape Deck",   C_Hyst,     0.00f, 5.0f, 3000, 0.0f, 0,   15000, 0.00f, 1.0f, 0.0f },
    { "Preamp Tube", C_Triode,   0.00f, 0.0f, 0,    1.0f, 120, 16000, 0.35f, 1.0f, 0.0f },
    { "Inflate",     C_Inflate,  0.00f, 0.0f, 0,    0.0f, 0,   0,     0.00f, 0.5f, -3.0f },
    { "Germanium Fuzz", C_Germanium, 0.25f, 0.0f, 0, -4.0f, 200, 7000, 0.15f, 5.0f, 2.0f },
    { "Muff Fuzz",   C_Muff,     0.00f, -3.0f, 1200, 0.0f, 0,  5000,  0.00f, 4.0f, 3.0f },
    { "Octave Fuzz", C_Octave,   0.00f, 0.0f, 0,   -3.0f, 150, 8000,  0.00f, 2.5f, 1.0f },
    { "Destroy",     C_Destroy,  0.00f, 0.0f, 0,    0.0f, 0,   0,     0.00f, 1.5f, 0.0f },
};

struct StyleGains
{
    float hfPre[kNumStyles], hfPost[kNumStyles], lfPre[kNumStyles], lfPost[kNumStyles];
    StyleGains()
    {
        for (int s = 0; s < kNumStyles; ++s)
        {
            const float h = dbToGain(kStyles[s].hfEmphDb), l = dbToGain(kStyles[s].lfEmphDb);
            hfPre[s] = h - 1.0f; hfPost[s] = 1.0f / h - 1.0f; lfPre[s] = l - 1.0f; lfPost[s] = 1.0f / l - 1.0f;
        }
    }
};
const StyleGains kGains;

inline float hardKnee(float u, float p) // u / (1 + |u|^p)^(1/p)
{
    return u / std::pow(1.0f + std::pow(std::abs(u), p), 1.0f / p);
}
inline float hardKneeSlope(float u, float p) // derivative of hardKnee
{
    const float a = std::pow(std::abs(u), p);
    return std::pow(1.0f + a, -1.0f / p - 1.0f);
}
} // namespace

const StyleDef& styleDef(int style) { return kStyles[std::clamp(style, 0, kNumStyles - 1)]; }

const analog::HysteresisParams& CharacterEngine::tapeStyleHysteresis()
{
    static const analog::HysteresisParams p = [] { analog::HysteresisParams h; h.drive = 0.5; h.sat = 0.5; h.width = 0.45; return h; }();
    return p;
}
float CharacterEngine::tapeStyleInvGain()
{
    static const float g = (float) (1.0 / analog::Hysteresis::smallSignalGain(tapeStyleHysteresis()));
    return g;
}

static inline float destroyQuantise(float x, float amount)
{
    const float bits = 12.0f - 10.0f * clampf(amount, 0.0f, 1.0f);
    const float q = std::pow(2.0f, bits - 1.0f);
    return std::round(std::tanh(x) * q) / q;
}

float shapeCurve(int curve, float x, float b, float amount)
{
    switch (curve)
    {
        case C_Tanh: return std::tanh(x);
        case C_Knee: return hardKnee(x, 2.5f);
        case C_BiasTanh:
        {
            const float tb = std::tanh(b);
            return (std::tanh(x + b) - tb) / (1.0f - tb * tb);
        }
        case C_Pentode: return (hardKnee(x + b, 4.0f) - hardKnee(b, 4.0f)) / hardKneeSlope(b, 4.0f);
        case C_Cubic:
        {
            const float t = clampf(x * (2.0f / 3.0f), -1.0f, 1.0f);
            return 1.5f * (t - t * t * t / 3.0f);
        }
        case C_Diode: return x >= 0 ? 1.0f - std::exp(-x) : -(1.0f - std::exp(2.2f * x)) / 2.2f;
        case C_Fuzz: return (hardKnee(x + b, 8.0f) - hardKnee(b, 8.0f)) / hardKneeSlope(b, 8.0f) * 0.8f;
        case C_Rectify:
        {
            const float t = std::tanh(x);
            return 0.35f * t + 0.9f * std::abs(t);
        }
        case C_Fold: return std::sin(x);
        case C_Crush:
        {
            const float t = clampf(x, -1.0f, 1.0f);
            const float bits = 12.0f - 9.0f * clampf(amount, 0.0f, 1.0f);
            const float q = std::pow(2.0f, bits - 1.0f);
            return std::round(t * q) / q;
        }
        case C_Hyst: // static (loop-free) preview of the stateful tape style
            return analog::Hysteresis::anhysteretic(CharacterEngine::tapeStyleHysteresis(), x) * CharacterEngine::tapeStyleInvGain();
        case C_Triode:
        {
            static const auto& t = analog::TriodeTable::get(analog::TriodeType::T12AX7);
            return t.shape(x * 0.8f, -1.5f + 2.0f * b) / 0.8f;
        }
        case C_Inflate: return analog::inflate(x, 1.0f, 0.0f, true);
        case C_Germanium: return analog::germaniumFuzz(x, b, 0.5f);
        case C_Muff: return analog::muffFuzz(x);
        case C_Octave: return analog::octaveFuzz(x);
        case C_Destroy: return destroyQuantise(x, amount);
        case C_Smooth:
        default: return x / std::sqrt(1.0f + x * x);
    }
}

static inline float makeupFor(float gain, const StyleDef& sd)
{
    return dbToGain(sd.makeupDb) * (gain > 1.0f ? 1.0f / std::sqrt(gain) : 1.0f / std::max(gain, 1.0e-3f));
}

float transferPreview(int style, float driveDb, float x)
{
    const auto& sd = styleDef(style);
    const float g = dbToGain(driveDb) * sd.driveScale;
    return shapeCurve(sd.curve, x * g, sd.bias, driveDb / 36.0f) * makeupFor(g, sd);
}

EngineParams EngineParams::fromValues(const float* v)
{
    EngineParams p;
    p.numBands = std::clamp((int) std::lround(v[G_BANDS]) + 1, 1, kMaxBands);
    p.xover[0] = v[G_X1]; p.xover[1] = v[G_X2]; p.xover[2] = v[G_X3];
    p.inputDb = v[G_INPUT]; p.outputDb = v[G_OUTPUT]; p.mix = v[G_MIX] * 0.01f;
    p.punish = v[G_PUNISH] > 0.5f; p.autoGain = v[G_AUTOGAIN] > 0.5f;
    p.lowCutHz = v[G_LOWCUT]; p.thump = v[G_THUMP] * 0.01f; p.highCutHz = v[G_HIGHCUT];
    p.qualityLog2 = std::clamp((int) std::lround(v[G_QUALITY]), 0, 3);
    p.lfoRateHz = v[G_LFO_RATE]; p.lfoSync = (int) std::lround(v[G_LFO_SYNC]); p.lfoShape = (int) std::lround(v[G_LFO_SHAPE]);
    for (int b = 0; b < kMaxBands; ++b)
    {
        auto& d = p.band[b];
        const float* bv = v + bandParam(b, 0);
        d.style = std::clamp((int) std::lround(bv[B_STYLE]), 0, kNumStyles - 1);
        d.driveDb = bv[B_DRIVE]; d.tone = bv[B_TONE] * 0.01f; d.feedback = bv[B_FEEDBACK] * 0.01f;
        d.dynamics = bv[B_DYNAMICS] * 0.01f; d.lfo = bv[B_LFO] * 0.01f; d.mix = bv[B_MIX] * 0.01f;
        d.levelDb = bv[B_LEVEL]; d.stereo = std::clamp((int) std::lround(bv[B_STEREO]), 0, 2);
        d.mute = bv[B_MUTE] > 0.5f; d.solo = bv[B_SOLO] > 0.5f;
    }
    const float* cv = v + colourParam(0);
    auto choice = [](float x, int hi) { return std::clamp((int) std::lround(x), 0, hi); };
    auto& c = p.colour;
    c.type = choice(cv[M_TYPE], kNumColourTypes - 1);
    c.pre = choice(cv[M_POS], 1) == 0;
    c.driveDb = cv[M_DRIVE]; c.mix = cv[M_MIX] * 0.01f; c.trimDb = cv[M_TRIM];
    c.tape.machine = choice(cv[M_TAPE_MACHINE], 3); c.tape.speed = choice(cv[M_TAPE_SPEED], 3);
    c.tape.bias = cv[M_TAPE_BIAS] * 0.01f; c.tape.wow = cv[M_TAPE_WOW] * 0.01f;
    c.tape.flutter = cv[M_TAPE_FLUTTER] * 0.01f; c.tape.noise = cv[M_TAPE_NOISE] * 0.01f;
    c.tube.model = choice(cv[M_TUBE_MODEL], 3); c.tube.bias = cv[M_TUBE_BIAS] * 0.01f; c.tube.sag = cv[M_TUBE_SAG] * 0.01f;
    c.console.model = choice(cv[M_CON_MODEL], 3); c.console.crosstalk = cv[M_CON_CROSSTALK] * 0.01f;
    c.console.variance = cv[M_CON_VARIANCE] * 0.01f; c.console.noise = cv[M_CON_NOISE] * 0.01f;
    c.inflator.effect = cv[M_INF_EFFECT] * 0.01f; c.inflator.curve = cv[M_INF_CURVE] * 0.01f;
    c.inflator.clip = cv[M_INF_CLIP] > 0.5f; c.inflator.split = cv[M_INF_SPLIT] > 0.5f;
    c.destroy.crush = cv[M_DST_CRUSH] * 0.01f; c.destroy.bits = cv[M_DST_BITS]; c.destroy.rateHz = cv[M_DST_RATE];
    c.destroy.dark = cv[M_DST_DARK] * 0.01f; c.destroy.starve = cv[M_DST_STARVE] * 0.01f;
    return p;
}

CharacterEngine::CharacterEngine()
{
    for (auto& o : os) o.init();
    for (int b = 0; b < kMaxBands; ++b) { bandDriveDb[b] = 0; bandLevel[b] = 0; }
    (void) tapeStyleInvGain(); // calibrate the tape style off the audio thread
    for (auto& b : bands)
        for (auto& c : b.ch) c.hyst.setParams(tapeStyleHysteresis());
}

void CharacterEngine::prepare(double sampleRate, int block)
{
    fs = sampleRate > 0 ? sampleRate : 44100.0;
    maxBlock = std::max(1, block);
    cur = next;
    applyQuality(next.qualityLog2);
}

void CharacterEngine::applyQuality(int q)
{
    activeQuality = std::clamp(q, 0, 3);
    factor = 1 << activeQuality;
    osFs = fs * factor;
    const double ms = 0.001 * osFs;
    envAtt = std::exp(-1.0 / (3.0 * ms));
    envRel = std::exp(-1.0 / (80.0 * ms));
    sagAtt = std::exp(-1.0 / (2.0 * ms));
    sagRel = std::exp(-1.0 / (60.0 * ms));
    agCoef = std::exp(-1.0 / (400.0 * ms));
    agSmooth = std::exp(-1.0 / (150.0 * ms));
    smoothCoef = (float) std::exp(-1.0 / (0.015 * fs));
    for (auto& d : dcBlock) d.setCutoff(8.0, osFs);
    for (auto& b : bands)
        for (auto& c : b.ch) c.hyst.prepare(osFs);
    colour.setParams(next.colour);
    colour.prepare(fs, factor);
    for (auto& d : dryDelay) d.setMaxDelay((int) std::lround(analog::TapeMachine::kBaseDelaySec * fs + 2) * factor + 16);
    reset();
}

void CharacterEngine::reset()
{
    for (auto& o : os) o.reset();
    for (auto& x : xo) x.reset();
    for (int c = 0; c < 2; ++c) { lowCut[c].reset(); highCut[c].reset(); dcBlock[c].reset(); dryDelay[c].reset(); }
    colour.reset();
    cur = next;
    for (int i = 0; i < 3; ++i) sXover[i] = cur.xover[i];
    sIn = dbToGain(cur.inputDb); sOut = dbToGain(cur.outputDb); sMix = cur.mix;
    for (int b = 0; b < kMaxBands; ++b)
    {
        auto& bs = bands[b];
        bs.ch[0].reset(); bs.ch[1].reset();
        bs.env = 0;
        const auto& p = cur.band[b];
        bs.sDrive = p.driveDb; bs.sTone = p.tone; bs.sFb = p.feedback; bs.sMix = p.mix; bs.sLevel = dbToGain(p.levelDb);
        bs.levelAcc = 0;
    }
    agIn = agOut = 0; agGain = 1;
    lfoPhase = 0; lfoOut = 0; lfoRand = lfoRandTarget = 0;
    configuredBands = 0;
    configuredLow = configuredThump = configuredHigh = -1;
    for (auto& s : styleCache) s = -1;
    configureFilters();
}

void CharacterEngine::configureFilters()
{
    const int nb = cur.numBands;
    const float maxF = (float) std::min(18000.0, fs * 0.42);
    float f[3];
    f[0] = clampf(sXover[0], 40.0f, maxF);
    f[1] = std::max(sXover[1], f[0] * 1.25f);
    f[2] = std::max(sXover[2], f[1] * 1.25f);
    f[2] = std::min(f[2], maxF);
    f[1] = std::min(f[1], f[2] / 1.25f);
    f[0] = std::min(f[0], f[1] / 1.25f);
    // only the first nb-1 crossovers matter
    float used[3] = { f[0], f[1], f[2] };
    if (nb == 2) { used[0] = clampf(sXover[0], 40.0f, maxF); }
    if (nb == 3)
    {
        used[0] = clampf(sXover[0], 40.0f, maxF);
        used[1] = std::min(std::max(sXover[1], used[0] * 1.25f), maxF);
        used[0] = std::min(used[0], used[1] / 1.25f);
    }
    for (auto& x : xo) x.setup(nb, used, osFs);
    for (int i = 0; i < 3; ++i) configuredX[i] = sXover[i];
    configuredBands = nb;

    // feedback resonators sit at each band's centre
    float edges[kMaxBands + 1];
    edges[0] = 30.0f;
    for (int i = 1; i < nb; ++i) edges[i] = used[i - 1];
    edges[nb] = (float) std::min(16000.0, fs * 0.45);
    for (int b = 0; b < nb; ++b)
    {
        const double centre = nb == 1 ? 1000.0 : std::sqrt((double) edges[b] * edges[b + 1]);
        bandCentre[b] = (float) centre;
        for (auto& c : bands[b].ch) c.fbBp.bandpass(centre, 1.2, osFs);
    }

    if (configuredLow != cur.lowCutHz || configuredThump != cur.thump)
    {
        lowOn = cur.lowCutHz > 10.5f;
        for (auto& l : lowCut) l.highpass(cur.lowCutHz, 0.70710678 + cur.thump * 1.8, osFs);
        configuredLow = cur.lowCutHz; configuredThump = cur.thump;
    }
    if (configuredHigh != cur.highCutHz)
    {
        highOn = cur.highCutHz < 21500.0f && cur.highCutHz < fs * 0.45;
        for (auto& h : highCut) h.lowpass(cur.highCutHz, 0.70710678, osFs);
        configuredHigh = cur.highCutHz;
    }
}

void CharacterEngine::configureStyles()
{
    for (int b = 0; b < kMaxBands; ++b)
    {
        const int s = cur.band[b].style;
        if (styleCache[b] == s) continue;
        styleCache[b] = s;
        const auto& sd = styleDef(s);
        for (auto& c : bands[b].ch)
        {
            if (sd.hfEmphHz > 0) { c.hfPre.setCutoff(sd.hfEmphHz, osFs); c.hfPost.setCutoff(sd.hfEmphHz, osFs); }
            if (sd.lfEmphHz > 0) { c.lfPre.setCutoff(sd.lfEmphHz, osFs); c.lfPost.setCutoff(sd.lfEmphHz, osFs); }
            c.postLp.setCutoff(sd.postLpHz > 0 ? sd.postLpHz : 20000.0, osFs);
            c.toneLp.setCutoff(1000.0, osFs);
        }
    }
}

float CharacterEngine::lfoTick()
{
    double hz = cur.lfoRateHz;
    const double beats = syncBeats(cur.lfoSync);
    if (beats > 0) hz = (transport.bpm > 0 ? transport.bpm : 120.0) / 60.0 / beats;
    const double prev = lfoPhase;
    lfoPhase += hz / fs;
    if (lfoPhase >= 1.0) lfoPhase -= std::floor(lfoPhase);
    const bool wrapped = lfoPhase < prev;
    const float p = (float) lfoPhase;
    float v = 0;
    switch (cur.lfoShape)
    {
        case 0: v = std::sin(2.0f * (float) kPi * p); break;
        case 1: v = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;
        case 2: v = 2.0f * p - 1.0f; break;
        case 3: v = p < 0.5f ? 1.0f : -1.0f; break;
        default:
            if (wrapped) lfoRandTarget = rng.next();
            lfoRand += (lfoRandTarget - lfoRand) * 0.01f;
            v = lfoRand;
            break;
    }
    lfoOut += (v - lfoOut) * 0.08f; // softens square and saw edges
    return lfoOut;
}

inline float CharacterEngine::processBandSample(int b, ChanState& st, float x, float gain, float fb,
                                                float tiltLo, float tiltHi, float mix, float amount)
{
    const int style = cur.band[b].style;
    const auto& sd = styleDef(style);
    float u = x;
    if (sd.hfEmphHz > 0) u += kGains.hfPre[style] * (u - st.hfPre.lp(u));
    if (sd.lfEmphHz > 0) u += kGains.lfPre[style] * st.lfPre.lp(u);
    u *= gain;
    float bias = sd.bias;
    if (sd.sag > 0)
    {
        const float a = std::abs(u);
        st.sagEnv = (float) (a > st.sagEnv ? a + sagAtt * (st.sagEnv - a) : a + sagRel * (st.sagEnv - a));
        const float s = sd.sag * std::min(st.sagEnv, 4.0f);
        bias += 0.12f * s;
        u *= 1.0f / (1.0f + 0.25f * s);
    }
    if (fb > 0) u += fb * st.fbBp.process(st.fbY);
    float y;
    if (sd.curve == C_Hyst) y = st.hyst.process(u) * tapeStyleInvGain();
    else if (sd.curve == C_Destroy)
    {
        // bit reduction plus sample-and-hold that drops from 48 kHz to about 1.2 kHz as the drive goes up
        y = destroyQuantise(u, amount);
        st.holdPhase += (float) (48000.0 * std::pow(1.0 / 40.0, (double) clampf(amount, 0.0f, 1.0f)) / osFs);
        if (st.holdPhase >= 1.0f) { st.holdPhase -= std::floor(st.holdPhase); st.holdVal = y; }
        y = st.holdVal;
    }
    else y = shapeCurve(sd.curve, u, bias, amount);
    st.fbY = y;
    if (sd.hfEmphHz > 0) y += kGains.hfPost[style] * (y - st.hfPost.lp(y));
    if (sd.lfEmphHz > 0) y += kGains.lfPost[style] * st.lfPost.lp(y);
    if (sd.postLpHz > 0) y = st.postLp.lp(y);
    y *= makeupFor(gain, sd);
    const float lo = st.toneLp.lp(y);
    y = lo * tiltLo + (y - lo) * tiltHi;
    return x + (y - x) * mix;
}

void CharacterEngine::process(float* left, float* right, int numSamples)
{
    const bool mono = left == right;
    if (next.qualityLog2 != activeQuality) { cur = next; applyQuality(next.qualityLog2); }
    const bool bandsChanged = next.numBands != cur.numBands;
    cur = next;
    colour.setParams(cur.colour);
    configureStyles();
    if (bandsChanged || configuredLow != cur.lowCutHz || configuredThump != cur.thump || configuredHigh != cur.highCutHz)
        configureFilters();

    // lock synced LFO to the host's beat position
    const double beats = syncBeats(cur.lfoSync);
    if (beats > 0 && transport.valid && transport.playing)
    {
        lfoPhase = std::fmod(transport.ppq / beats, 1.0);
        if (lfoPhase < 0) lfoPhase += 1.0;
    }

    bool anySolo = false;
    for (int b = 0; b < cur.numBands; ++b) anySolo |= cur.band[b].solo;

    const float tIn = dbToGain(cur.inputDb), tOut = dbToGain(cur.outputDb), tMix = cur.mix;
    const float k = smoothCoef;
    const int f = activeQuality, nOs = factor;
    float upL[8], upR[8], outL[8], outR[8];
    float bl[kMaxBands], br[kMaxBands];
    float blockInPeak = 0, blockOutPeak = 0;
    float levelAcc[kMaxBands] = { 0, 0, 0, 0 };
    float driveShown[kMaxBands] = { 0, 0, 0, 0 };

    for (int i = 0; i < numSamples; ++i)
    {
        // parameter smoothing at the base rate
        sIn = tIn + k * (sIn - tIn);
        sOut = tOut + k * (sOut - tOut);
        sMix = tMix + k * (sMix - tMix);
        colour.tick();
        for (int b = 0; b < cur.numBands; ++b)
        {
            auto& bs = bands[b]; const auto& p = cur.band[b];
            bs.sDrive = p.driveDb + k * (bs.sDrive - p.driveDb);
            bs.sTone = p.tone + k * (bs.sTone - p.tone);
            bs.sFb = p.feedback + k * (bs.sFb - p.feedback);
            bs.sMix = p.mix + k * (bs.sMix - p.mix);
            const float lv = (p.mute || (anySolo && !p.solo)) ? 0.0f : dbToGain(p.levelDb);
            bs.sLevel = lv + k * (bs.sLevel - lv);
        }
        bool xMoving = false;
        for (int x = 0; x < 3; ++x)
        {
            const float t = cur.xover[x];
            sXover[x] = t + 0.995f * (sXover[x] - t);
            if (std::abs(sXover[x] - configuredX[x]) > configuredX[x] * 0.002f) xMoving = true;
        }
        if (xMoving && (++xoverCounter & 15) == 0) configureFilters();

        const float lfo = lfoTick();
        float tiltLoB[kMaxBands], tiltHiB[kMaxBands], baseDriveB[kMaxBands];
        for (int b = 0; b < cur.numBands; ++b)
        {
            tiltLoB[b] = dbToGain(-6.0f * bands[b].sTone);
            tiltHiB[b] = 1.0f / tiltLoB[b];
            baseDriveB[b] = bands[b].sDrive + (cur.punish ? 20.0f : 0.0f) + lfo * cur.band[b].lfo * 18.0f;
        }
        const float xl = left[i], xr = mono ? xl : right[i];
        blockInPeak = std::max(blockInPeak, std::max(std::abs(xl), std::abs(xr)));
        os[0].up(f, xl, upL);
        if (!mono) os[1].up(f, xr, upR);

        for (int s = 0; s < nOs; ++s)
        {
            const float rawL = upL[s], rawR = mono ? rawL : upR[s];
            float dryL = xo[0].dryChain(rawL), dryR = mono ? dryL : xo[1].dryChain(rawR);
            // the tape unit delays the wet path for wow and flutter: delay the dry path to match
            const int colLat = colour.latency() * nOs;
            dryDelay[0].push(dryL);
            if (!mono) dryDelay[1].push(dryR);
            if (colLat > 0) { dryL = dryDelay[0].readInt((size_t) colLat); dryR = mono ? dryL : dryDelay[1].readInt((size_t) colLat); }
            float wl = rawL * sIn, wr = rawR * sIn;
            if (lowOn) { wl = lowCut[0].process(wl); wr = mono ? wl : lowCut[1].process(wr); }
            const float inL = wl, inR = wr;
            const bool colourOn = !colour.idle();
            const bool colourPre = colour.runsPre(); // decided once: a switch inside process() must not run the unit twice
            if (colourOn && colourPre) colour.process(wl, wr, mono);
            xo[0].split(wl, bl);
            if (mono) for (int b = 0; b < cur.numBands; ++b) br[b] = bl[b];
            else xo[1].split(wr, br);

            float sumL = 0, sumR = 0;
            for (int b = 0; b < cur.numBands; ++b)
            {
                auto& bs = bands[b]; const auto& p = cur.band[b];
                if (bs.sLevel < 1.0e-5f && (p.mute || (anySolo && !p.solo))) continue;
                float a = bl[b], c = br[b];
                float m = 0, sd = 0;
                if (p.stereo == 1) { m = 0.5f * (a + c); sd = 0.5f * (a - c); a = m; }
                else if (p.stereo == 2) { m = 0.5f * (a + c); sd = 0.5f * (a - c); c = sd; }

                float driveDb = baseDriveB[b];
                if (p.dynamics != 0.0f)
                {
                    const float lvl = p.stereo == 1 ? std::abs(a) : p.stereo == 2 ? std::abs(c) : std::max(std::abs(a), std::abs(c));
                    bs.env = (float) (lvl > bs.env ? lvl + envAtt * (bs.env - lvl) : lvl + envRel * (bs.env - lvl));
                    const float n = clampf((gainToDb(bs.env) + 42.0f) / 42.0f, 0.0f, 1.0f);
                    driveDb += p.dynamics * 24.0f * (n - 0.5f);
                }
                driveDb = clampf(driveDb, -24.0f, 60.0f);
                driveShown[b] = driveDb;
                const auto& sdf = styleDef(p.style);
                const float gain = dbToGain(driveDb) * sdf.driveScale;
                const float amount = clampf(driveDb / 36.0f, 0.0f, 1.0f);
                const float fb = bs.sFb * 0.85f;
                const float tiltLo = tiltLoB[b], tiltHi = tiltHiB[b];

                float yl, yr;
                if (p.stereo == 1)
                {
                    const float mm = processBandSample(b, bs.ch[0], a, gain, fb, tiltLo, tiltHi, bs.sMix, amount);
                    yl = mm + sd; yr = mm - sd;
                }
                else if (p.stereo == 2)
                {
                    const float ss = processBandSample(b, bs.ch[1], c, gain, fb, tiltLo, tiltHi, bs.sMix, amount);
                    yl = m + ss; yr = m - ss;
                }
                else
                {
                    yl = processBandSample(b, bs.ch[0], a, gain, fb, tiltLo, tiltHi, bs.sMix, amount);
                    yr = mono ? yl : processBandSample(b, bs.ch[1], c, gain, fb, tiltLo, tiltHi, bs.sMix, amount);
                }
                yl *= bs.sLevel; yr *= bs.sLevel;
                levelAcc[b] = std::max(levelAcc[b], std::max(std::abs(yl), std::abs(yr)));
                sumL += yl; sumR += yr;
            }

            if (colourOn && !colourPre) colour.process(sumL, sumR, mono);
            if (highOn) { sumL = highCut[0].process(sumL); sumR = mono ? sumL : highCut[1].process(sumR); }
            // DC blocker (asymmetric curves add offset)
            sumL -= dcBlock[0].lp(sumL);
            sumR = mono ? sumL : sumR - dcBlock[1].lp(sumR);

            if (cur.autoGain)
            {
                const double ein = 0.5 * ((double) inL * inL + (double) inR * inR);
                const double eout = 0.5 * ((double) sumL * sumL + (double) sumR * sumR);
                agIn = ein + agCoef * (agIn - ein);
                agOut = eout + agCoef * (agOut - eout);
                float target = agGain;
                if (agIn > 1.0e-9 && agOut > 1.0e-12)
                    target = clampf((float) std::sqrt(agIn / agOut), 0.0631f, 3.98f); // -24 .. +12 dB
                agGain = (float) (target + agSmooth * (agGain - target));
            }
            else
                agGain = (float) (1.0 + agSmooth * (agGain - 1.0));
            sumL *= agGain; sumR *= agGain;

            outL[s] = (dryL + (sumL - dryL) * sMix) * sOut;
            outR[s] = (dryR + (sumR - dryR) * sMix) * sOut;
        }

        float yl = os[0].down(f, outL);
        float yr = mono ? yl : os[1].down(f, outR);
        if (!isFiniteBits(yl) || !isFiniteBits(yr) || std::abs(yl) > 1.0e4f || std::abs(yr) > 1.0e4f)
        {
            reset();
            yl = yr = 0;
        }
        blockOutPeak = std::max(blockOutPeak, std::max(std::abs(yl), std::abs(yr)));
        left[i] = yl;
        if (!mono) right[i] = yr;
    }

    inPeak = std::max(inPeak.load(), blockInPeak);
    outPeak = std::max(outPeak.load(), blockOutPeak);
    autoGainDb = gainToDb(agGain);
    lfoValue = lfoOut;
    colourLevel = std::max(colourLevel.load(), colour.takeLevel());
    for (int b = 0; b < kMaxBands; ++b)
    {
        bandDriveDb[b] = b < cur.numBands ? driveShown[b] : 0.0f;
        bandLevel[b] = std::max(bandLevel[b].load(), levelAcc[b]);
    }
}
} // namespace ch
