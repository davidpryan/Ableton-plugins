#pragma once
// Tide Looper - input / track FX bank and the rhythm guide. JUCE-free.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tide
{
constexpr float kPi = 3.14159265358979f;

enum FxType { FxOff = 0, FxLowpass, FxHighpass, FxLoFi, FxDelay, FxPhaser, FxTremolo, FxVowel, FxReverb, FxRoll, FxBandpass, FxFlanger, FxChorus, FxDistortion, FxRingMod, FxAutoPan, FxOctave, FxCount };
inline const char* const* fxNames()
{
    static const char* n[] = { "Off", "Low-pass", "High-pass", "Lo-Fi", "Delay", "Phaser", "Tremolo", "Vowel", "Reverb", "Roll", "Band-pass", "Flanger", "Chorus", "Distortion", "Ring Mod", "Auto-Pan", "Pitch" };
    return n;
}

struct Svf // TPT state-variable filter
{
    float ic1 = 0.f, ic2 = 0.f;
    void reset() { ic1 = ic2 = 0.f; }
    // returns {lp, bp, hp}
    inline void run (float x, float g, float k, float& lp, float& bp, float& hp)
    {
        const float a1 = 1.f / (1.f + g * (g + k));
        const float hpv = (x - (g + k) * ic1 - ic2) * a1;
        const float bpv = g * hpv + ic1;
        const float lpv = g * bpv + ic2;
        ic1 = g * hpv + bpv;
        ic2 = g * bpv + lpv;
        lp = lpv; bp = bpv; hp = hpv;
    }
};

class FxUnit
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        delayLen = (int) (3.0 * sr);
        for (int c = 0; c < 2; ++c) { dly[c].assign ((size_t) delayLen, 0.f); roll[c].assign ((size_t) (1.5 * sr), 0.f); }
        const int combT[4] = { 1116, 1188, 1277, 1356 }, apT[2] = { 556, 441 };
        const double k = sr / 44100.0;
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 4; ++i) { comb[c][i].assign ((size_t) (combT[i] * k) + (size_t) c * 23, 0.f); combIdx[c][i] = 0; combLp[c][i] = 0.f; }
            for (int i = 0; i < 2; ++i) { ap[c][i].assign ((size_t) (apT[i] * k) + (size_t) c * 11, 0.f); apIdx[c][i] = 0; }
        }
        xfStep = (float) (1.0 / (0.01 * sr));
        resetState();
    }

    // call once per block
    void set (int t, float amt, float rt, double bpmNow)
    {
        pendingType = t;   // the switch itself happens in process(), after a short fade-out
        targetAmt = amt; rate = rt; bpm = bpmNow;
        if (smoothAmt < 0.f) smoothAmt = amt;
    }

    inline void process (float& l, float& r, double beat)
    {
        // changing the effect type: fade the old one out (10 ms), clear its state, fade the new one in
        if (pendingType != type)
        {
            xf -= xfStep;
            if (xf <= 0.f || type == FxOff) { xf = 0.f; type = pendingType; resetState(); }
        }
        else if (xf < 1.f) xf = std::min (1.f, xf + xfStep);
        if (type == FxOff) { return; }
        const float dryL = l, dryR = r;
        smoothAmt += (targetAmt - smoothAmt) * 0.002f;
        const float a = smoothAmt;
        switch (type)
        {
            case FxLowpass:  filt (l, r, a, true); break;
            case FxHighpass: filt (l, r, a, false); break;
            case FxLoFi:     lofi (l, r, a); break;
            case FxDelay:    delay (l, r, a); break;
            case FxPhaser:   phaser (l, r, a); break;
            case FxTremolo:  tremolo (l, r, a, beat); break;
            case FxVowel:    vowel (l, r, a); break;
            case FxReverb:   reverb (l, r, a); break;
            case FxRoll:     rollFx (l, r, a, beat); break;
            case FxBandpass: bandpass (l, r, a); break;
            case FxFlanger:  modDelay (l, r, a, true); break;
            case FxChorus:   modDelay (l, r, a, false); break;
            case FxDistortion: distortion (l, r, a); break;
            case FxRingMod:  ringmod (l, r, a); break;
            case FxAutoPan:  autopan (l, r, a, beat); break;
            case FxOctave:   pitch (l, r, a); break;
            default: break;
        }
        if (! std::isfinite (l)) l = 0.f;
        if (! std::isfinite (r)) r = 0.f;
        if (xf < 1.f) { l = dryL + (l - dryL) * xf; r = dryR + (r - dryR) * xf; }
    }

private:
    double sr = 44100.0, bpm = 120.0;
    int type = 0, pendingType = 0, delayLen = 0, wr = 0;
    float xf = 1.f, xfStep = 0.002f;
    float cA = -1.f, cRate = -1.f, cG = 0.f, cK = 0.f, cQ = 1.f, cRatio = 1.f, cHz = 0.f, cVg[3] = {}; // coefficient cache
    float targetAmt = 0.5f, smoothAmt = -1.f, rate = 0.5f;
    Svf sv[2];
    float crushHold[2] = {}, crushCnt = 0.f;
    std::vector<float> dly[2], roll[2];
    float apState[2][4] = {}, lfoPh = 0.f, pitchPh = 0.f, phFb[2] = {};
    Svf vf[2][3];
    std::vector<float> comb[2][4], ap[2][2];
    int combIdx[2][4] = {}, apIdx[2][2] = {};
    float combLp[2][4] = {};
    float dlLp[2] = {};
    int rollWrite = 0, rollRead = 0, rollLen = 1;
    double rollLastSlice = -1.0;
    bool rollHold = false;

    void resetState()
    {
        for (auto& s : sv) s.reset();
        for (auto& row : vf) for (auto& s : row) s.reset();
        for (int c = 0; c < 2; ++c)
        {
            crushHold[c] = 0.f; dlLp[c] = 0.f; phFb[c] = 0.f;
            std::fill (dly[c].begin(), dly[c].end(), 0.f);
            std::fill (roll[c].begin(), roll[c].end(), 0.f);
            for (auto& v : apState[c]) v = 0.f;
            for (int i = 0; i < 4; ++i) { std::fill (comb[c][i].begin(), comb[c][i].end(), 0.f); combLp[c][i] = 0.f; }
            for (int i = 0; i < 2; ++i) std::fill (ap[c][i].begin(), ap[c][i].end(), 0.f);
        }
        cA = cRate = -1.f;
        wr = 0; crushCnt = 0.f; lfoPh = 0.f; pitchPh = 0.f; rollHold = false; rollLastSlice = -1.0; rollWrite = 0; rollRead = 0;
    }

    // amount sweeps the cutoff, rate = resonance
    void filt (float& l, float& r, float a, bool lowpass)
    {
        if (a != cA || rate != cRate)
        {
            const float fc = lowpass ? 18000.f * std::pow (0.012f, a) : 20.f * std::pow (400.f, a);
            cG = std::tan (kPi * std::min (0.45f, fc / (float) sr)); cK = 2.f - 1.9f * rate; cA = a; cRate = rate;
        }
        const float g = cG, k = cK;
        float lp, bp, hp, lp2, bp2, hp2;
        sv[0].run (l, g, k, lp, bp, hp); sv[1].run (r, g, k, lp2, bp2, hp2);
        l = lowpass ? lp : hp; r = lowpass ? lp2 : hp2;
    }

    // amount = crush depth, rate = sample-rate reduction
    void lofi (float& l, float& r, float a)
    {
        if (a != cA) { cQ = std::pow (2.f, (float) std::max (3, (int) std::lround (16.f - 12.f * a)) - 1.f); cA = a; }
        const float q = cQ;
        const float hold = 1.f + rate * rate * 30.f * (0.3f + a);
        crushCnt += 1.f;
        if (crushCnt >= hold) { crushCnt -= hold; crushHold[0] = l; crushHold[1] = r; }
        const float cl = std::round (crushHold[0] * q) / q, cr = std::round (crushHold[1] * q) / q;
        const float mix = std::min (1.f, a * 4.f);
        l += (cl - l) * mix; r += (cr - r) * mix;
    }

    // tempo-synced ping-pong delay, amount = mix + feedback, rate = time (1/16 .. 1/2)
    void delay (float& l, float& r, float a)
    {
        static const float beats[6] = { 0.25f, 0.375f, 0.5f, 0.75f, 1.f, 2.f };
        const float b = beats[std::min (5, (int) (rate * 5.999f))];
        int d = (int) (b * 60.0 / bpm * sr);
        d = std::max (16, std::min (delayLen - 2, d));
        const int rp = ((wr - d) % delayLen + delayLen) % delayLen;
        float dl = dly[0][(size_t) rp], dr = dly[1][(size_t) rp];
        const float fb = 0.35f + 0.5f * a;
        dlLp[0] += 0.35f * (dl - dlLp[0]); dlLp[1] += 0.35f * (dr - dlLp[1]);
        dly[0][(size_t) wr] = l + dlLp[1] * fb;       // ping-pong
        dly[1][(size_t) wr] = r + dlLp[0] * fb;
        if (++wr >= delayLen) wr = 0;
        l += dlLp[0] * a * 1.1f; r += dlLp[1] * a * 1.1f;
    }

    // 4-stage phaser, rate = speed (0.05 .. 4 Hz), amount = depth / mix
    void phaser (float& l, float& r, float a)
    {
        const float hz = 0.05f + rate * rate * 4.f;
        lfoPh += hz / (float) sr; if (lfoPh >= 1.f) lfoPh -= 1.f;
        float* in[2] = { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const float ph = lfoPh + (c ? 0.12f : 0.f);
            const float m = 0.5f + 0.5f * std::sin (2.f * kPi * ph);
            const float fc = 300.f * std::pow (12.f, m);
            const float t = std::tan (kPi * std::min (0.45f, fc / (float) sr));
            const float cf = (t - 1.f) / (t + 1.f);
            float x = *in[c] + phFb[c] * 0.5f * a;
            for (int s = 0; s < 4; ++s)
            {
                const float y = cf * x + apState[c][s];
                apState[c][s] = x - cf * y;
                x = y;
            }
            phFb[c] = x;
            *in[c] = *in[c] * (1.f - 0.5f * a) + x * 0.5f * (a + 0.2f);
        }
    }

    // beat-synced tremolo / gate: rate 1/4 .. 1/32 note
    void tremolo (float& l, float& r, float a, double beat)
    {
        static const double perBeat[5] = { 1.0, 2.0, 4.0, 8.0, 3.0 };
        const double f = perBeat[std::min (4, (int) (rate * 4.999f))];
        const double ph = beat * f; const float x = (float) (ph - std::floor (ph));
        const float lfo = 0.5f + 0.5f * std::cos (2.f * kPi * x);
        const float g = 1.f - a * (1.f - lfo);
        l *= g; r *= g;
    }

    // three-band formant filter morphing between vowels; rate = vowel (a e i o u), amount = mix
    void vowel (float& l, float& r, float a)
    {
        static const float F[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 350, 1700, 2700 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        const float p = rate * 3.999f; const int i = (int) p; const float f = p - (float) i;
        float in[2] = { l, r }, out[2] = { 0.f, 0.f };
        if (rate != cRate)
        {
            for (int b = 0; b < 3; ++b) cVg[b] = std::tan (kPi * (F[i][b] + (F[i + 1][b] - F[i][b]) * f) / (float) sr);
            cRate = rate;
        }
        for (int b = 0; b < 3; ++b)
        {
            const float g = cVg[b];
            for (int c = 0; c < 2; ++c)
            {
                float lp, bp, hp; vf[c][b].run (in[c], g, 0.12f * 2.f, lp, bp, hp);
                out[c] += bp * (b == 0 ? 0.5f : b == 1 ? 0.45f : 0.3f);
            }
        }
        l = in[0] * (1.f - a) + out[0] * 2.4f * a; r = in[1] * (1.f - a) + out[1] * 2.4f * a;
    }

    // small Schroeder reverb, rate = decay, amount = mix
    void reverb (float& l, float& r, float a)
    {
        const float fb = 0.72f + 0.25f * rate, damp = 0.35f;
        float* io[2] = { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const float x = *io[c] * 0.25f; float acc = 0.f;
            for (int i = 0; i < 4; ++i)
            {
                auto& b = comb[c][i]; int& ix = combIdx[c][i];
                const float y = b[(size_t) ix];
                combLp[c][i] += damp * (y - combLp[c][i]);
                b[(size_t) ix] = x + combLp[c][i] * fb;
                if (++ix >= (int) b.size()) ix = 0;
                acc += y;
            }
            for (int i = 0; i < 2; ++i)
            {
                auto& b = ap[c][i]; int& ix = apIdx[c][i];
                const float y = b[(size_t) ix];
                const float in = acc + y * 0.5f; // allpass
                b[(size_t) ix] = in;
                acc = y - in * 0.5f;
                if (++ix >= (int) b.size()) ix = 0;
            }
            *io[c] = *io[c] * (1.f - 0.4f * a) + acc * a * 1.2f;
        }
    }

    // band-pass sweep: amount = centre frequency, rate = resonance
    void bandpass (float& l, float& r, float a)
    {
        if (a != cA || rate != cRate)
        {
            const float fc = 150.f * std::pow (40.f, a);
            cG = std::tan (kPi * std::min (0.45f, fc / (float) sr)); cK = 2.f - 1.85f * rate; cA = a; cRate = rate;
        }
        const float g = cG, k = cK;
        float lp, bp, hp, lp2, bp2, hp2;
        sv[0].run (l, g, k, lp, bp, hp); sv[1].run (r, g, k, lp2, bp2, hp2);
        l = bp * k; r = bp2 * k;
    }

    float readDly (int c, float delaySamples)
    {
        float rp = (float) wr - delaySamples; while (rp < 0.f) rp += (float) delayLen;
        const int i0 = (int) rp; const float f = rp - (float) i0; const int i1 = i0 + 1 >= delayLen ? 0 : i0 + 1;
        return dly[c][(size_t) i0] + f * (dly[c][(size_t) i1] - dly[c][(size_t) i0]);
    }

    // flanger (short, with feedback) and chorus (longer, two-voice); amount = depth/mix, rate = LFO speed
    void modDelay (float& l, float& r, float a, bool flange)
    {
        const float hz = flange ? 0.05f + rate * rate * 3.f : 0.1f + rate * rate * 2.5f;
        lfoPh += hz / (float) sr; if (lfoPh >= 1.f) lfoPh -= 1.f;
        const float baseMs = flange ? 2.5f : 14.f, depthMs = (flange ? 2.2f : 5.f) * (0.3f + a);
        float in[2] = { l, r }, out[2];
        for (int c = 0; c < 2; ++c)
        {
            const float ph = lfoPh + (c ? 0.25f : 0.f);
            const float lfo = 0.5f + 0.5f * std::sin (2.f * kPi * ph);
            const float d = (baseMs + depthMs * lfo) * 0.001f * (float) sr;
            const float w = readDly (c, d);
            dly[c][(size_t) wr] = in[c] + (flange ? w * 0.55f * a : 0.f);
            out[c] = in[c] * (flange ? 0.7f : 0.75f) + w * (flange ? 0.7f : 0.8f) * (0.3f + 0.7f * a);
        }
        if (++wr >= delayLen) wr = 0;
        l = out[0]; r = out[1];
    }

    // soft-clip drive, rate = tone (low-pass)
    void distortion (float& l, float& r, float a)
    {
        const float drive = 1.f + a * 24.f, comp = 1.f / std::sqrt (drive);
        const float cut = 0.08f + 0.9f * rate;
        float* io[2] = { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const float y = std::tanh (*io[c] * drive) * (0.55f + 0.45f * comp);
            dlLp[c] += cut * (y - dlLp[c]);
            *io[c] = dlLp[c];
        }
    }

    // ring modulator: rate = carrier 30 Hz..2 kHz, amount = mix
    void ringmod (float& l, float& r, float a)
    {
        if (rate != cRate) { cHz = 30.f * std::pow (66.f, rate); cRate = rate; }
        const float hz = cHz;
        lfoPh += hz / (float) sr; if (lfoPh >= 1.f) lfoPh -= 1.f;
        const float m = std::sin (2.f * kPi * lfoPh);
        l += (l * m - l) * a; r += (r * m - r) * a;
    }

    // beat-synced auto-pan: rate = 1/2 note .. 1/16, amount = width
    void autopan (float& l, float& r, float a, double beat)
    {
        static const double perBeat[5] = { 0.5, 1.0, 2.0, 4.0, 0.25 };
        const double f = perBeat[std::min (4, (int) (rate * 4.999f))];
        const float s = std::sin ((float) (2.0 * kPi * (beat * f - std::floor (beat * f))));
        const float pan = 0.5f + 0.5f * a * s;
        const float m = 0.5f * (l + r);
        l += (m * std::cos (pan * kPi * 0.5f) * 1.414f - l) * a; r += (m * std::sin (pan * kPi * 0.5f) * 1.414f - r) * a;
    }

    // two-tap granular pitch shifter: rate -12..+12 semitones, amount = mix
    void pitch (float& l, float& r, float a)
    {
        const float semis = (rate - 0.5f) * 24.f;
        if (rate != cRate) { cRatio = std::pow (2.f, semis / 12.f); cRate = rate; }
        const float ratio = cRatio;
        const float win = 0.06f * (float) sr;
        pitchPh += (1.f - ratio) / win; pitchPh -= std::floor (pitchPh);
        float in[2] = { l, r }, out[2];
        const float p1 = pitchPh, p2 = pitchPh + 0.5f - std::floor (pitchPh + 0.5f);
        const float g1 = 0.5f - 0.5f * std::cos (2.f * kPi * p1), g2 = 0.5f - 0.5f * std::cos (2.f * kPi * p2);
        for (int c = 0; c < 2; ++c)
        {
            dly[c][(size_t) wr] = in[c];
            out[c] = readDly (c, p1 * win + 2.f) * g1 + readDly (c, p2 * win + 2.f) * g2;
        }
        if (++wr >= delayLen) wr = 0;
        l = in[0] + (out[0] - in[0]) * a; r = in[1] + (out[1] - in[1]) * a;
    }

    // beat repeat: grabs a slice once per beat and repeats it. rate = slice size 1/4..1/32
    void rollFx (float& l, float& r, float a, double beat)
    {
        static const double slice[4] = { 0.25, 0.125, 0.0625, 0.03125 };
        const double sl = slice[std::min (3, (int) (rate * 3.999f))] * 4.0; // in beats
        const int size = (int) (roll[0].size());
        rollLen = std::max (32, std::min (size - 1, (int) (sl * 60.0 / bpm * sr)));
        const double bs = std::floor (beat); // new capture every beat
        if (bs != rollLastSlice) { rollLastSlice = bs; rollHold = false; rollWrite = 0; }
        if (! rollHold)
        {
            roll[0][(size_t) rollWrite] = l; roll[1][(size_t) rollWrite] = r;
            if (++rollWrite >= rollLen) { rollHold = true; rollRead = 0; }
        }
        else
        {
            const float wl = roll[0][(size_t) rollRead], wr2 = roll[1][(size_t) rollRead];
            if (++rollRead >= rollLen) rollRead = 0;
            l += (wl - l) * a; r += (wr2 - r) * a;
        }
    }
};

// ---------------------------------------------------------------- rhythm guide
class RhythmGuide
{
public:
    void prepare (double sampleRate) { sr = sampleRate; kick = snare = hat = click = {}; lastStep = -1; rng = 12345u; }
    static int numPatterns() { return 8; }
    static const char* patternName (int i)
    {
        static const char* n[] = { "Click", "Hats 8ths", "Four on the floor", "Boom bap", "Trap half-time", "Breakbeat", "Dub half-time", "Shuffle" };
        return n[i];
    }

    // returns mono guide sample; step detection from the beat clock
    inline float process (double beat, int pattern, double beatsPerBar, bool enabled)
    {
        const int step = (int) std::floor (beat * 4.0 + 1e-6);
        if (step != lastStep)
        {
            lastStep = step;
            if (enabled)
            {
                const int s = ((step % 16) + 16) % 16;
                const bool barStart = std::fmod (std::floor (beat + 1e-6), beatsPerBar) < 0.5 && (step % 4 == 0);
                trigger (pattern, s, step % 4 == 0, barStart);
            }
        }
        const float dt = 1.f / (float) sr;
        float o = 0.f;
        if (kick.env > 1e-4f) { kick.f = 45.f + (kick.f - 45.f) * std::exp (-dt * 28.f); kick.ph += kick.f * dt; kick.ph -= std::floor (kick.ph); o += std::sin (2.f * kPi * kick.ph) * kick.env * 0.9f; kick.env *= std::exp (-dt * 11.f); }
        if (snare.env > 1e-4f) { snare.ph += 190.f * dt; snare.ph -= std::floor (snare.ph); o += (std::sin (2.f * kPi * snare.ph) * 0.35f + noise() * 0.6f) * snare.env * 0.55f; snare.env *= std::exp (-dt * 20.f); }
        if (hat.env > 1e-4f) { const float n = noise(); hatLp += 0.35f * (n - hatLp); o += (n - hatLp) * hat.env * 0.35f; hat.env *= std::exp (-dt * hat.decay); }
        if (click.env > 1e-4f) { click.ph += click.f * dt; click.ph -= std::floor (click.ph); o += std::sin (2.f * kPi * click.ph) * click.env * 0.5f; click.env *= std::exp (-dt * 90.f); }
        return o;
    }

private:
    struct V { float env = 0.f, ph = 0.f, f = 0.f, decay = 40.f; };
    V kick, snare, hat, click;
    double sr = 44100.0; int lastStep = -1; uint32_t rng = 1; float hatLp = 0.f;
    float noise() { rng = rng * 1664525u + 1013904223u; return ((float) (rng >> 8) / 8388608.f) - 1.f; }

    void trigger (int p, int s, bool onBeat, bool barStart)
    {
        auto K = [&] { kick.env = 1.f; kick.f = 150.f; kick.ph = 0.f; };
        auto S = [&] { snare.env = 1.f; };
        auto H = [&] (float v, float d) { hat.env = v; hat.decay = d; };
        auto C = [&] (float f) { click.env = 1.f; click.f = f; click.ph = 0.f; };
        switch (p)
        {
            case 0: if (onBeat) C (barStart ? 1760.f : 1100.f); break;
            case 1: if (onBeat) C (barStart ? 1760.f : 1100.f); if (s % 2 == 0) H (s % 4 == 0 ? 0.8f : 0.5f, 45.f); break;
            case 2: if (s % 4 == 0) K(); if (s % 4 == 2) H (0.8f, 25.f); if (s == 4 || s == 12) S(); break;
            case 3: if (s == 0 || s == 10) K(); if (s == 4 || s == 12) S(); if (s % 2 == 0) H (0.5f, 45.f); break;
            case 4: if (s == 0 || s == 7 || s == 10) K(); if (s == 8) S(); H (s % 4 == 0 ? 0.7f : 0.4f, 60.f); break;
            case 5: if (s == 0 || s == 6 || s == 10) K(); if (s == 4 || s == 12 || s == 15) S(); if (s % 2 == 0) H (0.55f, 40.f); break;
            case 6: if (s == 0) K(); if (s == 8) S(); if (s == 6 || s == 14) H (0.7f, 18.f); break;
            default: if (s == 0 || s == 8) K(); if (s == 4 || s == 12) S(); if (s % 3 != 1 && s % 2 == 0) H (0.5f, 45.f); break;
        }
    }
};
} // namespace tide
