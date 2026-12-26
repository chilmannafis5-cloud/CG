#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "CharacterDefinition.hpp"
#include "ProceduralMesh.hpp"
#include "raylib.h"

enum class MeshSlot : std::size_t {
    Ellipsoid = 0,
    Limb,
    Torso,
    Abdomen,
    PelvisBody,
    Collar,
    ClothPanel,
    SashBand,
    Boot,
    Deltoid,
    Count
};

inline constexpr std::size_t kMeshSlotCount = static_cast<std::size_t>(MeshSlot::Count);

enum class CharColor : std::uint8_t {
    RobeOuter,
    RobeInner,
    RobeTrim,
    Sash,
    SashDark,
    Skin,
    Hair,
    Silver,
    Boot,
    UnderRobe,
    Joint
};

// Stable semantic body-part contract. Animation code addresses these names;
// CharacterBuilder decides their transforms and mesh assignments from a
// CharacterDefinition.
enum class PartId : std::size_t {
    Root = 0,
    Pelvis,
    Spine,
    Chest,
    TorsoCoat,
    Abdomen,
    PelvisBody,
    Collar,
    LapelLeft,
    LapelRight,
    Neck,
    Head,
    HairCap,
    HairBun,
    HairPin,
    HairTail,
    ShoulderLeft,
    UpperArmLeft,
    ElbowLeft,
    ForearmLeft,
    CuffLeft,
    HandLeft,
    ShoulderRight,
    UpperArmRight,
    ElbowRight,
    ForearmRight,
    CuffRight,
    HandRight,
    SashBand,
    SashKnot,
    SashTailLeft,
    SashTailRight,
    SkirtOuter,
    SkirtHem,
    SkirtPanelFrontLeft,
    SkirtPanelFrontRight,
    SkirtPanelSideLeft,
    SkirtPanelSideRight,
    SkirtPanelBack,
    HipLeft,
    ThighLeft,
    KneeLeft,
    ShinLeft,
    AnkleLeft,
    BootLeft,
    HipRight,
    ThighRight,
    KneeRight,
    ShinRight,
    AnkleRight,
    BootRight,
    // Chest shaping volumes are appended so every existing PartId keeps its
    // index; animation code addresses them by name like any other part.
    PectoralLeft,
    PectoralRight,
    Sternum,
    Count
};

inline constexpr std::size_t kPartCount = static_cast<std::size_t>(PartId::Count);

const char* PartIdName(PartId id);

// Engineering classification for a body segment. It is metadata only and does
// not alter transforms or rendering.
enum class BodySegmentRole : std::uint8_t {
    Root = 0,
    Pelvis,
    Torso,
    Head,
    Arm,
    Hand,
    Leg,
    Foot,
    Garment,
    Accessory,
    Count
};

struct PartDefinition {
    int parent = -1;
    int mesh = -1;
    Vector3 translation{};
    Vector3 rotation{};
    Vector3 scale{1.0f, 1.0f, 1.0f};
    CharColor color = CharColor::RobeOuter;
    BodySegmentRole role = BodySegmentRole::Accessory;
};

enum class AttachmentId : std::uint8_t {
    WeaponRight = 0,
    WeaponLeft,
    Head,
    Back,
    HipLeft,
    HipRight,
    Count
};

inline constexpr std::size_t kAttachmentPointCapacity = 16;

struct AttachmentPoint {
    AttachmentId id = AttachmentId::WeaponRight;
    PartId parent = PartId::Root;
    Vector3 localOffset{};
    Vector3 localRotation{};
};

// Reusable articulated body graph consumed by animation, tools, and future
// equipment/IK/cloth systems.
struct CharacterRigLayout {
    std::array<PartDefinition, kPartCount> parts{};
    std::array<AttachmentPoint, kAttachmentPointCapacity> attachments{};
    std::size_t attachmentCount = 0;
};

// Rest-pose silhouette measurements for the laboratory's proportion review.
// Joint positions come from the rest layout (translations only; rest rotations
// are ignored), mesh extents from each part's mesh scale. Units are meters.
// Defined in CharacterDefinition.hpp.

// Single source of truth for procedural humanoid layout and mesh recipes.
// GPU upload and lifetime remain with the presentation subsystem that consumes
// the returned CPU meshes.
class CharacterBuilder {
public:
    explicit CharacterBuilder(const CharacterDefinition& definition = CharacterDefinition{});

    const CharacterDefinition& Definition() const;
    const CharacterRigLayout& Layout() const;
    const CharacterProportionAudit& ProportionAudit() const;

    Mesh BuildMesh(MeshSlot slot) const;

private:
    CharacterDefinition definition_{};
    CharacterRigLayout layout_{};
    CharacterProportionAudit proportions_{};
};
