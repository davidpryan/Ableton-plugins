#pragma once
// JUCE-free engine for Break Sampler: sample model, slicing, demo break, slice voice, step-pattern helpers.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace bsm
{
constexpr int kMaxSlices = 32;
constexpr int kSteps = 16;
constexpr int kBaseNote = 36;                 // slice 0 = C1 (Ableton naming, C3 = 60)
constexpr double kMaxSeconds = 30.0;
constexpr float kPi = 3.14159265358979f;

struct Sample
{
    std::vector<float> ch[2];
    std::vector<float> mono;
    int numCh = 1;
    double sr = 44100.0;
    std::string name;
    bool isDemo = false;
    int size() const { return (int) ch[0].size(); }
    const float* chan (int c) const { return ch[c < numCh ? c : 0].data(); }
    void buildMono()
    {
        mono.resize (ch[0].size());
        for (size_t i = 0; i < mono.size(); ++i) mono[i] = numCh > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
    }
};

struct Slice { int start = 0, end = 0; };

struct Model
{
    std::shared_ptr<const Sample> audio;
    std::vector<Slice> slices;
};

// ---------------------------------------------------------------------------------------------
// slicing
inline std::vector<Slice> slicesFromStarts (std::vector<int> starts, int total)
{
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
    if (starts.empty() || starts.front() != 0) starts.insert (starts.begin(), 0);
    std::vector<Slice> out;
    for (size_t i = 0; i < starts.size() && (int) out.size() < kMaxSlices; ++i)
    {
        if (starts[i] >= total) break;
        Slice s; s.start = starts[i]; s.end = i + 1 < starts.size() ? std::min (total, starts[i + 1]) : total;
        if (i + 1 >= starts.size() || (int) out.size() == kMaxSlices - 1) s.end = total;
        if (s.end - s.start >= 16) out.push_back (s);
    }
    if (out.empty()) out.push_back ({ 0, std::max (1, total) });
    return out;
}

inline std::vector<Slice> evenSlices (int total, int count)
{
    count = std::max (1, std::min (kMaxSlices, count));
    std::vector<int> st;
    for (int i = 0; i < count; ++i) st.push_back ((int) ((double) total * i / count));
    return slicesFromStarts (st, total);
}

// Level-rise onset detector. sens 0..1: higher finds more slices.
inline std::vector<Slice> transientSlices (const std::vector<float>& x, double sr, float sens, int maxSlices = kMaxSlices)
{
    const int total = (int) x.size();
    const int hop = std::max (32, (int) (sr * 0.003)), nh = total / hop;
    if (nh < 8) return evenSlices (total, 1);
    std::vector<float> lv ((size_t) nh);
    for (int h = 0; h < nh; ++h)
    {
        double e = 0; const int a = h * hop, b = std::min (total, a + 2 * hop);
        for (int i = a; i < b; ++i) e += (double) x[(size_t) i] * x[(size_t) i];
        lv[(size_t) h] = 10.f * std::log10 ((float) (e / std::max (1, b - a)) + 1e-10f);
    }
    float peakDb = -200.f; for (float v : lv) peakDb = std::max (peakDb, v);
    const float thr = 14.f - 11.f * std::max (0.f, std::min (1.f, sens));      // dB rise over the previous 3 hops
    const int minGap = std::max (1, (int) (0.045 * sr / hop));
    struct Cand { int h; float f; };
    std::vector<Cand> c;
    std::vector<float> flux ((size_t) nh, 0.f);
    for (int h = 3; h < nh; ++h)
    {
        const float ref = std::min (lv[(size_t) h - 1], std::min (lv[(size_t) h - 2], lv[(size_t) h - 3]));
        flux[(size_t) h] = lv[(size_t) h] > peakDb - 45.f ? lv[(size_t) h] - ref : 0.f;
    }
    for (int h = 3; h < nh - 1; ++h)
        if (flux[(size_t) h] > thr && flux[(size_t) h] >= flux[(size_t) h - 1] && flux[(size_t) h] > flux[(size_t) h + 1])
        {
            if (! c.empty() && h - c.back().h < minGap) { if (flux[(size_t) h] > c.back().f) c.back() = { h, flux[(size_t) h] }; }
            else c.push_back ({ h, flux[(size_t) h] });
        }
    if ((int) c.size() > maxSlices - 1)
    {
        std::sort (c.begin(), c.end(), [] (const Cand& a, const Cand& b) { return a.f > b.f; });
        c.resize ((size_t) maxSlices - 1);
    }
    std::vector<int> st { 0 };
    for (auto& k : c) st.push_back (std::max (0, (k.h - 1) * hop));
    return slicesFromStarts (st, total);
}

// ---------------------------------------------------------------------------------------------
// demo break: one bar of 16ths, kick / snare / hats on every step so even slicing gives 16 distinct hits
inline std::shared_ptr<Sample> makeDemoBreak (double sr, double bpm = 136.0)
{
    auto d = std::make_shared<Sample>();
    d->sr = sr; d->numCh = 2; d->name = "Demo Break"; d->isDemo = true;
    const double stepLen = 60.0 / bpm / 4.0;
    const int stepN = (int) std::lround (stepLen * sr), total = stepN * 16;
    d->ch[0].assign ((size_t) total, 0.f); d->ch[1].assign ((size_t) total, 0.f);
    const char* pat = "KHSHHKKHSHKHSHgO";
    uint32_t rng = 12345u;
    auto rnd = [&] { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (1.f / 8388608.f) - 1.f; };
    for (int s = 0; s < 16; ++s)
    {
        const char k = pat[s];
        const int t0 = s * stepN;
        const int len = k == 'K' ? (int) (0.30 * sr) : k == 'S' ? (int) (0.30 * sr) : k == 'g' ? (int) (0.12 * sr) : k == 'O' ? (int) (0.28 * sr) : (int) (0.07 * sr);
        float ph = 0.f, hpPrev = 0.f, lp = 0.f;
        const float pan = (s % 2) ? 0.35f : 0.65f;
        for (int i = 0; i < len && t0 + i < total; ++i)
        {
            const float t = (float) i / (float) sr;
            float v = 0.f;
            if (k == 'K')
            {
                const float f = 48.f + 130.f * std::exp (-t * 38.f);
                ph += 2.f * kPi * f / (float) sr;
                v = std::sin (ph) * std::exp (-t * 14.f) * 1.0f + rnd() * std::exp (-t * 500.f) * 0.35f;
                v = std::tanh (v * 1.6f);
            }
            else if (k == 'S' || k == 'g')
            {
                ph += 2.f * kPi * 188.f / (float) sr;
                const float n = rnd(), hp = n - hpPrev; hpPrev = n;
                lp += 0.6f * (hp - lp);
                v = std::sin (ph) * std::exp (-t * 32.f) * 0.45f + lp * std::exp (-t * 19.f) * 0.8f;
                if (k == 'g') v *= 0.4f;
            }
            else
            {
                const float n = rnd(), hp = n - hpPrev; hpPrev = n;
                const float dec = k == 'O' ? 14.f : 70.f;
                v = hp * std::exp (-t * dec) * (k == 'O' ? 0.30f : 0.26f);
            }
            const bool drum = (k == 'K' || k == 'S' || k == 'g');
            const float pl = drum ? 0.5f : pan;
            d->ch[0][(size_t) (t0 + i)] += v * (1.f - pl) * 1.4f;
            d->ch[1][(size_t) (t0 + i)] += v * pl * 1.4f;
        }
    }
    float pk = 1e-6f;
    for (int c = 0; c < 2; ++c) for (float v : d->ch[c]) pk = std::max (pk, std::abs (v));
    for (int c = 0; c < 2; ++c) for (auto& v : d->ch[c]) v *= 0.89f / pk;
    d->buildMono();
    return d;
}

// Tempo at which the whole sample spans exactly 16 steps of the given step division (steps per beat).
inline float guessSourceBpm (int total, double sr, int stepsPerBeat)
{
    const double len = (double) total / std::max (1.0, sr);
    double bpm = 16.0 * 60.0 / (stepsPerBeat * std::max (0.05, len));
    while (bpm > 200.0) bpm *= 0.5;
    while (bpm < 60.0) bpm *= 2.0;
    return (float) bpm;
}

// ---------------------------------------------------------------------------------------------
// step pattern: one packed word per step (lock-free to read from the audio thread)
struct Step
{
    bool on = false, reverse = false, accent = false;
    int slice = 0;          // 0..31
    int prob = 100;         // 0..100 %
    int ratchet = 1;        // 1..4
    int pitch = 0;          // -24..24 semitones
};

inline uint32_t packStep (const Step& s)
{
    return (s.on ? 1u : 0u) | ((uint32_t) std::max (0, std::min (31, s.slice)) << 1) | ((uint32_t) std::max (0, std::min (100, s.prob)) << 6)
         | ((uint32_t) (std::max (1, std::min (4, s.ratchet)) - 1) << 13) | (s.reverse ? 1u << 15 : 0u)
         | ((uint32_t) (std::max (-24, std::min (24, s.pitch)) + 24) << 16) | (s.accent ? 1u << 23 : 0u);
}
inline Step unpackStep (uint32_t w)
{
    Step s;
    s.on = w & 1u; s.slice = (int) ((w >> 1) & 31u); s.prob = (int) ((w >> 6) & 127u); if (s.prob > 100) s.prob = 100;
    s.ratchet = (int) ((w >> 13) & 3u) + 1; s.reverse = (w >> 15) & 1u; s.pitch = (int) ((w >> 16) & 127u) - 24; s.accent = (w >> 23) & 1u;
    s.pitch = std::max (-24, std::min (24, s.pitch));
    return s;
}

using Pattern = std::array<Step, kSteps>;

struct Rng
{
    uint32_t s;
    explicit Rng (uint32_t seed = 1) : s (seed * 2654435761u + 12345u) {}
    uint32_t next() { s = s * 1664525u + 1013904223u; return s >> 8; }
    float uniform() { return (float) next() * (1.f / 16777216.f); }
    int below (int n) { return n <= 1 ? 0 : (int) (next() % (uint32_t) n); }
};

// Text form used by the factory presets: 16 tokens, "." = rest, otherwise a slice number plus optional modifiers:
// "!" accent, "r" reverse, "x2".."x4" ratchet, "%50" probability, "p+7" / "p-5" pitch in semitones.
inline Pattern parsePattern (const char* text)
{
    Pattern p {};
    const std::string t (text ? text : "");
    size_t i = 0; int step = 0;
    while (i < t.size() && step < kSteps)
    {
        while (i < t.size() && t[i] == ' ') ++i;
        if (i >= t.size()) break;
        Step s;
        if (t[i] == '.') { ++i; p[(size_t) step++] = s; continue; }
        if (t[i] < '0' || t[i] > '9') { while (i < t.size() && t[i] != ' ') ++i; ++step; continue; }
        int v = 0; while (i < t.size() && t[i] >= '0' && t[i] <= '9') v = v * 10 + (t[i++] - '0');
        s.on = true; s.slice = std::min (v, kMaxSlices - 1);
        while (i < t.size() && t[i] != ' ')
        {
            const char c = t[i++];
            auto num = [&] (bool sgn) { int sign = 1; if (sgn && i < t.size() && (t[i] == '+' || t[i] == '-')) { sign = t[i] == '-' ? -1 : 1; ++i; } int n = 0; while (i < t.size() && t[i] >= '0' && t[i] <= '9') n = n * 10 + (t[i++] - '0'); return sign * n; };
            if (c == '!') s.accent = true;
            else if (c == 'r') s.reverse = true;
            else if (c == 'x') s.ratchet = std::max (1, std::min (4, num (false)));
            else if (c == '%') s.prob = std::max (0, std::min (100, num (false)));
            else if (c == 'p') s.pitch = std::max (-24, std::min (24, num (true)));
        }
        p[(size_t) step++] = s;
    }
    return p;
}

// slices land on the step where they start in the sample, so the loop plays back as recorded
inline Pattern originalPattern (const std::vector<Slice>& sl, int total)
{
    Pattern p {};
    for (int i = 0; i < (int) sl.size() && i < kMaxSlices; ++i)
    {
        int st = (int) std::lround ((double) sl[(size_t) i].start / std::max (1, total) * kSteps);
        st = std::min (kSteps - 1, std::max (0, st));
        if (! p[(size_t) st].on) { p[(size_t) st].on = true; p[(size_t) st].slice = i; }
    }
    return p;
}

inline Pattern shufflePattern (const Pattern& in, Rng& r)
{
    Pattern p = in;
    std::vector<int> idx;
    for (int i = 0; i < kSteps; ++i) if (p[(size_t) i].on) idx.push_back (i);
    for (int i = (int) idx.size() - 1; i > 0; --i) std::swap (p[(size_t) idx[(size_t) i]].slice, p[(size_t) idx[(size_t) r.below (i + 1)]].slice);
    return p;
}

inline Pattern randomPattern (int nSlices, Rng& r)
{
    Pattern p {};
    for (int i = 0; i < kSteps; ++i)
    {
        p[(size_t) i].on = (i % 4 == 0) || r.uniform() < 0.62f;
        p[(size_t) i].slice = r.below (std::max (1, nSlices));
        p[(size_t) i].accent = r.uniform() < 0.25f;
        p[(size_t) i].reverse = r.uniform() < 0.08f;
        p[(size_t) i].ratchet = r.uniform() < 0.12f ? 2 + r.below (3) : 1;
        p[(size_t) i].prob = r.uniform() < 0.2f ? 50 + 25 * r.below (2) : 100;
    }
    return p;
}

// roll: the last quarter of the bar repeats one slice with rising ratchets
inline Pattern rollPattern (const Pattern& in, Rng& r, int nSlices)
{
    Pattern p = in;
    const int s = std::max (0, std::min (nSlices - 1, p[12].on ? p[12].slice : r.below (std::max (1, nSlices))));
    for (int i = 12; i < kSteps; ++i) { p[(size_t) i].on = true; p[(size_t) i].slice = s; p[(size_t) i].ratchet = 1 + (i - 12) / 2 + 0; p[(size_t) i].accent = (i == 12); }
    for (int i = 12; i < kSteps; ++i) p[(size_t) i].ratchet = std::min (4, p[(size_t) i].ratchet);
    return p;
}

// ---------------------------------------------------------------------------------------------
// slice voice: varispeed playback, Hermite interpolation, fade in / out, optional decay and reverse
struct VoiceParams
{
    float ratio = 1.f;          // pitch ratio (varispeed)
    float length = 1.f;         // fraction of the slice that plays
    float decaySec = 2.f;       // >= 2 s = off
    float gain = 1.f;
    bool reverse = false;
};

class SliceVoice
{
public:
    void prepare (double sr) { sampleRate = sr; kill(); }
    bool isActive() const { return active; }
    bool isReleasing() const { return active && fastRel; }
    uint32_t age() const { return startedAt; }
    int slice() const { return sliceIdx; }
    int note() const { return noteNum; }
    bool fromSeq() const { return seq; }
    double position() const { return pos; }
    void kill() { active = false; model.reset(); data = nullptr; }
    void fastRelease() { if (active) { fastRel = true; relStep = 1.f / std::max (1.f, 0.003f * (float) sampleRate); } }

    void start (std::shared_ptr<const Model> m, int sliceIndex, int note, bool fromSequencer, const VoiceParams& p, uint32_t stamp)
    {
        if (! m || ! m->audio || sliceIndex < 0 || sliceIndex >= (int) m->slices.size()) return;
        model = std::move (m); data = model->audio.get();
        const Slice sl = model->slices[(size_t) sliceIndex];
        sliceIdx = sliceIndex; noteNum = note; seq = fromSequencer; startedAt = stamp;
        dir = p.reverse ? -1 : 1;
        const int len = std::max (16, (int) ((double) (sl.end - sl.start) * std::max (0.02f, std::min (1.f, p.length))));
        if (dir > 0) { lo = sl.start; hi = sl.start + len; pos = lo; }
        else { hi = sl.end; lo = sl.end - len; pos = hi - 1; }
        inc = std::max (0.02, (double) p.ratio) * data->sr / sampleRate;
        gain = p.gain;
        fadeIn = std::max (1.f, 0.0015f * (float) data->sr); fadeOut = std::max (1.f, 0.004f * (float) data->sr);
        env = 1.f;
        decayCoef = p.decaySec >= 1.99f ? 0.f : 1.f - std::exp (-5.f / std::max (1.f, p.decaySec * (float) sampleRate));
        fastRel = false; relGain = 1.f; relStep = 0.f; active = true;
    }

    void setRatio (float r) { inc = std::max (0.02, (double) r) * (data ? data->sr : sampleRate) / sampleRate; }

    void render (float* L, float* R, int n)
    {
        if (! active) return;
        for (int i = 0; i < n; ++i)
        {
            const double a = dir > 0 ? pos - lo : hi - pos, b = dir > 0 ? hi - pos : pos - lo;
            if (b <= 0.0) { kill(); return; }
            float g = (float) std::min (a / fadeIn, b / fadeOut);
            g = g < 0.f ? 0.f : (g > 1.f ? 1.f : g);
            if (decayCoef > 0.f) env -= env * decayCoef;
            if (fastRel) { relGain -= relStep; if (relGain <= 0.f) { kill(); return; } }
            const float amp = g * env * relGain * gain;
            float l = interp (data->chan (0), pos), r = data->numCh > 1 ? interp (data->chan (1), pos) : l;
            L[i] += l * amp; R[i] += r * amp;
            pos += dir * inc;
        }
    }

private:
    static float hermite (float xm1, float x0, float x1, float x2, float t)
    {
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
    float at (const float* x, int i) const { return x[std::max (0, std::min (data->size() - 1, i))]; }
    float interp (const float* x, double p) const
    {
        const int i = (int) std::floor (p); const float t = (float) (p - i);
        return hermite (at (x, i - 1), at (x, i), at (x, i + 1), at (x, i + 2), t);
    }

    double sampleRate = 44100.0, pos = 0, inc = 1, lo = 0, hi = 0;
    std::shared_ptr<const Model> model; const Sample* data = nullptr;
    bool active = false, fastRel = false, seq = false;
    int sliceIdx = -1, noteNum = -1, dir = 1;
    uint32_t startedAt = 0;
    float gain = 1.f, fadeIn = 1.f, fadeOut = 1.f, env = 1.f, decayCoef = 0.f, relGain = 1.f, relStep = 0.f;
};

// ---------------------------------------------------------------------------------------------
// 12-bit sampler colour: drive -> anti-alias filter -> sample-rate hold -> (companded) quantiser -> hiss -> reconstruction filter
class Biquad
{
public:
    void lowpass (double sr, double fc, double q)
    {
        fc = std::max (20.0, std::min (fc, sr * 0.47));
        const double w = 2.0 * 3.14159265358979 * fc / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        b0 = (float) ((1.0 - c) * 0.5 / a0); b1 = (float) ((1.0 - c) / a0); b2 = b0; a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
    }
    void reset() { z1 = z2 = 0.f; }
    float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
private:
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

struct ColourParams
{
    float bits = 12.f;
    float rate = 26040.f;
    float filterHz = 9000.f;
    float drive = 0.2f;       // 0..1
    float noiseDb = -72.f;    // <= -90 = off
    float alias = 0.5f;       // 0 = clean anti-alias filter .. 1 = lots of imaging/aliasing
    bool compand = false;     // MPC60-style companded converter
    float mix = 1.f;
};

class SamplerColour
{
public:
    void prepare (double rate) { sr = rate; for (auto& c : chan) c.reset(); update(); }
    void set (const ColourParams& p) { cp = p; update(); }

    void process (float& l, float& r)
    {
        bool tick = true;
        if (! bypassRate) { phase += phaseInc; if (phase >= 1.0) phase -= 1.0; else tick = false; }
        float io[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            const float x = io[c];
            float w = x;
            if (cp.drive > 0.001f) w = std::tanh (w * driveGain) / driveNorm;
            auto& s = chan[c];
            const float f = s.aa2.process (s.aa1.process (w));
            if (tick) s.hold = quantise (f);
            float o = s.hold;
            if (noiseGain > 0.f) o += noiseGain * nextNoise();
            o = s.rc2.process (s.rc1.process (o));
            io[c] = x + (o - x) * cp.mix;
        }
        l = io[0]; r = io[1];
    }

private:
    struct Chan { Biquad aa1, aa2, rc1, rc2; float hold = 0.f; void reset() { aa1.reset(); aa2.reset(); rc1.reset(); rc2.reset(); hold = 0.f; } };
    void update()
    {
        bypassRate = cp.rate >= (float) sr * 0.98f;
        phaseInc = bypassRate ? 1.0 : (double) cp.rate / sr;
        const double effRate = std::min ((double) cp.rate, sr);
        const double aaFc = 0.5 * effRate * (0.8 + 1.4 * (double) cp.alias);
        for (auto& c : chan)
        {
            c.aa1.lowpass (sr, aaFc, 0.5412); c.aa2.lowpass (sr, aaFc, 1.3066);
            c.rc1.lowpass (sr, cp.filterHz, 0.5412); c.rc2.lowpass (sr, cp.filterHz, 1.3066);
        }
        driveGain = 1.f + cp.drive * 5.f; driveNorm = std::max (0.2f, std::tanh (driveGain));
        levels = std::pow (2.f, std::max (2.f, std::min (16.f, cp.bits)) - 1.f);
        noiseGain = cp.noiseDb <= -89.f ? 0.f : std::pow (10.f, cp.noiseDb / 20.f);
    }
    float quantise (float x) const
    {
        x = std::max (-1.f, std::min (1.f, x));
        if (cp.compand)
        {
            const float mu = 255.f, y = std::copysign (std::log1p (mu * std::abs (x)) / std::log1p (mu), x);
            const float q = std::round (y * levels) / levels;
            return std::copysign ((std::exp (std::abs (q) * std::log1p (mu)) - 1.f) / mu, q);
        }
        return std::round (x * levels) / levels;
    }
    float nextNoise() { rng = rng * 1664525u + 1013904223u; const float a = (float) (rng >> 8) * (1.f / 8388608.f) - 1.f; rng = rng * 1664525u + 1013904223u; return 0.5f * (a + (float) (rng >> 8) * (1.f / 8388608.f) - 1.f); }

    double sr = 44100.0, phase = 0.0, phaseInc = 0.5;
    ColourParams cp;
    std::array<Chan, 2> chan;
    bool bypassRate = false;
    float driveGain = 1.f, driveNorm = 1.f, levels = 2048.f, noiseGain = 0.f;
    uint32_t rng = 777u;
};

// Named converter characters that set the colour controls.
struct ColourModel { const char* name; ColourParams p; };
inline const std::vector<ColourModel>& colourModels()
{
    static const std::vector<ColourModel> m = {
        { "Clean",           { 16.f, 48000.f, 20000.f, 0.f,  -90.f, 0.f,  false, 1.f } },
        { "SP-12 (12-bit 26k)", { 12.f, 26040.f,  9500.f, 0.25f, -72.f, 0.6f, false, 1.f } },
        { "SP-1200 (12-bit 26k)", { 12.f, 26040.f, 7500.f, 0.35f, -68.f, 0.75f, false, 1.f } },
        { "MPC60 (companded)", { 12.f, 40000.f, 15000.f, 0.2f, -70.f, 0.3f, true,  1.f } },
        { "S950 (12-bit 32k)", { 12.f, 32000.f, 12500.f, 0.15f, -74.f, 0.4f, false, 1.f } },
        { "Mirage (8-bit)",  { 8.f, 16000.f,  6500.f, 0.3f,  -60.f, 0.7f, false, 1.f } },
        { "Crushed",         { 6.f, 11025.f,  5000.f, 0.5f,  -56.f, 0.9f, false, 1.f } },
    };
    return m;
}
} // namespace bsm
