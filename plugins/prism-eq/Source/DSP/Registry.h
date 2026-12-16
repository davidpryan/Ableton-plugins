#pragma once
// In-process registry of Prism EQ instances: powers the instance list, spectrum overlays,
// collision detection and group (cross-channel) unmasking. Hosts that sandbox plug-ins into separate
// processes simply see an empty list.
#include "Analyzer.h"
#include <algorithm>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace prism
{
struct InstanceInfo
{
    int id = 0;
    std::atomic<int> group { 0 };         // 0 = no group
    std::atomic<int> priority { 2 };      // 1 (low) .. 5 (high): higher priority instances are masked less
    std::atomic<bool> active { true };
    std::atomic<float> level[kLearnBands];   // short-term pre-EQ spectrum (dB)
    std::atomic<float> curve[kLearnBands];   // this instance's EQ curve (dB)
    std::atomic<int> colour { 0 };
    std::string name;                     // protected by Registry mutex
    InstanceInfo() { for (auto& l : level) l.store (-120.f); for (auto& c : curve) c.store (0.f); }
};

class Registry
{
public:
    static Registry& get() { static Registry r; return r; }
    std::shared_ptr<InstanceInfo> add (const std::string& name)
    {
        std::lock_guard<std::mutex> l (m);
        auto p = std::make_shared<InstanceInfo>();
        p->id = ++counter; p->name = name.empty() ? "Instance " + std::to_string (p->id) : name;
        p->colour.store (p->id % 8);
        list.push_back (p);
        return p;
    }
    void remove (const std::shared_ptr<InstanceInfo>& p)
    {
        std::lock_guard<std::mutex> l (m);
        list.erase (std::remove (list.begin(), list.end(), p), list.end());
    }
    std::vector<std::shared_ptr<InstanceInfo>> snapshot()
    {
        std::lock_guard<std::mutex> l (m);
        return list;
    }
    void setName (const std::shared_ptr<InstanceInfo>& p, const std::string& n) { std::lock_guard<std::mutex> l (m); p->name = n; }
    std::string getName (const std::shared_ptr<InstanceInfo>& p) { std::lock_guard<std::mutex> l (m); return p->name; }
private:
    std::mutex m; std::vector<std::shared_ptr<InstanceInfo>> list; int counter = 0;
};
} // namespace prism
