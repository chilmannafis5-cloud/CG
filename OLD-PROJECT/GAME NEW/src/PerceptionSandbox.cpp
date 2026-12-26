#include "PerceptionSandbox.hpp"

#include <cmath>
#include <cstdio>

#include "MathSmoothing.hpp"
#include "raymath.h"
#include "rlgl.h"

namespace {

constexpr float kDegToRad = 0.017453292f;
constexpr int kConeSegments = 24;
constexpr int kRingSegments = 40;

Color KindColor(WorldObjectKind kind)
{
    switch (kind) {
    case WorldObjectKind::Crate: return {122, 96, 64, 255};
    case WorldObjectKind::Lantern: return {150, 122, 70, 255};
    case WorldObjectKind::Lever: return {86, 96, 108, 255};
    case WorldObjectKind::TrainingDummy: return {104, 88, 70, 255};
    case WorldObjectKind::Chest: return {74, 60, 48, 255};
    case WorldObjectKind::Barrel: return {96, 82, 58, 255};
    case WorldObjectKind::Generic:
    case WorldObjectKind::Count: break;
    }
    return {110, 110, 110, 255};
}

Color AgentColor(std::size_t index)
{
    switch (index % 3) {
    case 0: return {92, 150, 215, 255};
    case 1: return {205, 120, 82, 255};
    default: return {130, 190, 120, 255};
    }
}

Vector3 BoundsCenter(const BoundingBox& bounds)
{
    return {(bounds.min.x + bounds.max.x) * 0.5f,
            (bounds.min.y + bounds.max.y) * 0.5f,
            (bounds.min.z + bounds.max.z) * 0.5f};
}

// Rotates a vector around +Y; matches the yaw convention (forward is -Z).
Vector3 RotateAroundY(Vector3 value, float angle)
{
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    return {value.x * c + value.z * s, value.y, -value.x * s + value.z * c};
}

PerceptionScriptStep Perceive()
{
    PerceptionScriptStep step;
    step.command = PerceptionCommand::Perceive;
    return step;
}

PerceptionScriptStep Interact(InteractionType type, WorldObjectId target)
{
    PerceptionScriptStep step;
    step.command = PerceptionCommand::Interact;
    step.request.type = type;
    step.request.target = target;
    step.target = target;
    return step;
}

PerceptionScriptStep Remove(WorldObjectId target)
{
    PerceptionScriptStep step;
    step.command = PerceptionCommand::RemoveObject;
    step.target = target;
    return step;
}

PerceptionScriptStep Clear()
{
    PerceptionScriptStep step;
    step.command = PerceptionCommand::ClearObjects;
    return step;
}

PerceptionScriptStep Move(WorldObjectId target, Vector3 position)
{
    PerceptionScriptStep step;
    step.command = PerceptionCommand::MoveObject;
    step.target = target;
    step.position = position;
    return step;
}

PerceptionScriptStep SetYaw(float yaw)
{
    PerceptionScriptStep step;
    step.command = PerceptionCommand::SetYaw;
    step.yaw = yaw;
    return step;
}

PerceptionScriptStep ExpectSenses(PerceptionScriptStep step,
                                  int visible,
                                  int occluded,
                                  int heard,
                                  int memory)
{
    step.expectedVisible = visible;
    step.expectedOccluded = occluded;
    step.expectedHeard = heard;
    step.expectedMemoryEntries = memory;
    return step;
}

PerceptionScriptStep ExpectMemory(PerceptionScriptStep step,
                                  int evictions,
                                  int forgotten,
                                  float meanConfidence)
{
    step.expectedEvictions = evictions;
    step.expectedForgotten = forgotten;
    step.expectedMeanConfidence = meanConfidence;
    return step;
}

bool ListContains(const std::array<SensedObject, kMaxSensedObjects>& list,
                  std::size_t count,
                  WorldObjectId id,
                  SenseChannel channel)
{
    for (std::size_t i = 0; i < count; ++i) {
        if (list[i].objectId == id && list[i].channel == channel) {
            return true;
        }
    }
    return false;
}

bool OccludedContains(const PerceptionResult& result, WorldObjectId id)
{
    for (std::size_t i = 0; i < result.occludedIdCount; ++i) {
        if (result.occludedIds[i] == id) {
            return true;
        }
    }
    return false;
}

} // namespace

const char* PerceptionScenarioName(PerceptionScenario scenario)
{
    switch (scenario) {
    case PerceptionScenario::LineOfSight: return "Line Of Sight";
    case PerceptionScenario::FieldOfView: return "Field Of View";
    case PerceptionScenario::Hearing: return "Hearing";
    case PerceptionScenario::Memory: return "Memory";
    case PerceptionScenario::Count: break;
    }
    return "Unknown";
}

const char* PerceptionCommandName(PerceptionCommand command)
{
    switch (command) {
    case PerceptionCommand::Perceive: return "Perceive";
    case PerceptionCommand::Interact: return "Interact";
    case PerceptionCommand::RemoveObject: return "Remove Object";
    case PerceptionCommand::MoveObject: return "Move Object";
    case PerceptionCommand::ClearObjects: return "Clear Objects";
    case PerceptionCommand::SetYaw: return "Set Yaw";
    case PerceptionCommand::Count: break;
    }
    return "Unknown";
}

PerceptionSandbox::PerceptionSandbox()
{
    Reset();
}

void PerceptionSandbox::SetScenario(PerceptionScenario scenario)
{
    scenario_ = scenario;
    Reset();
}

PerceptionScenario PerceptionSandbox::Scenario() const
{
    return scenario_;
}

void PerceptionSandbox::CycleScenario(int direction)
{
    const int count = static_cast<int>(PerceptionScenario::Count);
    int next = (static_cast<int>(scenario_) + direction) % count;
    if (next < 0) {
        next += count;
    }
    SetScenario(static_cast<PerceptionScenario>(next));
}

void PerceptionSandbox::Reset()
{
    agents_.Clear();
    world_.Clear();
    occluders_.Clear();
    interactions_.ClearLog();
    actor_ = Interactor{};
    sounds_ = {};
    soundCount_ = 0;
    consumedEvents_ = 0;

    script_ = {};
    scriptCount_ = 0;
    stepIndex_ = 0;
    report_ = PerceptionSandboxReport{};
    report_.scenario = scenario_;
    lastStep_ = PerceptionStepOutput{};

    switch (scenario_) {
    case PerceptionScenario::LineOfSight:
        SetupLineOfSight();
        break;
    case PerceptionScenario::FieldOfView:
        SetupFieldOfView();
        break;
    case PerceptionScenario::Hearing:
        SetupHearing();
        break;
    case PerceptionScenario::Memory:
        SetupMemory();
        break;
    case PerceptionScenario::Count:
        break;
    }

    world_.RebuildSpatialIndex();
}

void PerceptionSandbox::SetupLineOfSight()
{
    SensoryConfig senses;
    senses.sightRange = 8.0f;
    senses.fieldOfView = 120.0f * kDegToRad;
    senses.hearingRadius = 6.0f;
    agents_.Add({0.0f, 0.0f, 0.0f}, 0.0f, senses, 0);

    // A wall between the agent and the far crate.
    occluders_.AddBox({0.0f, 0.75f, -3.0f}, {5.0f, 1.5f, 0.4f});

    world_.Add(WorldObjectKind::Crate, {0.0f, 0.0f, -1.5f});
    const WorldObjectId farCrate = world_.Add(WorldObjectKind::Crate, {0.0f, 0.0f, -5.0f});
    world_.Add(WorldObjectKind::Barrel, {2.0f, 0.0f, -1.5f});
    world_.Add(WorldObjectKind::Crate, {0.0f, 0.0f, -9.0f});

    // Step 1: near crate and side barrel visible; far crate occluded by the
    // wall; the last crate is out of range.
    AddStep(ExpectSenses(Perceive(), 2, 1, 0, 2));
    // Step 2: the far crate moves in front of the wall - now visible.
    AddStep(ExpectSenses(Move(farCrate, {0.0f, 0.0f, -2.2f}), 3, 0, 0, 3));
    // Step 3: turning away loses sight but keeps memory.
    AddStep(ExpectSenses(SetYaw(90.0f * kDegToRad), 0, 0, 0, 3));
    // Step 4: turning back restores sight and refreshes the same entries.
    AddStep(ExpectSenses(SetYaw(0.0f), 3, 0, 0, 3));
    // Step 5: removing the far crate drops sight to two; memory persists.
    AddStep(ExpectSenses(Remove(farCrate), 2, 0, 0, 3));
}

void PerceptionSandbox::SetupFieldOfView()
{
    SensoryConfig senses;
    senses.sightRange = 12.0f;
    senses.fieldOfView = 100.0f * kDegToRad;
    senses.hearingRadius = 6.0f;
    agents_.Add({0.0f, 0.0f, 0.0f}, 0.0f, senses, 0);
    agents_.Add({1.5f, 0.0f, 1.5f}, 45.0f * kDegToRad, senses, 1);

    constexpr float radius = 4.0f;
    for (int i = 0; i < 4; ++i) {
        const float angle = static_cast<float>(i) * 30.0f * kDegToRad;
        world_.Add(WorldObjectKind::Crate,
                   {radius * std::sin(angle), 0.0f, -radius * std::cos(angle)});
    }

    // Objects at 0, 30, 60, 90 degrees; a 100 degree cone accepts the first two.
    AddStep(ExpectSenses(Perceive(), 2, 0, 0, 2));
    // Yaw +45 turns toward -X (forward is -Z rotated by yaw), which centers
    // the +X-side objects: every one is within 50 degrees of forward.
    AddStep(ExpectSenses(SetYaw(-45.0f * kDegToRad), 4, 0, 0, 4));
    // Facing away rejects all of them; memory survives.
    AddStep(ExpectSenses(SetYaw(180.0f * kDegToRad), 0, 0, 0, 4));
}

void PerceptionSandbox::SetupHearing()
{
    actor_.position = {0.5f, 0.0f, 0.5f};
    actor_.reach = 10.0f;

    SensoryConfig senses;
    senses.sightRange = 4.0f;
    senses.fieldOfView = 90.0f * kDegToRad;
    senses.hearingRadius = 8.0f;
    agents_.Add({0.0f, 0.0f, 0.0f}, 0.0f, senses, 0);
    agents_.Add({3.0f, 0.0f, 0.0f}, 0.0f, senses, 1);

    // Between the agent and the lantern: blocks sight, not sound.
    occluders_.AddBox({0.0f, 0.75f, -1.0f}, {4.0f, 1.5f, 0.3f});

    const WorldObjectId lantern = world_.Add(WorldObjectKind::Lantern,
                                             {0.0f, 0.0f, -2.0f},
                                             0.0f,
                                             ObjectTag::Interactable | ObjectTag::Carryable
                                                 | ObjectTag::Usable);
    const WorldObjectId crateA = world_.Add(WorldObjectKind::Crate,
                                            {0.0f, 0.0f, -6.0f},
                                            0.0f,
                                            ObjectTag::Interactable | ObjectTag::Pushable);
    const WorldObjectId crateB = world_.Add(WorldObjectKind::Crate,
                                            {0.0f, 0.0f, -7.0f},
                                            0.0f,
                                            ObjectTag::Interactable | ObjectTag::Pushable);

    // Step 1: the lantern is behind the wall (occluded) but its Use event is
    // heard (loudness 0.5 -> 4 m radius, distance 2.4 m).
    AddStep(ExpectSenses(Interact(InteractionType::Use, lantern), 0, 1, 1, 1));
    // Step 2: a push at 6.2 m is heard (0.8 -> 6.4 m radius); the lantern stays
    // occluded by the wall.
    AddStep(ExpectSenses(Interact(InteractionType::Push, crateA), 0, 1, 1, 2));
    // Step 3: a push at 7.1 m is outside the effective radius - silent.
    AddStep(ExpectSenses(Interact(InteractionType::Push, crateB), 0, 1, 0, 2));
    // Step 4: the silent crate is moved to 3.3 m; it enters sight range too
    // but stays behind the wall (occluded). No event, so nothing is heard.
    AddStep(ExpectSenses(Move(crateB, {0.0f, 0.0f, -3.0f}), 0, 2, 0, 2));
    // Step 5: pushing it now is heard and creates its memory entry.
    AddStep(ExpectSenses(Interact(InteractionType::Push, crateB), 0, 2, 1, 3));
    // Step 6: the lantern (still behind the wall) is heard again.
    AddStep(ExpectSenses(Interact(InteractionType::Use, lantern), 0, 2, 1, 3));
}

void PerceptionSandbox::SetupMemory()
{
    constexpr float kMemoryDecayPerSecond = 4.0f;
    constexpr float kDecayPerStep = kMemoryDecayPerSecond * kStepDelta;

    SensoryConfig senses;
    senses.sightRange = 12.0f;
    senses.fieldOfView = 360.0f * kDegToRad;
    senses.hearingRadius = 2.0f;
    agents_.Add({0.0f, 0.0f, 0.0f}, 0.0f, senses, 0);
    agents_.At(0).memory.SetConfig({kMemoryDecayPerSecond, 0.05f});

    for (int i = 0; i < 10; ++i) {
        const float angle = static_cast<float>(i) * 36.0f * kDegToRad;
        world_.Add(WorldObjectKind::Crate,
                   {3.0f * std::sin(angle), 0.0f, -3.0f * std::cos(angle)});
    }

    // Step 1: ten visible objects, eight slots: the two weakest (all tied ->
    // oldest -> lowest id) are evicted.
    AddStep(ExpectMemory(ExpectSenses(Perceive(), 10, 0, 0, kAgentMemoryCapacity), 2, 0, 1.0f));

    // Step 2: every object disappears. Memory keeps the last known positions,
    // so nothing can refresh them from here on.
    AddStep(ExpectMemory(ExpectSenses(Clear(), 0, 0, 0, kAgentMemoryCapacity), 2, 0, 1.0f - 1.0f * kDecayPerStep));

    // Steps 3..16: no observations, so confidence decays linearly (4.0/s at
    // 1/60 s per step) until the entries fall below the forget threshold.
    for (int step = 3; step <= 16; ++step) {
        PerceptionScriptStep perceive = Perceive();
        const float confidence = 1.0f - static_cast<float>(step - 1) * kDecayPerStep;
        if (step == 3 || step == 8 || step == 14 || step == 15) {
            perceive.expectedMeanConfidence = confidence;
            perceive.expectedMemoryEntries = static_cast<int>(kAgentMemoryCapacity);
        }
        if (step == 16) {
            perceive.expectedVisible = 0;
            perceive.expectedMemoryEntries = 0;
            perceive.expectedEvictions = 2;
            perceive.expectedForgotten = static_cast<int>(kAgentMemoryCapacity);
            perceive.expectedMeanConfidence = 0.0f;
        }
        AddStep(perceive);
    }
}

void PerceptionSandbox::AddStep(const PerceptionScriptStep& step)
{
    if (scriptCount_ < script_.size()) {
        script_[scriptCount_] = step;
        ++scriptCount_;
    }
}

bool PerceptionSandbox::StepOnce()
{
    if (Finished()) {
        return false;
    }

    const PerceptionScriptStep& step = script_[stepIndex_];
    soundCount_ = 0;

    switch (step.command) {
    case PerceptionCommand::Perceive:
        break;
    case PerceptionCommand::Interact:
        ExecuteInteraction(step.request);
        break;
    case PerceptionCommand::RemoveObject:
        world_.Remove(step.target);
        world_.RebuildSpatialIndex();
        break;
    case PerceptionCommand::MoveObject: {
        WorldObject* object = world_.Find(step.target);
        if (object != nullptr) {
            object->transform.position = step.position;
        }
        world_.RebuildSpatialIndex();
        break;
    }
    case PerceptionCommand::ClearObjects:
        world_.Clear();
        world_.RebuildSpatialIndex();
        break;
    case PerceptionCommand::SetYaw:
        if (agents_.Count() > 0) {
            agents_.At(0).transform.yaw = step.yaw;
        }
        break;
    case PerceptionCommand::Count:
        break;
    }

    StepAgentPerception(agents_, world_, &occluders_, sounds_.data(), soundCount_,
                        kStepDelta, lastStep_);
    AppendResult();
    ++stepIndex_;
    return true;
}

void PerceptionSandbox::StepFree()
{
    soundCount_ = 0;
    StepAgentPerception(agents_, world_, &occluders_, nullptr, 0, kStepDelta, lastStep_);
}

void PerceptionSandbox::RunAll()
{
    while (!Finished()) {
        StepOnce();
    }
}

void PerceptionSandbox::ExecuteInteraction(const InteractionRequest& request)
{
    interactions_.Execute(request, world_, actor_, kStepDelta, &occluders_);
    soundCount_ = CollectInteractionSounds(interactions_, world_, consumedEvents_,
                                          sounds_.data(), sounds_.size());
    consumedEvents_ = interactions_.LogCount();
}

void PerceptionSandbox::AppendResult()
{
    const PerceptionScriptStep& step = script_[stepIndex_];
    PerceptionScriptStepResult result;
    result.command = step.command;

    const PerceptionResult& primary = lastStep_.results[0];
    const AgentMemory& memory = agents_.At(0).memory;
    result.visible = static_cast<int>(primary.sightCount);
    result.heard = static_cast<int>(primary.soundCount);
    result.occluded = static_cast<int>(primary.occludedCount);
    result.memoryEntries = static_cast<int>(memory.Count());
    result.evictions = static_cast<int>(memory.EvictionCount());
    result.forgotten = static_cast<int>(memory.ForgottenCount());
    result.meanConfidence = memory.MeanConfidence();

    auto matches = [](int value, int expected) {
        return expected < 0 || value == expected;
    };
    result.passed = matches(result.visible, step.expectedVisible)
        && matches(result.heard, step.expectedHeard)
        && matches(result.occluded, step.expectedOccluded)
        && matches(result.memoryEntries, step.expectedMemoryEntries)
        && matches(result.evictions, step.expectedEvictions)
        && matches(result.forgotten, step.expectedForgotten)
        && (step.expectedMeanConfidence < 0.0f
            || std::fabs(result.meanConfidence - step.expectedMeanConfidence)
                <= kConfidenceTolerance);

    if (report_.steps < report_.results.size()) {
        report_.results[report_.steps] = result;
    }
    ++report_.steps;
    if (result.passed) {
        ++report_.passed;
    } else {
        ++report_.failed;
    }

    report_.visible = result.visible;
    report_.heard = result.heard;
    report_.occluded = result.occluded;
    report_.memoryEntries = result.memoryEntries;
    report_.evictions = result.evictions;
    report_.forgotten = result.forgotten;
    report_.meanConfidence = result.meanConfidence;
}

bool PerceptionSandbox::Finished() const
{
    return stepIndex_ >= scriptCount_;
}

std::size_t PerceptionSandbox::StepIndex() const
{
    return stepIndex_;
}

std::size_t PerceptionSandbox::StepCount() const
{
    return scriptCount_;
}

const AgentRegistry& PerceptionSandbox::Agents() const
{
    return agents_;
}

const WorldRegistry& PerceptionSandbox::World() const
{
    return world_;
}

const CollisionWorld& PerceptionSandbox::Occluders() const
{
    return occluders_;
}

const Interactor& PerceptionSandbox::Actor() const
{
    return actor_;
}

const InteractionSystem& PerceptionSandbox::Interactions() const
{
    return interactions_;
}

const PerceptionStepOutput& PerceptionSandbox::LastStep() const
{
    return lastStep_;
}

const PerceptionSandboxReport& PerceptionSandbox::Report() const
{
    return report_;
}

const PerceptionScriptStep& PerceptionSandbox::StepAt(std::size_t index) const
{
    return script_[index < scriptCount_ ? index : 0];
}

void PerceptionSandbox::Draw(Vector3 sceneOffset) const
{
    rlPushMatrix();
    rlTranslatef(sceneOffset.x, sceneOffset.y, sceneOffset.z);

    // Static geometry that occludes sight.
    for (std::size_t i = 0; i < occluders_.Count(); ++i) {
        const BoundingBox& bounds = occluders_.BoundsAt(i);
        const Vector3 size{bounds.max.x - bounds.min.x,
                           bounds.max.y - bounds.min.y,
                           bounds.max.z - bounds.min.z};
        const Vector3 center{(bounds.min.x + bounds.max.x) * 0.5f,
                             (bounds.min.y + bounds.max.y) * 0.5f,
                             (bounds.min.z + bounds.max.z) * 0.5f};
        DrawCubeV(center, size, Fade(Color{86, 96, 112, 255}, 0.45f));
        DrawCubeWiresV(center, size, Fade(Color{190, 200, 214, 255}, 0.40f));
    }

    // World objects.
    for (std::size_t i = 0; i < world_.Count(); ++i) {
        const WorldObject& object = world_.At(i);
        if (object.IsStored()) {
            continue;
        }
        const BoundingBox bounds = object.WorldBounds();
        const Vector3 size{bounds.max.x - bounds.min.x,
                           bounds.max.y - bounds.min.y,
                           bounds.max.z - bounds.min.z};
        const Vector3 center = BoundsCenter(bounds);
        DrawCubeV(center, size, KindColor(object.kind));
        DrawCubeWiresV(center, size, Fade(Color{198, 162, 96, 255}, 0.50f));
    }

    // Memory markers: position and confidence of every remembered object.
    for (std::size_t a = 0; a < agents_.Count(); ++a) {
        const AgentMemory& memory = agents_.At(a).memory;
        for (std::size_t e = 0; e < memory.Count(); ++e) {
            const MemoryEntry& entry = memory.At(e);
            const Color base = entry.channel == SenseChannel::Sight
                ? Color{224, 196, 110, 255}
                : Color{120, 180, 224, 255};
            const float confidence = math::Saturate(entry.confidence);
            const Color color = Fade(base, 0.20f + 0.75f * confidence);
            const Vector3 marker{entry.position.x,
                                 0.4f + 0.5f * confidence,
                                 entry.position.z};
            DrawLine3D({entry.position.x, 0.0f, entry.position.z}, marker, color);
            DrawSphereEx(marker, 0.05f + 0.10f * confidence, 6, 8, color);
        }
    }

    // Agents: view cone, hearing ring, body, and the primary agent's vision
    // lines.
    for (std::size_t a = 0; a < agents_.Count(); ++a) {
        const Agent& agent = agents_.At(a);
        const Color color = AgentColor(a);
        const Vector3 ground{agent.transform.position.x, 0.02f, agent.transform.position.z};
        const Vector3 forward = agent.transform.Forward();
        const float half = agent.senses.fieldOfView * 0.5f;

        // Ground fan for the sight cone.
        constexpr int segments = kConeSegments;
        for (int s = 0; s < segments; ++s) {
            const float t0 = static_cast<float>(s) / static_cast<float>(segments);
            const float t1 = static_cast<float>(s + 1) / static_cast<float>(segments);
            const Vector3 p0 = Vector3Add(
                ground, Vector3Scale(RotateAroundY(forward, -half + 2.0f * half * t0),
                                     agent.senses.sightRange));
            const Vector3 p1 = Vector3Add(
                ground, Vector3Scale(RotateAroundY(forward, -half + 2.0f * half * t1),
                                     agent.senses.sightRange));
            DrawLine3D(p0, p1, Fade(color, 0.40f));
        }
        DrawLine3D(ground, Vector3Add(ground, Vector3Scale(RotateAroundY(forward, -half), agent.senses.sightRange)), Fade(color, 0.55f));
        DrawLine3D(ground, Vector3Add(ground, Vector3Scale(RotateAroundY(forward, half), agent.senses.sightRange)), Fade(color, 0.55f));

        // Hearing radius ring.
        for (int s = 0; s < kRingSegments; ++s) {
            const float a0 = static_cast<float>(s) / static_cast<float>(kRingSegments) * math::kTwoPi;
            const float a1 = static_cast<float>(s + 1) / static_cast<float>(kRingSegments) * math::kTwoPi;
            DrawLine3D({ground.x + std::cos(a0) * agent.senses.hearingRadius, 0.02f,
                        ground.z + std::sin(a0) * agent.senses.hearingRadius},
                       {ground.x + std::cos(a1) * agent.senses.hearingRadius, 0.02f,
                        ground.z + std::sin(a1) * agent.senses.hearingRadius},
                       Fade(Color{150, 180, 205, 255}, 0.30f));
        }

        // Body capsule and facing tick.
        DrawCylinderEx({agent.transform.position.x, agent.transform.position.y, agent.transform.position.z},
                       {agent.transform.position.x, agent.transform.position.y + 1.55f, agent.transform.position.z},
                       0.11f, 0.075f, 10, Fade(color, 0.85f));
        DrawSphereEx({agent.transform.position.x, agent.transform.position.y + 1.68f, agent.transform.position.z},
                     0.10f, 6, 8, Fade(color, 0.90f));
        DrawLine3D({agent.transform.position.x, agent.transform.position.y + 1.3f, agent.transform.position.z},
                   {agent.transform.position.x + forward.x * 0.45f,
                    agent.transform.position.y + 1.3f,
                    agent.transform.position.z + forward.z * 0.45f},
                   color);

        if (a != 0 || lastStep_.agentCount == 0) {
            continue;
        }

        // Vision lines for the primary agent: green = sensed (sight),
        // red = occluded, gray = not sensed for another reason.
        const PerceptionResult& result = lastStep_.results[0];
        const Vector3 eye{agent.transform.position.x,
                          agent.transform.position.y + agent.senses.eyeHeight,
                          agent.transform.position.z};
        for (std::size_t i = 0; i < world_.Count(); ++i) {
            const WorldObject& object = world_.At(i);
            if (object.IsStored()) {
                continue;
            }
            const Vector3 center = BoundsCenter(object.WorldBounds());
            Color lineColor = Fade(Color{96, 104, 116, 255}, 0.45f);
            if (ListContains(result.sensed, result.sensedCount, object.id, SenseChannel::Sight)) {
                lineColor = Fade(Color{116, 196, 126, 255}, 0.85f);
            } else if (OccludedContains(result, object.id)) {
                lineColor = Fade(Color{210, 96, 88, 255}, 0.85f);
            }
            DrawLine3D(eye, center, lineColor);
        }
    }

    rlPopMatrix();
}
