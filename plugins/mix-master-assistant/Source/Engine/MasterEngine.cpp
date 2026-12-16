#include "MasterEngine.h"

namespace mma
{
EngineParams EngineParams::fromValues(const float* v)
{
    EngineParams p;
    p.inputDb = v[P_INPUT];
    p.outputDb = v[P_OUTPUT];

    p.res.on = v[P_RES_ON] > 0.5f;
    p.res.depth = v[P_RES_DEPTH] / 100.0f;
    p.res.sharpness = v[P_RES_SHARP] / 100.0f;
    p.res.selectivity = v[P_RES_SELECT] / 100.0f;
    p.res.attackMs = v[P_RES_ATTACK];
    p.res.releaseMs = v[P_RES_RELEASE];
    p.res.loHz = v[P_RES_LO];
    p.res.hiHz = v[P_RES_HI];
    p.res.mode = std::clamp((int) std::lround(v[P_RES_MODE]), 0, 3);
    p.res.delta = v[P_RES_DELTA] > 0.5f;
    p.res.mix = v[P_RES_MIX] / 100.0f;

    p.aeq.on = v[P_AEQ_ON] > 0.5f;
    p.aeq.recover = v[P_AEQ_RECOVER] / 100.0f;
    p.aeq.tame = v[P_AEQ_TAME] / 100.0f;
    p.aeq.bias = v[P_AEQ_BIAS] / 100.0f;
    p.aeq.brighten = v[P_AEQ_BRIGHTEN] / 100.0f;
    p.aeq.loHz = v[P_AEQ_LO];
    p.aeq.hiHz = v[P_AEQ_HI];
    p.aeq.speedS = v[P_AEQ_SPEED];

    p.eq.on = v[P_EQ_ON] > 0.5f;
    p.eq.hpHz = v[P_EQ_HP];
    p.eq.lpHz = v[P_EQ_LP];
    for (int b = 0; b < kEqBands; ++b)
    {
        p.eq.freq[b] = v[eqParam(b, EQ_FREQ)];
        p.eq.gain[b] = v[eqParam(b, EQ_GAIN)];
        p.eq.q[b] = v[eqParam(b, EQ_Q)];
    }

    p.mb.mbOn = v[P_MB_ON] > 0.5f;
    p.mb.imgOn = v[P_IMG_ON] > 0.5f;
    p.mb.xover[0] = v[P_MB_X1]; p.mb.xover[1] = v[P_MB_X2]; p.mb.xover[2] = v[P_MB_X3];
    p.mb.attackMs = v[P_MB_ATTACK];
    p.mb.releaseMs = v[P_MB_RELEASE];
    p.mb.mix = v[P_MB_MIX] / 100.0f;
    for (int b = 0; b < kMbBands; ++b)
    {
        p.mb.thresh[b] = v[mbParam(b, MB_THRESH)];
        p.mb.ratio[b] = v[mbParam(b, MB_RATIO)];
        p.mb.gainDb[b] = v[mbParam(b, MB_GAIN)];
        p.mb.width[b] = v[mbParam(b, MB_WIDTH)] / 100.0f;
    }

    p.lim.limiterOn = v[P_LIM_ON] > 0.5f;
    p.lim.gainDb = p.lim.limiterOn ? v[P_LIM_GAIN] : 0.0f;
    p.lim.ceilingDb = v[P_LIM_CEILING];
    p.lim.releaseMs = v[P_LIM_RELEASE];
    p.lim.style = std::clamp((int) std::lround(v[P_LIM_STYLE]), 0, 7);
    p.lim.lookaheadMs = 2.0f;
    p.lim.autoRelease = true;
    p.lim.oversample = 4;
    p.lim.truePeak = true;
    const int d = (int) std::lround(v[P_LIM_DITHER]);
    p.lim.ditherBits = d == DITHER_24 ? 24 : d == DITHER_16 ? 16 : 0;
    return p;
}

void MasterEngine::prepare(double sampleRate, int block)
{
    fs = sampleRate;
    maxBlock = std::max(16, block);
    right.assign((size_t) maxBlock, 0.0f);
    res.prepare(fs);
    aeq.prepare(fs);
    eq.prepare(fs);
    mb.prepare(fs);
    lim.prepare(fs);
    outLoud.prepare(fs);
    inLoud.prepare(fs);
    analyzer.prepare(fs);
    inG = dbToGain(params.inputDb);
    outG = dbToGain(params.outputDb);
    reset();
}

void MasterEngine::reset()
{
    res.reset(); aeq.reset(); eq.reset(); mb.reset(); lim.reset();
    outLoud.reset(); inLoud.reset();
    corrLR = corrLL = corrRR = 0;
}

void MasterEngine::process(float* l, float* r, int n)
{
    while (n > maxBlock)
    {
        process(l, r, maxBlock);
        const bool same = r == l;
        l += maxBlock;
        r = same ? l : r + maxBlock;
        n -= maxBlock;
    }
    if (n <= 0) return;
    const bool monoIo = r == l;
    float* R = monoIo ? right.data() : r;
    if (monoIo) std::copy(l, l + n, R);

    if (resetMetersRequested.exchange(false)) { outLoud.reset(); inLoud.reset(); }

    // input gain (smoothed)
    const float inT = dbToGain(params.inputDb);
    const float ia = (float) std::exp(-1.0 / (0.02 * fs));
    for (int i = 0; i < n; ++i) { inG = inT + ia * (inG - inT); l[i] *= inG; R[i] *= inG; }
    inLoud.process(l, R, n);
    inShort = inLoud.shortTerm(); inIntegrated = inLoud.integrated();

    // Learn
    int ls = learn.load();
    if (ls == L_StartRequested) { analyzer.start(); learn.store(L_Running); ls = L_Running; }
    if (ls == L_Running) { analyzer.push(l, R, n); learnSecs = analyzer.seconds(); }
    else if (ls == L_StopRequested) { learned = analyzer.finish(); learn.store(L_Done); }

    res.process(l, R, n, params.res);
    aeq.process(l, R, n, params.aeq);
    eq.process(l, R, n, params.eq);
    mb.process(l, R, n, params.mb);
    lim.process(l, R, n, params.lim, !params.lim.limiterOn && params.lim.ditherBits == 0);
    limiterGr = lim.blockGrDb();

    const float outT = dbToGain(params.outputDb);
    bool bad = false;
    for (int i = 0; i < n; ++i)
    {
        outG = outT + ia * (outG - outT);
        l[i] *= outG; R[i] *= outG;
        if (!isFiniteBits(l[i]) || !isFiniteBits(R[i])) bad = true;
        corrLR += 0.0005 * ((double) l[i] * R[i] - corrLR);
        corrLL += 0.0005 * ((double) l[i] * l[i] - corrLL);
        corrRR += 0.0005 * ((double) R[i] * R[i] - corrRR);
    }
    if (bad)
    {
        std::fill(l, l + n, 0.0f); std::fill(R, R + n, 0.0f);
        reset();
    }
    outLoud.process(l, R, n);
    outMomentary = outLoud.momentary(); outShort = outLoud.shortTerm(); outIntegrated = outLoud.integrated();
    outTruePeak = outLoud.truePeakDb(); outRange = outLoud.range();
    correlation = (corrLL > 1e-10 && corrRR > 1e-10) ? (float) (corrLR / std::sqrt(corrLL * corrRR)) : 1.0f;
    if (monoIo) for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + R[i]);
}
} // namespace mma
