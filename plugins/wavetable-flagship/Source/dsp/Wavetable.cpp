#include "DspUtil.h"
#include "Wavetable.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>

namespace tessera
{

static constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

//==============================================================================
WavetableData::WavetableData (const juce::String& n, const std::vector<std::vector<float>>& frames, bool normalise)
    : name (n)
{
    numFrames = juce::jlimit (1, kMaxFrames, (int) frames.size());
    sourceFrames.resize ((size_t) numFrames);

    float peak = 0.0f;
    for (int f = 0; f < numFrames; ++f)
    {
        auto& dst = sourceFrames[(size_t) f];
        dst.assign ((size_t) kFrameSize, 0.0f);
        if (f < (int) frames.size())
        {
            const auto& src = frames[(size_t) f];
            const int n = (int) src.size();
            if (n == kFrameSize)
                std::copy (src.begin(), src.end(), dst.begin());
            else if (n > 0)
                for (int i = 0; i < kFrameSize; ++i)
                {
                    const double pos = (double) i * n / kFrameSize;
                    const int i0 = (int) pos;
                    const float fr = (float) (pos - i0);
                    dst[(size_t) i] = src[(size_t) (i0 % n)] * (1.0f - fr) + src[(size_t) ((i0 + 1) % n)] * fr;
                }
        }
        // remove DC per frame
        double dc = 0.0;
        for (auto v : dst) dc += v;
        dc /= kFrameSize;
        for (auto& v : dst) { v -= (float) dc; peak = juce::jmax (peak, std::abs (v)); }
    }

    if (normalise && peak > 1.0e-6f)
        for (auto& fr : sourceFrames)
            for (auto& v : fr) v /= peak;

    // Build mip maps through the FFT ------------------------------------------------
    data.assign ((size_t) kNumMips * (size_t) numFrames * (size_t) kStride, 0.0f);
    constexpr int order = 11;
    static_assert ((1 << order) == kFrameSize);
    juce::dsp::FFT fft (order);
    std::vector<float> spectrum ((size_t) kFrameSize * 2), work ((size_t) kFrameSize * 2);
    spectra.resize ((size_t) numFrames);

    for (int f = 0; f < numFrames; ++f)
    {
        std::fill (spectrum.begin(), spectrum.end(), 0.0f);
        std::copy (sourceFrames[(size_t) f].begin(), sourceFrames[(size_t) f].end(), spectrum.begin());
        fft.performRealOnlyForwardTransform (spectrum.data(), true);
        spectrum[0] = spectrum[1] = 0.0f; // DC
        spectral::analyse (spectrum.data(), spectra[(size_t) f]);

        for (int m = 0; m < kNumMips; ++m)
        {
            const int maxHarm = (kFrameSize / 2) >> m;
            std::copy (spectrum.begin(), spectrum.end(), work.begin());
            for (int h = maxHarm + 1; h <= kFrameSize / 2; ++h)
                work[(size_t) (2 * h)] = work[(size_t) (2 * h + 1)] = 0.0f;
            // mirror half is ignored by performRealOnlyInverseTransform except it reads 0..N
            for (int h = kFrameSize / 2 + 1; h < kFrameSize; ++h)
                work[(size_t) (2 * h)] = work[(size_t) (2 * h + 1)] = 0.0f;
            fft.performRealOnlyInverseTransform (work.data());

            float* dst = data.data() + ((size_t) m * (size_t) numFrames + (size_t) f) * (size_t) kStride;
            for (int i = 0; i < kFrameSize; ++i) dst[i] = work[(size_t) i];
            for (int g = 0; g < kGuard; ++g) dst[kFrameSize + g] = dst[g];
        }
    }
}

juce::String WavetableData::toBase64() const
{
    juce::MemoryOutputStream out;
    out.writeInt (numFrames);
    for (const auto& fr : sourceFrames)
        for (auto v : fr)
            out.writeShort ((short) juce::jlimit (-32767, 32767, (int) std::lround (v * 32767.0f)));
    juce::MemoryOutputStream z;
    {
        juce::GZIPCompressorOutputStream gz (z, 9);
        gz.write (out.getData(), out.getDataSize());
    }
    return z.getMemoryBlock().toBase64Encoding();
}

std::unique_ptr<WavetableData> WavetableData::fromBase64 (const juce::String& n, const juce::String& blob)
{
    juce::MemoryBlock mb;
    if (! mb.fromBase64Encoding (blob)) return nullptr;
    juce::MemoryInputStream raw (mb, false);
    juce::GZIPDecompressorInputStream gz (raw);
    juce::MemoryBlock plain;
    gz.readIntoMemoryBlock (plain);
    juce::MemoryInputStream in (plain, false);
    const int frames = in.readInt();
    if (frames <= 0 || frames > kMaxFrames) return nullptr;
    if ((int) plain.getSize() < 4 + frames * kFrameSize * 2) return nullptr;
    std::vector<std::vector<float>> fr ((size_t) frames, std::vector<float> ((size_t) kFrameSize));
    for (auto& f : fr)
        for (auto& v : f) v = (float) in.readShort() / 32767.0f;
    return std::make_unique<WavetableData> (n, fr, false);
}

static int estimateCycleLength (const float* x, int n, double sampleRate)
{
    // normalised autocorrelation over 20 Hz .. 2 kHz on the first ~0.2 s
    const int len = juce::jmin (n, (int) (sampleRate * 0.2));
    const int minLag = juce::jmax (8, (int) (sampleRate / 2000.0));
    const int maxLag = juce::jmin (len / 2, (int) (sampleRate / 20.0));
    int best = 0; double bestVal = 0.0;
    for (int lag = minLag; lag < maxLag; ++lag)
    {
        double acc = 0.0, e0 = 0.0, e1 = 0.0;
        for (int i = 0; i + lag < len; i += 2)
        {
            acc += x[i] * x[i + lag]; e0 += x[i] * x[i]; e1 += x[i + lag] * x[i + lag];
        }
        const double v = acc / std::sqrt (e0 * e1 + 1.0e-12);
        if (v > bestVal + 0.01) { bestVal = v; best = lag; }
    }
    return bestVal > 0.6 ? best : 0;
}

std::unique_ptr<WavetableData> WavetableData::fromAudioBuffer (const juce::String& n, const juce::AudioBuffer<float>& buffer, double sampleRate, int cycleLength)
{
    const int len = buffer.getNumSamples();
    if (len < 16) return nullptr;
    std::vector<float> mono ((size_t) len, 0.0f);
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        for (int i = 0; i < len; ++i) mono[(size_t) i] += buffer.getSample (c, i) / (float) buffer.getNumChannels();

    if (cycleLength <= 0)
    {
        if (len % kFrameSize == 0 && len / kFrameSize <= kMaxFrames) cycleLength = kFrameSize;
        else if (len <= 4096) cycleLength = len;
        else cycleLength = estimateCycleLength (mono.data(), len, sampleRate);
        if (cycleLength <= 0) cycleLength = kFrameSize;
    }

    const int totalCycles = juce::jmax (1, len / cycleLength);
    const int frames = juce::jmin (kMaxFrames, totalCycles);
    std::vector<std::vector<float>> fr ((size_t) frames);
    for (int f = 0; f < frames; ++f)
    {
        const int cycleIndex = frames == 1 ? 0 : (int) std::lround ((double) f * (totalCycles - 1) / (frames - 1));
        const int start = cycleIndex * cycleLength;
        fr[(size_t) f].assign (mono.begin() + start, mono.begin() + juce::jmin (len, start + cycleLength));
    }
    return std::make_unique<WavetableData> (n, fr, true);
}

std::unique_ptr<WavetableData> WavetableData::fromAudioFile (const juce::File& file, int cycleLength)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return nullptr;
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) kFrameSize * kMaxFrames * 4);
    juce::AudioBuffer<float> buf ((int) reader->numChannels, len);
    reader->read (&buf, 0, len, 0, true, true);
    return fromAudioBuffer (file.getFileNameWithoutExtension(), buf, reader->sampleRate, cycleLength);
}

bool WavetableData::exportToWav (const juce::File& file) const
{
    juce::AudioBuffer<float> buf (1, numFrames * kFrameSize);
    for (int f = 0; f < numFrames; ++f)
        buf.copyFrom (0, f * kFrameSize, sourceFrames[(size_t) f].data(), kFrameSize);
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
    if (os == nullptr) return false;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), 48000.0, 1, 24, {}, 0));
    if (w == nullptr) return false;
    os.release();
    return w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}

//==============================================================================
// Factory tables
//==============================================================================
namespace
{
    using Frame = std::vector<float>;
    constexpr int N = WavetableData::kFrameSize;

    float naiveSaw (float x)   { return 2.0f * x - 1.0f; }
    float naiveSquare (float x){ return x < 0.5f ? 1.0f : -1.0f; }
    float naiveTri (float x)   { return 1.0f - 4.0f * std::abs (x - 0.5f); }

    Frame additive (const std::function<float (int harmonic)>& amp, int maxHarm = 512, const std::function<float (int)>& phase = nullptr)
    {
        Frame f ((size_t) N, 0.0f);
        for (int h = 1; h <= maxHarm; ++h)
        {
            const float a = amp (h);
            if (std::abs (a) < 1.0e-5f) continue;
            const float ph = phase ? phase (h) : 0.0f;
            for (int i = 0; i < N; ++i)
                f[(size_t) i] += a * std::sin (kTwoPi * (float) h * (float) i / N + ph);
        }
        return f;
    }

    Frame timeDomain (const std::function<float (float x)>& fn)
    {
        Frame f ((size_t) N);
        for (int i = 0; i < N; ++i) f[(size_t) i] = fn ((float) i / N);
        return f;
    }

    std::vector<Frame> morph (int frames, const std::function<Frame (float t)>& make)
    {
        std::vector<Frame> out ((size_t) frames);
        for (int i = 0; i < frames; ++i) out[(size_t) i] = make (frames == 1 ? 0.0f : (float) i / (frames - 1));
        return out;
    }

    std::vector<Frame> crossfade (const std::vector<Frame>& keys, int frames)
    {
        return morph (frames, [&] (float t)
        {
            const float pos = t * (float) (keys.size() - 1);
            const int k = juce::jmin ((int) pos, (int) keys.size() - 2);
            const float fr = pos - (float) k;
            Frame f ((size_t) N);
            for (int i = 0; i < N; ++i) f[(size_t) i] = keys[(size_t) k][(size_t) i] * (1.0f - fr) + keys[(size_t) k + 1][(size_t) i] * fr;
            return f;
        });
    }

    // formant amplitude envelope, sum of gaussians on a log-frequency scale
    float formantGain (float hz, const float* freqs, const float* gains, const float* bw, int n)
    {
        float g = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float d = (hz - freqs[i]) / bw[i];
            g += gains[i] * std::exp (-0.5f * d * d);
        }
        return g;
    }

    Frame vowel (int vowelIndex, float blendToNext)
    {
        // F1, F2, F3 (Hz) for a, e, i, o, u
        static const float F[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 300, 2300, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        static const float G[3] = { 1.0f, 0.6f, 0.3f };
        static const float B[3] = { 90, 110, 160 };
        const int a = juce::jlimit (0, 4, vowelIndex), b = juce::jlimit (0, 4, vowelIndex + 1);
        float fr[3];
        for (int i = 0; i < 3; ++i) fr[i] = F[a][i] + (F[b][i] - F[a][i]) * blendToNext;
        const float f0 = 110.0f;
        return additive ([&] (int h) { return formantGain (f0 * (float) h, fr, G, B, 3) / std::sqrt ((float) h); }, 60);
    }

    struct Def
    {
        const char* name;
        const char* category;
        std::function<std::vector<Frame>()> build;
    };

    const std::vector<Def>& defs()
    {
        static const std::vector<Def> d = {
            { "Basic Shapes", "Basic", []
              {
                  std::vector<Frame> keys { timeDomain ([] (float x) { return std::sin (kTwoPi * x); }),
                                            timeDomain (naiveTri), timeDomain (naiveSaw), timeDomain (naiveSquare) };
                  return crossfade (keys, 64);
              } },
            { "Sine to Saw", "Basic", [] { return morph (64, [] (float t) { return additive ([t] (int h) { return h == 1 ? 1.0f : std::pow (t, 0.5f + (float) h * 0.05f) / (float) h; }); }); } },
            { "Pulse Width", "Basic", [] { return morph (64, [] (float t) { const float w = 0.5f - 0.47f * t; return timeDomain ([w] (float x) { return x < w ? 1.0f : -1.0f; }); }); } },
            { "Triangle Fold", "Basic", [] { return morph (64, [] (float t) { const float g = 1.0f + 6.0f * t; return timeDomain ([g] (float x) { return std::sin (juce::MathConstants<float>::halfPi * g * naiveTri (x)); }); }); } },
            { "Analog Saw", "Analog", [] { return morph (32, [] (float t) { return additive ([t] (int h) { const float lp = 1.0f / (1.0f + std::pow ((float) h / (4.0f + 200.0f * (1.0f - t)), 2.0f)); return lp / (float) h; }); }); } },
            { "Analog Square", "Analog", [] { return morph (32, [] (float t) { return additive ([t] (int h) { if (h % 2 == 0) return 0.0f; const float lp = 1.0f / (1.0f + std::pow ((float) h / (3.0f + 150.0f * (1.0f - t)), 2.0f)); return lp / (float) h; }); }); } },
            { "Hard Sync", "Analog", [] { return morph (64, [] (float t) { const float r = 1.0f + 7.0f * t; return timeDomain ([r] (float x) { const float p = std::fmod (x * r, 1.0f); return naiveSaw (p) * (1.0f - x * 0.3f); }); }); } },
            { "Sync Square", "Analog", [] { return morph (64, [] (float t) { const float r = 1.0f + 5.0f * t; return timeDomain ([r] (float x) { return naiveSquare (std::fmod (x * r, 1.0f)); }); }); } },
            { "Odd Harmonics", "Harmonic", [] { return morph (32, [] (float t) { const int n = 1 + (int) (t * 31.0f); return additive ([n] (int h) { return (h % 2 == 1 && h <= 2 * n - 1) ? 1.0f / (float) h : 0.0f; }); }); } },
            { "Even Harmonics", "Harmonic", [] { return morph (32, [] (float t) { const int n = (int) (t * 31.0f); return additive ([n] (int h) { return h == 1 ? 1.0f : ((h % 2 == 0 && h <= 2 * n) ? 1.0f / (float) h : 0.0f); }); }); } },
            { "Harmonic Sweep", "Harmonic", [] { return morph (64, [] (float t) { const float c = 1.0f + 47.0f * t; return additive ([c] (int h) { const float d = ((float) h - c) / 1.5f; return (h == 1 ? 0.5f : 0.0f) + std::exp (-d * d); }, 64); }); } },
            { "Organ Drawbars", "Harmonic", []
              {
                  const int bars[9] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
                  return morph (32, [&bars] (float t)
                  {
                      return additive ([t, &bars] (int h)
                      {
                          for (int b = 0; b < 9; ++b)
                              if (bars[b] == h) return juce::jlimit (0.0f, 1.0f, t * 9.0f - (float) b + 1.0f) * (b == 0 ? 1.0f : 0.7f);
                          return 0.0f;
                      }, 16);
                  });
              } },
            { "Bell Partials", "Harmonic", [] { return morph (32, [] (float t) { return additive ([t] (int h) { static const int p[] = { 1, 3, 5, 7, 9, 12, 15, 19, 24, 31 }; for (int i = 0; i < 10; ++i) if (p[i] == h) return std::pow (0.75f, (float) i) * (i == 0 ? 1.0f : t); return 0.0f; }, 32); }); } },
            { "FM 1:1", "FM", [] { return morph (64, [] (float t) { const float idx = t * 8.0f; return timeDomain ([idx] (float x) { return std::sin (kTwoPi * x + idx * std::sin (kTwoPi * x)); }); }); } },
            { "FM 1:2", "FM", [] { return morph (64, [] (float t) { const float idx = t * 6.0f; return timeDomain ([idx] (float x) { return std::sin (kTwoPi * x + idx * std::sin (2.0f * kTwoPi * x)); }); }); } },
            { "FM 2:1", "FM", [] { return morph (64, [] (float t) { const float idx = t * 6.0f; return timeDomain ([idx] (float x) { return std::sin (2.0f * kTwoPi * x + idx * std::sin (kTwoPi * x)); }); }); } },
            { "FM 1:7 Metal", "FM", [] { return morph (64, [] (float t) { const float idx = t * 4.0f; return timeDomain ([idx] (float x) { return std::sin (kTwoPi * x + idx * std::sin (7.0f * kTwoPi * x)); }); }); } },
            { "FM Feedback", "FM", []
              {
                  return morph (64, [] (float t)
                  {
                      const float fb = t * 1.5f;
                      Frame f ((size_t) N); float y = 0.0f;
                      for (int pass = 0; pass < 2; ++pass)
                          for (int i = 0; i < N; ++i) { y = std::sin (kTwoPi * (float) i / N + fb * y); f[(size_t) i] = y; }
                      return f;
                  });
              } },
            { "Phase Distortion", "Digital", [] { return morph (64, [] (float t) { const float k = 0.5f - 0.48f * t; return timeDomain ([k] (float x) { const float p = x < k ? 0.5f * x / k : 0.5f + 0.5f * (x - k) / (1.0f - k); return std::cos (kTwoPi * p); }); }); } },
            { "Bit Steps", "Digital", [] { return morph (32, [] (float t) { const float steps = std::pow (2.0f, 6.0f - 5.0f * t); return timeDomain ([steps] (float x) { return std::round (std::sin (kTwoPi * x) * steps) / steps; }); }); } },
            { "Chebyshev", "Digital", [] { return morph (32, [] (float t) { const int order = 1 + (int) (t * 15.0f); return timeDomain ([order] (float x) { return std::cos ((float) order * std::acos (std::sin (kTwoPi * x))); }); }); } },
            { "Digital Harsh", "Digital", []
              {
                  juce::Random r (42);
                  std::vector<float> ph (512); for (auto& p : ph) p = r.nextFloat() * kTwoPi;
                  return morph (32, [ph] (float t) { return additive ([t] (int h) { return 1.0f / std::pow ((float) h, 1.2f - 0.6f * t); }, 256, [ph, t] (int h) { return ph[(size_t) h] * t; }); });
              } },
            { "Glitch Steps", "Digital", []
              {
                  return morph (32, [] (float t)
                  {
                      juce::Random r (7 + (int) (t * 31.0f));
                      const int steps = 4 + (int) (t * 28.0f);
                      std::vector<float> v ((size_t) steps); for (auto& s : v) s = r.nextFloat() * 2.0f - 1.0f;
                      return timeDomain ([v, steps] (float x) { return v[(size_t) juce::jmin (steps - 1, (int) (x * (float) steps))]; });
                  });
              } },
            { "Vowels", "Vocal", [] { return morph (64, [] (float t) { const float p = t * 4.0f; const int v = juce::jmin (3, (int) p); return vowel (v, p - (float) v); }); } },
            { "Choir", "Vocal", []
              {
                  return morph (32, [] (float t)
                  {
                      const float fr[4] = { 500.0f + 200.0f * t, 1000.0f + 600.0f * t, 2600.0f, 3400.0f };
                      const float g[4] = { 1.0f, 0.7f, 0.25f, 0.15f }, bw[4] = { 120, 140, 200, 250 };
                      return additive ([&] (int h) { return formantGain (130.0f * (float) h, fr, g, bw, 4) / std::sqrt ((float) h); }, 40);
                  });
              } },
            { "Talk Box", "Vocal", [] { return morph (64, [] (float t) { const float p = std::fmod (t * 8.0f, 4.0f); const int v = juce::jmin (3, (int) p); return vowel (v, p - (float) v); }); } },
            { "Resonant Sweep", "Spectral", [] { return morph (64, [] (float t) { const float c = 2.0f + 60.0f * t * t; return additive ([c] (int h) { const float d = ((float) h - c) / (1.0f + c * 0.08f); return 1.0f / (float) h + 0.6f * std::exp (-d * d); }, 128); }); } },
            { "Comb Spectrum", "Spectral", [] { return morph (64, [] (float t) { const float k = 2.0f + 14.0f * t; return additive ([k] (int h) { return std::abs (std::cos (juce::MathConstants<float>::pi * (float) h / k)) / (float) h; }, 256); }); } },
            { "Spectral Tilt", "Spectral", [] { return morph (32, [] (float t) { const float e = 2.5f - 2.2f * t; return additive ([e] (int h) { return 1.0f / std::pow ((float) h, e); }, 512); }); } },
            { "Prime Partials", "Spectral", [] { return morph (32, [] (float t) { return additive ([t] (int h) { if (h < 2 && h != 1) return 0.0f; for (int d = 2; d * d <= h; ++d) if (h % d == 0) return 0.0f; return h == 1 ? 1.0f : t / std::sqrt ((float) h); }, 128); }); } },
            { "Sine Fold", "Organic", [] { return morph (64, [] (float t) { const float g = 1.0f + 9.0f * t; return timeDomain ([g] (float x) { return std::sin (g * std::sin (kTwoPi * x)); }); }); } },
            { "Random Walk", "Organic", []
              {
                  juce::Random r (1234);
                  std::vector<std::vector<float>> amps (5, std::vector<float> (48));
                  for (auto& a : amps) for (int h = 0; h < 48; ++h) a[(size_t) h] = r.nextFloat() / (1.0f + (float) h * 0.3f);
                  return morph (64, [amps] (float t)
                  {
                      const float p = t * 4.0f; const int k = juce::jmin (3, (int) p); const float f = p - (float) k;
                      return additive ([&] (int h) { return amps[(size_t) k][(size_t) h - 1] * (1 - f) + amps[(size_t) k + 1][(size_t) h - 1] * f; }, 48);
                  });
              } },
            { "Hollow Pulse", "Organic", [] { return morph (32, [] (float t) { const float w = 0.1f + 0.4f * t; return additive ([w] (int h) { return std::sin (juce::MathConstants<float>::pi * (float) h * w) / (float) h * (h % 3 == 0 ? 0.2f : 1.0f); }, 256); }); } },
            { "Reed", "Organic", [] { return morph (32, [] (float t) { return additive ([t] (int h) { const float odd = (h % 2 == 1) ? 1.0f : 0.35f + 0.5f * t; return odd / std::pow ((float) h, 1.3f - 0.4f * t) * std::exp (-(float) h * 0.02f); }, 128); }); } },
            { "Growl", "Bass", []
              {
                  return morph (64, [] (float t)
                  {
                      const float idx = 1.0f + 5.0f * t, fold = 1.0f + 3.0f * t;
                      return timeDomain ([idx, fold] (float x) { const float fm = std::sin (kTwoPi * x + idx * std::sin (2.0f * kTwoPi * x)); return std::tanh (fold * fm) ; });
                  });
              } },
            { "Reese Stack", "Bass", [] { return morph (32, [] (float t) { return additive ([t] (int h) { return (1.0f / (float) h) * (1.0f + t * std::sin ((float) h * 0.7f)); }, 256); }); } },
            { "Sub Harmonics", "Bass", [] { return morph (32, [] (float t) { return additive ([t] (int h) { return h == 1 ? 1.0f : (h <= 1 + (int) (t * 8.0f) ? 0.5f / (float) h : 0.0f); }, 16); }); } },
        };
        return d;
    }
}

namespace FactoryTables
{
    juce::StringArray getNames()      { juce::StringArray s; for (auto& d : defs()) s.add (d.name); return s; }
    juce::StringArray getCategories() { juce::StringArray s; for (auto& d : defs()) s.add (d.category); return s; }
    int indexOf (const juce::String& name) { return getNames().indexOf (name); }

    std::unique_ptr<WavetableData> create (int index)
    {
        const auto& d = defs();
        if (index < 0 || index >= (int) d.size()) return nullptr;
        auto t = std::make_unique<WavetableData> (d[(size_t) index].name, d[(size_t) index].build(), true);
        t->factoryId = d[(size_t) index].name;
        return t;
    }

    std::unique_ptr<WavetableData> createByName (const juce::String& name)
    {
        return create (indexOf (name));
    }

    //--------------------------------------------------------------------------
    // Tiny expression evaluator for the formula generator
    //--------------------------------------------------------------------------
    struct Expr
    {
        enum Op { Num, VarX, VarY, Add, Sub, Mul, Div, Pow, Neg, Func1, Func2 };
        Op op = Num; double value = 0; int func = 0;
        std::unique_ptr<Expr> a, b;

        double eval (double x, double y) const
        {
            switch (op)
            {
                case Num: return value;
                case VarX: return x;
                case VarY: return y;
                case Add: return a->eval (x, y) + b->eval (x, y);
                case Sub: return a->eval (x, y) - b->eval (x, y);
                case Mul: return a->eval (x, y) * b->eval (x, y);
                case Div: { const double d = b->eval (x, y); return std::abs (d) < 1e-12 ? 0.0 : a->eval (x, y) / d; }
                case Pow: return std::pow (a->eval (x, y), b->eval (x, y));
                case Neg: return -a->eval (x, y);
                case Func1:
                {
                    const double v = a->eval (x, y);
                    const double ph = v - std::floor (v);
                    switch (func)
                    {
                        case 0: return std::sin (v);   case 1: return std::cos (v);   case 2: return std::tan (v);
                        case 3: return std::abs (v);   case 4: return std::sqrt (std::abs (v)); case 5: return std::exp (v);
                        case 6: return std::log (std::abs (v) + 1e-12); case 7: return std::floor (v); case 8: return std::ceil (v);
                        case 9: return 2.0 * ph - 1.0;                       // saw(x) with period 1
                        case 10: return ph < 0.5 ? 1.0 : -1.0;               // sqr(x)
                        case 11: return 1.0 - 4.0 * std::abs (ph - 0.5);     // tri(x)
                        case 12: return v > 0 ? 1.0 : (v < 0 ? -1.0 : 0.0);  // sign
                        case 13: return std::tanh (v);
                        case 14: return std::round (v);
                        case 15: { auto s = std::sin (v * 12.9898) * 43758.5453; return 2.0 * (s - std::floor (s)) - 1.0; } // rand(seed)
                        default: return v;
                    }
                }
                case Func2:
                {
                    const double u = a->eval (x, y), v = b->eval (x, y);
                    switch (func)
                    {
                        case 0: return std::min (u, v); case 1: return std::max (u, v); case 2: return std::pow (u, v);
                        case 3: { const double ph = u - std::floor (u); return ph < v ? 1.0 : -1.0; } // pulse(x, width)
                        case 4: return std::fmod (u, v == 0 ? 1.0 : v);
                        default: return u;
                    }
                }
            }
            return 0.0;
        }
    };

    struct Parser
    {
        juce::String s; int p = 0; juce::String error;

        void skip() { while (p < s.length() && juce::CharacterFunctions::isWhitespace (s[p])) ++p; }
        bool accept (juce::juce_wchar c) { skip(); if (p < s.length() && s[p] == c) { ++p; return true; } return false; }

        std::unique_ptr<Expr> make (Expr::Op op, std::unique_ptr<Expr> a = {}, std::unique_ptr<Expr> b = {})
        {
            auto e = std::make_unique<Expr>(); e->op = op; e->a = std::move (a); e->b = std::move (b); return e;
        }

        std::unique_ptr<Expr> parseExpr()
        {
            auto l = parseTerm();
            for (;;)
            {
                if (accept ('+')) l = make (Expr::Add, std::move (l), parseTerm());
                else if (accept ('-')) l = make (Expr::Sub, std::move (l), parseTerm());
                else return l;
            }
        }
        std::unique_ptr<Expr> parseTerm()
        {
            auto l = parseUnary();
            for (;;)
            {
                if (accept ('*')) l = make (Expr::Mul, std::move (l), parseUnary());
                else if (accept ('/')) l = make (Expr::Div, std::move (l), parseUnary());
                else return l;
            }
        }
        std::unique_ptr<Expr> parseUnary()
        {
            if (accept ('-')) return make (Expr::Neg, parseUnary());
            if (accept ('+')) return parseUnary();
            auto base = parsePrimary();
            if (accept ('^')) return make (Expr::Pow, std::move (base), parseUnary());
            return base;
        }
        std::unique_ptr<Expr> parsePrimary()
        {
            skip();
            if (accept ('('))
            {
                auto e = parseExpr();
                if (! accept (')')) error = "missing )";
                return e;
            }
            if (p < s.length() && (juce::CharacterFunctions::isDigit (s[p]) || s[p] == '.'))
            {
                int start = p;
                while (p < s.length() && (juce::CharacterFunctions::isDigit (s[p]) || s[p] == '.')) ++p;
                auto e = make (Expr::Num); e->value = s.substring (start, p).getDoubleValue(); return e;
            }
            if (p < s.length() && juce::CharacterFunctions::isLetter (s[p]))
            {
                int start = p;
                while (p < s.length() && juce::CharacterFunctions::isLetterOrDigit (s[p])) ++p;
                const auto id = s.substring (start, p).toLowerCase();
                if (id == "x") return make (Expr::VarX);
                if (id == "y") return make (Expr::VarY);
                if (id == "pi") { auto e = make (Expr::Num); e->value = juce::MathConstants<double>::pi; return e; }
                if (id == "e") { auto e = make (Expr::Num); e->value = juce::MathConstants<double>::euler; return e; }
                static const juce::StringArray f1 { "sin", "cos", "tan", "abs", "sqrt", "exp", "log", "floor", "ceil", "saw", "sqr", "tri", "sign", "tanh", "round", "rand" };
                static const juce::StringArray f2 { "min", "max", "pow", "pulse", "mod" };
                if (! accept ('(')) { error = "expected ( after " + id; return make (Expr::Num); }
                auto a = parseExpr();
                if (f2.contains (id))
                {
                    if (! accept (',')) { error = id + " needs two arguments"; return make (Expr::Num); }
                    auto b = parseExpr();
                    if (! accept (')')) error = "missing )";
                    auto e = make (Expr::Func2, std::move (a), std::move (b)); e->func = f2.indexOf (id); return e;
                }
                if (! accept (')')) error = "missing )";
                if (! f1.contains (id)) { error = "unknown function " + id; return make (Expr::Num); }
                auto e = make (Expr::Func1, std::move (a)); e->func = f1.indexOf (id); return e;
            }
            error = "unexpected character at " + juce::String (p + 1);
            return make (Expr::Num);
        }
    };

    std::unique_ptr<WavetableData> fromFormula (const juce::String& formula, int numFrames, juce::String& error)
    {
        Parser parser; parser.s = formula;
        auto expr = parser.parseExpr();
        parser.skip();
        if (parser.error.isEmpty() && parser.p < formula.length()) parser.error = "unexpected text at " + juce::String (parser.p + 1);
        if (parser.error.isNotEmpty()) { error = parser.error; return nullptr; }

        numFrames = juce::jlimit (1, WavetableData::kMaxFrames, numFrames);
        std::vector<Frame> frames ((size_t) numFrames, Frame ((size_t) N));
        for (int f = 0; f < numFrames; ++f)
        {
            const double y = numFrames == 1 ? 0.0 : (double) f / (numFrames - 1);
            for (int i = 0; i < N; ++i)
            {
                const double v = expr->eval ((double) i / N, y);
                frames[(size_t) f][(size_t) i] = isFiniteSafe (v) ? (float) juce::jlimit (-1.0e3, 1.0e3, v) : 0.0f;
            }
        }
        auto t = std::make_unique<WavetableData> ("Formula", frames, true);
        return t;
    }
}

} // namespace tessera
