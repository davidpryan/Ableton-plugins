#include "PitchTracker.h"

namespace hm {

void PitchTracker::Biquad::lowpass(double sr, double fc, double q)
{
    const double w = 2.0 * 3.14159265358979 * fc / sr;
    const double c = std::cos(w), s = std::sin(w), alpha = s / (2.0 * q);
    const double a0 = 1.0 + alpha;
    b0 = (float) ((1.0 - c) * 0.5 / a0);
    b1 = (float) ((1.0 - c) / a0);
    b2 = b0;
    a1 = (float) (-2.0 * c / a0);
    a2 = (float) ((1.0 - alpha) / a0);
    z1 = z2 = 0;
}

void PitchTracker::prepare(double sampleRate)
{
    sr_ = sampleRate > 0 ? sampleRate : 44100.0;
    dec_ = std::max(1, (int) std::floor(sr_ / 20000.0));
    srD_ = sr_ / dec_;
    configure();
}

void PitchTracker::setRange(int r)
{
    r = std::clamp(r, 0, (int) NumRanges - 1);
    if (r == range_ && !ring_.empty()) return;
    range_ = r;
    configure();
}

void PitchTracker::configure()
{
    switch (range_) {
        case Low:  minHz_ = 50.f;  maxHz_ = 1000.f; break;
        case High: minHz_ = 140.f; maxHz_ = 3000.f; break;
        default:   minHz_ = 75.f;  maxHz_ = 1600.f; break;
    }
    maxHz_ = std::min(maxHz_, (float) (srD_ * 0.4));
    tauMax_ = (int) std::ceil(srD_ / minHz_) + 2;
    tauMin_ = std::max(2, (int) std::floor(srD_ / maxHz_));
    window_ = std::max(256, tauMax_ + 32);
    hop_ = std::max(32, (int) std::round(srD_ * 0.0055));   // ~5.5 ms between frames
    bufLen_ = window_ + tauMax_ + 2;
    ring_.assign((size_t) bufLen_, 0.f);
    frame_.assign((size_t) bufLen_, 0.f);
    diff_.assign((size_t) tauMax_ + 2, 0.f);
    aa1_.lowpass(sr_, std::min(srD_ * 0.42, sr_ * 0.45), 0.5412);
    aa2_.lowpass(sr_, std::min(srD_ * 0.42, sr_ * 0.45), 1.3066);
    reset();
}

void PitchTracker::reset()
{
    std::fill(ring_.begin(), ring_.end(), 0.f);
    writePos_ = sinceHop_ = filled_ = decPhase_ = 0;
    aa1_.z1 = aa1_.z2 = aa2_.z1 = aa2_.z2 = 0;
    histCount_ = 0;
}

void PitchTracker::process(const float* x, int n, std::vector<Frame>& out)
{
    for (int i = 0; i < n; ++i) {
        float s = x[i];
        if (!std::isfinite(s)) s = 0.f;
        if (dec_ > 1) s = aa2_.tick(aa1_.tick(s));
        if (++decPhase_ < dec_) continue;
        decPhase_ = 0;
        ring_[(size_t) writePos_] = s;
        writePos_ = (writePos_ + 1) % bufLen_;
        if (filled_ < bufLen_) ++filled_;
        if (++sinceHop_ >= hop_) {
            sinceHop_ = 0;
            Frame f;
            f.offset = i;
            analyse(f);
            out.push_back(f);
        }
    }
}

void PitchTracker::analyse(Frame& f)
{
    // Unroll the ring into a linear frame, oldest first.
    for (int k = 0; k < bufLen_; ++k)
        frame_[(size_t) k] = ring_[(size_t) ((writePos_ + k) % bufLen_)];

    // Level of the newest `window_` samples.
    const float* w = frame_.data() + (bufLen_ - window_);
    double e = 0;
    for (int j = 0; j < window_; ++j) e += (double) w[j] * w[j];
    const float rms = (float) std::sqrt(e / window_);
    f.rmsDb = gainToDb(rms);

    if (filled_ < bufLen_ || f.rmsDb < gateDb_) {
        f.voiced = false;
        histCount_ = 0;
        return;
    }

    // YIN difference function. The window starts tauMax_ before the newest samples so that
    // x[j + tau] stays inside the frame for every lag.
    const float* a = frame_.data() + (bufLen_ - window_ - tauMax_ - 1);
    diff_[0] = 0.f;
    for (int tau = 1; tau <= tauMax_; ++tau) {
        double d = 0;
        const float* b = a + tau;
        for (int j = 0; j < window_; ++j) {
            const float t = a[j] - b[j];
            d += (double) t * t;
        }
        diff_[(size_t) tau] = (float) d;
    }
    // Cumulative mean normalised difference.
    double running = 0;
    diff_[0] = 1.f;
    for (int tau = 1; tau <= tauMax_; ++tau) {
        running += diff_[(size_t) tau];
        diff_[(size_t) tau] = running > 0 ? (float) (diff_[(size_t) tau] * tau / running) : 1.f;
    }

    int best = -1;
    for (int tau = tauMin_; tau < tauMax_; ++tau) {
        if (diff_[(size_t) tau] < yinThresh_) {
            while (tau + 1 < tauMax_ && diff_[(size_t) tau + 1] < diff_[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    }
    if (best < 0) {
        float m = 1e9f;
        for (int tau = tauMin_; tau < tauMax_; ++tau)
            if (diff_[(size_t) tau] < m) { m = diff_[(size_t) tau]; best = tau; }
    }
    const float dmin = diff_[(size_t) best];
    f.confidence = std::clamp(1.f - dmin, 0.f, 1.f);

    // Parabolic interpolation around the minimum.
    float tauF = (float) best;
    if (best > 1 && best < tauMax_) {
        const float s0 = diff_[(size_t) best - 1], s1 = diff_[(size_t) best], s2 = diff_[(size_t) best + 1];
        const float den = s0 + s2 - 2.f * s1;
        if (std::abs(den) > 1e-9f) tauF += std::clamp(0.5f * (s0 - s2) / den, -1.f, 1.f);
    }
    const float hz = (float) (srD_ / tauF);
    f.voiced = dmin < yinThresh_ * 1.6f && hz >= minHz_ * 0.97f && hz <= maxHz_ * 1.03f;
    if (!f.voiced) { histCount_ = 0; return; }

    f.rawMidi = freqToMidi(hz);
    // Median of the last few estimates removes single-frame octave slips.
    if (histCount_ < (int) hist_.size()) hist_[(size_t) histCount_++] = f.rawMidi;
    else { std::rotate(hist_.begin(), hist_.begin() + 1, hist_.end()); hist_.back() = f.rawMidi; }
    std::array<float, 5> tmp = hist_;
    const int c = histCount_;
    const int use = std::min(c, 3);   // median of 3 keeps latency low
    std::sort(tmp.begin() + (c - use), tmp.begin() + c);
    f.midi = tmp[(size_t) (c - use + use / 2)];
}

} // namespace hm
