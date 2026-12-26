#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "WorldObject.hpp"

// ---------------------------------------------------------------------------
// Interaction Framework (ENGGINE)
// ---------------------------------------------------------------------------
//
// Reusable engine system for character-to-world-object interactions. It owns
// no gameplay rules: an interaction is a typed request resolved against a
// WorldRegistry and an Interactor, producing a deterministic result and an
// event-log entry that tools and automation can measure.
//
// Capability contract (an interaction requires a tag, not an object kind):
//   Inspect  -> Interactable
//   Approach -> Interactable
//   PickUp   -> Carryable
//   Carry    -> Carryable (interactor must already carry it)
//   Drop     -> Carryable (interactor must already carry it)
//   Push     -> Pushable
//   Use      -> Usable
//   Activate -> Activatable
//   Store    -> Container (target), interactor must carry the payload
//   Retrieve -> Container (target)
//   Transfer -> Interactable (target), recipient id in the request
//
// Reach: horizontal distance between the interactor and the object position
// must be within Interactor::reach, except Carry/Drop which operate on the
// already-carried object and Approach, which exists to close distance.
//
// Targeting: SelectInteractionTarget chooses the best object in front of an
// interactor, AvailableInteractions reports what the object supports right
// now, and BuildInteractionPrompt turns that into one short human-readable
// line. Nothing here reads input, camera, or gameplay state.

enum class InteractionType : std::uint8_t {
    Inspect = 0,
    Approach,
    PickUp,
    Carry,
    Drop,
    Push,
    Use,
    Activate,
    Store,
    Retrieve,
    Transfer,
    Count
};

const char* InteractionTypeName(InteractionType type);

// The engine-level actor of interactions. A game fills it from its player or
// NPC state; the interaction system never reads input or camera data.
inline constexpr std::uint32_t kDefaultInteractorId = 1;

struct Interactor {
    std::uint32_t id = kDefaultInteractorId;
    Vector3 position{};
    float yaw = 0.0f;
    float reach = 1.2f;
    float walkSpeed = 3.0f;
    WorldObjectId carried = kInvalidWorldObjectId;

    bool HasCarried() const;
    Vector3 Forward() const;
    Vector3 CarryAnchor() const;
};

enum class InteractionFailure : std::uint8_t {
    None = 0,
    NoTarget,
    OutOfReach,
    MissingCapability,
    Locked,
    AlreadyCarrying,
    NotCarrying,
    CarriedTarget,
    StoredTarget,
    Depleted,
    ContainerFull,
    ContainerEmpty,
    NotInContainer,
    Unsupported,
    Count
};

const char* InteractionFailureName(InteractionFailure failure);

struct InteractionRequest {
    InteractionType type = InteractionType::Inspect;
    WorldObjectId target = kInvalidWorldObjectId;
    // Store: item to put into the container (invalid = the carried object).
    // Retrieve: item to take out (invalid = the first stored item).
    WorldObjectId payload = kInvalidWorldObjectId;
    // Transfer: new owner id (0 = world).
    std::uint32_t recipient = 0;
};

// Measurable outcome of one interaction: success, failure reason, and the
// state deltas it produced.
struct InteractionResult {
    bool success = false;
    InteractionType type = InteractionType::Inspect;
    WorldObjectId target = kInvalidWorldObjectId;
    InteractionFailure failure = InteractionFailure::None;
    Vector3 positionDelta{};
    int activationChange = 0;
    int carryChange = 0;
    int containerChange = 0;
    int ownershipChange = 0;
    float durabilityChange = 0.0f;
    bool blocked = false;
};

struct InteractionEvent {
    InteractionType type = InteractionType::Inspect;
    WorldObjectId target = kInvalidWorldObjectId;
    bool success = false;
    InteractionFailure failure = InteractionFailure::None;
    Vector3 positionDelta{};
};

// Bit mask of InteractionType values the object supports for this interactor
// right now (tags, lock, carried/stored state, container contents, durability).
using InteractionMask = std::uint32_t;

inline constexpr InteractionMask kInteractionBit(InteractionType type)
{
    return 1u << static_cast<std::uint32_t>(type);
}

inline bool MaskHas(InteractionMask mask, InteractionType type)
{
    return (mask & kInteractionBit(type)) != 0;
}

InteractionMask AvailableInteractions(const WorldObject& object, const Interactor& interactor);

// Best target in front of the interactor: within reach (plus a small margin)
// and inside the aim cone. Score is distance plus a half-weight of the angle
// in metres; ties break toward the lower id. Returns an invalid id when none.
struct InteractionTarget {
    WorldObjectId id = kInvalidWorldObjectId;
    float distance = 0.0f;
    float angle = 0.0f; // radians from the interactor's forward direction
    InteractionMask available = 0;

    bool Valid() const { return id != kInvalidWorldObjectId; }
};

InteractionTarget SelectInteractionTarget(const WorldRegistry& world,
                                          const Interactor& interactor,
                                          float maxAngleRadians = 0.85f);

// One-line prompt for the highest-priority available interaction.
struct InteractionPrompt {
    WorldObjectId target = kInvalidWorldObjectId;
    InteractionType primary = InteractionType::Inspect;
    InteractionMask available = 0;
    char text[96] = "";

    bool Valid() const { return target != kInvalidWorldObjectId; }
};

InteractionPrompt BuildInteractionPrompt(const WorldObject& object,
                                         const Interactor& interactor);

// Executes requests and keeps a bounded, allocation-free event log.
class InteractionSystem {
public:
    static constexpr std::size_t kLogCapacity = 128;

    InteractionResult Execute(const InteractionRequest& request,
                              WorldRegistry& world,
                              Interactor& interactor,
                              float deltaTime,
                              const CollisionWorld* staticWorld = nullptr);

    std::size_t LogCount() const;
    const InteractionEvent& LogAt(std::size_t index) const; // 0 = oldest retained
    void ClearLog();

private:
    void AppendEvent(const InteractionResult& result);

    std::array<InteractionEvent, kLogCapacity> log_{};
    std::size_t logCount_ = 0;
    std::size_t logHead_ = 0;
};
