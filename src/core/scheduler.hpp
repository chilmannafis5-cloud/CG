#pragma once
// Deterministic simulation scheduler.
//
// Extracted from REVEREND INSANITY GAME's World::tick() fixed system order,
// adapted as a reusable engine system. Systems register with a stable ID and
// an execution order; tick() invokes them in that order every frame.
//
// This makes simulation order-independent and reproducible: the same inputs
// always produce the same state, regardless of when systems were registered.
//
// Usage:
//   SimScheduler sched;
//   sched.registerSystem(SysVillager, 10, [&](float dt){ updateVillagers(dt); });
//   sched.registerSystem(SysEnemy,    20, [&](float dt){ updateEnemies(dt); });
//   sched.registerSystem(SysSecurity, 30, [&](float dt){ updateSecurity(dt); });
//   sched.tick(dt);  // always runs Villager -> Enemy -> Security

#include <algorithm>
#include <cstdint>
#include <functional>
#include <vector>

namespace re {

class SimScheduler {
public:
    using SystemFn = std::function<void(float dt)>;

    struct SystemEntry {
        uint64_t id;     // stable system ID (matches SimSystem for PRNG derivation)
        int order;       // lower = executed earlier
        SystemFn fn;
        bool operator<(const SystemEntry& o) const { return order < o.order; }
    };

    // Register a simulation system. id must be unique among registered systems.
    void registerSystem(uint64_t id, int order, SystemFn fn) {
        entries_.push_back({id, order, std::move(fn)});
        std::sort(entries_.begin(), entries_.end());
    }

    // Execute all registered systems in fixed order, passing dt to each.
    // One tick = one simulation step.
    void tick(float dt) {
        for (auto& entry : entries_) {
            entry.fn(dt);
        }
    }

    size_t systemCount() const { return entries_.size(); }

    // Iterate entries (useful for debugging / diagnostics).
    const std::vector<SystemEntry>& entries() const { return entries_; }

private:
    std::vector<SystemEntry> entries_;
};

}  // namespace re