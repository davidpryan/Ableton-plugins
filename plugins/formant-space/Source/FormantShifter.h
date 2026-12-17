#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>

// Spectral-envelope formant shifter (cepstral envelope, pitch preserved).
// STFT 2048 / hop 512 (75% overlap). Latency = kFFT samples.
class FormantShifter
{
public:
    static constexpr int kOrder = 11, kFFT = 1 << kOrder, kHop = kFFT / 4, kBins = kFFT / 2 + 1;
    static constexpr int latency() { return kFFT; }

    FormantShifter() : fft (kOrder)
    {
        window.resize (kFFT);
        for (int i = 0; i < kFFT; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) kFFT);
        // Hann^2 with 4x overlap sums to 1.5
        norm = 1.0f / 1.5f;
        reset();
    }

    void reset()
    {
        inBuf.assign (kFFT, 0.f); outBuf.assign (kFFT * 2, 0.f);
        pos = 0; outRead = 0;
        work.assign (kFFT * 2, 0.f); scratch.assign (kFFT * 2, 0.f); cep.assign (kFFT * 2, 0.f); env.assign (kBins, 1.f);
        tmpSpec.assign (kFFT * 2, 0.f); // preallocated: frame() must not allocate on the audio thread
    }

    // Cheap to call per sample: the ratio (std::pow) is only computed once per STFT frame.
    void setShiftSemitones (float st) { semis = st; }
    // Cepstral lifter length in quefrency bins; scale with sample rate so the envelope
    // resolution in Hz stays the same (40 bins @ 44.1 kHz).
    void setLifter (int q) { lifter = juce::jlimit (8, 256, q); }

    float process (float x)
    {
        inBuf[(size_t) pos] = x;
        float y = outBuf[(size_t) outRead];
        outBuf[(size_t) outRead] = 0.f;
        outRead = (outRead + 1) % (int) outBuf.size();
        if (++pos % kHop == 0) { frame(); }
        if (pos == kFFT) pos = 0;
        return y;
    }

private:
    void frame()
    {
        // gather latest kFFT samples in order
        for (int i = 0; i < kFFT; ++i)
            work[(size_t) (2 * i)] = inBuf[(size_t) ((pos + i) % kFFT)] * window[(size_t) i], work[(size_t) (2 * i + 1)] = 0.f;
        run (work, false);

        // log magnitude -> cepstrum
        for (int i = 0; i < kFFT; ++i)
        {
            int k = i <= kFFT / 2 ? i : kFFT - i;
            float re = work[(size_t) (2 * k)], im = work[(size_t) (2 * k + 1)];
            cep[(size_t) (2 * i)] = std::log (std::sqrt (re * re + im * im) + 1e-7f);
            cep[(size_t) (2 * i + 1)] = 0.f;
        }
        run (cep, true);
        // lifter (keep low quefrencies, symmetric), scale by 1/N applied by JUCE inverse
        for (int i = 0; i < kFFT; ++i)
        {
            int q = i <= kFFT / 2 ? i : kFFT - i;
            float w = q < lifter ? 1.f : (q < lifter + 8 ? 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (q - lifter) / 8.f) : 0.f);
            cep[(size_t) (2 * i)] *= w; cep[(size_t) (2 * i + 1)] = 0.f;
        }
        run (cep, false);
        for (int k = 0; k < kBins; ++k) env[(size_t) k] = std::exp (cep[(size_t) (2 * k)]);

        // warp envelope: Y(k) = X(k)/E(k) * E(k/ratio)
        const float ratio = std::pow (2.0f, semis / 12.0f);
        std::vector<float>& tmp = tmpSpec; std::fill (tmp.begin(), tmp.end(), 0.f);
        for (int k = 0; k < kBins; ++k)
        {
            float src = (float) k / ratio;
            // Shifting down reads the envelope beyond Nyquist: hold the last bin instead of
            // returning ~0 gain (which would wipe out the top of the spectrum).
            float e2 = env[(size_t) (kBins - 1)];
            if (src < (float) (kBins - 1))
            {
                int i0 = (int) src; float f = src - (float) i0;
                e2 = env[(size_t) i0] * (1.f - f) + env[(size_t) (i0 + 1)] * f;
            }
            float g = juce::jlimit (0.f, 30.f, e2 / (env[(size_t) k] + 1e-9f));
            tmp[(size_t) (2 * k)] = work[(size_t) (2 * k)] * g;
            tmp[(size_t) (2 * k + 1)] = work[(size_t) (2 * k + 1)] * g;
        }
        for (int k = 1; k < kFFT / 2; ++k)
        {
            tmp[(size_t) (2 * (kFFT - k))] = tmp[(size_t) (2 * k)];
            tmp[(size_t) (2 * (kFFT - k) + 1)] = -tmp[(size_t) (2 * k + 1)];
        }
        tmp[1] = 0.f; tmp[(size_t) (2 * (kFFT / 2) + 1)] = 0.f;
        run (tmp, true);

        // overlap-add; output frame starts at outRead (aligned so total latency == kFFT)
        int n = (int) outBuf.size();
        for (int i = 0; i < kFFT; ++i)
            outBuf[(size_t) ((outRead + i) % n)] += tmp[(size_t) (2 * i)] * window[(size_t) i] * norm;
    }

    // JUCE's fallback FFT does not support in-place transforms, so go through a scratch buffer.
    void run (std::vector<float>& d, bool inverse)
    {
        fft.perform (reinterpret_cast<const juce::dsp::Complex<float>*> (d.data()), reinterpret_cast<juce::dsp::Complex<float>*> (scratch.data()), inverse);
        std::copy (scratch.begin(), scratch.begin() + (long) (2 * kFFT), d.begin());
    }
    std::vector<float> scratch;
    juce::dsp::FFT fft;
    std::vector<float> window, inBuf, outBuf, work, cep, env, tmpSpec;
    int pos = 0, outRead = 0, lifter = 40;
    float semis = 0.f, norm = 1.f;
};
