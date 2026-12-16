#include "MistEngine.h"
#include "Primitives.h"

#include <array>
#include <cstring>

namespace mist
{
namespace
{
constexpr int kSubBlock = 64;
constexpr int kWinTable = 1024;

float nearestInSet (float semis, const int* set, int count)
{
    float best = semis, bestDist = 1e9f;
    int oct = (int) std::floor (semis / 12.0f);
    for (int o = oct - 1; o <= oct + 1; ++o)
        for (int i = 0; i < count; ++i)
        {
            float c = (float) (o * 12 + set[i]);
            float d = std::abs (c - semis);
            if (d < bestDist) { bestDist = d; best = c; }
        }
    return best;
}

float quantizeSemis (float s, int mode)
{
    static const int octFifth[] = { 0, 7 };
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int minor[] = { 0, 2, 3, 5, 7, 8, 10 };
    static const int penta[] = { 0, 2, 4, 7, 9 };
    switch (mode)
    {
        case QuantSemitone:   return std::round (s);
        case QuantOctave:     return std::round (s / 12.0f) * 12.0f;
        case QuantOctFifth:   return nearestInSet (s, octFifth, 2);
        case QuantMajor:      return nearestInSet (s, major, 7);
        case QuantMinor:      return nearestInSet (s, minor, 7);
        case QuantPentatonic: return nearestInSet (s, penta, 5);
        default:              return s;
    }
}

double syncSeconds (int divIndex, double bpm)
{
    divIndex = std::min (numSyncDivs - 1, std::max (0, divIndex));
    bpm = std::min (999.0, std::max (20.0, bpm));
    return syncDivQuarters[divIndex] * 60.0 / bpm;
}
} // namespace

//======================================================================================================
// Cloud: granular clouds from live history or a loaded sample
//======================================================================================================
struct CloudEngine
{
    struct Grain
    {
        bool active = false, reverse = false, fromSample = false;
        double idx = 0, rate = 1;      // source read index (absolute ring index or sample index) and step
        int t = 0, len = 1;            // output samples played / total
        float invLen = 1, amp = 1, gL = 1, gR = 1, pan = 0;
        int window = 0, filterType = 0; float drive = 0, driveNorm = 1;
        Svf fL, fR;
    };

    double sr = 48000;
    Ring histL, histR;
    std::array<Grain, maxGrains> grains;
    std::vector<float> winTable[NumWindows];
    Rng rng { 0x1234567u };
    double untilNext = 0;
    double scanPhase = 0;          // sample mode scan offset, 0..1
    float lastWetL = 0, lastWetR = 0;
    std::shared_ptr<const SampleData> sample;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        histL.allocate ((int) (sr * 12.0)); histR.allocate ((int) (sr * 12.0));
        for (int w = 0; w < NumWindows; ++w)
        {
            auto& tb = winTable[w]; tb.resize (kWinTable + 2);
            for (int i = 0; i <= kWinTable + 1; ++i)
            {
                float x = std::min (1.0f, (float) i / (float) kWinTable), v = 0;
                switch (w)
                {
                    case WinHann:      v = 0.5f - 0.5f * std::cos (kTwoPi * x); break;
                    case WinGauss:     { float e = std::exp (-0.5f * 0.25f / (0.16f * 0.16f));
                                         v = (std::exp (-0.5f * (x - 0.5f) * (x - 0.5f) / (0.16f * 0.16f)) - e) / (1.0f - e); } break;
                    case WinTriangle:  v = 1.0f - std::abs (2.0f * x - 1.0f); break;
                    case WinTrapezoid: v = std::min (1.0f, std::min (x, 1.0f - x) / 0.15f); break;
                    case WinPerc:      { float a = x < 0.02f ? x / 0.02f : std::exp (-(x - 0.02f) * 5.0f);
                                         v = a * std::min (1.0f, (1.0f - x) / 0.08f); } break;
                    case WinReversePerc: { float y = 1.0f - x; float a = y < 0.02f ? y / 0.02f : std::exp (-(y - 0.02f) * 5.0f);
                                         v = a * std::min (1.0f, x / 0.08f); } break;
                    default: v = 1;
                }
                tb[(size_t) i] = std::max (0.0f, v);
            }
        }
        reset();
    }

    void reset()
    {
        histL.clear(); histR.clear();
        for (auto& g : grains) g.active = false;
        untilNext = 0; lastWetL = lastWetR = 0;
    }

    inline float win (int w, float x) const
    {
        float fi = x * (float) kWinTable; int i = (int) fi; float f = fi - (float) i;
        const auto& tb = winTable[w];
        return tb[(size_t) i] + f * (tb[(size_t) i + 1] - tb[(size_t) i]);
    }

    static inline float readSample (const std::vector<float>& v, double idx)
    {
        const int n = (int) v.size();
        double fl = std::floor (idx); int i = (int) ((int64_t) fl % n); if (i < 0) i += n;
        int j = i + 1; if (j >= n) j = 0;
        float f = (float) (idx - fl);
        return v[(size_t) i] + f * (v[(size_t) j] - v[(size_t) i]);
    }

    void spawn (const MistParams& p, bool useSample)
    {
        Grain* g = nullptr;
        for (auto& c : grains) if (! c.active) { g = &c; break; }
        if (g == nullptr) return;

        const float sizeMs = clampf (p.grainSizeMs, 5.0f, 500.0f);
        g->len = std::max (8, (int) (sizeMs * 0.001 * sr));
        g->invLen = 1.0f / (float) g->len;
        g->t = 0;

        float semis = p.pitch + p.pitchScatter * rng.bi();
        semis = quantizeSemis (clampf (semis, -36.0f, 36.0f), p.pitchQuant);
        semis += 0.01f * p.grainDetuneCents * rng.bi();
        double rate = std::pow (2.0, semis / 12.0);
        g->reverse = rng.uni() < p.reverseProb;
        g->window = std::min (NumWindows - 1, std::max (0, p.window));

        g->pan = clampf (p.stereoSpread * rng.bi(), -1.0f, 1.0f);
        const float a = (g->pan + 1.0f) * 0.25f * kPi;
        g->gL = std::cos (a) * 1.41421356f; g->gR = std::sin (a) * 1.41421356f;

        // Level normalisation: keep the cloud near unity loudness however many grains overlap.
        double interval = p.densitySync ? syncSeconds (p.densityDiv, p.bpm) : 1.0 / clampf (p.density, 0.5f, 200.0f);
        float overlap = (float) (sizeMs * 0.001 / interval);
        g->amp = 1.6f / std::sqrt (std::max (1.0f, overlap));

        g->filterType = p.grainFilter;
        if (g->filterType != GFOff)
        {
            double cut = p.grainCutoffHz * std::pow (2.0, 3.0 * p.grainFilterRand * rng.bi());
            float q = 0.6f + 9.0f * p.grainResonance * p.grainResonance;
            g->fL.set (sr, cut, q); g->fR.set (sr, cut, q); g->fL.reset(); g->fR.reset();
        }
        g->drive = 1.0f + 7.0f * p.grainDrive;
        g->driveNorm = 1.0f / std::tanh (g->drive);

        if (useSample && sample && sample->length() > 16)
        {
            const double fileLen = (double) sample->length();
            const double ratio = sample->sampleRate / sr;
            rate *= ratio;
            double centre = std::fmod (p.position + scanPhase, 1.0); if (centre < 0) centre += 1.0;
            double pos = centre * fileLen + (double) p.spray * rng.bi() * 2.0 * sample->sampleRate;
            g->idx = pos; g->rate = g->reverse ? -rate : rate; g->fromSample = true;
        }
        else
        {
            const double w0 = (double) histL.w;
            double delay = (double) p.position * liveHistorySeconds * sr + (double) p.spray * rng.uni() * 2.0 * sr;
            const double span = (double) g->len * rate;
            delay = std::min (delay, sr * 7.0);
            if (g->reverse) { g->idx = w0 - delay - 4.0; g->rate = -rate; }
            else            { g->idx = w0 - delay - std::max (0.0, span - (double) g->len) - 4.0; g->rate = rate; }
            g->fromSample = false;
        }
        g->active = true;
    }

    /** Adds the cloud into outL/outR (which must be zeroed by the caller). */
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const MistParams& p, bool active, bool freeze)
    {
        const bool useSample = p.source == 1 && sample && sample->length() > 16;
        const float fb = active ? clampf (p.feedback, 0.0f, 0.95f) : 0.0f;
        double interval = p.densitySync ? syncSeconds (p.densityDiv, p.bpm) * sr : sr / clampf (p.density, 0.5f, 200.0f);
        interval = std::max (interval, 1.0);

        if (useSample && ! freeze)
        {
            double fileSec = (double) sample->length() / sample->sampleRate;
            scanPhase += (double) p.scan * (double) n / sr / std::max (0.05, fileSec);
            scanPhase -= std::floor (scanPhase);
        }

        for (int i = 0; i < n; ++i)
        {
            // record the live history (always, so switching to Cloud has material), unless frozen
            if (! freeze)
            {
                float fl = std::tanh (lastWetL * fb), fr = std::tanh (lastWetR * fb);
                histL.push (inL[i] + fl); histR.push (inR[i] + fr);
            }
            if (! active) continue;

            if ((untilNext -= 1.0) <= 0.0)
            {
                spawn (p, useSample);
                float j = clampf (p.timingJitter, 0.0f, 1.0f);
                float u = std::max (1.0e-4f, 1.0f - rng.uni());
                untilNext += interval * ((1.0f - j) + j * -std::log (u));
                if (untilNext < 1.0) untilNext = 1.0;
            }

            float sumL = 0, sumR = 0;
            for (auto& g : grains)
            {
                if (! g.active) continue;
                const float env = win (g.window, (float) g.t * g.invLen) * g.amp;
                float l, r;
                if (g.fromSample)
                {
                    if (! sample) { g.active = false; continue; }
                    l = readSample (sample->L, g.idx); r = readSample (sample->R, g.idx);
                }
                else { l = histL.readAbs (g.idx); r = histR.readAbs (g.idx); }
                if (g.filterType != GFOff)
                {
                    float lp, bp, hp, lp2, bp2, hp2;
                    g.fL.tick (l, lp, bp, hp); g.fR.tick (r, lp2, bp2, hp2);
                    if (g.filterType == GFLowPass) { l = lp; r = lp2; }
                    else if (g.filterType == GFBandPass) { l = bp; r = bp2; }
                    else { l = hp; r = hp2; }
                }
                if (g.drive > 1.01f) { l = std::tanh (l * g.drive) * g.driveNorm; r = std::tanh (r * g.drive) * g.driveNorm; }
                // mono-sum then pan keeps grains as point sources; blend with stereo source by spread
                float m = 0.5f * (l + r);
                float spreadAmt = std::abs (g.pan);
                sumL += env * ((1.0f - spreadAmt) * l + spreadAmt * m * g.gL);
                sumR += env * ((1.0f - spreadAmt) * r + spreadAmt * m * g.gR);
                g.idx += g.rate;
                if (++g.t >= g.len) g.active = false;
            }
            outL[i] += sumL; outR[i] += sumR;
            lastWetL = sumL; lastWetR = sumR;
        }
        if (! active) lastWetL = lastWetR = 0;
    }

    int activeCount() const { int c = 0; for (auto& g : grains) c += g.active ? 1 : 0; return c; }
};

//======================================================================================================
// Echo: granular reverse / pitch echo with recycle
//======================================================================================================
struct EchoEngine
{
    struct Voice { double idx = 0, rate = 1; int t = 0, len = 1; float invLen = 1; bool live = false; };
    struct Splicer { Voice v[2]; };

    double sr = 48000;
    Ring dl[2];
    Splicer sp[2];             // main pitch voice and harmony voice; each has 2 overlapping heads (shared by both channels)
    Svf toneLp[2], toneHp[2];
    Rng rng { 0xBEEF123u };
    float fbL = 0, fbR = 0;
    Smoother recycleS, mix2S;
    float lastTone = -1;
    // visualizer: current splice read positions as delays (seconds)
    float vizDelay[4] {};

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        dl[0].allocate ((int) (sr * 8.0)); dl[1].allocate ((int) (sr * 8.0));
        recycleS.setLength (sr, 0.05); mix2S.setLength (sr, 0.05);
        reset();
    }
    void reset()
    {
        dl[0].clear(); dl[1].clear();
        for (auto& s : sp) for (int k = 0; k < 2; ++k) { s.v[k] = Voice(); }
        for (auto& f : toneLp) f.reset();
        for (auto& f : toneHp) f.reset();
        fbL = fbR = 0; recycleS.reset (0); mix2S.reset (0); lastTone = -1;
    }

    void startVoice (Voice& v, float pitchSemis, const MistParams& p, double delaySamples)
    {
        float jit = clampf (p.echoJitter, 0.0f, 1.0f);
        double lenMs = clampf (p.spliceMs, 10.0f, 500.0f) * (1.0 + 0.6 * jit * rng.bi());
        v.len = std::max (16, (int) (lenMs * 0.001 * sr));
        v.invLen = 1.0f / (float) v.len; v.t = 0;
        float cents = 50.0f * p.echoDrift * rng.bi();
        v.rate = std::pow (2.0, (pitchSemis + cents * 0.01) / 12.0);
        double d = delaySamples * (1.0 + 0.25 * jit * rng.bi());
        d = std::max (d, 8.0);
        const double w0 = (double) dl[0].w;
        const double span = v.len * v.rate;
        if (p.echoReverse) { v.idx = w0 - d; v.rate = -v.rate; }
        else               { v.idx = w0 - d - std::max (0.0, span - (double) v.len); }
        v.live = true;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const MistParams& p, bool freeze)
    {
        double delayMs = p.echoSync ? syncSeconds (p.echoDiv, p.bpm) * 1000.0 : (double) clampf (p.echoTimeMs, 10.0f, 2000.0f);
        double delaySamples = std::min (delayMs * 0.001 * sr, sr * 4.0);
        if (std::abs (p.echoTone - lastTone) > 1e-4f)
        {
            lastTone = p.echoTone;
            double lpHz = 900.0 * std::pow (20.0, (double) p.echoTone);           // 900 Hz .. 18 kHz
            double hpHz = 250.0 * std::pow (0.1, (double) p.echoTone);            // 250 Hz .. 25 Hz
            for (int c = 0; c < 2; ++c) { toneLp[c].set (sr, lpHz, 0.707f); toneHp[c].set (sr, hpHz, 0.707f); }
        }
        recycleS.set (freeze ? 1.0f : clampf (p.recycle, 0.0f, 1.0f));
        mix2S.set (clampf (p.echoPitch2Mix, 0.0f, 1.0f));
        const float spread = clampf (p.echoSpread, 0.0f, 1.0f);
        const float pitches[2] = { p.echoPitch, p.echoPitch2 };

        for (int i = 0; i < n; ++i)
        {
            const float rec = recycleS.next(), m2 = mix2S.next();
            const float inGain = freeze ? 0.0f : 1.0f;
            float fl = fbL, fr = fbR;
            float wl = inL[i] * inGain + rec * ((1.0f - spread) * fl + spread * fr);
            float wr = inR[i] * inGain + rec * ((1.0f - spread) * fr + spread * fl);
            // soft limit inside the loop so high recycle with upward pitch can bloom but never explode
            wl = wl > 1.5f || wl < -1.5f ? std::tanh (wl / 1.5f) * 1.5f : wl;
            wr = wr > 1.5f || wr < -1.5f ? std::tanh (wr / 1.5f) * 1.5f : wr;
            dl[0].push (flushDenorm (wl)); dl[1].push (flushDenorm (wr));

            float yl = 0, yr = 0;
            for (int s = 0; s < 2; ++s)
            {
                const float level = s == 0 ? 1.0f : m2;
                if (s == 1 && level < 1e-4f && ! sp[1].v[0].live) continue;
                auto& spl = sp[s];
                if (! spl.v[0].live && ! spl.v[1].live)
                {
                    startVoice (spl.v[0], pitches[s], p, delaySamples);
                    startVoice (spl.v[1], pitches[s], p, delaySamples);
                    spl.v[1].t = spl.v[1].len / 2;   // half-splice offset so the two heads crossfade
                    spl.v[1].idx += spl.v[1].rate * spl.v[1].t;
                }
                float sl = 0, sr_ = 0;
                for (auto& v : spl.v)
                {
                    float x = (float) v.t * v.invLen;
                    float env = std::sin (kPi * x); env *= env;
                    sl += env * dl[0].readAbs (v.idx); sr_ += env * dl[1].readAbs (v.idx);
                    v.idx += v.rate;
                    if (++v.t >= v.len) startVoice (v, pitches[s], p, delaySamples);
                }
                yl += level * sl; yr += level * sr_;
            }
            float tl = toneHp[0].hp (toneLp[0].lp (yl)), tr = toneHp[1].hp (toneLp[1].lp (yr));
            fbL = freeze ? yl : tl; fbR = freeze ? yr : tr;
            outL[i] += yl; outR[i] += yr;
        }
        for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k)
        {
            const auto& v = sp[s].v[k];
            vizDelay[s * 2 + k] = v.live ? (float) (((double) dl[0].w - v.idx) / sr) : -1.0f;
        }
    }
};

//======================================================================================================
// Spectral: STFT freeze, blur, shift, resonator, tilt, gate
//======================================================================================================
struct SpectralEngine
{
    static constexpr int N = fftSize, H = fftSize / 4, B = fftSize / 2 + 1;
    double sr = 48000;
    Fft fft;
    std::vector<float> window;
    std::vector<float> resMask, tiltGain;
    int maskRoot = -1, maskChord = -1; float maskSharp = -1, maskBoost = 1, tiltCur = 99;
    Rng rng { 0xC0FFEEu };

    struct Channel
    {
        std::vector<float> in, out;  // in: circular N, out: circular N accumulator
        int pos = 0;
        std::vector<float> lastPhase, synthPhase, blurMag, frozenMag, frozenOmega, frozenPhase, driftGain;
        std::vector<std::complex<float>> buf;
        std::vector<float> mag, omega, tmpMag, tmpOmega;
    } ch[2];

    int hopCount = 0;
    bool wasFrozen = false;
    float fz = 0;          // freeze crossfade 0..1
    std::array<float, spectrumBins> vizSpec {};

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        fft.init (N);
        window.resize (N);
        for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
        resMask.assign (B, 1.0f); tiltGain.assign (B, 1.0f);
        for (auto& c : ch)
        {
            c.in.assign (N, 0); c.out.assign (N, 0);
            for (auto* v : { &c.lastPhase, &c.synthPhase, &c.blurMag, &c.frozenMag, &c.frozenOmega, &c.frozenPhase, &c.mag, &c.omega, &c.tmpMag, &c.tmpOmega })
                v->assign (B, 0.0f);
            c.driftGain.assign (B, 1.0f);
            c.buf.assign (N, {});
        }
        maskRoot = maskChord = -1; tiltCur = 99;
        reset();
    }
    void reset()
    {
        for (auto& c : ch)
        {
            std::fill (c.in.begin(), c.in.end(), 0.0f); std::fill (c.out.begin(), c.out.end(), 0.0f); c.pos = 0;
            for (auto* v : { &c.lastPhase, &c.synthPhase, &c.blurMag, &c.frozenMag, &c.frozenOmega, &c.frozenPhase })
                std::fill (v->begin(), v->end(), 0.0f);
            std::fill (c.driftGain.begin(), c.driftGain.end(), 1.0f);
        }
        hopCount = 0; wasFrozen = false; fz = 0;
    }

    void updateTables (const MistParams& p)
    {
        if (p.resRoot != maskRoot || p.resChord != maskChord || std::abs (p.resSharpness - maskSharp) > 1e-4f)
        {
            maskRoot = p.resRoot; maskChord = p.resChord; maskSharp = p.resSharpness;
            static const std::vector<std::vector<int>> chords = {
                { 0 }, { 0, 12 }, { 0, 7 }, { 0, 4, 7 }, { 0, 3, 7 }, { 0, 5, 7 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 } };
            const auto& iv = chords[(size_t) std::min ((int) chords.size() - 1, std::max (0, p.resChord))];
            std::fill (resMask.begin(), resMask.end(), 0.0f);
            const double binHz = sr / N;
            const float widthBins = 0.35f + (1.0f - clampf (p.resSharpness, 0.0f, 1.0f)) * 2.5f;
            for (int note : iv)
            {
                double f0 = 440.0 * std::pow (2.0, (std::min (108, std::max (12, p.resRoot)) + note - 69) / 12.0);
                for (int h = 1; h <= 48; ++h)
                {
                    double f = f0 * h; if (f > sr * 0.47) break;
                    double b = f / binHz;
                    float w = widthBins * (1.0f + 0.02f * (float) h);
                    float hg = 1.0f / std::sqrt ((float) h);
                    int lo = std::max (0, (int) (b - 4 * w)), hi = std::min (B - 1, (int) (b + 4 * w) + 1);
                    for (int k = lo; k <= hi; ++k)
                    {
                        float d = (float) (k - b) / w;
                        resMask[(size_t) k] = std::max (resMask[(size_t) k], hg * std::exp (-0.5f * d * d));
                    }
                }
            }
            double energy = 0; for (float m : resMask) energy += (double) m * m;
            maskBoost = (float) std::min (12.0, std::sqrt ((double) B / std::max (1e-6, energy)) * 0.5);
        }
        if (std::abs (p.tilt - tiltCur) > 1e-4f)
        {
            tiltCur = p.tilt;
            const double binHz = sr / N;
            for (int k = 0; k < B; ++k)
            {
                double f = std::max (20.0, k * binHz);
                // +-6 dB per octave around 1 kHz at full tilt, limited to +-24 dB
                double db = clampf ((float) (6.0 * tiltCur * std::log2 (f / 1000.0)), -24.0f, 24.0f);
                tiltGain[(size_t) k] = (float) std::pow (10.0, db / 20.0);
            }
        }
    }

    void processFrame (const MistParams& p, bool freezeNow)
    {
        updateTables (p);
        const float hopSec = (float) H / (float) sr;
        const float expected = kTwoPi * (float) H / (float) N;
        const bool shifting = std::abs (p.specShift) > 0.01f;
        const float shiftRatio = std::pow (2.0f, p.specShift / 12.0f);
        const float blur = clampf (p.blur, 0.0f, 1.0f);
        const float tau = 4.0f * blur * blur;
        const float aBlur = tau > 1e-3f ? std::exp (-hopSec / tau) : 0.0f;
        const float res = clampf (p.resonance, 0.0f, 1.0f);
        const float gate = clampf (p.specGate, 0.0f, 1.0f);
        const float driftAmt = clampf (p.drift, 0.0f, 1.0f);

        const bool capture = freezeNow && ! wasFrozen;
        wasFrozen = freezeNow;
        const float fadeStep = hopSec / std::max (0.01f, p.freezeFadeMs * 0.001f);
        fz = clampf (fz + (freezeNow ? fadeStep : -fadeStep), 0.0f, 1.0f);

        for (int c = 0; c < 2; ++c)
        {
            auto& C = ch[(size_t) c];
            for (int i = 0; i < N; ++i)
                C.buf[(size_t) i] = { C.in[(size_t) ((C.pos + i) % N)] * window[(size_t) i], 0.0f };
            fft.transform (C.buf.data(), false);

            float maxMag = 0;
            for (int k = 0; k < B; ++k)
            {
                auto z = C.buf[(size_t) k];
                float m = std::abs (z), ph = std::arg (z);
                float d = ph - C.lastPhase[(size_t) k] - expected * (float) k;
                d -= kTwoPi * std::round (d / kTwoPi);
                C.lastPhase[(size_t) k] = ph;
                C.mag[(size_t) k] = m; C.omega[(size_t) k] = expected * (float) k + d;
                maxMag = std::max (maxMag, m);
            }
            if (gate > 0.001f && maxMag > 0)
            {
                float thr = maxMag * std::pow (10.0f, (-70.0f + 60.0f * gate) / 20.0f);
                for (int k = 0; k < B; ++k)
                {
                    float m = C.mag[(size_t) k];
                    if (m < thr) { float r = m / thr; C.mag[(size_t) k] = m * r * r; }
                }
            }
            if (shifting)
            {
                std::fill (C.tmpMag.begin(), C.tmpMag.end(), 0.0f);
                std::fill (C.tmpOmega.begin(), C.tmpOmega.end(), 0.0f);
                for (int k = 1; k < B; ++k)
                {
                    int k2 = (int) std::lround ((float) k * shiftRatio);
                    if (k2 <= 0 || k2 >= B) continue;
                    if (C.mag[(size_t) k] > C.tmpMag[(size_t) k2]) C.tmpOmega[(size_t) k2] = C.omega[(size_t) k] * shiftRatio;
                    C.tmpMag[(size_t) k2] += C.mag[(size_t) k];
                }
                std::swap (C.mag, C.tmpMag); std::swap (C.omega, C.tmpOmega);
            }
            for (int k = 0; k < B; ++k)
            {
                float& bm = C.blurMag[(size_t) k];
                bm = flushDenorm (bm * aBlur + C.mag[(size_t) k] * (1.0f - aBlur));
                C.synthPhase[(size_t) k] += C.omega[(size_t) k];
                C.synthPhase[(size_t) k] -= kTwoPi * std::floor (C.synthPhase[(size_t) k] / kTwoPi);
            }
            if (capture)
                for (int k = 0; k < B; ++k)
                {
                    C.frozenMag[(size_t) k] = C.blurMag[(size_t) k];
                    C.frozenOmega[(size_t) k] = C.omega[(size_t) k];
                    C.frozenPhase[(size_t) k] = shifting ? C.synthPhase[(size_t) k] : std::arg (C.buf[(size_t) k]);
                    C.driftGain[(size_t) k] = 1.0f;
                }

            for (int k = 0; k < B; ++k)
            {
                float phLive = shifting ? C.synthPhase[(size_t) k] : std::arg (C.buf[(size_t) k]);
                std::complex<float> live = std::polar (C.blurMag[(size_t) k], phLive);
                std::complex<float> y = live;
                if (fz > 0.0f)
                {
                    float& fp = C.frozenPhase[(size_t) k];
                    fp += C.frozenOmega[(size_t) k] + driftAmt * 0.6f * rng.bi();
                    fp -= kTwoPi * std::floor (fp / kTwoPi);
                    float& dg = C.driftGain[(size_t) k];
                    dg += (1.0f + driftAmt * 0.8f * rng.bi() - dg) * 0.08f;
                    std::complex<float> frz = std::polar (C.frozenMag[(size_t) k] * dg, fp);
                    y = live * (1.0f - fz) + frz * fz;
                }
                float g = tiltGain[(size_t) k] * ((1.0f - res) + res * resMask[(size_t) k] * maskBoost);
                y *= g;
                if (k == 0 || k == B - 1) y = { y.real(), 0.0f };
                C.buf[(size_t) k] = y;
                if (k > 0 && k < B - 1) C.buf[(size_t) (N - k)] = std::conj (y);
            }
            if (c == 0)
            {
                const double binHz = sr / N;
                for (int j = 0; j < spectrumBins; ++j)
                {
                    double f = 20.0 * std::pow (1000.0, (double) j / (spectrumBins - 1));
                    int k = std::min (B - 1, std::max (1, (int) std::lround (f / binHz)));
                    float m = std::abs (C.buf[(size_t) k]) / (float) (N / 4);
                    float db = 20.0f * std::log10 (m + 1e-7f);
                    float v = clampf ((db + 90.0f) / 90.0f, 0.0f, 1.0f);
                    vizSpec[(size_t) j] = std::max (v, vizSpec[(size_t) j] * 0.85f);
                }
            }
            fft.transform (C.buf.data(), true);
            const float olaScale = 1.0f / 1.5f;   // Hann analysis * Hann synthesis at 75% overlap sums to 1.5
            for (int i = 0; i < N; ++i)
                C.out[(size_t) ((C.pos + i) % N)] += C.buf[(size_t) i].real() * window[(size_t) i] * olaScale;
        }
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const MistParams& p, bool freeze)
    {
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c)
            {
                auto& C = ch[(size_t) c];
                C.in[(size_t) C.pos] = c == 0 ? inL[i] : inR[i];
                float y = C.out[(size_t) C.pos]; C.out[(size_t) C.pos] = 0;
                (c == 0 ? outL : outR)[i] += y;
                C.pos = (C.pos + 1) % N;
            }
            if (++hopCount >= H) { hopCount = 0; processFrame (p, freeze); }
        }
    }
};

//======================================================================================================
// Engine glue
//======================================================================================================
struct MistEngine::Impl
{
    MistEngine& owner;
    explicit Impl (MistEngine& o) : owner (o) {}

    double sr = 48000; int maxBlock = 512;
    CloudEngine cloud; EchoEngine echo; SpectralEngine spec;
    FdnReverb reverb;
    Svf lowCut[2], highCut[2];
    Ring dry[2];
    Smoother inGain, outGain, wetG, dryG, revAmt, widthS, lowCutS, highCutS;
    OnePole duckEnv;
    int curMode = Cloud, prevMode = Cloud, fadeLeft = 0, fadeLen = 1;
    bool first = true;
    std::shared_ptr<const SampleData> retired;
    std::vector<float> tmp[8];

    // visualizer
    std::array<std::atomic<float>, maxGrains> vPos, vAmp, vPan; std::array<std::atomic<bool>, maxGrains> vRev;
    std::atomic<int> vCount { 0 };
    std::array<std::atomic<float>, overviewBins> liveOv, sampOv; std::atomic<int> liveOvHead { 0 };
    std::array<std::atomic<float>, spectrumBins> specOv;
    std::atomic<int> vizSource { 0 };
    float ovPeak = 0; int ovCount = 0, ovChunk = 1, sampOvNext = 0;

    void prepare (double sampleRate, int block)
    {
        sr = sampleRate; maxBlock = std::max (1, block);
        cloud.prepare (sr); echo.prepare (sr); spec.prepare (sr); reverb.prepare (sr);
        for (auto& d : dry) d.allocate (fftSize + kSubBlock + 16);
        for (auto* s : { &inGain, &outGain, &wetG, &dryG, &revAmt, &widthS }) s->setLength (sr, 0.03);
        lowCutS.setLength (sr, 0.05); highCutS.setLength (sr, 0.05);
        duckEnv.setTime (sr, 0.1);
        for (auto& t : tmp) t.assign (kSubBlock, 0.0f);
        ovChunk = std::max (1, (int) (liveHistorySeconds * sr / overviewBins));
        for (auto& a : liveOv) a.store (0);
        for (auto& a : sampOv) a.store (0);
        for (auto& a : specOv) a.store (0);
        for (int i = 0; i < maxGrains; ++i) { vPos[(size_t) i] = 0; vAmp[(size_t) i] = 0; vPan[(size_t) i] = 0; vRev[(size_t) i] = false; }
        reset();
    }

    void reset()
    {
        cloud.reset(); echo.reset(); spec.reset(); reverb.reset();
        for (auto& f : lowCut) f.reset();
        for (auto& f : highCut) f.reset();
        for (auto& d : dry) d.clear();
        duckEnv.reset(); fadeLeft = 0; first = true;
        ovPeak = 0; ovCount = 0;
    }

    void runEngine (int mode, const float* iL, const float* iR, float* oL, float* oR, int n, const MistParams& p, bool active)
    {
        std::fill (oL, oL + n, 0.0f); std::fill (oR, oR + n, 0.0f);
        switch (mode)
        {
            case Echo:     echo.process (iL, iR, oL, oR, n, p, p.freeze); break;
            case Spectral: spec.process (iL, iR, oL, oR, n, p, p.freeze); break;
            default:       break;
        }
        (void) active;
    }

    void processSub (const float* inL, const float* inR, float* outL, float* outR, int n, const MistParams& p)
    {
        const int mode = std::min (NumModes - 1, std::max (0, p.mode));
        if (first)
        {
            first = false; curMode = prevMode = mode;
            inGain.reset (dbToGain (p.inputDb)); outGain.reset (dbToGain (p.outputDb));
            float m = clampf (p.mix, 0.0f, 1.0f);
            wetG.reset (std::sin (m * 0.5f * kPi)); dryG.reset (std::cos (m * 0.5f * kPi));
            revAmt.reset (p.reverb); widthS.reset (p.width); lowCutS.reset (p.lowCutHz); highCutS.reset (p.highCutHz);
        }
        if (mode != curMode)
        {
            prevMode = curMode; curMode = mode; fadeLen = std::max (1, (int) (sr * 0.03)); fadeLeft = fadeLen;
            if (mode == Echo) echo.reset();
            if (mode == Spectral) spec.reset();
        }

        float* xL = tmp[0].data(); float* xR = tmp[1].data();
        float* wL = tmp[2].data(); float* wR = tmp[3].data();
        float* pL = tmp[4].data(); float* pR = tmp[5].data();
        float* dL = tmp[6].data(); float* dR = tmp[7].data();

        inGain.set (dbToGain (clampf (p.inputDb, -48.0f, 24.0f)));
        float pk = 0;
        for (int i = 0; i < n; ++i)
        {
            float g = inGain.next();
            xL[i] = inL[i] * g; xR[i] = inR[i] * g;
            pk = std::max (pk, std::max (std::abs (xL[i]), std::abs (xR[i])));
        }
        owner.inPeak.store (std::max (pk, owner.inPeak.load (std::memory_order_relaxed) * 0.97f), std::memory_order_relaxed);

        // Cloud always records its history; it only renders grains when it is (or is fading from) the active mode.
        const bool cloudActive = curMode == Cloud || (fadeLeft > 0 && prevMode == Cloud);
        const bool cloudFreeze = p.freeze && curMode == Cloud;
        std::fill (wL, wL + n, 0.0f); std::fill (wR, wR + n, 0.0f);
        std::fill (pL, pL + n, 0.0f); std::fill (pR, pR + n, 0.0f);
        if (cloudActive)
        {
            float* cL = curMode == Cloud ? wL : pL; float* cR = curMode == Cloud ? wR : pR;
            cloud.process (xL, xR, cL, cR, n, p, true, cloudFreeze);
        }
        else cloud.process (xL, xR, pL, pR, n, p, false, false);
        if (curMode != Cloud) runEngine (curMode, xL, xR, wL, wR, n, p, true);
        if (fadeLeft > 0 && prevMode != Cloud) runEngine (prevMode, xL, xR, pL, pR, n, p, true);

        // dry path, delayed to match the reported latency of the active mode
        const double latNew = (double) latencyForMode (curMode), latOld = (double) latencyForMode (prevMode);
        for (int i = 0; i < n; ++i)
        {
            dry[0].push (xL[i]); dry[1].push (xR[i]);
            float a = 1.0f;
            if (fadeLeft > 0) { a = 1.0f - (float) fadeLeft / (float) fadeLen; --fadeLeft; }
            float newL = dry[0].readDelay (latNew + 1.0), newR = dry[1].readDelay (latNew + 1.0);
            if (a < 1.0f)
            {
                float oldL = dry[0].readDelay (latOld + 1.0), oldR = dry[1].readDelay (latOld + 1.0);
                float ga = std::sin (a * 0.5f * kPi), gb = std::cos (a * 0.5f * kPi);
                dL[i] = newL * ga + oldL * gb; dR[i] = newR * ga + oldR * gb;
                wL[i] = wL[i] * ga + pL[i] * gb; wR[i] = wR[i] * ga + pR[i] * gb;
            }
            else { dL[i] = newL; dR[i] = newR; }
        }

        // wet chain
        lowCutS.set (clampf (p.lowCutHz, 20.0f, 2000.0f)); highCutS.set (clampf (p.highCutHz, 500.0f, 20000.0f));
        for (int i = 0; i < n; ++i) { lowCutS.next(); highCutS.next(); }
        const bool useLow = lowCutS.cur > 21.0f, useHigh = highCutS.cur < 19900.0f;
        if (useLow)  for (auto& f : lowCut) f.set (sr, lowCutS.cur, 0.707f);
        if (useHigh) for (auto& f : highCut) f.set (sr, highCutS.cur, 0.707f);
        reverb.setParams (clampf (p.reverbSize, 0.0f, 1.0f), clampf (p.reverbDecay, 0.3f, 20.0f));
        revAmt.set (clampf (p.reverb, 0.0f, 1.0f)); widthS.set (clampf (p.width, 0.0f, 2.0f));
        float m = clampf (p.mix, 0.0f, 1.0f);
        wetG.set (std::sin (m * 0.5f * kPi)); dryG.set (std::cos (m * 0.5f * kPi));
        outGain.set (dbToGain (clampf (p.outputDb, -48.0f, 24.0f)));
        const float duck = clampf (p.duck, 0.0f, 1.0f);

        float opk = 0;
        for (int i = 0; i < n; ++i)
        {
            float l = wL[i], r = wR[i];
            if (useLow)  { l = lowCut[0].hp (l); r = lowCut[1].hp (r); }
            if (useHigh) { l = highCut[0].lp (l); r = highCut[1].lp (r); }
            float w = widthS.next(), mid = 0.5f * (l + r), side = 0.5f * (l - r) * w;
            l = mid + side; r = mid - side;
            float ra = revAmt.next();
            if (ra > 1e-4f)
            {
                float rl, rr; reverb.process (l, r, rl, rr);
                l = l * (1.0f - 0.5f * ra) + rl * ra; r = r * (1.0f - 0.5f * ra) + rr * ra;
            }
            else { float rl, rr; reverb.process (0, 0, rl, rr); l += rl * ra; r += rr * ra; }
            if (duck > 0.0f)
            {
                float e = duckEnv.process (std::max (std::abs (dL[i]), std::abs (dR[i])));
                float g = 1.0f / (1.0f + duck * 12.0f * e);
                l *= g; r *= g;
            }
            // gentle safety saturation on the wet only
            if (std::abs (l) > 0.9f) l = (l > 0 ? 1.0f : -1.0f) * (0.9f + 0.1f * std::tanh ((std::abs (l) - 0.9f) * 10.0f));
            if (std::abs (r) > 0.9f) r = (r > 0 ? 1.0f : -1.0f) * (0.9f + 0.1f * std::tanh ((std::abs (r) - 0.9f) * 10.0f));
            float og = outGain.next();
            float yl = (dL[i] * dryG.next() + l * wetG.next()) * og;
            float yr = (dR[i] * dryG.cur + r * wetG.cur) * og;
            if (! std::isfinite (yl) || ! std::isfinite (yr)) { yl = yr = 0; resetAfterNaN(); }
            outL[i] = yl; outR[i] = yr;
            opk = std::max (opk, std::max (std::abs (yl), std::abs (yr)));

            // live overview (input history, right edge = now)
            ovPeak = std::max (ovPeak, std::max (std::abs (xL[i]), std::abs (xR[i])));
            if (++ovCount >= ovChunk)
            {
                int h = liveOvHead.load (std::memory_order_relaxed);
                if (! cloudFreeze) { liveOv[(size_t) h].store (std::min (1.0f, ovPeak), std::memory_order_relaxed); liveOvHead.store ((h + 1) % overviewBins, std::memory_order_relaxed); }
                ovPeak = 0; ovCount = 0;
            }
        }
        owner.outPeak.store (std::max (opk, owner.outPeak.load (std::memory_order_relaxed) * 0.97f), std::memory_order_relaxed);
    }

    void resetAfterNaN() { cloud.reset(); echo.reset(); spec.reset(); reverb.reset(); for (auto& f : lowCut) f.reset(); for (auto& f : highCut) f.reset(); }

    void updateViz (const MistParams& p)
    {
        const bool useSample = p.source == 1 && cloud.sample && cloud.sample->length() > 16;
        vizSource.store (useSample ? 1 : 0, std::memory_order_relaxed);
        int c = 0;
        if (curMode == Cloud)
        {
            const double span = liveHistorySeconds * sr;
            for (auto& g : cloud.grains)
            {
                if (! g.active || c >= maxGrains) continue;
                float pos;
                if (g.fromSample && cloud.sample)
                {
                    double L = (double) cloud.sample->length();
                    double x = std::fmod (g.idx, L); if (x < 0) x += L; pos = (float) (x / L);
                }
                else pos = clampf ((float) (1.0 - ((double) cloud.histL.w - g.idx) / span), 0.0f, 1.0f);
                vPos[(size_t) c].store (pos, std::memory_order_relaxed);
                vAmp[(size_t) c].store (cloud.win (g.window, (float) g.t * g.invLen), std::memory_order_relaxed);
                vPan[(size_t) c].store (g.pan, std::memory_order_relaxed);
                vRev[(size_t) c].store (g.reverse, std::memory_order_relaxed);
                ++c;
            }
        }
        else if (curMode == Echo)
        {
            for (int k = 0; k < 4; ++k)
            {
                float d = echo.vizDelay[k]; if (d < 0) continue;
                vPos[(size_t) c].store (clampf (1.0f - d / (float) liveHistorySeconds, 0.0f, 1.0f), std::memory_order_relaxed);
                vAmp[(size_t) c].store (k < 2 ? 1.0f : clampf (p.echoPitch2Mix, 0.0f, 1.0f), std::memory_order_relaxed);
                vPan[(size_t) c].store ((k & 1) ? 0.3f : -0.3f, std::memory_order_relaxed);
                vRev[(size_t) c].store (p.echoReverse, std::memory_order_relaxed);
                ++c;
            }
        }
        vCount.store (c, std::memory_order_relaxed);
        owner.activeGrainsViz.store (curMode == Cloud ? cloud.activeCount() : c, std::memory_order_relaxed);
        owner.scanPosViz.store ((float) std::fmod (std::fmod ((double) p.position + cloud.scanPhase, 1.0) + 1.0, 1.0), std::memory_order_relaxed);
        for (int j = 0; j < spectrumBins; ++j) specOv[(size_t) j].store (spec.vizSpec[(size_t) j], std::memory_order_relaxed);

        // sample overview, built a few bins per block so loading never spikes the audio thread
        if (cloud.sample && sampOvNext < overviewBins)
        {
            const auto& s = *cloud.sample; const int L = s.length();
            for (int k = 0; k < 4 && sampOvNext < overviewBins; ++k, ++sampOvNext)
            {
                int a = (int) ((int64_t) sampOvNext * L / overviewBins), b = (int) ((int64_t) (sampOvNext + 1) * L / overviewBins);
                float m = 0; int step = std::max (1, (b - a) / 512);
                for (int i = a; i < b; i += step) m = std::max (m, std::max (std::abs (s.L[(size_t) i]), std::abs (s.R[(size_t) i])));
                sampOv[(size_t) sampOvNext].store (std::min (1.0f, m), std::memory_order_relaxed);
            }
        }
    }
};

MistEngine::MistEngine() : impl (std::make_unique<Impl> (*this)) {}
MistEngine::~MistEngine() = default;

void MistEngine::prepare (double sampleRate, int maxBlockSize) { impl->prepare (sampleRate, maxBlockSize); }
void MistEngine::reset() { impl->reset(); }

void MistEngine::process (const float* inL, const float* inR, float* outL, float* outR, int n, const MistParams& p)
{
    int done = 0;
    while (done < n)
    {
        int m = std::min (kSubBlock, n - done);
        impl->processSub (inL + done, inR + done, outL + done, outR + done, m, p);
        done += m;
    }
    impl->updateViz (p);
}

void MistEngine::setSample (std::shared_ptr<const SampleData> s)
{
    if (s && (s->length() < 16 || s->R.size() != s->L.size())) s = nullptr;
    impl->retired = std::move (impl->cloud.sample);
    impl->cloud.sample = std::move (s);
    impl->cloud.scanPhase = 0;
    for (auto& g : impl->cloud.grains) if (g.fromSample) g.active = false;
    for (auto& a : impl->sampOv) a.store (0, std::memory_order_relaxed);
    impl->sampOvNext = 0;
    sampleLoaded.store (impl->cloud.sample != nullptr, std::memory_order_relaxed);
}

std::shared_ptr<const SampleData> MistEngine::takeRetiredSample() { return std::move (impl->retired); }

int MistEngine::copyGrains (GrainViz* dst, int maxCount) const
{
    int c = std::min (maxCount, impl->vCount.load (std::memory_order_relaxed));
    for (int i = 0; i < c; ++i)
    {
        dst[i].pos = impl->vPos[(size_t) i].load (std::memory_order_relaxed);
        dst[i].amp = impl->vAmp[(size_t) i].load (std::memory_order_relaxed);
        dst[i].pan = impl->vPan[(size_t) i].load (std::memory_order_relaxed);
        dst[i].reverse = impl->vRev[(size_t) i].load (std::memory_order_relaxed);
    }
    return c;
}

void MistEngine::copyOverview (float* dst) const
{
    if (impl->vizSource.load (std::memory_order_relaxed) == 1)
    {
        for (int i = 0; i < overviewBins; ++i) dst[i] = impl->sampOv[(size_t) i].load (std::memory_order_relaxed);
        return;
    }
    int h = impl->liveOvHead.load (std::memory_order_relaxed);
    for (int i = 0; i < overviewBins; ++i) dst[i] = impl->liveOv[(size_t) ((h + i) % overviewBins)].load (std::memory_order_relaxed);
}

void MistEngine::copySpectrum (float* dst) const
{
    for (int i = 0; i < spectrumBins; ++i) dst[i] = impl->specOv[(size_t) i].load (std::memory_order_relaxed);
}
} // namespace mist
