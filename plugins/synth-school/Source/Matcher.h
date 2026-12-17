#pragma once
// Sound-matching score for the challenges. Both patches are rendered offline with the same note and compared on
// three things a producer can hear: tone (spectrum shape while the note is held), envelope (loudness over time)
// and movement (how the brightness changes). Everything is deterministic, so a patch always scores the same.
#include "SchoolEngine.h"
#include <memory>

namespace ss
{
struct MatchResult
{
    float tone = 0, envelope = 0, motion = 0, total = 0;   // 0..1, total 0..100
    float brighterBy = 0;                                  // dB: + means the player's patch is brighter than the target
    const char* hint = "";
};

constexpr int kBands = 20, kSlices = 6, kWindows = 12;

inline std::vector<float> renderNote (const Params& p, int note, double sr, float holdSec, float totalSec)
{
    auto s = std::make_unique<Synth>();
    s->prepare (sr);
    s->setParams (p);
    const int total = (int) (totalSec * sr), hold = (int) (holdSec * sr), block = 64;
    std::vector<float> out ((size_t) total), tmp ((size_t) block);
    s->noteOn (note, 0.8f);
    for (int done = 0; done < total; done += block)
    {
        if (done <= hold && done + block > hold) s->noteOff (note);
        const int n = std::min (block, total - done);
        s->process (tmp.data(), nullptr, n);
        std::copy (tmp.begin(), tmp.begin() + n, out.begin() + done);
    }
    return out;
}

struct Spectrogram
{
    float db[kSlices][kBands] {};
    float centroid[kSlices] {};
    float rms[kWindows] {};
    float peak = 0, level = 0;
};

inline Spectrogram analyse (const std::vector<float>& x, double sr)
{
    Spectrogram s;
    const size_t sliceLen = x.size() / kSlices;
    float maxDb = -200.f;
    for (int sl = 0; sl < kSlices; ++sl)
        for (int b = 0; b < kBands; ++b)
        {
            const double f = 80.0 * std::pow (10000.0 / 80.0, (double) b / (kBands - 1));
            const double w = 2.0 * 3.14159265358979 * f / sr, c = 2.0 * std::cos (w);
            double s1 = 0, s2 = 0;
            for (size_t i = 0; i < sliceLen; ++i)
            {
                const double win = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * (double) i / (double) sliceLen);
                const double s0 = (double) x[(size_t) sl * sliceLen + i] * win + c * s1 - s2;
                s2 = s1; s1 = s0;
            }
            const double e = (s1 * s1 + s2 * s2 - c * s1 * s2) / (double) (sliceLen * sliceLen);
            s.db[sl][b] = 10.f * (float) std::log10 (e + 1e-12);
            maxDb = std::max (maxDb, s.db[sl][b]);
        }
    for (int sl = 0; sl < kSlices; ++sl)
    {
        double num = 0, den = 0;
        for (int b = 0; b < kBands; ++b)
        {
            const double wgt = std::max (0.f, s.db[sl][b] - (maxDb - 45.f));
            num += wgt * b; den += wgt;
        }
        s.centroid[sl] = den > 1e-6 ? (float) (num / den) / (float) (kBands - 1) : 0.f;
    }
    const size_t winLen = x.size() / kWindows;
    for (int w = 0; w < kWindows; ++w)
    {
        double a = 0;
        for (size_t i = 0; i < winLen; ++i) { const double v = x[(size_t) w * winLen + i]; a += v * v; }
        s.rms[w] = (float) std::sqrt (a / (double) std::max<size_t> (1, winLen));
        s.peak = std::max (s.peak, s.rms[w]);
    }
    s.level = 20.f * (float) std::log10 (s.peak + 1e-9f);
    return s;
}

inline MatchResult scoreMatch (const Params& mine, const Params& target, int note, double sr = 24000.0)
{
    const auto a = analyse (renderNote (mine, note, sr, 0.6f, 0.9f), sr);
    const auto b = analyse (renderNote (target, note, sr, 0.6f, 0.9f), sr);
    MatchResult r;

    // Tone: spectrum shape over the held part of the note (slices 1-3), level-independent.
    double diff = 0, brighter = 0; int cnt = 0;
    for (int sl = 1; sl <= 3; ++sl)
    {
        float ma = 0, mb = 0;
        for (int k = 0; k < kBands; ++k) { ma += a.db[sl][k]; mb += b.db[sl][k]; }
        ma /= kBands; mb /= kBands;
        for (int k = 0; k < kBands; ++k)
        {
            const float da = std::max (a.db[sl][k] - ma, -40.f), db = std::max (b.db[sl][k] - mb, -40.f);
            diff += std::fabs (da - db);
            brighter += (da - db) * ((float) k / (kBands - 1) - 0.5f);
            ++cnt;
        }
    }
    r.tone = (float) std::exp (-(diff / cnt) / 6.0);
    r.brighterBy = (float) (brighter / cnt) * 4.f;

    // Envelope: loudness shape plus a gentle penalty for being far too quiet or loud.
    double e = 0;
    for (int w = 0; w < kWindows; ++w) e += std::fabs (a.rms[w] / std::max (a.peak, 1e-6f) - b.rms[w] / std::max (b.peak, 1e-6f));
    r.envelope = (float) (std::exp (-(e / kWindows) / 0.12) * std::exp (-std::fabs (a.level - b.level) / 18.0));

    // Motion: brightness trajectory.
    double m = 0, ca = 0, cb = 0;
    for (int sl = 0; sl < kSlices; ++sl) { ca += a.centroid[sl]; cb += b.centroid[sl]; }
    ca /= kSlices; cb /= kSlices;   // compare the movement, not the overall brightness (the tone score covers that)
    for (int sl = 0; sl < kSlices; ++sl) m += std::fabs ((a.centroid[sl] - ca) - (b.centroid[sl] - cb));
    r.motion = (float) std::exp (-(m / kSlices) / 0.06);

    r.total = 100.f * (0.5f * r.tone + 0.3f * r.envelope + 0.2f * r.motion);
    if (r.total >= 90.f) r.hint = "Spot on. You can hear no difference worth chasing.";
    else if (r.tone <= r.envelope && r.tone <= r.motion)
        r.hint = r.brighterBy > 1.5f ? "The tone is the furthest off, and yours is too bright. Try a lower cutoff, a softer waveform or less resonance."
               : r.brighterBy < -1.5f ? "The tone is the furthest off, and yours is too dull. Open the cutoff or choose a brighter waveform."
               : "The tone is the furthest off. Check the waveform, the octaves and the filter type.";
    else if (r.envelope <= r.motion)
        r.hint = "The loudness shape is the furthest off. Compare the attack, decay, sustain and release times with the target.";
    else
        r.hint = "The movement is the furthest off. Listen for the filter opening or closing, or an LFO sweeping, in the target.";
    return r;
}
} // namespace ss
