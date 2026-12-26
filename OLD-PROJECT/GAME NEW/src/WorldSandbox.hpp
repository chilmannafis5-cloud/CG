#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "CollisionWorld.hpp"
#include "Interaction.hpp"
#include "WorldObject.hpp"
#include "raylib.h"

// ---------------------------------------------------------------------------
// World Sandbox (ENGGINE Tools)
// ---------------------------------------------------------------------------
//
// Engineering fixture for the world-object and interaction frameworks. It
// builds deterministic object sets, runs scripted sequences with expected
// outcomes, and records a measurable pass/fail report. It is a validation
// environment, not a game mode.
//
// Four scenarios cover the framework contract:
//   Core Interactions      - the original single-actor interaction tour.
//   Multi-Actor Ownership  - two interactors, ownership transfer, reach rules.
//   Containers             - storing/retrieving items and the failure taxonomy.
//   Collision & Index      - object-vs-object and object-vs-world movement plus
//                            broad-phase queries.
//
// Interaction steps advance in fixed 50 ms steps (the maximum delta the
// interaction system accepts), so Approach moves 0.15 m per call at the
// default walk speed and every run is identical.

enum class WorldScriptScenario : std::uint8_t {
    CoreInteractions = 0,
    MultiActorOwnership,
    Containers,
    CollisionAndIndex,
    Count
};

const char* WorldScriptScenarioName(WorldScriptScenario scenario);

enum class WorldStepKind : std::uint8_t {
    Interaction = 0,
    ResolveOverlaps,
    SpatialQuery,
    Count
};

const char* WorldStepKindName(WorldStepKind kind);

inline constexpr std::size_t kWorldScriptStepCapacity = 32;
inline constexpr std::size_t kWorldActorCapacity = 2;

struct WorldScriptStep {
    WorldStepKind kind = WorldStepKind::Interaction;
    InteractionRequest request{};
    std::uint8_t actorIndex = 0;
    bool expectSuccess = true;
    InteractionFailure expectedFailure = InteractionFailure::None;
    bool expectBlocked = false;
    int expectedValue = 0; // ResolveOverlaps: minimum pairs; SpatialQuery: exact hits
    Vector3 queryMin{};
    Vector3 queryMax{};
};

struct WorldScriptStepResult {
    WorldStepKind kind = WorldStepKind::Interaction;
    InteractionType type = InteractionType::Inspect;
    WorldObjectId target = kInvalidWorldObjectId;
    std::uint8_t actorIndex = 0;
    bool success = false;
    InteractionFailure failure = InteractionFailure::None;
    bool blocked = false;
    int value = 0;
    bool passed = false;
};

struct WorldSandboxReport {
    WorldScriptScenario scenario = WorldScriptScenario::CoreInteractions;
    std::size_t steps = 0;
    std::size_t passed = 0;
    std::size_t failed = 0;
    std::array<WorldScriptStepResult, kWorldScriptStepCapacity> results{};
    Vector3 interactorPosition{};
    bool carrying = false;
    WorldObjectId carried = kInvalidWorldObjectId;
    std::size_t objectCount = 0;
    InteractionTarget selection{};
    InteractionPrompt prompt{};
    std::size_t spatialEntries = 0;
};

class WorldSandbox {
public:
    static constexpr float kStepDelta = 0.05f;

    WorldSandbox();

    void SetScenario(WorldScriptScenario scenario);
    WorldScriptScenario Scenario() const;
    void CycleScenario(int direction);

    // Rebuilds the fixtures for the active scenario and rewinds the script.
    void Reset();

    // Executes the next script step, or does nothing when finished.
    void StepOnce();
    void RunAll();

    bool Finished() const;
    std::size_t StepIndex() const;
    std::size_t StepCount() const;

    const WorldRegistry& World() const;
    const CollisionWorld& StaticWorld() const;
    const Interactor& Actor(std::uint8_t index = 0) const;
    std::uint8_t ActorCount() const;
    const InteractionSystem& Interactions() const;
    const WorldSandboxReport& Report() const;
    const WorldScriptStep& StepAt(std::size_t index) const;
    const InteractionTarget& Selection() const;
    const InteractionPrompt& Prompt() const;

    // Draws the fixture objects, static walls, actors, and the current
    // selection. Call inside BeginMode3D. `sceneOffset` lets the laboratory
    // place this independent logical space beside the character preview.
    void Draw(Vector3 sceneOffset = {}) const;

private:
    void SetupCoreInteractions();
    void SetupMultiActorOwnership();
    void SetupContainers();
    void SetupCollisionAndIndex();
    void AddStep(const WorldScriptStep& step);
    void AppendResult(const WorldScriptStepResult& result, bool passed);
    void RefreshSelection();

    WorldRegistry world_{};
    CollisionWorld staticWorld_{};
    std::array<Interactor, kWorldActorCapacity> actors_{};
    InteractionSystem interactions_{};

    WorldScriptScenario scenario_ = WorldScriptScenario::CoreInteractions;
    std::array<WorldScriptStep, kWorldScriptStepCapacity> script_{};
    std::size_t scriptCount_ = 0;
    std::size_t stepIndex_ = 0;
    WorldSandboxReport report_{};

    InteractionTarget selection_{};
    InteractionPrompt prompt_{};

    WorldObjectId crateId_ = kInvalidWorldObjectId;
    WorldObjectId lanternId_ = kInvalidWorldObjectId;
    WorldObjectId leverId_ = kInvalidWorldObjectId;
    WorldObjectId dummyId_ = kInvalidWorldObjectId;
    WorldObjectId chestId_ = kInvalidWorldObjectId;
    WorldObjectId barrelId_ = kInvalidWorldObjectId;
    WorldObjectId crate2Id_ = kInvalidWorldObjectId;
};
