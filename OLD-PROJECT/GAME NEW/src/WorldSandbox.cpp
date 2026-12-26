#include "WorldSandbox.hpp"

#include <cstdio>

#include "MathSmoothing.hpp"
#include "rlgl.h"

namespace {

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

WorldScriptStep InteractionStep(std::uint8_t actor,
                                InteractionType type,
                                WorldObjectId target,
                                bool expectSuccess = true,
                                InteractionFailure expectedFailure = InteractionFailure::None,
                                bool expectBlocked = false,
                                WorldObjectId payload = kInvalidWorldObjectId,
                                std::uint32_t recipient = 0)
{
    WorldScriptStep step;
    step.kind = WorldStepKind::Interaction;
    step.request.type = type;
    step.request.target = target;
    step.request.payload = payload;
    step.request.recipient = recipient;
    step.actorIndex = actor;
    step.expectSuccess = expectSuccess;
    step.expectedFailure = expectedFailure;
    step.expectBlocked = expectBlocked;
    return step;
}

WorldScriptStep OverlapStep(int minimumPairs)
{
    WorldScriptStep step;
    step.kind = WorldStepKind::ResolveOverlaps;
    step.expectedValue = minimumPairs;
    return step;
}

WorldScriptStep SpatialStep(Vector3 minimum, Vector3 maximum, int expectedHits)
{
    WorldScriptStep step;
    step.kind = WorldStepKind::SpatialQuery;
    step.queryMin = minimum;
    step.queryMax = maximum;
    step.expectedValue = expectedHits;
    return step;
}

} // namespace

const char* WorldScriptScenarioName(WorldScriptScenario scenario)
{
    switch (scenario) {
    case WorldScriptScenario::CoreInteractions: return "Core Interactions";
    case WorldScriptScenario::MultiActorOwnership: return "Multi-Actor Ownership";
    case WorldScriptScenario::Containers: return "Containers";
    case WorldScriptScenario::CollisionAndIndex: return "Collision & Index";
    case WorldScriptScenario::Count: break;
    }
    return "Unknown";
}

const char* WorldStepKindName(WorldStepKind kind)
{
    switch (kind) {
    case WorldStepKind::Interaction: return "Interaction";
    case WorldStepKind::ResolveOverlaps: return "Resolve Overlaps";
    case WorldStepKind::SpatialQuery: return "Spatial Query";
    case WorldStepKind::Count: break;
    }
    return "Unknown";
}

WorldSandbox::WorldSandbox()
{
    Reset();
}

void WorldSandbox::SetScenario(WorldScriptScenario scenario)
{
    scenario_ = scenario;
    Reset();
}

WorldScriptScenario WorldSandbox::Scenario() const
{
    return scenario_;
}

void WorldSandbox::CycleScenario(int direction)
{
    const int count = static_cast<int>(WorldScriptScenario::Count);
    int next = (static_cast<int>(scenario_) + direction) % count;
    if (next < 0) {
        next += count;
    }
    SetScenario(static_cast<WorldScriptScenario>(next));
}

void WorldSandbox::Reset()
{
    world_.Clear();
    staticWorld_.Clear();
    interactions_.ClearLog();
    report_ = WorldSandboxReport{};
    report_.scenario = scenario_;
    stepIndex_ = 0;
    scriptCount_ = 0;

    for (Interactor& actor : actors_) {
        actor = Interactor{};
    }
    actors_[1].id = 2;
    actors_[1].position = {2.0f, 0.0f, 2.0f};

    switch (scenario_) {
    case WorldScriptScenario::CoreInteractions:
        SetupCoreInteractions();
        break;
    case WorldScriptScenario::MultiActorOwnership:
        SetupMultiActorOwnership();
        break;
    case WorldScriptScenario::Containers:
        SetupContainers();
        break;
    case WorldScriptScenario::CollisionAndIndex:
        SetupCollisionAndIndex();
        break;
    case WorldScriptScenario::Count:
        break;
    }

    world_.RebuildSpatialIndex();
    report_.objectCount = world_.Count();
    report_.spatialEntries = world_.SpatialEntryCount();
    RefreshSelection();
}

void WorldSandbox::SetupCoreInteractions()
{
    actors_[0].position = {0.0f, 0.0f, 0.0f};
    actors_[0].yaw = 0.0f;

    crateId_ = world_.Add(WorldObjectKind::Crate, {0.0f, 0.0f, -1.0f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Carryable | ObjectTag::Pushable);
    lanternId_ = world_.Add(WorldObjectKind::Lantern, {0.5f, 0.0f, -1.0f}, 0.0f,
                            ObjectTag::Interactable | ObjectTag::Carryable | ObjectTag::Usable);
    leverId_ = world_.Add(WorldObjectKind::Lever, {-0.6f, 0.0f, -0.9f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Usable | ObjectTag::Activatable);
    dummyId_ = world_.Add(WorldObjectKind::TrainingDummy, {0.0f, 0.0f, -1.7f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Pushable);
    chestId_ = world_.Add(WorldObjectKind::Chest, {-0.8f, 0.0f, 0.0f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Activatable | ObjectTag::Locked);

    WorldObject* crate = world_.Find(crateId_);
    if (crate != nullptr) {
        crate->material = ObjectMaterial::Wood;
        crate->durability = 60.0f;
        crate->maxDurability = 60.0f;
        crate->metadata.Set("weight", 12);
        crate->metadata.Set("stack", 1);
        crate->metadata.SetBool("fragile", true);
        crate->metadata.SetFloat("density", 0.42f);
        crate->metadata.SetString("finish", "lacquer");
    }
    WorldObject* dummy = world_.Find(dummyId_);
    if (dummy != nullptr) {
        dummy->material = ObjectMaterial::Cloth;
        dummy->durability = 300.0f;
        dummy->maxDurability = 300.0f;
    }
    WorldObject* lantern = world_.Find(lanternId_);
    if (lantern != nullptr) {
        lantern->material = ObjectMaterial::Metal;
        lantern->durability = 40.0f;
        lantern->maxDurability = 40.0f;
    }

    AddStep(InteractionStep(0, InteractionType::Inspect, crateId_));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_));
    AddStep(InteractionStep(0, InteractionType::PickUp, crateId_));
    AddStep(InteractionStep(0, InteractionType::PickUp, lanternId_, false, InteractionFailure::AlreadyCarrying));
    AddStep(InteractionStep(0, InteractionType::Carry, crateId_));
    AddStep(InteractionStep(0, InteractionType::Use, crateId_, false, InteractionFailure::MissingCapability));
    AddStep(InteractionStep(0, InteractionType::Drop, crateId_));
    AddStep(InteractionStep(0, InteractionType::Use, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Use, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Activate, leverId_));
    AddStep(InteractionStep(0, InteractionType::Activate, chestId_, false, InteractionFailure::Locked));
    AddStep(InteractionStep(0, InteractionType::Inspect, chestId_));
    AddStep(InteractionStep(0, InteractionType::Push, dummyId_, false, InteractionFailure::OutOfReach));
    AddStep(InteractionStep(0, InteractionType::Approach, dummyId_));
    AddStep(InteractionStep(0, InteractionType::Approach, dummyId_));
    AddStep(InteractionStep(0, InteractionType::Approach, dummyId_));
    AddStep(InteractionStep(0, InteractionType::Approach, dummyId_));
    AddStep(InteractionStep(0, InteractionType::Push, dummyId_));
    AddStep(InteractionStep(0, InteractionType::PickUp, dummyId_, false, InteractionFailure::MissingCapability));
    AddStep(InteractionStep(0, InteractionType::Drop, crateId_, false, InteractionFailure::NotCarrying));
}

void WorldSandbox::SetupMultiActorOwnership()
{
    actors_[0].position = {0.0f, 0.0f, 0.0f};
    actors_[1].position = {0.8f, 0.0f, -0.3f};

    lanternId_ = world_.Add(WorldObjectKind::Lantern, {0.0f, 0.0f, -1.0f}, 0.0f,
                            ObjectTag::Interactable | ObjectTag::Carryable);
    crateId_ = world_.Add(WorldObjectKind::Crate, {0.2f, 0.0f, -1.0f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Pushable);
    dummyId_ = world_.Add(WorldObjectKind::TrainingDummy, {0.8f, 0.0f, -2.6f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Pushable);

    WorldObject* lantern = world_.Find(lanternId_);
    if (lantern != nullptr) {
        lantern->metadata.SetString("inscription", "wind");
        lantern->metadata.SetId("owner_hint", actors_[1].id);
    }

    // A picks up and drops; ownership then moves to B through Transfer. B
    // takes it, Drop returns it to the world, and Transfer refuses a carried
    // object. Reach rules are checked from B's position.
    AddStep(InteractionStep(0, InteractionType::PickUp, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Drop, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Transfer, lanternId_, true,
                            InteractionFailure::None, false, kInvalidWorldObjectId, actors_[1].id));
    AddStep(InteractionStep(1, InteractionType::PickUp, lanternId_));
    AddStep(InteractionStep(1, InteractionType::Transfer, lanternId_, false,
                            InteractionFailure::CarriedTarget));
    AddStep(InteractionStep(1, InteractionType::Drop, lanternId_));
    AddStep(InteractionStep(1, InteractionType::Transfer, lanternId_, true,
                            InteractionFailure::None, false, kInvalidWorldObjectId, 0));
    AddStep(InteractionStep(1, InteractionType::Inspect, lanternId_));
    AddStep(InteractionStep(1, InteractionType::Transfer, dummyId_, false,
                            InteractionFailure::OutOfReach));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_));
}

void WorldSandbox::SetupContainers()
{
    actors_[0].position = {0.0f, 0.0f, 0.0f};

    chestId_ = world_.Add(WorldObjectKind::Chest, {0.0f, 0.0f, -0.9f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Container | ObjectTag::Activatable);
    lanternId_ = world_.Add(WorldObjectKind::Lantern, {0.3f, 0.0f, -1.0f}, 0.0f,
                            ObjectTag::Interactable | ObjectTag::Carryable);
    crateId_ = world_.Add(WorldObjectKind::Crate, {0.5f, 0.0f, -1.0f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Carryable);
    leverId_ = world_.Add(WorldObjectKind::Lever, {-0.5f, 0.0f, -1.0f}, 0.0f,
                          ObjectTag::Interactable | ObjectTag::Carryable);
    WorldObject* chest = world_.Find(chestId_);
    if (chest != nullptr) {
        chest->containerCapacity = 2;
        chest->metadata.SetString("loot", "common");
    }

    AddStep(InteractionStep(0, InteractionType::Store, chestId_, false,
                            InteractionFailure::NotCarrying));
    AddStep(InteractionStep(0, InteractionType::Retrieve, chestId_, false,
                            InteractionFailure::ContainerEmpty));
    AddStep(InteractionStep(0, InteractionType::PickUp, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Store, chestId_));
    AddStep(InteractionStep(0, InteractionType::Retrieve, chestId_));
    AddStep(InteractionStep(0, InteractionType::Drop, lanternId_));
    AddStep(InteractionStep(0, InteractionType::PickUp, crateId_));
    AddStep(InteractionStep(0, InteractionType::Store, chestId_));
    AddStep(InteractionStep(0, InteractionType::Retrieve, chestId_, false,
                            InteractionFailure::NotInContainer, false, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Retrieve, chestId_, true,
                            InteractionFailure::None, false, crateId_));
    AddStep(InteractionStep(0, InteractionType::Drop, crateId_));
    AddStep(InteractionStep(0, InteractionType::PickUp, leverId_));
    AddStep(InteractionStep(0, InteractionType::Store, chestId_));
    AddStep(InteractionStep(0, InteractionType::PickUp, crateId_));
    AddStep(InteractionStep(0, InteractionType::Store, chestId_));
    AddStep(InteractionStep(0, InteractionType::PickUp, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Store, chestId_, false,
                            InteractionFailure::ContainerFull));
    AddStep(InteractionStep(0, InteractionType::Drop, lanternId_));
    AddStep(InteractionStep(0, InteractionType::Retrieve, chestId_, true,
                            InteractionFailure::None, false, leverId_));
    AddStep(InteractionStep(0, InteractionType::Drop, leverId_));
    AddStep(InteractionStep(0, InteractionType::Retrieve, chestId_, true,
                            InteractionFailure::None, false, crateId_));
    AddStep(InteractionStep(0, InteractionType::Drop, crateId_));
    AddStep(InteractionStep(0, InteractionType::Retrieve, chestId_, false,
                            InteractionFailure::ContainerEmpty));
}

void WorldSandbox::SetupCollisionAndIndex()
{
    actors_[0].position = {0.0f, 0.0f, 0.0f};
    actors_[1].position = {1.5f, 0.0f, -0.2f};

    crateId_ = world_.Add(WorldObjectKind::Crate, {0.0f, 0.0f, -0.8f},
                          0.0f, ObjectTag::Interactable | ObjectTag::Pushable);
    barrelId_ = world_.Add(WorldObjectKind::Barrel, {0.3f, 0.0f, -0.8f},
                           0.0f, ObjectTag::Interactable | ObjectTag::Pushable);
    dummyId_ = world_.Add(WorldObjectKind::TrainingDummy, {0.0f, 0.0f, -1.6f},
                          0.0f, ObjectTag::Interactable | ObjectTag::Pushable);
    crate2Id_ = world_.Add(WorldObjectKind::Crate, {1.5f, 0.0f, -0.8f},
                           0.0f, ObjectTag::Interactable | ObjectTag::Pushable);

    WorldObject* crate = world_.Find(crateId_);
    if (crate != nullptr) {
        crate->localBounds = {{-0.25f, 0.0f, -0.25f}, {0.25f, 0.5f, 0.25f}};
    }
    WorldObject* barrel = world_.Find(barrelId_);
    if (barrel != nullptr) {
        barrel->localBounds = {{-0.22f, 0.0f, -0.22f}, {0.22f, 0.5f, 0.22f}};
    }
    WorldObject* dummy = world_.Find(dummyId_);
    if (dummy != nullptr) {
        dummy->localBounds = {{-0.18f, 0.0f, -0.18f}, {0.18f, 0.8f, 0.18f}};
    }
    WorldObject* crate2 = world_.Find(crate2Id_);
    if (crate2 != nullptr) {
        crate2->localBounds = {{-0.25f, 0.0f, -0.25f}, {0.25f, 0.5f, 0.25f}};
    }

    // Static wall behind the second crate, reachable by actor B.
    staticWorld_.AddBox({1.5f, 0.5f, -1.3f}, {0.8f, 1.0f, 0.3f});

    // Overlapping crate/barrel pair resolves first.
    AddStep(OverlapStep(1));
    // Actor A pushes the crate into the dummy: five free steps, then blocked.
    AddStep(InteractionStep(0, InteractionType::Push, crateId_, true,
                            InteractionFailure::None, false));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_, true,
                            InteractionFailure::None, false));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_, true,
                            InteractionFailure::None, false));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_, true,
                            InteractionFailure::None, false));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_, true,
                            InteractionFailure::None, false));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_, true,
                            InteractionFailure::None, true));
    AddStep(InteractionStep(0, InteractionType::Push, crateId_, true,
                            InteractionFailure::None, true));
    // Actor B pushes the second crate into the static wall.
    AddStep(InteractionStep(1, InteractionType::Push, crate2Id_, true,
                            InteractionFailure::None, false));
    AddStep(InteractionStep(1, InteractionType::Push, crate2Id_, true,
                            InteractionFailure::None, true));
    // Broad-phase queries over the final layout.
    AddStep(SpatialStep({-1.0f, 0.0f, -2.2f}, {2.0f, 1.0f, 0.2f}, 4));
    AddStep(SpatialStep({-0.3f, 0.0f, -1.9f}, {0.3f, 1.0f, -1.5f}, 1));
}

void WorldSandbox::AddStep(const WorldScriptStep& step)
{
    if (scriptCount_ < script_.size()) {
        script_[scriptCount_] = step;
        ++scriptCount_;
    }
}

void WorldSandbox::StepOnce()
{
    if (Finished()) {
        return;
    }

    const WorldScriptStep& step = script_[stepIndex_];
    WorldScriptStepResult result;
    result.kind = step.kind;
    result.actorIndex = step.actorIndex;
    bool passed = false;

    switch (step.kind) {
    case WorldStepKind::Interaction: {
        const std::uint8_t actorIndex = step.actorIndex < actors_.size() ? step.actorIndex : 0;
        Interactor& actor = actors_[actorIndex];
        const InteractionResult interaction =
            interactions_.Execute(step.request, world_, actor, kStepDelta, &staticWorld_);

        // Fixture-side wear: pushing an object wears it. No gameplay rule owns
        // durability yet; this validates that the field transitions measurably.
        if (interaction.success && step.request.type == InteractionType::Push) {
            WorldObject* target = world_.Find(step.request.target);
            if (target != nullptr) {
                target->ApplyDurability(-25.0f);
            }
        }

        result.type = interaction.type;
        result.target = interaction.target;
        result.success = interaction.success;
        result.failure = interaction.failure;
        result.blocked = interaction.blocked;
        passed = interaction.success == step.expectSuccess
            && interaction.failure == step.expectedFailure
            && interaction.blocked == step.expectBlocked;
        break;
    }
    case WorldStepKind::ResolveOverlaps: {
        result.value = static_cast<int>(ResolveObjectOverlaps(world_, &staticWorld_));
        world_.RebuildSpatialIndex();
        passed = result.value >= step.expectedValue;
        break;
    }
    case WorldStepKind::SpatialQuery: {
        const BoundingBox area{step.queryMin, step.queryMax};
        result.value = static_cast<int>(world_.QueryBounds(area, nullptr, 0));
        passed = result.value == step.expectedValue;
        break;
    }
    case WorldStepKind::Count:
        break;
    }

    result.passed = passed;
    AppendResult(result, passed);
    ++stepIndex_;
    RefreshSelection();
}

void WorldSandbox::RunAll()
{
    while (!Finished()) {
        StepOnce();
    }
}

void WorldSandbox::AppendResult(const WorldScriptStepResult& result, bool passed)
{
    if (report_.steps < report_.results.size()) {
        report_.results[report_.steps] = result;
    }
    ++report_.steps;
    if (passed) {
        ++report_.passed;
    } else {
        ++report_.failed;
    }
    report_.interactorPosition = actors_[0].position;
    report_.carrying = actors_[0].HasCarried();
    report_.carried = actors_[0].carried;
    report_.spatialEntries = world_.SpatialEntryCount();
}

void WorldSandbox::RefreshSelection()
{
    selection_ = SelectInteractionTarget(world_, actors_[0]);
    if (selection_.Valid()) {
        const WorldObject* object = world_.Find(selection_.id);
        prompt_ = object != nullptr ? BuildInteractionPrompt(*object, actors_[0])
                                    : InteractionPrompt{};
    } else {
        prompt_ = InteractionPrompt{};
    }
    report_.selection = selection_;
    report_.prompt = prompt_;
}

bool WorldSandbox::Finished() const
{
    return stepIndex_ >= scriptCount_;
}

std::size_t WorldSandbox::StepIndex() const
{
    return stepIndex_;
}

std::size_t WorldSandbox::StepCount() const
{
    return scriptCount_;
}

const WorldRegistry& WorldSandbox::World() const
{
    return world_;
}

const CollisionWorld& WorldSandbox::StaticWorld() const
{
    return staticWorld_;
}

const Interactor& WorldSandbox::Actor(std::uint8_t index) const
{
    return actors_[index < actors_.size() ? index : 0];
}

std::uint8_t WorldSandbox::ActorCount() const
{
    return static_cast<std::uint8_t>(actors_.size());
}

const InteractionSystem& WorldSandbox::Interactions() const
{
    return interactions_;
}

const WorldSandboxReport& WorldSandbox::Report() const
{
    return report_;
}

const WorldScriptStep& WorldSandbox::StepAt(std::size_t index) const
{
    return script_[index < scriptCount_ ? index : 0];
}

const InteractionTarget& WorldSandbox::Selection() const
{
    return selection_;
}

const InteractionPrompt& WorldSandbox::Prompt() const
{
    return prompt_;
}

void WorldSandbox::Draw(Vector3 sceneOffset) const
{
    rlPushMatrix();
    rlTranslatef(sceneOffset.x, sceneOffset.y, sceneOffset.z);

    // Static walls.
    for (std::size_t i = 0; i < staticWorld_.Count(); ++i) {
        const BoundingBox& bounds = staticWorld_.BoundsAt(i);
        const Vector3 size{bounds.max.x - bounds.min.x,
                           bounds.max.y - bounds.min.y,
                           bounds.max.z - bounds.min.z};
        const Vector3 center{(bounds.min.x + bounds.max.x) * 0.5f,
                             (bounds.min.y + bounds.max.y) * 0.5f,
                             (bounds.min.z + bounds.max.z) * 0.5f};
        DrawCubeV(center, size, Fade({96, 104, 118, 255}, 0.55f));
        DrawCubeWiresV(center, size, Fade({190, 200, 214, 255}, 0.45f));
    }

    for (std::size_t i = 0; i < world_.Count(); ++i) {
        const WorldObject& object = world_.At(i);
        if (object.IsStored()) {
            continue;
        }
        const BoundingBox bounds = object.WorldBounds();
        const Vector3 size = {bounds.max.x - bounds.min.x,
                              bounds.max.y - bounds.min.y,
                              bounds.max.z - bounds.min.z};
        const Vector3 center = {(bounds.min.x + bounds.max.x) * 0.5f,
                                (bounds.min.y + bounds.max.y) * 0.5f,
                                (bounds.min.z + bounds.max.z) * 0.5f};
        Color color = KindColor(object.kind);
        if (object.IsCarried()) {
            color = {150, 130, 90, 255};
        }
        DrawCubeV(center, size, color);
        DrawCubeWiresV(center, size, Fade({198, 162, 96, 255}, 0.55f));
        if (object.activationState == ObjectActivationState::Active) {
            DrawSphereEx({center.x, bounds.max.y + 0.08f, center.z},
                         0.035f, 5, 6, {224, 196, 110, 255});
        }
        if (object.contentCount > 0) {
            for (std::uint8_t c = 0; c < object.contentCount; ++c) {
                DrawSphereEx({center.x - 0.10f + static_cast<float>(c) * 0.07f,
                              bounds.max.y + 0.16f,
                              center.z},
                             0.022f, 4, 5, Fade({180, 210, 230, 255}, 0.85f));
            }
        }
        if (object.id == selection_.id) {
            DrawCircle3D({center.x, 0.01f, center.z}, 0.34f, {1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade({224, 196, 110, 255}, 0.85f));
        }
    }

    // Actors: a simple body capsule with a facing tick.
    for (std::uint8_t i = 0; i < actors_.size(); ++i) {
        const Interactor& actor = actors_[i];
        const Color color = i == 0 ? Color{92, 150, 215, 255} : Color{205, 120, 82, 255};
        DrawCylinderEx({actor.position.x, actor.position.y, actor.position.z},
                       {actor.position.x, actor.position.y + 1.55f, actor.position.z},
                       0.11f, 0.075f, 10, Fade(color, 0.85f));
        DrawSphereEx({actor.position.x, actor.position.y + 1.68f, actor.position.z},
                     0.10f, 6, 8, Fade(color, 0.9f));
        const Vector3 forward = actor.Forward();
        DrawLine3D({actor.position.x, actor.position.y + 1.2f, actor.position.z},
                   {actor.position.x + forward.x * 0.35f,
                    actor.position.y + 1.2f,
                    actor.position.z + forward.z * 0.35f},
                   color);
        if (actor.HasCarried()) {
            DrawSphereEx({actor.position.x, actor.position.y + 0.9f, actor.position.z},
                         0.10f, 5, 7, Fade({198, 162, 96, 255}, 0.8f));
        }
    }

    rlPopMatrix();
}
