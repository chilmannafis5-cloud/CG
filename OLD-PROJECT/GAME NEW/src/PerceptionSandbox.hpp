#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "Agent.hpp"
#include "CollisionWorld.hpp"
#include "Interaction.hpp"
#include "Perception.hpp"
#include "WorldObject.hpp"
#include "raylib.h"

// ---------------------------------------------------------------------------
// Perception Sandbox (ENGGINE Tools)
// ---------------------------------------------------------------------------
//
// Engineering fixture for the agent, perception, and memory foundations. It
// builds deterministic scenes, runs scripted steps with expected outcomes,
// and records a measurable pass/fail report. It is a validation environment,
// not a game mode.
//
// Every script step executes one command and then exactly one perception step
// at a fixed 1/60 s, so confidence decay and ages are identical in the
// interactive laboratory and in automation:
//
//   Perceive      - just the perception step.
//   Interact      - one interaction request, whose successful event becomes a
//                   sound source, then the perception step.
//   RemoveObject  - removes a world object, then the perception step.
//   MoveObject    - repositions a world object, then the perception step.
//   ClearObjects  - removes every world object (memory keeps its last known
//                   positions), then the perception step.
//   SetYaw        - rotates the primary agent, then the perception step.
//
// Expectations are checked against the primary agent (registry index 0):
// sight/sound/occluded counts and its memory's entry count, evictions,
// forgotten entries, and mean confidence. -1 means "not checked".
//
// Four scenarios cover the contract:
//   Line Of Sight  - occlusion by static geometry, range rejection, memory
//                    persistence when the agent turns away.
//   Field Of View  - cone acceptance at 0/30/60/90 degrees and rotation.
//   Hearing        - loudness-scaled audibility, sound through walls, and the
//                    interaction-event sound source.
//   Memory         - capacity eviction and confidence decay to forgetting.

enum class PerceptionScenario : std::uint8_t {
    LineOfSight = 0,
    FieldOfView,
    Hearing,
    Memory,
    Count
};

const char* PerceptionScenarioName(PerceptionScenario scenario);

enum class PerceptionCommand : std::uint8_t {
    Perceive = 0,
    Interact,
    RemoveObject,
    MoveObject,
    ClearObjects,
    SetYaw,
    Count
};

const char* PerceptionCommandName(PerceptionCommand command);

inline constexpr std::size_t kPerceptionScriptCapacity = 48;

struct PerceptionScriptStep {
    PerceptionCommand command = PerceptionCommand::Perceive;
    InteractionRequest request{};
    WorldObjectId target = kInvalidWorldObjectId;
    Vector3 position{};
    float yaw = 0.0f;

    int expectedVisible = -1;
    int expectedHeard = -1;
    int expectedOccluded = -1;
    int expectedMemoryEntries = -1;
    int expectedEvictions = -1;
    int expectedForgotten = -1;
    float expectedMeanConfidence = -1.0f; // absolute tolerance 0.02
};

struct PerceptionScriptStepResult {
    PerceptionCommand command = PerceptionCommand::Perceive;
    bool passed = false;
    int visible = 0;
    int heard = 0;
    int occluded = 0;
    int memoryEntries = 0;
    int evictions = 0;
    int forgotten = 0;
    float meanConfidence = 0.0f;
};

struct PerceptionSandboxReport {
    PerceptionScenario scenario = PerceptionScenario::LineOfSight;
    std::size_t steps = 0;
    std::size_t passed = 0;
    std::size_t failed = 0;
    std::array<PerceptionScriptStepResult, kPerceptionScriptCapacity> results{};

    // Primary-agent snapshot after the last executed step.
    int visible = 0;
    int heard = 0;
    int occluded = 0;
    int memoryEntries = 0;
    int evictions = 0;
    int forgotten = 0;
    float meanConfidence = 0.0f;
};

class PerceptionSandbox {
public:
    static constexpr float kStepDelta = 1.0f / 60.0f;
    static constexpr float kConfidenceTolerance = 0.02f;

    PerceptionSandbox();

    void SetScenario(PerceptionScenario scenario);
    PerceptionScenario Scenario() const;
    void CycleScenario(int direction);

    // Rebuilds the fixtures for the active scenario and rewinds the script.
    void Reset();

    // Executes the next script step. Returns false when the script is done.
    bool StepOnce();

    // One perception step with no script expectations and no new sound
    // events. Used interactively after the script to watch memory decay.
    void StepFree();

    void RunAll();

    bool Finished() const;
    std::size_t StepIndex() const;
    std::size_t StepCount() const;

    const AgentRegistry& Agents() const;
    const WorldRegistry& World() const;
    const CollisionWorld& Occluders() const;
    const Interactor& Actor() const;
    const InteractionSystem& Interactions() const;
    const PerceptionStepOutput& LastStep() const;
    const PerceptionSandboxReport& Report() const;
    const PerceptionScriptStep& StepAt(std::size_t index) const;

    // Draws the fixture objects, occluders, agents, view cones, hearing rings,
    // vision lines (sensed vs occluded), and memory markers. Call inside
    // BeginMode3D. `sceneOffset` lets the laboratory place this independent
    // logical space beside the character preview.
    void Draw(Vector3 sceneOffset = {}) const;

private:
    void SetupLineOfSight();
    void SetupFieldOfView();
    void SetupHearing();
    void SetupMemory();
    void AddStep(const PerceptionScriptStep& step);
    void ExecuteInteraction(const InteractionRequest& request);
    void AppendResult();

    AgentRegistry agents_;
    WorldRegistry world_;
    CollisionWorld occluders_;
    InteractionSystem interactions_;
    Interactor actor_;
    std::array<SoundEvent, kMaxSoundEventsPerStep> sounds_{};
    std::size_t soundCount_ = 0;
    std::size_t consumedEvents_ = 0;

    PerceptionScenario scenario_ = PerceptionScenario::LineOfSight;
    std::array<PerceptionScriptStep, kPerceptionScriptCapacity> script_{};
    std::size_t scriptCount_ = 0;
    std::size_t stepIndex_ = 0;
    PerceptionSandboxReport report_{};
    PerceptionStepOutput lastStep_{};
};
