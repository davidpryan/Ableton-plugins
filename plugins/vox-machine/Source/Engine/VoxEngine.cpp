#include "VoxEngine.h"
#include "Scales.h"

namespace vm
{
using namespace dsp;

void VoxEngine::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    (void) maxBlockSize; // processing is chunked internally, so buffers are a fixed size
    for (auto* v : { &mono, &carL, &carR, &level, &wetL, &wetR, &auxL, &auxR, &sib })
        v->assign ((size_t) kChunk, 0.0f);

    synth.prepare (sr);
    whitener.prepare (sr);
    vocoder.prepare (sr);
    talkbox.prepare (sr);
    vowels.prepare (sr);
    ensemble.prepare (sr);
    for (auto& d : dc) d.prepare (sr);
    for (auto& h : sibHp) h.highPass (sr, 4800.0f, 0.707f);

    tracker.prepare (sr, 65.0f, 1000.0f);
    tracker.setRange (70.0f, 900.0f);
    tracker.setSensitivity (0.5f);
    trackRing.assign ((size_t) tracker.getFrameLength(), 0.0f);
    trackFrame.assign ((size_t) tracker.getFrameLength(), 0.0f);
    trackHop = std::max (64, (int) std::lround (0.005 * sr));

    rmsCoef = onePoleCoef (12.0f, sr);
    slowCoef = onePoleCoef (120.0f, sr);
    presCoef = onePoleCoef (40.0f, sr / kChunk);
    levelCoef = onePoleCoef (2.0f, sr);

    lastMode = lastCarrier = -1;
    setParams (params);
    reset();
}

void VoxEngine::reset()
{
    synth.reset();
    whitener.reset();
    vocoder.reset();
    talkbox.reset();
    vowels.reset();
    ensemble.reset();
    tracker.reset();
    for (auto& d : dc) d.reset();
    for (auto& h : sibHp) h.reset();
    std::fill (trackRing.begin(), trackRing.end(), 0.0f);
    trackPos = 0;
    trackCountdown = 0;
    unvoicedRun = 0;
    followGate = false;
    followNote = -1000;
    voiceRms = voiceRmsSlow = presence = levelSmooth = scPresence = 0;
    outGain = outGainTarget;
    outPeak = 0;
    tracked.store (0.0f);
}

void VoxEngine::setParams (const ParamValues& p)
{
    params = p;
    const int carrier = (int) p[P_Carrier];
    if (carrier != lastCarrier)
    {
        synth.allNotesOff();
        followGate = false;
        followNote = -1000;
        lastCarrier = carrier;
    }
    lastMode = (int) p[P_Mode];

    CarrierSettings cs;
    cs.wave = (int) p[P_Wave];
    cs.unison = (int) std::lround (p[P_Voices]);
    cs.detuneCents = p[P_Detune];
    cs.octave = (int) std::lround (p[P_Octave]);
    cs.glideMs = p[P_Glide];
    cs.attackMs = p[P_Attack];
    cs.releaseMs = p[P_Release];
    cs.noise = p[P_Noise];
    cs.stack = (int) p[P_Stack];
    cs.stackLevel = p[P_StackLevel];
    cs.vibrato = p[P_Vibrato];
    cs.width = 1.0f; // stereo width is applied after the voicing engine
    synth.setSettings (cs);

    VocoderSettings vs;
    vs.bands = (int) std::lround (p[P_Bands]);
    vs.formantSemis = p[P_Formant];
    vs.envAttackMs = p[P_EnvAttack];
    vs.envReleaseMs = p[P_EnvRelease];
    vs.emphasis = p[P_Emphasis];
    vs.bandWidth = p[P_BandWidth];
    vs.freeze = p[P_Freeze] > 0.5f;
    vocoder.setSettings (vs);

    TalkboxSettings ts;
    ts.formantSemis = p[P_Formant];
    ts.freeze = vs.freeze;
    talkbox.setSettings (ts);

    vowels.set (p[P_Vowel], p[P_Formant]);
    outGainTarget = dbToGain (p[P_Output]);
}

void VoxEngine::noteOn (int note, float velocity01)
{
    if ((int) params[P_Carrier] == CarrierMidi) synth.noteOn (note, velocity01);
}
void VoxEngine::noteOff (int note)
{
    if ((int) params[P_Carrier] == CarrierMidi) synth.noteOff (note);
}
void VoxEngine::allNotesOff()
{
    synth.allNotesOff();
}

int VoxEngine::heldNotes (int* out, int maxOut) const
{
    const int c = std::min (maxOut, heldCount.load (std::memory_order_relaxed));
    for (int i = 0; i < c; ++i) out[i] = held[(size_t) i].load (std::memory_order_relaxed);
    return c;
}

void VoxEngine::process (const float* inL, const float* inR, const float* scL, const float* scR,
                         float* outL, float* outR, int numSamples)
{
    int done = 0;
    while (done < numSamples)
    {
        const int n = std::min (kChunk, numSamples - done);
        processChunk (inL + done, inR + done, scL ? scL + done : nullptr, scR ? scR + done : nullptr,
                      outL + done, outR + done, n);
        done += n;
    }
}

void VoxEngine::runFollow (const float* in, int n)
{
    const int frameLen = (int) trackRing.size();
    for (int i = 0; i < n; ++i)
    {
        trackRing[(size_t) trackPos] = in[i];
        if (++trackPos >= frameLen) trackPos = 0;
        if (--trackCountdown > 0) continue;
        trackCountdown = trackHop;

        for (int j = 0; j < frameLen; ++j) trackFrame[(size_t) j] = trackRing[(size_t) ((trackPos + j) % frameLen)];
        const auto res = tracker.analyze (trackFrame.data());
        const bool voiced = res.voiced && res.period > 0.0f && res.rms > 0.002f;
        if (voiced)
        {
            unvoicedRun = 0;
            const float midi = hzToMidi ((float) sr / res.period);
            tracked.store (midi, std::memory_order_relaxed);
            const int key = (int) params[P_Key];
            const auto& scale = scaleTable()[(size_t) std::max (0, std::min (10, (int) params[P_Scale]))];
            // snap to the scale, holding the current note until the voice clearly moves away
            int snapped = (int) quantizeToScale (midi, key, scale);
            if (followNote > -100 && snapped != followNote && std::fabs (midi - (float) followNote) < 0.75f)
                snapped = followNote;
            followNote = snapped;

            float notes[6];
            int count = 0;
            const int chord = (int) params[P_Chord];
            if (scale.numNotes == 12)
            {
                static const int semis[6][5] = { { 0 }, { 0, 12 }, { 0, 7 }, { 0, 4, 7 }, { 0, 4, 7, 10 }, { 0, 4, 7, 10, 14 } };
                static const int counts[6] = { 1, 2, 2, 3, 4, 5 };
                for (int c = 0; c < counts[chord]; ++c) notes[count++] = (float) (snapped + semis[chord][c]);
            }
            else
            {
                static const int degs[6][5] = { { 0 }, { 0 }, { 0, 4 }, { 0, 2, 4 }, { 0, 2, 4, 6 }, { 0, 2, 4, 6, 8 } };
                static const int counts[6] = { 1, 1, 2, 3, 4, 5 };
                const int d0 = nearestDegree ((float) snapped, key, scale);
                for (int c = 0; c < counts[chord]; ++c) notes[count++] = (float) degreeToMidi (d0 + degs[chord][c], key, scale);
                if (chord == 1) notes[count++] = (float) (snapped + 12);
            }
            followGate = true;
            synth.setFollow (notes, count, true);
        }
        else
        {
            unvoicedRun += trackHop;
            if (followGate && unvoicedRun > (int) (0.09 * sr))
            {
                followGate = false;
                synth.setFollow (nullptr, 0, false);
                tracked.store (0.0f, std::memory_order_relaxed);
            }
        }
    }
}

void VoxEngine::processChunk (const float* inL, const float* inR, const float* scL, const float* scR,
                              float* outL, float* outR, int n)
{
    const int mode = (int) params[P_Mode];
    const int carrier = (int) params[P_Carrier];

    float voicePeak = 0;
    for (int i = 0; i < n; ++i)
    {
        const float m = 0.5f * (inL[i] + inR[i]);
        mono[(size_t) i] = m;
        const float p = m * m;
        voiceRms = p + (voiceRms - p) * rmsCoef;
        voiceRmsSlow = p + (voiceRmsSlow - p) * slowCoef;
        voicePeak = std::max (voicePeak, std::fabs (m));
    }
    voiceRms = flushDenorm (voiceRms);
    voiceRmsSlow = flushDenorm (voiceRmsSlow);
    {
        const float db = gainToDb (std::sqrt (voiceRms));
        const float target = clampf ((db + 54.0f) / 16.0f, 0.0f, 1.0f);
        presence = target + (presence - target) * presCoef;
    }

    // ---- carrier
    std::fill (carL.begin(), carL.begin() + n, 0.0f);
    std::fill (carR.begin(), carR.begin() + n, 0.0f);
    if (carrier == CarrierSidechain)
    {
        float e = 0;
        if (scL != nullptr)
            for (int i = 0; i < n; ++i)
            {
                carL[(size_t) i] = scL[i];
                carR[(size_t) i] = scR ? scR[i] : scL[i];
                e += carL[(size_t) i] * carL[(size_t) i] + carR[(size_t) i] * carR[(size_t) i];
            }
        const float db = gainToDb (std::sqrt (e / (2.0f * (float) n) + 1.0e-20f));
        const float target = clampf ((db + 66.0f) / 18.0f, 0.0f, 1.0f);
        for (int i = 0; i < n; ++i)
        {
            scPresence = target + (scPresence - target) * levelCoef;
            level[(size_t) i] = scPresence;
        }
    }
    else
    {
        if (carrier == CarrierFollow) runFollow (mono.data(), n);
        synth.render (carL.data(), carR.data(), level.data(), n);
    }
    float carPeak = 0;
    for (int i = 0; i < n; ++i) carPeak = std::max (carPeak, level[(size_t) i]);

    whitener.process (carL.data(), carR.data(), n);

    // ---- voicing engine
    if (mode == ModeVocoder)
        vocoder.process (mono.data(), carL.data(), carR.data(), wetL.data(), wetR.data(), n);
    else
    {
        talkbox.process (mono.data(), carL.data(), carR.data(), wetL.data(), wetR.data(), n);
        if (mode == ModeChoir)
        {
            vowels.process (carL.data(), carR.data(), auxL.data(), auxR.data(), n);
            const float vmix = params[P_VowelMix];
            const bool hold = params[P_Hold] > 0.5f;
            const float amt = vmix + (hold ? (1.0f - presence) * (1.0f - vmix) : 0.0f);
            const float vlev = presence * std::sqrt (voiceRmsSlow) * 1.4f + (hold ? (1.0f - presence) * 0.14f : 0.0f);
            for (int i = 0; i < n; ++i)
            {
                wetL[(size_t) i] = wetL[(size_t) i] * (1.0f - amt) + auxL[(size_t) i] * amt * vlev;
                wetR[(size_t) i] = wetR[(size_t) i] * (1.0f - amt) + auxR[(size_t) i] * amt * vlev;
            }
        }
    }

    // the carrier was normalised for analysis: put its envelope back
    for (int i = 0; i < n; ++i)
    {
        const float l = level[(size_t) i];
        levelSmooth = l + (levelSmooth - l) * levelCoef;
        wetL[(size_t) i] = dc[0].process (wetL[(size_t) i] * levelSmooth);
        wetR[(size_t) i] = dc[1].process (wetR[(size_t) i] * levelSmooth);
        sib[(size_t) i] = levelSmooth;
    }

    ensemble.process (wetL.data(), wetR.data(), n, params[P_Ensemble]);

    // ---- width, sibilance, dry, output
    const float side = clampf (params[P_Width], 0.0f, 1.0f) * 2.0f;
    const float sibAmt = params[P_Sibilance] * 1.4f;
    const float dry = params[P_Dry];
    const float gStep = (outGainTarget - outGain) / (float) n;
    float peak = 0;
    bool bad = false;
    for (int i = 0; i < n; ++i)
    {
        const float mid = 0.5f * (wetL[(size_t) i] + wetR[(size_t) i]);
        const float sd = 0.5f * (wetL[(size_t) i] - wetR[(size_t) i]) * side;
        const float s = sibHp[1].process (sibHp[0].process (mono[(size_t) i])) * sibAmt * std::min (1.0f, sib[(size_t) i] * 4.0f);
        outGain += gStep;
        float l = (mid + sd + s + inL[i] * dry) * outGain;
        float r = (mid - sd + s + inR[i] * dry) * outGain;
        if (! isFinite (l) || ! isFinite (r)) { bad = true; l = r = 0; }
        // transparent below 0 dBFS, soft above (output safety net)
        auto soft = [] (float x) { const float a = std::fabs (x); return a <= 1.0f ? x : std::copysign (1.0f + 0.5f * std::tanh (2.0f * (a - 1.0f)), x); };
        l = soft (l);
        r = soft (r);
        outL[i] = l;
        outR[i] = r;
        peak = std::max (peak, std::max (std::fabs (l), std::fabs (r)));
    }
    if (bad)
    {
        reset();
        for (int i = 0; i < n; ++i) outL[i] = outR[i] = 0;
    }

    // ---- telemetry
    outPeak = std::max (peak, outPeak * 0.92f);
    outMeter.store (outPeak, std::memory_order_relaxed);
    voiceMeter.store (std::max (voicePeak, voiceMeter.load (std::memory_order_relaxed) * 0.92f), std::memory_order_relaxed);
    carrierMeter.store (carPeak, std::memory_order_relaxed);
    if (carrier != CarrierFollow) tracked.store (0.0f, std::memory_order_relaxed);
    int notes[8];
    const int c = carrier == CarrierSidechain ? 0 : synth.soundingNotes (notes, 8);
    for (int i = 0; i < c; ++i) held[(size_t) i].store (notes[i], std::memory_order_relaxed);
    heldCount.store (c, std::memory_order_relaxed);
    updateDisplay();
}

void VoxEngine::updateDisplay()
{
    if ((int) params[P_Mode] == ModeVocoder)
    {
        const int nb = vocoder.getNumBands();
        for (int i = 0; i < nb; ++i)
        {
            display[(size_t) i].store (vocoder.getBandEnvelope (i), std::memory_order_relaxed);
            displayHz[(size_t) i].store (vocoder.getBandHz (i), std::memory_order_relaxed);
        }
        displayCount.store (nb, std::memory_order_relaxed);
    }
    else
    {
        for (int i = 0; i < Talkbox::kEnvPoints; ++i)
        {
            // spectral envelope magnitude, scaled to read like a band level
            display[(size_t) i].store (talkbox.getEnvelope (i) * 0.12f, std::memory_order_relaxed);
            displayHz[(size_t) i].store (Talkbox::envelopeHz (i), std::memory_order_relaxed);
        }
        displayCount.store (Talkbox::kEnvPoints, std::memory_order_relaxed);
    }
}
} // namespace vm
