// Transcribe Lab - clip player with independent speed and pitch.
//
// The clip is fully in memory, so the phase vocoder reads it at random positions: each frame is
// analysed at the read position p and at p - Lag to get every bin's instantaneous frequency
// directly. That makes loop jumps and seeks free of phase history, and lets the frame advance by
// any amount. Peaks are phase-advanced and the bins around each peak keep their phase relation to
// it (identity phase locking); the left and right channels share one phase rotation so the stereo
// image survives. Strong onsets reset the phases so drums stay sharp at slow speeds.
// Pitch is changed by stretching by the pitch ratio and resampling the result.
// At 100% speed and no pitch change the clip is read directly (bit-exact apart from rate conversion).
#pragma once
#include "Dsp.h"
#include <algorithm>
#include <array>
#include <cstring>

namespace tl
{
class Player
{
public:
    static constexpr int Order = 12, N = 1 << Order, Hs = N / 4, Lag = N / 8, Bins = N / 2 + 1, Xf = 256;

    Player() : fft (Order), win (hann (N))
    {
        for (auto* v : { &x0, &x1, &y0, &y1 }) v->assign ((size_t) N, {});
        for (auto* v : { &mag, &phi, &omega, &synth, &prevSynth }) v->assign ((size_t) Bins, 0.f);
        peaks.reserve ((size_t) Bins);
        for (auto& a : acc) a.assign ((size_t) N, 0.f);
    }

    void prepare (double hostSampleRate, int maxBlock)
    {
        hostRate = hostSampleRate > 0 ? hostSampleRate : 44100.0;
        const size_t cap = (size_t) (maxBlock * 20 + N * 4);
        for (auto& s : stream) { s.clear(); s.reserve (cap); }
        updateRatio();
        resetAt (playhead());
    }

    // R may be the same pointer as L. The data must stay valid until clearSource() or the next setSource().
    void setSource (const float* L, const float* R, int length, double clipSampleRate)
    {
        src[0] = L; src[1] = R ? R : L; len = std::max (0, length);
        clipRate = clipSampleRate > 0 ? clipSampleRate : hostRate;
        updateRatio();
        loopsDone = 0; done = false;
        resetAt (0.0); gain = 0.f; gainTarget = 1.f;
    }
    void clearSource() { src[0] = src[1] = nullptr; len = 0; done = true; }
    bool hasSource() const { return len > 0 && src[0] != nullptr; }
    int length() const { return len; }
    double sourceRate() const { return clipRate; }

    // Start from pos immediately with a short fade-in (used when playback starts).
    void start (double from)
    {
        done = false; pendingSeek = pendingMode = false;
        mode = wantsVocoder() ? Vocoder : Direct;
        resetAt (clampPos (from)); gain = 0.f; gainTarget = 1.f;
    }
    // Jump while playing: fade out, jump, fade in.
    void seek (double to) { done = false; pendingPos = clampPos (to); pendingSeek = true; gainTarget = 0.f; }

    void setLoop (bool on, double a, double b)
    {
        if (b - a < 64) on = false;
        loopOn = on; loopA = std::max (0.0, a); loopB = std::min ((double) len, b);
        if (loopB - loopA < 64) loopOn = false;
    }
    void setSpeed (double s) { speed = std::clamp (s, 0.1, 4.0); }
    void setPitch (double ratio) { pitch = std::clamp (ratio, 0.25, 4.0); updateRatio(); }
    int loops() const { return loopsDone; }
    void resetLoopCount() { loopsDone = 0; }
    bool finished() const { return done; }
    bool usingVocoder() const { return mode == Vocoder; }

    // Source position (in clip samples) of what is being heard now.
    double playhead() const
    {
        if (mode == Direct) return pos;
        const double absIdx = (double) streamAbs + rpos;
        for (int i = 0; i < emitCount; ++i)
        {
            const auto& e = emits[(size_t) ((emitHead - 1 - i + EmitRing) % EmitRing)];
            if (absIdx >= (double) e.absStart)
            {
                double s = e.src + (absIdx - (double) e.absStart) * e.ha / Hs;
                if (loopOn && s >= loopB) s = loopA + (s - loopB);
                if (loopOn && s < loopA) s = loopB - (loopA - s);
                return std::clamp (s, 0.0, (double) len);
            }
        }
        return frameStart;
    }

    // Overwrites L and R with n samples.
    void render (float* L, float* R, int n)
    {
        if (! hasSource()) { std::fill (L, L + n, 0.f); std::fill (R, R + n, 0.f); return; }
        const bool wantVocoder = wantsVocoder();
        if (wantVocoder != (mode == Vocoder) && ! pendingMode) { pendingMode = true; gainTarget = 0.f; }
        const float step = 1.f / Xf;
        for (int i = 0; i < n; ++i)
        {
            if (gain != gainTarget || pendingSeek || pendingMode)
            {
                gain = gainTarget > gain ? std::min (gainTarget, gain + step) : std::max (gainTarget, gain - step);
                if (gain <= 0.f && (pendingSeek || pendingMode))
                {
                    const double p = pendingSeek ? pendingPos : playhead();
                    if (pendingMode) mode = wantVocoder ? Vocoder : Direct;
                    pendingSeek = pendingMode = false;
                    resetAt (p);
                    gainTarget = 1.f;
                }
            }
            float l = 0, r = 0;
            if (! done) { if (mode == Direct) directSample (l, r); else vocoderSample (l, r); }
            L[i] = l * gain; R[i] = r * gain;
        }
        if (mode == Vocoder) compact();
    }

private:
    enum Mode { Direct, Vocoder };
    struct Emit { long long absStart = 0; double src = 0, ha = Hs; };
    static constexpr int EmitRing = 16;

    void updateRatio() { q = clipRate / hostRate; }
    bool wantsVocoder() const { return std::abs (speed - 1.0) > 1e-4 || std::abs (pitch - 1.0) > 1e-6; }
    double clampPos (double p) const { return std::clamp (p, 0.0, std::max (0.0, (double) len - 1)); }

    float at (int c, long long i) const { return (i >= 0 && i < len) ? src[c][i] : 0.f; }
    static float cubic (float y0, float y1, float y2, float y3, float t)
    {
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    float readSrc (int c, double p) const
    {
        const long long i = (long long) std::floor (p);
        const float t = (float) (p - (double) i);
        return cubic (at (c, i - 1), at (c, i), at (c, i + 1), at (c, i + 2), t);
    }

    void resetAt (double p)
    {
        pos = p; xfLeft = 0; frameStart = p;
        // vocoder
        for (auto& a : acc) std::fill (a.begin(), a.end(), 0.f);
        for (auto& s : stream) s.clear();
        streamAbs = 0; rpos = 0; emitCount = 0; emitHead = 0;
        phaseInit = false; sinceReset = 99;
        srcPos = p;
        if (mode == Vocoder && hasSource())
        {
            synthFrame(); synthFrame();             // prime the overlap-add; their output is the window ramp-up
            streamAbs += (long long) stream[0].size();
            for (auto& s : stream) s.clear();
        }
    }

    void directSample (float& l, float& r)
    {
        const double inc = speed * q;
        if (! loopOn && pos >= len) { done = true; return; }
        l = readSrc (0, pos); r = readSrc (1, pos);
        if (xfLeft > 0)
        {
            const float t = (float) xfLeft / Xf;
            l = l * (1 - t) + readSrc (0, xfPos) * t;
            r = r * (1 - t) + readSrc (1, xfPos) * t;
            xfPos += inc; --xfLeft;
        }
        pos += inc;
        if (loopOn && pos >= loopB) { xfPos = pos; xfLeft = Xf; pos = loopA + (pos - loopB); ++loopsDone; }
    }

    void vocoderSample (float& l, float& r)
    {
        while ((size_t) rpos + 3 > stream[0].size()) synthFrame();
        const long long i = (long long) rpos;
        const float t = (float) (rpos - (double) i);
        auto rd = [&] (const std::vector<float>& s, long long k) { return k >= 0 && k < (long long) s.size() ? s[(size_t) k] : 0.f; };
        l = cubic (rd (stream[0], i - 1), rd (stream[0], i), rd (stream[0], i + 1), rd (stream[0], i + 2), t);
        r = cubic (rd (stream[1], i - 1), rd (stream[1], i), rd (stream[1], i + 1), rd (stream[1], i + 2), t);
        rpos += pitch * q;
        if (! loopOn && playhead() >= len - 1) done = true;
    }

    void compact()
    {
        const long long drop = (long long) rpos - 1;
        if (drop <= 0) return;
        for (auto& s : stream) s.erase (s.begin(), s.begin() + std::min ((long long) s.size(), drop));
        rpos -= (double) drop; streamAbs += drop;
    }

    void synthFrame()
    {
        const double ha = Hs * speed / pitch;
        const long long base = (long long) std::floor (srcPos) - N / 2;
        for (int i = 0; i < N; ++i)
        {
            const float w = win[(size_t) i];
            x0[(size_t) i] = cpx (at (0, base + i) * w, 0.f);
            x1[(size_t) i] = cpx (at (1, base + i) * w, 0.f);
            y0[(size_t) i] = cpx (at (0, base + i - Lag) * w, 0.f);
            y1[(size_t) i] = cpx (at (1, base + i - Lag) * w, 0.f);
        }
        fft.forward (x0.data()); fft.forward (x1.data()); fft.forward (y0.data()); fft.forward (y1.data());

        const float twoPi = (float) (2 * kPi);
        float flux = 0, total = 0;
        for (int k = 0; k < Bins; ++k)
        {
            cpx a = x0[(size_t) k] + x1[(size_t) k], b = y0[(size_t) k] + y1[(size_t) k];
            if (std::abs (a) < 0.3f * (std::abs (x0[(size_t) k]) + std::abs (x1[(size_t) k])))
            { a = x0[(size_t) k]; b = y0[(size_t) k]; }   // channels cancel in the sum: follow the left channel
            const float m = std::abs (a), mb = std::abs (b);
            mag[(size_t) k] = m;
            phi[(size_t) k] = std::arg (a);
            const float binW = twoPi * (float) k / N;
            omega[(size_t) k] = binW + princarg (std::arg (a) - std::arg (b) - binW * Lag) / Lag;
            if (k > 8) { flux += std::max (0.f, m - mb); total += m; }
        }

        const bool transient = total > 1e-3f && flux > 0.42f * total && sinceReset > 2;
        if (! phaseInit || transient)
        {
            std::copy (phi.begin(), phi.end(), synth.begin());
            phaseInit = true; sinceReset = 0;
        }
        else
        {
            ++sinceReset;
            peaks.clear();
            float mx = 0; for (float m : mag) mx = std::max (mx, m);
            const float floorMag = mx * 1e-4f;
            for (int k = 2; k < Bins - 2; ++k)
            {
                const float m = mag[(size_t) k];
                if (m > floorMag && m > mag[(size_t) k - 1] && m >= mag[(size_t) k + 1] && m > mag[(size_t) k - 2] && m >= mag[(size_t) k + 2])
                    peaks.push_back (k);
            }
            if (peaks.empty())
            {
                for (int k = 0; k < Bins; ++k) synth[(size_t) k] = prevSynth[(size_t) k] + omega[(size_t) k] * Hs;
            }
            else
            {
                for (int pk : peaks) synth[(size_t) pk] = princarg (prevSynth[(size_t) pk] + omega[(size_t) pk] * Hs);
                size_t pi = 0;
                for (int k = 0; k < Bins; ++k)
                {
                    while (pi + 1 < peaks.size() && k > (peaks[pi] + peaks[pi + 1]) / 2) ++pi;
                    const int pk = peaks[pi];
                    if (k != pk) synth[(size_t) k] = synth[(size_t) pk] + phi[(size_t) k] - phi[(size_t) pk];
                }
            }
        }
        for (int k = 0; k < Bins; ++k) prevSynth[(size_t) k] = princarg (synth[(size_t) k]);

        const double rr = pitch * q;
        const int cutoff = rr > 1.0 ? (int) ((N / 2) / rr * 0.97) : Bins;
        const float norm = 1.f / ((float) N * 1.5f);
        for (int c = 0; c < 2; ++c)
        {
            auto& X = c == 0 ? x0 : x1;
            for (int k = 0; k < Bins; ++k)
            {
                if (k >= cutoff) { X[(size_t) k] = {}; continue; }
                const float rot = synth[(size_t) k] - phi[(size_t) k];
                X[(size_t) k] *= cpx (std::cos (rot), std::sin (rot));
            }
            X[0] = cpx (X[0].real(), 0.f); X[(size_t) N / 2] = cpx (X[(size_t) N / 2].real(), 0.f);
            for (int k = 1; k < N / 2; ++k) X[(size_t) (N - k)] = std::conj (X[(size_t) k]);
            fft.inverse (X.data());
            auto& a = acc[(size_t) c];
            for (int i = 0; i < N; ++i) a[(size_t) i] += X[(size_t) i].real() * win[(size_t) i] * norm;
            stream[(size_t) c].insert (stream[(size_t) c].end(), a.begin(), a.begin() + Hs);
            std::memmove (a.data(), a.data() + Hs, sizeof (float) * (size_t) (N - Hs));
            std::fill (a.begin() + (N - Hs), a.end(), 0.f);
        }

        // The chunk just emitted is centred on the frame two hops back.
        Emit e; e.absStart = streamAbs + (long long) stream[0].size() - Hs; e.ha = ha; e.src = srcPos - 2 * ha;
        if (loopOn && e.src < loopA && srcPos >= loopA) e.src = loopB - (loopA - e.src);
        emits[(size_t) emitHead] = e; emitHead = (emitHead + 1) % EmitRing; emitCount = std::min (emitCount + 1, EmitRing);
        if (emitCount == 1) frameStart = std::max (0.0, e.src);

        srcPos += ha;
        if (loopOn && srcPos >= loopB) { srcPos = loopA + (srcPos - loopB); ++loopsDone; }
    }

    FFT fft;
    std::vector<float> win;
    const float* src[2] { nullptr, nullptr };
    int len = 0;
    double hostRate = 44100, clipRate = 44100, q = 1, speed = 1, pitch = 1;
    bool loopOn = false; double loopA = 0, loopB = 0; int loopsDone = 0; bool done = true;
    Mode mode = Direct;
    float gain = 0.f, gainTarget = 1.f; bool pendingSeek = false, pendingMode = false; double pendingPos = 0;
    double pos = 0, xfPos = 0, frameStart = 0; int xfLeft = 0;
    // vocoder state
    double srcPos = 0, rpos = 0; long long streamAbs = 0;
    std::vector<cpx> x0, x1, y0, y1;
    std::vector<float> mag, phi, omega, synth, prevSynth;
    std::vector<int> peaks;
    std::array<std::vector<float>, 2> acc, stream;
    std::array<Emit, EmitRing> emits {}; int emitHead = 0, emitCount = 0;
    bool phaseInit = false; int sinceReset = 99;
};
} // namespace tl
