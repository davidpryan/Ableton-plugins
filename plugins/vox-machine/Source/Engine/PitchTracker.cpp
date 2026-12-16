// Shared with Ghost Voice (plugins/ghost-voice/Source/dsp), namespace renamed to vm::dsp.
#include "PitchTracker.h"
#include <algorithm>
#include <cmath>

namespace vm::dsp
{
void PitchTracker::prepare (double sampleRate, float minHzGlobal, float maxHzGlobal)
{
    sr = sampleRate;
    maxLag = (int) std::ceil (sr / minHzGlobal) + 2;
    win = maxLag;                       // integration window = longest period
    frameLen = win + maxLag;

    int order = 1;
    while ((1 << order) < frameLen + 1) ++order;
    fft.init (order);

    bufA.assign ((size_t) fft.size(), {});
    bufB.assign ((size_t) fft.size(), {});
    cmndf.assign ((size_t) maxLag + 2, 1.0f);
    prefixEnergy.assign ((size_t) frameLen + 1, 0.0f);

    setRange (minHzGlobal, maxHzGlobal);
    reset();
}

void PitchTracker::reset()
{
    prevPeriod = 0.0f;
    prevVoiced = false;
    historyCount = 0;
}

void PitchTracker::setRange (float minHz, float maxHz)
{
    tauMax = std::min (maxLag - 1, (int) std::ceil (sr / std::max (minHz, 1.0f)));
    tauMin = std::max (2, (int) std::floor (sr / std::max (maxHz, minHz + 1.0f)));
}

void PitchTracker::setSensitivity (float s)
{
    s = std::clamp (s, 0.0f, 1.0f);
    yinThreshold = 0.08f + 0.17f * s;
    voicedThreshold = 0.20f + 0.30f * s;
    gate = std::pow (10.0f, (-40.0f - 25.0f * s) / 20.0f);
}

PitchTracker::Result PitchTracker::analyze (const float* frame)
{
    Result res;
    const int N = fft.size();

    // Remove DC and measure level
    double mean = 0.0;
    for (int i = 0; i < frameLen; ++i) mean += frame[i];
    mean /= frameLen;

    double energy = 0.0;
    prefixEnergy[0] = 0.0f;
    double acc = 0.0;
    for (int i = 0; i < frameLen; ++i)
    {
        float v = frame[i] - (float) mean;
        bufB[(size_t) i] = { v, 0.0f };
        bufA[(size_t) i] = { i < win ? v : 0.0f, 0.0f };
        acc += (double) v * v;
        prefixEnergy[(size_t) i + 1] = (float) acc;
        if (i < win) energy += (double) v * v;
    }
    for (int i = frameLen; i < N; ++i) { bufA[(size_t) i] = {}; bufB[(size_t) i] = {}; }

    res.rms = (float) std::sqrt (energy / win);
    if (res.rms < gate)
    {
        prevVoiced = false;
        historyCount = 0;
        return res;
    }

    // r(tau) = sum_j a[j] b[j + tau]  ->  IFFT(conj(A) * B)
    fft.perform (bufA.data(), false);
    fft.perform (bufB.data(), false);
    for (int i = 0; i < N; ++i)
        bufA[(size_t) i] = std::conj (bufA[(size_t) i]) * bufB[(size_t) i];
    fft.perform (bufA.data(), true);
    const float invN = 1.0f / (float) N;

    const float e0 = prefixEnergy[(size_t) win];
    cmndf[0] = 1.0f;
    double running = 0.0;
    for (int tau = 1; tau <= tauMax + 1 && tau < maxLag; ++tau)
    {
        float r = bufA[(size_t) tau].real() * invN;
        float et = prefixEnergy[(size_t) (tau + win)] - prefixEnergy[(size_t) tau];
        float d = std::max (0.0f, e0 + et - 2.0f * r);
        running += d;
        cmndf[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;
    }

    // Collect local minima as candidates
    struct Cand { float tau, value; };
    Cand cands[64];
    int numCands = 0;
    const int hi = std::min (tauMax, maxLag - 2);
    for (int tau = std::max (tauMin, 2); tau <= hi && numCands < 64; ++tau)
    {
        float c = cmndf[(size_t) tau];
        if (c < cmndf[(size_t) tau - 1] && c <= cmndf[(size_t) tau + 1] && c < 0.6f)
        {
            // Parabolic interpolation
            float a = cmndf[(size_t) tau - 1], b = c, cc = cmndf[(size_t) tau + 1];
            float denom = a - 2.0f * b + cc;
            float shift = std::abs (denom) > 1e-9f ? 0.5f * (a - cc) / denom : 0.0f;
            shift = std::clamp (shift, -0.5f, 0.5f);
            cands[numCands++] = { (float) tau + shift, b - 0.25f * (a - cc) * shift };
        }
    }

    if (numCands == 0)
    {
        prevVoiced = false;
        historyCount = 0;
        return res;
    }

    int globalBest = 0;
    for (int i = 1; i < numCands; ++i)
        if (cands[i].value < cands[globalBest].value) globalBest = i;

    // YIN absolute threshold: first dip under the threshold (avoids sub-octave errors)
    int chosen = globalBest;
    for (int i = 0; i < numCands; ++i)
        if (cands[i].value < yinThreshold) { chosen = i; break; }

    // pYIN-style continuity: prefer a near-equal candidate close to the previous period
    if (prevVoiced && prevPeriod > 0.0f)
    {
        float chosenDist = std::abs (std::log2 (cands[chosen].tau / prevPeriod));
        if (chosenDist > 0.25f)
        {
            int bestCont = -1;
            float bestDist = 0.25f;
            for (int i = 0; i < numCands; ++i)
            {
                float dist = std::abs (std::log2 (cands[i].tau / prevPeriod));
                if (dist < bestDist && cands[i].value < cands[chosen].value + 0.1f)
                {
                    bestDist = dist;
                    bestCont = i;
                }
            }
            if (bestCont >= 0) chosen = bestCont;
        }
    }

    const float thr = prevVoiced ? voicedThreshold + 0.1f : voicedThreshold;
    res.clarity = 1.0f - std::clamp (cands[chosen].value, 0.0f, 1.0f);
    res.voiced = cands[chosen].value < thr;

    if (! res.voiced)
    {
        prevVoiced = false;
        historyCount = 0;
        return res;
    }

    // Median-of-3 smoothing on the period while voiced
    float p = cands[chosen].tau;
    history[0] = history[1];
    history[1] = history[2];
    history[2] = p;
    historyCount = std::min (historyCount + 1, 3);
    if (historyCount == 3)
    {
        float a = history[0], b = history[1], c = history[2];
        float med = std::max (std::min (a, b), std::min (std::max (a, b), c));
        // Only use the median to reject single-frame outliers; keep fresh value for real moves
        if (std::abs (std::log2 (p / med)) > 0.08f && std::abs (std::log2 (b / med)) < 0.02f)
            p = med;
    }

    res.period = p;
    prevPeriod = p;
    prevVoiced = true;
    return res;
}
} // namespace vm::dsp
