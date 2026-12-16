#include "DrumGen.h"
#include "Dsp.h"
#include <algorithm>
#include <cmath>

namespace sm
{
namespace
{
float lerp(float a, float b, float t) { return a + (b - a) * t; }
float explerp(float a, float b, float t) { return a * std::pow(b / a, t); }
float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

// Category centre and spread for each parameter: seeds pick values around these.
struct Shape { float centre[10]; float spread[10]; };
const Shape& shapeFor(Category c)
{
    //                         pitch sweep sTime decay noise tone snap drive metal width
    static const Shape kick  { { .45f, .6f,  .45f, .45f, .1f,  .5f, .5f,  .25f, .1f, .05f }, { .35f, .4f, .4f, .4f, .1f, .5f, .5f, .3f, .1f, .05f } };
    static const Shape snare { { .5f,  .3f,  .5f,  .4f,  .65f, .55f,.55f, .2f,  .2f, .25f }, { .4f, .3f, .4f, .4f, .3f, .5f, .5f, .3f, .2f, .25f } };
    static const Shape clap  { { .5f,  .1f,  .5f,  .45f, .9f,  .5f, .3f,  .15f, .1f, .4f  }, { .4f, .1f, .3f, .45f, .1f, .5f, .3f, .3f, .1f, .4f } };
    static const Shape chh   { { .5f,  .0f,  .5f,  .35f, .5f,  .6f, .4f,  .1f,  .6f, .3f  }, { .4f, .0f, .2f, .4f, .4f, .5f, .4f, .2f, .4f, .3f } };
    static const Shape ohh   { { .5f,  .0f,  .5f,  .5f,  .5f,  .6f, .3f,  .1f,  .6f, .4f  }, { .4f, .0f, .2f, .5f, .4f, .5f, .3f, .2f, .4f, .4f } };
    static const Shape cym   { { .5f,  .0f,  .5f,  .6f,  .5f,  .55f,.3f,  .1f,  .7f, .5f  }, { .4f, .0f, .2f, .4f, .4f, .4f, .3f, .2f, .3f, .4f } };
    static const Shape tom   { { .5f,  .4f,  .5f,  .5f,  .15f, .4f, .4f,  .15f, .1f, .1f  }, { .5f, .4f, .4f, .4f, .15f, .4f, .4f, .2f, .1f, .1f } };
    static const Shape perc  { { .5f,  .2f,  .5f,  .3f,  .2f,  .5f, .5f,  .2f,  .5f, .2f  }, { .5f, .2f, .4f, .3f, .2f, .5f, .5f, .3f, .5f, .2f } };
    static const Shape b808  { { .4f,  .3f,  .5f,  .55f, .0f,  .4f, .3f,  .3f,  .0f, .0f  }, { .4f, .3f, .4f, .45f, .0f, .4f, .3f, .4f, .0f, .0f } };
    switch (c)
    {
        case Category::Kick: return kick;
        case Category::Snare: return snare;
        case Category::Clap: return clap;
        case Category::ClosedHat: return chh;
        case Category::OpenHat: return ohh;
        case Category::Cymbal: return cym;
        case Category::Tom: return tom;
        case Category::Bass808: return b808;
        default: return perc;
    }
}

float* field(GenParams& p, int i)
{
    float* f[10] = { &p.pitch, &p.sweep, &p.sweepTime, &p.decay, &p.noise, &p.tone, &p.snap, &p.drive, &p.metal, &p.width };
    return f[i];
}

// 808-style metallic source: six detuned square waves.
struct Metal
{
    double ph[6] = {}, inc[6] = {};
    void set(double base, double sr, double spread)
    {
        static const double r[6] = { 1.0, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637 };
        for (int i = 0; i < 6; ++i) inc[i] = base * (1.0 + (r[i] - 1.0) * spread) / sr;
    }
    double tick()
    {
        double s = 0;
        for (int i = 0; i < 6; ++i)
        {
            ph[i] += inc[i]; if (ph[i] >= 1) ph[i] -= 1;
            s += ph[i] < 0.5 ? 1.0 : -1.0;
        }
        return s / 6.0;
    }
};
} // namespace

GenParams DrumGen::paramsFor(Category c, uint32_t seed)
{
    const Shape& sh = shapeFor(c);
    Rng rng(0xA5A5u + (uint64_t) seed * 0x100000001B3ull + (uint64_t) c * 7919u);
    rng.next();
    GenParams p;
    for (int i = 0; i < 10; ++i) *field(p, i) = clamp01(sh.centre[i] + (float) rng.bipolar() * sh.spread[i]);
    return p;
}

GenParams DrumGen::paramsFor(const GenSpec& s)
{
    GenParams p = paramsFor(s.category, s.seed);
    if (s.pitch >= 0) p.pitch = clamp01(s.pitch);
    if (s.decay >= 0) p.decay = clamp01(s.decay);
    if (s.tone >= 0) p.tone = clamp01(s.tone);
    if (s.noise >= 0) p.noise = clamp01(s.noise);
    if (s.drive >= 0) p.drive = clamp01(s.drive);
    return p;
}

GenParams DrumGen::vary(const GenParams& base, float amount, uint32_t seed)
{
    Rng rng(0x51ED27u ^ ((uint64_t) seed * 0x9E3779B97F4A7C15ull));
    rng.next();
    GenParams p = base;
    amount = clamp01(amount);
    for (int i = 0; i < 10; ++i) *field(p, i) = clamp01(*field(p, i) + (float) (rng.gauss() * 0.35) * amount);
    return p;
}

GenParams DrumGen::fitTo(Category c, const Features& f)
{
    GenParams p = paramsFor(c, 1);
    if (! f.valid) return p;
    auto inv = [] (float v, float a, float b) { return clamp01(std::log(std::max(v, 1e-4f) / a) / std::log(b / a)); };
    switch (c)
    {
        case Category::Kick: p.pitch = inv(f.dominant, 38.f, 90.f); p.decay = inv(f.decay, 0.08f, 0.5f); break;
        case Category::Bass808: p.pitch = inv(f.dominant, 30.f, 70.f); p.decay = inv(f.length, 0.5f, 3.0f); break;
        case Category::Tom: p.pitch = inv(f.dominant, 85.f, 260.f); p.decay = inv(f.decay, 0.1f, 0.9f); break;
        case Category::Snare: p.pitch = inv(f.dominant, 140.f, 300.f); p.decay = inv(f.decay, 0.06f, 0.5f); p.tone = inv(f.centroid, 1200.f, 7000.f); p.noise = clamp01(f.flatness * 2.5f); break;
        case Category::Clap: p.decay = inv(f.decay, 0.05f, 0.6f); p.tone = inv(f.centroid, 800.f, 4000.f); break;
        case Category::ClosedHat: p.decay = inv(f.length, 0.02f, 0.2f); p.tone = inv(f.centroid, 5000.f, 13000.f); p.noise = clamp01(f.flatness * 2.0f); break;
        case Category::OpenHat: p.decay = inv(f.length, 0.25f, 1.1f); p.tone = inv(f.centroid, 5000.f, 13000.f); p.noise = clamp01(f.flatness * 2.0f); break;
        case Category::Cymbal: p.decay = inv(f.length, 1.0f, 3.0f); p.tone = inv(f.centroid, 4000.f, 11000.f); break;
        default: p.pitch = inv(f.dominant, 320.f, 1200.f); p.decay = inv(f.decay, 0.02f, 0.4f); p.tone = inv(f.centroid, 800.f, 6000.f); break;
    }
    return p;
}

SampleData DrumGen::render(const GenSpec& spec, double sr)
{
    SampleData s = render(spec.category, paramsFor(spec), sr, spec.seed * 31u + 7u);
    s.name = describe(spec);
    return s;
}

std::string DrumGen::describe(const GenSpec& spec)
{
    return std::string("Gen ") + categoryName(spec.category) + " " + std::to_string(spec.seed % 10000u);
}

SampleData DrumGen::render(Category c, const GenParams& p, double sr, uint32_t noiseSeed)
{
    SampleData out;
    out.sampleRate = sr;
    Rng rng(noiseSeed * 2654435761u + 12345u);

    // Per-category ranges.
    double f0 = 60, sweepOct = 2, sweepT = 0.03, bodyDecay = 0.3, noiseAmt = 0, noiseDecay = 0.1, noiseLo = 200, noiseHi = 8000;
    double clickAmt = p.snap, metalAmt = 0, metalBase = 400, len = 0.6;
    bool clap = false, tonal = true;
    switch (c)
    {
        case Category::Kick:
            f0 = explerp(38, 90, p.pitch); sweepOct = lerp(0.5f, 3.5f, p.sweep); sweepT = explerp(0.008f, 0.06f, p.sweepTime);
            bodyDecay = explerp(0.05f, 0.25f, p.decay); noiseAmt = p.noise * 0.3; noiseDecay = 0.01 + 0.03 * p.noise;
            noiseLo = 800; noiseHi = 6000; len = bodyDecay * 4.0; break;
        case Category::Bass808:
            f0 = explerp(30, 70, p.pitch); sweepOct = lerp(0.0f, 1.5f, p.sweep); sweepT = explerp(0.01f, 0.08f, p.sweepTime);
            bodyDecay = explerp(0.45f, 2.5f, p.decay); clickAmt = p.snap * 0.4; len = bodyDecay * 3.0; break;
        case Category::Tom:
            f0 = explerp(85, 260, p.pitch); sweepOct = lerp(0.1f, 1.0f, p.sweep); sweepT = explerp(0.02f, 0.12f, p.sweepTime);
            bodyDecay = explerp(0.1f, 0.5f, p.decay); noiseAmt = p.noise * 0.25; noiseDecay = 0.02; noiseLo = 300; noiseHi = 3000;
            clickAmt = p.snap * 0.5; len = bodyDecay * 4.0; break;
        case Category::Snare:
            f0 = explerp(140, 300, p.pitch); sweepOct = lerp(0.0f, 0.8f, p.sweep); sweepT = 0.015;
            bodyDecay = explerp(0.04f, 0.2f, p.decay); noiseAmt = lerp(0.5f, 1.4f, p.noise); noiseDecay = explerp(0.06f, 0.5f, p.decay);
            noiseLo = explerp(400, 2500, p.tone); noiseHi = explerp(5000, 14000, p.tone); len = noiseDecay * 4.5; break;
        case Category::Clap:
            tonal = false; clap = true; noiseAmt = 1.0; noiseDecay = explerp(0.05f, 0.6f, p.decay);
            noiseLo = explerp(700, 1800, p.tone); noiseHi = noiseLo * 2.2; clickAmt = 0; len = 0.05 + noiseDecay * 4.0; break;
        case Category::ClosedHat:
        case Category::OpenHat:
        case Category::Cymbal:
        {
            tonal = false; clickAmt = p.snap * 0.3;
            const bool open = c != Category::ClosedHat;
            noiseDecay = c == Category::ClosedHat ? explerp(0.012f, 0.05f, p.decay)
                       : c == Category::OpenHat ? explerp(0.12f, 0.32f, p.decay) : explerp(0.6f, 2.0f, p.decay);
            metalAmt = lerp(0.3f, 1.0f, p.metal); noiseAmt = lerp(0.2f, 1.0f, p.noise);
            metalBase = explerp(300, 620, p.pitch);
            noiseLo = explerp(c == Category::Cymbal ? 3500.0f : 6000.0f, 9500.0f, p.tone); noiseHi = 16000;
            len = noiseDecay * (open ? 4.0 : 5.0) + 0.01; break;
        }
        default: // Perc: wood, rim, cowbell-like
            f0 = explerp(320, 1200, p.pitch); sweepOct = lerp(0.0f, 0.6f, p.sweep); sweepT = 0.01;
            bodyDecay = explerp(0.02f, 0.3f, p.decay); metalAmt = p.metal * 0.6; metalBase = f0 * 0.7;
            noiseAmt = p.noise * 0.4; noiseDecay = 0.015; noiseLo = explerp(800, 4000, p.tone); noiseHi = noiseLo * 3;
            len = bodyDecay * 5.0 + 0.03; break;
    }
    len = clampd(len, 0.05, 6.0);
    const int n = (int) (len * sr);
    out.left.assign((size_t) n, 0.0f);
    out.right.assign((size_t) n, 0.0f);

    Svf nLoL, nHiL, nLoR, nHiR, mHp, clickHp, bodyLp;
    nLoL.set(noiseLo, 0.7, sr); nHiL.set(noiseHi, 0.7, sr);
    nLoR.set(noiseLo, 0.7, sr); nHiR.set(noiseHi, 0.7, sr);
    mHp.set(c == Category::Perc ? metalBase : 6500.0, 0.8, sr);
    clickHp.set(2500, 0.7, sr);
    bodyLp.set(c == Category::Perc ? 6000.0 : 12000.0, 0.7, sr);
    Metal metal; metal.set(metalBase, sr, c == Category::Perc ? 0.3 : 1.0);
    const double drive = 1.0 + p.drive * 6.0;
    const double driveNorm = 1.0 / std::tanh(drive);
    const double width = p.width;
    double phase = 0, phase2 = 0;
    const double fadeOut = std::min(0.01 * sr, n * 0.1);

    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        double sig = 0, nl = 0, nr = 0;
        if (tonal)
        {
            const double f = f0 * std::pow(2.0, sweepOct * std::exp(-t / sweepT));
            phase += f / sr; if (phase >= 1) phase -= 1;
            phase2 += f * (c == Category::Perc ? 1.48 : 1.5) / sr; if (phase2 >= 1) phase2 -= 1;
            double body = std::sin(2 * kPi * phase);
            if (c == Category::Snare) body = 0.7 * body + 0.3 * std::sin(2 * kPi * phase2);
            if (c == Category::Perc) body = 0.6 * body + 0.4 * std::sin(2 * kPi * phase2);
            const double env = std::exp(-t / bodyDecay) * std::min(1.0, t * sr / 16.0);
            sig += body * env * (c == Category::Snare ? 0.8 : 1.0);
        }
        if (noiseAmt > 0)
        {
            double env;
            if (clap)
            {
                // Three quick bursts 10 ms apart, then a tail.
                const double bt = std::fmod(t, 0.011);
                env = t < 0.033 ? std::exp(-bt / 0.004) * 0.9 : std::exp(-(t - 0.033) / noiseDecay);
            }
            else env = std::exp(-t / noiseDecay);
            const double wl = rng.bipolar(), wr = (1.0 - width) * wl + width * rng.bipolar();
            nl = nHiL.lp(nLoL.hp(wl)) * env * noiseAmt;
            nr = nHiR.lp(nLoR.hp(wr)) * env * noiseAmt;
        }
        if (metalAmt > 0)
        {
            const double env = std::exp(-t / (c == Category::Perc ? bodyDecay : noiseDecay));
            const double m = mHp.hp(metal.tick()) * env * metalAmt;
            nl += m; nr += m;
        }
        if (clickAmt > 0 && t < 0.006)
        {
            const double ck = clickHp.hp(rng.bipolar()) * std::exp(-t / 0.0012) * clickAmt * 0.8 + (i == 0 ? clickAmt * 0.5 : 0.0);
            sig += ck;
        }
        sig = bodyLp.lp(sig);
        double l = sig + nl, r = sig + nr;
        l = std::tanh(l * drive) * driveNorm;
        r = std::tanh(r * drive) * driveNorm;
        if (i > n - fadeOut) { const double g = (n - i) / fadeOut; l *= g; r *= g; }
        out.left[(size_t) i] = (float) l;
        out.right[(size_t) i] = (float) r;
    }
    // Normalise to -1 dBFS.
    float pk = 1e-9f;
    for (int i = 0; i < n; ++i) pk = std::max(pk, std::max(std::fabs(out.left[(size_t) i]), std::fabs(out.right[(size_t) i])));
    const float g = 0.89f / pk;
    for (int i = 0; i < n; ++i) { out.left[(size_t) i] *= g; out.right[(size_t) i] *= g; }
    out.name = std::string("Gen ") + categoryName(c);
    return out;
}
} // namespace sm
