#include "MapLayout.h"
#include "Dsp.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace sm
{
using Row = std::array<float, kFeatureDims>;

void FeatureSpace::fit(const std::vector<Row>& rows)
{
    mean.fill(0); scale.fill(1);
    if (rows.empty()) return;
    for (const auto& r : rows) for (int d = 0; d < kFeatureDims; ++d) mean[(size_t) d] += r[(size_t) d];
    for (auto& m : mean) m /= (float) rows.size();
    std::array<double, kFeatureDims> var {};
    for (const auto& r : rows) for (int d = 0; d < kFeatureDims; ++d) var[(size_t) d] += std::pow(r[(size_t) d] - mean[(size_t) d], 2.0);
    for (int d = 0; d < kFeatureDims; ++d)
    {
        const double sd = std::sqrt(var[(size_t) d] / (double) rows.size());
        scale[(size_t) d] = (float) (1.0 / std::max(sd, 1e-3));
    }
}

Row FeatureSpace::normalise(const Row& v) const
{
    Row o {};
    for (int d = 0; d < kFeatureDims; ++d)
    {
        // The 12 spectral bands together weigh about as much as the 10 summary features.
        const float w = d >= 10 ? 0.75f : 1.0f;
        o[(size_t) d] = (v[(size_t) d] - mean[(size_t) d]) * scale[(size_t) d] * w;
        if (! std::isfinite(o[(size_t) d])) o[(size_t) d] = 0;
    }
    return o;
}

float FeatureSpace::distance(const Row& a, const Row& b)
{
    double s = 0;
    for (int d = 0; d < kFeatureDims; ++d) s += std::pow((double) a[(size_t) d] - b[(size_t) d], 2.0);
    return (float) std::sqrt(s);
}

std::vector<int> nearest(const std::vector<Row>& rows, const Row& q, int k, int exclude)
{
    std::vector<std::pair<float, int>> d;
    d.reserve(rows.size());
    for (int i = 0; i < (int) rows.size(); ++i)
        if (i != exclude) d.push_back({ FeatureSpace::distance(rows[(size_t) i], q), i });
    k = std::min(k, (int) d.size());
    std::partial_sort(d.begin(), d.begin() + k, d.end());
    std::vector<int> out;
    for (int i = 0; i < k; ++i) out.push_back(d[(size_t) i].second);
    return out;
}

namespace
{
void normaliseToUnit(std::vector<Point2>& p)
{
    if (p.empty()) return;
    float minX = 1e30f, maxX = -1e30f, minY = 1e30f, maxY = -1e30f;
    for (auto& q : p) { minX = std::min(minX, q.x); maxX = std::max(maxX, q.x); minY = std::min(minY, q.y); maxY = std::max(maxY, q.y); }
    const float sx = maxX - minX > 1e-9f ? 1.0f / (maxX - minX) : 0.0f;
    const float sy = maxY - minY > 1e-9f ? 1.0f / (maxY - minY) : 0.0f;
    for (auto& q : p)
    {
        q.x = sx > 0 ? 0.04f + 0.92f * (q.x - minX) * sx : 0.5f;
        q.y = sy > 0 ? 0.04f + 0.92f * (q.y - minY) * sy : 0.5f;
    }
}
} // namespace

std::vector<Point2> pca2(const std::vector<Row>& rows)
{
    const int n = (int) rows.size();
    std::vector<Point2> out((size_t) n);
    if (n == 0) return out;
    Row mean {};
    for (const auto& r : rows) for (int d = 0; d < kFeatureDims; ++d) mean[(size_t) d] += r[(size_t) d] / (float) n;
    double cov[kFeatureDims][kFeatureDims] = {};
    for (const auto& r : rows)
        for (int a = 0; a < kFeatureDims; ++a)
            for (int b = 0; b < kFeatureDims; ++b)
                cov[a][b] += (r[(size_t) a] - mean[(size_t) a]) * (r[(size_t) b] - mean[(size_t) b]);
    double comps[2][kFeatureDims];
    for (int c = 0; c < 2; ++c)
    {
        double v[kFeatureDims];
        for (int d = 0; d < kFeatureDims; ++d) v[d] = 1.0 + 0.1 * d * (c + 1); // deterministic start
        for (int it = 0; it < 200; ++it)
        {
            double w[kFeatureDims] = {};
            for (int a = 0; a < kFeatureDims; ++a) for (int b = 0; b < kFeatureDims; ++b) w[a] += cov[a][b] * v[b];
            // Deflate: remove the first component from the second.
            if (c == 1)
            {
                double dot = 0; for (int d = 0; d < kFeatureDims; ++d) dot += w[d] * comps[0][d];
                for (int d = 0; d < kFeatureDims; ++d) w[d] -= dot * comps[0][d];
            }
            double norm = 0; for (double x : w) norm += x * x;
            norm = std::sqrt(norm);
            if (norm < 1e-12) break;
            for (int d = 0; d < kFeatureDims; ++d) v[d] = w[d] / norm;
        }
        // Fix the sign so layouts don't flip between runs.
        double s = 0; for (int d = 0; d < kFeatureDims; ++d) s += v[d];
        for (int d = 0; d < kFeatureDims; ++d) comps[c][d] = s < 0 ? -v[d] : v[d];
    }
    for (int i = 0; i < n; ++i)
    {
        double x = 0, y = 0;
        for (int d = 0; d < kFeatureDims; ++d)
        {
            const double v = rows[(size_t) i][(size_t) d] - mean[(size_t) d];
            x += v * comps[0][d]; y += v * comps[1][d];
        }
        out[(size_t) i] = { (float) x, (float) y };
    }
    return out;
}

namespace
{
// Exact t-SNE (van der Maaten & Hinton 2008) for up to a couple of thousand points.
std::vector<Point2> tsne(const std::vector<Row>& rows, const LayoutOptions& opt, const std::atomic<bool>* cancel)
{
    const int n = (int) rows.size();
    std::vector<double> P((size_t) n * n, 0.0);
    // Pairwise squared distances.
    std::vector<double> D((size_t) n * n, 0.0);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
        {
            double s = 0;
            for (int d = 0; d < kFeatureDims; ++d) s += std::pow((double) rows[(size_t) i][(size_t) d] - rows[(size_t) j][(size_t) d], 2.0);
            D[(size_t) i * n + j] = D[(size_t) j * n + i] = s;
        }
    const double targetH = std::log((double) std::min(opt.perplexity, (n - 1) / 3.0f + 1.0f));
    for (int i = 0; i < n; ++i)
    {
        if (cancel && cancel->load()) return {};
        double beta = 1.0, lo = -1, hi = -1;
        for (int it = 0; it < 60; ++it)
        {
            double sum = 0, hsum = 0;
            for (int j = 0; j < n; ++j)
            {
                if (j == i) continue;
                const double p = std::exp(-D[(size_t) i * n + j] * beta);
                P[(size_t) i * n + j] = p;
                sum += p;
                hsum += D[(size_t) i * n + j] * p;
            }
            sum = std::max(sum, 1e-300);
            const double H = std::log(sum) + beta * hsum / sum;
            for (int j = 0; j < n; ++j) P[(size_t) i * n + j] /= sum;
            const double diff = H - targetH;
            if (std::fabs(diff) < 1e-4) break;
            if (diff > 0) { lo = beta; beta = hi < 0 ? beta * 2 : (beta + hi) / 2; }
            else { hi = beta; beta = lo < 0 ? beta / 2 : (beta + lo) / 2; }
        }
    }
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
        {
            const double p = std::max((P[(size_t) i * n + j] + P[(size_t) j * n + i]) / (2.0 * n), 1e-12);
            P[(size_t) i * n + j] = P[(size_t) j * n + i] = p;
        }
    D.clear(); D.shrink_to_fit();

    // Start from PCA (scaled small) for stable, repeatable maps.
    auto init = pca2(rows);
    double sx = 1e-9;
    for (auto& p : init) sx = std::max(sx, (double) std::max(std::fabs(p.x), std::fabs(p.y)));
    std::vector<double> Y((size_t) n * 2), dY((size_t) n * 2), gains((size_t) n * 2, 1.0), upd((size_t) n * 2, 0.0);
    Rng rng(opt.seed);
    for (int i = 0; i < n; ++i)
    {
        Y[(size_t) i * 2] = init[(size_t) i].x / sx * 1e-2 + rng.gauss() * 1e-4;
        Y[(size_t) i * 2 + 1] = init[(size_t) i].y / sx * 1e-2 + rng.gauss() * 1e-4;
    }
    std::vector<double> Q((size_t) n * n);
    const double eta = std::max(50.0, n / 12.0);
    for (int iter = 0; iter < opt.iterations; ++iter)
    {
        if (cancel && cancel->load()) return {};
        const double exag = iter < 100 ? 12.0 : 1.0;
        const double mom = iter < 250 ? 0.5 : 0.8;
        double sumQ = 0;
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
            {
                const double dx = Y[(size_t) i * 2] - Y[(size_t) j * 2], dy = Y[(size_t) i * 2 + 1] - Y[(size_t) j * 2 + 1];
                const double q = 1.0 / (1.0 + dx * dx + dy * dy);
                Q[(size_t) i * n + j] = Q[(size_t) j * n + i] = q;
                sumQ += 2 * q;
            }
        std::fill(dY.begin(), dY.end(), 0.0);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
            {
                if (i == j) continue;
                const double q = Q[(size_t) i * n + j];
                const double mult = (exag * P[(size_t) i * n + j] - q / sumQ) * q;
                dY[(size_t) i * 2] += 4 * mult * (Y[(size_t) i * 2] - Y[(size_t) j * 2]);
                dY[(size_t) i * 2 + 1] += 4 * mult * (Y[(size_t) i * 2 + 1] - Y[(size_t) j * 2 + 1]);
            }
        for (size_t k = 0; k < Y.size(); ++k)
        {
            gains[k] = ((dY[k] > 0) != (upd[k] > 0)) ? gains[k] + 0.2 : std::max(0.01, gains[k] * 0.8);
            upd[k] = mom * upd[k] - eta * gains[k] * dY[k];
            Y[k] += upd[k];
        }
    }
    std::vector<Point2> out((size_t) n);
    for (int i = 0; i < n; ++i) out[(size_t) i] = { (float) Y[(size_t) i * 2], (float) Y[(size_t) i * 2 + 1] };
    return out;
}
} // namespace

std::vector<Point2> layout(const std::vector<Row>& rows, const LayoutOptions& opt, const std::atomic<bool>* cancel)
{
    const int n = (int) rows.size();
    std::vector<Point2> out;
    if (n == 0) return out;
    if (n < 5 || ! opt.tsne)
    {
        out = pca2(rows);
        normaliseToUnit(out);
        return out;
    }
    if (n <= opt.tsneMaxPoints)
    {
        out = tsne(rows, opt, cancel);
        if (out.empty()) return out;
        normaliseToUnit(out);
        return out;
    }
    // Large library: t-SNE on an evenly spread subset, others at the weighted mean of their 3 nearest anchors.
    std::vector<int> idx((size_t) n);
    std::iota(idx.begin(), idx.end(), 0);
    Rng rng(opt.seed);
    for (int i = n - 1; i > 0; --i) std::swap(idx[(size_t) i], idx[(size_t) rng.below(i + 1)]);
    idx.resize((size_t) opt.tsneMaxPoints);
    std::sort(idx.begin(), idx.end());
    std::vector<Row> sub;
    for (int i : idx) sub.push_back(rows[(size_t) i]);
    auto subPos = tsne(sub, opt, cancel);
    if (subPos.empty()) return {};
    normaliseToUnit(subPos);
    out.assign((size_t) n, {});
    std::vector<char> isAnchor((size_t) n, 0);
    for (size_t k = 0; k < idx.size(); ++k) { out[(size_t) idx[k]] = subPos[k]; isAnchor[(size_t) idx[k]] = 1; }
    for (int i = 0; i < n; ++i)
    {
        if (isAnchor[(size_t) i]) continue;
        if (cancel && (i & 63) == 0 && cancel->load()) return {};
        auto nn = nearest(sub, rows[(size_t) i], 3);
        double wx = 0, wy = 0, ws = 0;
        for (int a : nn)
        {
            const double w = 1.0 / (1e-3 + FeatureSpace::distance(sub[(size_t) a], rows[(size_t) i]));
            wx += subPos[(size_t) a].x * w; wy += subPos[(size_t) a].y * w; ws += w;
        }
        out[(size_t) i] = { (float) (wx / ws + rng.gauss() * 0.004), (float) (wy / ws + rng.gauss() * 0.004) };
    }
    normaliseToUnit(out);
    return out;
}
} // namespace sm
