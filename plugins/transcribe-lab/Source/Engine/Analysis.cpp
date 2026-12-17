#include "Analysis.h"
#include "Dsp.h"
#include <algorithm>
#include <numeric>

namespace tl
{
int Analysis::chordIndexAt (double t) const
{
    if (chords.empty()) return -1;
    auto it = std::upper_bound (chords.begin(), chords.end(), t, [] (double v, const ChordEvent& c) { return v < c.start; });
    if (it == chords.begin()) return 0;
    return (int) (it - chords.begin()) - 1;
}

int Analysis::beatIndexAt (double t) const
{
    auto it = std::upper_bound (beats.begin(), beats.end(), t);
    return (int) (it - beats.begin()) - 1;
}

double Analysis::barStartAtOrBefore (double t) const
{
    int i = beatIndexAt (t);
    if (i < 0) return beats.empty() ? t : beats.front();
    while (i > 0 && ! isDownbeat (i)) --i;
    return beats[(size_t) i];
}

KeyGuess Analysis::keyInRange (double t0, double t1) const
{
    std::array<float, 12> h {};
    if (frameHop <= 0) return {};
    const int a = std::max (0, (int) (t0 / frameHop)), b = std::min ((int) chroma.size(), (int) (t1 / frameHop) + 1);
    for (int i = a; i < b; ++i) for (int k = 0; k < 12; ++k) h[(size_t) k] += chroma[(size_t) i][(size_t) k];
    float tot = 0; for (float v : h) tot += v;
    if (tot <= 1e-9f) return {};
    // Key profile correlation, plus how well the chords in the range fit each key.
    auto sc = keyCorrelations (h);
    double dur = 0;
    std::array<double, 24> fit {};
    for (const auto& c : chords)
    {
        const double d = std::min (c.end, t1) - std::max (c.start, t0);
        if (d <= 0 || c.root < 0) continue;
        dur += d;
        for (int k = 0; k < 24; ++k) fit[(size_t) k] += d * chordKeyFit (c.root, c.type, k % 12, k >= 12);
    }
    if (dur > 0) for (int k = 0; k < 24; ++k) sc[(size_t) k] += (float) (0.6 * fit[(size_t) k] / dur);
    return pickKey (sc, dur > 0 ? 0.5f : 0.2f, 3.f);
}

namespace
{
bool cancelled (const std::atomic<bool>* c) { return c && c->load(); }
void report (std::atomic<float>* p, float v) { if (p) p->store (v); }

std::vector<float> movingAverageSubtract (const std::vector<float>& x, int half)
{
    std::vector<float> out (x.size());
    std::vector<double> cs (x.size() + 1, 0.0);
    for (size_t i = 0; i < x.size(); ++i) cs[i + 1] = cs[i] + x[i];
    for (size_t i = 0; i < x.size(); ++i)
    {
        const size_t a = i >= (size_t) half ? i - (size_t) half : 0, b = std::min (x.size(), i + (size_t) half + 1);
        const double mean = (cs[b] - cs[a]) / (double) (b - a);
        out[i] = std::max (0.f, x[i] - (float) mean);
    }
    return out;
}

// Chord template including the first few harmonics of every chord tone.
std::array<float, 12> chordTemplate (int root, int type)
{
    std::array<float, 12> t {};
    const auto& ct = chordTypes()[(size_t) type];
    for (int i = 0; i < ct.count; ++i)
    {
        const int pc = (root + ct.iv[i]) % 12;
        const float w = i == 0 ? 1.15f : 1.f;
        t[(size_t) pc] += w;
        t[(size_t) ((pc + 7) % 12)] += 0.25f * w;
        t[(size_t) ((pc + 4) % 12)] += 0.08f * w;
    }
    float n = 0; for (float v : t) n += v * v;
    n = std::sqrt (n);
    for (auto& v : t) v /= n;
    return t;
}

void normalise (std::array<float, 12>& c)
{
    float n = 0; for (float v : c) n += v * v;
    n = std::sqrt (n);
    if (n > 1e-12f) for (auto& v : c) v /= n;
}
} // namespace

double estimateTempo (const std::vector<float>& env, double fps)
{
    if (env.size() < 64) return 0;
    const int lagMin = std::max (2, (int) std::floor (fps * 60.0 / 240.0)), lagMax = (int) std::ceil (fps * 60.0 / 45.0);
    const int maxLag = std::min ((int) env.size() / 2, lagMax * 2 + 2);
    if (maxLag <= lagMin + 2) return 0;
    std::vector<double> ac ((size_t) maxLag + 1, 0.0);
    for (int L = 0; L <= maxLag; ++L)
    {
        double s = 0;
        for (size_t i = 0; i + (size_t) L < env.size(); ++i) s += (double) env[i] * env[i + (size_t) L];
        ac[(size_t) L] = s / (double) (env.size() - (size_t) L);
    }
    if (ac[0] <= 1e-12) return 0;
    auto acAt = [&] (double L) {
        const int i = (int) L; if (i < 0 || i + 1 > maxLag) return 0.0;
        const double t = L - i; return ac[(size_t) i] * (1 - t) + ac[(size_t) i + 1] * t;
    };
    double best = -1; int bestL = 0;
    std::vector<double> score ((size_t) lagMax + 2, 0.0);
    for (int L = lagMin; L <= std::min (lagMax, maxLag); ++L)
    {
        const double bpm = 60.0 * fps / L;
        const double oct = std::log2 (bpm / 115.0) / 0.9;
        const double w = std::exp (-0.5 * oct * oct);
        const double s = w * (acAt (L) + 0.5 * acAt (2.0 * L));
        score[(size_t) L] = s;
        if (s > best) { best = s; bestL = L; }
    }
    if (bestL <= lagMin || bestL >= std::min (lagMax, maxLag)) return bestL > 0 ? 60.0 * fps / bestL : 0;
    const double a = score[(size_t) bestL - 1], b = score[(size_t) bestL], c = score[(size_t) bestL + 1];
    const double den = a - 2 * b + c;
    const double d = std::abs (den) > 1e-15 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0;
    return 60.0 * fps / (bestL + d);
}

Analysis analyse (const float* mono, int n, double sr, const std::atomic<bool>* cancel, std::atomic<float>* progress)
{
    Analysis A;
    if (mono == nullptr || n <= 0 || sr <= 0) return A;
    A.duration = n / sr;
    report (progress, 0.02f);

    // ---- 1. Low-pass and decimate to about 11 kHz -------------------------------------------
    const int dec = std::max (1, (int) std::lround (sr / 11025.0));
    const double fs = sr / dec;
    std::vector<float> x;
    x.reserve ((size_t) (n / dec + 1));
    {
        Biquad f1, f2;
        const double fc = std::min (4800.0, fs * 0.42);
        f1.set (Biquad::LowPass, sr, fc, 0.5412); f2.set (Biquad::LowPass, sr, fc, 1.3066);
        for (int i = 0; i < n; ++i)
        {
            const float y = f2.process (f1.process (mono[i]));
            if (i % dec == 0) x.push_back (y);
        }
    }
    const int len = (int) x.size();
    if (len < 4096) { A.valid = true; return A; }
    report (progress, 0.08f);

    // ---- 2. Onset envelope: log spectral flux, 1024-point frames, hop 128 ---------------------
    const int N1 = 1024, hop1 = 128;
    const double fps = fs / hop1;
    std::vector<float> flux, bassFlux;
    {
        FFT fft (10);
        const auto w = hann (N1);
        std::vector<cpx> buf ((size_t) N1);
        std::vector<float> prev ((size_t) N1 / 2 + 1, 0.f), cur ((size_t) N1 / 2 + 1);
        const int bassBin = std::max (2, (int) (150.0 * N1 / fs));
        for (int s = 0; s + N1 <= len; s += hop1)
        {
            for (int i = 0; i < N1; ++i) buf[(size_t) i] = cpx (x[(size_t) (s + i)] * w[(size_t) i], 0.f);
            fft.forward (buf.data());
            float f = 0, fb = 0;
            for (int k = 1; k <= N1 / 2; ++k)
            {
                cur[(size_t) k] = std::log1p (1000.f * std::abs (buf[(size_t) k]) / N1);
                const float d = std::max (0.f, cur[(size_t) k] - prev[(size_t) k]);
                f += d; if (k <= bassBin) fb += d;
            }
            if (s == 0) { f = 0; fb = 0; }
            std::swap (prev, cur);
            flux.push_back (f); bassFlux.push_back (fb);
            if (((s / hop1) & 255) == 0) { if (cancelled (cancel)) return A; }
        }
    }
    auto env = movingAverageSubtract (flux, (int) (fps * 0.25));
    {
        double m = 0, v = 0;
        for (float e : env) m += e;
        m /= std::max<size_t> (1, env.size());
        for (float e : env) v += (e - m) * (e - m);
        const double sd = std::sqrt (v / std::max<size_t> (1, env.size()));
        if (sd > 1e-9) for (auto& e : env) e = (float) (e / sd);
        else std::fill (env.begin(), env.end(), 0.f);
    }
    const double frameOffset = (N1 / 2.0) / fs;   // flux frame index -> time of the window centre
    report (progress, 0.22f);

    // ---- 3. Tempo and beat tracking (dynamic programming, Ellis 2007) ------------------------
    A.bpm = estimateTempo (env, fps);
    if (A.bpm > 0)
    {
        const double P = fps * 60.0 / A.bpm;
        const int F = (int) env.size();
        std::vector<double> C ((size_t) F, 0.0);
        std::vector<int> back ((size_t) F, -1);
        const double alpha = 120.0;
        for (int t = 0; t < F; ++t)
        {
            const int lo = t - (int) std::round (2 * P), hi = t - (int) std::round (P / 2);
            double best = -1e30; int arg = -1;
            for (int tau = std::max (0, lo); tau <= hi; ++tau)
            {
                const double lg = std::log ((t - tau) / P);
                const double v = C[(size_t) tau] - alpha * lg * lg;
                if (v > best) { best = v; arg = tau; }
            }
            C[(size_t) t] = env[(size_t) t] + (arg >= 0 ? std::max (0.0, best) : 0.0);
            back[(size_t) t] = arg >= 0 && best > 0 ? arg : -1;
        }
        int t = F - 1; double bestEnd = -1e30;
        for (int i = std::max (0, F - (int) std::ceil (P)); i < F; ++i) if (C[(size_t) i] > bestEnd) { bestEnd = C[(size_t) i]; t = i; }
        std::vector<int> bf;
        while (t >= 0) { bf.push_back (t); t = back[(size_t) t]; }
        std::reverse (bf.begin(), bf.end());
        // Extend the grid back to the start of the clip at the beat period so bar counting covers intros.
        for (int b : bf) A.beats.push_back (b / fps + frameOffset);
        if (A.beats.size() >= 4)
        {
            const double period = 60.0 / A.bpm;
            while (A.beats.front() - period > 0.02) A.beats.insert (A.beats.begin(), A.beats.front() - period);
            while (A.beats.back() + period < A.duration - 0.02) A.beats.push_back (A.beats.back() + period);
        }
        else A.beats.clear();
        // Re-estimate the tempo from the tracked beats (median inter-beat interval).
        if (A.beats.size() >= 8)
        {
            std::vector<double> d;
            for (size_t i = 1; i < A.beats.size(); ++i) d.push_back (A.beats[i] - A.beats[i - 1]);
            std::nth_element (d.begin(), d.begin() + (long) d.size() / 2, d.end());
            const double med = d[d.size() / 2];
            if (med > 0.2 && med < 1.5 && std::abs (60.0 / med - A.bpm) < A.bpm * 0.04) A.bpm = 60.0 / med;
        }
        if (A.beats.empty()) A.bpm = 0;
    }
    if (cancelled (cancel)) return A;
    report (progress, 0.4f);

    // ---- 4. Spectral peaks for tuning and chroma: 4096-point frames, hop 512 -----------------
    const int N2 = 4096, hop2 = 512;
    struct Peak { float midi, mag; };
    std::vector<std::vector<Peak>> peaks;
    std::vector<float> frameEnergy;
    {
        FFT fft (12);
        const auto w = hann (N2);
        std::vector<cpx> buf ((size_t) N2);
        std::vector<float> lm ((size_t) N2 / 2 + 1);
        const int kLo = std::max (2, (int) (27.0 * N2 / fs)), kHi = std::min (N2 / 2 - 2, (int) (2100.0 * N2 / fs));
        int frames = 0;
        for (int s = -N2 / 2; s + N2 / 2 <= len; s += hop2, ++frames)
        {
            for (int i = 0; i < N2; ++i)
            {
                const int j = s + i;
                buf[(size_t) i] = cpx ((j >= 0 && j < len ? x[(size_t) j] : 0.f) * w[(size_t) i], 0.f);
            }
            fft.forward (buf.data());
            float mx = 0, en = 0;
            for (int k = 0; k <= N2 / 2; ++k)
            {
                const float m = std::abs (buf[(size_t) k]) / (N2 * 0.25f);
                lm[(size_t) k] = m; mx = std::max (mx, m); en += m * m;
            }
            frameEnergy.push_back (en);
            std::vector<Peak> pk;
            const float thr = std::max (mx * 0.015f, 1e-5f);
            for (int k = kLo; k <= kHi; ++k)
            {
                const float b = lm[(size_t) k];
                if (b < thr || b <= lm[(size_t) k - 1] || b < lm[(size_t) k + 1] || b <= lm[(size_t) k - 2] || b < lm[(size_t) k + 2]) continue;
                const float la = std::log (lm[(size_t) k - 1] + 1e-12f), lb = std::log (b + 1e-12f), lc = std::log (lm[(size_t) k + 1] + 1e-12f);
                const float den = la - 2 * lb + lc;
                const float d = std::abs (den) > 1e-9f ? std::clamp (0.5f * (la - lc) / den, -0.5f, 0.5f) : 0.f;
                const double f = (k + d) * fs / N2;
                const float magP = std::exp (lb - 0.25f * (la - lc) * d);
                pk.push_back ({ (float) (69.0 + 12.0 * std::log2 (f / 440.0)), magP });
            }
            peaks.push_back (std::move (pk));
            if ((frames & 63) == 0)
            {
                if (cancelled (cancel)) return A;
                report (progress, 0.4f + 0.35f * (float) s / (float) len);
            }
        }
    }
    A.frameHop = hop2 / fs;

    // ---- 5. Tuning: weighted circular mean of the peaks' offsets from equal temperament ------
    {
        double S = 0, Cc = 0;
        for (const auto& fr : peaks)
            for (const auto& p : fr)
            {
                if (p.midi < 45 || p.midi > 100) continue;   // low peaks are too coarse at this resolution
                const double dev = p.midi - std::round (p.midi);
                const double w = std::sqrt (p.mag);
                S += w * std::sin (2 * kPi * dev); Cc += w * std::cos (2 * kPi * dev);
            }
        if (S != 0 || Cc != 0) A.tuningCents = (float) (std::atan2 (S, Cc) / (2 * kPi) * 100.0);
    }

    // ---- 6. Chroma (treble and bass) ---------------------------------------------------------
    const int F2 = (int) peaks.size();
    std::vector<std::array<float, 12>> treble ((size_t) F2), bass ((size_t) F2);
    for (int f = 0; f < F2; ++f)
    {
        auto& tc = treble[(size_t) f]; auto& bc = bass[(size_t) f];
        tc.fill (0); bc.fill (0);
        for (const auto& p : peaks[(size_t) f])
        {
            const float m = p.midi - A.tuningCents / 100.f;
            const float s = std::round (m), dist = std::abs (m - s);
            const float wd = std::cos ((float) kPi * dist); const float w = p.mag * wd * wd;
            const int pc = (((int) s % 12) + 12) % 12;
            if (m >= 41.5f && m <= 96.f) tc[(size_t) pc] += w;
            if (m >= 27.5f && m <= 56.f) bc[(size_t) pc] += w;
        }
        A.chroma.push_back (tc);
        for (int k = 0; k < 12; ++k) A.chroma.back()[(size_t) k] = std::sqrt (tc[(size_t) k]) + 0.5f * std::sqrt (bc[(size_t) k]);
    }
    report (progress, 0.8f);

    // ---- 7. Key ------------------------------------------------------------------------------
    {
        std::array<float, 12> h {};
        for (const auto& c : A.chroma) for (int k = 0; k < 12; ++k) h[(size_t) k] += c[(size_t) k];
        A.key = detectKey (h);
    }

    // ---- 8. Chords: one decision per beat (or per half second), smoothed with Viterbi --------
    std::vector<double> bounds;
    if (A.beats.size() >= 4)
    {
        bounds.push_back (0.0);
        for (double b : A.beats) if (b > bounds.back() + 0.05) bounds.push_back (b);
    }
    else for (double t = 0; t < A.duration; t += 0.5) bounds.push_back (t);
    if (bounds.back() < A.duration - 0.05) bounds.push_back (A.duration); else bounds.back() = A.duration;
    const int S = (int) bounds.size() - 1;
    if (S <= 0) { A.valid = true; return A; }

    const int T = numChordTypes(), NS = 12 * T + 1, NC = 12 * T;   // state NC = no chord
    std::vector<std::array<float, 12>> tmpl ((size_t) NC);
    for (int r = 0; r < 12; ++r) for (int t = 0; t < T; ++t) tmpl[(size_t) (r * T + t)] = chordTemplate (r, t);
    float maxSegEnergy = 1e-12f;
    std::vector<float> segEnergy ((size_t) S, 0.f);
    std::vector<std::array<float, 12>> segC ((size_t) S), segB ((size_t) S);
    for (int s = 0; s < S; ++s)
    {
        segC[(size_t) s].fill (0); segB[(size_t) s].fill (0);
        int a = (int) std::ceil (bounds[(size_t) s] / A.frameHop), b = (int) std::floor (bounds[(size_t) s + 1] / A.frameHop);
        a = std::clamp (a, 0, F2 - 1); b = std::clamp (b, a, F2 - 1);
        // Skip the first frame after a boundary when the segment is long enough (attack smear).
        if (b - a >= 3) ++a;
        float e = 0;
        for (int f = a; f <= b; ++f)
        {
            for (int k = 0; k < 12; ++k) { segC[(size_t) s][(size_t) k] += treble[(size_t) f][(size_t) k]; segB[(size_t) s][(size_t) k] += bass[(size_t) f][(size_t) k]; }
            e += frameEnergy[(size_t) f];
        }
        segEnergy[(size_t) s] = e / (float) (b - a + 1);
        maxSegEnergy = std::max (maxSegEnergy, segEnergy[(size_t) s]);
    }
    std::vector<float> emis ((size_t) S * (size_t) NS);
    for (int s = 0; s < S; ++s)
    {
        std::array<float, 12> c = segC[(size_t) s], b = segB[(size_t) s];
        for (auto& v : c) v = std::sqrt (v);
        for (auto& v : b) v = std::sqrt (v);
        normalise (c); normalise (b);
        for (int k = 0; k < 12; ++k) c[(size_t) k] += 0.45f * b[(size_t) k];
        normalise (c);
        const bool silent = segEnergy[(size_t) s] < maxSegEnergy * 1e-4f;
        for (int st = 0; st < NC; ++st)
        {
            float d = 0;
            for (int k = 0; k < 12; ++k) d += c[(size_t) k] * tmpl[(size_t) st][(size_t) k];
            emis[(size_t) s * NS + (size_t) st] = silent ? 0.f : d * chordTypes()[(size_t) (st % T)].bias;
        }
        emis[(size_t) s * NS + (size_t) NC] = silent ? 1.f : 0.35f;
    }
    const float K = 14.f, change = 1.6f;
    std::vector<float> V ((size_t) NS), Vn ((size_t) NS);
    std::vector<int> bp ((size_t) S * (size_t) NS);
    for (int st = 0; st < NS; ++st) V[(size_t) st] = K * emis[(size_t) st];
    for (int s = 1; s < S; ++s)
    {
        int bestPrev = 0; for (int st = 1; st < NS; ++st) if (V[(size_t) st] > V[(size_t) bestPrev]) bestPrev = st;
        for (int st = 0; st < NS; ++st)
        {
            const float stay = V[(size_t) st], move = V[(size_t) bestPrev] - change;
            const bool fromStay = stay >= move;
            Vn[(size_t) st] = (fromStay ? stay : move) + K * emis[(size_t) s * NS + (size_t) st];
            bp[(size_t) s * NS + (size_t) st] = fromStay ? st : bestPrev;
        }
        std::swap (V, Vn);
    }
    std::vector<int> path ((size_t) S);
    { int st = 0; for (int i = 1; i < NS; ++i) if (V[(size_t) i] > V[(size_t) st]) st = i; path[(size_t) S - 1] = st; }
    for (int s = S - 1; s > 0; --s) path[(size_t) s - 1] = bp[(size_t) s * NS + (size_t) path[(size_t) s]];

    for (int s = 0; s < S; ++s)
    {
        ChordEvent ev; ev.start = bounds[(size_t) s]; ev.end = bounds[(size_t) s + 1];
        const int st = path[(size_t) s];
        if (st != NC)
        {
            ev.root = st / T; ev.type = st % T; ev.score = emis[(size_t) s * NS + (size_t) st];
            const auto& b = segB[(size_t) s];
            float tot = 0, mx = 0; int arg = -1;
            for (int k = 0; k < 12; ++k) { tot += b[(size_t) k]; if (b[(size_t) k] > mx) { mx = b[(size_t) k]; arg = k; } }
            if (arg >= 0 && mx > 0.35f * tot && chordHasPc (ev.root, ev.type, arg)) ev.bass = arg;
        }
        if (! A.chords.empty() && A.chords.back().root == ev.root && A.chords.back().type == ev.type
            && (A.chords.back().bass == ev.bass || ev.root < 0))
        { A.chords.back().end = ev.end; A.chords.back().score = std::max (A.chords.back().score, ev.score); }
        else if (! A.chords.empty() && A.chords.back().root == ev.root && A.chords.back().type == ev.type && ev.end - ev.start < 0.35)
            A.chords.back().end = ev.end;   // tiny bass wobble: keep the earlier voicing
        else A.chords.push_back (ev);
    }
    // A slash that only names the root is just the chord.
    for (auto& c : A.chords) if (c.bass == c.root) c.bass = -1;

    // ---- 9. Bar lines: the beat phase where chords change and the bass hits hardest ----------
    if (A.beats.size() >= 8)
    {
        std::array<double, 4> score {};
        for (size_t i = 0; i < A.beats.size(); ++i)
        {
            const double t = A.beats[i];
            const int fi = (int) std::round ((t - frameOffset) * fps);
            double bf = 0;
            for (int d = -2; d <= 2; ++d) { const int j = fi + d; if (j >= 0 && j < (int) bassFlux.size()) bf = std::max (bf, (double) bassFlux[(size_t) j]); }
            score[i % 4] += 0.02 * bf;
        }
        for (size_t c = 1; c < A.chords.size(); ++c)
        {
            const int bi = A.beatIndexAt (A.chords[c].start + 0.01);
            if (bi >= 0) score[(size_t) bi % 4] += 1.0;
        }
        A.downbeat = (int) (std::max_element (score.begin(), score.end()) - score.begin());
    }
    // Final key: the chroma profile and the chords together.
    A.key = A.keyInRange (0, A.duration);
    report (progress, 1.f);
    A.valid = true;
    return A;
}
} // namespace tl
