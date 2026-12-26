#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "Agent.hpp"
#include "Interaction.hpp"
#include "WorldObject.hpp"
#include "raylib.h"

class CollisionWorld;

// ---------------------------------------------------------------------------
// Perception (ENGGINE)
// ---------------------------------------------------------------------------
//
// Deterministic sensory queries for agents, on top of the world object,
// interaction, and collision layers. It performs no decisions: it answers
// "what can this agent see or hear right now" and feeds the answer into the
// agent's memory. A future behavior system consumes the same result.
//
// Visibility contract (one world object at a time, cheapest test first):
//   1. range   - 3D distance from the agent's eye to the object's world-bounds
//                center must be within SensoryConfig::sightRange.
//   2. cone    - the horizontal (XZ) angle between the agent's forward
//                direction and the direction to the object must be at most
//                half of SensoryConfig::fieldOfView. The reported `angle` is
//                that absolute angle in radians (0 = dead ahead), matching the
//                interaction targeting convention.
//   3. line of sight - CollisionWorld::Raycast from the eye toward the object
//                center: a hit closer than (distance - kLineOfSightMargin) is
//                an occluder. A null occluder world means clear sight.
// Stored objects (inside a container) are not candidates at all.
//
// Audibility contract: a sound event is heard when its 3D distance from the
// agent's eye is within hearingRadius * loudness (loudness clamped to 0..1).
// Sound is not occluded by geometry in this foundation (documented limit),
// and it ignores the field of view.
//
// The sensed list holds at most one entry per object per step: the sight
// channel takes precedence over sound for the same object. Entries are
// ordered by WorldRegistry storage order for sight, then by sound event order.
// Everything is fixed storage; a full list counts dropped entries instead of
// allocating.

inline constexpr std::size_t kMaxSensedObjects = 32;

// Fixed sound-event staging for one step (interaction events converted from
// the InteractionSystem log).
inline constexpr std::size_t kMaxSoundEventsPerStep = 8;

// A line-of-sight hit closer than (distance - margin) occludes the object.
// The margin keeps an object flush against geometry from being reported
// hidden by its own contact surface.
inline constexpr float kLineOfSightMargin = 0.02f;

struct SensedObject {
    WorldObjectId objectId = kInvalidWorldObjectId;
    Vector3 position{};
    float distance = 0.0f; // metres, eye to object bounds center
    float angle = 0.0f;    // radians, absolute horizontal angle from forward
    SenseChannel channel = SenseChannel::Sight;
    float strength = 1.0f; // sight: 1; sound: event loudness
};

// One transient sound source, usually converted from an interaction event.
struct SoundEvent {
    WorldObjectId sourceId = kInvalidWorldObjectId;
    Vector3 position{};
    float loudness = 0.5f;
};

// Bounded output of one agent's perception query, plus the counters that make
// rejection reasons measurable. sightCount/soundCount count stored entries;
// droppedCount counts qualified entries that did not fit.
struct PerceptionResult {
    std::array<SensedObject, kMaxSensedObjects> sensed{};
    std::size_t sensedCount = 0;
    std::size_t sightCount = 0;
    std::size_t soundCount = 0;
    std::size_t occludedCount = 0;  // in range and cone, blocked by geometry
    std::size_t rangeRejected = 0;  // beyond sight range
    std::size_t fovRejected = 0;    // inside range, outside the cone
    std::size_t droppedCount = 0;   // qualified but the list was full

    // Ids of the occluded objects, for visualization and reports.
    // occludedIdCount is min(occludedCount, capacity).
    std::array<WorldObjectId, kMaxSensedObjects> occludedIds{};
    std::size_t occludedIdCount = 0;
};

// Fills `out` with everything the agent senses this step. Deterministic:
// depends only on the inputs, never on time, camera, or iteration order of a
// hash container.
void PerceiveAgent(const Agent& agent,
                   const WorldRegistry& world,
                   const CollisionWorld* occluders,
                   const SoundEvent* sounds,
                   std::size_t soundCount,
                   PerceptionResult& out);

// Documented loudness of an interaction event, 0..1. Quiet attention
// (inspect) is nearly silent; forceful contact (push) is the loudest.
float InteractionLoudness(InteractionType type);

// Converts successful interaction events into sound sources at the target
// object's position. `firstEventIndex` is how many log entries the caller has
// already consumed; returns the number of sound events written and advances
// nothing else. Valid while the log has not wrapped (see InteractionSystem
// capacity); the sandbox scripts stay far below it.
std::size_t CollectInteractionSounds(const InteractionSystem& interactions,
                                     const WorldRegistry& world,
                                     std::size_t firstEventIndex,
                                     SoundEvent* outSounds,
                                     std::size_t capacity);

// Aggregates one fixed step over every agent.
struct PerceptionStepStats {
    std::size_t sensed = 0;
    std::size_t visible = 0;
    std::size_t heard = 0;
    std::size_t occluded = 0;
    std::size_t rangeRejected = 0;
    std::size_t fovRejected = 0;
    std::size_t dropped = 0;
    std::size_t memoryEntries = 0;
    float meanConfidence = 0.0f;
    std::uint32_t evictions = 0; // cumulative across agents
    std::uint32_t forgotten = 0; // cumulative across agents
};

struct PerceptionStepOutput {
    std::array<PerceptionResult, kMaxAgents> results{};
    std::size_t agentCount = 0;
    PerceptionStepStats stats{};
};

// One fixed perception step for the whole registry, in this order per agent:
// memory Advance (decay + forgetting), one perception query, one memory
// Observe per sensed object. Aggregates the step into `out.stats`.
void StepAgentPerception(AgentRegistry& agents,
                         const WorldRegistry& world,
                         const CollisionWorld* occluders,
                         const SoundEvent* sounds,
                         std::size_t soundCount,
                         float deltaTime,
                         PerceptionStepOutput& out);
