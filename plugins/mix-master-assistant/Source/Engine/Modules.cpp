#include "Modules.h"

namespace mma
{
// =============================================================================================
// Resonance suppressor
int ResonanceSuppressor::frameSizeFor(double fs)
{
    // keep about 47 Hz bin spacing at every sample rate
    return fs > 140000 ? 4096 : fs > 70000 ? 2048 : 1024;
}

void ResonanceSuppressor::prepare(double sampleRate)
{
    fs = sampleRate;
    N = frameSizeFor(fs);
    hop = N / 4;
    bins = N / 2 + 1;
    int order = 0; while ((1 << order) < N) ++order;
    fft.init(order);
    win.resize((size_t) N);
    for (int i = 0; i < N; ++i) win[(size_t) i] = (float) std::sqrt(0.5 - 0.5 * std::cos(2.0 * kPi * i / N));
    for (int c = 0; c < 2; ++c)
    {
        hist[c].assign((size_t) N, 0.0f);
        acc[c].assign((size_t) N, 0.0f);
        dryDelay[c].assign((size_t) N, 0.0f);
        X[c].assign((size_t) N, {});
        state[c].assign((size_t) bins, 0.0f);
        det[c].assign((size_t) bins, 0.0f);
    }
    pw.assign((size_t) bins, 0.0f);
    target.assign((size_t) bins, 0.0f);
    scratch.assign((size_t) (bins + 1) * 2, 0.0);
    reset();
}

void ResonanceSuppressor::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        std::fill(hist[c].begin(), hist[c].end(), 0.0f);
        std::fill(acc[c].begin(), acc[c].end(), 0.0f);
        std::fill(dryDelay[c].begin(), dryDelay[c].end(), 0.0f);
        std::fill(state[c].begin(), state[c].end(), 0.0f);
        std::fill(det[c].begin(), det[c].end(), 0.0f);
    }
    hpos = apos = cnt = dpos = 0;
    mixState = 0;
    wasActive = false;
    for (auto& d : display) d.store(0.0f);
    avgGr = 0;
}

void ResonanceSuppressor::computeTargetReduction(const float* P, int nb, double binHz, const ResonanceParams& p,
                                                 float* out, std::vector<double>& sc)
{
    if ((int) sc.size() < (nb + 1) * 2) sc.assign((size_t) (nb + 1) * 2, 0.0);
    double* pre = sc.data();            // prefix sums of the power spectrum
    double* pre2 = sc.data() + nb + 1;  // copy of the reduction (for the sharpness spread)
    // envelope = mean power around each bin (a log-domain mean would sit ~2.5 dB under noise and
    // treat ordinary noise fluctuations as resonances)
    double run = 0;
    pre[0] = 0;
    float mx = -300;
    for (int k = 0; k < nb; ++k) { run += std::pow(10.0, P[k] * 0.1); pre[k + 1] = run; mx = std::max(mx, P[k]); }
    const double oct = 1.0 - 0.85 * clampf(p.selectivity, 0, 1);
    const double h = std::pow(2.0, oct * 0.5) - 1.0;
    const float depth = clampf(p.depth, 0, 1);
    const double lo = std::max(20.0f, p.loHz), hi = std::max(lo * 1.5, (double) p.hiHz);
    for (int k = 0; k < nb; ++k)
    {
        const double f = k * binHz;
        if (k < 1 || f < 20.0 || P[k] < mx - 80.0f) { out[k] = 0; continue; }
        const int w = std::max(2, (int) std::lround(k * h));
        const int a = std::max(0, k - w), b = std::min(nb - 1, k + w);
        // leave the bin and its direct neighbours (a windowed sine's main lobe) out of the envelope
        const int c0 = std::max(a, k - 1), c1 = std::min(b, k + 1);
        const double sum = (pre[b + 1] - pre[a]) - (pre[c1 + 1] - pre[c0]);
        const int cnt = (b - a + 1) - (c1 - c0 + 1);
        const float env = (float) (10.0 * std::log10(std::max(1e-30, sum / (double) std::max(1, cnt))));
        const float excess = std::max(0.0f, P[k] - env - 4.5f);
        const double t1 = std::clamp(std::log2(f / lo) * 2.0 + 1.0, 0.0, 1.0);
        const double t2 = std::clamp(-std::log2(f / hi) * 2.0 + 1.0, 0.0, 1.0);
        out[k] = -std::min(24.0f, excess * depth * 1.2f) * (float) (t1 * t2);
    }
    // sharpness: low values spread each cut over its neighbours (a triangular dilation, so the
    // deepest cut keeps its depth and the notch gets wider)
    const float soft = 1.0f - clampf(p.sharpness, 0, 1);
    if (soft > 0.01f)
    {
        std::copy(out, out + nb, pre2);
        for (int k = 0; k < nb; ++k)
        {
            const int r = std::min(32, (int) std::lround(k * soft * 0.06));
            if (r < 1) continue;
            float m = (float) pre2[k];
            const int a = std::max(0, k - r), b = std::min(nb - 1, k + r);
            for (int j = a; j <= b; ++j)
                if (pre2[j] < m) m = std::min(m, (float) pre2[j] * (1.0f - (float) std::abs(k - j) / (float) (r + 1)));
            out[k] = m;
        }
    }
}

void ResonanceSuppressor::processFrame(const ResonanceParams& p)
{
    for (int c = 0; c < 2; ++c)
    {
        auto& x = X[c];
        for (int i = 0; i < N; ++i) x[(size_t) i] = std::complex<float>(hist[c][(size_t) ((hpos + i) % N)] * win[(size_t) i], 0.0f);
        fft.perform(x.data(), false);
    }
    const double binHz = fs / N;
    const float aAtt = (float) std::exp(-(double) hop / std::max(1.0, p.attackMs * 0.001 * fs));
    const float aRel = (float) std::exp(-(double) hop / std::max(1.0, p.releaseMs * 0.001 * fs));
    auto smoothInto = [&](std::vector<float>& st)
    {
        for (int k = 0; k < bins; ++k)
        {
            const float t = target[(size_t) k];
            const float a = t < st[(size_t) k] ? aAtt : aRel;
            st[(size_t) k] = t + a * (st[(size_t) k] - t);
        }
    };
    // detector: power smoothed over a few frames, so random noise fluctuations average out while
    // steady resonances stay put
    auto powerDb = [&](int c, int k, std::complex<float> v)
    {
        float& d = det[c][(size_t) k];
        d = 0.7f * d + 0.3f * std::norm(v);
        return 10.0f * std::log10(d + 1e-20f);
    };

    const bool ms = p.mode != RES_Stereo;
    if (ms)
        for (int k = 0; k < bins; ++k)
        {
            const auto L = X[0][(size_t) k], R = X[1][(size_t) k];
            X[0][(size_t) k] = 0.5f * (L + R);
            X[1][(size_t) k] = 0.5f * (L - R);
        }

    if (p.mode == RES_Stereo)
    {
        for (int k = 0; k < bins; ++k) pw[(size_t) k] = std::max(powerDb(0, k, X[0][(size_t) k]), powerDb(1, k, X[1][(size_t) k]));
        computeTargetReduction(pw.data(), bins, binHz, p, target.data(), scratch);
        smoothInto(state[0]);
        std::copy(state[0].begin(), state[0].end(), state[1].begin());
    }
    else
    {
        for (int c = 0; c < 2; ++c)
        {
            const bool process = p.mode == RES_MidSide || (p.mode == RES_Mid && c == 0) || (p.mode == RES_Side && c == 1);
            if (process)
            {
                for (int k = 0; k < bins; ++k) pw[(size_t) k] = powerDb(c, k, X[c][(size_t) k]);
                computeTargetReduction(pw.data(), bins, binHz, p, target.data(), scratch);
            }
            else std::fill(target.begin(), target.end(), 0.0f);
            smoothInto(state[c]);
        }
    }

    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < bins; ++k)
        {
            const float g = state[c][(size_t) k] < -0.001f ? std::pow(10.0f, state[c][(size_t) k] * 0.05f) : 1.0f;
            X[c][(size_t) k] *= g;
        }
    if (ms)
        for (int k = 0; k < bins; ++k)
        {
            const auto M = X[0][(size_t) k], S = X[1][(size_t) k];
            X[0][(size_t) k] = M + S;
            X[1][(size_t) k] = M - S;
        }

    const float scale = 1.0f / (float) (N * 2); // unscaled inverse FFT; sqrt-Hann^2 at 75 % overlap sums to 2
    for (int c = 0; c < 2; ++c)
    {
        auto& x = X[c];
        for (int k = 1; k < N / 2; ++k) x[(size_t) (N - k)] = std::conj(x[(size_t) k]);
        x[(size_t) (N / 2)] = std::complex<float>(x[(size_t) (N / 2)].real(), 0.0f);
        x[0] = std::complex<float>(x[0].real(), 0.0f);
        fft.perform(x.data(), true);
        for (int i = 0; i < N; ++i) acc[c][(size_t) ((apos + i) % N)] += x[(size_t) i].real() * win[(size_t) i] * scale;
    }

    // display
    double sum = 0; int cntIn = 0;
    for (int k = 0; k < bins; ++k)
    {
        const double f = k * binHz;
        if (f >= p.loHz && f <= p.hiHz) { sum += std::min(state[0][(size_t) k], state[1][(size_t) k]); ++cntIn; }
    }
    avgGr = cntIn > 0 ? (float) (sum / cntIn) : 0.0f;
    for (int d = 0; d < kDisplayBins; ++d)
    {
        const double f0 = 20.0 * std::pow(1000.0, (double) d / kDisplayBins), f1 = 20.0 * std::pow(1000.0, (double) (d + 1) / kDisplayBins);
        const int k0 = std::clamp((int) (f0 / binHz), 0, bins - 1), k1 = std::clamp((int) std::ceil(f1 / binHz), k0, bins - 1);
        float m = 0;
        for (int k = k0; k <= k1; ++k) m = std::min(m, std::min(state[0][(size_t) k], state[1][(size_t) k]));
        const float old = display[d].load(std::memory_order_relaxed);
        display[d].store(std::min(m, old * 0.7f + m * 0.3f), std::memory_order_relaxed);
    }
}

void ResonanceSuppressor::process(float* l, float* r, int n, const ResonanceParams& p)
{
    const bool want = p.on && (p.mix > 0.0005f || p.delta);
    if (want && !wasActive)
    {
        // start the STFT from a clean state; the wet path is valid one frame later
        for (int c = 0; c < 2; ++c) { std::fill(acc[c].begin(), acc[c].end(), 0.0f); std::fill(hist[c].begin(), hist[c].end(), 0.0f); std::fill(state[c].begin(), state[c].end(), 0.0f); }
        cnt = 0;
    }
    const float mixT = want ? (p.delta ? 1.0f : clampf(p.mix, 0, 1)) : 0.0f;
    const float step = (float) (1.0 / (0.02 * fs));
    const bool computing = want || mixState > 0.0f;
    if (want && !wasActive) warm = N;
    wasActive = want;
    for (int i = 0; i < n; ++i)
    {
        const float xl = l[i], xr = r[i];
        const float dl = dryDelay[0][(size_t) dpos], dr = dryDelay[1][(size_t) dpos];
        dryDelay[0][(size_t) dpos] = xl; dryDelay[1][(size_t) dpos] = xr;
        if (++dpos >= N) dpos = 0;
        if (!computing) { l[i] = dl; r[i] = dr; continue; }
        hist[0][(size_t) hpos] = xl; hist[1][(size_t) hpos] = xr;
        if (++hpos >= N) hpos = 0;
        const float wl = acc[0][(size_t) apos], wr = acc[1][(size_t) apos];
        acc[0][(size_t) apos] = 0; acc[1][(size_t) apos] = 0;
        if (++apos >= N) apos = 0;
        if (++cnt >= hop) { cnt = 0; processFrame(p); }
        if (warm > 0) --warm;
        else if (mixState < mixT) mixState = std::min(mixT, mixState + step);
        else if (mixState > mixT) mixState = std::max(mixT, mixState - step);
        if (p.delta && want) { l[i] = (dl - wl) * mixState; r[i] = (dr - wr) * mixState; }
        else { l[i] = dl + mixState * (wl - dl); r[i] = dr + mixState * (wr - dr); }
    }
    if (!want && mixState <= 0.0f)
    {
        for (auto& d : display) d.store(0.0f, std::memory_order_relaxed);
        avgGr = 0;
    }
}

// =============================================================================================
// Auto EQ
void AutoEq::prepare(double sampleRate)
{
    fs = sampleRate;
    for (int i = 0; i < kBands; ++i) analysis[i].bandpass(std::min(bandHz(i), fs * 0.45), 2.87, fs);
    reset();
}

void AutoEq::reset()
{
    for (int i = 0; i < kBands; ++i)
    {
        analysis[i].reset();
        ms[i] = 0; smoothedGain[i] = 0; appliedGain[i] = 0;
        filt[0][i] = Biquad(); filt[1][i] = Biquad();
        gainDb[i].store(0); levelDb[i].store(-120);
    }
    counter = 0; active = 0;
}

void AutoEq::computeGains(const float* lv, const AutoEqParams& p, float* g)
{
    double sw = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    float w[kBands];
    const double lo = std::max(20.0f, p.loHz), hi = std::max(lo * 1.5, (double) p.hiHz);
    for (int i = 0; i < kBands; ++i)
    {
        const double f = bandHz(i);
        const double t1 = std::clamp(std::log2(f / lo) * 2.0 + 1.0, 0.0, 1.0), t2 = std::clamp(-std::log2(f / hi) * 2.0 + 1.0, 0.0, 1.0);
        w[i] = lv[i] > -90.0f ? (float) (t1 * t2) : 0.0f;
        const double x = std::log2(f / 1000.0);
        sw += w[i]; sx += w[i] * x; sy += w[i] * lv[i]; sxx += w[i] * x * x; sxy += w[i] * x * lv[i];
    }
    if (sw < 2.0) { for (int i = 0; i < kBands; ++i) g[i] = 0; return; }
    const double den = sw * sxx - sx * sx;
    const double b = std::abs(den) > 1e-9 ? (sw * sxy - sx * sy) / den : 0.0;
    const double a = (sy - b * sx) / sw;
    const double tilt = clampf(p.bias, -1, 1) * 1.5; // dB per octave
    for (int i = 0; i < kBands; ++i)
    {
        const double x = std::log2(bandHz(i) / 1000.0);
        const double d = lv[i] - (a + (b + tilt) * x);
        double gi = d > 0 ? -clampf(p.tame, 0, 1) * d * 0.8 : -clampf(p.recover, 0, 1) * d * 0.6;
        gi = std::clamp(gi, -9.0, 6.0);
        gi += clampf(p.brighten, 0, 1) * 4.0 * std::clamp(std::log2(bandHz(i) / 2000.0) / 3.0, 0.0, 1.0);
        g[i] = (float) (gi * w[i]);
    }
}

void AutoEq::process(float* l, float* r, int n, const AutoEqParams& p)
{
    const float activeT = p.on ? 1.0f : 0.0f;
    if (!p.on && active <= 0.0f) return;
    const float aMs = (float) (1.0 / std::max(1.0, p.speedS * fs));
    const int kUpdate = 32;
    const float gStep = std::min(1.0f, (float) (kUpdate / (0.2 * fs)));
    for (int i = 0; i < n; ++i)
    {
        const float m = 0.5f * (l[i] + r[i]);
        for (int b = 0; b < kBands; ++b) { const float y = analysis[b].process(m); ms[b] += aMs * (y * y - ms[b]); }
        if (++counter >= kUpdate)
        {
            counter = 0;
            active = activeT > active ? std::min(1.0f, active + gStep) : std::max(0.0f, active - gStep);
            float lv[kBands], tg[kBands];
            float total = 0;
            for (int b = 0; b < kBands; ++b) { lv[b] = 10.0f * std::log10(ms[b] + 1e-14f) + 3.0f; total += ms[b]; levelDb[b].store(lv[b], std::memory_order_relaxed); }
            const bool silent = 10.0f * std::log10(total + 1e-14f) < -75.0f;
            if (!silent) computeGains(lv, p, tg);
            for (int b = 0; b < kBands; ++b)
            {
                if (!silent) smoothedGain[b] += gStep * (tg[b] - smoothedGain[b]);
                const float want = smoothedGain[b] * active;
                if (std::abs(want - appliedGain[b]) > 0.02f || (want == 0.0f && appliedGain[b] != 0.0f))
                {
                    appliedGain[b] = std::abs(want) < 0.01f ? 0.0f : want;
                    filt[0][b].peak(std::min(bandHz(b), fs * 0.45), 2.0, appliedGain[b], fs);
                    filt[1][b].b0 = filt[0][b].b0; filt[1][b].b1 = filt[0][b].b1; filt[1][b].b2 = filt[0][b].b2;
                    filt[1][b].a1 = filt[0][b].a1; filt[1][b].a2 = filt[0][b].a2;
                }
                gainDb[b].store(appliedGain[b], std::memory_order_relaxed);
            }
        }
        float xl = l[i], xr = r[i];
        for (int b = 0; b < kBands; ++b)
            if (appliedGain[b] != 0.0f) { xl = filt[0][b].process(xl); xr = filt[1][b].process(xr); }
        l[i] = xl; r[i] = xr;
    }
}

// =============================================================================================
// Parametric EQ
void ParamEq::prepare(double sampleRate)
{
    fs = sampleRate;
    first = true;
    reset();
}

void ParamEq::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        for (auto& b : bands[c]) b.reset();
        for (auto& b : hp[c]) b.reset();
        for (auto& b : lp[c]) b.reset();
    }
}

void ParamEq::design(const EqParams& p, int b, double fs, Biquad& out)
{
    const double f = std::clamp((double) p.freq[b], 20.0, fs * 0.45);
    if (b == 0) lowShelf(out, f, p.gain[b], fs);
    else if (b == kEqBands - 1) highShelf(out, f, p.gain[b], fs);
    else out.peak(f, std::max(0.1f, p.q[b]), p.gain[b], fs);
}

double ParamEq::responseDb(const EqParams& p, double hz, double fs)
{
    double m = 1;
    for (int b = 0; b < kEqBands; ++b)
    {
        if (std::abs(p.gain[b]) < 0.01f) continue;
        Biquad q; design(p, b, fs, q);
        m *= biquadMag(q, hz, fs);
    }
    if (p.hpHz > 10.5f)
    {
        Biquad a, b; a.highpass(p.hpHz, 0.5412, fs); b.highpass(p.hpHz, 1.3066, fs);
        m *= biquadMag(a, hz, fs) * biquadMag(b, hz, fs);
    }
    if (p.lpHz < 21900.0f && p.lpHz < fs * 0.45)
    {
        Biquad a, b; a.lowpass(p.lpHz, 0.5412, fs); b.lowpass(p.lpHz, 1.3066, fs);
        m *= biquadMag(a, hz, fs) * biquadMag(b, hz, fs);
    }
    return 20.0 * std::log10(std::max(m, 1e-9));
}

void ParamEq::process(float* l, float* r, int n, const EqParams& p)
{
    if (!p.on) { first = true; hpOn = lpOn = false; for (auto& b : bandOn) b = false; return; }
    // Band frequency / gain / Q glide toward their targets (about 20 ms) and the biquads are redesigned every
    // 32 samples, so automation and dragging points in the display do not zipper.
    constexpr int kSub = 32;
    const double a = 1.0 - std::exp(-(double) kSub / (0.02 * fs));
    if (first)
    {
        cur = p;
        for (int c = 0; c < 2; ++c) for (int b = 0; b < kEqBands; ++b) bands[c][b].reset();
    }
    if (first || p.hpHz != lastHp)
        for (int c = 0; c < 2; ++c) { hp[c][0].highpass(std::max(10.0f, p.hpHz), 0.5412, fs); hp[c][1].highpass(std::max(10.0f, p.hpHz), 1.3066, fs); }
    if (first || p.lpHz != lastLp)
        for (int c = 0; c < 2; ++c) { lp[c][0].lowpass(std::min((double) p.lpHz, fs * 0.45), 0.5412, fs); lp[c][1].lowpass(std::min((double) p.lpHz, fs * 0.45), 1.3066, fs); }
    const bool useHp = p.hpHz > 10.5f, useLp = p.lpHz < 21900.0f && p.lpHz < fs * 0.45;
    if (useHp && !hpOn) for (int c = 0; c < 2; ++c) { hp[c][0].reset(); hp[c][1].reset(); }
    if (useLp && !lpOn) for (int c = 0; c < 2; ++c) { lp[c][0].reset(); lp[c][1].reset(); }
    hpOn = useHp; lpOn = useLp; lastHp = p.hpHz; lastLp = p.lpHz;
    float* io[2] = { l, r };
    for (int pos = 0; pos < n; pos += kSub)
    {
        const int len = std::min(kSub, n - pos);
        bool useBand[kEqBands];
        for (int b = 0; b < kEqBands; ++b)
        {
            const bool moved = first || cur.freq[b] != p.freq[b] || cur.gain[b] != p.gain[b] || cur.q[b] != p.q[b];
            if (!first && moved)
            {
                const double lf = std::log((double) cur.freq[b]), tf = std::log((double) std::max(1.0f, p.freq[b]));
                const double lq = std::log((double) std::max(0.05f, cur.q[b])), tq = std::log((double) std::max(0.05f, p.q[b]));
                cur.freq[b] = std::abs(tf - lf) < 1e-4 ? p.freq[b] : (float) std::exp(lf + (tf - lf) * a);
                cur.q[b] = std::abs(tq - lq) < 1e-4 ? p.q[b] : (float) std::exp(lq + (tq - lq) * a);
                cur.gain[b] = std::abs(p.gain[b] - cur.gain[b]) < 0.002f ? p.gain[b] : cur.gain[b] + (float) ((p.gain[b] - cur.gain[b]) * a);
            }
            useBand[b] = std::abs(cur.gain[b]) >= 0.01f;
            if (useBand[b] && !bandOn[b]) for (int c = 0; c < 2; ++c) bands[c][b].reset();   // no stale state when a band wakes up
            bandOn[b] = useBand[b];
            if (moved && useBand[b])
            {
                Biquad d; design(cur, b, fs, d);
                for (int c = 0; c < 2; ++c) { bands[c][b].b0 = d.b0; bands[c][b].b1 = d.b1; bands[c][b].b2 = d.b2; bands[c][b].a1 = d.a1; bands[c][b].a2 = d.a2; }
            }
        }
        first = false;
        for (int c = 0; c < 2; ++c)
            for (int i = pos; i < pos + len; ++i)
            {
                float x = io[c][i];
                if (useHp) x = hp[c][1].process(hp[c][0].process(x));
                for (int b = 0; b < kEqBands; ++b) if (useBand[b]) x = bands[c][b].process(x);
                if (useLp) x = lp[c][1].process(lp[c][0].process(x));
                io[c][i] = x;
            }
    }
}

// =============================================================================================
// Multiband dynamics and imager
void MultibandImager::prepare(double sampleRate)
{
    fs = sampleRate;
    lastX[0] = lastX[1] = lastX[2] = -1;
    lastAtt = lastRel = -1;
    reset();
}

void MultibandImager::reset()
{
    xl.reset(); xr.reset();
    for (int b = 0; b < kMbBands; ++b) { env[b].z = -120.0f; grDb[b].store(0); }
    mixG = 0;
    smPrimed = false;
}

float MultibandImager::staticCurveDb(float lvl, float thr, float ratio)
{
    const float knee = 6.0f, over = lvl - thr, slope = 1.0f - 1.0f / std::max(1.0f, ratio);
    if (over <= -knee * 0.5f) return 0.0f;
    if (over >= knee * 0.5f) return -over * slope;
    const float o = over + knee * 0.5f;
    return -slope * o * o / (2.0f * knee);
}

void MultibandImager::process(float* l, float* r, int n, const MultibandParams& p)
{
    if (!p.mbOn && !p.imgOn) { for (auto& g : grDb) g.store(0); return; }
    float x[3] = { p.xover[0], std::max(p.xover[1], p.xover[0] * 1.5f), 0 };
    x[2] = std::max(p.xover[2], x[1] * 1.5f);
    if (x[0] != lastX[0] || x[1] != lastX[1] || x[2] != lastX[2])
    {
        xl.setup(kMbBands, x, fs); xr.setup(kMbBands, x, fs);
        std::copy(x, x + 3, lastX);
    }
    if (p.attackMs != lastAtt || p.releaseMs != lastRel)
    {
        for (auto& e : env) e.set(p.attackMs * 0.001, p.releaseMs * 0.001, fs);
        lastAtt = p.attackMs; lastRel = p.releaseMs;
    }
    float makeup[kMbBands], width[kMbBands];
    for (int b = 0; b < kMbBands; ++b)
    {
        makeup[b] = p.mbOn ? dbToGain(p.gainDb[b]) : 1.0f;
        width[b] = p.imgOn ? clampf(p.width[b], 0, 2) : 1.0f;
        grBlock[b] = 0;
    }
    const float mixT = p.mbOn ? clampf(p.mix, 0, 1) : 1.0f;
    if (!smPrimed) { std::copy(makeup, makeup + kMbBands, sMakeup); std::copy(width, width + kMbBands, sWidth); sMix = mixT; smPrimed = true; }
    const float sc = (float) std::exp(-1.0 / (0.02 * fs));   // ~20 ms glide for automation
    for (int i = 0; i < n; ++i)
    {
        sMix = mixT + sc * (sMix - mixT);
        if (std::abs(sMix - mixT) < 1e-5f) sMix = mixT;
        for (int b = 0; b < kMbBands; ++b)
        {
            sMakeup[b] = makeup[b] + sc * (sMakeup[b] - makeup[b]);
            sWidth[b] = width[b] + sc * (sWidth[b] - width[b]);
            if (std::abs(sWidth[b] - width[b]) < 1e-5f) sWidth[b] = width[b];
        }
        const float mix = sMix;
        float bl[kMbBands], br[kMbBands];
        xl.split(l[i], bl);
        xr.split(r[i], br);
        float ol = 0, orr = 0;
        for (int b = 0; b < kMbBands; ++b)
        {
            float g = sMakeup[b];
            if (p.mbOn)
            {
                const float lvl = gainToDb(std::max(std::abs(bl[b]), std::abs(br[b])));
                const float e = env[b].process(lvl);
                const float gr = staticCurveDb(e, p.thresh[b], p.ratio[b]);
                grBlock[b] = std::min(grBlock[b], gr);
                g *= dbToGain(gr);
            }
            float a = bl[b] * g, c = br[b] * g;
            if (sWidth[b] != 1.0f)
            {
                const float m = 0.5f * (a + c), s = 0.5f * (a - c) * sWidth[b];
                a = m + s; c = m - s;
            }
            ol += a; orr += c;
        }
        if (mix < 1.0f)
        {
            const float dl = xl.dryChain(l[i]), dr = xr.dryChain(r[i]);
            ol = dl + mix * (ol - dl); orr = dr + mix * (orr - dr);
        }
        else { xl.dryChain(l[i]); xr.dryChain(r[i]); }
        l[i] = ol; r[i] = orr;
    }
    for (int b = 0; b < kMbBands; ++b) grDb[b].store(grBlock[b], std::memory_order_relaxed);
}
} // namespace mma
