#pragma once
// Turns feature vectors into 2D map positions (PCA, refined by t-SNE) and finds similar sounds.
#include "Features.h"
#include <atomic>
#include <vector>

namespace sm
{
struct Point2 { float x = 0, y = 0; };

class FeatureSpace
{
public:
    // Learns the per-dimension mean and spread, so every feature counts equally.
    void fit(const std::vector<std::array<float, kFeatureDims>>& rows);
    std::array<float, kFeatureDims> normalise(const std::array<float, kFeatureDims>& v) const;
    static float distance(const std::array<float, kFeatureDims>& a, const std::array<float, kFeatureDims>& b);
    std::array<float, kFeatureDims> mean {}, scale {};
};

struct LayoutOptions
{
    bool tsne = true;
    int tsneMaxPoints = 1500; // bigger libraries: t-SNE on a subset, the rest placed by nearest neighbours
    int iterations = 400;
    float perplexity = 25.0f;
    uint32_t seed = 7;
};

// Returns positions in [0,1] x [0,1]. `cancel` may be set from another thread to stop early.
std::vector<Point2> layout(const std::vector<std::array<float, kFeatureDims>>& normalisedRows,
                           const LayoutOptions& opt, const std::atomic<bool>* cancel = nullptr);

std::vector<Point2> pca2(const std::vector<std::array<float, kFeatureDims>>& rows);

// Indices of the k nearest rows to `query` (excluding `exclude`), nearest first.
std::vector<int> nearest(const std::vector<std::array<float, kFeatureDims>>& rows,
                         const std::array<float, kFeatureDims>& query, int k, int exclude = -1);
} // namespace sm
