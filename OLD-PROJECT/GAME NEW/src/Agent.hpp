#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "WorldObject.hpp"
#include "raylib.h"

// ---------------------------------------------------------------------------
// Agent Foundation (ENGGINE)
// ---------------------------------------------------------------------------
//
// Engine-level representation of a sensing, remembering actor. It is
// deliberately generic: no AI decisions, no behavior, no dialogue, no
// gameplay rules. A game registers agents, gives them sensory parameters, and
// drives their memory from perception queries (see Perception.hpp).
//
// Concepts supported:
//   transform   - position and yaw (Character Space convention: forward is
//                 -Z rotated by yaw, matching the character and world layers).
//   senses      - sight range, field of view, hearing radius, eye height.
//   team        - a group/team tag. Stored and exposed; the perception
//                 foundation does not filter by it yet (agent-vs-agent
//                 perception is future work).
//   memory      - a bounded, decaying store of observed world objects with a
//                 documented eviction policy (see AgentMemory).
//
// Determinism: fixed-capacity arrays, monotonic ids, linear lookup, no heap
// allocation, no hash-map iteration order, no pointer identity. Memory ages
// are advanced by fixed simulation steps, never by wall-clock time.

using AgentId = std::uint32_t;
inline constexpr AgentId kInvalidAgentId = 0;

inline constexpr std::size_t kMaxAgents = 16;
inline constexpr std::size_t kAgentMemoryCapacity = 8;

// Which sense produced an observation. Sight entries carry the geometry test
// result (range, field of view, line of sight); sound entries carry the
// event's loudness.
enum class SenseChannel : std::uint8_t {
    Sight = 0,
    Sound,
    Count
};

const char* SenseChannelName(SenseChannel channel);

// Per-agent sensory configuration. `fieldOfView` is the full cone angle in
// radians (not the half angle); `eyeHeight` is the height of the sensing
// origin above the agent's feet, which is what line-of-sight and hearing
// distances are measured from.
struct SensoryConfig {
    float sightRange = 10.0f;
    float fieldOfView = 1.5707964f; // radians, full cone (90 deg)
    float hearingRadius = 6.0f;
    float eyeHeight = 1.60f;
};

struct AgentTransform {
    Vector3 position{};
    float yaw = 0.0f;

    // -Z rotated by yaw, the convention shared with the character and world
    // object layers.
    Vector3 Forward() const;
    Vector3 Right() const;
};

// One remembered object.
//
// `age` is the time in seconds since the last observation, advanced by fixed
// steps. It is a relative timestamp: equivalent to an absolute observation
// time for decay and eviction, without threading a clock through the memory.
struct MemoryEntry {
    WorldObjectId objectId = kInvalidWorldObjectId;
    Vector3 position{};
    SenseChannel channel = SenseChannel::Sight;
    float confidence = 0.0f;   // 0..1
    float age = 0.0f;          // seconds since last observation
    std::uint32_t observations = 0;
};

struct MemoryConfig {
    float decayPerSecond = 0.35f;
    float forgetThreshold = 0.05f;
};

// Bounded per-agent memory of observed world objects.
//
// Storage is a fixed array kept in observation order; removal compacts the
// array, so iteration order is deterministic and stable given the same input
// sequence. No heap allocation.
//
// Decay: Advance(dt) subtracts decayPerSecond * dt from every entry's
// confidence and adds dt to its age.
//
// Forgetting: an entry at or below forgetThreshold is removed by Advance,
// scanning in storage order. ForgottenCount counts removals cumulatively.
//
// Eviction (only when the store is full and a new object is observed): the
// entry with the lowest confidence is evicted; ties break to the largest age,
// then to the lowest object id. EvictionCount counts them cumulatively.
//
// Refresh: observing an entry again updates its position and channel, sets
// confidence to max(old, new), resets its age, and increments observations.
class AgentMemory {
public:
    void Clear();
    void SetConfig(const MemoryConfig& config);
    const MemoryConfig& Config() const;

    // Ages and forgets entries. Call once per fixed step before observing.
    void Advance(float deltaTime);

    // Inserts or refreshes one observation. Returns true when a new entry was
    // inserted (possibly evicting another), false when an existing entry was
    // refreshed or the observation was rejected (invalid id, confidence <= 0).
    bool Observe(WorldObjectId id,
                 Vector3 position,
                 SenseChannel channel,
                 float confidence);

    const MemoryEntry* Find(WorldObjectId id) const;
    std::size_t Count() const;
    const MemoryEntry& At(std::size_t index) const;

    // Mean confidence over retained entries, 0 when empty.
    float MeanConfidence() const;

    std::uint32_t EvictionCount() const;
    std::uint32_t ForgottenCount() const;

private:
    MemoryConfig config_{};
    std::array<MemoryEntry, kAgentMemoryCapacity> entries_{};
    std::size_t count_ = 0;
    std::uint32_t evictions_ = 0;
    std::uint32_t forgotten_ = 0;
};

struct Agent {
    AgentId id = kInvalidAgentId;
    AgentTransform transform{};
    SensoryConfig senses{};
    std::uint32_t team = 0;
    AgentMemory memory{};
};

// Fixed-capacity registry of agents. Ids are monotonic and never reused, so a
// stale id resolves to null instead of a different agent. Removal is
// swap-remove: At() ordering is explicitly not a contract, ids are.
class AgentRegistry {
public:
    AgentId Add(Vector3 position,
                float yaw = 0.0f,
                const SensoryConfig& senses = SensoryConfig{},
                std::uint32_t team = 0);

    Agent* Find(AgentId id);
    const Agent* Find(AgentId id) const;

    bool Remove(AgentId id);
    void Clear();

    std::size_t Count() const;
    Agent& At(std::size_t index);
    const Agent& At(std::size_t index) const;

private:
    std::array<Agent, kMaxAgents> agents_{};
    std::size_t count_ = 0;
    AgentId nextId_ = 1;
};
