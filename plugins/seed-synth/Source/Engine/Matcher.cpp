#include "Matcher.h"
#include "Garden.h"

namespace seed
{
namespace
{
constexpr float kFloorDb = -70.0f;
inline bool lockedGene(uint32_t mask, int gene) { return (mask >> (int) geneInfo(gene).group) & 1u; }
} // namespace

// ---------------------------------------------------------------- features

FeatureExtractor::FeatureExtractor()
{
    window.resize(kFft);
    for (int i = 0; i < kFft; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos(6.2831853f * (float) i / (float) kFft);
    twRe.resize(kFft / 2);
    twIm.resize(kFft / 2);
    for (int i = 0; i < kFft / 2; ++i)
    {
        twRe[(size_t) i] = std::cos(-6.2831853f * (float) i / (float) kFft);
        twIm[(size_t) i] = std::sin(-6.2831853f * (float) i / (float) kFft);
    }
    bitrev.resize(kFft);
    int bits = 0;
    while ((1 << bits) < kFft) ++bits;
    for (int i = 0; i < kFft; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b) r |= ((i >> b) & 1) << (bits - 1 - b);
        bitrev[(size_t) i] = r;
    }
    // triangular bands, evenly spaced on a mel scale from 40 Hz to 10 kHz
    auto mel = [](double hz) { return 2595.0 * std::log10(1.0 + hz / 700.0); };
    auto hzOf = [](double m) { return 700.0 * (std::pow(10.0, m / 2595.0) - 1.0); };
    const double m0 = mel(40.0), m1 = mel(10000.0);
    const int nb = FeatureSet::kBands;
    std::vector<double> edges((size_t) nb + 2);
    for (int i = 0; i < nb + 2; ++i) edges[(size_t) i] = hzOf(m0 + (m1 - m0) * i / (nb + 1));
    bands.resize((size_t) nb);
    const double binHz = kMatchRate / kFft;
    for (int b = 0; b < nb; ++b)
    {
        const double lo = edges[(size_t) b], mid = edges[(size_t) b + 1], hi = edges[(size_t) b + 2];
        for (int k = 1; k < kFft / 2; ++k)
        {
            const double f = k * binHz;
            double w = 0;
            if (f > lo && f <= mid) w = (f - lo) / (mid - lo);
            else if (f > mid && f < hi) w = (hi - f) / (hi - mid);
            if (w > 0) bands[(size_t) b].push_back({ k, (float) w });
        }
        if (bands[(size_t) b].empty()) // very narrow low bands: use the nearest bin
            bands[(size_t) b].push_back({ std::max(1, (int) std::lround(mid / binHz)), 1.0f });
    }
}

FeatureSet FeatureExtractor::compute(const float* x, int n) const
{
    FeatureSet fs;
    const int nb = FeatureSet::kBands;
    fs.frames = std::max(1, (n - kFft) / kHop + 1);
    fs.mel.assign((size_t) (fs.frames * nb), kFloorDb);
    fs.env.assign((size_t) fs.frames, kFloorDb);
    fs.avg.assign((size_t) nb, kFloorDb);

    std::vector<float> re(kFft), im(kFft), power(kFft / 2);
    std::vector<float> rawDb((size_t) (fs.frames * nb));
    std::vector<float> rawEnv((size_t) fs.frames);
    float peak = -300.0f;
    for (int f = 0; f < fs.frames; ++f)
    {
        const int off = f * kHop;
        for (int i = 0; i < kFft; ++i)
        {
            const int src = off + i;
            const float s = src < n ? x[src] : 0.0f;
            re[(size_t) bitrev[(size_t) i]] = s * window[(size_t) i];
            im[(size_t) bitrev[(size_t) i]] = 0.0f;
        }
        for (int len = 2; len <= kFft; len <<= 1)
        {
            const int half = len >> 1, step = kFft / len;
            for (int i = 0; i < kFft; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = twRe[(size_t) (j * step)], wi = twIm[(size_t) (j * step)];
                    const int a = i + j, b = a + half;
                    const float tr = re[(size_t) b] * wr - im[(size_t) b] * wi;
                    const float ti = re[(size_t) b] * wi + im[(size_t) b] * wr;
                    re[(size_t) b] = re[(size_t) a] - tr; im[(size_t) b] = im[(size_t) a] - ti;
                    re[(size_t) a] += tr; im[(size_t) a] += ti;
                }
        }
        double total = 1.0e-12;
        for (int k = 0; k < kFft / 2; ++k)
        {
            power[(size_t) k] = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
            total += power[(size_t) k];
        }
        for (int b = 0; b < nb; ++b)
        {
            double e = 1.0e-12;
            for (auto& bw : bands[(size_t) b]) e += power[(size_t) bw.first] * bw.second;
            rawDb[(size_t) (f * nb + b)] = (float) (10.0 * std::log10(e));
        }
        rawEnv[(size_t) f] = (float) (10.0 * std::log10(total));
        peak = std::max(peak, rawEnv[(size_t) f]);
    }
    // normalize to the loudest frame so overall level doesn't matter, only shape
    for (int f = 0; f < fs.frames; ++f)
    {
        fs.env[(size_t) f] = std::max(kFloorDb, rawEnv[(size_t) f] - peak);
        for (int b = 0; b < nb; ++b)
            fs.mel[(size_t) (f * nb + b)] = std::max(kFloorDb, std::min(0.0f, rawDb[(size_t) (f * nb + b)] - peak));
    }
    // average spectrum over the loud part, normalized to its own peak band
    std::vector<double> acc((size_t) nb, 0.0);
    double wsum = 0;
    for (int f = 0; f < fs.frames; ++f)
    {
        const double w = std::pow(10.0, fs.env[(size_t) f] / 20.0);
        wsum += w;
        for (int b = 0; b < nb; ++b) acc[(size_t) b] += w * std::pow(10.0, rawDb[(size_t) (f * nb + b)] / 10.0);
    }
    float top = -300.0f;
    for (int b = 0; b < nb; ++b)
    {
        fs.avg[(size_t) b] = (float) (10.0 * std::log10(acc[(size_t) b] / std::max(1.0e-12, wsum) + 1.0e-12));
        top = std::max(top, fs.avg[(size_t) b]);
    }
    for (auto& v : fs.avg) v = std::max(kFloorDb, v - top);
    return fs;
}

float featureDistance(const FeatureSet& t, const FeatureSet& c)
{
    if (t.frames == 0 || c.frames == 0) return 1.0f;
    const int nb = FeatureSet::kBands;
    const int frames = std::min(t.frames, c.frames);
    double frameTerm = 0, frameW = 0, envTerm = 0;
    for (int f = 0; f < frames; ++f)
    {
        const double w = 0.25 + 0.75 * (1.0 + t.env[(size_t) f] / 70.0); // loud parts count more
        double s = 0;
        for (int b = 0; b < nb; ++b) s += std::fabs(t.mel[(size_t) (f * nb + b)] - c.mel[(size_t) (f * nb + b)]);
        frameTerm += w * s / nb;
        frameW += w;
        envTerm += std::fabs(t.env[(size_t) f] - c.env[(size_t) f]);
    }
    frameTerm /= std::max(1.0e-9, frameW) * 70.0;
    envTerm /= frames * 70.0;
    double avgTerm = 0;
    for (int b = 0; b < nb; ++b) avgTerm += std::fabs(t.avg[(size_t) b] - c.avg[(size_t) b]);
    avgTerm /= nb * 70.0;
    return (float) (0.45 * frameTerm + 0.3 * envTerm + 0.25 * avgTerm);
}

std::vector<float> resampleTo(const float* in, int n, double inRate, double outRate)
{
    std::vector<float> out;
    if (n <= 0 || inRate <= 0 || outRate <= 0) return out;
    const double ratio = inRate / outRate;
    const int m = (int) std::floor((n - 1) / ratio) + 1;
    out.resize((size_t) std::max(0, m));
    const int win = std::max(1, (int) std::ceil(ratio)); // box pre-filter when downsampling
    for (int i = 0; i < m; ++i)
    {
        const double pos = i * ratio;
        if (ratio > 1.0)
        {
            const int c = (int) pos;
            double acc = 0;
            int cnt = 0;
            for (int k = c - win / 2; k <= c + win / 2; ++k)
                if (k >= 0 && k < n) { acc += in[k]; ++cnt; }
            out[(size_t) i] = cnt ? (float) (acc / cnt) : 0.0f;
        }
        else
        {
            const int i0 = (int) pos;
            const int i1 = std::min(n - 1, i0 + 1);
            const float fr = (float) (pos - i0);
            out[(size_t) i] = in[i0] * (1.0f - fr) + in[i1] * fr;
        }
    }
    return out;
}

float detectPitchMidi(const float* x, int n, double sampleRate)
{
    // YIN on a window from the steady part of the sound
    const int w = std::min(n / 2, (int) (0.04 * sampleRate * 2));
    if (w < 64) return -1.0f;
    const int start = std::min(n - 2 * w, (int) (0.05 * sampleRate));
    if (start < 0) return -1.0f;
    const int minLag = std::max(2, (int) (sampleRate / 1500.0));
    const int maxLag = std::min(w - 1, (int) (sampleRate / 40.0));
    std::vector<double> dfn((size_t) maxLag + 2, 0.0);
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        double s = 0;
        for (int i = 0; i < w; ++i)
        {
            const double dd = x[start + i] - x[start + i + lag];
            s += dd * dd;
        }
        dfn[(size_t) lag] = s;
    }
    double running = 0;
    std::vector<double> cmnd((size_t) maxLag + 2, 1.0);
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        running += dfn[(size_t) lag];
        cmnd[(size_t) lag] = running > 0 ? dfn[(size_t) lag] * lag / running : 1.0;
    }
    int best = -1;
    for (int lag = minLag; lag < maxLag; ++lag)
        if (cmnd[(size_t) lag] < 0.15)
        {
            while (lag + 1 < maxLag && cmnd[(size_t) lag + 1] < cmnd[(size_t) lag]) ++lag;
            best = lag;
            break;
        }
    if (best < 0) return -1.0f;
    // parabolic interpolation
    double lagF = best;
    if (best > 1 && best + 1 <= maxLag)
    {
        const double a = cmnd[(size_t) best - 1], b = cmnd[(size_t) best], c = cmnd[(size_t) best + 1];
        const double den = a - 2 * b + c;
        if (std::fabs(den) > 1e-12) lagF = best + 0.5 * (a - c) / den;
    }
    const double hz = sampleRate / lagF;
    return (float) (69.0 + 12.0 * std::log2(hz / 440.0));
}

// ---------------------------------------------------------------- matcher

Matcher::Matcher() { engine.prepare(kMatchRate, 512); }

bool Matcher::setTarget(const float* mono, int n, double sampleRate, float maxSeconds)
{
    targetFeat = FeatureSet {};
    target.clear();
    if (mono == nullptr || n < 16) return false;
    auto rs = resampleTo(mono, n, sampleRate, kMatchRate);
    float peak = 0;
    for (float v : rs) peak = std::max(peak, std::fabs(v));
    if (peak < 1.0e-4f) return false;
    // trim leading silence (below -45 dB of the peak), keep 5 ms before the onset
    const float thr = peak * 0.0056f;
    int onset = 0;
    while (onset < (int) rs.size() && std::fabs(rs[(size_t) onset]) < thr) ++onset;
    onset = std::max(0, onset - (int) (0.005 * kMatchRate));
    const int maxLen = (int) (std::max(0.25f, maxSeconds) * kMatchRate);
    const int len = std::min((int) rs.size() - onset, maxLen);
    if (len < FeatureExtractor::kFft) return false;
    target.assign(rs.begin() + onset, rs.begin() + onset + len);
    for (auto& v : target) v /= peak;
    renderSamples = len;
    targetFeat = fx.compute(target.data(), len);

    // note length: the last frame within 15 dB of the peak, minus a little for the release
    int lastLoud = 0;
    for (int f = 0; f < targetFeat.frames; ++f)
        if (targetFeat.env[(size_t) f] > -15.0f) lastLoud = f;
    holdSamples = std::max((int) (0.03 * kMatchRate), std::min(len, lastLoud * FeatureExtractor::kHop + FeatureExtractor::kFft / 2));

    const float note = detectPitchMidi(target.data(), len, kMatchRate);
    pitched = note > 0;
    targetNote = pitched ? std::max(24.0f, std::min(96.0f, note)) : 60.0f;
    return true;
}

Genome Matcher::randomGenome()
{
    Genome g = anchor;
    for (int k = 0; k < NumGenes; ++k)
        if (!lockedGene(cfg.lockMask, k)) g[(size_t) k] = rng.uniform();
    // keep pitch near the played note (the target note is already chosen)
    if (!lockedGene(cfg.lockMask, Osc1Pitch)) g[(size_t) Osc1Pitch] = clamp01(0.5f + rng.gaussian() * 0.06f);
    return g;
}

Genome Matcher::breed(const Genome& a, const Genome& b, float sigma)
{
    Genome c = a;
    const bool byGroup = rng.uniform() < 0.5f;
    bool fromA[kNumGroups];
    for (auto& f : fromA) f = rng.uniform() < 0.5f;
    for (int k = 0; k < NumGenes; ++k)
    {
        if (lockedGene(cfg.lockMask, k)) { c[(size_t) k] = anchor[(size_t) k]; continue; }
        const bool pickA = byGroup ? fromA[(int) geneInfo(k).group] : rng.uniform() < 0.5f;
        c[(size_t) k] = pickA ? a[(size_t) k] : b[(size_t) k];
    }
    return mutate(c, sigma, cfg.lockMask, rng);
}

float Matcher::evaluate(const Genome& g)
{
    ++evaluations;
    renderNote(engine, g, cfg.tonal, targetNote, renderSamples, holdSamples, scratch);
    float peak = 0;
    for (float v : scratch) peak = std::max(peak, std::fabs(v));
    if (peak < 1.0e-5f) return 1.0f; // silent patch
    const auto cf = fx.compute(scratch.data(), (int) scratch.size());
    return featureDistance(targetFeat, cf);
}

void Matcher::sortPop()
{
    std::sort(pop.begin(), pop.end(), [](const Member& a, const Member& b) { return a.dist < b.dist; });
}

const Matcher::Member& Matcher::tournament()
{
    const Member* best = &pop[(size_t) rng.below((int) pop.size())];
    for (int i = 0; i < 2; ++i)
    {
        const Member& m = pop[(size_t) rng.below((int) pop.size())];
        if (m.dist < best->dist) best = &m;
    }
    return *best;
}

void Matcher::start(const Genome& startPatch, const std::vector<Genome>& extras, const MatchConfig& config)
{
    cfg = config;
    cfg.population = std::max(4, cfg.population);
    rng = Rng(cfg.randomSeed);
    anchor = startPatch;
    gen = 0;
    evaluations = 0;
    pop.clear();
    running = hasTarget();
    if (!running) return;

    auto add = [&](Genome g) {
        for (int k = 0; k < NumGenes; ++k)
            if (lockedGene(cfg.lockMask, k)) g[(size_t) k] = anchor[(size_t) k];
        pop.push_back({ g, evaluate(g) });
    };
    add(startPatch);
    for (const auto& e : extras) add(e);
    while ((int) pop.size() < cfg.population * 2) add(randomGenome());
    sortPop();
    // the best starting points get a few mutated relatives
    const int seeds = std::min(4, (int) pop.size());
    for (int i = 0; i < seeds; ++i)
        for (int j = 0; j < 2; ++j) add(mutate(pop[(size_t) i].g, 0.15f, cfg.lockMask, rng));
    sortPop();
    pop.resize((size_t) cfg.population);
}

bool Matcher::step()
{
    if (!running) return false;
    const float t = getProgress();
    const float sigma = 0.28f * (1.0f - t) + 0.03f;
    const int elites = std::max(2, cfg.population / 6);
    std::vector<Member> next(pop.begin(), pop.begin() + elites);
    while ((int) next.size() < cfg.population)
    {
        Genome child;
        const float r = rng.uniform();
        if (r < 0.08f * (1.0f - t)) child = randomGenome();                       // new blood early on
        else if (r < 0.35f) child = mutate(pop[(size_t) rng.below(elites)].g, sigma * 0.6f, cfg.lockMask, rng); // refine the best
        else child = breed(tournament().g, tournament().g, sigma);
        next.push_back({ child, evaluate(child) });
    }
    pop = std::move(next);
    sortPop();
    ++gen;
    if (gen >= cfg.generations) running = false;
    return running;
}

std::vector<Genome> Matcher::topDiverse(int k) const
{
    std::vector<Genome> out;
    std::vector<bool> used(pop.size(), false);
    for (float minDist : { 1.5f, 0.6f, 0.0f })
        for (size_t i = 0; i < pop.size() && (int) out.size() < k; ++i)
        {
            if (used[i]) continue;
            bool ok = true;
            for (const auto& o : out)
            {
                float d = 0;
                for (int g = 0; g < NumGenes; ++g) d += std::fabs(o[(size_t) g] - pop[i].g[(size_t) g]);
                if (d < minDist) { ok = false; break; }
            }
            if (ok) { out.push_back(pop[i].g); used[i] = true; }
        }
    return out;
}
} // namespace seed
