#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "raylib.h"

// Per-joint angular limits for the connected trunk chain, in radians and in
// Local Joint Space (child relative to parent). Flex = X (forward/back bend),
// twist = Y (axial rotation), side = Z (lateral bend).
struct TrunkJointLimits {
    float flex = 0.30f;
    float twist = 0.30f;
    float side = 0.22f;
};

// Reusable locomotion biomechanics tuning. These values shape how the body
// distributes weight, momentum, and support; they are not gameplay parameters.
struct LocomotionBiomechanicsConfig {
    float pelvisDrive = 0.045f;
    float headOrientation = 0.45f;
    float shoulderMomentum = 0.40f;
    float armCounterbalance = 0.55f;
    float legPropulsion = 0.65f;
    float footPlant = 0.30f;
    float toeOff = 0.22f;
    float heelStrike = 0.18f;
    float supportCompression = 0.035f;
    float swingClearance = 0.08f;
    float anticipationStrength = 0.12f;
    float followThroughStrength = 0.16f;
    float recoveryGain = 0.20f;
    float momentumInfluence = 0.10f;
    float balanceResponsiveness = 0.45f;
    float upperBodyStabilization = 0.55f;
    float accelerationReference = 12.0f;
    float velocityReference = 6.0f;
    float balanceVelocityWeight = 0.65f;
    float balanceAccelerationWeight = 0.35f;
    float momentumVelocityWeight = 0.70f;
    float momentumAccelerationWeight = 0.30f;
    float propulsionSpeedWeight = 0.50f;
    float followThroughSpeedWeight = 0.35f;
    float recoverySpeedWeight = 0.25f;
    float anticipationStrideFalloff = 0.35f;
    float slowCadenceScale = 0.72f;
    float sprintCadenceScale = 1.15f;
    float idleWeightShift = 0.020f;
    float idleBreathTransfer = 0.008f;

    // Weight commitment and contact. The pelvis shifts over the support foot,
    // the stance leg stays loaded, and the support ankle is kept flat under
    // the leg so the sole reads as planted.
    float supportHipShift = 0.010f;
    float idleStanceKnee = 0.045f;
    float idleContrapposto = 0.012f;
    float contactAnkleCompensation = 0.45f;

    // Acceleration/deceleration lean and stop-and-go. Acceleration is
    // normalized by accelerationReference before it is turned into a lean.
    float accelerationLeanGain = 0.10f;
    float brakingUpright = 0.06f;
    float brakingKneeAbsorb = 0.10f;
    float stopSettleDrop = 0.022f;
    float stopSettleKnee = 0.10f;

    // Turn banking: the hips bank first, the head stays level.
    float turnBank = 0.12f;
    float turnBankPelvis = 0.03f;
    float turnBankHeadCounter = 0.65f;

    float supportResponse = 20.0f;
    float mechanicsResponse = 12.0f;
    float channelResponse = 10.0f;
    float twistResponse = 9.0f;

    // Connected-trunk solver. Limits are applied per adjacent pair in chain
    // order: pelvis-spine, spine-chest, chest-neck, neck-head. Excess rotation
    // is redistributed into the parent instead of being clamped away, so the
    // chain bends as one body rather than shearing at a single joint.
    TrunkJointLimits trunkLimits[4] = {
        {0.30f, 0.30f, 0.22f},   // lumbar
        {0.26f, 0.26f, 0.20f},   // lower thoracic
        {0.42f, 0.60f, 0.32f},   // cervical base
        {0.50f, 0.70f, 0.45f},   // upper cervical
    };
    // Shoulder-girdle reaction fed back into the trunk, by segment share.
    float trunkReactionChest = 0.35f;
    float trunkReactionSpine = 0.45f;
    float trunkReactionPelvis = 0.20f;

    // Final pelvic budget. The pelvis is the root of the trunk chain, so a
    // pair-limit overflow would otherwise accumulate there without bound
    // (a heavy guard-break impact peaked at 23.7 deg). Rotation beyond the
    // budget is removed from the pelvis and handed to the spine and chest so
    // the upper body keeps its final orientation: bend is distributed instead
    // of piling on the root. Shares sum to one.
    TrunkJointLimits pelvisBudget{0.16f, 0.45f, 0.18f};
    float pelvisOverflowChestShare = 0.5f;
};

enum class MotionChannel : std::uint8_t {
    Locomotion = 0,
    Balance,
    Momentum,
    Recovery,
    Breathing,
    Look,
    Count
};

constexpr std::size_t kMotionChannelCount = static_cast<std::size_t>(MotionChannel::Count);

// Normalized channel signals: Locomotion is 0..1, Balance/Momentum/Breathing/
// Look are signed -1..1, and Recovery is 0..1.
struct MotionChannels {
    std::array<float, kMotionChannelCount> values{};

    float& operator[](MotionChannel channel);
    float operator[](MotionChannel channel) const;
};

// Immutable analysis input. Local space is x = right, y = up, z = forward.
struct BodyMechanicsInput {
    Vector3 localVelocity{};
    Vector3 localAcceleration{};
    float gaitPhase = 0.0f;
    float gaitWave = 0.0f;
    float stride = 0.0f;
    float landing = 0.0f;
    float turn = 0.0f;
    float breathingWave = 0.0f;
};

// Immutable mechanical description consumed by segment synthesis. Values are
// normalized loads/signals rather than final rotations.
struct BodyMechanicsState {
    Vector3 centerOfMass{};
    Vector3 velocity{};
    Vector3 acceleration{};
    float supportLeft = 0.5f;
    float supportRight = 0.5f;
    float swingLeft = 0.0f;
    float swingRight = 0.0f;
    float weightShift = 0.0f;
    float verticalLoad = 0.0f;
    float propulsion = 0.0f;
    float braking = 0.0f;
    float anticipation = 0.0f;
    float followThrough = 0.0f;
    float recovery = 0.0f;
    float torsoTwist = 0.0f;
    float locomotionPhase = 0.0f;
    MotionChannels channels{};
};

// Runs the reusable analysis/solver stages: support distribution, balance,
// momentum, anticipation/follow-through/recovery, and motion-channel assembly.
BodyMechanicsState AnalyzeBodyMechanics(const BodyMechanicsInput& input,
                                        const LocomotionBiomechanicsConfig& config);

// Temporal coherence stage. Owns its own filtered state and smooths mechanical
// outputs without modifying the raw analysis or any other subsystem.
struct BiomechanicsFilter {
    BodyMechanicsState state{};
    bool initialized = false;

    void Reset();
    BodyMechanicsState Update(const BodyMechanicsState& target,
                              float deltaTime,
                              const LocomotionBiomechanicsConfig& config);
};
