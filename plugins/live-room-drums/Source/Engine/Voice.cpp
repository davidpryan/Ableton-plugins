#include "Voice.h"

namespace lrd
{
namespace
{
// Circular membrane mode ratios (Bessel zeros relative to the (0,1) mode) and whether
// each mode is axisymmetric (strongest at the centre) or not (strongest off-centre).
const float kMembrane[10] = { 1.00f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f, 3.16f, 3.50f, 3.60f, 4.06f };
const bool kAxisym[10] = { true, false, false, true, false, false, false, false, true, false };

// Fixed "casting" of the metal: the same jitter every run so a kit sounds like one kit.
float castJitter(int i, float salt) { return std::sin((float) i * 12.9898f + salt) * 43758.5453f - std::floor(std::sin((float) i * 12.9898f + salt) * 43758.5453f); }
} // namespace

void DrumVoice::addMode(float freq, float t60, float a)
{
    if (numModes >= kMaxModes || freq >= sr * 0.45f || a <= 0.0f) return;
    auto& m = modes[numModes];
    m.reset();
    m.set(freq, t60, sr);
    modeFreq[numModes] = freq;
    modeGain[numModes] = a;
    ++numModes;
}

void DrumVoice::start(int articulation, float velocity, const DrumShape& sh, uint32_t seed, const SampleData* smp)
{
    art = articulation;
    vel = clampf(velocity, 0.0f, 1.0f);
    rng.seed(seed);
    age = 0;
    active = true;
    numModes = 0;
    glide = 0; glideEnv = 0; glideCounter = 0;
    hasBody = false;
    noiseAmp = 0; noiseEnv = 0; noiseAttack = 1; noiseAttackInc = 1; noiseFollowsHead = false; headFollow = 0;
    noiseBp = 1; noiseHp = 0; noiseLp = 0;
    clickAmp = 0; clickEnv = 0;
    burstAmp = 0; burstEnv = 0;
    malletAmp = 0; malletPos = 0; malletLen = 1;
    choking = false; chokeGain = 1; chokeCoef = 1;
    lastPeak = 1; quietBlocks = 0;
    saturate = false;
    outGain = 1;
    noiseFilt.reset(); clickFilt.reset(); burstLP.reset();

    // round-robin: every hit is a little different in level, as a real drummer's would be
    amp = std::pow(vel, 1.6f) * dbToGain(rng.bi() * 0.8f);

    sample = smp;
    if (sample != nullptr && !sample->data.empty())
    {
        samplePos = 0;
        const double cents = (double) rng.bi() * 8.0;
        sampleInc = sample->sampleRate / (double) sr * (double) sh.tuneRatio * std::pow(2.0, cents / 1200.0);
        sampleLP.reset();
        sampleLP.set(2500.0f + 17500.0f * std::pow(vel, 0.8f) * (0.6f + 0.4f * (sh.tone * 0.5f + 0.5f)), sr);
        // decay below 100% fades the sample out; closed/pedal hats get a short decay too
        float t60 = 0.0f;
        if (sh.decay < 0.999f) t60 = 2.0f * sh.decay;
        if (art == A_HAT_CLOSED) t60 = t60 > 0 ? std::min(t60, 0.12f) : 0.12f;
        if (art == A_HAT_PEDAL) t60 = 0.08f;
        if (art == A_HAT_HALF) t60 = 0.5f;
        sampleHold = (int) (0.004f * sr);
        sampleEnv = 1;
        sampleEnvCoef = t60 > 0 ? t60ToCoef(t60, sr) : 1.0f;
        return;
    }
    sample = nullptr;

    switch ((int) drumOf(art))
    {
        case D_KICK: setupKick(sh); break;
        case D_SNARE: setupSnare(sh); break;
        case D_TOM1: setupTom(sh, 148.0f, 0.55f); break;
        case D_TOM2: setupTom(sh, 112.0f, 0.65f); break;
        case D_TOM3: setupTom(sh, 80.0f, 0.85f); break;
        case D_HAT: setupHat(sh); break;
        default: setupCymbal(sh); break;
    }
}

float DrumVoice::exciterSample()
{
    float x = 0;
    if (malletPos < malletLen)
    {
        x += malletAmp * std::sin(kPiF * ((float) malletPos + 0.5f) / (float) malletLen);
        ++malletPos;
    }
    if (burstEnv > 1.0e-4f)
    {
        x += burstLP.tick(rng.bi()) * burstEnv * burstAmp;
        burstEnv *= burstCoef;
    }
    return x;
}

void DrumVoice::updateGlide()
{
    // membrane tension modulation: hard hits start sharp and settle
    const float k = 1.0f + glide * glideEnv;
    for (int i = 0; i < numModes; ++i) modes[i].setFreqKeepDecay(modeFreq[i] * k, sr);
}

void DrumVoice::setupKick(const DrumShape& sh)
{
    const float toneN = sh.tone * 0.5f + 0.5f;
    const float f0 = 50.0f * sh.tuneRatio * (1.0f + rng.bi() * 0.004f);
    hasBody = true;
    bodyPhase = 0;
    bodyFreq = f0;
    bodyBend = (0.7f + 1.7f * vel) * (0.6f + 0.8f * toneN);
    bodyBendEnv = 1;
    bodyBendCoef = std::exp(-1.0f / (0.016f * sr));
    bodyEnv = 1;
    bodyCoef = t60ToCoef(0.42f * sh.decay * (1.0f + rng.bi() * 0.05f), sr);
    bodyAmp = 0.9f;
    bodyAttack = 0;
    bodyAttackInc = 1.0f / std::max(1.0f, 0.0012f * sr);

    // shell and head overtones, excited by the beater
    const float hard = clampf(0.35f * vel + 0.65f * toneN, 0.0f, 1.0f);
    malletLen = std::max(2, (int) ((2.6f - 2.0f * hard) * 0.001f * sr));
    malletAmp = 1.0f / (0.64f * (float) malletLen);
    const float r[4] = { 1.59f, 2.14f, 2.65f, 3.16f };
    const float a[4] = { 0.28f, 0.16f, 0.09f, 0.05f };
    for (int i = 0; i < 4; ++i)
        addMode(f0 * r[i] * (1.0f + rng.bi() * 0.004f), 0.13f * sh.decay, a[i] * (float) malletLen * 0.64f * malletAmp);
    // beater knock
    addMode((900.0f + 500.0f * toneN) * sh.tuneRatio, 0.018f, 0.25f * sh.chr);

    // click: band-passed noise from the beater hitting the head
    clickFilt.set(2500.0f + 4000.0f * toneN, 0.9f, sr);
    clickEnv = 1;
    clickCoef = t60ToCoef(0.012f, sr);
    clickAmp = 1.1f * sh.chr * (0.3f + 0.7f * vel);

    saturate = true;
    outGain = 1.15f;
}

void DrumVoice::setupSnare(const DrumShape& sh)
{
    const float toneN = sh.tone * 0.5f + 0.5f;
    const float f0 = 188.0f * sh.tuneRatio;
    const bool rim = art == A_RIMSHOT, side = art == A_SIDESTICK;
    const float pos = rim ? 0.55f + 0.3f * rng.uni() : 0.12f + 0.35f * rng.uni(); // 0 centre, 1 edge
    const float hard = rim ? 1.0f : clampf(0.5f * vel + 0.5f * toneN, 0.0f, 1.0f);
    malletLen = std::max(2, (int) ((1.5f - 1.15f * hard) * 0.001f * sr));
    malletAmp = 1.0f / (0.64f * (float) malletLen);

    const float headScale = side ? 0.12f : 1.0f;
    static const float a[10] = { 1.0f, 0.6f, 0.5f, 0.42f, 0.36f, 0.3f, 0.25f, 0.2f, 0.18f, 0.14f };
    for (int i = 0; i < 10; ++i)
    {
        const float posGain = kAxisym[i] ? (1.1f - 0.5f * pos) : (0.25f + 1.3f * pos);
        const float t60 = 0.24f * sh.decay * std::pow(1.0f / kMembrane[i], 0.75f) * (1.0f + rng.bi() * 0.06f);
        addMode(f0 * kMembrane[i] * (1.0f + rng.bi() * 0.004f), t60, a[i] * posGain * headScale);
    }
    glide = 0.07f * vel;
    glideEnv = 1;
    glideCoef = std::exp(-32.0f / (0.025f * sr)); // updated every 32 samples

    // stick noise
    burstLP.set(3000.0f + 6000.0f * hard, sr);
    burstEnv = 1;
    burstCoef = t60ToCoef(0.004f, sr);
    burstAmp = 0.2f;

    // snare wires: band-passed noise that rattles as long as the head moves
    noiseFilt.set(3800.0f + 3500.0f * toneN, 0.55f, sr);
    noiseBp = 1.0f; noiseHp = 0.35f;
    noiseEnv = 1;
    noiseCoef = t60ToCoef(0.3f * sh.decay, sr);
    noiseAttack = 0; noiseAttackInc = 1.0f / std::max(1.0f, 0.002f * sr);
    noiseFollowsHead = true;
    // soft notes are mostly wires (ghost notes), hard notes are mostly head
    noiseAmp = 1.15f * sh.chr * (side ? 0.12f : 1.0f) * (1.2f - 0.4f * vel);

    if (rim)
    {
        // rim crack
        addMode(830.0f * sh.tuneRatio, 0.08f, 0.45f);
        addMode(1680.0f * sh.tuneRatio, 0.055f, 0.32f);
        addMode(3350.0f * sh.tuneRatio, 0.04f, 0.22f);
        clickFilt.set(4200.0f, 0.7f, sr);
        clickEnv = 1;
        clickCoef = t60ToCoef(0.008f, sr);
        clickAmp = 0.6f;
        amp *= 1.05f;
    }
    if (side)
    {
        // stick laid across the rim: woody, no wires
        const float w[4] = { 380.0f, 820.0f, 1500.0f, 2700.0f };
        const float wa[4] = { 0.5f, 0.65f, 0.5f, 0.35f };
        const float wt[4] = { 0.07f, 0.055f, 0.04f, 0.03f };
        for (int i = 0; i < 4; ++i) addMode(w[i] * sh.tuneRatio * (1.0f + rng.bi() * 0.01f), wt[i] * std::sqrt(sh.decay), wa[i]);
        clickFilt.set(3000.0f, 0.8f, sr);
        clickEnv = 1;
        clickCoef = t60ToCoef(0.006f, sr);
        clickAmp = 0.6f;
        malletLen = std::max(2, (int) (0.25f * 0.001f * sr));
        malletAmp = 1.0f / (0.64f * (float) malletLen);
    }
    outGain = 0.9f;
    saturate = true;
}

void DrumVoice::setupTom(const DrumShape& sh, float baseHz, float baseT60)
{
    const float toneN = sh.tone * 0.5f + 0.5f;
    const float f0 = baseHz * sh.tuneRatio;
    const float pos = 0.15f + 0.3f * rng.uni();
    const float hard = clampf(0.45f * vel + 0.55f * toneN, 0.0f, 1.0f);
    malletLen = std::max(2, (int) ((2.0f - 1.5f * hard) * 0.001f * sr));
    malletAmp = 1.0f / (0.64f * (float) malletLen);
    static const float a[7] = { 1.0f, 0.55f, 0.38f, 0.32f, 0.22f, 0.16f, 0.12f };
    for (int i = 0; i < 7; ++i)
    {
        const float posGain = kAxisym[i] ? (1.1f - 0.5f * pos) : (0.25f + 1.3f * pos);
        const float t60 = baseT60 * sh.decay * std::pow(1.0f / kMembrane[i], 0.85f) * (1.0f + rng.bi() * 0.06f);
        addMode(f0 * kMembrane[i] * (1.0f + rng.bi() * 0.003f), t60, a[i] * posGain);
    }
    glide = 0.11f * vel;
    glideEnv = 1;
    glideCoef = std::exp(-32.0f / (0.06f * sr));

    burstLP.set(2500.0f + 6000.0f * hard, sr);
    burstEnv = 1;
    burstCoef = t60ToCoef(0.006f, sr);
    burstAmp = 0.15f;

    clickFilt.set(2200.0f + 2500.0f * toneN, 0.8f, sr);
    clickEnv = 1;
    clickCoef = t60ToCoef(0.012f, sr);
    clickAmp = 0.7f * sh.chr * vel;
    outGain = 0.95f;
    saturate = true;
}

void DrumVoice::setupHat(const DrumShape& sh)
{
    const float toneN = sh.tone * 0.5f + 0.5f;
    float openness = 0.0f, scale = 1.0f;
    switch (art)
    {
        case A_HAT_PEDAL: openness = -0.3f; scale = 0.9f; break;
        case A_HAT_OPEN: openness = 1.0f; break;
        case A_HAT_HALF: openness = 0.45f; break;
        default: openness = sh.hatOpen >= 0.0f ? sh.hatOpen : 0.0f; break;
    }
    const float o = std::max(0.0f, openness);
    const float baseT60 = (art == A_HAT_PEDAL ? 0.035f : 0.045f + 1.05f * o * o) * sh.decay;

    const int n = 26;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const float f = 1350.0f * std::pow(11.5f, t) * (1.0f + 0.06f * (castJitter(i, 1.3f) - 0.5f)) * sh.tuneRatio * (1.0f + rng.bi() * 0.003f);
        const float a = (0.45f + 0.55f * castJitter(i, 7.1f)) * (0.55f + 0.9f * toneN * t + (1.0f - toneN) * (1.0f - t) * 0.4f);
        const float t60 = clampf(baseT60 * std::pow(f / 4000.0f, -0.45f) * (1.0f + rng.bi() * 0.08f), 0.01f, 8.0f);
        addMode(f, t60, a * scale * 0.42f);
    }
    // the stick excites the plates with a short noise burst
    burstLP.set(6000.0f + 10000.0f * toneN * vel, sr);
    burstEnv = 1;
    burstCoef = t60ToCoef(0.0025f, sr);
    burstAmp = art == A_HAT_PEDAL ? 0.5f : 1.0f;

    // sizzle: high-passed noise riding on the same decay
    noiseFilt.set(7000.0f + 2500.0f * toneN, 0.7f, sr);
    noiseBp = 0.4f; noiseHp = 1.0f;
    noiseEnv = 1;
    noiseCoef = t60ToCoef(baseT60 * 0.8f, sr);
    noiseAmp = 0.42f * sh.chr * scale;

    if (art == A_HAT_PEDAL || (art == A_HAT_CLOSED && o < 0.1f))
    {
        // the "chick" of the plates closing
        clickFilt.set(art == A_HAT_PEDAL ? 900.0f : 2600.0f, 1.2f, sr);
        clickEnv = 1;
        clickCoef = t60ToCoef(art == A_HAT_PEDAL ? 0.03f : 0.012f, sr);
        clickAmp = art == A_HAT_PEDAL ? 1.6f : 0.35f;
    }
    outGain = 0.25f;
}

void DrumVoice::setupCymbal(const DrumShape& sh)
{
    const float toneN = sh.tone * 0.5f + 0.5f;
    const bool crash = art == A_CRASH, bell = art == A_RIDE_BELL;
    const float salt = crash ? 3.7f : 5.9f;
    const int n = crash ? 40 : 34;
    const float fLo = crash ? 290.0f : 360.0f, span = crash ? 48.0f : 34.0f;
    const float baseT60 = (crash ? 2.4f : 3.6f) * sh.decay;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const float f = fLo * std::pow(span, t) * (1.0f + 0.05f * (castJitter(i, salt) - 0.5f)) * sh.tuneRatio * (1.0f + rng.bi() * 0.003f);
        float a = (0.4f + 0.6f * castJitter(i, salt + 2.0f)) * (0.5f + toneN * t * 0.9f + (1.0f - toneN) * (1.0f - t) * 0.5f);
        a *= 0.2f + 0.8f * std::pow(t, 0.7f); // low partials are weak on a real cymbal
        if (!crash) a *= bell ? 0.3f : 0.55f;
        const float t60 = clampf(baseT60 * std::pow(f / 800.0f, -0.45f) * (1.0f + rng.bi() * 0.08f), 0.15f, 9.0f);
        addMode(f, t60, a * 0.34f);
    }
    if (!crash)
    {
        if (bell)
        {
            const float b[4] = { 880.0f, 2110.0f, 2960.0f, 4120.0f };
            const float ba[4] = { 1.0f, 0.75f, 0.6f, 0.4f };
            for (int i = 0; i < 4; ++i) addMode(b[i] * sh.tuneRatio, 3.2f * sh.decay, ba[i] * 0.55f);
        }
        else
        {
            // ping: the stick's defined tone on the bow
            const float p[3] = { 2750.0f, 3900.0f, 5300.0f };
            for (int i = 0; i < 3; ++i) addMode(p[i] * sh.tuneRatio * (1.0f + rng.bi() * 0.004f), 0.7f * sh.decay, 0.3f);
        }
        clickFilt.set(5000.0f, 0.8f, sr);
        clickEnv = 1;
        clickCoef = t60ToCoef(0.006f, sr);
        clickAmp = bell ? 0.25f : 0.4f;
    }

    burstLP.set(3000.0f + 12000.0f * toneN * (0.4f + 0.6f * vel), sr);
    burstEnv = 1;
    burstCoef = t60ToCoef(crash ? 0.004f : 0.002f, sr);
    burstAmp = 1.0f;

    // wash: noise with a short bloom, then a long decay
    noiseFilt.set(crash ? 5200.0f + 2500.0f * toneN : 6500.0f + 2000.0f * toneN, 0.5f, sr);
    noiseBp = 1.0f; noiseHp = 0.5f;
    noiseEnv = 1;
    noiseCoef = t60ToCoef((crash ? 1.5f : 1.6f) * sh.decay, sr);
    noiseAttack = 0; noiseAttackInc = 1.0f / std::max(1.0f, (crash ? 0.006f : 0.002f) * sr);
    noiseAmp = (crash ? 0.32f : 0.16f) * sh.chr * (0.5f + 0.5f * vel);
    outGain = crash ? 0.3f : (bell ? 0.5f : 0.28f);
}

void DrumVoice::choke(float seconds)
{
    if (!active) return;
    choking = true;
    chokeCoef = std::min(chokeCoef, t60ToCoef(std::max(0.005f, seconds), sr));
}

void DrumVoice::render(float* out, int n)
{
    if (!active) return;
    float peak = 0;

    if (sample != nullptr)
    {
        const auto& d = sample->data;
        const double len = (double) d.size();
        for (int i = 0; i < n; ++i)
        {
            if (samplePos >= len - 1) { active = false; break; }
            const int i0 = (int) samplePos;
            const float f = (float) (samplePos - (double) i0);
            float x = d[(size_t) i0] + (d[(size_t) i0 + 1] - d[(size_t) i0]) * f;
            samplePos += sampleInc;
            x = sampleLP.tick(x) * amp * sampleEnv * chokeGain;
            if (sampleHold > 0) --sampleHold; else sampleEnv *= sampleEnvCoef;
            if (choking) chokeGain *= chokeCoef;
            out[i] += x;
            peak = std::max(peak, std::abs(x));
        }
        age += n;
    }
    else
    {
        for (int i = 0; i < n; ++i)
        {
            if (glide > 0.0f && --glideCounter <= 0)
            {
                glideCounter = 32;
                glideEnv *= glideCoef;
                updateGlide();
                if (glideEnv < 0.002f) glide = 0;
            }
            const float exc = exciterSample();
            float head = 0;
            for (int m = 0; m < numModes; ++m) head += modes[m].tick(exc * modeGain[m]);
            float y = head;

            if (hasBody)
            {
                const float f = bodyFreq * (1.0f + bodyBend * bodyBendEnv);
                bodyBendEnv *= bodyBendCoef;
                bodyPhase += (double) f / (double) sr;
                if (bodyPhase >= 1.0) bodyPhase -= 1.0;
                if (bodyAttack < 1.0f) bodyAttack = std::min(1.0f, bodyAttack + bodyAttackInc);
                y += (float) std::sin(2.0 * kPi * bodyPhase) * bodyEnv * bodyAttack * bodyAmp;
                bodyEnv *= bodyCoef;
            }
            if (noiseAmp > 0.0f && noiseEnv > 1.0e-5f)
            {
                noiseFilt.tick(rng.bi());
                float nz = noiseFilt.bp * noiseBp + noiseFilt.hp * noiseHp;
                if (noiseAttack < 1.0f) noiseAttack = std::min(1.0f, noiseAttack + noiseAttackInc);
                float g = noiseEnv * noiseAttack;
                if (noiseFollowsHead)
                {
                    const float h = std::abs(head);
                    headFollow = h > headFollow ? h : headFollow * 0.9995f;
                    g *= 0.35f + 0.65f * clampf(headFollow * 2.5f, 0.0f, 1.0f);
                }
                y += nz * g * noiseAmp;
                noiseEnv *= noiseCoef;
            }
            if (clickAmp > 0.0f && clickEnv > 1.0e-4f)
            {
                clickFilt.tick(rng.bi());
                y += clickFilt.bp * clickEnv * clickAmp;
                clickEnv *= clickCoef;
            }
            y *= amp * outGain;
            if (saturate) y = softClip(y * 1.2f) * (1.0f / 1.2f) * 1.1f;
            y *= chokeGain;
            if (choking) chokeGain *= chokeCoef;
            out[i] += y;
            peak = std::max(peak, std::abs(y));
        }
        age += n;
    }

    lastPeak = peak;
    if (!std::isfinite(peak)) { active = false; return; }
    if (age > (int) (0.03f * sr) && peak < 2.0e-5f)
    {
        if (++quietBlocks > 2) active = false;
    }
    else quietBlocks = 0;
    if (choking && chokeGain < 1.0e-4f) active = false;
}
} // namespace lrd
