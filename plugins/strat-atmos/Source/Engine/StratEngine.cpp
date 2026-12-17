#include "StratEngine.h"

namespace sa
{
EngineParams EngineParams::fromValues(const float* v)
{
    EngineParams p;
    auto b = [&](int i) { return v[i] > 0.5f; };
    auto c = [&](int i) { return (int) std::lround(v[i]); };
    p.inputDb = v[P_INPUT];
    p.gateOn = b(P_GATE_ON);
    p.gateThreshDb = v[P_GATE_THRESH];
    p.pedalType = c(P_PEDAL_TYPE);
    p.pedalDrive = v[P_PEDAL_DRIVE];
    p.pedalTone = v[P_PEDAL_TONE];
    p.pedalLevelDb = v[P_PEDAL_LEVEL];
    p.amp.model = effectiveAmpModel(c(P_AMP_MODEL), c(P_AMP_HG));
    p.amp.depth = v[P_AMP_DEPTH];
    p.amp.tight = v[P_AMP_TIGHT] / 100.0f;
    p.amp.gain = v[P_AMP_GAIN];
    p.amp.bass = v[P_AMP_BASS];
    p.amp.mid = v[P_AMP_MID];
    p.amp.treble = v[P_AMP_TREBLE];
    p.amp.presence = v[P_AMP_PRESENCE];
    p.amp.master = v[P_AMP_MASTER];
    p.amp.sag = v[P_AMP_SAG] / 100.0f;
    p.amp.bright = b(P_AMP_BRIGHT);
    p.cabType = c(P_CAB_TYPE);
    p.cabMic = v[P_CAB_MIC] / 100.0f;
    p.cabDistance = v[P_CAB_DISTANCE] / 100.0f;
    p.cabLowCut = v[P_CAB_LOWCUT];
    p.cabHighCut = v[P_CAB_HIGHCUT];
    p.tremOn = b(P_TREM_ON);
    p.tremRate = v[P_TREM_RATE];
    p.tremDepth = v[P_TREM_DEPTH] / 100.0f;
    p.chorusOn = b(P_CHORUS_ON);
    p.chorusRate = v[P_CHORUS_RATE];
    p.chorusDepth = v[P_CHORUS_DEPTH] / 100.0f;
    p.chorusMix = v[P_CHORUS_MIX] / 100.0f;
    p.delayOn = b(P_DELAY_ON);
    p.delayMs = v[P_DELAY_TIME];
    p.delaySync = c(P_DELAY_SYNC);
    p.delayFeedback = v[P_DELAY_FEEDBACK] / 100.0f;
    p.delayTone = v[P_DELAY_TONE] / 100.0f;
    p.delayMod = v[P_DELAY_MOD] / 100.0f;
    p.delayPingPong = b(P_DELAY_PINGPONG);
    p.delayMix = v[P_DELAY_MIX] / 100.0f;
    p.reverbOn = b(P_REVERB_ON);
    p.reverbDecay = v[P_REVERB_DECAY];
    p.reverbSize = v[P_REVERB_SIZE] / 100.0f;
    p.reverbPredelay = v[P_REVERB_PREDELAY];
    p.reverbTone = v[P_REVERB_TONE] / 100.0f;
    p.reverbMix = v[P_REVERB_MIX] / 100.0f;
    p.outputDb = v[P_OUTPUT];
    p.tunerMute = b(P_TUNER_MUTE);

    auto& bd = p.board;
    bd.fuzzOn = b(P_FUZZ_ON);
    bd.fuzzModel = c(P_FUZZ_MODEL);
    bd.fuzzSustain = v[P_FUZZ_SUSTAIN];
    bd.fuzzTone = v[P_FUZZ_TONE];
    bd.fuzzVolumeDb = v[P_FUZZ_VOLUME];
    bd.odOn = b(P_OD_ON);
    bd.odModel = c(P_OD_MODEL);
    bd.odDrive = v[P_OD_DRIVE];
    bd.odTone = v[P_OD_TONE];
    bd.odLevelDb = v[P_OD_LEVEL];
    bd.chorusOn = b(P_PCHO_ON);
    bd.chorusModel = c(P_PCHO_MODEL);
    bd.chorusRate = v[P_PCHO_RATE];
    bd.chorusDepth = v[P_PCHO_DEPTH] / 100.0f;
    bd.chorusTone = v[P_PCHO_TONE] / 100.0f;
    bd.order = c(P_BOARD_ORDER);

    auto& w = p.wall;
    w.on = b(P_WALL_ON);
    w.mix = v[P_WALL_MIX] / 100.0f;
    w.decay = v[P_WALL_DECAY];
    w.tone = v[P_WALL_TONE] / 100.0f;
    w.detune = v[P_WALL_DETUNE] / 100.0f;
    w.glide = v[P_WALL_GLIDE] / 100.0f;
    w.reverse = v[P_WALL_REVERSE] / 100.0f;
    w.shimmer = v[P_WALL_SHIMMER] / 100.0f;
    w.swell = v[P_WALL_SWELL] / 100.0f;
    return p;
}

const std::vector<float>& StratEngine::responseFreqs()
{
    static const std::vector<float> f = []
    {
        std::vector<float> v;
        const int n = 96;
        for (int i = 0; i < n; ++i) v.push_back(40.0f * std::pow(20000.0f / 40.0f, (float) i / (n - 1)));
        return v;
    }();
    return f;
}

StratEngine::StratEngine()
{
    os.prepare();
    for (auto& c : conv) c.reserve((int) (1.0 * 192000));
}

void StratEngine::prepare(double sampleRate, int)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    os.prepare();
    pedal.prepare(fs * 4);
    board.configure(params.board);
    board.prepare(fs * 4);
    amp.prepare(fs * 4);
    trem.prepare(fs);
    chorus.prepare(fs);
    delay.prepare(fs);
    wall.configure(params.wall);
    wall.prepare(fs);
    reverb.prepare(fs);
    inGain.setTime(fs, 0.02);
    outGain.setTime(fs, 0.02);
    muteGain.setTime(fs, 0.01);
    inGain.snap(dbToGain(params.inputDb));
    outGain.snap(dbToGain(params.outputDb));
    muteGain.snap(params.tunerMute ? 0.0f : 1.0f);
    gateAtt = (float) std::exp(-1.0 / (0.0005 * fs));
    gateRel = (float) std::exp(-1.0 / (0.03 * fs));
    gateGainAtt = (float) std::exp(-1.0 / (0.001 * fs));
    gateGainRel = (float) std::exp(-1.0 / (0.06 * fs));
    gateHoldLen = (int) (0.04 * fs);
    peakDecay = (float) std::exp(-1.0 / (0.3 * fs));
    lowCutHz = highCutHz = -1;
    ampFirst = true;
    fadeLen = (int) (0.05 * fs);
    // load the cabinet straight into the active convolver
    cabState.store(0);
    loadedKey = CabKey();
    updateCabinet(true);
    reset();
}

void StratEngine::reset()
{
    os.reset();
    pedal.reset();
    board.reset();
    amp.reset();
    for (auto& c : conv) c.reset();
    lowCut.reset(); highCut.reset();
    trem.reset(); chorus.reset(); delay.reset(); wall.reset(); reverb.reset();
    gateEnv = 0; gateGain = 1; gateHold = 0; gateState = true;
}

StratEngine::CabKey StratEngine::currentKey() const
{
    CabKey k;
    k.type = std::min(std::max(params.cabType, 0), kNumCabTypes - 1);
    const bool builtIn = k.type > C_Off && k.type < C_User;
    k.mic = builtIn ? (int) std::lround(params.cabMic * 200) : 0;
    k.dist = builtIn ? (int) std::lround(params.cabDistance * 200) : 0;
    k.userVersion = k.type == C_User ? userVersion : 0;
    k.fs = fs;
    return k;
}

std::vector<float> StratEngine::buildIR(const CabKey& k) const
{
    std::vector<float> ir;
    if (k.type == C_User && !userRaw.empty())
        ir = prepareUserIR(userRaw, userRate, k.fs);
    else if (k.type > C_Off && k.type < C_User)
        ir = buildCabinetIR(k.type, k.mic / 200.0f, k.dist / 200.0f, k.fs);
    else
        ir = { 1.0f };
    normaliseIR(ir, k.type > C_Off && !(k.type == C_User && userRaw.empty()) ? 0.35f : 0.5f);
    return ir;
}

void StratEngine::updateCabinet(bool immediate)
{
    const CabKey k = currentKey();
    if (k == loadedKey) return;
    if (immediate)
    {
        auto ir = buildIR(k);
        conv[activeConv.load()].load(ir);
        loadedKey = k;
        response = irResponseDb(ir, fs, responseFreqs());
        return;
    }
    if (cabState.load(std::memory_order_acquire) != 0) return; // a swap is still running; try again next tick
    const int inactive = 1 - activeConv.load(std::memory_order_acquire);
    auto ir = buildIR(k);
    conv[inactive].load(ir);
    loadedKey = k;
    response = irResponseDb(ir, fs, responseFreqs());
    cabState.store(1, std::memory_order_release);
}

void StratEngine::setUserIR(const std::vector<float>& samples, double srcRate, const std::string& name)
{
    userRaw = samples;
    userRate = srcRate;
    userName = name;
    ++userVersion;
}

void StratEngine::updateControls()
{
    // smooth the amp knobs so tone-stack sweeps don't zip
    const auto& t = params.amp;
    if (ampFirst) { ampSmoothed = t; ampFirst = false; }
    auto glide = [](float& v, float target)
    {
        const float d = target - v;
        v = std::abs(d) < 0.01f ? target : v + 0.3f * d;
    };
    ampSmoothed.model = t.model;
    ampSmoothed.bright = t.bright;
    ampSmoothed.sag = t.sag;
    ampSmoothed.tight = t.tight; // switched coefficient, not glided: it's a voicing choice
    glide(ampSmoothed.depth, t.depth);
    glide(ampSmoothed.gain, t.gain);
    glide(ampSmoothed.bass, t.bass);
    glide(ampSmoothed.mid, t.mid);
    glide(ampSmoothed.treble, t.treble);
    glide(ampSmoothed.presence, t.presence);
    glide(ampSmoothed.master, t.master);
    amp.configure(ampSmoothed);
    pedal.configure(params.pedalType, params.pedalDrive, params.pedalTone, params.pedalLevelDb);
    board.configure(params.board);

    const float lc = clampf(params.cabLowCut, 20, 400), hc = clampf(params.cabHighCut, 2000, 20000);
    if (lc != lowCutHz) { lowCut.highpass(fs, lc, 0.707); lowCutHz = lc; }
    if (hc != highCutHz) { highCut.lowpass(fs, std::min((double) hc, fs * 0.45), 0.707); highCutHz = hc; }

    trem.set(params.tremOn, params.tremRate, params.tremDepth);
    chorus.set(params.chorusOn, params.chorusRate, params.chorusDepth, params.chorusMix);
    double delaySec = params.delayMs * 0.001;
    const double beats = delaySyncBeats(params.delaySync);
    if (beats > 0) delaySec = std::min(2.0, beats * 60.0 / tempo);
    delay.set(params.delayOn, (float) delaySec, params.delayFeedback, params.delayTone, params.delayMod, params.delayPingPong, params.delayMix);
    wall.configure(params.wall);
    reverb.set(params.reverbOn, params.reverbDecay, params.reverbSize, params.reverbPredelay, params.reverbTone, params.reverbMix);

    inGain.target = dbToGain(params.inputDb);
    outGain.target = dbToGain(params.outputDb);
    muteGain.target = params.tunerMute ? 0.0f : 1.0f;
}

void StratEngine::process(float* left, float* right, int numSamples)
{
    const float threshOpen = dbToGain(params.gateThreshDb);
    const float threshClose = threshOpen * 0.5f; // 6 dB hysteresis
    float up[4];

    if (cabState.load(std::memory_order_acquire) == 1)
    {
        fadePos = 0;
        cabState.store(2, std::memory_order_relaxed);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        if (controlCounter-- <= 0) { updateControls(); controlCounter = 32; }

        float x = 0.5f * (left[i] + right[i]);
        if (!std::isfinite(x)) x = 0;
        x *= inGain.next();
        const float ax = std::abs(x);
        inPeakHold = std::max(ax, inPeakHold * peakDecay);

        // noise gate (on the input, before the gain stages, like a pedal at the start of the chain)
        gateEnv = ax > gateEnv ? ax + gateAtt * (gateEnv - ax) : ax + gateRel * (gateEnv - ax);
        if (params.gateOn)
        {
            if (gateEnv > threshOpen) { gateState = true; gateHold = gateHoldLen; }
            else if (gateEnv < threshClose) { if (gateHold > 0) --gateHold; else gateState = false; }
        }
        else gateState = true;
        const float gTarget = gateState ? 1.0f : 0.0f;
        gateGain = gTarget + (gTarget > gateGain ? gateGainAtt : gateGainRel) * (gateGain - gTarget);
        x *= gateGain;

        // pedal, pedalboard and amp at 4x
        const bool boardActive = board.active();
        os.up(x, up);
        for (float& s : up)
        {
            if (pedal.active()) s = pedal.process(s);
            if (boardActive) s = board.process(s);
            s = amp.process(s);
        }
        float y = os.down(up);

        // cabinet
        const int a = activeConv.load(std::memory_order_relaxed);
        float c = conv[a].process(y);
        if (cabState.load(std::memory_order_relaxed) == 2)
        {
            const float n = conv[1 - a].process(y);
            const float w = (float) fadePos / (float) fadeLen;
            c = c * (1.0f - w) + n * w;
            if (++fadePos >= fadeLen)
            {
                activeConv.store(1 - a, std::memory_order_relaxed);
                cabState.store(0, std::memory_order_release);
            }
        }
        c = highCut.process(lowCut.process(c));

        // ambience
        c = trem.process(c);
        float l, r;
        chorus.process(c, l, r);
        delay.process(l, r);
        wall.process(l, r);
        reverb.process(l, r);

        const float g = outGain.next() * muteGain.next();
        l *= g; r *= g;
        if (!std::isfinite(l) || !std::isfinite(r)) { l = r = 0; reset(); }
        l = clampf(l, -4.0f, 4.0f);
        r = clampf(r, -4.0f, 4.0f);
        outPeakHold = std::max(std::max(std::abs(l), std::abs(r)), outPeakHold * peakDecay);
        left[i] = l;
        right[i] = r;
    }
    inPeak.store(inPeakHold);
    outPeak.store(outPeakHold);
    drive.store(amp.driveMeter());
    gateIsOpen.store(gateState);
}
} // namespace sa
