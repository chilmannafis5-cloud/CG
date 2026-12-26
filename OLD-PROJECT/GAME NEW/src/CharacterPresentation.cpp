#include "CharacterPresentation.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "Biomechanics.hpp"
#include "CharacterBuilder.hpp"
#include "CollisionWorld.hpp"
#include "MathSmoothing.hpp"
#include "Player.hpp"
#include "ProceduralMesh.hpp"
#include "RotationMath.hpp"
#include "raymath.h"

namespace {



struct PartPose {
    Vector3 translation{};
    Vector3 rotation{};
    Vector3 meshScale{1.0f, 1.0f, 1.0f};
};

using Pose = std::array<PartPose, kPartCount>;

constexpr std::size_t kCombatIntentCount = static_cast<std::size_t>(CombatIntent::Count);

struct MotionContext {
    const PlayerRenderSnapshot& snapshot;
    const CharacterPresentationConfig& config;
    const CombatPresentationInput& combat;
    const std::array<float, kCombatIntentCount>& intentWeights;
    const BodyMechanicsState& mechanics;

    Vector3 impactOffset{};
    Vector3 hitDirection{};
    AttackPhaseWeights attackPhases{};
    float attackFlow = 0.0f;
    Vector3 smoothedAcceleration{};
    float impactEnergy = 0.0f;
    float guardBrokenBlend = 0.0f;
    float guardPressureBlend = 0.0f;
    float hitReaction = 0.0f;
    float hitWhip = 0.0f;
    float idle = 1.0f;
    float stride = 0.0f;
    float sprint = 0.0f;
    float slow = 0.0f;
    float air = 0.0f;
    float landing = 0.0f;
    float turn = 0.0f;
    float gait = 0.0f;
    float gaitAbs = 0.0f;
    float breathe = 0.0f;
    float dodgeArc = 0.0f;
    float stopSettle = 0.0f;
    float localForwardSpeed = 0.0f;
    float localRightSpeed = 0.0f;
    float localForwardAcceleration = 0.0f;
    float localRightAcceleration = 0.0f;
    float forwardSpeedNormalized = 0.0f;
    float rightSpeedNormalized = 0.0f;
    float forwardAccelNormalized = 0.0f;
    float rightAccelNormalized = 0.0f;
    float time = 0.0f;
};

PartPose& Part(Pose& pose, PartId id)
{
    return pose[static_cast<std::size_t>(id)];
}

float IntentWeight(const MotionContext& context, CombatIntent intent)
{
    return context.intentWeights[static_cast<std::size_t>(intent)];
}

Vector3 ForwardFromYaw(float yaw)
{
    return {-std::sin(yaw), 0.0f, -std::cos(yaw)};
}

Vector3 RightFromYaw(float yaw)
{
    return {std::cos(yaw), 0.0f, -std::sin(yaw)};
}

// Flat, soft contact shadow. It has no side walls or depth volume, unlike a
// scaled cylinder, so it reads as a shadow rather than a dark puck.
void DrawSoftContactShadow(Vector3 center, float radius, float opacity, int segments)
{
    if (radius <= 0.0f || opacity <= 0.0f) {
        return;
    }

    const int segmentCount = math::Max(segments, 8);
    constexpr int kLayerCount = 4;
    constexpr float kEllipseDepth = 0.72f;

    BeginBlendMode(BLEND_ALPHA);
    for (int layer = 0; layer < kLayerCount; ++layer) {
        const float layerT = static_cast<float>(layer + 1) / static_cast<float>(kLayerCount);
        const float layerRadius = radius * (1.0f - 0.55f * layerT);
        const float alpha = opacity * (0.22f + 0.10f * layerT);
        const float y = center.y + 0.002f + 0.0015f * static_cast<float>(layer);
        const Color color = Fade(BLACK, alpha);

        for (int segment = 0; segment < segmentCount; ++segment) {
            const float angle0 = math::kTwoPi * static_cast<float>(segment) / static_cast<float>(segmentCount);
            const float angle1 = math::kTwoPi * static_cast<float>(segment + 1) / static_cast<float>(segmentCount);
            const Vector3 p0{
                center.x + std::cos(angle0) * layerRadius,
                y,
                center.z + std::sin(angle0) * layerRadius * kEllipseDepth};
            const Vector3 p1{
                center.x + std::cos(angle1) * layerRadius,
                y,
                center.z + std::sin(angle1) * layerRadius * kEllipseDepth};
            DrawTriangle3D({center.x, y, center.z}, p1, p0, color);
        }
    }
    EndBlendMode();
}

// Body-role synthesis functions. Each role consumes the immutable mechanical
// state and contributes its part of the pose. Later roles can read earlier
// parent rotations, which makes compensation explicit rather than incidental.
void ApplyPelvisRole(Pose& pose, const MotionContext& context, const BodyMechanicsState& mechanics)
{
    const CharacterPresentationConfig& config = context.config;
    const CultivationMotionConfig& cultivation = config.cultivation;
    const LocomotionBiomechanicsConfig& biomechanics = config.biomechanics;

    PartPose& pelvis = Part(pose, PartId::Pelvis);
    pelvis.translation.y += context.gaitAbs
            * (config.pelvisBobWalk * context.stride + config.pelvisBobSprint * context.sprint)
            * cultivation.postureIntensity
        - mechanics.verticalLoad * biomechanics.supportCompression
        - context.landing * 0.085f * cultivation.landingRecovery
        - context.dodgeArc * 0.045f * cultivation.dodgePose
        - context.stopSettle * biomechanics.stopSettleDrop
        - mechanics.channels[MotionChannel::Breathing]
            * biomechanics.idleBreathTransfer
            * cultivation.breathingAmplitude
            * context.idle;
    // Weight commitment: the pelvis travels over the loaded foot instead of
    // staying centered above both.
    pelvis.translation.x += mechanics.weightShift * (biomechanics.pelvisDrive
            + biomechanics.supportHipShift)
        + std::sin(context.time * 0.70f)
            * biomechanics.idleWeightShift
            * context.idle
            * cultivation.idleMotion;
    // The hips bank into a turn first; the chest follows (see ApplyChestRole)
    // and the head counter-banks to keep the gaze level.
    pelvis.rotation.z += context.gait * config.pelvisSway * context.stride * cultivation.postureIntensity
        + mechanics.weightShift * biomechanics.pelvisDrive
        + context.turn * biomechanics.turnBankPelvis;
    pelvis.rotation.y += -context.gait * 0.060f * context.stride + context.turn * 0.050f;
}

void ApplyChestRole(Pose& pose, const MotionContext& context, const BodyMechanicsState& mechanics)
{
    const CharacterPresentationConfig& config = context.config;
    const CultivationMotionConfig& cultivation = config.cultivation;
    const LocomotionBiomechanicsConfig& biomechanics = config.biomechanics;

    PartPose& spine = Part(pose, PartId::Spine);
    PartPose& chest = Part(pose, PartId::Chest);

    const float locomotionLean = config.torsoLeanWalk * context.stride
        + config.torsoLeanSprint * context.sprint * cultivation.sprintPosture
        + config.torsoLeanAir * context.air
        + config.torsoLeanDodge * context.dodgeArc * cultivation.dodgePose
        + config.torsoLeanLanding * context.landing * cultivation.landingRecovery;
    // Acceleration leans the mass into the move (forward is -Z, so a forward
    // lean is a negative X rotation); braking brings the torso upright over
    // the settling base.
    const float accelerationLean = context.forwardAccelNormalized
        * biomechanics.accelerationLeanGain;

    spine.rotation.x += -locomotionLean
        - accelerationLean
        + mechanics.braking * biomechanics.brakingUpright
        + cultivation.slowTorsoUpright * context.slow
        + mechanics.anticipation * biomechanics.anticipationStrength
        - mechanics.followThrough * biomechanics.followThroughStrength
        - mechanics.channels[MotionChannel::Momentum] * biomechanics.momentumInfluence;
    spine.rotation.y += context.gait * config.torsoTwistWalk * context.stride
            * math::Lerp(1.0f, cultivation.sprintStrideScale, context.sprint)
        + mechanics.torsoTwist * config.torsoTwistTurn;
    spine.rotation.z += -context.gait * 0.025f * context.stride
        + context.turn * biomechanics.turnBank;

    // Cross-segment stabilization is owned by the connected-trunk solver after
    // every layer has contributed. Doing it here would act on stale values.
    chest.rotation.x += mechanics.recovery * biomechanics.recoveryGain;
}

void ApplyHeadRole(Pose& pose, const MotionContext& context, const BodyMechanicsState& mechanics)
{
    const LocomotionBiomechanicsConfig& biomechanics = context.config.biomechanics;
    PartPose& head = Part(pose, PartId::Head);

    head.rotation.y += mechanics.channels[MotionChannel::Look] * biomechanics.headOrientation
        - context.gait * 0.030f * context.stride;
    // The gaze stays level while the body banks through a turn.
    head.rotation.z -= context.turn * biomechanics.turnBank * biomechanics.turnBankHeadCounter;
}

void ApplyShoulderRole(Pose& pose, const MotionContext& context, const BodyMechanicsState& mechanics)
{
    const LocomotionBiomechanicsConfig& biomechanics = context.config.biomechanics;
    const float balance = mechanics.channels[MotionChannel::Balance];
    const float momentum = mechanics.channels[MotionChannel::Momentum];

    PartPose& shoulderLeft = Part(pose, PartId::ShoulderLeft);
    PartPose& shoulderRight = Part(pose, PartId::ShoulderRight);

    shoulderLeft.rotation.z += -balance * biomechanics.shoulderMomentum;
    shoulderRight.rotation.z += -balance * biomechanics.shoulderMomentum;
    shoulderLeft.rotation.x += momentum * biomechanics.shoulderMomentum;
    shoulderRight.rotation.x += momentum * biomechanics.shoulderMomentum;

    shoulderLeft.rotation.z += -0.10f - 0.16f * context.stride - 0.28f * context.sprint
        - 0.42f * context.air - 0.25f * context.dodgeArc;
    shoulderRight.rotation.z += 0.10f + 0.16f * context.stride + 0.28f * context.sprint
        + 0.42f * context.air + 0.25f * context.dodgeArc;
}

void ApplyArmRole(Pose& pose, const MotionContext& context, const BodyMechanicsState& mechanics)
{
    const CharacterPresentationConfig& config = context.config;
    const CultivationMotionConfig& cultivation = config.cultivation;
    const LocomotionBiomechanicsConfig& biomechanics = config.biomechanics;

    const float grounded = 1.0f - context.air;
    // Slow steps shorten the arm swing; sprint opens the shoulders.
    const float strideScale = math::Lerp(1.0f, cultivation.slowStrideScale, context.slow);
    const float armSwing = context.gait
        * (config.armSwingWalk * context.stride * strideScale + config.armSwingSprint * context.sprint)
        * biomechanics.armCounterbalance
        * grounded;

    Part(pose, PartId::ShoulderLeft).rotation.x += -armSwing
        - cultivation.sprintShoulderDrive * context.sprint
        + config.armAirRaise * context.air
        - config.armDodgeSweep * context.dodgeArc * cultivation.dodgePose;
    Part(pose, PartId::ShoulderRight).rotation.x += armSwing
        - cultivation.sprintShoulderDrive * context.sprint
        + config.armAirRaise * context.air
        - config.armDodgeSweep * context.dodgeArc * cultivation.dodgePose;

    Part(pose, PartId::ElbowLeft).rotation.x += (config.elbowBendWalk * context.stride
        + config.elbowBendSprint * context.sprint
        + math::Max(0.0f, -context.gait) * 0.15f * context.stride) * grounded
        + config.elbowAirBend * context.air;
    Part(pose, PartId::ElbowRight).rotation.x += (config.elbowBendWalk * context.stride
        + config.elbowBendSprint * context.sprint
        + math::Max(0.0f, context.gait) * 0.15f * context.stride) * grounded
        + config.elbowAirBend * context.air;

    const float momentum = mechanics.channels[MotionChannel::Momentum];
    Part(pose, PartId::ElbowLeft).rotation.x += momentum * biomechanics.momentumInfluence;
    Part(pose, PartId::ElbowRight).rotation.x += momentum * biomechanics.momentumInfluence;
}

void ApplyLegRole(Pose& pose, const MotionContext& context, const BodyMechanicsState& mechanics)
{
    const CharacterPresentationConfig& config = context.config;
    const CultivationMotionConfig& cultivation = config.cultivation;
    const LocomotionBiomechanicsConfig& biomechanics = config.biomechanics;

    const float grounded = 1.0f - context.air;
    // Lighter feet at slow speeds: a shorter swing keeps the steps soft.
    const float strideScale = math::Lerp(1.0f, cultivation.slowStrideScale, context.slow);
    const float legSwing = context.gait
        * (config.legSwingWalk * context.stride * strideScale
           + config.legSwingSprint * context.sprint)
        * biomechanics.legPropulsion
        * grounded;

    PartPose& hipLeft = Part(pose, PartId::HipLeft);
    PartPose& hipRight = Part(pose, PartId::HipRight);
    hipLeft.rotation.x += legSwing + 0.14f * context.air + 0.35f * context.dodgeArc;
    hipRight.rotation.x += -legSwing + 0.14f * context.air + 0.25f * context.dodgeArc;

    // Braking and stop-and-go load both knees before the stance settles.
    const float brakeAbsorb = mechanics.braking * biomechanics.brakingKneeAbsorb
        + context.stopSettle * biomechanics.stopSettleKnee;

    PartPose& kneeLeft = Part(pose, PartId::KneeLeft);
    PartPose& kneeRight = Part(pose, PartId::KneeRight);
    kneeLeft.rotation.x -= (mechanics.swingLeft
            * (config.kneeLiftWalk * context.stride + config.kneeLiftSprint * context.sprint
               + biomechanics.swingClearance)
        + mechanics.supportLeft * biomechanics.supportCompression * context.stride) * grounded
        + config.kneeAirTuck * context.air
        + config.kneeLandingBend * context.landing
        + cultivation.slowKneeBend * context.slow
        + brakeAbsorb;
    kneeRight.rotation.x -= (mechanics.swingRight
            * (config.kneeLiftWalk * context.stride + config.kneeLiftSprint * context.sprint
               + biomechanics.swingClearance)
        + mechanics.supportRight * biomechanics.supportCompression * context.stride) * grounded
        + config.kneeAirTuck * context.air
        + config.kneeLandingBend * context.landing
        + cultivation.slowKneeBend * context.slow
        + brakeAbsorb;
}

void ApplyFootRole(Pose& pose, const MotionContext& context, const BodyMechanicsState& mechanics)
{
    const CharacterPresentationConfig& config = context.config;
    const LocomotionBiomechanicsConfig& biomechanics = config.biomechanics;
    PartPose& kneeLeft = Part(pose, PartId::KneeLeft);
    PartPose& kneeRight = Part(pose, PartId::KneeRight);
    PartPose& ankleLeft = Part(pose, PartId::AnkleLeft);
    PartPose& ankleRight = Part(pose, PartId::AnkleRight);

    ankleLeft.rotation.x -= kneeLeft.rotation.x * config.ankleCompensation;
    ankleRight.rotation.x -= kneeRight.rotation.x * config.ankleCompensation;

    const float grounded = 1.0f - context.air;
    ankleLeft.rotation.x += (mechanics.swingLeft * biomechanics.heelStrike * context.stride
        - mechanics.supportLeft * biomechanics.toeOff * context.stride) * grounded;
    ankleRight.rotation.x += (mechanics.swingRight * biomechanics.heelStrike * context.stride
        - mechanics.supportRight * biomechanics.toeOff * context.stride) * grounded;

    // Contact priority: the support ankle is kept flat under the whole leg so
    // the sole reads as planted rather than toe-dragging.
    ankleLeft.rotation.x -= Part(pose, PartId::HipLeft).rotation.x
        * biomechanics.contactAnkleCompensation * mechanics.supportLeft * grounded;
    ankleRight.rotation.x -= Part(pose, PartId::HipRight).rotation.x
        * biomechanics.contactAnkleCompensation * mechanics.supportRight * grounded;

    const float balance = mechanics.channels[MotionChannel::Balance];
    ankleLeft.rotation.z += balance * biomechanics.footPlant;
    ankleRight.rotation.z += balance * biomechanics.footPlant;
}

// Layer 1: biomechanical locomotion synthesis. Analysis produces an immutable
// BodyMechanicsState; segment roles then propagate pelvis -> chest -> head ->
// shoulders -> arms -> legs -> feet.
void ApplyLocomotionLayer(Pose& pose, const MotionContext& context)
{
    const BodyMechanicsState& mechanics = context.mechanics;
    ApplyPelvisRole(pose, context, mechanics);
    ApplyChestRole(pose, context, mechanics);
    ApplyHeadRole(pose, context, mechanics);
    ApplyShoulderRole(pose, context, mechanics);
    ApplyArmRole(pose, context, mechanics);
    ApplyLegRole(pose, context, mechanics);
    ApplyFootRole(pose, context, mechanics);
}

// --- Combat posture synthesis ---------------------------------------------
//
// The combat layer follows the functional structure of a Souls-style moveset.
// Every action has an opening (telegraph), a signal (the last tell before the
// arc is live), an active phase, an end pose (follow-through), and a return
// (recovery window). Intent weights are damped in Update(), so state changes
// preserve momentum instead of snapping. Within an action the segments
// overlap: the hips lead, the spine follows, and the chest and head settle
// late. The connected-trunk solver runs afterwards and remains the single
// owner of cross-segment coherence.

struct AttackShape {
    float coil = 0.0f;
    float tell = 0.0f;
    float swing = 0.0f;
    float extend = 0.0f;
    float settle = 0.0f;
};

AttackShape ShapeFromWeights(const AttackPhaseWeights& weights)
{
    AttackShape shape;
    shape.coil = math::Saturate(weights.opening + weights.signal * 0.55f);
    shape.tell = weights.signal;
    shape.swing = weights.active;
    shape.extend = weights.endPose;
    shape.settle = weights.recovery;
    return shape;
}

// Ready stance: grounded and committed, not a symmetric rest pose. Hips are
// sunk, the knees carry the load, the lead foot is forward, and the weight sits
// over the rear leg. The wuxia direction keeps the head line calm and the
// chest open instead of hunched.
void ApplyReadyStance(Pose& pose, const MotionContext& context)
{
    const CultivationMotionConfig& cultivation = context.config.cultivation;
    const CombatPresentationTuning& combat = context.config.combat;
    const LocomotionBiomechanicsConfig& biomechanics = context.config.biomechanics;
    const float ready = IntentWeight(context, CombatIntent::Ready);
    if (ready <= 0.0f) {
        return;
    }
    const float posture = cultivation.postureIntensity;

    Part(pose, PartId::Pelvis).translation.y -= cultivation.readyCrouch * ready * posture;
    Part(pose, PartId::Pelvis).translation.x += cultivation.readyWeightShift * ready;
    Part(pose, PartId::Pelvis).rotation.y -= combat.guardHipTurn * 0.35f * ready;
    Part(pose, PartId::Spine).rotation.x += cultivation.readyTorsoOpen * ready;
    Part(pose, PartId::Spine).rotation.y += combat.guardHipTurn * 0.50f * ready;
    Part(pose, PartId::Head).rotation.y += combat.guardHipTurn * 0.25f * ready;
    Part(pose, PartId::ShoulderLeft).rotation.x -= cultivation.readyArmLift * ready;
    Part(pose, PartId::ShoulderRight).rotation.x -= cultivation.readyLeadArm * ready;
    Part(pose, PartId::ShoulderLeft).rotation.z -= combat.readyGuardSpread * ready;
    Part(pose, PartId::ShoulderRight).rotation.z += combat.readyGuardSpread * ready;
    Part(pose, PartId::ElbowLeft).rotation.x += combat.readyElbowBend * ready;
    Part(pose, PartId::ElbowRight).rotation.x += combat.readyElbowBend * 0.65f * ready;
    Part(pose, PartId::HipLeft).rotation.x += cultivation.readyLeadStance * ready;
    Part(pose, PartId::HipRight).rotation.x -= cultivation.readyLeadStance * 0.55f * ready;
    Part(pose, PartId::HipLeft).rotation.z -= cultivation.readyStanceWidth * ready;
    Part(pose, PartId::HipRight).rotation.z += cultivation.readyStanceWidth * ready;
    Part(pose, PartId::KneeLeft).rotation.x -= (cultivation.readyCrouch * 2.0f
        + biomechanics.idleStanceKnee) * ready;
    Part(pose, PartId::KneeRight).rotation.x -= (cultivation.readyCrouch * 2.0f
        + biomechanics.idleStanceKnee * 0.7f) * ready;
}

// Guard: a braced block. Weight is on the rear leg, the lead foot is forward,
// the hips sink under pressure, and the shoulders raise into the weapon line.
// A broken guard opens the chest and throws the arms wide before it decays.
void ApplyGuardPose(Pose& pose, const MotionContext& context)
{
    const CultivationMotionConfig& cultivation = context.config.cultivation;
    const CombatPresentationTuning& combat = context.config.combat;
    const float guard = IntentWeight(context, CombatIntent::Guard);
    const float guardStrength = math::Saturate(context.combat.guardStrength);
    const float brace = guard * guardStrength;
    const float posture = cultivation.postureIntensity;

    const float broken = context.guardBrokenBlend;

    Part(pose, PartId::Pelvis).translation.y -= combat.guardCrouch * guard * posture;
    Part(pose, PartId::Pelvis).translation.z -= combat.guardWeightCommit * guard;
    Part(pose, PartId::Spine).rotation.x += combat.guardStanceLean * guard * 0.5f;
    Part(pose, PartId::Spine).rotation.y += combat.guardHipTurn * guard;
    Part(pose, PartId::Pelvis).rotation.y -= combat.guardHipTurn * 0.65f * guard;
    Part(pose, PartId::Head).rotation.y -= combat.guardHipTurn * 0.45f * guard;
    Part(pose, PartId::HipLeft).rotation.x += combat.guardLeadFoot * guard;
    Part(pose, PartId::HipRight).rotation.x -= combat.guardLeadFoot * 0.50f * guard;
    Part(pose, PartId::KneeLeft).rotation.x -= combat.guardLeadFoot * 0.80f * guard;
    Part(pose, PartId::KneeRight).rotation.x -= combat.guardLeadFoot * 0.45f * guard;
    Part(pose, PartId::ShoulderLeft).rotation.x -= combat.guardArmRaise * guard;
    Part(pose, PartId::ShoulderRight).rotation.x -= combat.guardArmRaise * 0.78f * guard;
    Part(pose, PartId::ShoulderLeft).rotation.z -= combat.readyGuardSpread * guard;
    Part(pose, PartId::ShoulderRight).rotation.z += combat.readyGuardSpread * guard;
    Part(pose, PartId::ElbowLeft).rotation.x += combat.guardElbowBend * guard;
    Part(pose, PartId::ElbowRight).rotation.x += combat.guardElbowBend * 0.82f * guard;
    Part(pose, PartId::KneeLeft).rotation.x -= combat.impactKneeBend * guard;
    Part(pose, PartId::KneeRight).rotation.x -= combat.impactKneeBend * guard;
    Part(pose, PartId::ElbowLeft).rotation.x += combat.guardElbowBend * brace * 0.18f;
    Part(pose, PartId::ElbowRight).rotation.x += combat.guardElbowBend * brace * 0.15f;

    // Guard break: the line collapses outward from the chest.
    Part(pose, PartId::Pelvis).rotation.x += combat.guardBrokenRecoil * 0.15f * broken;
    Part(pose, PartId::Spine).rotation.x += combat.guardBrokenRecoil * 0.45f * broken;
    Part(pose, PartId::Chest).rotation.x += combat.guardBrokenRecoil * 0.40f * broken;
    Part(pose, PartId::ShoulderLeft).rotation.z -= combat.guardBrokenArmSpread * broken;
    Part(pose, PartId::ShoulderRight).rotation.z += combat.guardBrokenArmSpread * broken;
    Part(pose, PartId::Head).rotation.x += combat.guardBrokenRecoil * 0.35f * broken
        * cultivation.calmHead;
    Part(pose, PartId::KneeLeft).rotation.x -= combat.staggerKneeBend * 0.55f * broken;
    Part(pose, PartId::KneeRight).rotation.x -= combat.staggerKneeBend * 0.45f * broken;
}

// Attack: the five-phase structure with per-segment phase offsets. The pelvis
// samples the phase ahead of the trunk, the chest behind it, and the head last,
// so the strike travels up the body and the recovery settles from the hips
// upward. Every phase contributes a distinct silhouette.
void ApplyAttackPose(Pose& pose, const MotionContext& context)
{
    const AttackPresentationTuning& attack = context.config.combat.attack;
    const float attackWeight = IntentWeight(context, CombatIntent::Attack);
    const float intensity = math::Saturate(context.combat.actionIntensity);
    const float amplitude = attackWeight * intensity;
    if (amplitude <= 0.0f) {
        return;
    }

    const float phase = math::Saturate(context.combat.actionPhase);
    const AttackShape hips = ShapeFromWeights(
        SampleAttackPhases(phase, attack.phases, attack.hipLead));
    const AttackShape trunk = ShapeFromWeights(
        SampleAttackPhases(phase, attack.phases));
    const AttackShape upper = ShapeFromWeights(
        SampleAttackPhases(phase, attack.phases, -attack.chestLag));
    const AttackShape head = ShapeFromWeights(
        SampleAttackPhases(phase, attack.phases, -attack.headLag));

    // Pelvis: loads back, drives through, settles. Local +Z is backward.
    PartPose& pelvis = Part(pose, PartId::Pelvis);
    pelvis.rotation.y += (-hips.coil * attack.pelvisCoilYaw
        + hips.swing * attack.pelvisDriveYaw
        + hips.extend * attack.pelvisFollowYaw) * amplitude;
    pelvis.rotation.x += (hips.coil * 0.05f + hips.swing * 0.06f) * amplitude;
    pelvis.rotation.z += (hips.coil * 0.04f - hips.swing * 0.05f) * amplitude;
    pelvis.translation.z += (hips.coil * attack.pelvisCoilShift
        - hips.swing * attack.pelvisDriveShift
        - hips.extend * attack.pelvisDriveShift * 0.7f) * amplitude;
    pelvis.translation.y -= (hips.coil * attack.pelvisDrop * 0.6f
        + hips.swing * attack.pelvisDrop
        + hips.extend * attack.pelvisDrop) * amplitude;

    // Spine: unwinds after the hips and keeps rotating through the end pose.
    PartPose& spine = Part(pose, PartId::Spine);
    spine.rotation.y += (-trunk.coil * attack.spineCoilYaw
        + trunk.swing * attack.spineDriveYaw
        + trunk.extend * attack.spineFollowYaw) * amplitude;
    spine.rotation.x += (trunk.coil * attack.torsoCoilLean
        - trunk.swing * attack.torsoLean
        + trunk.extend * attack.torsoLean * 0.4f) * amplitude;
    spine.rotation.z += (trunk.coil * 0.03f - trunk.swing * 0.06f) * amplitude;

    // Chest completes the twist.
    PartPose& chest = Part(pose, PartId::Chest);
    chest.rotation.y += (-upper.coil * 0.10f
        + upper.swing * attack.chestDriveYaw
        + upper.extend * attack.chestFollowYaw) * amplitude;
    chest.rotation.x += (-upper.swing * 0.05f + upper.extend * 0.04f) * amplitude;

    // Head: gaze stays on the target through the coil; the strike passes under
    // a stabilized head and the settle arrives last.
    const float trunkYaw = (-trunk.coil * attack.spineCoilYaw
        + trunk.swing * attack.spineDriveYaw
        + trunk.extend * attack.spineFollowYaw
        - upper.coil * 0.10f
        + upper.swing * attack.chestDriveYaw
        + upper.extend * attack.chestFollowYaw) * amplitude;
    PartPose& headPart = Part(pose, PartId::Head);
    headPart.rotation.y += -trunkYaw * attack.gazeKeep
        + (head.swing - head.coil) * attack.headDrive * amplitude;
    headPart.rotation.x += (-head.swing * 0.06f + head.extend * 0.05f) * amplitude;

    // Arms: draw back in the telegraph, extend through the strike, cross at
    // the end pose, and retract during the return.
    Part(pose, PartId::ShoulderRight).rotation.x += (-trunk.coil * attack.armCoil
        + trunk.swing * attack.armDrive
        + trunk.extend * attack.armDrive * 0.35f
        - trunk.settle * 0.10f) * amplitude;
    Part(pose, PartId::ShoulderRight).rotation.z += (trunk.coil * 0.10f
        - trunk.swing * 0.06f) * amplitude;
    Part(pose, PartId::ElbowRight).rotation.x += (trunk.coil * attack.elbowCoil
        - trunk.swing * attack.elbowDrive
        + trunk.extend * attack.elbowDrive * 0.45f) * amplitude;
    Part(pose, PartId::ShoulderLeft).rotation.x += (trunk.coil * attack.offArmCoil
        - trunk.swing * attack.offArmTuck) * amplitude;
    Part(pose, PartId::ShoulderLeft).rotation.z -= (trunk.coil * 0.08f
        + trunk.swing * 0.10f) * amplitude;

    // Legs: the rear leg loads and pushes, the front leg plants and absorbs.
    Part(pose, PartId::HipLeft).rotation.x += (-trunk.coil * 0.05f
        + trunk.swing * attack.frontLegPlant
        + trunk.extend * attack.frontLegPlant * 0.8f) * amplitude;
    Part(pose, PartId::HipRight).rotation.x += (trunk.coil * attack.rearLegLoad
        - trunk.swing * attack.rearLegLoad * 0.6f) * amplitude;
    Part(pose, PartId::KneeLeft).rotation.x -= (trunk.swing * attack.kneeAbsorb * 0.5f
        + trunk.extend * attack.kneeAbsorb) * amplitude;
    Part(pose, PartId::KneeRight).rotation.x -= trunk.coil * attack.rearLegLoad * 0.9f * amplitude;
    Part(pose, PartId::AnkleRight).rotation.x -= trunk.swing * attack.rearHeelLift * amplitude;
}

// Evade: near-zero anticipation. The evasive line is already long in the
// first frames (fast-out), the low center of mass is held, and the late frames
// settle back toward a guarded stance - the vulnerable part of a dodge is its
// back half, so the silhouette is recovered last.
void ApplyEvadePose(Pose& pose, const MotionContext& context)
{
    const CultivationMotionConfig& cultivation = context.config.cultivation;
    const CombatPresentationTuning& combat = context.config.combat;
    const float evade = IntentWeight(context, CombatIntent::Evade);
    const float intensity = math::Saturate(context.combat.actionIntensity);
    const float weight = evade * intensity;
    if (weight <= 0.0f) {
        return;
    }

    const float phase = math::Saturate(context.combat.actionPhase);
    const float extend = 1.0f - std::pow(1.0f - math::Saturate(phase / 0.30f), 3.0f);
    const float settle = math::SmoothStep(
        math::InverseLerp(combat.evadeSettleStart, 1.0f, phase));
    const float arc = extend * (1.0f - 0.70f * settle);
    // The low line follows a smoothstep: the rotational arc may be immediate,
    // but the pelvis translation must not step.
    const float crouch = math::SmoothStep(math::Saturate(phase / 0.35f))
        * (1.0f - 0.55f * settle);

    // Bank into the actual lateral travel when there is one; a straight evade
    // keeps a slight lead-side lean so the line still reads.
    const float lateral = std::fabs(context.rightSpeedNormalized) > 0.05f
        ? math::Clamp(context.rightSpeedNormalized, -1.0f, 1.0f)
        : -0.6f;
    const float bank = lateral * combat.evadeBank;

    Part(pose, PartId::Pelvis).translation.y -= combat.evadeCrouch * crouch * weight;
    Part(pose, PartId::Pelvis).rotation.y += combat.evadeTwist * 0.40f * arc * weight;
    Part(pose, PartId::Pelvis).rotation.z += bank * 0.50f * arc * weight;
    Part(pose, PartId::Spine).rotation.x += -combat.evadeLean * arc * weight
        * cultivation.dodgePose;
    Part(pose, PartId::Spine).rotation.y += combat.evadeTwist * arc * weight;
    Part(pose, PartId::Spine).rotation.z += -bank * arc * weight;
    Part(pose, PartId::Chest).rotation.y += combat.evadeTwist * 0.35f * arc * weight;
    // The head stays level over the bank: the calm wuxia line.
    Part(pose, PartId::Head).rotation.z += bank * 0.60f * arc * weight * cultivation.calmHead;
    Part(pose, PartId::ShoulderLeft).rotation.z -= combat.readyGuardSpread * arc * weight;
    Part(pose, PartId::ShoulderRight).rotation.z += combat.readyGuardSpread * arc * weight;
    Part(pose, PartId::KneeLeft).rotation.x -= combat.evadeKnee * arc * weight;
    Part(pose, PartId::KneeRight).rotation.x -= combat.evadeKnee * 0.85f * arc * weight;
    Part(pose, PartId::AnkleLeft).rotation.x += combat.evadeKnee * 0.55f * arc * weight;
    Part(pose, PartId::AnkleRight).rotation.x += combat.evadeKnee * 0.45f * arc * weight;
}

// Parry: a timed deflection rather than a held block. The lead arm sweeps out
// fast, holds for a beat at the deflect, and returns under control.
void ApplyParryPose(Pose& pose, const MotionContext& context)
{
    const CombatPresentationTuning& combat = context.config.combat;
    const float parry = IntentWeight(context, CombatIntent::Parry);
    const float intensity = math::Saturate(context.combat.actionIntensity);
    const float weight = parry * intensity;
    if (weight <= 0.0f) {
        return;
    }

    const float phase = math::Saturate(context.combat.actionPhase);
    const float holdStart = math::Clamp(combat.parryHoldStart, 0.05f, 0.80f);
    const float holdEnd = math::Clamp(combat.parryHoldEnd, holdStart + 0.05f, 0.95f);
    const float rise = math::SmoothStep(math::InverseLerp(0.0f, holdStart, phase));
    const float fall = 1.0f - math::SmoothStep(math::InverseLerp(holdEnd, 1.0f, phase));
    const float sweep = rise * fall;
    const float snap = std::sin(
        math::Saturate(phase / math::Max(holdEnd, 0.01f)) * math::kPi) * fall;

    Part(pose, PartId::Pelvis).rotation.y -= combat.parryPelvisYaw * sweep * weight;
    Part(pose, PartId::Spine).rotation.y += combat.parryPelvisYaw * 1.40f * sweep * weight;
    Part(pose, PartId::Spine).rotation.x -= 0.05f * sweep * weight;
    Part(pose, PartId::ShoulderLeft).rotation.x -= combat.parrySweep * sweep * weight;
    Part(pose, PartId::ShoulderLeft).rotation.z += combat.parrySweep * 0.80f * sweep * weight;
    Part(pose, PartId::ElbowLeft).rotation.x += combat.parryElbow * snap * weight;
    Part(pose, PartId::HandLeft).rotation.z += combat.parryWrist * snap * weight;
    Part(pose, PartId::ShoulderRight).rotation.x -= 0.10f * sweep * weight;
    Part(pose, PartId::KneeLeft).rotation.x -= 0.08f * sweep * weight;
}

// Stagger: a loss of alignment, not a canned hit reaction. The bend is spread
// pelvis -> spine -> chest so the trunk curves as one body; the chain solver's
// pelvic budget bounds the root share.
void ApplyStaggerPose(Pose& pose, const MotionContext& context)
{
    const CultivationMotionConfig& cultivation = context.config.cultivation;
    const CombatPresentationTuning& combat = context.config.combat;
    const float stagger = IntentWeight(context, CombatIntent::Stagger);

    Part(pose, PartId::Pelvis).rotation.x += combat.staggerLean * 0.20f * stagger;
    Part(pose, PartId::Spine).rotation.x += combat.staggerLean * 0.45f * stagger;
    Part(pose, PartId::Chest).rotation.x += combat.staggerLean * 0.35f * stagger;
    Part(pose, PartId::Spine).rotation.y += combat.staggerTwist * 0.55f * stagger;
    Part(pose, PartId::Chest).rotation.y += combat.staggerTwist * 0.45f * stagger;
    Part(pose, PartId::Head).rotation.x += combat.staggerLean * 0.55f * stagger
        * cultivation.calmHead;
    Part(pose, PartId::KneeLeft).rotation.x -= combat.staggerKneeBend * stagger;
    Part(pose, PartId::KneeRight).rotation.x -= combat.staggerKneeBend * 0.80f * stagger;
    Part(pose, PartId::ShoulderLeft).rotation.z -= combat.staggerArmSpread * stagger;
    Part(pose, PartId::ShoulderRight).rotation.z += combat.staggerArmSpread * stagger;
    Part(pose, PartId::HipLeft).rotation.z -= cultivation.readyStanceWidth * 1.4f * stagger;
    Part(pose, PartId::HipRight).rotation.z += cultivation.readyStanceWidth * 1.4f * stagger;
}

// Recovery: settles toward the ready stance without a hard state reset.
void ApplyRecoveryPose(Pose& pose, const MotionContext& context)
{
    const CombatPresentationTuning& combat = context.config.combat;
    const float recovery = IntentWeight(context, CombatIntent::Recovery);
    const float phase = math::Saturate(context.combat.actionPhase);

    const float recoveryArc = std::sin(phase * math::kPi) * recovery;
    Part(pose, PartId::Spine).rotation.x += combat.recoverySettle * recoveryArc;
    Part(pose, PartId::ShoulderLeft).rotation.x -= combat.recoverySettle * 0.5f * recoveryArc;
    Part(pose, PartId::ShoulderRight).rotation.x -= combat.recoverySettle * 0.5f * recoveryArc;
}

// Layer 2: combat intent. The layer composes a ready stance, guard bracing,
// five-phase attack, evade, parry, stagger, and recovery. It consumes
// presentation intent weights only; the trunk chain stays the single owner of
// cross-segment coherence.
void ApplyCombatLayer(Pose& pose, const MotionContext& context)
{
    ApplyReadyStance(pose, context);
    ApplyGuardPose(pose, context);
    ApplyAttackPose(pose, context);
    ApplyEvadePose(pose, context);
    ApplyParryPose(pose, context);
    ApplyStaggerPose(pose, context);
    ApplyRecoveryPose(pose, context);
}

// Layer 3: additive breathing, idle micro-motion, and hair settle.
void ApplyAdditiveLayer(Pose& pose, const MotionContext& context)
{
    const CharacterPresentationConfig& config = context.config;
    const CultivationMotionConfig& cultivation = config.cultivation;
    const float ready = IntentWeight(context, CombatIntent::Ready);
    const float guard = IntentWeight(context, CombatIntent::Guard);
    const float breathWeight = cultivation.breathingAmplitude * cultivation.idleMotion
        * (context.idle + ready * cultivation.readyBreathScale + guard * 0.35f);

    Part(pose, PartId::Spine).rotation.x += context.breathe * config.idleBreathAmount * breathWeight;
    Part(pose, PartId::Chest).rotation.x += -context.breathe * config.idleBreathAmount * 0.5f * breathWeight;
    Part(pose, PartId::Pelvis).rotation.z += std::sin(context.time * 0.70f)
        * config.idleSwayAmount * context.idle * cultivation.idleMotion;
    Part(pose, PartId::Head).rotation.y += std::sin(context.time * 0.45f)
        * 0.050f * context.idle * cultivation.idleMotion;
    Part(pose, PartId::HairBun).rotation.z += std::sin(context.time * 1.10f)
        * 0.010f * cultivation.idleMotion;
}

// Layer 4: balance. Hip counter-shift and torso/ankle compensation visualize
// the center of mass rather than teleporting the whole character. Velocity and
// acceleration are normalized against the mechanics references so the response
// is independent of the controller's speed and acceleration constants.
void ApplyBalanceLayer(Pose& pose, const MotionContext& context)
{
    const CombatPresentationTuning& combat = context.config.combat;
    const float lateral = context.rightSpeedNormalized * combat.balanceVelocityScale
        + context.rightAccelNormalized * combat.balanceAccelerationScale;
    const float forward = context.forwardSpeedNormalized * combat.balanceVelocityScale
        + context.forwardAccelNormalized * combat.balanceAccelerationScale;

    Part(pose, PartId::Pelvis).translation.x -= lateral * combat.balanceHipCounter;
    Part(pose, PartId::Spine).rotation.z -= lateral;
    Part(pose, PartId::Spine).rotation.x -= forward;
    Part(pose, PartId::Head).rotation.z += lateral * 0.40f;
    Part(pose, PartId::Head).rotation.x += forward * 0.25f;
    Part(pose, PartId::AnkleLeft).rotation.z += lateral * 0.50f;
    Part(pose, PartId::AnkleRight).rotation.z += lateral * 0.50f;
}

// Layer 5: momentum. Acceleration drives anticipation and follow-through;
// deceleration leaves residual alignment instead of snapping back. Values are
// normalized so the lean is a posture, not a function of controller tuning.
void ApplyMomentumLayer(Pose& pose, const MotionContext& context)
{
    const CombatPresentationTuning& combat = context.config.combat;
    const float forwardAcceleration = context.forwardAccelNormalized;
    const float lateralAcceleration = context.rightAccelNormalized;

    Part(pose, PartId::Spine).rotation.x -= forwardAcceleration * combat.momentumLeanScale;
    Part(pose, PartId::Spine).rotation.z -= lateralAcceleration * combat.momentumLeanScale;
    Part(pose, PartId::ShoulderLeft).rotation.x -= forwardAcceleration * combat.momentumFollowThrough;
    Part(pose, PartId::ShoulderRight).rotation.x -= forwardAcceleration * combat.momentumFollowThrough;
    Part(pose, PartId::HairTail).rotation.x -= forwardAcceleration * combat.momentumFollowThrough * 0.50f;
    Part(pose, PartId::SashTailLeft).rotation.x -= forwardAcceleration * combat.momentumFollowThrough * 0.35f;
    Part(pose, PartId::SashTailRight).rotation.x -= forwardAcceleration * combat.momentumFollowThrough * 0.35f;
}

// Layer 6: impact. Direction and magnitude come from the presentation event,
// while guard, stagger, and air state determine how the body absorbs them. The
// elastic spring wobbles; the sustained hit reaction displaces the body along
// the blow and the head follows it late.
void ApplyImpactLayer(Pose& pose, const MotionContext& context)
{
    const CombatPresentationTuning& combat = context.config.combat;
    const CultivationMotionConfig& cultivation = context.config.cultivation;
    const Vector3 forward = ForwardFromYaw(context.snapshot.facingYaw);
    const Vector3 right = RightFromYaw(context.snapshot.facingYaw);
    const float localX = Vector3DotProduct(context.impactOffset, right);
    const float localZ = Vector3DotProduct(context.impactOffset, forward);
    const float magnitude = Vector3Length(context.impactOffset);

    const float guard = IntentWeight(context, CombatIntent::Guard);
    const float absorb = guard * context.guardPressureBlend * combat.guardImpactAbsorb;
    const float broken = context.guardBrokenBlend;
    const float torsoScale = combat.impactTorsoScale
        * (1.0f - absorb * 0.70f)
        * (1.0f + broken * 1.2f);

    Part(pose, PartId::Spine).rotation.x -= localZ * torsoScale;
    Part(pose, PartId::Spine).rotation.z -= localX * torsoScale;
    Part(pose, PartId::Head).rotation.x += localZ * combat.impactHeadScale;
    Part(pose, PartId::Head).rotation.z += localX * combat.impactHeadScale;
    Part(pose, PartId::ShoulderLeft).rotation.z -= localX * combat.impactArmScale;
    Part(pose, PartId::ShoulderRight).rotation.z -= localX * combat.impactArmScale;
    Part(pose, PartId::ShoulderLeft).rotation.x += localZ * combat.impactArmScale;
    Part(pose, PartId::ShoulderRight).rotation.x += localZ * combat.impactArmScale;
    Part(pose, PartId::HipLeft).rotation.z -= localX * combat.impactHipShift;
    Part(pose, PartId::HipRight).rotation.z -= localX * combat.impactHipShift;
    Part(pose, PartId::KneeLeft).rotation.x -= magnitude * combat.impactKneeBend;
    Part(pose, PartId::KneeRight).rotation.x -= magnitude * combat.impactKneeBend * 0.75f;
    Part(pose, PartId::Pelvis).translation.x += localX * combat.impactHipShift;

    // Hit reaction: a blow displaces the base, the trunk resists, and the head
    // arrives last. A braced guard absorbs part of it; a broken guard does not.
    const float hitX = Vector3DotProduct(context.hitDirection, right);
    const float hitZ = Vector3DotProduct(context.hitDirection, forward);
    const float reaction = context.hitReaction * (1.0f - absorb * 0.55f);
    const float headWhip = context.hitWhip * (1.0f - absorb * 0.45f)
        * cultivation.calmHead;

    Part(pose, PartId::Pelvis).translation.x += hitX * combat.hitPelvisDisplace * reaction;
    Part(pose, PartId::Pelvis).translation.z -= hitZ * combat.hitPelvisDisplace * reaction;
    Part(pose, PartId::Spine).rotation.x -= hitZ * combat.hitTrunkScale * reaction;
    Part(pose, PartId::Spine).rotation.z -= hitX * combat.hitTrunkScale * reaction;
    Part(pose, PartId::Chest).rotation.x -= hitZ * combat.hitTrunkScale * 0.5f * reaction;
    Part(pose, PartId::Head).rotation.x -= hitZ * combat.hitHeadScale * headWhip;
    Part(pose, PartId::Head).rotation.z -= hitX * combat.hitHeadScale * headWhip;
    Part(pose, PartId::KneeLeft).rotation.x -= combat.hitKneeBuckle * reaction;
    Part(pose, PartId::KneeRight).rotation.x -= combat.hitKneeBuckle * 0.70f * reaction;
}

// Layer 7: secondary motion for robes, sleeves, sash, and hair. It follows the
// already-composed pose and never feeds back into primary joints.
void ApplySecondaryMotionLayer(Pose& pose, const MotionContext& context)
{
    const CharacterPresentationConfig& config = context.config;
    const CultivationMotionConfig& cultivation = config.cultivation;
    const float garment = cultivation.garmentResponsiveness * cultivation.garmentFlowScale;
    const Vector3 forward = ForwardFromYaw(context.snapshot.facingYaw);
    const Vector3 right = RightFromYaw(context.snapshot.facingYaw);
    const float impactGain = 0.5f + context.impactEnergy;
    const float impactX = Vector3DotProduct(context.impactOffset, right) * impactGain;
    const float impactZ = Vector3DotProduct(context.impactOffset, forward) * impactGain;
    const float velocityFlow = context.localForwardSpeed * config.combat.secondaryVelocityResponse;
    // Cloth trails the strike: the attack flow arrives after the body has
    // already moved, the way a sleeve continues a swing.
    const float attackFlow = context.attackFlow * config.combat.secondaryAttackResponse * garment;

    const float skirtFlare = 1.0f + (config.skirtFlareWalk * context.stride
        + config.skirtFlareAir * context.air
        + config.skirtFlareDodge * context.dodgeArc) * garment;
    const float skirtLean = context.gait * 0.035f * context.stride
        + 0.08f * context.air
        + 0.12f * context.dodgeArc
        - 0.03f * context.landing
        + velocityFlow
        + impactZ * config.combat.secondaryImpactResponse;
    const float skirtRoll = -context.gait * config.skirtSway * context.stride
        + context.turn * 0.04f
        + impactX * config.combat.secondaryImpactResponse;

    PartPose& skirtOuter = Part(pose, PartId::SkirtOuter);
    skirtOuter.meshScale.x *= skirtFlare;
    skirtOuter.meshScale.z *= skirtFlare;
    skirtOuter.rotation.x += skirtLean;
    skirtOuter.rotation.z += skirtRoll;

    PartPose& skirtHem = Part(pose, PartId::SkirtHem);
    skirtHem.meshScale.x *= skirtFlare;
    skirtHem.meshScale.z *= skirtFlare;
    skirtHem.rotation.x += skirtLean;
    skirtHem.rotation.z += skirtRoll;

    Part(pose, PartId::SkirtPanelFrontLeft).rotation.z += config.skirtSway * context.stride
        + 0.18f * context.air + 0.25f * context.dodgeArc
        + context.gait * 0.08f * context.stride
        + impactX * config.combat.secondaryImpactResponse;
    Part(pose, PartId::SkirtPanelFrontRight).rotation.z -= config.skirtSway * context.stride
        + 0.18f * context.air + 0.25f * context.dodgeArc
        + context.gait * 0.08f * context.stride
        - impactX * config.combat.secondaryImpactResponse;
    Part(pose, PartId::SkirtPanelSideLeft).rotation.z += 0.10f * context.stride
        + 0.20f * context.air + 0.28f * context.dodgeArc
        + impactX * config.combat.secondaryImpactResponse;
    Part(pose, PartId::SkirtPanelSideRight).rotation.z -= 0.10f * context.stride
        + 0.20f * context.air + 0.28f * context.dodgeArc
        - impactX * config.combat.secondaryImpactResponse;
    Part(pose, PartId::SkirtPanelBack).rotation.x += -0.10f * context.stride
        - 0.18f * context.air - 0.25f * context.dodgeArc
        + impactZ * config.combat.secondaryImpactResponse;

    Part(pose, PartId::SashTailLeft).rotation.x += -context.gait * config.sashSwing * context.stride
        + 0.28f * context.air + 0.55f * context.dodgeArc
        + attackFlow * 1.6f
        + std::sin(context.time * 2.10f) * 0.04f * context.idle
        + impactZ * config.combat.secondaryImpactResponse;
    Part(pose, PartId::SashTailLeft).rotation.z += 0.18f * context.air
        + 0.25f * context.dodgeArc + impactX * config.combat.secondaryImpactResponse;
    Part(pose, PartId::SashTailRight).rotation.x += context.gait * config.sashSwing * context.stride
        + 0.24f * context.air + 0.50f * context.dodgeArc
        + attackFlow * 1.4f
        + impactZ * config.combat.secondaryImpactResponse;
    Part(pose, PartId::SashTailRight).rotation.z -= 0.15f * context.air
        + 0.20f * context.dodgeArc - impactX * config.combat.secondaryImpactResponse;

    Part(pose, PartId::HairTail).rotation.x += config.hairSwing * context.air
        + 0.35f * context.dodgeArc
        + attackFlow * 1.2f
        + impactZ * config.combat.secondaryImpactResponse * 1.4f;
    Part(pose, PartId::HairBun).rotation.z += context.gait * 0.05f * context.stride
        + context.dodgeArc * 0.15f
        + impactX * config.combat.secondaryImpactResponse;
}

// --- Connected trunk chain -------------------------------------------------
//
// Rotation math lives in RotationMath.hpp, which documents and verifies the
// raylib transform-space conventions this solver depends on:
//   MatrixRotateXYZ(e) == Rz * Ry * Rx (row-vector), i.e. qx * qy * qz.
//   A child's world rotation composes as q_world = q_parent * q_local.
//
// The solver treats Pelvis -> Spine -> Chest -> Neck -> Head as one kinetic
// chain: limits are enforced on adjacent pairs, excess rotation is moved into
// the parent, and gaze stabilization reads the final world orientation rather
// than a stale intermediate value. Layers remain free to author local
// rotations; the solver is the single place where cross-segment coherence is
// established.

constexpr std::size_t kTrunkSegmentCount = 5;
constexpr PartId kTrunkSegments[kTrunkSegmentCount] = {
    PartId::Pelvis, PartId::Spine, PartId::Chest, PartId::Neck, PartId::Head};

struct TrunkChain {
    std::array<Quaternion, kTrunkSegmentCount> local{};
    std::array<Quaternion, kTrunkSegmentCount> world{};

    void AccumulateWorld()
    {
        world[0] = local[0];
        for (std::size_t i = 1; i < kTrunkSegmentCount; ++i) {
            world[i] = QuaternionMultiply(world[i - 1], local[i]);
        }
    }

    void UpdateWorldFrom(std::size_t index)
    {
        world[index] = index == 0
            ? local[0]
            : QuaternionMultiply(world[index - 1], local[index]);
        for (std::size_t i = index + 1; i < kTrunkSegmentCount; ++i) {
            world[i] = QuaternionMultiply(world[i - 1], local[i]);
        }
    }
};

// Feeds the shoulder girdle's rotation back into the trunk. Opposed shoulder
// pitch (arm swing) reads as torso yaw, common pitch as torso pitch, and
// common roll as torso roll. The reaction is distributed pelvis -> spine ->
// chest so the upper body moves the torso instead of floating on top of it.
void ApplyShoulderReaction(Pose& pose, const LocomotionBiomechanicsConfig& config)
{
    const PartPose& left = Part(pose, PartId::ShoulderLeft);
    const PartPose& right = Part(pose, PartId::ShoulderRight);

    const float commonPitch = (left.rotation.x + right.rotation.x) * 0.5f;
    const float opposedPitch = (right.rotation.x - left.rotation.x) * 0.5f;
    const float commonRoll = (left.rotation.z + right.rotation.z) * 0.5f;

    const Vector3 reaction{-commonPitch, -opposedPitch, -commonRoll};

    Part(pose, PartId::Chest).rotation = Vector3Add(
        Part(pose, PartId::Chest).rotation, Vector3Scale(reaction, config.trunkReactionChest));
    Part(pose, PartId::Spine).rotation = Vector3Add(
        Part(pose, PartId::Spine).rotation, Vector3Scale(reaction, config.trunkReactionSpine));
    Part(pose, PartId::Pelvis).rotation = Vector3Add(
        Part(pose, PartId::Pelvis).rotation, Vector3Scale(reaction, config.trunkReactionPelvis));
}

// Projects one adjacent pair back inside its angular limits. The removed
// rotation is given to the parent (exact in quaternion space:
// q_relative = q_excess * q_limited), so the child's world orientation is
// preserved while the bend spreads along the chain instead of shearing at one
// joint.
void ApplyTrunkLimit(TrunkChain& chain, std::size_t childIndex, const TrunkJointLimits& limits)
{
    const std::size_t parentIndex = childIndex - 1;
    const Quaternion relative = QuaternionMultiply(
        QuaternionInvert(chain.world[parentIndex]), chain.world[childIndex]);
    const Vector3 euler = math::EulerXYZFromQuat(relative);
    const Vector3 clamped{math::Clamp(euler.x, -limits.flex, limits.flex),
                          math::Clamp(euler.y, -limits.twist, limits.twist),
                          math::Clamp(euler.z, -limits.side, limits.side)};
    if (clamped.x == euler.x && clamped.y == euler.y && clamped.z == euler.z) {
        return;
    }

    const Quaternion limited = math::QuatFromEulerXYZ(clamped);
    const Quaternion excess = QuaternionMultiply(relative, QuaternionInvert(limited));
    chain.local[parentIndex] = QuaternionMultiply(chain.local[parentIndex], excess);
    chain.local[childIndex] = limited;
    chain.UpdateWorldFrom(parentIndex);
}

// Damps the head's pitch/roll in Character Space toward horizontal, the way a
// vestibulo-collic reflex keeps the gaze level while the trunk moves. Limits
// afterwards decide how much the neck and chest share of the compensation.
void ApplyGazeStabilization(TrunkChain& chain, float stabilization)
{
    if (stabilization <= 0.0f) {
        return;
    }
    const Vector3 headEuler = math::EulerXYZFromQuat(chain.world[kTrunkSegmentCount - 1]);
    const Vector3 target{headEuler.x * (1.0f - stabilization),
                         headEuler.y,
                         headEuler.z * (1.0f - stabilization)};
    const Quaternion targetWorld = math::QuatFromEulerXYZ(target);
    const Quaternion delta = QuaternionMultiply(
        QuaternionInvert(chain.world[kTrunkSegmentCount - 1]), targetWorld);
    chain.local[kTrunkSegmentCount - 1] =
        QuaternionMultiply(chain.local[kTrunkSegmentCount - 1], delta);
    chain.UpdateWorldFrom(kTrunkSegmentCount - 1);
}

// Final pelvic budget. Limits above hand their overflow to the parent, and the
// pelvis is the top of this chain, so it used to absorb all of it. Here the
// pelvis is clamped in Character Space and the removed rotation is reinserted
// into Spine and Chest (split by share) while keeping the Chest's world
// orientation: the upper body still bends, but as a distributed curve.
void ApplyPelvisBudget(TrunkChain& chain, const TrunkJointLimits& budget, float chestShare)
{
    const Vector3 euler = math::EulerXYZFromQuat(chain.world[0]);
    const Vector3 clamped{math::Clamp(euler.x, -budget.flex, budget.flex),
                          math::Clamp(euler.y, -budget.twist, budget.twist),
                          math::Clamp(euler.z, -budget.side, budget.side)};
    if (clamped.x == euler.x && clamped.y == euler.y && clamped.z == euler.z) {
        return;
    }

    const Quaternion limited = math::QuatFromEulerXYZ(clamped);
    // world[0] = delta * limited; delta is the rotation removed from the root.
    const Quaternion delta = QuaternionMultiply(chain.world[0], QuaternionInvert(limited));
    chain.local[0] = limited;
    chain.world[0] = limited;

    const float share = math::Clamp(chestShare, 0.0f, 1.0f);
    const Quaternion moved = QuaternionSlerp(QuaternionIdentity(), QuaternionInvert(delta), share);
    chain.world[1] = QuaternionMultiply(chain.world[1], moved);
    chain.local[1] = QuaternionMultiply(QuaternionInvert(chain.world[0]), chain.world[1]);
    chain.local[2] = QuaternionMultiply(QuaternionInvert(chain.world[1]), chain.world[2]);
}

void ResolveTrunkChain(Pose& pose, const MotionContext& context)
{
    const LocomotionBiomechanicsConfig& config = context.config.biomechanics;

    ApplyShoulderReaction(pose, config);

    TrunkChain chain;
    for (std::size_t i = 0; i < kTrunkSegmentCount; ++i) {
        chain.local[i] = math::QuatFromEulerXYZ(Part(pose, kTrunkSegments[i]).rotation);
    }
    chain.AccumulateWorld();

    // Two passes: limiting a pair can push the parent past its own limit.
    for (int pass = 0; pass < 2; ++pass) {
        for (std::size_t i = 1; i < kTrunkSegmentCount; ++i) {
            ApplyTrunkLimit(chain, i, config.trunkLimits[i - 1]);
        }
    }

    ApplyGazeStabilization(chain, config.upperBodyStabilization);

    // Keep the stabilized pose physiological too.
    for (std::size_t i = 1; i < kTrunkSegmentCount; ++i) {
        ApplyTrunkLimit(chain, i, config.trunkLimits[i - 1]);
    }

    // The pelvic budget has the last word: it bounds the chain root and hands
    // the remainder to the spine/chest.
    ApplyPelvisBudget(chain, config.pelvisBudget, config.pelvisOverflowChestShare);

    for (std::size_t i = 0; i < kTrunkSegmentCount; ++i) {
        Part(pose, kTrunkSegments[i]).rotation = math::EulerXYZFromQuat(chain.local[i]);
    }
}

Color CharacterColor(CharColor color)
{
    switch (color) {
    case CharColor::RobeOuter:
        return {38, 48, 62, 255};
    case CharColor::RobeInner:
        return {182, 171, 147, 255};
    case CharColor::RobeTrim:
        return {98, 88, 74, 255};
    case CharColor::Sash:
        return {108, 42, 45, 255};
    case CharColor::SashDark:
        return {64, 29, 33, 255};
    case CharColor::Skin:
        return {208, 178, 150, 255};
    case CharColor::Hair:
        return {22, 22, 26, 255};
    case CharColor::Silver:
        return {155, 160, 165, 255};
    case CharColor::Boot:
        return {54, 42, 35, 255};
    case CharColor::UnderRobe:
        return {60, 62, 70, 255};
    case CharColor::Joint:
        return {104, 94, 80, 255};
    }
    return MAGENTA;
}

CharacterMeshDiagnostics AnalyzeMeshes(const std::array<Mesh, kMeshSlotCount>& meshes)
{
    CharacterMeshDiagnostics diagnostics{};
    BoundingBox bounds{{1.0e9f, 1.0e9f, 1.0e9f}, {-1.0e9f, -1.0e9f, -1.0e9f}};
    bool hasBounds = false;

    for (const Mesh& mesh : meshes) {
        if (mesh.vertexCount <= 0) {
            continue;
        }

        ++diagnostics.meshCount;
        diagnostics.vertexCount += mesh.vertexCount;
        diagnostics.triangleCount += mesh.triangleCount;
        diagnostics.indexCount += mesh.triangleCount * 3;

        if (mesh.vertices != nullptr) {
            for (int vertex = 0; vertex < mesh.vertexCount; ++vertex) {
                const Vector3 position{mesh.vertices[vertex * 3],
                                       mesh.vertices[vertex * 3 + 1],
                                       mesh.vertices[vertex * 3 + 2]};
                bounds.min.x = position.x < bounds.min.x ? position.x : bounds.min.x;
                bounds.min.y = position.y < bounds.min.y ? position.y : bounds.min.y;
                bounds.min.z = position.z < bounds.min.z ? position.z : bounds.min.z;
                bounds.max.x = position.x > bounds.max.x ? position.x : bounds.max.x;
                bounds.max.y = position.y > bounds.max.y ? position.y : bounds.max.y;
                bounds.max.z = position.z > bounds.max.z ? position.z : bounds.max.z;
                hasBounds = true;
            }
        }

        if (mesh.normals != nullptr) {
            for (int vertex = 0; vertex < mesh.vertexCount; ++vertex) {
                const float x = mesh.normals[vertex * 3];
                const float y = mesh.normals[vertex * 3 + 1];
                const float z = mesh.normals[vertex * 3 + 2];
                if (x * x + y * y + z * z < math::kEpsilon) {
                    ++diagnostics.zeroLengthNormals;
                }
            }
        }

        if (mesh.indices != nullptr && mesh.vertices != nullptr) {
            for (int triangle = 0; triangle < mesh.triangleCount; ++triangle) {
                const unsigned short ia = mesh.indices[triangle * 3];
                const unsigned short ib = mesh.indices[triangle * 3 + 1];
                const unsigned short ic = mesh.indices[triangle * 3 + 2];
                if (ia >= mesh.vertexCount || ib >= mesh.vertexCount || ic >= mesh.vertexCount) {
                    ++diagnostics.invalidIndices;
                    continue;
                }
                if (ia == ib || ib == ic || ia == ic) {
                    ++diagnostics.degenerateTriangles;
                    continue;
                }
                const Vector3 a{mesh.vertices[ia * 3], mesh.vertices[ia * 3 + 1], mesh.vertices[ia * 3 + 2]};
                const Vector3 b{mesh.vertices[ib * 3], mesh.vertices[ib * 3 + 1], mesh.vertices[ib * 3 + 2]};
                const Vector3 c{mesh.vertices[ic * 3], mesh.vertices[ic * 3 + 1], mesh.vertices[ic * 3 + 2]};
                const Vector3 normal = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
                if (Vector3LengthSqr(normal) < math::kEpsilon) {
                    ++diagnostics.degenerateTriangles;
                }
            }
        }
    }

    if (hasBounds) {
        diagnostics.bounds = bounds;
    }
    return diagnostics;
}

} // namespace

AttackPhaseWeights SampleAttackPhases(float phase,
                                      const AttackPhaseProfile& profile,
                                      float phaseOffset)
{
    const float p = math::Saturate(phase + phaseOffset);
    const float openingEnd = math::Clamp(profile.openingEnd, 0.05f, 0.90f);
    const float signalEnd = math::Clamp(profile.signalEnd, openingEnd + 0.02f, 0.94f);
    const float activeEnd = math::Clamp(profile.activeEnd, signalEnd + 0.02f, 0.96f);
    const float endPoseEnd = math::Clamp(profile.endPoseEnd, activeEnd + 0.02f, 0.98f);

    // A cross-fade band. The falling phase and the rising phase share the same
    // band, so the weights form an exact partition of unity (their sum is 1 at
    // every phase) and the pose never drifts in amplitude between phases.
    auto fade = [p](float center, float before, float after) {
        return math::SmoothStep(math::InverseLerp(center - before, center + after, p));
    };

    const float toSignal = fade(openingEnd, 0.03f, 0.02f);
    // The strike handover is long and late-weighted: the body accelerates into
    // the arc and decelerates only after the weapon has passed.
    const float toActive = fade(signalEnd, 0.01f, 0.07f);
    const float toEndPose = fade(activeEnd, 0.05f, 0.01f);
    const float toReturn = fade(endPoseEnd, 0.01f, 0.06f);

    AttackPhaseWeights weights;
    weights.opening = 1.0f - toSignal;
    weights.signal = toSignal * (1.0f - toActive);
    weights.active = toSignal * toActive * (1.0f - toEndPose);
    weights.endPose = toSignal * toActive * toEndPose * (1.0f - toReturn);
    weights.recovery = toSignal * toActive * toEndPose * toReturn;
    return weights;
}

const char* AttackPhaseName(const AttackPhaseWeights& weights)
{
    const float sum = weights.opening + weights.signal + weights.active
        + weights.endPose + weights.recovery;
    if (sum <= math::kEpsilon) {
        return "None";
    }

    float best = weights.opening;
    const char* name = "Opening";
    if (weights.signal > best) {
        best = weights.signal;
        name = "Signal";
    }
    if (weights.active > best) {
        best = weights.active;
        name = "Strike";
    }
    if (weights.endPose > best) {
        best = weights.endPose;
        name = "End Pose";
    }
    if (weights.recovery > best) {
        name = "Return";
    }
    return name;
}

struct CharacterPresentation::Resources {
    explicit Resources(const CharacterDefinition& definition)
        : builder(definition)
    {
        for (std::size_t i = 0; i < meshes.size(); ++i) {
            Mesh mesh = builder.BuildMesh(static_cast<MeshSlot>(i));
            if (mesh.vertexCount > 0) {
                UploadMesh(&mesh, false);
            }
            meshes[i] = mesh;
        }

        meshDiagnostics = AnalyzeMeshes(meshes);
        meshDiagnostics.proportions = builder.ProportionAudit();
        material = LoadMaterialDefault();
    }

    ~Resources()
    {
        for (Mesh& mesh : meshes) {
            if (mesh.vertexCount > 0) {
                UnloadMesh(mesh);
            }
        }
        UnloadMaterial(material);
    }

    CharacterBuilder builder;
    std::array<Mesh, kMeshSlotCount> meshes{};
    Material material{};
    CharacterMeshDiagnostics meshDiagnostics{};
};

CharacterPresentation::CharacterPresentation(const CharacterPresentationConfig& config)
    : config_(config)
{
    CreateResources(config_.body);
}

CharacterPresentation::~CharacterPresentation() = default;

void CharacterPresentation::CreateResources(const CharacterDefinition& definition)
{
    const auto start = std::chrono::steady_clock::now();
    resources_ = std::make_unique<Resources>(definition);
    const auto end = std::chrono::steady_clock::now();
    resources_->meshDiagnostics.buildMilliseconds =
        std::chrono::duration<float, std::milli>(end - start).count();
}

void CharacterPresentation::Rebuild(const CharacterDefinition& definition)
{
    config_.body = definition;
    resources_.reset();
    CreateResources(definition);
}

void CharacterPresentation::Reset()
{
    combatIntentWeights_.fill(0.0f);
    combatIntentWeights_[static_cast<std::size_t>(CombatIntent::Ready)] = 1.0f;
    combatInput_ = CombatPresentationInput{};

    time_ = 0.0f;
    gaitPhase_ = 0.0f;
    locomotionBlend_ = 0.0f;
    sprintBlend_ = 0.0f;
    slowMovementBlend_ = 0.0f;
    airBlend_ = 0.0f;
    dodgeBlend_ = 0.0f;
    landingBlend_ = 0.0f;
    landingImpulse_ = 0.0f;
    turnBlend_ = 0.0f;
    guardBrokenBlend_ = 0.0f;
    guardBrokenTarget_ = 0.0f;
    guardPressureBlend_ = 0.0f;
    impactEnergy_ = 0.0f;

    previousVelocity_ = {};
    smoothedAcceleration_ = {};
    impactOffset_ = {};
    impactVelocity_ = {};
    hitDirection_ = {};
    hitReaction_ = 0.0f;
    hitWhip_ = 0.0f;
    hitImpulse_ = 0.0f;
    impactWasActive_ = false;
    mechanicsState_ = {};
    biomechanicsFilter_.Reset();

    previousVerticalSpeed_ = 0.0f;
    previousFacingYaw_ = 0.0f;
    wasGrounded_ = true;
    hasVelocityHistory_ = false;
}

void CharacterPresentation::Update(const PlayerRenderSnapshot& snapshot, float frameDelta)
{
    Update(snapshot, CombatPresentationInput{}, frameDelta);
}

void CharacterPresentation::Update(const PlayerRenderSnapshot& snapshot,
                                   const CombatPresentationInput& combatInput,
                                   float frameDelta)
{
    const float deltaTime = math::Clamp(frameDelta, 0.0f, 0.05f);
    time_ += deltaTime;
    combatInput_ = combatInput;

    locomotionBlend_ = math::ExponentialDecay(locomotionBlend_,
                                             math::Saturate(snapshot.speedNormalized),
                                             config_.blendSharpness,
                                             deltaTime);
    sprintBlend_ = math::ExponentialDecay(sprintBlend_,
                                         math::Saturate(snapshot.sprintNormalized),
                                         config_.blendSharpness,
                                         deltaTime);

    const bool moving = snapshot.horizontalSpeed > math::kEpsilon;
    const float slowTarget = moving
        ? math::Saturate(1.0f - math::Saturate(snapshot.speedNormalized)
              / math::Max(config_.cultivation.slowMovementThreshold, math::kEpsilon))
        : 0.0f;
    slowMovementBlend_ = math::ExponentialDecay(slowMovementBlend_,
                                                slowTarget,
                                                config_.blendSharpness,
                                                deltaTime);

    airBlend_ = math::ExponentialDecay(airBlend_,
                                      snapshot.grounded ? 0.0f : 1.0f,
                                      config_.airBlendSharpness,
                                      deltaTime);
    dodgeBlend_ = math::ExponentialDecay(dodgeBlend_,
                                        snapshot.dodging ? 1.0f : 0.0f,
                                        snapshot.dodging ? config_.dodgeBlendInSharpness : config_.dodgeBlendOutSharpness,
                                        deltaTime);

    if (snapshot.grounded && !wasGrounded_) {
        landingImpulse_ = math::Clamp(-previousVerticalSpeed_ / config_.landingVelocityScale, 0.0f, 1.0f);
    }
    // The impulse and the visible blend both rise continuously. A one-frame
    // assignment was a step input that snapped the pelvis by up to 8.5 cm.
    landingImpulse_ = math::ExponentialDecay(landingImpulse_, 0.0f, config_.landingDecay, deltaTime);
    landingBlend_ = math::ExponentialDecay(landingBlend_, landingImpulse_, 24.0f, deltaTime);

    const float facingDelta = math::AngleDelta(previousFacingYaw_, snapshot.facingYaw);
    const float angularVelocity = deltaTime > math::kEpsilon ? facingDelta / deltaTime : 0.0f;
    const float turnTarget = math::Clamp(angularVelocity / config_.turnVelocityReference, -1.0f, 1.0f);
    turnBlend_ = math::ExponentialDecay(turnBlend_, turnTarget, config_.turnResponse, deltaTime);

    for (std::size_t i = 0; i < combatIntentWeights_.size(); ++i) {
        const float target = i == static_cast<std::size_t>(combatInput.intent) ? 1.0f : 0.0f;
        combatIntentWeights_[i] = math::ExponentialDecay(combatIntentWeights_[i],
                                                         target,
                                                         config_.combat.intentSharpness,
                                                         deltaTime);
    }

    if (combatInput.impact.active) {
        if (!impactWasActive_) {
            // An impulse is an event, not a sustained force: a preview may hold
            // the impact flag for several frames, but the body is kicked once.
            const Vector3 fallback = ForwardFromYaw(snapshot.facingYaw);
            const Vector3 direction = math::SafeNormalize(combatInput.impact.direction, fallback);
            const float magnitude = math::Max(combatInput.impact.magnitude, 0.0f);
            impactVelocity_ = Vector3Add(impactVelocity_,
                                        Vector3Scale(direction,
                                                     magnitude * config_.combat.impactImpulseScale));
            impactEnergy_ = math::Max(impactEnergy_, math::Saturate(magnitude));
            // The hit reaction remembers where the blow came from; the pose
            // reads the world direction against the current facing. The
            // impulse is a target, not a step: the reaction rises over frames.
            hitDirection_ = direction;
            hitImpulse_ = 1.0f;
        }
        guardPressureBlend_ = math::Max(guardPressureBlend_,
                                       math::Saturate(combatInput.impact.guardPressure));
    } else {
        guardPressureBlend_ = math::ExponentialDecay(guardPressureBlend_,
                                                     0.0f,
                                                     config_.combat.actionSharpness,
                                                     deltaTime);
    }
    impactWasActive_ = combatInput.impact.active;
    // The blow releases over time; the head follows the trunk with a lag, so
    // the reaction travels through the body instead of arriving at once.
    hitReaction_ = math::ExponentialDecay(hitReaction_, hitImpulse_, 20.0f, deltaTime);
    hitImpulse_ = math::ExponentialDecay(hitImpulse_, 0.0f, config_.combat.hitReactionDecay, deltaTime);
    hitWhip_ = math::ExponentialDecay(hitWhip_, hitReaction_, config_.combat.hitWhipLag, deltaTime);

    if (combatInput.impact.active && combatInput.impact.guardBroken) {
        guardBrokenTarget_ = 1.0f;
    }
    guardBrokenTarget_ = math::ExponentialDecay(guardBrokenTarget_,
                                               0.0f,
                                               config_.combat.guardBrokenDecay,
                                               deltaTime);
    guardBrokenBlend_ = math::ExponentialDecay(guardBrokenBlend_,
                                               guardBrokenTarget_,
                                               config_.combat.guardBrokenRise,
                                               deltaTime);

    const Vector3 springAcceleration = Vector3Subtract(
        Vector3Scale(impactOffset_, -config_.combat.impactStiffness),
        Vector3Scale(impactVelocity_, config_.combat.impactDamping));
    impactVelocity_ = Vector3Add(impactVelocity_, Vector3Scale(springAcceleration, deltaTime));
    impactOffset_ = Vector3Add(impactOffset_, Vector3Scale(impactVelocity_, deltaTime));
    impactEnergy_ = math::ExponentialDecay(impactEnergy_, 0.0f, config_.combat.impactEnergyDecay, deltaTime);

    if (!hasVelocityHistory_) {
        previousVelocity_ = snapshot.velocity;
        smoothedAcceleration_ = {};
        hasVelocityHistory_ = true;
    } else {
        const Vector3 acceleration = deltaTime > math::kEpsilon
            ? Vector3Scale(Vector3Subtract(snapshot.velocity, previousVelocity_), 1.0f / deltaTime)
            : Vector3{};
        smoothedAcceleration_ = math::ExponentialDecay(smoothedAcceleration_,
                                                       acceleration,
                                                       config_.combat.momentumSharpness,
                                                       deltaTime);
        previousVelocity_ = snapshot.velocity;
    }

    const float cadenceScale = math::Lerp(config_.biomechanics.slowCadenceScale,
                                         config_.biomechanics.sprintCadenceScale,
                                         sprintBlend_);
    gaitPhase_ += snapshot.horizontalSpeed
        * deltaTime
        * (config_.gaitRadiansPerMeter + sprintBlend_ * config_.sprintGaitBoost)
        * cadenceScale
        * (1.0f - airBlend_);
    gaitPhase_ = std::fmod(gaitPhase_, math::kTwoPi);
    if (gaitPhase_ < 0.0f) {
        gaitPhase_ += math::kTwoPi;
    }

    const Vector3 forward = ForwardFromYaw(snapshot.facingYaw);
    const Vector3 right = RightFromYaw(snapshot.facingYaw);
    BodyMechanicsInput mechanicsInput{};
    mechanicsInput.localVelocity = {
        Vector3DotProduct(snapshot.velocity, right),
        snapshot.velocity.y,
        Vector3DotProduct(snapshot.velocity, forward)};
    mechanicsInput.localAcceleration = {
        Vector3DotProduct(smoothedAcceleration_, right),
        0.0f,
        Vector3DotProduct(smoothedAcceleration_, forward)};
    mechanicsInput.gaitPhase = gaitPhase_;
    mechanicsInput.gaitWave = std::sin(gaitPhase_);
    mechanicsInput.stride = locomotionBlend_;
    mechanicsInput.landing = landingBlend_;
    mechanicsInput.turn = turnBlend_;
    mechanicsInput.breathingWave = std::sin(time_ * config_.idleBreathRate);

    const BodyMechanicsState rawMechanics = AnalyzeBodyMechanics(mechanicsInput, config_.biomechanics);
    mechanicsState_ = biomechanicsFilter_.Update(rawMechanics, deltaTime, config_.biomechanics);

    previousFacingYaw_ = snapshot.facingYaw;
    previousVerticalSpeed_ = snapshot.velocity.y;
    wasGrounded_ = snapshot.grounded;
}

void CharacterPresentation::Draw(const PlayerRenderSnapshot& snapshot, const CollisionWorld& collision)
{
    float groundHeight = 0.0f;
    const float shadowFrom = snapshot.position.y + 0.08f;
    if (collision.TryGetGroundHeight(snapshot.position.x,
                                     snapshot.position.z,
                                     config_.shadowRadius,
                                     shadowFrom,
                                     shadowFrom + 20.0f,
                                     groundHeight)) {
        const float airHeight = math::Max(0.0f, snapshot.position.y - groundHeight);
        const float fadeHeight = math::Max(config_.shadowFadeHeight, math::kEpsilon);
        const float fade = math::Saturate(1.0f - airHeight / fadeHeight);
        const float radius = config_.shadowRadius
            * math::Lerp(1.0f, 0.72f, math::Saturate(airHeight / fadeHeight));
        DrawSoftContactShadow({snapshot.position.x, groundHeight, snapshot.position.z},
                              radius,
                              config_.shadowOpacity * fade,
                              config_.body.quality.shadowSegments);
    }

    const auto& parts = resources_->builder.Layout().parts;
    Pose pose{};
    for (std::size_t i = 0; i < kPartCount; ++i) {
        pose[i].translation = parts[i].translation;
        pose[i].rotation = parts[i].rotation;
        pose[i].meshScale = parts[i].scale;
    }

    Part(pose, PartId::Root).translation = snapshot.position;
    Part(pose, PartId::Root).rotation.y = snapshot.facingYaw;

    const float idle = 1.0f - math::Saturate(locomotionBlend_);
    const float stride = math::Saturate(locomotionBlend_);
    const float sprint = math::Saturate(sprintBlend_);
    const float slow = math::Saturate(slowMovementBlend_);
    const float air = math::Saturate(airBlend_);
    const float landing = math::Saturate(landingBlend_);
    const float turn = math::Clamp(turnBlend_, -1.0f, 1.0f);
    const float gait = std::sin(gaitPhase_);
    const float gaitAbs = std::fabs(gait);
    const float breathe = std::sin(time_ * config_.idleBreathRate);
    const float dodgeArc = std::sin(math::Saturate(snapshot.dodgePhase) * math::kPi) * dodgeBlend_;

    const Vector3 forward = ForwardFromYaw(snapshot.facingYaw);
    const Vector3 right = RightFromYaw(snapshot.facingYaw);
    const float localForwardSpeed = Vector3DotProduct(snapshot.velocity, forward);
    const float localRightSpeed = Vector3DotProduct(snapshot.velocity, right);
    const float localForwardAcceleration = Vector3DotProduct(smoothedAcceleration_, forward);
    const float localRightAcceleration = Vector3DotProduct(smoothedAcceleration_, right);

    const LocomotionBiomechanicsConfig& biomechanics = config_.biomechanics;
    const float velocityReference = math::Max(biomechanics.velocityReference, math::kEpsilon);
    const float accelerationReference = math::Max(biomechanics.accelerationReference, math::kEpsilon);

    // Stop-and-go: braking while the stance is low loads the knees and drops
    // the hips before the body settles.
    const float stopSettle = math::Saturate(mechanicsState_.braking)
        * (1.0f - 0.5f * stride) * (1.0f - air);

    // Attack phase readout and cloth flow. The flow samples a lagged phase, so
    // garments trail the strike instead of moving with it.
    const AttackPresentationTuning& attackTuning = config_.combat.attack;
    const float attackPhase = math::Saturate(combatInput_.actionPhase);
    const float attackIntent =
        combatIntentWeights_[static_cast<std::size_t>(CombatIntent::Attack)];
    const AttackPhaseWeights attackPhases = SampleAttackPhases(attackPhase,
                                                               attackTuning.phases);
    const AttackShape flowShape = ShapeFromWeights(
        SampleAttackPhases(attackPhase, attackTuning.phases, -0.08f));
    const float attackFlow = (flowShape.swing + flowShape.extend * 0.7f)
        * attackIntent * math::Saturate(combatInput_.actionIntensity);

    MotionContext context{snapshot, config_, combatInput_, combatIntentWeights_, mechanicsState_};
    context.impactOffset = impactOffset_;
    context.hitDirection = hitDirection_;
    context.attackPhases = attackIntent > 0.05f ? attackPhases : AttackPhaseWeights{};
    context.attackFlow = attackFlow;
    context.smoothedAcceleration = smoothedAcceleration_;
    context.impactEnergy = impactEnergy_;
    context.guardBrokenBlend = guardBrokenBlend_;
    context.guardPressureBlend = guardPressureBlend_;
    context.hitReaction = hitReaction_;
    context.hitWhip = hitWhip_;
    context.idle = idle;
    context.stride = stride;
    context.sprint = sprint;
    context.slow = slow;
    context.air = air;
    context.landing = landing;
    context.turn = turn;
    context.gait = gait;
    context.gaitAbs = gaitAbs;
    context.breathe = breathe;
    context.dodgeArc = dodgeArc;
    context.stopSettle = stopSettle;
    context.localForwardSpeed = localForwardSpeed;
    context.localRightSpeed = localRightSpeed;
    context.localForwardAcceleration = localForwardAcceleration;
    context.localRightAcceleration = localRightAcceleration;
    context.forwardSpeedNormalized = math::Clamp(localForwardSpeed / velocityReference,
                                                -1.0f, 1.0f);
    context.rightSpeedNormalized = math::Clamp(localRightSpeed / velocityReference,
                                              -1.0f, 1.0f);
    context.forwardAccelNormalized = math::Clamp(localForwardAcceleration / accelerationReference,
                                                -1.0f, 1.0f);
    context.rightAccelNormalized = math::Clamp(localRightAcceleration / accelerationReference,
                                              -1.0f, 1.0f);
    context.time = time_;

    // The presentation stack is intentionally explicit and ordered. New layers
    // can be inserted without changing the snapshot contract or gameplay.
    ApplyLocomotionLayer(pose, context);
    ApplyCombatLayer(pose, context);
    ApplyAdditiveLayer(pose, context);
    ApplyBalanceLayer(pose, context);
    ApplyMomentumLayer(pose, context);
    ApplyImpactLayer(pose, context);
    ApplySecondaryMotionLayer(pose, context);

    // Single coherence stage for the trunk: limits, gaze stabilization, and
    // shoulder reaction. It runs after every layer so no segment is left
    // compensating a stale value.
    ResolveTrunkChain(pose, context);

    std::array<Matrix, kPartCount> world{};
    for (std::size_t i = 0; i < kPartCount; ++i) {
        const PartDefinition& definition = parts[i];
        const PartPose& current = pose[i];

        const Matrix local = MatrixMultiply(
            MatrixRotateXYZ(current.rotation),
            MatrixTranslate(current.translation.x, current.translation.y, current.translation.z));

        world[i] = definition.parent >= 0
            ? MatrixMultiply(local, world[static_cast<std::size_t>(definition.parent)])
            : local;

        debugFrame_.joints[i].world = world[i];
        debugFrame_.joints[i].local = local;
        debugFrame_.joints[i].parent = definition.parent;
        debugFrame_.joints[i].restLength = definition.parent >= 0
            ? Vector3Length(definition.translation)
            : 0.0f;

        if (definition.mesh < 0) {
            continue;
        }

        const Mesh& mesh = resources_->meshes[static_cast<std::size_t>(definition.mesh)];
        const Matrix meshTransform = MatrixMultiply(
            MatrixScale(current.meshScale.x, current.meshScale.y, current.meshScale.z),
            world[i]);

        resources_->material.maps[MATERIAL_MAP_DIFFUSE].color = CharacterColor(definition.color);
        DrawMesh(mesh, resources_->material, meshTransform);
    }

    debugFrame_.jointCount = kPartCount;
    debugFrame_.mechanics = mechanicsState_;
    debugFrame_.mesh = resources_->meshDiagnostics;
    debugFrame_.animation.time = time_;
    debugFrame_.animation.gaitPhase = gaitPhase_;
    debugFrame_.animation.locomotionBlend = locomotionBlend_;
    debugFrame_.animation.sprintBlend = sprintBlend_;
    debugFrame_.animation.slowMovementBlend = slowMovementBlend_;
    debugFrame_.animation.airBlend = airBlend_;
    debugFrame_.animation.dodgeBlend = dodgeBlend_;
    debugFrame_.animation.landingBlend = landingBlend_;
    debugFrame_.animation.turnBlend = turnBlend_;
    debugFrame_.animation.guardBrokenBlend = guardBrokenBlend_;
    debugFrame_.animation.guardPressureBlend = guardPressureBlend_;
    debugFrame_.animation.impactEnergy = impactEnergy_;
    debugFrame_.animation.hitReaction = hitReaction_;
    debugFrame_.animation.stopSettle = context.stopSettle;
    debugFrame_.animation.attackPhases = context.attackPhases;
    debugFrame_.animation.combatIntentWeights = combatIntentWeights_;
    debugFrame_.animation.smoothedAcceleration = smoothedAcceleration_;
    debugFrame_.animation.impactOffset = impactOffset_;
    const Matrix rootWorld = world[static_cast<std::size_t>(PartId::Root)];
    debugFrame_.centerOfMass = Vector3Transform(
        {mechanicsState_.centerOfMass.x * 0.30f,
         0.95f + mechanicsState_.centerOfMass.y * 0.30f,
         -mechanicsState_.centerOfMass.z * 0.30f},
        rootWorld);
    debugFrame_.leftFoot = Vector3Transform(
        {0.0f, 0.0f, 0.0f},
        world[static_cast<std::size_t>(PartId::BootLeft)]);
    debugFrame_.rightFoot = Vector3Transform(
        {0.0f, 0.0f, 0.0f},
        world[static_cast<std::size_t>(PartId::BootRight)]);
}

const CharacterDebugFrame& CharacterPresentation::DebugFrame() const
{
    return debugFrame_;
}
