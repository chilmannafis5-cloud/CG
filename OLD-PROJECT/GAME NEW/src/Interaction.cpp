#include "Interaction.hpp"

#include <cmath>
#include <cstdio>

#include "MathSmoothing.hpp"
#include "raymath.h"

namespace {

// Minimum horizontal separation kept by Approach.
constexpr float kApproachStopDistance = 0.60f;
// Push and carry tuning (meters per second / anchor offset).
constexpr float kPushSpeed = 1.4f;
constexpr float kCarryForward = 0.35f;
constexpr float kCarryHeight = 0.90f;
// Target selection grants a small margin beyond reach so an object that is
// exactly at the reach boundary still resolves.
constexpr float kTargetReachMargin = 0.20f;

float HorizontalDistance(Vector3 a, Vector3 b)
{
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

bool RequiresTag(InteractionType type, ObjectTag& outTag)
{
    switch (type) {
    case InteractionType::Inspect:
    case InteractionType::Approach:
    case InteractionType::Transfer:
        outTag = ObjectTag::Interactable;
        return true;
    case InteractionType::PickUp:
    case InteractionType::Carry:
    case InteractionType::Drop:
        outTag = ObjectTag::Carryable;
        return true;
    case InteractionType::Push:
        outTag = ObjectTag::Pushable;
        return true;
    case InteractionType::Use:
        outTag = ObjectTag::Usable;
        return true;
    case InteractionType::Activate:
        outTag = ObjectTag::Activatable;
        return true;
    case InteractionType::Store:
    case InteractionType::Retrieve:
        outTag = ObjectTag::Container;
        return true;
    case InteractionType::Count:
        break;
    }
    return false;
}

const char* InteractionVerb(InteractionType type)
{
    switch (type) {
    case InteractionType::Inspect: return "Inspect";
    case InteractionType::Approach: return "Approach";
    case InteractionType::PickUp: return "Pick Up";
    case InteractionType::Carry: return "Carry";
    case InteractionType::Drop: return "Drop";
    case InteractionType::Push: return "Push";
    case InteractionType::Use: return "Use";
    case InteractionType::Activate: return "Activate";
    case InteractionType::Store: return "Store";
    case InteractionType::Retrieve: return "Retrieve";
    case InteractionType::Transfer: return "Transfer";
    case InteractionType::Count: break;
    }
    return "Interact";
}

} // namespace

const char* InteractionTypeName(InteractionType type)
{
    switch (type) {
    case InteractionType::Inspect: return "Inspect";
    case InteractionType::Approach: return "Approach";
    case InteractionType::PickUp: return "Pick Up";
    case InteractionType::Carry: return "Carry";
    case InteractionType::Drop: return "Drop";
    case InteractionType::Push: return "Push";
    case InteractionType::Use: return "Use";
    case InteractionType::Activate: return "Activate";
    case InteractionType::Store: return "Store";
    case InteractionType::Retrieve: return "Retrieve";
    case InteractionType::Transfer: return "Transfer";
    case InteractionType::Count: break;
    }
    return "Unknown";
}

const char* InteractionFailureName(InteractionFailure failure)
{
    switch (failure) {
    case InteractionFailure::None: return "none";
    case InteractionFailure::NoTarget: return "no target";
    case InteractionFailure::OutOfReach: return "out of reach";
    case InteractionFailure::MissingCapability: return "missing capability";
    case InteractionFailure::Locked: return "locked";
    case InteractionFailure::AlreadyCarrying: return "already carrying";
    case InteractionFailure::NotCarrying: return "not carrying";
    case InteractionFailure::CarriedTarget: return "target is carried";
    case InteractionFailure::StoredTarget: return "target is stored";
    case InteractionFailure::Depleted: return "depleted";
    case InteractionFailure::ContainerFull: return "container full";
    case InteractionFailure::ContainerEmpty: return "container empty";
    case InteractionFailure::NotInContainer: return "not in container";
    case InteractionFailure::Unsupported: return "unsupported";
    case InteractionFailure::Count: break;
    }
    return "unknown";
}

bool Interactor::HasCarried() const
{
    return carried != kInvalidWorldObjectId;
}

Vector3 Interactor::Forward() const
{
    // Same convention as the character: yaw 0 faces -Z.
    return {-std::sin(yaw), 0.0f, -std::cos(yaw)};
}

Vector3 Interactor::CarryAnchor() const
{
    const Vector3 forward = Forward();
    return {position.x + forward.x * kCarryForward,
            position.y + kCarryHeight,
            position.z + forward.z * kCarryForward};
}

InteractionMask AvailableInteractions(const WorldObject& object, const Interactor& interactor)
{
    InteractionMask mask = 0;
    if (HasTag(object.tags, ObjectTag::Interactable)) {
        mask |= kInteractionBit(InteractionType::Inspect);
        mask |= kInteractionBit(InteractionType::Approach);
    }

    // Locked objects expose observation only, mirroring Execute's gate.
    if (HasTag(object.tags, ObjectTag::Locked)) {
        return mask;
    }

    const bool held = interactor.carried == object.id;
    if (HasTag(object.tags, ObjectTag::Carryable)) {
        if (held) {
            mask |= kInteractionBit(InteractionType::Carry);
            mask |= kInteractionBit(InteractionType::Drop);
        } else if (!interactor.HasCarried() && !object.IsCarried() && !object.IsStored()) {
            mask |= kInteractionBit(InteractionType::PickUp);
        }
    }
    if (HasTag(object.tags, ObjectTag::Pushable)
        && !interactor.HasCarried() && !object.IsCarried() && !object.IsStored()) {
        mask |= kInteractionBit(InteractionType::Push);
    }
    if (HasTag(object.tags, ObjectTag::Usable) && !object.IsBroken()) {
        mask |= kInteractionBit(InteractionType::Use);
    }
    if (HasTag(object.tags, ObjectTag::Activatable) && !object.IsBroken()) {
        mask |= kInteractionBit(InteractionType::Activate);
    }
    if (object.IsContainer()) {
        if (interactor.HasCarried() && object.CanStore()) {
            mask |= kInteractionBit(InteractionType::Store);
        }
        if (!interactor.HasCarried() && object.contentCount > 0) {
            mask |= kInteractionBit(InteractionType::Retrieve);
        }
    }
    if (HasTag(object.tags, ObjectTag::Interactable)
        && !object.IsCarried() && !object.IsStored()) {
        mask |= kInteractionBit(InteractionType::Transfer);
    }
    return mask;
}

InteractionTarget SelectInteractionTarget(const WorldRegistry& world,
                                          const Interactor& interactor,
                                          float maxAngleRadians)
{
    InteractionTarget best;
    const Vector3 forward = interactor.Forward();
    float bestScore = 0.0f;

    for (std::size_t i = 0; i < world.Count(); ++i) {
        const WorldObject& object = world.At(i);
        if (object.IsCarried() || object.IsStored()) {
            continue;
        }
        const Vector3 to{object.transform.position.x - interactor.position.x,
                         0.0f,
                         object.transform.position.z - interactor.position.z};
        const float distance = Vector3Length(to);
        if (distance > interactor.reach + kTargetReachMargin) {
            continue;
        }
        float angle = 0.0f;
        if (distance > math::kEpsilon) {
            const Vector3 direction = Vector3Scale(to, 1.0f / distance);
            angle = std::acos(math::Clamp(Vector3DotProduct(forward, direction), -1.0f, 1.0f));
        }
        if (angle > maxAngleRadians) {
            continue;
        }
        const InteractionMask available = AvailableInteractions(object, interactor);
        if (available == 0) {
            continue;
        }
        const float score = distance + angle * 0.5f;
        if (!best.Valid() || score < bestScore - 1.0e-5f
            || (std::fabs(score - bestScore) <= 1.0e-5f && object.id < best.id)) {
            best.id = object.id;
            best.distance = distance;
            best.angle = angle;
            best.available = available;
            bestScore = score;
        }
    }
    return best;
}

InteractionPrompt BuildInteractionPrompt(const WorldObject& object,
                                         const Interactor& interactor)
{
    InteractionPrompt prompt;
    prompt.target = object.id;
    prompt.available = AvailableInteractions(object, interactor);
    if (prompt.available == 0) {
        return prompt;
    }

    const InteractionType priority[] = {
        InteractionType::Drop,
        InteractionType::Retrieve,
        InteractionType::Store,
        InteractionType::Use,
        InteractionType::Activate,
        InteractionType::PickUp,
        InteractionType::Push,
        InteractionType::Inspect,
        InteractionType::Approach,
    };
    prompt.primary = InteractionType::Inspect;
    for (InteractionType type : priority) {
        if (MaskHas(prompt.available, type)) {
            prompt.primary = type;
            break;
        }
    }

    if (HasTag(object.tags, ObjectTag::Locked) && prompt.primary == InteractionType::Inspect) {
        std::snprintf(prompt.text, sizeof(prompt.text), "%s (locked)",
                      WorldObjectKindName(object.kind));
        return prompt;
    }
    if (object.IsBroken()) {
        std::snprintf(prompt.text, sizeof(prompt.text), "%s (broken)",
                      WorldObjectKindName(object.kind));
        return prompt;
    }
    std::snprintf(prompt.text, sizeof(prompt.text), "%s %s",
                  InteractionVerb(prompt.primary), WorldObjectKindName(object.kind));
    return prompt;
}

InteractionResult InteractionSystem::Execute(const InteractionRequest& request,
                                             WorldRegistry& world,
                                             Interactor& interactor,
                                             float deltaTime,
                                             const CollisionWorld* staticWorld)
{
    InteractionResult result;
    result.type = request.type;
    result.target = request.target;

    WorldObject* object = world.Find(request.target);
    if (object == nullptr) {
        result.failure = InteractionFailure::NoTarget;
        AppendEvent(result);
        return result;
    }

    // Locked objects refuse any state-changing interaction.
    if (HasTag(object->tags, ObjectTag::Locked)
        && request.type != InteractionType::Inspect
        && request.type != InteractionType::Approach) {
        result.failure = InteractionFailure::Locked;
        AppendEvent(result);
        return result;
    }

    ObjectTag requiredTag = ObjectTag::Interactable;
    RequiresTag(request.type, requiredTag);
    if (!HasTag(object->tags, requiredTag)) {
        result.failure = InteractionFailure::MissingCapability;
        AppendEvent(result);
        return result;
    }

    const bool operatesOnCarried =
        request.type == InteractionType::Carry || request.type == InteractionType::Drop;
    // Approach exists to close distance, so it is exempt from the reach gate.
    if (!operatesOnCarried
        && request.type != InteractionType::Approach
        && HorizontalDistance(interactor.position, object->transform.position) > interactor.reach) {
        result.failure = InteractionFailure::OutOfReach;
        AppendEvent(result);
        return result;
    }

    const float dt = math::Clamp(deltaTime, 0.0f, 0.05f);

    switch (request.type) {
    case InteractionType::Inspect:
        object->interactionState = ObjectInteractionState::Focused;
        result.success = true;
        break;

    case InteractionType::Approach: {
        const Vector3 delta{object->transform.position.x - interactor.position.x,
                            0.0f,
                            object->transform.position.z - interactor.position.z};
        const float distance = Vector3Length(delta);
        if (distance > kApproachStopDistance) {
            const float step = math::Min(interactor.walkSpeed * dt, distance - kApproachStopDistance);
            const Vector3 move = Vector3Scale(Vector3Normalize(delta), math::Max(step, 0.0f));
            interactor.position = Vector3Add(interactor.position, move);
            result.positionDelta = move;
        }
        result.success = true;
        break;
    }

    case InteractionType::PickUp:
        if (interactor.HasCarried()) {
            result.failure = InteractionFailure::AlreadyCarrying;
            break;
        }
        if (object->IsCarried()) {
            result.failure = InteractionFailure::CarriedTarget;
            break;
        }
        if (object->IsStored()) {
            result.failure = InteractionFailure::StoredTarget;
            break;
        }
        interactor.carried = object->id;
        object->interactionState = ObjectInteractionState::Carried;
        object->ownerId = interactor.id;
        result.carryChange = 1;
        result.success = true;
        break;

    case InteractionType::Carry: {
        if (!interactor.HasCarried()) {
            result.failure = InteractionFailure::NotCarrying;
            break;
        }
        if (object->id != interactor.carried) {
            result.failure = InteractionFailure::CarriedTarget;
            break;
        }
        const Vector3 anchor = interactor.CarryAnchor();
        result.positionDelta = Vector3Subtract(anchor, object->transform.position);
        object->transform.position = anchor;
        result.success = true;
        break;
    }

    case InteractionType::Drop: {
        if (!interactor.HasCarried()) {
            result.failure = InteractionFailure::NotCarrying;
            break;
        }
        if (object->id != interactor.carried) {
            result.failure = InteractionFailure::CarriedTarget;
            break;
        }
        const Vector3 anchor = interactor.CarryAnchor();
        result.positionDelta = Vector3Subtract(anchor, object->transform.position);
        object->transform.position = {anchor.x, interactor.position.y, anchor.z};
        object->interactionState = ObjectInteractionState::Idle;
        object->ownerId = 0;
        interactor.carried = kInvalidWorldObjectId;
        result.carryChange = -1;
        result.success = true;
        break;
    }

    case InteractionType::Push: {
        if (interactor.HasCarried()) {
            result.failure = InteractionFailure::AlreadyCarrying;
            break;
        }
        if (object->IsCarried()) {
            result.failure = InteractionFailure::CarriedTarget;
            break;
        }
        if (object->IsStored()) {
            result.failure = InteractionFailure::StoredTarget;
            break;
        }
        const WorldMoveResult move = MoveObjectWithCollision(
            world, object->id, Vector3Scale(interactor.Forward(), kPushSpeed * dt), staticWorld);
        result.positionDelta = move.applied;
        result.blocked = move.Blocked();
        result.success = true;
        break;
    }

    case InteractionType::Use:
    case InteractionType::Activate: {
        if (object->IsBroken()) {
            result.failure = InteractionFailure::Depleted;
            break;
        }
        const bool wasActive = object->activationState == ObjectActivationState::Active;
        const bool toggle = request.type == InteractionType::Use;
        object->activationState = (toggle ? !wasActive : true)
            ? ObjectActivationState::Active
            : ObjectActivationState::Inactive;
        object->interactionState = ObjectInteractionState::InUse;
        result.activationChange = (object->activationState == ObjectActivationState::Active)
            ? (wasActive ? 0 : 1)
            : -1;
        result.success = true;
        break;
    }

    case InteractionType::Store: {
        if (!interactor.HasCarried()) {
            result.failure = InteractionFailure::NotCarrying;
            break;
        }
        if (!object->CanStore()) {
            result.failure = InteractionFailure::ContainerFull;
            break;
        }
        const WorldObjectId itemId = request.payload == kInvalidWorldObjectId
            ? interactor.carried
            : request.payload;
        if (itemId != interactor.carried) {
            result.failure = InteractionFailure::NotCarrying;
            break;
        }
        WorldObject* item = world.Find(itemId);
        if (item == nullptr) {
            result.failure = InteractionFailure::NoTarget;
            break;
        }
        if (!object->AddContent(itemId)) {
            result.failure = InteractionFailure::ContainerFull;
            break;
        }
        item->interactionState = ObjectInteractionState::Stored;
        item->ownerId = object->id;
        item->transform.position = object->transform.position;
        interactor.carried = kInvalidWorldObjectId;
        result.carryChange = -1;
        result.containerChange = 1;
        result.success = true;
        break;
    }

    case InteractionType::Retrieve: {
        if (interactor.HasCarried()) {
            result.failure = InteractionFailure::AlreadyCarrying;
            break;
        }
        if (object->contentCount == 0) {
            result.failure = InteractionFailure::ContainerEmpty;
            break;
        }
        const WorldObjectId itemId = request.payload == kInvalidWorldObjectId
            ? object->contents[0]
            : request.payload;
        if (!object->HasContent(itemId)) {
            result.failure = InteractionFailure::NotInContainer;
            break;
        }
        WorldObject* item = world.Find(itemId);
        if (item == nullptr) {
            result.failure = InteractionFailure::NoTarget;
            break;
        }
        object->RemoveContent(itemId);
        item->interactionState = ObjectInteractionState::Carried;
        item->ownerId = interactor.id;
        item->transform.position = interactor.CarryAnchor();
        interactor.carried = itemId;
        result.carryChange = 1;
        result.containerChange = -1;
        result.success = true;
        break;
    }

    case InteractionType::Transfer: {
        if (object->IsCarried()) {
            result.failure = InteractionFailure::CarriedTarget;
            break;
        }
        if (object->IsStored()) {
            result.failure = InteractionFailure::StoredTarget;
            break;
        }
        const std::uint32_t previousOwner = object->ownerId;
        object->ownerId = request.recipient;
        if (request.recipient != previousOwner) {
            result.ownershipChange = request.recipient == 0 ? -1 : 1;
        }
        result.success = true;
        break;
    }

    case InteractionType::Count:
        result.failure = InteractionFailure::Unsupported;
        break;
    }

    // Any successful request may have moved or re-linked objects; refresh the
    // broad phase so later queries see the committed state.
    if (result.success) {
        world.RebuildSpatialIndex();
    }
    AppendEvent(result);
    return result;
}

void InteractionSystem::AppendEvent(const InteractionResult& result)
{
    log_[logHead_] = {result.type, result.target, result.success, result.failure, result.positionDelta};
    logHead_ = (logHead_ + 1) % log_.size();
    if (logCount_ < log_.size()) {
        ++logCount_;
    }
}

std::size_t InteractionSystem::LogCount() const
{
    return logCount_;
}

const InteractionEvent& InteractionSystem::LogAt(std::size_t index) const
{
    const std::size_t oldest = (logHead_ + log_.size() - logCount_) % log_.size();
    return log_[index < logCount_ ? (oldest + index) % log_.size() : oldest];
}

void InteractionSystem::ClearLog()
{
    logCount_ = 0;
    logHead_ = 0;
}
