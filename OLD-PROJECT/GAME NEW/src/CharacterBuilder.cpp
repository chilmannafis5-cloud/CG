#include "CharacterBuilder.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "MathSmoothing.hpp"

namespace {

constexpr float kHalfPi = math::kPi * 0.5f;

constexpr int Parent(PartId id)
{
    return static_cast<int>(id);
}

constexpr int MeshIndex(MeshSlot slot)
{
    return static_cast<int>(slot);
}

constexpr std::array<PartDefinition, kPartCount> kBaseParts{{
    // Root and joint chain.
    {-1, -1, {0.0f, 0.0f, 0.0f}, {}, {}, CharColor::RobeOuter},
    {Parent(PartId::Root), -1, {0.0f, 0.84f, 0.0f}, {}, {}, CharColor::UnderRobe},
    {Parent(PartId::Pelvis), -1, {0.0f, 0.08f, 0.0f}, {}, {}, CharColor::UnderRobe},
    {Parent(PartId::Spine), -1, {0.0f, 0.22f, 0.0f}, {}, {}, CharColor::UnderRobe},

    // Separated chest, abdomen, and pelvis volumes. The abdomen spans enough
    // height to overlap both the chest coat and the pelvis body, so the waist
    // reads as one surface instead of two seams.
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Torso), {0.0f, 0.08f, 0.0f}, {}, {0.25f, 0.36f, 0.17f}, CharColor::RobeOuter},
    {Parent(PartId::Spine), MeshIndex(MeshSlot::Abdomen), {0.0f, 0.05f, 0.0f}, {}, {0.155f, 0.30f, 0.115f}, CharColor::UnderRobe},
    {Parent(PartId::Pelvis), MeshIndex(MeshSlot::PelvisBody), {0.0f, -0.03f, 0.0f}, {}, {0.19f, 0.18f, 0.14f}, CharColor::UnderRobe},

    // Collar yoke and crossed lapels.
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Collar), {0.0f, 0.28f, 0.0f}, {}, {0.16f, 0.09f, 0.11f}, CharColor::RobeInner},
    {Parent(PartId::Chest), MeshIndex(MeshSlot::ClothPanel), {-0.06f, 0.14f, -0.10f}, {0.0f, 0.0f, 0.30f}, {0.06f, 0.26f, 0.018f}, CharColor::RobeInner},
    {Parent(PartId::Chest), MeshIndex(MeshSlot::ClothPanel), {0.06f, 0.14f, -0.10f}, {0.0f, 0.0f, -0.30f}, {0.06f, 0.26f, 0.018f}, CharColor::RobeInner},

    // Neck and head.
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Limb), {0.0f, 0.30f, 0.0f}, {}, {0.052f, 0.10f, 0.052f}, CharColor::Skin},
    {Parent(PartId::Neck), MeshIndex(MeshSlot::Ellipsoid), {0.0f, 0.14f, 0.0f}, {}, {0.135f, 0.150f, 0.125f}, CharColor::Skin},
    {Parent(PartId::Head), MeshIndex(MeshSlot::Ellipsoid), {0.0f, 0.045f, 0.025f}, {}, {0.142f, 0.135f, 0.130f}, CharColor::Hair},
    {Parent(PartId::Head), MeshIndex(MeshSlot::Ellipsoid), {0.0f, 0.18f, 0.05f}, {}, {0.070f, 0.080f, 0.070f}, CharColor::Hair},
    {Parent(PartId::HairBun), MeshIndex(MeshSlot::Limb), {0.0f, 0.02f, 0.0f}, {0.0f, 0.0f, kHalfPi}, {0.008f, 0.17f, 0.008f}, CharColor::Silver},
    {Parent(PartId::Head), MeshIndex(MeshSlot::ClothPanel), {0.0f, -0.12f, 0.13f}, {-0.15f, 0.0f, 0.0f}, {0.07f, 0.24f, 0.025f}, CharColor::Hair},

    // Left arm: deltoid cap, upper arm, elbow joint, forearm, wrist wrap, hand.
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Deltoid), {-0.225f, 0.22f, 0.0f}, {}, {0.085f, 0.17f, 0.085f}, CharColor::RobeOuter},
    {Parent(PartId::ShoulderLeft), MeshIndex(MeshSlot::Limb), {0.0f, -0.13f, 0.0f}, {}, {0.055f, 0.26f, 0.055f}, CharColor::UnderRobe},
    {Parent(PartId::UpperArmLeft), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.13f, 0.0f}, {}, {0.048f, 0.048f, 0.048f}, CharColor::Joint},
    {Parent(PartId::ElbowLeft), MeshIndex(MeshSlot::Limb), {0.0f, -0.15f, 0.0f}, {}, {0.048f, 0.30f, 0.048f}, CharColor::UnderRobe},
    {Parent(PartId::ForearmLeft), MeshIndex(MeshSlot::SashBand), {0.0f, -0.15f, 0.0f}, {}, {0.060f, 0.055f, 0.060f}, CharColor::RobeInner},
    {Parent(PartId::CuffLeft), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.05f, 0.0f}, {}, {0.043f, 0.058f, 0.038f}, CharColor::Skin},

    // Right arm.
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Deltoid), {0.225f, 0.22f, 0.0f}, {}, {0.085f, 0.17f, 0.085f}, CharColor::RobeOuter},
    {Parent(PartId::ShoulderRight), MeshIndex(MeshSlot::Limb), {0.0f, -0.13f, 0.0f}, {}, {0.055f, 0.26f, 0.055f}, CharColor::UnderRobe},
    {Parent(PartId::UpperArmRight), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.13f, 0.0f}, {}, {0.048f, 0.048f, 0.048f}, CharColor::Joint},
    {Parent(PartId::ElbowRight), MeshIndex(MeshSlot::Limb), {0.0f, -0.15f, 0.0f}, {}, {0.048f, 0.30f, 0.048f}, CharColor::UnderRobe},
    {Parent(PartId::ForearmRight), MeshIndex(MeshSlot::SashBand), {0.0f, -0.15f, 0.0f}, {}, {0.060f, 0.055f, 0.060f}, CharColor::RobeInner},
    {Parent(PartId::CuffRight), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.05f, 0.0f}, {}, {0.043f, 0.058f, 0.038f}, CharColor::Skin},

    // Waist sash and short hip layers. No long robe hides the legs.
    {Parent(PartId::Pelvis), MeshIndex(MeshSlot::SashBand), {0.0f, 0.03f, 0.0f}, {}, {0.185f, 0.07f, 0.14f}, CharColor::Sash},
    {Parent(PartId::Pelvis), MeshIndex(MeshSlot::Ellipsoid), {-0.14f, 0.01f, 0.12f}, {}, {0.050f, 0.050f, 0.035f}, CharColor::SashDark},
    {Parent(PartId::SashKnot), MeshIndex(MeshSlot::ClothPanel), {-0.02f, -0.15f, 0.0f}, {}, {0.050f, 0.26f, 0.018f}, CharColor::Sash},
    {Parent(PartId::SashKnot), MeshIndex(MeshSlot::ClothPanel), {0.03f, -0.14f, 0.01f}, {}, {0.040f, 0.23f, 0.016f}, CharColor::SashDark},
    {Parent(PartId::Pelvis), MeshIndex(MeshSlot::SashBand), {0.0f, -0.06f, 0.0f}, {}, {0.20f, 0.10f, 0.16f}, CharColor::RobeOuter},
    {Parent(PartId::Pelvis), -1, {0.0f, -0.16f, 0.0f}, {}, {0.18f, 0.035f, 0.14f}, CharColor::RobeTrim},
    {Parent(PartId::Pelvis), -1, {-0.11f, -0.18f, -0.13f}, {0.0f, 0.25f, 0.08f}, {0.08f, 0.30f, 0.020f}, CharColor::RobeOuter},
    {Parent(PartId::Pelvis), -1, {0.11f, -0.18f, -0.13f}, {0.0f, -0.25f, -0.08f}, {0.08f, 0.30f, 0.020f}, CharColor::RobeOuter},
    {Parent(PartId::Pelvis), -1, {-0.18f, -0.17f, 0.0f}, {0.0f, 0.0f, 0.12f}, {0.075f, 0.28f, 0.020f}, CharColor::RobeOuter},
    {Parent(PartId::Pelvis), -1, {0.18f, -0.17f, 0.0f}, {0.0f, 0.0f, -0.12f}, {0.075f, 0.28f, 0.020f}, CharColor::RobeOuter},
    {Parent(PartId::Pelvis), -1, {0.0f, -0.20f, 0.16f}, {-0.10f, 0.0f, 0.0f}, {0.10f, 0.32f, 0.020f}, CharColor::RobeOuter},

    // Left leg: hip, thigh, knee joint, shin, ankle joint, boot.
    {Parent(PartId::Pelvis), -1, {-0.12f, -0.02f, 0.0f}, {}, {}, CharColor::UnderRobe},
    {Parent(PartId::HipLeft), MeshIndex(MeshSlot::Limb), {0.0f, -0.21f, 0.0f}, {}, {0.085f, 0.42f, 0.085f}, CharColor::UnderRobe},
    {Parent(PartId::ThighLeft), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.21f, 0.0f}, {}, {0.060f, 0.060f, 0.060f}, CharColor::Joint},
    {Parent(PartId::KneeLeft), MeshIndex(MeshSlot::Limb), {0.0f, -0.15f, 0.0f}, {}, {0.065f, 0.30f, 0.065f}, CharColor::UnderRobe},
    {Parent(PartId::ShinLeft), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.15f, 0.0f}, {}, {0.050f, 0.045f, 0.050f}, CharColor::Joint},
    {Parent(PartId::AnkleLeft), MeshIndex(MeshSlot::Boot), {0.0f, 0.012f, -0.02f}, {}, {0.16f, 0.11f, 0.19f}, CharColor::Boot},

    // Right leg.
    {Parent(PartId::Pelvis), -1, {0.12f, -0.02f, 0.0f}, {}, {}, CharColor::UnderRobe},
    {Parent(PartId::HipRight), MeshIndex(MeshSlot::Limb), {0.0f, -0.21f, 0.0f}, {}, {0.085f, 0.42f, 0.085f}, CharColor::UnderRobe},
    {Parent(PartId::ThighRight), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.21f, 0.0f}, {}, {0.060f, 0.060f, 0.060f}, CharColor::Joint},
    {Parent(PartId::KneeRight), MeshIndex(MeshSlot::Limb), {0.0f, -0.15f, 0.0f}, {}, {0.065f, 0.30f, 0.065f}, CharColor::UnderRobe},
    {Parent(PartId::ShinRight), MeshIndex(MeshSlot::Ellipsoid), {0.0f, -0.15f, 0.0f}, {}, {0.050f, 0.045f, 0.050f}, CharColor::Joint},
    {Parent(PartId::AnkleRight), MeshIndex(MeshSlot::Boot), {0.0f, 0.012f, -0.02f}, {}, {0.16f, 0.11f, 0.19f}, CharColor::Boot},

    // Chest shaping: paired pectoral masses with a recessed sternum groove
    // between them. They overlap the torso coat so the chest reads as volume
    // rather than a flat loft.
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Ellipsoid), {-0.070f, 0.13f, -0.080f}, {}, {0.075f, 0.062f, 0.048f}, CharColor::RobeOuter},
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Ellipsoid), {0.070f, 0.13f, -0.080f}, {}, {0.075f, 0.062f, 0.048f}, CharColor::RobeOuter},
    {Parent(PartId::Chest), MeshIndex(MeshSlot::Ellipsoid), {0.0f, 0.12f, -0.100f}, {}, {0.014f, 0.080f, 0.020f}, CharColor::UnderRobe},
}};

constexpr bool ParentsPrecedeChildren()
{
    for (std::size_t i = 0; i < kPartCount; ++i) {
        if (kBaseParts[i].parent >= static_cast<int>(i)) {
            return false;
        }
    }
    return true;
}

static_assert(kBaseParts.size() == kPartCount, "Part table must cover every PartId.");
static_assert(ParentsPrecedeChildren(), "Part table must be topologically ordered.");

PartDefinition& Part(CharacterRigLayout& layout, PartId id)
{
    return layout.parts[static_cast<std::size_t>(id)];
}

void ScaleMesh(PartDefinition& part, Vector3 scale)
{
    part.scale.x *= scale.x;
    part.scale.y *= scale.y;
    part.scale.z *= scale.z;
}

void ApplyProportions(CharacterRigLayout& layout, const CharacterDefinition& definition)
{
    const BodyProportions& body = definition.proportions;

    const PartId headParts[] = {
        PartId::Head,
        PartId::HairCap,
        PartId::HairBun,
        PartId::HairPin,
        PartId::HairTail};
    for (PartId id : headParts) {
        ScaleMesh(Part(layout, id), {body.headScale, body.headScale, body.headScale});
    }

    ScaleMesh(Part(layout, PartId::Neck), {1.0f, body.neckLength, 1.0f});
    Part(layout, PartId::Neck).translation.y *= body.neckLength;

    Part(layout, PartId::ShoulderLeft).translation.x *= body.shoulderWidth;
    Part(layout, PartId::ShoulderRight).translation.x *= body.shoulderWidth;
    ScaleMesh(Part(layout, PartId::TorsoCoat), {body.chestWidth, 1.0f, body.chestDepth});
    ScaleMesh(Part(layout, PartId::Abdomen), {body.waistWidth, 1.0f, body.waistWidth});
    ScaleMesh(Part(layout, PartId::PelvisBody), {body.pelvisWidth, 1.0f, body.pelvisWidth});

    const PartId chestShapingParts[] = {
        PartId::PectoralLeft,
        PartId::PectoralRight,
        PartId::Sternum};
    for (PartId id : chestShapingParts) {
        Part(layout, id).translation.x *= body.chestWidth;
        ScaleMesh(Part(layout, id), {body.chestWidth, 1.0f, body.chestDepth});
    }

    Part(layout, PartId::HipLeft).translation.x *= body.pelvisWidth;
    Part(layout, PartId::HipRight).translation.x *= body.pelvisWidth;

    const PartId armLengthParts[] = {
        PartId::UpperArmLeft,
        PartId::ElbowLeft,
        PartId::ForearmLeft,
        PartId::CuffLeft,
        PartId::HandLeft,
        PartId::UpperArmRight,
        PartId::ElbowRight,
        PartId::ForearmRight,
        PartId::CuffRight,
        PartId::HandRight};
    for (PartId id : armLengthParts) {
        Part(layout, id).translation.y *= body.armLength;
    }

    const PartId armThicknessParts[] = {
        PartId::UpperArmLeft,
        PartId::ForearmLeft,
        PartId::CuffLeft,
        PartId::UpperArmRight,
        PartId::ForearmRight,
        PartId::CuffRight};
    for (PartId id : armThicknessParts) {
        ScaleMesh(Part(layout, id), {body.armThickness, 1.0f, body.armThickness});
    }

    ScaleMesh(Part(layout, PartId::HandLeft), {body.handScale, body.handScale, body.handScale});
    ScaleMesh(Part(layout, PartId::HandRight), {body.handScale, body.handScale, body.handScale});

    const PartId legLengthParts[] = {
        PartId::ThighLeft,
        PartId::KneeLeft,
        PartId::ShinLeft,
        PartId::AnkleLeft,
        PartId::ThighRight,
        PartId::KneeRight,
        PartId::ShinRight,
        PartId::AnkleRight};
    for (PartId id : legLengthParts) {
        Part(layout, id).translation.y *= body.legLength;
    }

    // Keep the ankle at its original ground-reachable height while the leg
    // chain stretches. This preserves foot contact for proportion iteration.
    Part(layout, PartId::Pelvis).translation.y = 0.12f + 0.72f * body.legLength;

    const PartId legThicknessParts[] = {
        PartId::ThighLeft,
        PartId::ShinLeft,
        PartId::ThighRight,
        PartId::ShinRight};
    for (PartId id : legThicknessParts) {
        ScaleMesh(Part(layout, id), {body.legThickness, 1.0f, body.legThickness});
    }

    ScaleMesh(Part(layout, PartId::BootLeft), {body.footScale, body.footScale, body.footScale});
    ScaleMesh(Part(layout, PartId::BootRight), {body.footScale, body.footScale, body.footScale});

    const PartId jointParts[] = {
        PartId::ElbowLeft,
        PartId::KneeLeft,
        PartId::AnkleLeft,
        PartId::ElbowRight,
        PartId::KneeRight,
        PartId::AnkleRight};
    for (PartId id : jointParts) {
        ScaleMesh(Part(layout, id), {body.jointScale, body.jointScale, body.jointScale});
    }
}

void AssignSegmentRoles(CharacterRigLayout& layout)
{
    auto setRole = [&layout](PartId id, BodySegmentRole role) {
        Part(layout, id).role = role;
    };

    setRole(PartId::Root, BodySegmentRole::Root);
    setRole(PartId::Pelvis, BodySegmentRole::Pelvis);
    setRole(PartId::Spine, BodySegmentRole::Torso);
    setRole(PartId::Chest, BodySegmentRole::Torso);
    setRole(PartId::TorsoCoat, BodySegmentRole::Torso);
    setRole(PartId::Abdomen, BodySegmentRole::Torso);
    setRole(PartId::PelvisBody, BodySegmentRole::Pelvis);
    setRole(PartId::PectoralLeft, BodySegmentRole::Torso);
    setRole(PartId::PectoralRight, BodySegmentRole::Torso);
    setRole(PartId::Sternum, BodySegmentRole::Torso);
    setRole(PartId::Neck, BodySegmentRole::Head);
    setRole(PartId::Head, BodySegmentRole::Head);
    setRole(PartId::ShoulderLeft, BodySegmentRole::Arm);
    setRole(PartId::UpperArmLeft, BodySegmentRole::Arm);
    setRole(PartId::ElbowLeft, BodySegmentRole::Arm);
    setRole(PartId::ForearmLeft, BodySegmentRole::Arm);
    setRole(PartId::HandLeft, BodySegmentRole::Hand);
    setRole(PartId::ShoulderRight, BodySegmentRole::Arm);
    setRole(PartId::UpperArmRight, BodySegmentRole::Arm);
    setRole(PartId::ElbowRight, BodySegmentRole::Arm);
    setRole(PartId::ForearmRight, BodySegmentRole::Arm);
    setRole(PartId::HandRight, BodySegmentRole::Hand);
    setRole(PartId::HipLeft, BodySegmentRole::Leg);
    setRole(PartId::ThighLeft, BodySegmentRole::Leg);
    setRole(PartId::KneeLeft, BodySegmentRole::Leg);
    setRole(PartId::ShinLeft, BodySegmentRole::Leg);
    setRole(PartId::AnkleLeft, BodySegmentRole::Leg);
    setRole(PartId::BootLeft, BodySegmentRole::Foot);
    setRole(PartId::HipRight, BodySegmentRole::Leg);
    setRole(PartId::ThighRight, BodySegmentRole::Leg);
    setRole(PartId::KneeRight, BodySegmentRole::Leg);
    setRole(PartId::ShinRight, BodySegmentRole::Leg);
    setRole(PartId::AnkleRight, BodySegmentRole::Leg);
    setRole(PartId::BootRight, BodySegmentRole::Foot);
    setRole(PartId::SashBand, BodySegmentRole::Garment);
    setRole(PartId::SashKnot, BodySegmentRole::Garment);
    setRole(PartId::SashTailLeft, BodySegmentRole::Garment);
    setRole(PartId::SashTailRight, BodySegmentRole::Garment);
    setRole(PartId::SkirtOuter, BodySegmentRole::Garment);
    setRole(PartId::SkirtHem, BodySegmentRole::Garment);
    setRole(PartId::SkirtPanelFrontLeft, BodySegmentRole::Garment);
    setRole(PartId::SkirtPanelFrontRight, BodySegmentRole::Garment);
    setRole(PartId::SkirtPanelSideLeft, BodySegmentRole::Garment);
    setRole(PartId::SkirtPanelSideRight, BodySegmentRole::Garment);
    setRole(PartId::SkirtPanelBack, BodySegmentRole::Garment);
}

void AddAttachment(CharacterRigLayout& layout,
                   AttachmentId id,
                   PartId parent,
                   Vector3 localOffset,
                   Vector3 localRotation = {})
{
    if (layout.attachmentCount >= layout.attachments.size()) {
        return;
    }
    AttachmentPoint& attachment = layout.attachments[layout.attachmentCount];
    attachment.id = id;
    attachment.parent = parent;
    attachment.localOffset = localOffset;
    attachment.localRotation = localRotation;
    ++layout.attachmentCount;
}

void BuildAttachmentPoints(CharacterRigLayout& layout)
{
    AddAttachment(layout, AttachmentId::WeaponRight, PartId::HandRight, {0.0f, -0.05f, -0.04f});
    AddAttachment(layout, AttachmentId::WeaponLeft, PartId::HandLeft, {0.0f, -0.05f, -0.04f});
    AddAttachment(layout, AttachmentId::Head, PartId::Head, {0.0f, 0.20f, 0.0f});
    AddAttachment(layout, AttachmentId::Back, PartId::Chest, {0.0f, 0.10f, 0.14f});
    AddAttachment(layout, AttachmentId::HipLeft, PartId::HipLeft, {0.0f, -0.04f, 0.0f});
    AddAttachment(layout, AttachmentId::HipRight, PartId::HipRight, {0.0f, -0.04f, 0.0f});
}

// Rest-pose proportion audit. Positions accumulate parent translations only
// (rest rotations do not move joint centers of the core chain); mesh extents
// come from each part's mesh scale, which is 1:1 with the unit-radius
// procedural primitives.
void ComputeProportionAudit(const CharacterRigLayout& layout, CharacterProportionAudit& out)
{
    std::array<Vector3, kPartCount> positions{};
    for (std::size_t i = 0; i < kPartCount; ++i) {
        const PartDefinition& part = layout.parts[i];
        positions[i] = part.parent >= 0
            ? Vector3Add(positions[static_cast<std::size_t>(part.parent)], part.translation)
            : part.translation;
    }

    const PartDefinition& head = layout.parts[static_cast<std::size_t>(PartId::Head)];
    const Vector3 headPosition = positions[static_cast<std::size_t>(PartId::Head)];

    // The character stands on y = 0 by construction.
    out.standingHeight = headPosition.y + head.scale.y;
    out.headHeight = head.scale.y * 2.0f;
    out.headsTall = out.headHeight > 0.0f ? out.standingHeight / out.headHeight : 0.0f;

    const Vector3 shoulderLeft = positions[static_cast<std::size_t>(PartId::ShoulderLeft)];
    const Vector3 shoulderRight = positions[static_cast<std::size_t>(PartId::ShoulderRight)];
    const Vector3 hipLeft = positions[static_cast<std::size_t>(PartId::HipLeft)];
    const Vector3 hipRight = positions[static_cast<std::size_t>(PartId::HipRight)];
    const Vector3 handLeft = positions[static_cast<std::size_t>(PartId::HandLeft)];
    const Vector3 ankleLeft = positions[static_cast<std::size_t>(PartId::AnkleLeft)];

    const PartDefinition& deltoid = layout.parts[static_cast<std::size_t>(PartId::ShoulderLeft)];
    const PartDefinition& thigh = layout.parts[static_cast<std::size_t>(PartId::ThighLeft)];

    out.shoulderSpan = std::fabs(shoulderLeft.x - shoulderRight.x) + deltoid.scale.x * 2.0f;
    out.hipSpan = std::fabs(hipLeft.x - hipRight.x) + thigh.scale.x * 2.0f;
    out.shoulderHipRatio = out.hipSpan > 0.0f ? out.shoulderSpan / out.hipSpan : 0.0f;
    out.legLength = hipLeft.y - ankleLeft.y;
    out.legHeightRatio = out.standingHeight > 0.0f ? out.legLength / out.standingHeight : 0.0f;

    // Arm span if the arms were extended sideways: shoulder offset plus the
    // whole shoulder-to-hand chain on both sides.
    const float armLength = Vector3Distance(shoulderLeft, handLeft);
    out.armSpan = 2.0f * (std::fabs(shoulderLeft.x) + armLength);
    out.armHeightRatio = out.standingHeight > 0.0f ? out.armSpan / out.standingHeight : 0.0f;
}

} // namespace

CharacterBuilder::CharacterBuilder(const CharacterDefinition& definition)
    : definition_(definition)
{
    layout_.parts = kBaseParts;
    ApplyProportions(layout_, definition_);
    AssignSegmentRoles(layout_);
    BuildAttachmentPoints(layout_);
    ComputeProportionAudit(layout_, proportions_);
}

const CharacterDefinition& CharacterBuilder::Definition() const
{
    return definition_;
}

const CharacterRigLayout& CharacterBuilder::Layout() const
{
    return layout_;
}

const CharacterProportionAudit& CharacterBuilder::ProportionAudit() const
{
    return proportions_;
}

Mesh CharacterBuilder::BuildMesh(MeshSlot slot) const
{
    ProceduralMeshBuilder builder;
    const MeshQuality& quality = definition_.quality;

    switch (slot) {
    case MeshSlot::Ellipsoid:
        builder.AppendEllipsoid({0.0f, 0.0f, 0.0f},
                                {1.0f, 1.0f, 1.0f},
                                quality.sphereRings,
                                quality.sphereSlices);
        break;
    case MeshSlot::Limb:
    {
        // Capsule-like profile: the ends taper to a small radius so the cap
        // discs are tiny and the silhouette reads as one rounded volume.
        const std::array<LoftSection, 7> sections{{
            {-0.50f, 0.55f, 0.55f, 0.0f, 0.0f},
            {-0.46f, 0.76f, 0.76f, 0.0f, 0.0f},
            {-0.34f, 0.92f, 0.92f, 0.0f, 0.0f},
            {0.00f, 1.00f, 1.00f, 0.0f, 0.0f},
            {0.34f, 0.92f, 0.92f, 0.0f, 0.0f},
            {0.46f, 0.76f, 0.76f, 0.0f, 0.0f},
            {0.50f, 0.55f, 0.55f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.limbSegments, true, true);
        break;
    }
    case MeshSlot::Torso:
    {
        // Rib cage: widest and deepest around the upper chest, narrowing to
        // the waist below and to the neck base above. Upper sections drift
        // forward (negative Z) so the chest carries volume over the sternum.
        const std::array<LoftSection, 7> sections{{
            {-0.50f, 0.66f, 0.50f, 0.0f, 0.0f},
            {-0.34f, 0.72f, 0.53f, 0.0f, 0.0f},
            {-0.16f, 0.82f, 0.58f, 0.0f, -0.005f},
            {0.04f, 0.94f, 0.65f, 0.0f, -0.012f},
            {0.24f, 1.02f, 0.71f, 0.0f, -0.016f},
            {0.42f, 0.92f, 0.60f, 0.0f, -0.008f},
            {0.50f, 0.76f, 0.50f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.torsoSegments, true, true);
        break;
    }
    case MeshSlot::Abdomen:
    {
        const std::array<LoftSection, 5> sections{{
            {-0.50f, 0.88f, 0.74f, 0.0f, 0.0f},
            {-0.25f, 0.92f, 0.78f, 0.0f, 0.0f},
            {0.00f, 0.90f, 0.76f, 0.0f, 0.0f},
            {0.25f, 0.86f, 0.72f, 0.0f, 0.0f},
            {0.50f, 0.82f, 0.68f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.torsoSegments, true, true);
        break;
    }
    case MeshSlot::PelvisBody:
    {
        const std::array<LoftSection, 5> sections{{
            {-0.50f, 0.95f, 0.82f, 0.0f, 0.0f},
            {-0.20f, 1.02f, 0.88f, 0.0f, 0.0f},
            {0.10f, 0.95f, 0.82f, 0.0f, 0.0f},
            {0.35f, 0.86f, 0.76f, 0.0f, 0.0f},
            {0.50f, 0.80f, 0.72f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.torsoSegments, true, true);
        break;
    }
    case MeshSlot::Collar:
    {
        // Open yoke over the clavicles: wide enough to bridge both shoulders.
        const std::array<LoftSection, 4> sections{{
            {-0.50f, 1.00f, 0.82f, 0.0f, 0.0f},
            {-0.10f, 1.05f, 0.86f, 0.0f, 0.0f},
            {0.20f, 1.10f, 0.88f, 0.0f, 0.0f},
            {0.50f, 1.18f, 0.92f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.clothSegments, false, false);
        break;
    }
    case MeshSlot::Deltoid:
    {
        // Shoulder cap: broad at the top where it merges into the chest,
        // tapering into the upper arm below.
        const std::array<LoftSection, 6> sections{{
            {-0.50f, 0.55f, 0.55f, 0.0f, 0.0f},
            {-0.38f, 0.72f, 0.70f, 0.0f, 0.0f},
            {-0.10f, 0.88f, 0.82f, 0.0f, 0.0f},
            {0.20f, 1.00f, 0.92f, 0.0f, 0.0f},
            {0.38f, 0.92f, 0.86f, 0.0f, 0.0f},
            {0.50f, 0.70f, 0.66f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.limbSegments, true, true);
        break;
    }
    case MeshSlot::ClothPanel:
    {
        const std::array<LoftSection, 5> sections{{
            {-0.50f, 0.65f, 0.06f, 0.0f, 0.0f},
            {-0.25f, 0.58f, 0.06f, 0.0f, 0.0f},
            {0.00f, 0.52f, 0.055f, 0.0f, 0.0f},
            {0.25f, 0.44f, 0.05f, 0.0f, 0.0f},
            {0.50f, 0.36f, 0.045f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.clothSegments, true, true);
        break;
    }
    case MeshSlot::SashBand:
    {
        const std::array<LoftSection, 3> sections{{
            {-0.50f, 1.00f, 0.82f, 0.0f, 0.0f},
            {0.00f, 1.02f, 0.84f, 0.0f, 0.0f},
            {0.50f, 1.00f, 0.82f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.clothSegments, false, false);
        break;
    }
    case MeshSlot::Boot:
    {
        const std::array<LoftSection, 6> sections{{
            {-0.65f, 0.42f, 0.46f, 0.0f, 0.0f},
            {-0.20f, 0.48f, 0.50f, 0.0f, 0.0f},
            {0.25f, 0.42f, 0.44f, 0.0f, 0.0f},
            {0.50f, 0.36f, 0.38f, 0.0f, 0.0f},
            {0.80f, 0.32f, 0.34f, 0.0f, 0.0f},
            {1.10f, 0.28f, 0.30f, 0.0f, 0.0f},
        }};
        builder.AppendLoft(sections.data(), sections.size(), quality.bootSegments, false, true);
        builder.AppendEllipsoid({0.0f, -0.62f, -0.45f},
                                {0.52f, 0.28f, 0.85f},
                                math::Max(quality.sphereRings / 2, 6),
                                math::Max(quality.sphereSlices / 2, 8));
        break;
    }
    case MeshSlot::Count:
        break;
    }

    return builder.Build();
}

const char* PartIdName(PartId id)
{
    switch (id) {
    case PartId::Root: return "Root";
    case PartId::Pelvis: return "Pelvis";
    case PartId::Spine: return "Spine";
    case PartId::Chest: return "Chest";
    case PartId::TorsoCoat: return "Torso Coat";
    case PartId::Abdomen: return "Abdomen";
    case PartId::PelvisBody: return "Pelvis Body";
    case PartId::Collar: return "Collar";
    case PartId::LapelLeft: return "Lapel Left";
    case PartId::LapelRight: return "Lapel Right";
    case PartId::Neck: return "Neck";
    case PartId::Head: return "Head";
    case PartId::HairCap: return "Hair Cap";
    case PartId::HairBun: return "Hair Bun";
    case PartId::HairPin: return "Hair Pin";
    case PartId::HairTail: return "Hair Tail";
    case PartId::ShoulderLeft: return "Shoulder Left";
    case PartId::UpperArmLeft: return "Upper Arm Left";
    case PartId::ElbowLeft: return "Elbow Left";
    case PartId::ForearmLeft: return "Forearm Left";
    case PartId::CuffLeft: return "Cuff Left";
    case PartId::HandLeft: return "Hand Left";
    case PartId::ShoulderRight: return "Shoulder Right";
    case PartId::UpperArmRight: return "Upper Arm Right";
    case PartId::ElbowRight: return "Elbow Right";
    case PartId::ForearmRight: return "Forearm Right";
    case PartId::CuffRight: return "Cuff Right";
    case PartId::HandRight: return "Hand Right";
    case PartId::SashBand: return "Sash Band";
    case PartId::SashKnot: return "Sash Knot";
    case PartId::SashTailLeft: return "Sash Tail Left";
    case PartId::SashTailRight: return "Sash Tail Right";
    case PartId::SkirtOuter: return "Skirt Outer";
    case PartId::SkirtHem: return "Skirt Hem";
    case PartId::SkirtPanelFrontLeft: return "Skirt Panel Front Left";
    case PartId::SkirtPanelFrontRight: return "Skirt Panel Front Right";
    case PartId::SkirtPanelSideLeft: return "Skirt Panel Side Left";
    case PartId::SkirtPanelSideRight: return "Skirt Panel Side Right";
    case PartId::SkirtPanelBack: return "Skirt Panel Back";
    case PartId::HipLeft: return "Hip Left";
    case PartId::ThighLeft: return "Thigh Left";
    case PartId::KneeLeft: return "Knee Left";
    case PartId::ShinLeft: return "Shin Left";
    case PartId::AnkleLeft: return "Ankle Left";
    case PartId::BootLeft: return "Boot Left";
    case PartId::HipRight: return "Hip Right";
    case PartId::ThighRight: return "Thigh Right";
    case PartId::KneeRight: return "Knee Right";
    case PartId::ShinRight: return "Shin Right";
    case PartId::AnkleRight: return "Ankle Right";
    case PartId::BootRight: return "Boot Right";
    case PartId::PectoralLeft: return "Pectoral Left";
    case PartId::PectoralRight: return "Pectoral Right";
    case PartId::Sternum: return "Sternum";
    case PartId::Count: break;
    }
    return "Unknown";
}
