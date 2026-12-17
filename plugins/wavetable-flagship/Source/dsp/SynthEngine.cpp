#include "DspUtil.h"
#include "SynthEngine.h"
#include <cmath>

namespace tessera
{

namespace
{
    inline float noteToHz (float note) noexcept { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }

    struct PerVoiceTable
    {
        std::array<bool, kNumParams> perVoice {};
        PerVoiceTable() { for (int i = 0; i < kNumParams; ++i) perVoice[(size_t) i] = isPerVoice ((PID) i); }
    };
    const PerVoiceTable& perVoiceTable() { static PerVoiceTable t; return t; }

    inline float sourceTransform (float s, const ModMatrix::Route& r, const float* src) noexcept
    {
        if (r.aux > 0) s *= src[r.aux];
        const bool natural = modSourceIsBipolarByNature ((ModSource) r.src);
        if (r.bipolar && ! natural) s = 2.0f * s - 1.0f;
        return ModMatrix::shape (s, r.curve, r.bipolar || natural);
    }

    inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
}

//==============================================================================
// Voice
//==============================================================================
void Voice::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& o : osc) o.prepare (sampleRate);
    sub.prepare (sampleRate);
    noise.prepare (sampleRate);
    for (auto& f : filter) f.prepare (sampleRate);
    dcR = (float) (1.0 - juce::MathConstants<double>::twoPi * 6.0 / sampleRate);
    kill();
}

void Voice::start (int n, float vel, int ch, float glideFromNote, bool glide, bool legatoStart,
                   juce::uint32 seed, bool alt, const BlockContext& ctx)
{
    const bool wasActive = active;
    note = n; velocity = vel; channel = ch;
    active = true; released = false; stolen = false;
    rng = seed * 747796405u + 2891336453u;
    auto rnd = [this] { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) / 16777216.0f; };
    randomValue = rnd();
    random2 = rnd();
    random3 = rnd();
    liftValue = 0.5f;
    voiceAge = 0.0f;
    alternateValue = alt ? 1.0f : -1.0f;
    mpeBend = 0.0f;

    if (glide && glideFromNote >= 0.0f)
    {
        glideStart = wasActive ? currentPitch : glideFromNote;
        glideTarget = (float) n;
        glideProgress = 0.0f;
        currentPitch = glideStart;
    }
    else
    {
        glideStart = glideTarget = currentPitch = (float) n;
        glideProgress = 1.0f;
    }
    if (! wasActive) prevPitch = currentPitch;

    if (legatoStart && wasActive)
        return;

    const float* v = ctx.basePlain;
    if (! wasActive)
    {
        std::copy (v, v + kNumParams, values.begin());
        prevValues = values;
        for (auto& f : filter) f.reset();
        ampPrev = 0.0f;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
        drift = driftTarget = rnd() * 2.0f - 1.0f;
        for (auto& m : mono) m.fill (0.0f);
    }

    for (auto& e : env) e.noteOn();
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto mode = (LfoMode) (int) v[idx (lfoParam (i, PID::lfo1Mode))];
        if (mode != LfoMode::Free || ! wasActive)
            lfo[(size_t) i].trigger (v[idx (lfoParam (i, PID::lfo1Phase))], seed + (juce::uint32) i * 977u);
    }
    for (int o = 0; o < kNumOscs; ++o)
        osc[(size_t) o].noteOn (v[idx (oscParam (o, PID::oscAPhase))], v[idx (oscParam (o, PID::oscARandPhase))], seed + (juce::uint32) o * 31u);
    sub.noteOn();
    noise.noteOn (seed * 13u + 7u);
    firstBlock = ! wasActive;
}

void Voice::setTargetNote (int newNote, bool glide) noexcept
{
    note = newNote;
    if (glide)
    {
        glideStart = currentPitch; glideTarget = (float) newNote; glideProgress = 0.0f;
    }
    else
    {
        glideStart = glideTarget = currentPitch = (float) newNote; glideProgress = 1.0f;
    }
}

void Voice::release (float releaseVel) noexcept
{
    if (! active || released) return;
    released = true;
    liftValue = juce::jlimit (0.0f, 1.0f, releaseVel);
    for (auto& e : env) e.noteOff();
}

void Voice::steal() noexcept
{
    if (! active) return;
    stolen = true; released = true;
    env[0].fastRelease();
}

void Voice::kill() noexcept
{
    active = false; released = false; stolen = false;
    for (auto& e : env) e.kill();
    for (auto& o : osc) o.reset();
    for (auto& f : filter) f.reset();
    ampPrev = 0.0f;
}

float Voice::lfoValue (int i, const BlockContext& ctx, float dt) noexcept
{
    const auto& v = values;
    auto& st = lfo[(size_t) i];
    const bool sync = v[(size_t) idx (lfoParam (i, PID::lfo1Sync))] >= 0.5f;
    const auto mode = (LfoMode) (int) v[(size_t) idx (lfoParam (i, PID::lfo1Mode))];
    const float hz = sync ? (float) (ctx.bpm / 60.0 / syncDivisionInBeats ((int) v[(size_t) idx (lfoParam (i, PID::lfo1Div))]))
                          : v[(size_t) idx (lfoParam (i, PID::lfo1Rate))];
    const float delay = v[(size_t) idx (lfoParam (i, PID::lfo1Delay))];
    const float rise = v[(size_t) idx (lfoParam (i, PID::lfo1Rise))];
    const float phaseOffset = v[(size_t) idx (lfoParam (i, PID::lfo1Phase))];
    const float smooth = v[(size_t) idx (lfoParam (i, PID::lfo1Smooth))];
    const auto kind = ctx.lfoTables->kind[(size_t) i];

    double ph;
    bool wrapped = false;
    st.elapsed += dt;
    if (mode == LfoMode::Free)
    {
        ph = (*ctx.freeLfoPhase)[(size_t) i] + phaseOffset;
        ph -= std::floor (ph);
        wrapped = ph < st.phase;
        st.phase = ph;
    }
    else
    {
        if (st.elapsed > delay && ! st.finished)
        {
            st.phase += (double) (hz * dt);
            if (st.phase >= 1.0)
            {
                if (mode == LfoMode::Envelope) { st.phase = 1.0; st.finished = true; }
                else { st.phase -= std::floor (st.phase); wrapped = true; }
            }
        }
        ph = st.phase;
    }

    if (wrapped) { st.prevHeld = st.held; st.held = st.nextRandom(); }

    float out;
    if (kind == LfoShape::Kind::SampleAndHold) out = st.held;
    else if (kind == LfoShape::Kind::SmoothRandom)
        out = st.prevHeld + (st.held - st.prevHeld) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) ph));
    else
    {
        const auto& t = ctx.lfoTables->table[(size_t) i];
        const float x = (float) juce::jlimit (0.0, 1.0, ph) * (float) LfoShape::kTableSize;
        const int i0 = juce::jmin (LfoShape::kTableSize - 1, (int) x);
        out = t[(size_t) i0] + (x - (float) i0) * (t[(size_t) i0 + 1] - t[(size_t) i0]);
    }

    if (mode != LfoMode::Free)
    {
        float fade = 1.0f;
        if (st.elapsed < delay) fade = 0.0f;
        else if (rise > 0.0f) fade = juce::jlimit (0.0f, 1.0f, (st.elapsed - delay) / rise);
        out *= fade;
    }

    if (smooth > 0.001f)
    {
        const float coeff = 1.0f - std::exp (-dt / (smooth * smooth * 0.5f + 1.0e-4f));
        st.smoothed += (out - st.smoothed) * coeff;
        out = st.smoothed;
    }
    else st.smoothed = out;
    st.value = out;
    return out;
}

void Voice::computeModulation (const BlockContext& ctx, float dt) noexcept
{
    // 1. advance sources using the previous block's (modulated) settings
    for (int e = 0; e < kNumEnvs; ++e)
    {
        Envelope::Settings s;
        s.attack = values[(size_t) idx (envParam (e, PID::env1Attack))];
        s.hold = values[(size_t) idx (envParam (e, PID::env1Hold))];
        s.decay = values[(size_t) idx (envParam (e, PID::env1Decay))];
        s.sustain = juce::jlimit (0.0f, 1.0f, values[(size_t) idx (envParam (e, PID::env1Sustain))]);
        s.release = values[(size_t) idx (envParam (e, PID::env1Release))];
        s.attackCurve = values[(size_t) idx (envParam (e, PID::env1ACurve))];
        s.decayCurve = values[(size_t) idx (envParam (e, PID::env1DCurve))];
        s.releaseCurve = values[(size_t) idx (envParam (e, PID::env1RCurve))];
        sources[(size_t) ModSource::Env1 + (size_t) e] = env[(size_t) e].advance (s, dt);
    }
    for (int i = 0; i < kNumLfos; ++i)
        sources[(size_t) ModSource::Lfo1 + (size_t) i] = lfoValue (i, ctx, dt);

    for (int s = (int) ModSource::Macro1; s < kNumModSources; ++s)
        sources[(size_t) s] = ctx.globalSources[s];
    sources[(size_t) ModSource::Velocity] = velocity;
    sources[(size_t) ModSource::Note] = juce::jlimit (-1.0f, 1.0f, ((float) note - 60.0f) / 60.0f);
    sources[(size_t) ModSource::Random] = randomValue;
    sources[(size_t) ModSource::Alternate] = alternateValue;
    voiceAge = juce::jmin (1.0f, voiceAge + dt * 0.25f);
    sources[(size_t) ModSource::Random2] = random2;
    sources[(size_t) ModSource::Random3] = random3;
    sources[(size_t) ModSource::Lift] = released ? liftValue : 0.0f;
    sources[(size_t) ModSource::Gate] = released ? 0.0f : 1.0f;
    sources[(size_t) ModSource::VoiceAge] = voiceAge;
    sources[(size_t) ModSource::Slide] = juce::jmax (slide, ctx.globalSources[(int) ModSource::Slide]);
    sources[(size_t) ModSource::Aftertouch] = juce::jmax (pressure, ctx.globalSources[(int) ModSource::Aftertouch]);
    sources[0] = 0.0f;

    // 2. new parameter values
    prevValues = values;
    std::copy (ctx.basePlain, ctx.basePlain + kNumParams, values.begin());
    for (int t = 0; t < numTouched; ++t) touched[(size_t) touchedList[(size_t) t]] = 0;
    numTouched = 0;

    const auto& pv = perVoiceTable().perVoice;
    for (const auto& r : *ctx.routes)
    {
        if (! pv[(size_t) r.dest]) continue;
        const float s = sourceTransform (sources[(size_t) r.src], r, sources.data());
        if (! touched[(size_t) r.dest])
        {
            touched[(size_t) r.dest] = 1;
            modAccum[(size_t) r.dest] = 0.0f;
            if (numTouched < (int) touchedList.size()) touchedList[(size_t) numTouched++] = r.dest;
        }
        modAccum[(size_t) r.dest] += r.amount * s;
    }
    for (int t = 0; t < numTouched; ++t)
    {
        const int d = touchedList[(size_t) t];
        values[(size_t) d] = ctx.cache->fromNormalised ((PID) d, ctx.baseNorm[d] + modAccum[(size_t) d]);
    }

    if (firstBlock) { prevValues = values; firstBlock = false; }
}

void Voice::render (float* outL, float* outR, int n, const BlockContext& ctx) noexcept
{
    if (! active) return;
    n = juce::jmin (n, kMaxBlock);
    const float dt = (float) n / (float) sr;

    computeModulation (ctx, dt);
    const auto& v = values;
    const auto& pvv = prevValues;
    auto V = [&v] (PID p) { return v[(size_t) idx (p)]; };
    auto P = [&pvv] (PID p) { return pvv[(size_t) idx (p)]; };

    // ---- pitch ----
    prevPitch = currentPitch;
    if (glideProgress < 1.0f)
    {
        const float time = juce::jmax (0.001f, V (PID::portaTime));
        glideProgress = juce::jmin (1.0f, glideProgress + dt / time);
        const float c = V (PID::portaCurve);
        const float shaped = Envelope::shape (glideProgress, c * 1.5f);
        currentPitch = glideStart + (glideTarget - glideStart) * shaped;
    }
    else currentPitch = glideTarget;

    // analog drift: slow random walk per voice
    driftTarget += ((float) ((rng = rng * 1664525u + 1013904223u) >> 8) / 16777216.0f - 0.5f) * dt * 4.0f;
    driftTarget = juce::jlimit (-1.0f, 1.0f, driftTarget);
    drift += (driftTarget - drift) * juce::jmin (1.0f, dt * 2.0f);
    const float driftSemis = drift * V (PID::voiceSpread) * 0.25f;
    const float commonOffset = V (PID::masterTune) / 100.0f + ctx.globalBend + mpeBend + driftSemis;

    // ---- clear buses ----
    std::fill (f1L.begin(), f1L.begin() + n, 0.0f); std::fill (f1R.begin(), f1R.begin() + n, 0.0f);
    std::fill (f2L.begin(), f2L.begin() + n, 0.0f); std::fill (f2R.begin(), f2R.begin() + n, 0.0f);
    std::fill (dirL.begin(), dirL.begin() + n, 0.0f); std::fill (dirR.begin(), dirR.begin() + n, 0.0f);

    const bool parallel = (int) V (PID::filterRouting) == 1;
    std::array<float, kMaxBlock> tL, tR;

    auto routeInto = [&] (FilterRoute route)
    {
        auto add = [&] (std::array<float, kMaxBlock>& L, std::array<float, kMaxBlock>& R, float g)
        { for (int s = 0; s < n; ++s) { L[(size_t) s] += tL[(size_t) s] * g; R[(size_t) s] += tR[(size_t) s] * g; } };
        switch (route)
        {
            case FilterRoute::F1: add (f1L, f1R, 1.0f); break;
            case FilterRoute::F2: add (f2L, f2R, 1.0f); break;
            case FilterRoute::Both:
                if (parallel) { add (f1L, f1R, 0.7071f); add (f2L, f2R, 0.7071f); }
                else add (f1L, f1R, 1.0f);
                break;
            case FilterRoute::Direct: add (dirL, dirR, 1.0f); break;
        }
    };

    const float keyPitch = currentPitch + commonOffset, keyPitchPrev = prevPitch + commonOffset;

    // ---- sub ----
    if (V (PID::subOn) >= 0.5f)
    {
        std::fill (tL.begin(), tL.begin() + n, 0.0f); std::fill (tR.begin(), tR.begin() + n, 0.0f);
        const float oct = 12.0f * V (PID::subOctave), octP = 12.0f * P (PID::subOctave);
        sub.render ((SubShape) (int) V (PID::subShape), noteToHz (keyPitchPrev + octP), noteToHz (keyPitch + oct),
                    P (PID::subLevel), V (PID::subLevel), V (PID::subPan), tL.data(), tR.data(), mono[3].data(), n);
        routeInto ((FilterRoute) (int) V (PID::subRoute));
    }
    else std::fill (mono[3].begin(), mono[3].begin() + n, 0.0f);

    // ---- noise ----
    if (V (PID::noiseOn) >= 0.5f)
    {
        std::fill (tL.begin(), tL.begin() + n, 0.0f); std::fill (tR.begin(), tR.begin() + n, 0.0f);
        noise.render ((NoiseType) (int) V (PID::noiseType), V (PID::noiseColor), noteToHz (keyPitch), V (PID::noiseKey) >= 0.5f,
                      P (PID::noiseLevel), V (PID::noiseLevel), V (PID::noisePan), tL.data(), tR.data(), mono[4].data(), n);
        routeInto ((FilterRoute) (int) V (PID::noiseRoute));
    }
    else std::fill (mono[4].begin(), mono[4].begin() + n, 0.0f);

    // ---- oscillators ----
    for (int o = 0; o < kNumOscs; ++o)
    {
        auto OP = [o] (PID base) { return oscParam (o, base); };
        if (V (OP (PID::oscAOn)) < 0.5f) { std::fill (mono[(size_t) o].begin(), mono[(size_t) o].begin() + n, 0.0f); continue; }

        OscRenderParams rp;
        rp.engine = (OscEngine) (int) V (OP (PID::oscAEngine));
        rp.keyTrack = V (OP (PID::oscAKeyTrack)) >= 0.5f;
        const float baseNote1 = rp.keyTrack ? keyPitch : 60.0f + commonOffset;
        const float baseNote0 = rp.keyTrack ? keyPitchPrev : 60.0f + commonOffset;
        const float tr1 = 12.0f * V (OP (PID::oscAOctave)) + V (OP (PID::oscASemi)) + V (OP (PID::oscAFine)) / 100.0f;
        const float tr0 = 12.0f * P (OP (PID::oscAOctave)) + P (OP (PID::oscASemi)) + P (OP (PID::oscAFine)) / 100.0f;
        rp.freq0 = juce::jmin (noteToHz (baseNote0 + tr0), 0.45f * (float) sr);
        rp.freq1 = juce::jmin (noteToHz (baseNote1 + tr1), 0.45f * (float) sr);
        rp.level0 = P (OP (PID::oscALevel)); rp.level1 = V (OP (PID::oscALevel));
        rp.pan = juce::jlimit (-1.0f, 1.0f, V (OP (PID::oscAPan)));
        rp.pos0 = P (OP (PID::oscAPos)); rp.pos1 = V (OP (PID::oscAPos));
        rp.warp = (WarpMode) (int) V (OP (PID::oscAWarpMode));
        rp.warp2 = (WarpMode) (int) V (OP (PID::oscAWarp2Mode));
        rp.warpAmt0 = juce::jlimit (0.0f, 1.0f, P (OP (PID::oscAWarpAmt)));  rp.warpAmt1 = juce::jlimit (0.0f, 1.0f, V (OP (PID::oscAWarpAmt)));
        rp.warp2Amt0 = juce::jlimit (0.0f, 1.0f, P (OP (PID::oscAWarp2Amt))); rp.warp2Amt1 = juce::jlimit (0.0f, 1.0f, V (OP (PID::oscAWarp2Amt)));
        rp.voices = (int) V (OP (PID::oscAVoices));
        rp.detune = V (OP (PID::oscADetune)); rp.blend = V (OP (PID::oscABlend)); rp.width = V (OP (PID::oscAWidth));
        rp.grainSize = V (OP (PID::oscAGrainSize)); rp.grainDensity = V (OP (PID::oscAGrainDens)); rp.grainSpray = V (OP (PID::oscAGrainSpray));
        rp.highQuality = ctx.highQuality;

        const auto src = (WarpSource) (int) V (OP (PID::oscAWarpSrc));
        const bool needsSrc = rp.warp == WarpMode::FM || rp.warp == WarpMode::AM || rp.warp == WarpMode::RM
                           || rp.warp2 == WarpMode::FM || rp.warp2 == WarpMode::AM || rp.warp2 == WarpMode::RM;
        const float* fmSrc = nullptr;
        if (needsSrc && (int) src != o) fmSrc = mono[(size_t) src].data();   // later oscs: previous block

        std::fill (tL.begin(), tL.begin() + n, 0.0f); std::fill (tR.begin(), tR.begin() + n, 0.0f);
        osc[(size_t) o].render (rp, (*ctx.tables)[(size_t) o], (*ctx.samples)[(size_t) o], fmSrc, tL.data(), tR.data(), mono[(size_t) o].data(), n);
        routeInto ((FilterRoute) (int) V (OP (PID::oscARoute)));
    }

    // ---- filters ----
    auto runFilter = [&] (int fi, std::array<float, kMaxBlock>& L, std::array<float, kMaxBlock>& R)
    {
        auto FP = [fi] (PID base) { return filterParam (fi, base); };
        if (V (FP (PID::flt1On)) < 0.5f) return;
        auto& f = filter[(size_t) fi];
        const auto type = (FilterType) (int) V (FP (PID::flt1Type));
        f.setType (type);
        const float key = V (FP (PID::flt1Key));
        const float keyMul = std::exp2 ((currentPitch - 60.0f) / 12.0f * key);
        const float c1 = juce::jlimit (16.0f, 22000.0f, V (FP (PID::flt1Cutoff)) * keyMul);
        const float c0 = firstBlock ? c1 : filterCutoffPrev[fi];
        filterCutoffPrev[fi] = c1;
        const float res = juce::jlimit (0.0f, 1.0f, V (FP (PID::flt1Res)));
        const float drive = juce::jlimit (0.0f, 1.0f, V (FP (PID::flt1Drive)));
        const float morph = juce::jlimit (0.0f, 1.0f, V (FP (PID::flt1Var)));
        const float mix = juce::jlimit (0.0f, 1.0f, V (FP (PID::flt1Mix)));
        const float level = V (FP (PID::flt1Level));
        float panL = 1.0f, panR = 1.0f;
        const float pan = V (FP (PID::flt1Pan));
        if (pan > 0.0f) panL = 1.0f - pan; else panR = 1.0f + pan;

        const float logRatio = std::log (c1 / c0);
        constexpr int chunk = 8;
        for (int s0 = 0; s0 < n; s0 += chunk)
        {
            const float t = (float) (s0 + chunk * 0.5f) / (float) n;
            f.setParams (c0 * std::exp (logRatio * juce::jmin (1.0f, t)), res, drive, morph);
            const int end = juce::jmin (n, s0 + chunk);
            for (int s = s0; s < end; ++s)
            {
                float l = L[(size_t) s], r = R[(size_t) s];
                f.process (l, r);
                L[(size_t) s] = (L[(size_t) s] + (l - L[(size_t) s]) * mix) * level * panL;
                R[(size_t) s] = (R[(size_t) s] + (r - R[(size_t) s]) * mix) * level * panR;
            }
        }
    };

    runFilter (0, f1L, f1R);
    if (! parallel)
        for (int s = 0; s < n; ++s) { f2L[(size_t) s] += f1L[(size_t) s]; f2R[(size_t) s] += f1R[(size_t) s]; }
    runFilter (1, f2L, f2R);

    // ---- amp ----
    const float velGain = 1.0f - V (PID::velToAmp) * (1.0f - velocity);
    const float ampNow = sources[(size_t) ModSource::Env1] * velGain;
    const float ampStep = (ampNow - ampPrev) / (float) n;
    float amp = ampPrev;
    for (int s = 0; s < n; ++s)
    {
        amp += ampStep;
        float l = f2L[(size_t) s] + dirL[(size_t) s];
        float r = f2R[(size_t) s] + dirR[(size_t) s];
        if (parallel) { l += f1L[(size_t) s]; r += f1R[(size_t) s]; }
        // remove DC from asymmetric warps / sub start-up
        const float yl = l - dcX[0] + dcR * dcY[0]; dcX[0] = l; dcY[0] = yl; l = yl;
        const float yr = r - dcX[1] + dcR * dcY[1]; dcX[1] = r; dcY[1] = yr; r = yr;
        outL[s] += l * amp;
        outR[s] += r * amp;
    }
    ampPrev = ampNow;

    if (! env[0].isActive())
        kill();
}

//==============================================================================
// Engine
//==============================================================================
SynthEngine::SynthEngine (ParamCache& p, ModMatrix& m, LfoShapeBank& l,
                          std::array<WavetableSlot, kNumOscs>& w, std::array<SampleSlot, kNumOscs>& s, FxRack& fx)
    : params (p), matrix (m), lfoShapes (l), wavetableSlots (w), sampleSlots (s), fxRack (fx)
{
    for (auto& a : modulatedNorm) a = 0.0f;
    for (auto& a : lfoPhaseDisplay) a = 0.0f;
    for (auto& a : sourceDisplay) a = 0.0f;
    routes.reserve (kNumModSlots);
}

void SynthEngine::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    maxBlock = maxBlockSize;
    for (auto& v : voices) v.prepare (sampleRate);
    arp.prepare (sampleRate);
    arpOut.ensureSize (4096);
    work.setSize (2, juce::jmax (64, maxBlockSize));
    fxRack.prepare (sampleRate, Voice::kMaxBlock);
    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices) v.kill();
    noteStackSize = 0;
    sustainedNotes.fill (false);
    lastNote = -1.0f;
    arp.reset();
    fxRack.reset();
    freeLfoPhase.fill (0.0);
}

void SynthEngine::allNotesOff()
{
    for (auto& v : voices) v.release();
    noteStackSize = 0;
    sustainedNotes.fill (false);
}

Voice* SynthEngine::findFreeVoice()
{
    for (auto& v : voices)
        if (! v.isActive()) return &v;
    // none free: take the oldest stolen/released voice
    Voice* best = nullptr;
    for (auto& v : voices)
        if (v.isReleased() && (best == nullptr || v.getAge() < best->getAge())) best = &v;
    if (best == nullptr)
        for (auto& v : voices)
            if (best == nullptr || v.getAge() < best->getAge()) best = &v;
    best->kill();
    return best;
}

void SynthEngine::noteOn (int note, float vel, int channel, const BlockContext& ctx)
{
    const bool mono = basePlain[(size_t) idx (PID::monoMode)] >= 0.5f;
    const bool legato = basePlain[(size_t) idx (PID::legato)] >= 0.5f;
    const float porta = basePlain[(size_t) idx (PID::portaTime)];
    const bool portaAlways = basePlain[(size_t) idx (PID::portaAlways)] >= 0.5f;
    const int poly = juce::jlimit (1, kMaxVoices, (int) basePlain[(size_t) idx (PID::polyphony)]);
    alternate = ! alternate;
    const juce::uint32 seed = seedCounter++;

    // note stack (for mono and glide)
    for (int i = 0; i < noteStackSize; ++i)
        if (noteStack[(size_t) i] == note) { for (int j = i; j < noteStackSize - 1; ++j) noteStack[(size_t) j] = noteStack[(size_t) j + 1]; --noteStackSize; break; }
    const bool othersHeld = noteStackSize > 0;
    if (noteStackSize < (int) noteStack.size()) noteStack[(size_t) noteStackSize++] = note;

    const bool glide = porta > 0.0005f && lastNote >= 0.0f && (portaAlways || othersHeld);

    if (mono)
    {
        Voice* mv = newestVoice != nullptr && newestVoice->isActive() && ! newestVoice->isStolen() ? newestVoice : nullptr;
        for (auto& v : voices)
            if (&v != mv && v.isActive() && ! v.isReleased()) v.steal();
        if (mv != nullptr && legato && ! mv->isReleased())
        {
            mv->setTargetNote (note, porta > 0.0005f);
        }
        else
        {
            if (mv == nullptr) mv = findFreeVoice();
            mv->startOrder = ++voiceCounter;
            mv->start (note, vel, channel, lastNote, glide, false, seed, alternate, ctx);
        }
        newestVoice = mv;
        lastNote = (float) note;
        return;
    }

    // retriggering a held key releases the old voice
    for (auto& v : voices)
        if (v.isActive() && ! v.isReleased() && v.getNote() == note && v.getChannel() == channel) v.release();

    int playing = 0;
    for (auto& v : voices) if (v.isActive() && ! v.isReleased()) ++playing;
    while (playing >= poly)
    {
        Voice* oldest = nullptr;
        for (auto& v : voices)
            if (v.isActive() && ! v.isReleased() && (oldest == nullptr || v.getAge() < oldest->getAge())) oldest = &v;
        if (oldest == nullptr) break;
        oldest->steal();
        --playing;
    }
    // also limit releasing tails so CPU stays bounded
    int total = 0;
    for (auto& v : voices) if (v.isActive() && ! v.isStolen()) ++total;
    if (total >= kMaxVoices)
    {
        Voice* oldest = nullptr;
        for (auto& v : voices)
            if (v.isActive() && v.isReleased() && ! v.isStolen() && (oldest == nullptr || v.getAge() < oldest->getAge())) oldest = &v;
        if (oldest != nullptr) oldest->steal();
    }

    Voice* v = findFreeVoice();
    v->startOrder = ++voiceCounter;
    v->start (note, vel, channel, lastNote, glide, false, seed, alternate, ctx);
    newestVoice = v;
    lastNote = (float) note;
}

void SynthEngine::noteOff (int note, int channel)
{
    const bool mpe = basePlain[(size_t) idx (PID::mpeEnabled)] >= 0.5f;
    if (sustainDown) { sustainedNotes[(size_t) note] = true; return; }

    for (int i = 0; i < noteStackSize; ++i)
        if (noteStack[(size_t) i] == note) { for (int j = i; j < noteStackSize - 1; ++j) noteStack[(size_t) j] = noteStack[(size_t) j + 1]; --noteStackSize; break; }

    const bool mono = basePlain[(size_t) idx (PID::monoMode)] >= 0.5f;
    if (mono)
    {
        if (newestVoice != nullptr && newestVoice->isActive() && newestVoice->getNote() == note)
        {
            if (noteStackSize > 0)
            {
                const int prev = noteStack[(size_t) noteStackSize - 1];
                const float porta = basePlain[(size_t) idx (PID::portaTime)];
                newestVoice->setTargetNote (prev, porta > 0.0005f);
                lastNote = (float) prev;
            }
            else newestVoice->release (releaseVelocity);
        }
        return;
    }

    for (auto& v : voices)
        if (v.isActive() && ! v.isReleased() && v.getNote() == note && (! mpe || v.getChannel() == channel))
            v.release (releaseVelocity);
}

void SynthEngine::handleMidi (const juce::MidiMessage& m, const BlockContext& ctx)
{
    const bool mpe = basePlain[(size_t) idx (PID::mpeEnabled)] >= 0.5f;
    const int ch = juce::jlimit (1, 16, m.getChannel());
    if (m.isNoteOn())
    {
        noteOn (m.getNoteNumber(), m.getFloatVelocity(), ch, ctx);
        if (mpe && ch != 1 && newestVoice != nullptr)
        {
            newestVoice->setMpeBend (channelBend[(size_t) ch - 1]);
            newestVoice->setSlide (channelSlide[(size_t) ch - 1]);
            newestVoice->setPressure (channelPressure[(size_t) ch - 1]);
        }
    }
    else if (m.isNoteOff())
    {
        releaseVelocity = m.getVelocity() > 0 ? m.getFloatVelocity() : 0.5f;
        noteOff (m.getNoteNumber(), ch);
    }
    else if (m.isPitchWheel())
    {
        const float v = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
        if (mpe && ch != 1)
        {
            channelBend[(size_t) ch - 1] = v * 48.0f;
            for (auto& voice : voices) if (voice.isActive() && voice.getChannel() == ch) voice.setMpeBend (v * 48.0f);
        }
        else pitchBendNorm = v;
    }
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        const float val = (float) m.getControllerValue() / 127.0f;
        if (cc == 1) modWheel = val;
        else if (cc == 11) expression = val;
        else if (cc == 74)
        {
            if (mpe && ch != 1)
            {
                channelSlide[(size_t) ch - 1] = val;
                for (auto& voice : voices) if (voice.isActive() && voice.getChannel() == ch) voice.setSlide (val);
            }
            else globalSources[(size_t) ModSource::Slide] = val;
        }
        else if (cc == 64)
        {
            const bool down = val >= 0.5f;
            if (sustainDown && ! down)
            {
                sustainDown = false;
                for (int n = 0; n < 128; ++n)
                    if (sustainedNotes[(size_t) n]) { sustainedNotes[(size_t) n] = false; noteOff (n, ch); }
            }
            sustainDown = down;
        }
        else if (cc == 120) { for (auto& v : voices) v.kill(); noteStackSize = 0; }
        else if (cc == 123) allNotesOff();
    }
    else if (m.isChannelPressure())
    {
        const float val = (float) m.getChannelPressureValue() / 127.0f;
        if (mpe && ch != 1)
        {
            channelPressure[(size_t) ch - 1] = val;
            for (auto& voice : voices) if (voice.isActive() && voice.getChannel() == ch) voice.setPressure (val);
        }
        else aftertouch = val;
    }
    else if (m.isAftertouch())
    {
        const float val = (float) m.getAfterTouchValue() / 127.0f;
        for (auto& voice : voices) if (voice.isActive() && voice.getNote() == m.getNoteNumber()) voice.setPressure (val);
    }
    else if (m.isAllNotesOff()) allNotesOff();
    else if (m.isAllSoundOff()) { for (auto& v : voices) v.kill(); }
}

void SynthEngine::renderControlBlock (float* l, float* r, int n, BlockContext& ctx)
{
    // performance sources that may have changed with MIDI
    globalSources[(size_t) ModSource::ModWheel] = modWheel;
    globalSources[(size_t) ModSource::PitchBend] = pitchBendNorm;
    globalSources[(size_t) ModSource::Aftertouch] = aftertouch;
    globalSources[(size_t) ModSource::Expression] = expression;
    globalSources[(size_t) ModSource::Sustain] = sustainDown ? 1.0f : 0.0f;
    // Wander: smooth random drift (about 0.5 Hz target changes), shared by every voice
    wanderPhase += (double) n / sr * 0.5;
    if (wanderPhase >= 1.0)
    {
        wanderPhase -= std::floor (wanderPhase);
        wanderA = wanderB;
        wanderRng = wanderRng * 1664525u + 1013904223u;
        wanderB = (float) (wanderRng >> 8) / 8388608.0f - 1.0f;
    }
    globalSources[(size_t) ModSource::Wander] = wanderA + (wanderB - wanderA) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) wanderPhase));
    const float up = basePlain[(size_t) idx (PID::bendUp)], down = basePlain[(size_t) idx (PID::bendDown)];
    ctx.globalBend = pitchBendNorm >= 0.0f ? pitchBendNorm * up : pitchBendNorm * down;

    for (auto& v : voices)
        if (v.isActive()) v.render (l, r, n, ctx);

    // ---- global (FX / master) modulation ----
    const float* voiceSrc = (newestVoice != nullptr && newestVoice->isActive()) ? newestVoice->getSources() : nullptr;
    std::array<float, kNumModSources> src = globalSources;
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto mode = (LfoMode) (int) basePlain[(size_t) idx (lfoParam (i, PID::lfo1Mode))];
        const auto kind = lfoTables.kind[(size_t) i];
        if (mode == LfoMode::Free && kind == LfoShape::Kind::Drawn)
        {
            double ph = freeLfoPhase[(size_t) i] + basePlain[(size_t) idx (lfoParam (i, PID::lfo1Phase))];
            ph -= std::floor (ph);
            const float x = (float) ph * (float) LfoShape::kTableSize;
            const int i0 = juce::jmin (LfoShape::kTableSize - 1, (int) x);
            const auto& t = lfoTables.table[(size_t) i];
            src[(size_t) ModSource::Lfo1 + (size_t) i] = t[(size_t) i0] + (x - (float) i0) * (t[(size_t) i0 + 1] - t[(size_t) i0]);
        }
        else
            src[(size_t) ModSource::Lfo1 + (size_t) i] = voiceSrc != nullptr ? voiceSrc[(size_t) ModSource::Lfo1 + (size_t) i] : 0.0f;
    }
    if (voiceSrc != nullptr)
    {
        for (int e = 0; e < kNumEnvs; ++e) src[(size_t) ModSource::Env1 + (size_t) e] = voiceSrc[(size_t) ModSource::Env1 + (size_t) e];
        src[(size_t) ModSource::Velocity] = voiceSrc[(size_t) ModSource::Velocity];
        src[(size_t) ModSource::Note] = voiceSrc[(size_t) ModSource::Note];
        src[(size_t) ModSource::Random] = voiceSrc[(size_t) ModSource::Random];
        src[(size_t) ModSource::Alternate] = voiceSrc[(size_t) ModSource::Alternate];
        src[(size_t) ModSource::Random2] = voiceSrc[(size_t) ModSource::Random2];
        src[(size_t) ModSource::Random3] = voiceSrc[(size_t) ModSource::Random3];
        src[(size_t) ModSource::Lift] = voiceSrc[(size_t) ModSource::Lift];
        src[(size_t) ModSource::Gate] = voiceSrc[(size_t) ModSource::Gate];
        src[(size_t) ModSource::VoiceAge] = voiceSrc[(size_t) ModSource::VoiceAge];
    }
    for (int i = 0; i < kNumModSources; ++i) sourceDisplay[(size_t) i].store (src[(size_t) i], std::memory_order_relaxed);

    globalValues = basePlain;
    const auto& pv = perVoiceTable().perVoice;
    std::array<float, kNumParams>* acc = nullptr; juce::ignoreUnused (acc);
    // accumulate into a small local map (routes are few)
    int touchedDests[kNumModSlots]; float sums[kNumModSlots]; int numT = 0;
    for (const auto& rt : routes)
    {
        if (pv[(size_t) rt.dest]) continue;
        const float s = sourceTransform (src[(size_t) rt.src], rt, src.data());
        int k = 0;
        while (k < numT && touchedDests[k] != rt.dest) ++k;
        if (k == numT) { touchedDests[numT] = rt.dest; sums[numT] = 0.0f; ++numT; }
        sums[k] += rt.amount * s;
    }
    for (int k = 0; k < numT; ++k)
        globalValues[(size_t) touchedDests[k]] = params.fromNormalised ((PID) touchedDests[k], baseNorm[(size_t) touchedDests[k]] + sums[k]);
    for (int k = 0; k < numT; ++k)
        modulatedNorm[(size_t) touchedDests[k]].store (juce::jlimit (0.0f, 1.0f, baseNorm[(size_t) touchedDests[k]] + sums[k]), std::memory_order_relaxed);

    // ---- FX ----
    float* chans[2] = { l, r };
    juce::AudioBuffer<float> sub (chans, 2, n);
    FxContext fctx { sr, hostInfo.bpm, hostInfo.isPlaying, ppqAtControlBlock };
    fxRack.process (sub, n, globalValues.data(), fctx);

    // ---- master ----
    const float gainDb = globalValues[(size_t) idx (PID::masterVolume)];
    const float target = gainDb <= -47.9f ? 0.0f : juce::Decibels::decibelsToGain (gainDb);
    const float step = (target - masterGainPrev) / (float) n;
    float g = masterGainPrev;
    for (int s = 0; s < n; ++s)
    {
        g += step;
        l[s] *= g; r[s] *= g;
    }
    masterGainPrev = target;

    // ---- free-running LFO clocks ----
    const double blockSeconds = (double) n / sr;
    for (int i = 0; i < kNumLfos; ++i)
    {
        const bool sync = basePlain[(size_t) idx (lfoParam (i, PID::lfo1Sync))] >= 0.5f;
        const double beats = syncDivisionInBeats ((int) basePlain[(size_t) idx (lfoParam (i, PID::lfo1Div))]);
        if (sync && hostInfo.isPlaying)
        {
            double ph = ppqAtControlBlock / beats;
            freeLfoPhase[(size_t) i] = ph - std::floor (ph);
        }
        else
        {
            const double hz = sync ? hostInfo.bpm / 60.0 / beats : (double) basePlain[(size_t) idx (lfoParam (i, PID::lfo1Rate))];
            freeLfoPhase[(size_t) i] += hz * blockSeconds;
            freeLfoPhase[(size_t) i] -= std::floor (freeLfoPhase[(size_t) i]);
        }
    }
    ppqAtControlBlock += blockSeconds * hostInfo.bpm / 60.0;
}

void SynthEngine::publishFeedback()
{
    const Voice* nv = (newestVoice != nullptr && newestVoice->isActive()) ? newestVoice : nullptr;
    for (int i = 0; i < kNumParams; ++i)
    {
        if (! perVoiceTable().perVoice[(size_t) i])
        {
            bool hasGlobalRoute = false;
            for (const auto& rt : routes) if (rt.dest == i) { hasGlobalRoute = true; break; }
            if (hasGlobalRoute) continue;   // set in renderControlBlock
            modulatedNorm[(size_t) i].store (baseNorm[(size_t) i], std::memory_order_relaxed);
            continue;
        }
        float v = baseNorm[(size_t) i];
        if (nv != nullptr && nv->isTouched (i))
            v = params.toNormalised ((PID) i, nv->getValues()[(size_t) i]);
        modulatedNorm[(size_t) i].store (v, std::memory_order_relaxed);
    }
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto mode = (LfoMode) (int) basePlain[(size_t) idx (lfoParam (i, PID::lfo1Mode))];
        float ph = (float) freeLfoPhase[(size_t) i];
        if (mode == LfoMode::Free) { ph += basePlain[(size_t) idx (lfoParam (i, PID::lfo1Phase))]; ph -= std::floor (ph); }
        else if (nv != nullptr) ph = nv->getLfoPhase (i);
        else ph = -1.0f;
        lfoPhaseDisplay[(size_t) i].store (ph, std::memory_order_relaxed);
    }
    int count = 0;
    for (auto& v : voices) if (v.isActive()) ++count;
    activeVoiceCount.store (count, std::memory_order_relaxed);
}

void SynthEngine::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const HostInfo& host)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || numSamples == 0) return;

    hostInfo = host;
    ppqAtControlBlock = host.ppqPosition;

    matrix.snapshot (routes, routesVersion);
    lfoShapes.updateAudioTables (lfoTables);
    for (int o = 0; o < kNumOscs; ++o)
    {
        tablePtrs[(size_t) o] = wavetableSlots[(size_t) o].get();
        samplePtrs[(size_t) o] = sampleSlots[(size_t) o].get();
    }

    for (int i = 0; i < kNumParams; ++i)
    {
        basePlain[(size_t) i] = params.get ((PID) i);
        baseNorm[(size_t) i] = params.toNormalised ((PID) i, basePlain[(size_t) i]);
    }
    for (int m = 0; m < kNumMacros; ++m)
        globalSources[(size_t) ModSource::Macro1 + (size_t) m] = baseNorm[(size_t) idx (PID::macro1) + (size_t) m];

    // ---- arpeggiator ----
    Arpeggiator::Settings as;
    as.enabled = basePlain[(size_t) idx (PID::arpOn)] >= 0.5f;
    as.mode = (ArpMode) (int) basePlain[(size_t) idx (PID::arpMode)];
    as.division = (int) basePlain[(size_t) idx (PID::arpDiv)];
    as.octaves = juce::jlimit (1, 4, (int) basePlain[(size_t) idx (PID::arpOctaves)]);
    as.gate = basePlain[(size_t) idx (PID::arpGate)];
    as.swing = basePlain[(size_t) idx (PID::arpSwing)];
    as.latch = basePlain[(size_t) idx (PID::arpLatch)] >= 0.5f;
    as.velocityMode = (int) basePlain[(size_t) idx (PID::arpVelMode)];
    as.patternLength = (int) basePlain[(size_t) idx (PID::arpSteps)];
    arp.process (midi, arpOut, numSamples, as, host.bpm, host.isPlaying, host.ppqPosition);

    BlockContext ctx;
    ctx.basePlain = basePlain.data();
    ctx.baseNorm = baseNorm.data();
    ctx.routes = &routes;
    ctx.globalSources = globalSources.data();
    ctx.lfoTables = &lfoTables;
    ctx.freeLfoPhase = &freeLfoPhase;
    ctx.tables = &tablePtrs;
    ctx.samples = &samplePtrs;
    ctx.cache = &params;
    ctx.bpm = host.bpm;
    const int quality = (int) basePlain[(size_t) idx (PID::quality)];
    ctx.highQuality = quality == 2;
    const int controlRate = quality == 0 ? 64 : (quality == 1 ? 32 : 16);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    auto it = arpOut.begin();
    int pos = 0;
    while (pos < numSamples)
    {
        while (it != arpOut.end() && (*it).samplePosition <= pos)
        {
            handleMidi ((*it).getMessage(), ctx);
            ++it;
        }
        int next = numSamples;
        if (it != arpOut.end()) next = juce::jmin (next, (*it).samplePosition);
        const int n = juce::jlimit (1, controlRate, next - pos);
        renderControlBlock (L + pos, R + pos, n, ctx);
        pos += n;
    }

    // safety: never let NaN/inf reach the host
    for (int c = 0; c < 2; ++c)
    {
        auto* d = buffer.getWritePointer (c);
        for (int i = 0; i < numSamples; ++i)
            if (! isFiniteSafe (d[i])) { d[i] = 0.0f; }
    }

    scope.push (L, R, numSamples);
    outputPeakL.store (juce::jmax (outputPeakL.load() * 0.9f, buffer.getMagnitude (0, 0, numSamples)));
    outputPeakR.store (juce::jmax (outputPeakR.load() * 0.9f, buffer.getMagnitude (1, 0, numSamples)));
    publishFeedback();

    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, numSamples);
}

} // namespace tessera
