#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "raylib.h"

class CollisionWorld;

// ---------------------------------------------------------------------------
// World Object Framework (ENGGINE)
// ---------------------------------------------------------------------------
//
// Engine-level representation of anything that can exist in a world and be
// interacted with. It is deliberately generic: no game rules, no rendering,
// no input. A game registers objects, queries their state, and drives them
// through the interaction layer.
//
// Concepts supported (only what the architecture needs to be validated):
//   transform      - position, yaw, scale (Character Space convention: the
//                    forward axis is -Z rotated by yaw, matching the character).
//   collision      - a local axis-aligned bounding box plus a world AABB
//                    helper (yaw is ignored in v1; documented approximation).
//   ownership      - owner id (0 = world); carried objects are owned by the
//                    carrying interactor, stored objects by their container.
//   durability     - current/max durability with a broken state.
//   material       - coarse material vocabulary for presentation and tools.
//   interaction    - Idle/Focused/InUse/Carried/Stored state.
//   activation     - Inactive/Active state.
//   tags           - capability bit flags (interactable, carryable, ...).
//   metadata       - fixed-capacity typed key/value map for project
//                    extensions (int, float, bool, string, object id).
//   contents       - fixed-capacity container holding object ids.
//
// Determinism: storage is a fixed-capacity array; ids are monotonic and
// lookup is a linear scan. There is no hash-map iteration order, no heap
// allocation, and no pointer-identity dependence.

using WorldObjectId = std::uint32_t;
inline constexpr WorldObjectId kInvalidWorldObjectId = 0;

inline constexpr std::size_t kMaxWorldObjects = 256;
inline constexpr std::size_t kMetadataCapacity = 8;
inline constexpr std::size_t kMetadataKeyLength = 24;
inline constexpr std::size_t kMetadataStringLength = 32;
inline constexpr std::size_t kContainerCapacity = 4;

// Uniform XZ grid cell used by the registry's broad-phase index.
inline constexpr float kWorldSpatialCellSize = 2.0f;
// An object's AABB is indexed into every cell it overlaps. Normal world
// objects are much smaller than a cell; the cap keeps storage fixed when a
// project registers something larger (the center cell is then used alone,
// documented in RebuildSpatialIndex).
inline constexpr std::size_t kMaxSpatialCellsPerObject = 4;

enum class WorldObjectKind : std::uint8_t {
    Generic = 0,
    Crate,
    Lantern,
    Lever,
    TrainingDummy,
    Chest,
    Barrel,
    Count
};

const char* WorldObjectKindName(WorldObjectKind kind);

enum class ObjectMaterial : std::uint8_t {
    Cloth = 0,
    Wood,
    Stone,
    Metal,
    Jade,
    Count
};

const char* ObjectMaterialName(ObjectMaterial material);

// Capability and classification flags. Interactions require tags rather than
// object kinds, so new object types work with the existing interaction layer.
enum class ObjectTag : std::uint32_t {
    None = 0,
    Interactable = 1u << 0,
    Carryable = 1u << 1,
    Pushable = 1u << 2,
    Usable = 1u << 3,
    Activatable = 1u << 4,
    Locked = 1u << 5,
    Container = 1u << 6,
};

inline constexpr std::uint32_t kObjectTagMask(ObjectTag tag)
{
    return static_cast<std::uint32_t>(tag);
}

using ObjectTags = std::uint32_t;

inline ObjectTags operator|(ObjectTag a, ObjectTag b)
{
    return kObjectTagMask(a) | kObjectTagMask(b);
}

inline ObjectTags operator|(ObjectTags a, ObjectTag b)
{
    return a | kObjectTagMask(b);
}

inline bool HasTag(ObjectTags tags, ObjectTag tag)
{
    return (tags & kObjectTagMask(tag)) != 0;
}

// Human-readable tag list for tools and reports ("Interactable|Carryable").
const char* DescribeTags(ObjectTags tags);

enum class ObjectInteractionState : std::uint8_t {
    Idle = 0,
    Focused,
    InUse,
    Carried,
    Stored,
    Count
};

const char* ObjectInteractionStateName(ObjectInteractionState state);

enum class ObjectActivationState : std::uint8_t {
    Inactive = 0,
    Active,
    Count
};

const char* ObjectActivationStateName(ObjectActivationState state);

// Typed metadata. The payload is a trivially copyable union so entries stay
// fixed-size and the whole map remains allocation-free.
enum class MetadataType : std::uint8_t {
    Int = 0,
    Float,
    Bool,
    String,
    ObjectId,
    Count
};

const char* MetadataTypeName(MetadataType type);

union MetadataPayload {
    int intValue;
    float floatValue;
    bool boolValue;
    WorldObjectId idValue;
    char stringValue[kMetadataStringLength];

    MetadataPayload() : intValue(0) {}
};

struct MetadataEntry {
    char key[kMetadataKeyLength] = "";
    MetadataType type = MetadataType::Int;
    MetadataPayload value{};
};

// Fixed-capacity typed key/value map. Project-specific systems extend objects
// here instead of growing this engine struct.
struct ObjectMetadata {
    std::array<MetadataEntry, kMetadataCapacity> entries{};
    std::uint8_t count = 0;

    // Compatibility layer: Set/Get with int predate typed metadata and keep
    // their meaning (Int entries; Get also widens Bool/Float/ObjectId).
    bool Set(const char* key, int value);
    bool SetFloat(const char* key, float value);
    bool SetBool(const char* key, bool value);
    bool SetString(const char* key, const char* value);
    bool SetId(const char* key, WorldObjectId value);

    int Get(const char* key, int fallback = 0) const;
    float GetFloat(const char* key, float fallback = 0.0f) const;
    bool GetBool(const char* key, bool fallback = false) const;
    const char* GetString(const char* key, const char* fallback = "") const;
    WorldObjectId GetId(const char* key, WorldObjectId fallback = kInvalidWorldObjectId) const;

    bool Remove(const char* key);
    bool Has(const char* key) const;
    MetadataType TypeOf(const char* key, MetadataType fallback = MetadataType::Int) const;

    // Writes "key=value" for reports. Returns false when the key is absent.
    bool Format(const char* key, char* out, std::size_t capacity) const;
};

// Writes one entry's value in report form ("12", "1.50", "true", "\"oak\"",
// "id:3"). Exposed so tools can print the map in registration order.
void FormatMetadataValue(const MetadataEntry& entry, char* out, std::size_t capacity);

struct ObjectTransform {
    Vector3 position{};
    float yaw = 0.0f;
    Vector3 scale{1.0f, 1.0f, 1.0f};

    Vector3 Forward() const;
    Vector3 Right() const;
};

// One engine-level world entity.
struct WorldObject {
    WorldObjectId id = kInvalidWorldObjectId;
    WorldObjectKind kind = WorldObjectKind::Generic;
    ObjectTransform transform{};
    BoundingBox localBounds{{-0.25f, 0.0f, -0.25f}, {0.25f, 0.5f, 0.25f}};
    ObjectMaterial material = ObjectMaterial::Wood;
    ObjectTags tags = kObjectTagMask(ObjectTag::Interactable);
    ObjectInteractionState interactionState = ObjectInteractionState::Idle;
    ObjectActivationState activationState = ObjectActivationState::Inactive;
    std::uint32_t ownerId = 0;
    float durability = 100.0f;
    float maxDurability = 100.0f;
    ObjectMetadata metadata{};

    std::array<WorldObjectId, kContainerCapacity> contents{};
    std::uint8_t contentCount = 0;
    std::uint8_t containerCapacity = static_cast<std::uint8_t>(kContainerCapacity);

    bool IsBroken() const;
    bool IsCarried() const;
    bool IsStored() const;
    bool IsContainer() const;
    bool CanStore() const;
    bool AddContent(WorldObjectId id);
    bool RemoveContent(WorldObjectId id);
    bool HasContent(WorldObjectId id) const;
    void ApplyDurability(float delta);
    BoundingBox WorldBounds() const;
};

// Broad-phase entry: one object may occupy several grid cells. Entries are
// sorted by (cellX, cellZ, object id), so queries and reports are stable.
struct WorldSpatialEntry {
    int cellX = 0;
    int cellZ = 0;
    WorldObjectId id = kInvalidWorldObjectId;
};

// Owns world objects in fixed, stable storage. Ids are monotonic and never
// reused, so a stale id resolves to nullptr instead of a different object.
//
// The spatial index is a cached broad phase, not part of the object contract:
// it reflects positions at the last RebuildSpatialIndex() call. The interaction
// system rebuilds it after every mutation it performs; tools that move objects
// directly must rebuild before querying.
class WorldRegistry {
public:
    WorldObjectId Add(WorldObjectKind kind,
                      Vector3 position,
                      float yaw = 0.0f,
                      ObjectTags tags = kObjectTagMask(ObjectTag::Interactable));

    WorldObject* Find(WorldObjectId id);
    const WorldObject* Find(WorldObjectId id) const;

    bool Remove(WorldObjectId id);
    void Clear();

    std::size_t Count() const;
    const WorldObject& At(std::size_t index) const;
    WorldObject& At(std::size_t index);

    void RebuildSpatialIndex();
    bool SpatialIndexReady() const;
    std::size_t SpatialEntryCount() const;

    // Returns the ids whose indexed AABB may overlap the area, filtered by an
    // exact world-bounds intersection. Deterministic order (id ascending within
    // the sorted cell walk, duplicates removed). `outIds` may be null to count.
    std::size_t QueryBounds(const BoundingBox& area,
                            WorldObjectId* outIds,
                            std::size_t capacity) const;

private:
    std::array<WorldObject, kMaxWorldObjects> objects_{};
    std::size_t count_ = 0;
    WorldObjectId nextId_ = 1;

    std::array<WorldSpatialEntry, kMaxWorldObjects * kMaxSpatialCellsPerObject> spatial_{};
    std::size_t spatialCount_ = 0;
    bool spatialReady_ = false;
};

// --- Collision helpers ------------------------------------------------------
//
// World-object collision is AABB-only (yaw is ignored, matching WorldBounds)
// and resolves axis by axis in X, Z, then Y order. It is an engineering
// foundation: enough to keep pushed objects out of each other and out of the
// static world, not a full rigid-body simulation.

struct WorldMoveResult {
    Vector3 position{};
    Vector3 applied{};
    bool blockedX = false;
    bool blockedY = false;
    bool blockedZ = false;

    bool Blocked() const { return blockedX || blockedY || blockedZ; }
};

// Moves one object by delta while sliding against the other objects' world
// AABBs and, when supplied, the static collision world. The object's own
// interaction state is respected: carried and stored objects are not collided
// (they follow their holder/container). The caller keeps the object's
// transform in sync with the returned position.
WorldMoveResult MoveObjectWithCollision(WorldRegistry& world,
                                        WorldObjectId id,
                                        Vector3 delta,
                                        const CollisionWorld* staticWorld = nullptr);

// Pushes overlapping object pairs apart along their minimum-penetration axis
// (the higher index moves; if that pushes it into the static world, the lower
// index moves instead). Carried/stored objects are skipped. Returns the number
// of pairs resolved; call RebuildSpatialIndex afterwards if the index is used.
std::size_t ResolveObjectOverlaps(WorldRegistry& world,
                                 const CollisionWorld* staticWorld = nullptr,
                                 int maxIterations = 4);
