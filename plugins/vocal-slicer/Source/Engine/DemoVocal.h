#pragma once
// Procedural "sung" demo phrase so the plug-in makes sound before any file is loaded.
// Eight syllables (ah oh ee oo ...) from a glottal-style source through three formant resonators.
#include "SliceModel.h"

namespace vs
{
inline std::shared_ptr<SampleData> makeDemoVocal (double sr = 44100.0)
{
    struct Vowel { float f1, f2, f3; };
    static const Vowel vowels[] = { { 800, 1150, 2900 }, { 450, 800, 2830 }, { 300, 2300, 3000 }, { 325, 700, 2530 },
                                    { 650, 1080, 2650 }, { 500, 1850, 2600 }, { 800, 1150, 2900 }, { 300, 870, 2240 } };
    static const float notes[] = { 62, 65, 69, 67, 64, 69, 72, 65 };   // MIDI notes
    const double syl = 0.46, gap = 0.12;
    const int nSyl = 8, total = (int) (sr * ((syl + gap) * nSyl + 0.2));
    auto d = std::make_shared<SampleData>();
    d->sr = sr; d->numCh = 1; d->name = "Demo vocal"; d->isDemo = true;
    d->ch[0].assign ((size_t) total, 0.f);
    uint32_t rng = 12345;
    auto rnd = [&rng] { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) / 8388608.f - 1.f; };

    for (int s = 0; s < nSyl; ++s)
    {
        const int s0 = (int) (sr * (0.1 + s * (syl + gap))), len = (int) (sr * syl);
        const Vowel v = vowels[s];
        struct Bq { double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            void bp (double f, double q, double sr_) { const double w = 6.283185307 * f / sr_, al = std::sin (w) / (2 * q), a0 = 1 + al;
                b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2 * std::cos (w) / a0; a2 = (1 - al) / a0; }
            double p (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } } r1, r2, r3, hp;
        r1.bp (v.f1, 9, sr); r2.bp (v.f2, 12, sr); r3.bp (v.f3, 14, sr); hp.bp (5200, 1.2, sr);
        double phase = 0, vib = 0;
        const double f0base = 440.0 * std::pow (2.0, (notes[s] - 69.0) / 12.0);
        double prev = 0;
        for (int i = 0; i < len; ++i)
        {
            const double t = i / sr;
            vib += 6.0 / sr;
            const double f0 = f0base * (1.0 + 0.012 * std::sin (6.2831853 * vib) * std::min (1.0, t * 3.0));
            phase += f0 / sr; if (phase >= 1.0) phase -= 1.0;
            // glottal-ish pulse: smoothed sawtooth derivative
            const double saw = 2.0 * phase - 1.0, src = saw - prev * 0.0; (void) src;
            double glot = saw; double deriv = glot - prev; prev = glot;
            const double excite = 0.3 * glot + 6.0 * deriv * (phase < 0.02 ? 1.0 : 0.0) + 0.02 * rnd();
            const double voiced = r1.p (excite) * 1.0 + r2.p (excite) * 0.7 + r3.p (excite) * 0.4;
            const double env = std::min (1.0, t / 0.02) * std::min (1.0, (syl - t) / 0.06) * (0.55 + 0.45 * std::exp (-t * 3.0));
            double burst = 0.0;
            if (t < 0.03) burst = hp.p (rnd()) * 1.2 * (1.0 - t / 0.03);   // consonant-like onset noise
            d->ch[0][(size_t) (s0 + i)] += (float) ((voiced * env * 0.9 + burst * 0.5) * 0.35);
        }
    }
    float pk = 0.f; for (float x : d->ch[0]) pk = std::max (pk, std::abs (x));
    if (pk > 0.f) for (auto& x : d->ch[0]) x *= 0.8f / pk;
    buildMono (*d);
    trackPitch (*d);
    return d;
}
} // namespace vs
