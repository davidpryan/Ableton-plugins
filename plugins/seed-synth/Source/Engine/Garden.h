// Seed Synth: the garden. A seed (the parent patch) grows 8 branches. Each branch is a
// direction through gene space; how far the branch has grown sets how far the child moves
// from its parent. Planting a branch makes it the new seed (the next generation).
#pragma once
#include "Genome.h"
#include <string>
#include <vector>

namespace seed
{
class Garden
{
public:
    static constexpr int kBranches = 8;
    static constexpr float kMaxLength = 1.0f;

    struct Branch
    {
        Genome dir {};      // offset per gene at full length
        float length = 0.5f;
    };

    Garden();

    // Mutation strength for new branches (0 = tiny steps, 1 = wild).
    void setMutation(float m) { mutation = clamp01(m); }
    float getMutation() const { return mutation; }

    // Locked gene groups never change by mutation, crossbreeding or matching.
    void setLocked(Group g, bool locked);
    bool isLocked(Group g) const { return (lockMask >> (int) g) & 1u; }
    bool isGeneLocked(int gene) const { return isLocked(geneInfo(gene).group); }
    uint32_t getLockMask() const { return lockMask; }
    void setLockMask(uint32_t m) { lockMask = m & ((1u << kNumGroups) - 1u); }

    const Genome& getSeed() const { return seedGenome; }
    void setSeed(const Genome& g, bool regrow = true);
    const Branch& branch(int i) const { return branches[(size_t) i]; }
    Genome child(int i) const;                 // the patch at the branch tip
    Genome childAt(int i, float length) const; // the patch at any point on the branch
    void setLength(int i, float len);

    // Grow fresh random branches from the current seed.
    void regrow();
    void regrowBranch(int i);
    // Point a branch at a specific patch (used by sound matching).
    void setBranchTarget(int i, const Genome& target, float length = 0.8f);

    // The next generation: `next` becomes the seed, the old seed goes to history.
    void plant(const Genome& next);
    // Mix two patches gene by gene into a new seed.
    void crossbreed(const Genome& a, const Genome& b);
    // Random new seed (respects locks: locked genes keep their value).
    void randomSeed();

    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    void undo();
    void redo();
    int getGeneration() const { return generation; }

    // Branches are stored too, so a saved set comes back exactly as it was.
    std::string serialize() const;
    bool deserialize(const std::string& s);

    void reseedRandom(uint64_t s) { rng = Rng(s); }

private:
    struct Snapshot
    {
        Genome seed;
        std::vector<Branch> branches;
        int generation;
    };
    Snapshot snapshot() const;
    void restore(const Snapshot& s);
    void pushUndo();

    Genome seedGenome;
    std::vector<Branch> branches;
    float mutation = 0.4f;
    uint32_t lockMask = 0;
    int generation = 1;
    Rng rng { 0x5EED5EEDull };
    std::vector<Snapshot> undoStack, redoStack;
};

// Shared mutation helper (used by the garden and the matcher).
Genome mutate(const Genome& g, float sigma, uint32_t lockMask, Rng& rng);
} // namespace seed
