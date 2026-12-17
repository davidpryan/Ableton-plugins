#include "Oscillator.h"
#include <cmath>

namespace tessera
{

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr int kFS = WavetableData::kFrameSize;

    inline float fract (float x) noexcept { return x - std::floor (x); }

    inline float readLinear (const float* f, float ph) noexcept
    {
        const float x = ph * (float) kFS;
        const int i = juce::jlimit (0, kFS - 1, (int) x);
        const float fr = x - (float) i;
        return f[i] + fr * (f[i + 1] - f[i]);
    }

    template <int N>
    inline float readHermiteN (const float* f, float ph) noexcept
    {
        const float x = ph * (float) N;
        const int i = juce::jlimit (0, N - 1, (int) x);
        const float t = x - (float) i;
        const float xm1 = f[i == 0 ? N - 1 : i - 1], x0 = f[i], x1 = f[i + 1], x2 = f[i + 2];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    inline float readHermite (const float* f, float ph) noexcept
    {
        return readHermiteN<kFS> (f, ph);
    }

    inline float readLinear1024 (const float* f, float ph) noexcept
    {
        const float x = ph * (float) spectral::kCycle;
        const int i = juce::jlimit (0, spectral::kCycle - 1, (int) x);
        const float fr = x - (float) i;
        return f[i] + fr * (f[i + 1] - f[i]);
    }

    /** Extra harmonic content a warp adds, used to pick a darker mip so warps do not alias. */
    inline float warpHarmonicFactor (WarpMode m, float a) noexcept
    {
        switch (m)
        {
            case WarpMode::Sync: case WarpMode::WindowSync: return 1.0f + 15.0f * a;
            case WarpMode::BendPlus: case WarpMode::BendMinus: case WarpMode::BendBoth: case WarpMode::Squeeze: return 1.0f + 3.0f * a;
            case WarpMode::Pwm: return 1.0f / (1.0f - 0.95f * a);
            case WarpMode::Asym: return 1.0f / (1.0f - 0.9f * a);
            case WarpMode::FM: return 1.0f + 6.0f * a;
            case WarpMode::PhaseDist: return 1.0f + 2.0f * a;
            default: return 1.0f;
        }
    }

    inline float bendCurve (float p, float a) noexcept
    {
        // exponent > 1 pulls the waveform towards the end of the cycle
        return std::pow (p, 1.0f + 4.0f * a);
    }

    /** Applies a phase-domain warp. Sets `gain` for warps that also shape amplitude. */
    inline float warpPhase (WarpMode m, float p, float a, float fm, float& gain) noexcept
    {
        switch (m)
        {
            case WarpMode::Off: return p;
            case WarpMode::Sync: return fract (p * (1.0f + 15.0f * a));
            case WarpMode::WindowSync:
                gain *= std::sin (kPi * p);
                return fract (p * (1.0f + 15.0f * a));
            case WarpMode::BendPlus: return 1.0f - bendCurve (1.0f - p, a);
            case WarpMode::BendMinus: return bendCurve (p, a);
            case WarpMode::BendBoth:
                return p < 0.5f ? 0.5f * bendCurve (2.0f * p, a) : 1.0f - 0.5f * bendCurve (2.0f - 2.0f * p, a);
            case WarpMode::Pwm:
            {
                const float w = 1.0f - 0.95f * a;
                if (p < w) return p / w;
                gain = 0.0f; return 0.0f;
            }
            case WarpMode::Asym:
            {
                const float m2 = 0.5f + 0.45f * a;
                return p < m2 ? 0.5f * p / m2 : 0.5f + 0.5f * (p - m2) / (1.0f - m2);
            }
            case WarpMode::Flip:
                if (p < a) gain = -gain;
                return p;
            case WarpMode::Mirror:
            {
                const float mirrored = p < 0.5f ? p : 1.0f - p;
                return p + (mirrored - p) * a;
            }
            case WarpMode::Squeeze:
            {
                const float c = 2.0f * p - 1.0f;
                const float s = std::pow (std::abs (c), 1.0f + 3.0f * a);
                return 0.5f + 0.5f * (c < 0.0f ? -s : s);
            }
            case WarpMode::Quantize:
            {
                if (a <= 0.001f) return p;
                const float steps = 2.0f + std::pow (1.0f - a, 3.0f) * 254.0f;
                return std::floor (p * steps) / steps;
            }
            case WarpMode::FM: return fract (p + a * 1.5f * fm);
            case WarpMode::AM: gain *= 1.0f - a + a * (0.5f + 0.5f * fm); return p;
            case WarpMode::RM: gain *= 1.0f - a + a * fm; return p;
            case WarpMode::PhaseDist: return fract (p + a * 0.25f * std::sin (2.0f * kPi * p));
        }
        return p;
    }

    struct HannTable
    {
        std::array<float, 513> t;
        HannTable() { for (int i = 0; i <= 512; ++i) t[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / 512.0f); }
        float operator() (float x) const noexcept { const float f = juce::jlimit (0.0f, 1.0f, x) * 512.0f; const int i = juce::jmin (511, (int) f); return t[(size_t) i] + (f - (float) i) * (t[(size_t) i + 1] - t[(size_t) i]); }
    };
    const HannTable& hann() { static HannTable h; return h; }

    inline void panGains (float pan, float& l, float& r) noexcept
    {
        // equal power, unity at centre
        const float a = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * 0.25f * kPi;
        l = std::cos (a) * juce::MathConstants<float>::sqrt2;
        r = std::sin (a) * juce::MathConstants<float>::sqrt2;
    }
}

//==============================================================================
std::unique_ptr<SampleData> SampleData::fromFile (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr) return nullptr;
    auto s = std::make_unique<SampleData>();
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 60.0));
    s->buffer.setSize (juce::jmin (2, (int) reader->numChannels), len);
    reader->read (&s->buffer, 0, len, 0, true, s->buffer.getNumChannels() > 1);
    s->sampleRate = reader->sampleRate;
    s->name = f.getFileNameWithoutExtension();
    s->filePath = f.getFullPathName();
    const float peak = s->buffer.getMagnitude (0, len);
    if (peak > 1.0e-5f) s->buffer.applyGain (0.9f / peak);
    return s;
}

static std::unique_ptr<SampleData> generateBuiltIn();

std::unique_ptr<SampleData> SampleData::createBuiltIn()
{
    // generated once, then copied (generation takes a few tens of milliseconds)
    static const std::unique_ptr<SampleData> master = generateBuiltIn();
    auto s = std::make_unique<SampleData>();
    s->name = master->name;
    s->sampleRate = master->sampleRate;
    s->rootNote = master->rootNote;
    s->buffer.makeCopyOf (master->buffer);
    return s;
}

static std::unique_ptr<SampleData> generateBuiltIn()
{
    // A 4 second evolving harmonic texture at C4, useful for granular playback out of the box.
    auto s = std::make_unique<SampleData>();
    s->name = "Glass Drone (built-in)";
    s->sampleRate = 48000.0;
    const int len = 48000 * 4;
    s->buffer.setSize (2, len);
    const float f0 = 261.6256f;
    juce::Random r (99);
    float lp = 0.0f;
    for (int i = 0; i < len; ++i)
    {
        const float t = (float) i / 48000.0f;
        float l = 0.0f, rr = 0.0f;
        for (int h = 1; h <= 12; ++h)
        {
            const float amp = (1.0f / (float) h) * (0.5f + 0.5f * std::sin (t * (0.3f + 0.17f * (float) h) + (float) h));
            const float detune = 1.0f + 0.0015f * std::sin (t * 0.7f * (float) h);
            l += amp * std::sin (2.0f * kPi * f0 * (float) h * detune * t);
            rr += amp * std::sin (2.0f * kPi * f0 * (float) h * (2.0f - detune) * t + 0.5f * (float) h);
        }
        lp += 0.02f * (r.nextFloat() * 2.0f - 1.0f - lp);
        s->buffer.setSample (0, i, 0.25f * l + 0.3f * lp);
        s->buffer.setSample (1, i, 0.25f * rr + 0.3f * lp);
    }
    // fade the loop seam
    const int fade = 2400;
    for (int i = 0; i < fade; ++i)
    {
        const float g = (float) i / fade;
        for (int c = 0; c < 2; ++c)
        {
            s->buffer.setSample (c, i, s->buffer.getSample (c, i) * g);
            s->buffer.setSample (c, len - 1 - i, s->buffer.getSample (c, len - 1 - i) * g);
        }
    }
    s->buffer.applyGain (0.9f / juce::jmax (1.0e-5f, s->buffer.getMagnitude (0, len)));
    return s;
}

//==============================================================================
void Oscillator::reset() noexcept
{
    phase.fill (0.0);
    samplePos.fill (-1.0);
    for (auto& g : grains) g.active = false;
    grainTimer = 0.0;
    specCycle.valid = false;
}

void Oscillator::noteOn (float startPhase, float randomPhase, juce::uint32 seed) noexcept
{
    rng = seed * 2654435761u + 1u;
    startPhaseValue = startPhase;
    randomPhaseAmount = randomPhase;
    for (int u = 0; u < kMaxUnison; ++u)
        phase[(size_t) u] = fract (startPhase + randomPhase * nextRandom());
    samplePos.fill (-1.0);
    for (auto& g : grains) g.active = false;
    grainTimer = 1.0; // spawn a grain immediately
    specCycle.valid = false;
}

void Oscillator::render (const OscRenderParams& p, const WavetableData* table, const SampleData* sample,
                         const float* fmSource, float* outL, float* outR, float* outMono, int n) noexcept
{
    std::fill (outMono, outMono + n, 0.0f);
    if (p.level0 <= 0.0f && p.level1 <= 0.0f)
        return;

    switch (p.engine)
    {
        case OscEngine::Wavetable: if (table != nullptr) renderWavetable (p, *table, fmSource, outL, outR, outMono, n); break;
        case OscEngine::Sample:    if (sample != nullptr && sample->buffer.getNumSamples() > 0) renderSample (p, *sample, outL, outR, outMono, n); break;
        case OscEngine::Granular:  if (sample != nullptr && sample->buffer.getNumSamples() > 0) renderGranular (p, *sample, outL, outR, outMono, n); break;
    }
}

void Oscillator::renderWavetable (const OscRenderParams& p, const WavetableData& table, const float* fm,
                                  float* outL, float* outR, float* outMono, int n) noexcept
{
    constexpr int kMaxBlock = 64;
    jassert (n <= kMaxBlock);
    n = juce::jmin (n, kMaxBlock);

    const int numFrames = table.getNumFrames();
    const int voices = juce::jlimit (1, kMaxUnison, p.voices);
    const float invN = 1.0f / (float) n;

    // Per-sample frame selection shared by all unison voices
    std::array<int, kMaxBlock> frameA, frameB;
    std::array<float, kMaxBlock> frameFrac, warpA, warpB, level;
    for (int s = 0; s < n; ++s)
    {
        const float t = (float) s * invN;
        const float pos = juce::jlimit (0.0f, 1.0f, p.pos0 + (p.pos1 - p.pos0) * t) * (float) (numFrames - 1);
        const int f0 = juce::jlimit (0, numFrames - 1, (int) pos);
        frameA[(size_t) s] = f0;
        frameB[(size_t) s] = juce::jmin (numFrames - 1, f0 + 1);
        frameFrac[(size_t) s] = pos - (float) f0;
        warpA[(size_t) s] = p.warpAmt0 + (p.warpAmt1 - p.warpAmt0) * t;
        warpB[(size_t) s] = p.warp2Amt0 + (p.warp2Amt1 - p.warp2Amt0) * t;
        level[(size_t) s] = p.level0 + (p.level1 - p.level0) * t;
    }

    // Unison layout -----------------------------------------------------------------
    const float detuneSemis = std::pow (p.detune, 1.6f) * 1.2f;
    float gains[kMaxUnison], panL[kMaxUnison], panR[kMaxUnison], ratio[kMaxUnison];
    float sumSq = 0.0f;
    for (int u = 0; u < voices; ++u)
    {
        const float t = voices == 1 ? 0.0f : 2.0f * (float) u / (float) (voices - 1) - 1.0f;
        // slightly irregular spacing sounds less "phasey" than perfectly even detune
        const float spread = t * (0.85f + 0.15f * t * t);
        ratio[u] = std::exp2 (spread * detuneSemis / 12.0f);
        const bool centre = voices == 1 || (voices % 2 == 1 ? u == voices / 2 : (u == voices / 2 || u == voices / 2 - 1));
        gains[u] = voices == 1 ? 1.0f : (centre ? 1.0f - 0.5f * p.blend : p.blend);
        sumSq += gains[u] * gains[u];
        panGains (juce::jlimit (-1.0f, 1.0f, t * p.width + p.pan), panL[u], panR[u]);
    }
    const float norm = voices == 1 ? 1.0f : 1.0f / std::sqrt (juce::jmax (1.0e-4f, sumSq));
    float oscPanL = 1.0f, oscPanR = 1.0f;
    if (voices == 1) panGains (p.pan, oscPanL, oscPanR);

    const float harmFactor = warpHarmonicFactor (p.warp, juce::jmax (p.warpAmt0, p.warpAmt1))
                           * warpHarmonicFactor (p.warp2, juce::jmax (p.warp2Amt0, p.warp2Amt1));
    const bool hq = p.highQuality;

    // Spectral warps: build (or refresh) the warped cycle once per block for the whole oscillator
    const bool spec1 = spectral::isSpectral (p.warp) && juce::jmax (p.warpAmt0, p.warpAmt1) > 0.0005f;
    const bool spec2 = spectral::isSpectral (p.warp2) && juce::jmax (p.warp2Amt0, p.warp2Amt1) > 0.0005f;
    const bool useSpec = spec1 || spec2;
    const WarpMode phaseWarp1 = spec1 || spectral::isSpectral (p.warp) ? WarpMode::Off : p.warp;
    const WarpMode phaseWarp2 = spec2 || spectral::isSpectral (p.warp2) ? WarpMode::Off : p.warp2;
    if (useSpec)
    {
        float maxInc = 0.0f;
        for (int u = 0; u < voices; ++u) maxInc = juce::jmax (maxInc, juce::jmax (p.freq0, p.freq1) * ratio[u] * (float) invSr);
        const float phaseFactor = warpHarmonicFactor (phaseWarp1, juce::jmax (p.warpAmt0, p.warpAmt1))
                                * warpHarmonicFactor (phaseWarp2, juce::jmax (p.warp2Amt0, p.warp2Amt1));
        updateSpectralCycle (p, table, maxInc, phaseFactor);
    }
    const float specInvInterval = 1.0f / (float) kSpecInterval;

    for (int u = 0; u < voices; ++u)
    {
        const double inc0 = (double) (p.freq0 * ratio[u]) * invSr;
        const double inc1 = (double) (p.freq1 * ratio[u]) * invSr;
        const int mip = WavetableData::mipForIncrement ((float) juce::jmax (inc0, inc1) * harmFactor);
        const float g = gains[u] * norm;
        const float gl = g * (voices == 1 ? oscPanL : panL[u]);
        const float gr = g * (voices == 1 ? oscPanR : panR[u]);
        double ph = phase[(size_t) u];
        const double dInc = (inc1 - inc0) * (double) invN;
        double inc = inc0;

        for (int s = 0; s < n; ++s)
        {
            float amp = 1.0f;
            const float fmv = fm != nullptr ? fm[s] : 0.0f;
            float wp = (float) ph;
            if (phaseWarp1 != WarpMode::Off) wp = warpPhase (phaseWarp1, wp, warpA[(size_t) s], fmv, amp);
            if (phaseWarp2 != WarpMode::Off) wp = warpPhase (phaseWarp2, wp, warpB[(size_t) s], fmv, amp);
            wp = juce::jlimit (0.0f, 0.99999f, wp);

            float v;
            if (useSpec)
            {
                const float w = juce::jmin (1.0f, (float) (specCycle.age + s) * specInvInterval);
                const float cur = hq ? readHermiteN<spectral::kCycle> (specCycle.cur.data(), wp) : readLinear1024 (specCycle.cur.data(), wp);
                if (w >= 1.0f) v = cur;
                else
                {
                    const float prv = hq ? readHermiteN<spectral::kCycle> (specCycle.prev.data(), wp) : readLinear1024 (specCycle.prev.data(), wp);
                    v = prv + w * (cur - prv);
                }
            }
            else
            {
                const float* fa = table.getFrame (frameA[(size_t) s], mip);
                const float* fb = table.getFrame (frameB[(size_t) s], mip);
                if (hq) { const float a = readHermite (fa, wp), b = readHermite (fb, wp); v = a + frameFrac[(size_t) s] * (b - a); }
                else    { const float a = readLinear (fa, wp), b = readLinear (fb, wp); v = a + frameFrac[(size_t) s] * (b - a); }
            }

            v *= amp * level[(size_t) s];
            outL[s] += v * gl;
            outR[s] += v * gr;
            outMono[s] += v * g;

            ph += inc;
            if (ph >= 1.0) ph -= 1.0;
            inc += dInc;
        }
        phase[(size_t) u] = ph;
    }
    if (useSpec) specCycle.age = juce::jmin (kSpecInterval, specCycle.age + n);
}

void Oscillator::updateSpectralCycle (const OscRenderParams& p, const WavetableData& table, float maxIncrement, float phaseWarpFactor) noexcept
{
    auto& sc = specCycle;
    const int numFrames = table.getNumFrames();
    const float pos = juce::jlimit (0.0f, 1.0f, p.pos1) * (float) (numFrames - 1);
    const int fa = juce::jlimit (0, numFrames - 1, (int) pos);
    const int fb = juce::jmin (numFrames - 1, fa + 1);
    const float frac = pos - (float) fa;
    const int maxHarm = juce::jlimit (1, spectral::kHarm, (int) (0.45f / juce::jmax (1.0e-7f, maxIncrement * phaseWarpFactor)));

    const bool same = sc.valid && sc.table == &table && sc.frameA == fa && sc.frameB == fb && std::abs (sc.frac - frac) < 0.004f
                   && sc.maxHarm == maxHarm && sc.mode1 == p.warp && sc.mode2 == p.warp2
                   && std::abs (sc.amt1 - p.warpAmt1) < 0.004f && std::abs (sc.amt2 - p.warp2Amt1) < 0.004f;
    if (same) return;
    if (sc.valid && sc.age < kSpecInterval && sc.table == &table) return;   // still crossfading to the last build

    const auto& sa = table.getSpectrum (fa);
    const auto& sb = table.getSpectrum (fb);
    for (int k = 1; k <= spectral::kHarm; ++k)
    {
        specScratch[(size_t) k].re = sa[(size_t) k].re + frac * (sb[(size_t) k].re - sa[(size_t) k].re);
        specScratch[(size_t) k].im = sa[(size_t) k].im + frac * (sb[(size_t) k].im - sa[(size_t) k].im);
    }
    if (spectral::isSpectral (p.warp))  spectral::apply (p.warp, p.warpAmt1, specScratch);
    if (spectral::isSpectral (p.warp2)) spectral::apply (p.warp2, p.warp2Amt1, specScratch);

    if (sc.valid) sc.prev = sc.cur;
    spectral::synthesise (specScratch, maxHarm, sc.cur.data());
    if (! sc.valid || sc.table != &table) { sc.prev = sc.cur; sc.age = kSpecInterval; }
    else sc.age = 0;
    sc.valid = true; sc.table = &table;
    sc.frameA = fa; sc.frameB = fb; sc.frac = frac; sc.maxHarm = maxHarm;
    sc.mode1 = p.warp; sc.mode2 = p.warp2; sc.amt1 = p.warpAmt1; sc.amt2 = p.warp2Amt1;
}

void Oscillator::renderSample (const OscRenderParams& p, const SampleData& smp, float* outL, float* outR, float* outMono, int n) noexcept
{
    const int len = smp.buffer.getNumSamples();
    const float* chL = smp.buffer.getReadPointer (0);
    const float* chR = smp.buffer.getReadPointer (smp.buffer.getNumChannels() > 1 ? 1 : 0);
    const int voices = juce::jlimit (1, kMaxUnison, p.voices);
    const float rootFreq = 440.0f * std::exp2 (((float) smp.rootNote - 69.0f) / 12.0f);
    const double rateRatio = smp.sampleRate * invSr;
    const float detuneSemis = std::pow (p.detune, 1.6f) * 1.2f;
    const float invN = 1.0f / (float) n;
    const float norm = 1.0f / std::sqrt ((float) voices);

    for (int u = 0; u < voices; ++u)
    {
        const float t = voices == 1 ? 0.0f : 2.0f * (float) u / (float) (voices - 1) - 1.0f;
        const float ratio = std::exp2 (t * detuneSemis / 12.0f);
        float gl, gr;
        panGains (juce::jlimit (-1.0f, 1.0f, p.pan + t * p.width), gl, gr);
        double& pos = samplePos[(size_t) u];
        if (pos < 0.0) pos = (double) (p.pos0 * (float) (len - 1)) + (u > 0 ? nextRandom() * 64.0 : 0.0);

        for (int s = 0; s < n; ++s)
        {
            const float tt = (float) s * invN;
            const float freq = p.freq0 + (p.freq1 - p.freq0) * tt;
            const double inc = (p.keyTrack ? (double) (freq / rootFreq) : 1.0) * ratio * rateRatio;
            if (pos >= (double) len || pos < 0.0) pos = std::fmod (std::abs (pos), (double) len);
            const int i0 = juce::jlimit (0, len - 1, (int) pos);
            const float fr = (float) (pos - i0);
            const int i1 = i0 + 1 < len ? i0 + 1 : 0;
            const float l = chL[i0] + fr * (chL[i1] - chL[i0]);
            const float r = chR[i0] + fr * (chR[i1] - chR[i0]);
            const float lv = (p.level0 + (p.level1 - p.level0) * tt) * norm;
            outL[s] += l * lv * gl;
            outR[s] += r * lv * gr;
            outMono[s] += 0.5f * (l + r) * lv;
            pos += inc;
            while (pos >= (double) len) pos -= (double) len;   // loop the whole sample
        }
    }
}

void Oscillator::renderGranular (const OscRenderParams& p, const SampleData& smp, float* outL, float* outR, float* outMono, int n) noexcept
{
    const int len = smp.buffer.getNumSamples();
    const float* chL = smp.buffer.getReadPointer (0);
    const float* chR = smp.buffer.getReadPointer (smp.buffer.getNumChannels() > 1 ? 1 : 0);
    const float rootFreq = 440.0f * std::exp2 (((float) smp.rootNote - 69.0f) / 12.0f);
    const double rateRatio = smp.sampleRate * invSr;
    const float density = p.grainDensity;
    const double grainsPerSecond = 2.0 + (double) (density * density) * 160.0;
    const int grainLen = juce::jmax (16, (int) (p.grainSize * sr));
    const float invN = 1.0f / (float) n;
    // overlap-aware gain so density does not change loudness too much
    const float overlap = (float) juce::jmax (1.0, grainsPerSecond * p.grainSize);
    const float grainGain = 1.0f / std::sqrt (overlap);
    const float detuneSemis = std::pow (p.detune, 1.6f) * 1.2f;
    const auto& win = hann();

    for (int s = 0; s < n; ++s)
    {
        const float tt = (float) s * invN;
        grainTimer += grainsPerSecond * invSr;
        if (grainTimer >= 1.0)
        {
            grainTimer -= 1.0;
            for (auto& g : grains)
                if (! g.active)
                {
                    const float pos = juce::jlimit (0.0f, 1.0f, p.pos0 + (p.pos1 - p.pos0) * tt + p.grainSpray * (nextRandom() - 0.5f));
                    const float freq = p.freq0 + (p.freq1 - p.freq0) * tt;
                    const float uni = p.voices > 1 ? (nextRandom() * 2.0f - 1.0f) : 0.0f;
                    g.active = true;
                    g.pos = (double) (pos * (float) (len - 1));
                    g.inc = (p.keyTrack ? (double) (freq / rootFreq) : 1.0) * rateRatio * std::exp2 (uni * detuneSemis / 12.0f);
                    g.length = grainLen;
                    g.age = 0;
                    panGains (juce::jlimit (-1.0f, 1.0f, p.pan + uni * p.width), g.gainL, g.gainR);
                    break;
                }
        }
    }

    // render active grains
    for (auto& g : grains)
    {
        if (! g.active) continue;
        for (int s = 0; s < n && g.active; ++s)
        {
            const float tt = (float) s * invN;
            const float w = win ((float) g.age / (float) g.length) * grainGain * (p.level0 + (p.level1 - p.level0) * tt);
            int i0 = (int) g.pos;
            if (i0 >= len) i0 %= len;
            const int i1 = i0 + 1 < len ? i0 + 1 : 0;
            const float fr = (float) (g.pos - std::floor (g.pos));
            const float l = (chL[i0] + fr * (chL[i1] - chL[i0])) * w;
            const float r = (chR[i0] + fr * (chR[i1] - chR[i0])) * w;
            outL[s] += l * g.gainL;
            outR[s] += r * g.gainR;
            outMono[s] += 0.5f * (l + r);
            g.pos += g.inc;
            if (g.pos >= (double) len) g.pos -= (double) len;
            if (++g.age >= g.length) g.active = false;
        }
    }
}

//==============================================================================
static inline float polyBlep (double t, double dt) noexcept
{
    if (t < dt) { const double x = t / dt; return (float) (x + x - x * x - 1.0); }
    if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
    return 0.0f;
}

void SubOscillator::render (SubShape shape, float freq0, float freq1, float level0, float level1, float pan,
                            float* outL, float* outR, float* outMono, int n) noexcept
{
    std::fill (outMono, outMono + n, 0.0f);
    if (level0 <= 0.0f && level1 <= 0.0f) return;
    float gl, gr;
    panGains (pan, gl, gr);
    const float invN = 1.0f / (float) n;
    for (int s = 0; s < n; ++s)
    {
        const float t = (float) s * invN;
        const double dt = (double) (freq0 + (freq1 - freq0) * t) / sr;
        float v = 0.0f;
        switch (shape)
        {
            case SubShape::Sine: v = std::sin (2.0f * kPi * (float) phase); break;
            case SubShape::Triangle:
            {
                // integrated band-limited square
                float sq = phase < 0.5 ? 1.0f : -1.0f;
                sq += polyBlep (phase, dt);
                sq -= polyBlep (fract ((float) (phase + 0.5)), dt);
                triState = (float) (dt * 4.0) * sq + (1.0f - (float) dt * 0.02f) * triState;
                v = triState;
                break;
            }
            case SubShape::Saw: v = (float) (2.0 * phase - 1.0) - polyBlep (phase, dt); break;
            case SubShape::Square:
            case SubShape::Pulse:
            {
                const double w = shape == SubShape::Square ? 0.5 : 0.25;
                v = phase < w ? 1.0f : -1.0f;
                v += polyBlep (phase, dt);
                v -= polyBlep (fract ((float) (phase + 1.0 - w)), dt);
                break;
            }
            case SubShape::Rounded:
            {
                const float sn = std::sin (2.0f * kPi * (float) phase);
                v = std::tanh (2.5f * sn) * 0.85f;
                break;
            }
        }
        v *= level0 + (level1 - level0) * t;
        outL[s] += v * gl; outR[s] += v * gr; outMono[s] = v;
        phase += dt;
        if (phase >= 1.0) phase -= 1.0;
    }
}

//==============================================================================
void NoiseGenerator::render (NoiseType type, float color, float noteFreq, bool keyTrack, float level0, float level1, float pan,
                             float* outL, float* outR, float* outMono, int n) noexcept
{
    std::fill (outMono, outMono + n, 0.0f);
    if (level0 <= 0.0f && level1 <= 0.0f) return;
    float gl, gr;
    panGains (pan, gl, gr);
    const float invN = 1.0f / (float) n;
    // colour controls a gentle tilt (lowpass) for most types; key tracking moves it with the note
    float toneHz = 200.0f * std::pow (100.0f, color);
    if (keyTrack) toneHz *= noteFreq / 261.6f;
    const float lpCoef = 1.0f - std::exp (-2.0f * kPi * juce::jlimit (20.0f, 20000.0f, toneHz) / (float) sr);

    for (int s = 0; s < n; ++s)
    {
        float out[2];
        for (int c = 0; c < 2; ++c)
        {
            const float w = white();
            float v = 0.0f;
            switch (type)
            {
                case NoiseType::White: v = w; break;
                case NoiseType::Pink:
                {
                    auto* b = pink[c];
                    b[0] = 0.99886f * b[0] + w * 0.0555179f; b[1] = 0.99332f * b[1] + w * 0.0750759f;
                    b[2] = 0.96900f * b[2] + w * 0.1538520f; b[3] = 0.86650f * b[3] + w * 0.3104856f;
                    b[4] = 0.55000f * b[4] + w * 0.5329522f; b[5] = -0.7616f * b[5] - w * 0.0168980f;
                    v = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362f) * 0.18f;
                    b[6] = w * 0.115926f;
                    break;
                }
                case NoiseType::Brown: brown[c] = juce::jlimit (-1.0f, 1.0f, brown[c] * 0.998f + w * 0.04f); v = brown[c] * 2.5f; break;
                case NoiseType::Blue: v = (w - prevWhite[c]) * 0.6f; prevWhite[c] = w; break;
                case NoiseType::Crackle:
                {
                    if (c == 0) crackleEnv *= 0.993f;
                    if (c == 0 && std::abs (w) > 1.0f - 0.0015f * (0.2f + color * 3.0f)) crackleEnv = 1.0f;
                    v = crackleEnv * white() * 1.2f;
                    break;
                }
                case NoiseType::Digital:
                {
                    if (c == 0)
                    {
                        const float rate = keyTrack ? noteFreq * (0.5f + color * 8.0f) : 100.0f * std::pow (400.0f, color);
                        holdPhase += rate / (float) sr;
                        if (holdPhase >= 1.0f) { holdPhase -= std::floor (holdPhase); held[0] = w; held[1] = white(); }
                    }
                    v = held[c];
                    break;
                }
                case NoiseType::Vinyl:
                {
                    auto* b = pink[c];
                    b[0] = 0.99f * b[0] + w * 0.05f;
                    if (c == 0) crackleEnv *= 0.97f;
                    if (c == 0 && std::abs (w) > 0.9996f) crackleEnv = 1.0f;
                    v = b[0] * 0.5f + crackleEnv * white() * 0.8f;
                    break;
                }
                case NoiseType::Wind:
                {
                    if (c == 0) windPhase += 0.15f / (float) sr;
                    const float f = 300.0f + 1200.0f * (0.5f + 0.5f * std::sin (2.0f * kPi * (windPhase + 0.3f * (float) c))) * (0.3f + color);
                    const float g = std::tan (kPi * juce::jmin (f, 0.45f * (float) sr) / (float) sr);
                    const float k = 0.15f;
                    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                    float& ic1 = windBp[c][0]; float& ic2 = windBp[c][1];
                    const float v3 = w - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                    ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
                    v = v1 * 0.6f;
                    break;
                }
            }
            // tone (not for digital / crackle, which use colour differently)
            if (type == NoiseType::White || type == NoiseType::Pink || type == NoiseType::Blue || type == NoiseType::Brown)
            {
                lp[c] += lpCoef * (v - lp[c]);
                v = color > 0.98f ? v : lp[c];
            }
            out[c] = v;
        }
        const float lvl = level0 + (level1 - level0) * (float) s * invN;
        outL[s] += out[0] * lvl * gl;
        outR[s] += out[1] * lvl * gr;
        outMono[s] = 0.5f * (out[0] + out[1]) * lvl;
    }
}

} // namespace tessera
