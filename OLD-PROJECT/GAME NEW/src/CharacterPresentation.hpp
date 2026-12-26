#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "Biomechanics.hpp"
#include "CharacterDefinition.hpp"
#include "raylib.h"

class CollisionWorld;
struct PlayerRenderSnapshot;

// Presentation-level combat intent. This is visual posture only; gameplay
// combat systems remain the source of truth for outcomes.
enum class CombatIntent : std::uint8_t {
    Ready = 0,
    Guard,
    Attack,
    Evade,
    Recovery,
    Stagger,
    Parry,
    Count
};

// Five-phase attack structure, shared by the presentation combat layer and by
// engineering fixtures that need to know when the strike is active. Values are
// fractions of the normalized action phase. Every phase must read in the
// silhouette:
//   opening  - telegraph: the body coils and the weapon draws back.
//   signal   - final tell: a short accent; still no active arc.
//   active   - the strike: the body unwinds through the target.
//   endPose  - follow-through held past the target.
//   recovery - the return to stance; this is the risk window.
struct AttackPhaseProfile {
    float openingEnd = 0.22f;
    float signalEnd = 0.32f;
    float activeEnd = 0.60f;
    float endPoseEnd = 0.80f;
};

// Partition-of-unity weights for one sampled phase. They always sum to 1 so
// the pose cannot drift in amplitude between phases.
struct AttackPhaseWeights {
    float opening = 0.0f;
    float signal = 0.0f;
    float active = 0.0f;
    float endPose = 0.0f;
    float recovery = 0.0f;
};

// Samples the phase weights at `phase + phaseOffset` (clamped to 0..1). The
// offset is how overlapping action is expressed: a positive offset makes that
// segment lead (hips), a negative one makes it lag (chest, head).
AttackPhaseWeights SampleAttackPhases(float phase,
                                      const AttackPhaseProfile& profile,
                                      float phaseOffset = 0.0f);

// Human-readable name of the dominant phase, for preview and report readouts.
const char* AttackPhaseName(const AttackPhaseWeights& weights);

struct ImpactPresentation {
    bool active = false;
    Vector3 direction{};
    float magnitude = 0.0f;
    float guardPressure = 0.0f;
    bool guardBroken = false;
};

// The presentation event interface shared by preview tools, future player
// combat, enemy attacks, scripted events, AI, and networking.
struct CombatPresentationInput {
    CombatIntent intent = CombatIntent::Ready;
    float guardStrength = 0.0f;
    float actionPhase = 0.0f;
    float actionIntensity = 0.0f;
    ImpactPresentation impact{};
};

struct CultivationMotionConfig {
    float postureIntensity = 1.0f;
    float breathingAmplitude = 1.0f;
    float garmentResponsiveness = 1.0f;
    float strideExaggeration = 1.0f;
    float sprintPosture = 1.0f;
    float landingRecovery = 1.0f;
    float dodgePose = 1.0f;
    float idleMotion = 1.0f;

    float readyCrouch = 0.045f;
    float readyTorsoOpen = 0.050f;
    float readyArmLift = 0.20f;
    float readyLeadArm = 0.14f;
    float readyStanceWidth = 0.05f;
    // Committed stance: the lead foot is forward and the weight settles over
    // the rear leg instead of resting symmetrically on both.
    float readyLeadStance = 0.06f;
    float readyWeightShift = 0.012f;
    // Wuxia head line: combat head motion is calmer than a brawler's.
    float calmHead = 0.75f;
    float slowMovementThreshold = 0.35f;
    float slowStrideScale = 0.72f;
    float slowKneeBend = 0.10f;
    float slowTorsoUpright = 0.045f;
    float sprintStrideScale = 1.18f;
    float sprintShoulderDrive = 0.20f;
    float garmentFlowScale = 1.0f;
    float readyBreathScale = 0.55f;
};

// Attack timing and silhouette tuning. The five-phase profile is the shared
// timing vocabulary; the amplitudes shape each phase's read. Hips lead, chest
// follows, head settles last (per-segment phase offsets below).
struct AttackPresentationTuning {
    AttackPhaseProfile phases{};

    // Overlapping action, in phase fractions. Positive is ahead in time.
    float hipLead = 0.06f;
    float chestLag = 0.05f;
    float headLag = 0.12f;

    // Pelvis: load back in the telegraph, drive through the strike, settle.
    float pelvisCoilYaw = 0.22f;
    float pelvisDriveYaw = 0.26f;
    float pelvisFollowYaw = 0.10f;
    float pelvisCoilShift = 0.020f;   // toward the rear foot
    float pelvisDriveShift = 0.035f;  // toward the front foot
    float pelvisDrop = 0.030f;

    // Spine and chest: the torso unwinds after the hips and keeps going.
    float spineCoilYaw = 0.30f;
    float spineDriveYaw = 0.34f;
    float spineFollowYaw = 0.22f;
    float chestDriveYaw = 0.16f;
    float chestFollowYaw = 0.15f;
    float torsoLean = 0.14f;
    float torsoCoilLean = 0.05f;

    // Head: gaze stays on the target through the coil; the strike passes
    // under a stabilized head and the settle arrives last.
    float gazeKeep = 0.70f;
    float headDrive = 0.08f;

    // Arms: draw back and up, extend through the strike, cross at the end pose.
    float armDrive = 0.52f;
    float armCoil = 0.24f;
    float elbowCoil = 0.45f;
    float elbowDrive = 0.32f;
    float offArmCoil = 0.16f;
    float offArmTuck = 0.14f;

    // Legs: the rear leg loads, the front leg plants and absorbs.
    float rearLegLoad = 0.22f;
    float frontLegPlant = 0.16f;
    float kneeAbsorb = 0.20f;
    float rearHeelLift = 0.20f;
};

struct CombatPresentationTuning {
    float intentSharpness = 15.0f;
    float actionSharpness = 18.0f;
    float readyElbowBend = 0.35f;
    float readyGuardSpread = 0.18f;
    float guardStanceLean = 0.10f;
    float guardArmRaise = 0.55f;
    float guardElbowBend = 0.65f;
    float guardCrouch = 0.06f;
    float guardHipTurn = 0.14f;
    float guardImpactAbsorb = 0.65f;
    float guardBrokenRecoil = 0.42f;
    float guardBrokenArmSpread = 0.30f;
    float guardBrokenDecay = 2.8f;
    // Finite rise: an instantaneous recoil step whipped the weapon tip past
    // 40 m/s. The target still snaps to 1 on a guard-break impact, but the
    // applied blend follows it at this rate.
    float guardBrokenRise = 16.0f;
    float guardLeadFoot = 0.10f;
    // The guard commits slightly forward into the weapon line (digest:
    // comfortable 5-10 s hold), rather than sitting back on the heels.
    float guardWeightCommit = 0.012f;

    // Parry: a timed deflection, not a held block. The sweep is fast, holds
    // briefly at the deflect, and returns under control.
    float parrySweep = 0.22f;
    float parryWrist = 0.55f;
    float parryElbow = 0.35f;
    float parryPelvisYaw = 0.12f;
    float parryHoldStart = 0.22f;
    float parryHoldEnd = 0.45f;

    AttackPresentationTuning attack{};

    // Evade: near-zero anticipation. The arc is front-loaded and the late
    // frames settle into a guarded stance (vulnerable frames are back-loaded).
    float evadeTwist = 0.35f;
    float evadeLean = 0.22f;
    float evadeCrouch = 0.075f;
    float evadeBank = 0.16f;
    float evadeSettleStart = 0.55f;
    float evadeKnee = 0.30f;

    float recoverySettle = 0.12f;
    float staggerLean = 0.34f;
    float staggerTwist = 0.22f;
    float staggerKneeBend = 0.38f;
    float staggerArmSpread = 0.35f;

    // Hit reaction: the blow displaces the body and then releases. The head
    // lags the trunk so the reaction travels through the body.
    float hitReactionDecay = 4.2f;
    float hitWhipLag = 2.6f;
    float hitPelvisDisplace = 0.055f;
    float hitTrunkScale = 0.85f;
    float hitHeadScale = 0.55f;
    float hitKneeBuckle = 0.24f;

    float impactStiffness = 64.0f;
    float impactDamping = 13.0f;
    float impactImpulseScale = 0.45f;
    float impactEnergyDecay = 7.0f;
    float impactTorsoScale = 0.55f;
    float impactHeadScale = 0.35f;
    float impactArmScale = 0.30f;
    float impactKneeBend = 0.20f;
    float impactHipShift = 0.06f;
    float momentumSharpness = 8.0f;
    float momentumLeanScale = 0.10f;
    float momentumFollowThrough = 0.06f;
    float balanceVelocityScale = 0.10f;
    float balanceAccelerationScale = 0.06f;
    float balanceHipCounter = 0.45f;
    float secondaryVelocityResponse = 0.020f;
    float secondaryImpactResponse = 0.35f;
    float secondaryAttackResponse = 0.10f;
};

// Presentation-only tuning for the procedural wuxia character. None of these
// values are visible to gameplay.
struct CharacterPresentationConfig {
    float blendSharpness = 13.0f;
    float gaitRadiansPerMeter = 2.15f;
    float sprintGaitBoost = 0.85f;
    float airBlendSharpness = 12.0f;
    float dodgeBlendInSharpness = 28.0f;
    float dodgeBlendOutSharpness = 10.0f;
    float landingDecay = 7.0f;
    float landingVelocityScale = 12.0f;
    float turnResponse = 9.0f;
    float turnVelocityReference = 6.0f;

    float idleBreathRate = 1.65f;
    float idleBreathAmount = 0.012f;
    float idleSwayAmount = 0.007f;

    float pelvisBobWalk = 0.018f;
    float pelvisBobSprint = 0.022f;
    float pelvisSway = 0.035f;
    float torsoLeanWalk = 0.050f;
    float torsoLeanSprint = 0.090f;
    float torsoLeanAir = 0.100f;
    float torsoLeanDodge = 0.320f;
    float torsoLeanLanding = 0.180f;
    float torsoTwistWalk = 0.045f;
    float torsoTwistTurn = 0.220f;

    float armSwingWalk = 0.380f;
    float armSwingSprint = 0.450f;
    float armAirRaise = 0.180f;
    float armDodgeSweep = 0.550f;
    float elbowBendWalk = 0.180f;
    float elbowBendSprint = 0.350f;
    float elbowAirBend = 0.450f;

    float legSwingWalk = 0.500f;
    float legSwingSprint = 0.720f;
    float kneeLiftWalk = 0.550f;
    float kneeLiftSprint = 0.650f;
    float kneeAirTuck = 0.550f;
    float kneeLandingBend = 0.650f;
    float ankleCompensation = 0.250f;

    float skirtFlareWalk = 0.060f;
    float skirtFlareAir = 0.100f;
    float skirtFlareDodge = 0.160f;
    float skirtSway = 0.080f;
    float sashSwing = 0.220f;
    float hairSwing = 0.050f;

    float shadowRadius = 0.40f;
    float shadowOpacity = 0.10f;
    float shadowFadeHeight = 6.0f;

    CultivationMotionConfig cultivation{};
    CombatPresentationTuning combat{};
    LocomotionBiomechanicsConfig biomechanics{};
    CharacterDefinition body{};
};

inline constexpr std::size_t kCharacterDebugJointCapacity = 96;

struct CharacterDebugJoint {
    Matrix world{};
    Matrix local{};
    int parent = -1;
    // Parent-relative joint offset length from the rest layout. Used to detect
    // unintended stretching between posed and rest skeletons.
    float restLength = 0.0f;
};

// Presentation animation state exposed for engineering inspection. Values are
// copied after the layer stack has evaluated, so tools see the exact blends
// that produced the frame.
struct CharacterAnimationDiagnostics {
    float time = 0.0f;
    float gaitPhase = 0.0f;
    float locomotionBlend = 0.0f;
    float sprintBlend = 0.0f;
    float slowMovementBlend = 0.0f;
    float airBlend = 0.0f;
    float dodgeBlend = 0.0f;
    float landingBlend = 0.0f;
    float turnBlend = 0.0f;
    float guardBrokenBlend = 0.0f;
    float guardPressureBlend = 0.0f;
    float impactEnergy = 0.0f;
    float hitReaction = 0.0f;
    float stopSettle = 0.0f;
    AttackPhaseWeights attackPhases{};
    std::array<float, static_cast<std::size_t>(CombatIntent::Count)> combatIntentWeights{};
    Vector3 smoothedAcceleration{};
    Vector3 impactOffset{};
};

// Mesh-level engineering data gathered once when procedural resources are
// built. Counts are unique mesh-slot totals, not per-part instances.
struct CharacterMeshDiagnostics {
    int meshCount = 0;
    int vertexCount = 0;
    int triangleCount = 0;
    int indexCount = 0;
    int degenerateTriangles = 0;
    int invalidIndices = 0;
    int zeroLengthNormals = 0;
    BoundingBox bounds{};
    float buildMilliseconds = 0.0f;
    CharacterProportionAudit proportions{};
};

// Presentation-only engineering view filled during Draw. The Character
// Laboratory consumes it for hierarchy, joint, axis, balance, and diagnostic
// overlays without reaching into CharacterPresentation internals.
struct CharacterDebugFrame {
    std::array<CharacterDebugJoint, kCharacterDebugJointCapacity> joints{};
    std::size_t jointCount = 0;
    BodyMechanicsState mechanics{};
    CharacterAnimationDiagnostics animation{};
    CharacterMeshDiagnostics mesh{};
    Vector3 centerOfMass{};
    Vector3 leftFoot{};
    Vector3 rightFoot{};
};

// Presentation-only procedural wuxia character. It owns animation smoothing
// and GPU resources, reads an immutable player snapshot, and never writes
// gameplay state.
class CharacterPresentation {
public:
    explicit CharacterPresentation(const CharacterPresentationConfig& config = CharacterPresentationConfig{});
    ~CharacterPresentation();

    CharacterPresentation(const CharacterPresentation&) = delete;
    CharacterPresentation& operator=(const CharacterPresentation&) = delete;

    void Update(const PlayerRenderSnapshot& snapshot, float frameDelta);
    void Update(const PlayerRenderSnapshot& snapshot,
                const CombatPresentationInput& combatInput,
                float frameDelta);
    void Draw(const PlayerRenderSnapshot& snapshot, const CollisionWorld& collision);

    // Destroys and recreates the procedural mesh resources from a new body
    // definition. Call only from tool code on an explicit edit, never from the
    // per-frame update path. The GPU context must be active.
    void Rebuild(const CharacterDefinition& definition);

    void Reset();
    const CharacterDebugFrame& DebugFrame() const;

private:
    struct Resources;

    void CreateResources(const CharacterDefinition& definition);

    CharacterPresentationConfig config_{};
    std::unique_ptr<Resources> resources_;

    std::array<float, static_cast<std::size_t>(CombatIntent::Count)> combatIntentWeights_{};
    CombatPresentationInput combatInput_{};
    BodyMechanicsState mechanicsState_{};
    BiomechanicsFilter biomechanicsFilter_{};
    CharacterDebugFrame debugFrame_{};

    float time_ = 0.0f;
    float gaitPhase_ = 0.0f;
    float locomotionBlend_ = 0.0f;
    float sprintBlend_ = 0.0f;
    float slowMovementBlend_ = 0.0f;
    float airBlend_ = 0.0f;
    float dodgeBlend_ = 0.0f;
    float landingBlend_ = 0.0f;
    float landingImpulse_ = 0.0f;
    float turnBlend_ = 0.0f;
    float guardBrokenBlend_ = 0.0f;
    float guardBrokenTarget_ = 0.0f;
    float guardPressureBlend_ = 0.0f;
    float impactEnergy_ = 0.0f;

    Vector3 hitDirection_{};
    float hitReaction_ = 0.0f;
    float hitWhip_ = 0.0f;
    float hitImpulse_ = 0.0f;
    bool impactWasActive_ = false;

    Vector3 previousVelocity_{};
    Vector3 smoothedAcceleration_{};
    Vector3 impactOffset_{};
    Vector3 impactVelocity_{};

    float previousVerticalSpeed_ = 0.0f;
    float previousFacingYaw_ = 0.0f;
    bool wasGrounded_ = true;
    bool hasVelocityHistory_ = false;
};
