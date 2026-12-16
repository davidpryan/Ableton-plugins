#include "Beatbox.h"

namespace hm {

namespace {
constexpr double kPi = 3.14159265358979323846;

void fft(std::vector<float>& re, std::vector<float>& im)
{
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * kPi / (double) len;
        const float wr = (float) std::cos(ang), wi = (float) std::sin(ang);
        for (size_t i = 0; i < n; i += len) {
            float cr = 1.f, ci = 0.f;
            for (size_t k = 0; k < len / 2; ++k) {
                const size_t a = i + k, b = i + k + len / 2;
                const float tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
                re[b] = re[a] - tr; im[b] = im[a] - ti;
                re[a] += tr; im[a] += ti;
                const float ncr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = ncr;
            }
        }
    }
}

struct Rng {
    uint32_t s;
    float next() { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) & 0xffffff) / 8388608.f - 1.f; }
};
} // namespace

void Beatbox::prepare(double sampleRate)
{
    sr_ = sampleRate > 0 ? sampleRate : 44100.0;
    fftN_ = 256;
    while (fftN_ < sr_ * 0.0105) fftN_ <<= 1;     // ~11 ms: 512 at 44.1/48 kHz
    preLen_ = std::max(16, (int) (sr_ * 0.0015));
    cap_.assign((size_t) fftN_, 0.f);
    pre_.assign((size_t) preLen_, 0.f);
    re_.assign((size_t) fftN_, 0.f);
    im_.assign((size_t) fftN_, 0.f);
    hpA_ = (float) std::exp(-2.0 * kPi * 60.0 / sr_);
    auto coef = [this](double ms) { return (float) std::exp(-1.0 / (sr_ * ms * 0.001)); };
    fastA_ = coef(0.3); fastR_ = coef(25.0);
    slowA_ = coef(35.0); slowR_ = coef(250.0);
    refractoryLen_ = (int) (sr_ * 0.075);
    rebuildDefaults();
    reset();
}

void Beatbox::reset()
{
    hpX1_ = hpY1_ = fast_ = slow_ = 0.f;
    refractory_ = 0;
    capturing_ = false;
    capPos_ = prePos_ = 0;
    std::fill(pre_.begin(), pre_.end(), 0.f);
}

void Beatbox::makeReference(int cls, double sr, std::vector<float>& out, uint32_t seed)
{
    const int n = (int) (sr * 0.25);
    out.assign((size_t) n, 0.f);
    Rng rng { seed * 2654435761u + 12345u };
    switch (cls) {
        case 0: {   // kick: lip thump, falling 150 -> 50 Hz sine with a soft click
            double ph = 0;
            for (int i = 0; i < n; ++i) {
                const double t = i / sr;
                const double f = 50.0 + 100.0 * std::exp(-t / 0.03);
                ph += 2.0 * kPi * f / sr;
                out[(size_t) i] = (float) (0.8 * std::sin(ph) * std::exp(-t / 0.12)) + (i < sr * 0.002 ? 0.15f * rng.next() : 0.f);
            }
            break;
        }
        case 1: {   // snare: "psh/k" - mid noise band plus a short 220 Hz body
            float lp = 0, lp2 = 0;
            const float a = (float) std::exp(-2.0 * kPi * 4500.0 / sr), b = (float) std::exp(-2.0 * kPi * 700.0 / sr);
            for (int i = 0; i < n; ++i) {
                const double t = i / sr;
                const float w = rng.next();
                lp = a * lp + (1 - a) * w;
                lp2 = b * lp2 + (1 - b) * lp;
                const float band = (lp - lp2) * 2.2f;
                out[(size_t) i] = (float) (band * 0.7 * std::exp(-t / 0.09) + 0.25 * std::sin(2 * kPi * 220 * t) * std::exp(-t / 0.03));
            }
            break;
        }
        case 2: {   // hat: "ts" - bright high-passed noise, short
            float x1 = 0, x2 = 0;
            for (int i = 0; i < n; ++i) {
                const double t = i / sr;
                const float w = rng.next();
                const float hp = w - 2.f * x1 + x2;   // second difference = steep high-pass
                x2 = x1; x1 = w;
                out[(size_t) i] = (float) (0.3 * hp * std::exp(-t / 0.04));
            }
            break;
        }
        default: break;
    }
}

Features Beatbox::extract(const float* x, int n) const
{
    const int N = fftN_;
    std::fill(re_.begin(), re_.end(), 0.f);
    std::fill(im_.begin(), im_.end(), 0.f);
    int zc = 0;
    for (int i = 0; i < std::min(n, N); ++i) {
        const float w = 0.5f - 0.5f * (float) std::cos(2.0 * kPi * i / (N - 1));
        re_[(size_t) i] = x[i] * w;
        if (i > 0 && ((x[i] >= 0) != (x[i - 1] >= 0))) ++zc;
    }
    fft(re_, im_);
    static const double edges[] = { 0, 200, 500, 1200, 3000, 6000, 1e9 };
    double band[6] = {}, total = 1e-12, cen = 0, logSum = 0;
    const int bins = N / 2;
    for (int k = 1; k < bins; ++k) {
        const double p = (double) re_[(size_t) k] * re_[(size_t) k] + (double) im_[(size_t) k] * im_[(size_t) k] + 1e-14;
        const double hz = k * sr_ / N;
        for (int b = 0; b < 6; ++b) if (hz >= edges[b] && hz < edges[b + 1]) { band[b] += p; break; }
        total += p;
        cen += p * hz;
        logSum += std::log(p);
    }
    Features f {};
    for (int b = 0; b < 6; ++b) f[(size_t) b] = (float) std::max(-4.0, std::log10(band[b] / total + 1e-9));
    const double centroid = cen / total;
    f[6] = (float) std::clamp(std::log2(std::max(centroid, 30.0) / 1000.0), -5.0, 5.0);
    f[7] = 4.f * (float) zc / (float) std::max(1, std::min(n, N));
    const double geo = std::exp(logSum / (bins - 1)), arith = total / (bins - 1);
    f[8] = 4.f * (float) std::clamp(geo / arith, 0.0, 1.0);
    return f;
}

void Beatbox::rebuildDefaults()
{
    for (int c = 0; c < kNumClasses; ++c) {
        models_[(size_t) c].hasDefault = c < 3;
        recompute(c);
    }
}

void Beatbox::recompute(int cls)
{
    auto& m = models_[(size_t) cls];
    if (m.examples.empty()) {
        if (m.hasDefault) {
            std::vector<float> ref;
            makeReference(cls, sr_, ref);
            ref.insert(ref.begin(), (size_t) preLen_, 0.f);   // live captures start with a short pre-roll
            Features acc {};
            const int starts[] = { 0, preLen_ / 2, preLen_ };
            for (int s : starts) {
                Features f = extract(ref.data() + s, fftN_);
                for (int k = 0; k < kNumFeatures; ++k) acc[(size_t) k] += f[(size_t) k] / 3.f;
            }
            m.prototype = acc;
        }
        return;
    }
    Features acc {};
    for (const auto& e : m.examples)
        for (int k = 0; k < kNumFeatures; ++k) acc[(size_t) k] += e[(size_t) k];
    for (auto& v : acc) v /= (float) m.examples.size();
    m.prototype = acc;
}

void Beatbox::addExample(int cls, const Features& f)
{
    if (cls < 0 || cls >= kNumClasses) return;
    auto& ex = models_[(size_t) cls].examples;
    if ((int) ex.size() >= kMaxExamples) ex.erase(ex.begin());
    ex.push_back(f);
    recompute(cls);
}

void Beatbox::clearClass(int cls)
{
    if (cls < 0 || cls >= kNumClasses) return;
    models_[(size_t) cls].examples.clear();
    recompute(cls);
}

void Beatbox::setExamples(int cls, const std::vector<Features>& ex)
{
    if (cls < 0 || cls >= kNumClasses) return;
    auto& m = models_[(size_t) cls];
    m.examples = ex;
    if ((int) m.examples.size() > kMaxExamples)
        m.examples.erase(m.examples.begin(), m.examples.end() - kMaxExamples);
    recompute(cls);
}

int Beatbox::classify(const Features& f, float* distance) const
{
    int best = -1;
    float bestD = 1e30f;
    for (int c = 0; c < kNumClasses; ++c) {
        const auto& m = models_[(size_t) c];
        if (!m.enabled()) continue;
        float d = 0;
        if (!m.examples.empty()) {
            // Trained classes: distance to the nearest example, so different "styles" of one sound work.
            float nd = 1e30f;
            for (const auto& e : m.examples) {
                float s = 0;
                for (int k = 0; k < kNumFeatures; ++k) { const float t = f[(size_t) k] - e[(size_t) k]; s += t * t; }
                nd = std::min(nd, s);
            }
            d = nd;
        } else {
            for (int k = 0; k < kNumFeatures; ++k) { const float t = f[(size_t) k] - m.prototype[(size_t) k]; d += t * t; }
        }
        if (d < bestD) { bestD = d; best = c; }
    }
    if (distance) *distance = std::sqrt(bestD);
    return best < 0 ? 0 : best;
}

void Beatbox::process(const float* x, int n, std::vector<Hit>& hits)
{
    const float ratio = 4.0f - 2.6f * sens_;          // fast/slow envelope jump needed (12 dB .. 4 dB)
    const float gate = std::pow(10.f, gateDb_ / 20.f);
    for (int i = 0; i < n; ++i) {
        float s = x[i];
        if (!std::isfinite(s)) s = 0.f;
        // DC / rumble high-pass for the detector only
        const float hp = hpA_ * (hpY1_ + s - hpX1_);
        hpX1_ = s; hpY1_ = hp;
        const float r = std::abs(hp);
        fast_ = r > fast_ ? fastA_ * fast_ + (1 - fastA_) * r : fastR_ * fast_ + (1 - fastR_) * r;
        slow_ = r > slow_ ? slowA_ * slow_ + (1 - slowA_) * r : slowR_ * slow_ + (1 - slowR_) * r;
        if (refractory_ > 0) --refractory_;

        if (capturing_) {
            cap_[(size_t) capPos_++] = s;
            capPeak_ = std::max(capPeak_, std::abs(s));
            if (capPos_ >= fftN_) {
                capturing_ = false;
                Hit h;
                h.offset = i;
                h.features = extract(cap_.data(), fftN_);
                h.cls = classify(h.features, &h.distance);
                const float db = gainToDb(capPeak_);
                const float t = std::clamp((db - gateDb_) / (-3.f - gateDb_), 0.f, 1.f);
                const float v = 100.f + ((20.f + 107.f * t) - 100.f) * velSens_;
                h.velocity = std::clamp((int) std::lround(v), 1, 127);
                hits.push_back(h);
            }
        } else if (refractory_ == 0 && fast_ > gate * 0.7f && fast_ > slow_ * ratio + 1e-6f) {
            capturing_ = true;
            refractory_ = refractoryLen_;
            capPeak_ = 0.f;
            // start the window with the pre-roll so the transient is complete
            capPos_ = 0;
            for (int k = 0; k < preLen_ && capPos_ < fftN_; ++k)
                cap_[(size_t) capPos_++] = pre_[(size_t) ((prePos_ + k) % preLen_)];
            cap_[(size_t) capPos_++] = s;
            capPeak_ = std::abs(s);
        }
        pre_[(size_t) prePos_] = s;
        prePos_ = (prePos_ + 1) % preLen_;
    }
}

} // namespace hm
