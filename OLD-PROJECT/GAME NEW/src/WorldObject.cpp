#include "WorldObject.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "CollisionWorld.hpp"
#include "MathSmoothing.hpp"
#include "raymath.h"

namespace {

constexpr float kCollisionSkin = 1.0e-4f;

bool BoundsOverlap(const BoundingBox& a, const BoundingBox& b)
{
    return a.min.x < b.max.x - kCollisionSkin && a.max.x > b.min.x + kCollisionSkin
        && a.min.y < b.max.y - kCollisionSkin && a.max.y > b.min.y + kCollisionSkin
        && a.min.z < b.max.z - kCollisionSkin && a.max.z > b.min.z + kCollisionSkin;
}

// Smallest translation that separates two overlapping AABBs.
Vector3 MinimumSeparation(const BoundingBox& moving, const BoundingBox& fixed)
{
    const float pushPositiveX = fixed.max.x - moving.min.x;
    const float pushNegativeX = fixed.min.x - moving.max.x;
    const float pushPositiveY = fixed.max.y - moving.min.y;
    const float pushNegativeY = fixed.min.y - moving.max.y;
    const float pushPositiveZ = fixed.max.z - moving.min.z;
    const float pushNegativeZ = fixed.min.z - moving.max.z;

    const float x = std::fabs(pushPositiveX) < std::fabs(pushNegativeX) ? pushPositiveX : pushNegativeX;
    const float y = std::fabs(pushPositiveY) < std::fabs(pushNegativeY) ? pushPositiveY : pushNegativeY;
    const float z = std::fabs(pushPositiveZ) < std::fabs(pushNegativeZ) ? pushPositiveZ : pushNegativeZ;

    const float ax = std::fabs(x);
    const float ay = std::fabs(y);
    const float az = std::fabs(z);
    if (ax <= ay && ax <= az) {
        return {x, 0.0f, 0.0f};
    }
    if (az <= ay) {
        return {0.0f, 0.0f, z};
    }
    return {0.0f, y, 0.0f};
}

BoundingBox OffsetBounds(const BoundingBox& bounds, Vector3 offset)
{
    return {{bounds.min.x + offset.x, bounds.min.y + offset.y, bounds.min.z + offset.z},
            {bounds.max.x + offset.x, bounds.max.y + offset.y, bounds.max.z + offset.z}};
}

// Clamps one axis of a translation so the moving box stops just before an
// obstacle. Only axes already overlapping on the other two axes contribute.
float ClipAxis(float delta,
               float movingMin,
               float movingMax,
               float fixedMin,
               float fixedMax,
               bool& blocked)
{
    if (delta > 0.0f) {
        if (movingMin >= fixedMax - kCollisionSkin) {
            return delta;
        }
        const float allowed = fixedMin - movingMax - kCollisionSkin;
        if (allowed < delta) {
            blocked = true;
            return math::Max(allowed, 0.0f);
        }
    } else if (delta < 0.0f) {
        if (movingMax <= fixedMin + kCollisionSkin) {
            return delta;
        }
        const float allowed = fixedMax - movingMin + kCollisionSkin;
        if (allowed > delta) {
            blocked = true;
            return math::Min(allowed, 0.0f);
        }
    }
    return delta;
}

bool SameMetadataKey(const MetadataEntry& entry, const char* key)
{
    return key != nullptr && std::strncmp(entry.key, key, kMetadataKeyLength - 1) == 0;
}

const MetadataEntry* FindEntry(const ObjectMetadata& metadata, const char* key)
{
    for (std::uint8_t i = 0; i < metadata.count; ++i) {
        if (SameMetadataKey(metadata.entries[i], key)) {
            return &metadata.entries[i];
        }
    }
    return nullptr;
}

MetadataEntry* AcquireWritableEntry(ObjectMetadata& metadata, const char* key)
{
    if (key == nullptr || key[0] == '\0') {
        return nullptr;
    }
    for (std::uint8_t i = 0; i < metadata.count; ++i) {
        if (SameMetadataKey(metadata.entries[i], key)) {
            return &metadata.entries[i];
        }
    }
    if (metadata.count >= metadata.entries.size()) {
        return nullptr;
    }
    MetadataEntry& entry = metadata.entries[metadata.count];
    std::snprintf(entry.key, sizeof(entry.key), "%s", key);
    ++metadata.count;
    return &entry;
}

} // namespace
const char* WorldObjectKindName(WorldObjectKind kind)
{
    switch (kind) {
    case WorldObjectKind::Generic: return "Generic";
    case WorldObjectKind::Crate: return "Crate";
    case WorldObjectKind::Lantern: return "Lantern";
    case WorldObjectKind::Lever: return "Lever";
    case WorldObjectKind::TrainingDummy: return "Training Dummy";
    case WorldObjectKind::Chest: return "Chest";
    case WorldObjectKind::Barrel: return "Barrel";
    case WorldObjectKind::Count: break;
    }
    return "Unknown";
}

const char* ObjectMaterialName(ObjectMaterial material)
{
    switch (material) {
    case ObjectMaterial::Cloth: return "Cloth";
    case ObjectMaterial::Wood: return "Wood";
    case ObjectMaterial::Stone: return "Stone";
    case ObjectMaterial::Metal: return "Metal";
    case ObjectMaterial::Jade: return "Jade";
    case ObjectMaterial::Count: break;
    }
    return "Unknown";
}

const char* DescribeTags(ObjectTags tags)
{
    // Rotating static buffers so several calls can appear in one expression.
    static char buffers[4][128];
    static int cursor = 0;
    char* out = buffers[cursor++ % 4];
    out[0] = '\0';

    struct TagName {
        ObjectTag tag;
        const char* name;
    };
    static const TagName names[] = {
        {ObjectTag::Interactable, "Interactable"},
        {ObjectTag::Carryable, "Carryable"},
        {ObjectTag::Pushable, "Pushable"},
        {ObjectTag::Usable, "Usable"},
        {ObjectTag::Activatable, "Activatable"},
        {ObjectTag::Locked, "Locked"},
        {ObjectTag::Container, "Container"},
    };
    for (const TagName& entry : names) {
        if (!HasTag(tags, entry.tag)) {
            continue;
        }
        if (out[0] != '\0') {
            std::strncat(out, "|", 127 - std::strlen(out));
        }
        std::strncat(out, entry.name, 127 - std::strlen(out));
    }
    if (out[0] == '\0') {
        std::strncpy(out, "None", 127);
    }
    return out;
}

const char* ObjectInteractionStateName(ObjectInteractionState state)
{
    switch (state) {
    case ObjectInteractionState::Idle: return "Idle";
    case ObjectInteractionState::Focused: return "Focused";
    case ObjectInteractionState::InUse: return "In Use";
    case ObjectInteractionState::Carried: return "Carried";
    case ObjectInteractionState::Stored: return "Stored";
    case ObjectInteractionState::Count: break;
    }
    return "Unknown";
}

const char* ObjectActivationStateName(ObjectActivationState state)
{
    switch (state) {
    case ObjectActivationState::Inactive: return "Inactive";
    case ObjectActivationState::Active: return "Active";
    case ObjectActivationState::Count: break;
    }
    return "Unknown";
}

const char* MetadataTypeName(MetadataType type)
{
    switch (type) {
    case MetadataType::Int: return "int";
    case MetadataType::Float: return "float";
    case MetadataType::Bool: return "bool";
    case MetadataType::String: return "string";
    case MetadataType::ObjectId: return "id";
    case MetadataType::Count: break;
    }
    return "unknown";
}

void FormatMetadataValue(const MetadataEntry& entry, char* out, std::size_t capacity)
{
    if (out == nullptr || capacity == 0) {
        return;
    }
    switch (entry.type) {
    case MetadataType::Int:
        std::snprintf(out, capacity, "%d", entry.value.intValue);
        break;
    case MetadataType::Float:
        std::snprintf(out, capacity, "%.2f", static_cast<double>(entry.value.floatValue));
        break;
    case MetadataType::Bool:
        std::snprintf(out, capacity, "%s", entry.value.boolValue ? "true" : "false");
        break;
    case MetadataType::String:
        std::snprintf(out, capacity, "\"%s\"", entry.value.stringValue);
        break;
    case MetadataType::ObjectId:
        std::snprintf(out, capacity, "id:%u", entry.value.idValue);
        break;
    case MetadataType::Count:
        std::snprintf(out, capacity, "?");
        break;
    }
}

bool ObjectMetadata::Set(const char* key, int value)
{
    MetadataEntry* entry = AcquireWritableEntry(*this, key);
    if (entry == nullptr) {
        return false;
    }
    entry->type = MetadataType::Int;
    entry->value.intValue = value;
    return true;
}

bool ObjectMetadata::SetFloat(const char* key, float value)
{
    MetadataEntry* entry = AcquireWritableEntry(*this, key);
    if (entry == nullptr) {
        return false;
    }
    entry->type = MetadataType::Float;
    entry->value.floatValue = value;
    return true;
}

bool ObjectMetadata::SetBool(const char* key, bool value)
{
    MetadataEntry* entry = AcquireWritableEntry(*this, key);
    if (entry == nullptr) {
        return false;
    }
    entry->type = MetadataType::Bool;
    entry->value.boolValue = value;
    return true;
}

bool ObjectMetadata::SetString(const char* key, const char* value)
{
    if (value == nullptr) {
        return false;
    }
    MetadataEntry* entry = AcquireWritableEntry(*this, key);
    if (entry == nullptr) {
        return false;
    }
    entry->type = MetadataType::String;
    std::snprintf(entry->value.stringValue, sizeof(entry->value.stringValue), "%s", value);
    return true;
}

bool ObjectMetadata::SetId(const char* key, WorldObjectId value)
{
    MetadataEntry* entry = AcquireWritableEntry(*this, key);
    if (entry == nullptr) {
        return false;
    }
    entry->type = MetadataType::ObjectId;
    entry->value.idValue = value;
    return true;
}

int ObjectMetadata::Get(const char* key, int fallback) const
{
    const MetadataEntry* entry = FindEntry(*this, key);
    if (entry == nullptr) {
        return fallback;
    }
    switch (entry->type) {
    case MetadataType::Int: return entry->value.intValue;
    case MetadataType::Float: return static_cast<int>(entry->value.floatValue);
    case MetadataType::Bool: return entry->value.boolValue ? 1 : 0;
    case MetadataType::ObjectId: return static_cast<int>(entry->value.idValue);
    case MetadataType::String:
    case MetadataType::Count: break;
    }
    return fallback;
}

float ObjectMetadata::GetFloat(const char* key, float fallback) const
{
    const MetadataEntry* entry = FindEntry(*this, key);
    if (entry == nullptr) {
        return fallback;
    }
    switch (entry->type) {
    case MetadataType::Int: return static_cast<float>(entry->value.intValue);
    case MetadataType::Float: return entry->value.floatValue;
    case MetadataType::Bool: return entry->value.boolValue ? 1.0f : 0.0f;
    case MetadataType::ObjectId: return static_cast<float>(entry->value.idValue);
    case MetadataType::String:
    case MetadataType::Count: break;
    }
    return fallback;
}

bool ObjectMetadata::GetBool(const char* key, bool fallback) const
{
    const MetadataEntry* entry = FindEntry(*this, key);
    if (entry == nullptr) {
        return fallback;
    }
    switch (entry->type) {
    case MetadataType::Bool: return entry->value.boolValue;
    case MetadataType::Int: return entry->value.intValue != 0;
    case MetadataType::Float: return entry->value.floatValue != 0.0f;
    case MetadataType::ObjectId: return entry->value.idValue != kInvalidWorldObjectId;
    case MetadataType::String: return entry->value.stringValue[0] != '\0';
    case MetadataType::Count: break;
    }
    return fallback;
}

const char* ObjectMetadata::GetString(const char* key, const char* fallback) const
{
    const MetadataEntry* entry = FindEntry(*this, key);
    if (entry == nullptr || entry->type != MetadataType::String) {
        return fallback;
    }
    return entry->value.stringValue;
}

WorldObjectId ObjectMetadata::GetId(const char* key, WorldObjectId fallback) const
{
    const MetadataEntry* entry = FindEntry(*this, key);
    if (entry == nullptr || entry->type != MetadataType::ObjectId) {
        return fallback;
    }
    return entry->value.idValue;
}

bool ObjectMetadata::Remove(const char* key)
{
    for (std::uint8_t i = 0; i < count; ++i) {
        if (!SameMetadataKey(entries[i], key)) {
            continue;
        }
        for (std::uint8_t j = static_cast<std::uint8_t>(i + 1); j < count; ++j) {
            entries[j - 1] = entries[j];
        }
        --count;
        entries[count] = MetadataEntry{};
        return true;
    }
    return false;
}

bool ObjectMetadata::Has(const char* key) const
{
    return FindEntry(*this, key) != nullptr;
}

MetadataType ObjectMetadata::TypeOf(const char* key, MetadataType fallback) const
{
    const MetadataEntry* entry = FindEntry(*this, key);
    return entry != nullptr ? entry->type : fallback;
}

bool ObjectMetadata::Format(const char* key, char* out, std::size_t capacity) const
{
    const MetadataEntry* entry = FindEntry(*this, key);
    if (entry == nullptr || out == nullptr || capacity == 0) {
        return false;
    }
    char value[64];
    FormatMetadataValue(*entry, value, sizeof(value));
    std::snprintf(out, capacity, "%s=%s", entry->key, value);
    return true;
}

Vector3 ObjectTransform::Forward() const
{
    // Same convention as the character: yaw 0 faces -Z.
    return {-std::sin(yaw), 0.0f, -std::cos(yaw)};
}

Vector3 ObjectTransform::Right() const
{
    return {std::cos(yaw), 0.0f, -std::sin(yaw)};
}

bool WorldObject::IsBroken() const
{
    return durability <= 0.0f;
}

bool WorldObject::IsCarried() const
{
    return interactionState == ObjectInteractionState::Carried;
}

bool WorldObject::IsStored() const
{
    return interactionState == ObjectInteractionState::Stored;
}

bool WorldObject::IsContainer() const
{
    return HasTag(tags, ObjectTag::Container);
}

bool WorldObject::CanStore() const
{
    return IsContainer() && contentCount < containerCapacity;
}

bool WorldObject::AddContent(WorldObjectId id)
{
    if (!CanStore() || id == kInvalidWorldObjectId) {
        return false;
    }
    contents[contentCount] = id;
    ++contentCount;
    return true;
}

bool WorldObject::RemoveContent(WorldObjectId id)
{
    for (std::uint8_t i = 0; i < contentCount; ++i) {
        if (contents[i] != id) {
            continue;
        }
        for (std::uint8_t j = static_cast<std::uint8_t>(i + 1); j < contentCount; ++j) {
            contents[j - 1] = contents[j];
        }
        --contentCount;
        contents[contentCount] = kInvalidWorldObjectId;
        return true;
    }
    return false;
}

bool WorldObject::HasContent(WorldObjectId id) const
{
    for (std::uint8_t i = 0; i < contentCount; ++i) {
        if (contents[i] == id) {
            return true;
        }
    }
    return false;
}

void WorldObject::ApplyDurability(float delta)
{
    durability = math::Clamp(durability + delta, 0.0f, maxDurability);
}

BoundingBox WorldObject::WorldBounds() const
{
    // Yaw is deliberately ignored in v1: bounds stay axis-aligned in world
    // space. Documented approximation for tooling and collision queries.
    const Vector3 scaledMin{
        localBounds.min.x * transform.scale.x,
        localBounds.min.y * transform.scale.y,
        localBounds.min.z * transform.scale.z};
    const Vector3 scaledMax{
        localBounds.max.x * transform.scale.x,
        localBounds.max.y * transform.scale.y,
        localBounds.max.z * transform.scale.z};
    return {{transform.position.x + scaledMin.x,
             transform.position.y + scaledMin.y,
             transform.position.z + scaledMin.z},
            {transform.position.x + scaledMax.x,
             transform.position.y + scaledMax.y,
             transform.position.z + scaledMax.z}};
}

WorldObjectId WorldRegistry::Add(WorldObjectKind kind,
                                 Vector3 position,
                                 float yaw,
                                 ObjectTags tags)
{
    if (count_ >= objects_.size()) {
        return kInvalidWorldObjectId;
    }
    WorldObject& object = objects_[count_];
    object = WorldObject{};
    object.id = nextId_++;
    object.kind = kind;
    object.transform.position = position;
    object.transform.yaw = yaw;
    object.tags = tags;
    ++count_;
    spatialReady_ = false;
    return object.id;
}

WorldObject* WorldRegistry::Find(WorldObjectId id)
{
    if (id == kInvalidWorldObjectId) {
        return nullptr;
    }
    for (std::size_t i = 0; i < count_; ++i) {
        if (objects_[i].id == id) {
            return &objects_[i];
        }
    }
    return nullptr;
}

const WorldObject* WorldRegistry::Find(WorldObjectId id) const
{
    if (id == kInvalidWorldObjectId) {
        return nullptr;
    }
    for (std::size_t i = 0; i < count_; ++i) {
        if (objects_[i].id == id) {
            return &objects_[i];
        }
    }
    return nullptr;
}

bool WorldRegistry::Remove(WorldObjectId id)
{
    for (std::size_t i = 0; i < count_; ++i) {
        if (objects_[i].id == id) {
            // Swap-remove: At() ordering is not a contract, ids are.
            objects_[i] = objects_[count_ - 1];
            objects_[count_ - 1] = WorldObject{};
            --count_;
            spatialReady_ = false;
            return true;
        }
    }
    return false;
}

void WorldRegistry::Clear()
{
    for (std::size_t i = 0; i < count_; ++i) {
        objects_[i] = WorldObject{};
    }
    count_ = 0;
    spatialCount_ = 0;
    spatialReady_ = false;
}

std::size_t WorldRegistry::Count() const
{
    return count_;
}

const WorldObject& WorldRegistry::At(std::size_t index) const
{
    return objects_[index < count_ ? index : 0];
}

WorldObject& WorldRegistry::At(std::size_t index)
{
    return objects_[index < count_ ? index : 0];
}

void WorldRegistry::RebuildSpatialIndex()
{
    spatialCount_ = 0;
    for (std::size_t i = 0; i < count_; ++i) {
        const WorldObject& object = objects_[i];
        const BoundingBox bounds = object.WorldBounds();
        const int minCellX = static_cast<int>(std::floor(bounds.min.x / kWorldSpatialCellSize));
        const int maxCellX = static_cast<int>(std::floor(bounds.max.x / kWorldSpatialCellSize));
        const int minCellZ = static_cast<int>(std::floor(bounds.min.z / kWorldSpatialCellSize));
        const int maxCellZ = static_cast<int>(std::floor(bounds.max.z / kWorldSpatialCellSize));
        const std::size_t cellCount = static_cast<std::size_t>(maxCellX - minCellX + 1)
            * static_cast<std::size_t>(maxCellZ - minCellZ + 1);

        auto insertEntry = [this](int cellX, int cellZ, WorldObjectId id) {
            if (spatialCount_ >= spatial_.size()) {
                return;
            }
            const WorldSpatialEntry entry{cellX, cellZ, id};
            // Insertion sort keeps the table ordered without allocation.
            std::size_t index = spatialCount_;
            while (index > 0) {
                const WorldSpatialEntry& previous = spatial_[index - 1];
                const bool ordered = previous.cellX < cellX
                    || (previous.cellX == cellX
                        && (previous.cellZ < cellZ
                            || (previous.cellZ == cellZ && previous.id <= id)));
                if (ordered) {
                    break;
                }
                spatial_[index] = spatial_[index - 1];
                --index;
            }
            spatial_[index] = entry;
            ++spatialCount_;
        };

        if (cellCount <= kMaxSpatialCellsPerObject) {
            for (int cellX = minCellX; cellX <= maxCellX; ++cellX) {
                for (int cellZ = minCellZ; cellZ <= maxCellZ; ++cellZ) {
                    insertEntry(cellX, cellZ, object.id);
                }
            }
        } else {
            // Out-of-scale object: keep the broad phase conservative by
            // indexing its center cell only. Documented fallback.
            insertEntry(static_cast<int>(std::floor(object.transform.position.x / kWorldSpatialCellSize)),
                        static_cast<int>(std::floor(object.transform.position.z / kWorldSpatialCellSize)),
                        object.id);
        }
    }
    spatialReady_ = true;
}

bool WorldRegistry::SpatialIndexReady() const
{
    return spatialReady_;
}

std::size_t WorldRegistry::SpatialEntryCount() const
{
    return spatialCount_;
}

std::size_t WorldRegistry::QueryBounds(const BoundingBox& area,
                                       WorldObjectId* outIds,
                                       std::size_t capacity) const
{
    if (!spatialReady_ || spatialCount_ == 0) {
        return 0;
    }

    const int minCellX = static_cast<int>(std::floor(area.min.x / kWorldSpatialCellSize));
    const int maxCellX = static_cast<int>(std::floor(area.max.x / kWorldSpatialCellSize));
    const int minCellZ = static_cast<int>(std::floor(area.min.z / kWorldSpatialCellSize));
    const int maxCellZ = static_cast<int>(std::floor(area.max.z / kWorldSpatialCellSize));

    // One object can occupy several cells, so results are de-duplicated. The
    // seen table is fixed storage; ids are unique and bounded by the registry.
    std::array<WorldObjectId, kMaxWorldObjects> seen{};
    std::size_t seenCount = 0;
    std::size_t found = 0;
    for (int cellX = minCellX; cellX <= maxCellX; ++cellX) {
        for (int cellZ = minCellZ; cellZ <= maxCellZ; ++cellZ) {
            // Binary search the sorted table for the first entry of this cell.
            std::size_t low = 0;
            std::size_t high = spatialCount_;
            while (low < high) {
                const std::size_t middle = (low + high) / 2;
                const WorldSpatialEntry& entry = spatial_[middle];
                const bool before = entry.cellX < cellX
                    || (entry.cellX == cellX && entry.cellZ < cellZ);
                if (before) {
                    low = middle + 1;
                } else {
                    high = middle;
                }
            }
            for (std::size_t i = low; i < spatialCount_; ++i) {
                const WorldSpatialEntry& entry = spatial_[i];
                if (entry.cellX != cellX || entry.cellZ != cellZ) {
                    break;
                }
                const WorldObject* object = Find(entry.id);
                if (object == nullptr || !BoundsOverlap(object->WorldBounds(), area)) {
                    continue;
                }
                bool duplicate = false;
                for (std::size_t existing = 0; existing < seenCount; ++existing) {
                    if (seen[existing] == entry.id) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate || seenCount >= seen.size()) {
                    continue;
                }
                seen[seenCount++] = entry.id;
                if (outIds != nullptr && found < capacity) {
                    outIds[found] = entry.id;
                }
                ++found;
            }
        }
    }
    return found;
}

WorldMoveResult MoveObjectWithCollision(WorldRegistry& world,
                                        WorldObjectId id,
                                        Vector3 delta,
                                        const CollisionWorld* staticWorld)
{
    WorldMoveResult result{};
    WorldObject* object = world.Find(id);
    if (object == nullptr) {
        return result;
    }
    result.position = object->transform.position;
    if (object->IsCarried() || object->IsStored()) {
        // Held objects follow their holder; they are not world obstacles.
        result.position = Vector3Add(result.position, delta);
        result.applied = delta;
        return result;
    }

    BoundingBox bounds = object->WorldBounds();

    auto clipAgainstWorld = [&](Vector3& axisDelta, int axis) {
        for (std::size_t i = 0; i < world.Count(); ++i) {
            const WorldObject& other = world.At(i);
            if (other.id == id || other.IsCarried() || other.IsStored()) {
                continue;
            }
            const BoundingBox obstacle = other.WorldBounds();
            if (axis == 0) {
                if (bounds.min.y >= obstacle.max.y || bounds.max.y <= obstacle.min.y
                    || bounds.min.z >= obstacle.max.z || bounds.max.z <= obstacle.min.z) {
                    continue;
                }
                axisDelta.x = ClipAxis(axisDelta.x, bounds.min.x, bounds.max.x,
                                       obstacle.min.x, obstacle.max.x, result.blockedX);
            } else if (axis == 1) {
                if (bounds.min.x >= obstacle.max.x || bounds.max.x <= obstacle.min.x
                    || bounds.min.z >= obstacle.max.z || bounds.max.z <= obstacle.min.z) {
                    continue;
                }
                axisDelta.y = ClipAxis(axisDelta.y, bounds.min.y, bounds.max.y,
                                       obstacle.min.y, obstacle.max.y, result.blockedY);
            } else {
                if (bounds.min.x >= obstacle.max.x || bounds.max.x <= obstacle.min.x
                    || bounds.min.y >= obstacle.max.y || bounds.max.y <= obstacle.min.y) {
                    continue;
                }
                axisDelta.z = ClipAxis(axisDelta.z, bounds.min.z, bounds.max.z,
                                       obstacle.min.z, obstacle.max.z, result.blockedZ);
            }
        }
        if (staticWorld == nullptr) {
            return;
        }
        for (std::size_t i = 0; i < staticWorld->Count(); ++i) {
            const BoundingBox& obstacle = staticWorld->BoundsAt(i);
            if (axis == 0) {
                if (bounds.min.y >= obstacle.max.y || bounds.max.y <= obstacle.min.y
                    || bounds.min.z >= obstacle.max.z || bounds.max.z <= obstacle.min.z) {
                    continue;
                }
                axisDelta.x = ClipAxis(axisDelta.x, bounds.min.x, bounds.max.x,
                                       obstacle.min.x, obstacle.max.x, result.blockedX);
            } else if (axis == 1) {
                if (bounds.min.x >= obstacle.max.x || bounds.max.x <= obstacle.min.x
                    || bounds.min.z >= obstacle.max.z || bounds.max.z <= obstacle.min.z) {
                    continue;
                }
                axisDelta.y = ClipAxis(axisDelta.y, bounds.min.y, bounds.max.y,
                                       obstacle.min.y, obstacle.max.y, result.blockedY);
            } else {
                if (bounds.min.x >= obstacle.max.x || bounds.max.x <= obstacle.min.x
                    || bounds.min.y >= obstacle.max.y || bounds.max.y <= obstacle.min.y) {
                    continue;
                }
                axisDelta.z = ClipAxis(axisDelta.z, bounds.min.z, bounds.max.z,
                                       obstacle.min.z, obstacle.max.z, result.blockedZ);
            }
        }
    };

    // Resolve X, then Z, then Y so horizontal slides stay stable.
    Vector3 remaining = delta;
    Vector3 move{remaining.x, 0.0f, 0.0f};
    clipAgainstWorld(move, 0);
    bounds = OffsetBounds(bounds, move);
    result.position = Vector3Add(result.position, move);
    result.applied = Vector3Add(result.applied, move);

    move = {0.0f, 0.0f, remaining.z};
    clipAgainstWorld(move, 2);
    bounds = OffsetBounds(bounds, move);
    result.position = Vector3Add(result.position, move);
    result.applied = Vector3Add(result.applied, move);

    move = {0.0f, remaining.y, 0.0f};
    clipAgainstWorld(move, 1);
    result.position = Vector3Add(result.position, move);
    result.applied = Vector3Add(result.applied, move);

    object->transform.position = result.position;
    return result;
}

std::size_t ResolveObjectOverlaps(WorldRegistry& world,
                                 const CollisionWorld* staticWorld,
                                 int maxIterations)
{
    std::size_t resolved = 0;
    for (int iteration = 0; iteration < maxIterations; ++iteration) {
        bool movedAny = false;
        for (std::size_t i = 0; i < world.Count(); ++i) {
            for (std::size_t j = i + 1; j < world.Count(); ++j) {
                WorldObject& first = world.At(i);
                WorldObject& second = world.At(j);
                if (first.IsCarried() || first.IsStored()
                    || second.IsCarried() || second.IsStored()) {
                    continue;
                }
                const BoundingBox firstBounds = first.WorldBounds();
                const BoundingBox secondBounds = second.WorldBounds();
                if (!BoundsOverlap(firstBounds, secondBounds)) {
                    continue;
                }
                Vector3 separation = MinimumSeparation(secondBounds, firstBounds);
                const Vector3 candidate = Vector3Add(second.transform.position, separation);
                bool blocked = false;
                if (staticWorld != nullptr) {
                    const BoundingBox moved = OffsetBounds(secondBounds, separation);
                    for (std::size_t k = 0; k < staticWorld->Count(); ++k) {
                        if (BoundsOverlap(moved, staticWorld->BoundsAt(k))) {
                            blocked = true;
                            break;
                        }
                    }
                }
                if (blocked) {
                    first.transform.position = Vector3Subtract(first.transform.position, separation);
                } else {
                    second.transform.position = candidate;
                }
                ++resolved;
                movedAny = true;
            }
        }
        if (!movedAny) {
            break;
        }
    }
    return resolved;
}
