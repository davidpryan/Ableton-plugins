#include "Garden.h"
#include <sstream>

namespace seed
{
namespace
{
inline bool locked(uint32_t mask, int gene) { return (mask >> (int) geneInfo(gene).group) & 1u; }
}

Genome mutate(const Genome& g, float sigma, uint32_t lockMask, Rng& rng)
{
    Genome out = g;
    for (int i = 0; i < NumGenes; ++i)
    {
        if (locked(lockMask, i)) continue;
        out[(size_t) i] = clamp01(g[(size_t) i] + rng.gaussian() * sigma * geneInfo(i).weight);
    }
    return out;
}

Garden::Garden() : seedGenome(defaultGenome()), branches(kBranches)
{
    regrow();
}

void Garden::setLocked(Group g, bool on)
{
    if (on) lockMask |= 1u << (int) g;
    else lockMask &= ~(1u << (int) g);
    // locked genes stop moving on existing branches too
    for (auto& b : branches)
        for (int i = 0; i < NumGenes; ++i)
            if (isGeneLocked(i)) b.dir[(size_t) i] = 0.0f;
}

void Garden::setSeed(const Genome& g, bool regrowBranches)
{
    seedGenome = g;
    if (regrowBranches) regrow();
}

Genome Garden::childAt(int i, float length) const
{
    const auto& b = branches[(size_t) i];
    Genome out = seedGenome;
    for (int k = 0; k < NumGenes; ++k)
        out[(size_t) k] = clamp01(seedGenome[(size_t) k] + b.dir[(size_t) k] * length);
    return out;
}

Genome Garden::child(int i) const { return childAt(i, branches[(size_t) i].length); }

void Garden::setLength(int i, float len) { branches[(size_t) i].length = std::max(0.0f, std::min(kMaxLength, len)); }

void Garden::regrowBranch(int i)
{
    auto& b = branches[(size_t) i];
    // At full length a branch moves each gene by about `spread` (scaled by gene weight).
    const float spread = 0.08f + 0.62f * mutation * mutation + 0.15f * mutation;
    // Each branch changes mostly a few genes, so branches sound clearly different from each other.
    const float focus = rng.uniform(0.25f, 0.7f);
    for (int k = 0; k < NumGenes; ++k)
    {
        if (isGeneLocked(k)) { b.dir[(size_t) k] = 0.0f; continue; }
        const bool major = rng.uniform() < focus;
        b.dir[(size_t) k] = rng.gaussian() * spread * geneInfo(k).weight * (major ? 1.0f : 0.2f);
    }
    b.length = rng.uniform(0.4f, 0.75f);
}

void Garden::regrow()
{
    for (int i = 0; i < kBranches; ++i) regrowBranch(i);
}

void Garden::setBranchTarget(int i, const Genome& target, float length)
{
    auto& b = branches[(size_t) i];
    length = std::max(0.05f, std::min(kMaxLength, length));
    for (int k = 0; k < NumGenes; ++k)
        b.dir[(size_t) k] = isGeneLocked(k) ? 0.0f : (target[(size_t) k] - seedGenome[(size_t) k]) / length;
    b.length = length;
}

Garden::Snapshot Garden::snapshot() const { return { seedGenome, branches, generation }; }

void Garden::restore(const Snapshot& s)
{
    seedGenome = s.seed;
    branches = s.branches;
    generation = s.generation;
}

void Garden::pushUndo()
{
    undoStack.push_back(snapshot());
    if (undoStack.size() > 64) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void Garden::plant(const Genome& next)
{
    pushUndo();
    seedGenome = next;
    ++generation;
    regrow();
}

void Garden::crossbreed(const Genome& a, const Genome& b)
{
    pushUndo();
    Genome out = seedGenome;
    // Keep whole groups together half the time: a patch's filter and envelope settings
    // make sense together, so swapping groups keeps more character than gene-by-gene mixing.
    const bool byGroup = rng.uniform() < 0.5f;
    bool fromA[kNumGroups];
    for (auto& f : fromA) f = rng.uniform() < 0.5f;
    for (int k = 0; k < NumGenes; ++k)
    {
        if (isGeneLocked(k)) continue;
        const bool pickA = byGroup ? fromA[(int) geneInfo(k).group] : rng.uniform() < 0.5f;
        const float blend = rng.uniform(0.0f, 0.25f);
        const float x = pickA ? a[(size_t) k] : b[(size_t) k];
        const float y = pickA ? b[(size_t) k] : a[(size_t) k];
        out[(size_t) k] = clamp01(x + (y - x) * blend);
    }
    seedGenome = out;
    ++generation;
    regrow();
}

void Garden::randomSeed()
{
    pushUndo();
    Genome g = seedGenome;
    for (int k = 0; k < NumGenes; ++k)
    {
        if (isGeneLocked(k)) continue;
        // random around the default, wider for genes that are safe to move
        const float w = geneInfo(k).weight;
        g[(size_t) k] = clamp01(geneInfo(k).def * (1.0f - w) + rng.uniform() * w);
    }
    // keep it playable: audible level and a cutoff that lets sound through
    g[(size_t) AmpSustain] = std::max(g[(size_t) AmpSustain], 0.25f);
    if (!isGeneLocked(Cutoff)) g[(size_t) Cutoff] = std::max(g[(size_t) Cutoff], 0.45f);
    if (!isGeneLocked(AmpAttack)) g[(size_t) AmpAttack] = std::min(g[(size_t) AmpAttack], 0.55f);
    seedGenome = g;
    ++generation;
    regrow();
}

void Garden::undo()
{
    if (undoStack.empty()) return;
    redoStack.push_back(snapshot());
    restore(undoStack.back());
    undoStack.pop_back();
}

void Garden::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back(snapshot());
    restore(redoStack.back());
    redoStack.pop_back();
}

std::string Garden::serialize() const
{
    std::ostringstream os;
    os.precision(6);
    os << "v1 " << generation << ' ' << mutation << ' ' << lockMask << '\n';
    for (float v : seedGenome) os << v << ' ';
    os << '\n';
    for (const auto& b : branches)
    {
        os << b.length;
        for (float v : b.dir) os << ' ' << v;
        os << '\n';
    }
    return os.str();
}

bool Garden::deserialize(const std::string& s)
{
    std::istringstream is(s);
    std::string ver;
    is >> ver;
    if (ver != "v1") return false;
    int gen = 1;
    float mut = 0.4f;
    uint32_t mask = 0;
    is >> gen >> mut >> mask;
    Genome sg {};
    for (auto& v : sg) is >> v;
    std::vector<Branch> bs(kBranches);
    for (auto& b : bs)
    {
        is >> b.length;
        for (auto& v : b.dir) is >> v;
    }
    if (is.fail()) return false;
    for (auto& v : sg) v = clamp01(v);
    for (auto& b : bs)
    {
        b.length = std::max(0.0f, std::min(kMaxLength, b.length));
        for (auto& v : b.dir) v = std::isfinite(v) ? std::max(-4.0f, std::min(4.0f, v)) : 0.0f;
    }
    generation = std::max(1, gen);
    mutation = clamp01(mut);
    setLockMask(mask);
    seedGenome = sg;
    branches = bs;
    undoStack.clear();
    redoStack.clear();
    return true;
}
} // namespace seed
