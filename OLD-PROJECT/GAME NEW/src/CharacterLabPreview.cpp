#include "CharacterLabPreview.hpp"

#include <cmath>

#include "MathSmoothing.hpp"

namespace {

float JumpTotalDuration(const LabPreviewConfig& config)
{
    return config.jumpAnticipationTime + config.jumpRiseTime + config.jumpApexTime
        + config.jumpFallTime + config.jumpLandingTime + config.jumpRecoveryTime;
}

} // namespace

const char* LabStateName(LabState state)
{
    switch (state) {
    case LabState::Idle:
        return "Idle";
    case LabState::Walk:
        return "Walk";
    case LabState::Run:
        return "Run";
    case LabState::Jump:
        return "Jump";
    case LabState::Guard:
        return "Guard";
    case LabState::GuardImpact:
        return "Guard Impact";
    case LabState::Stagger:
        return "Stagger";
    case LabState::Dodge:
        return "Dodge";
    case LabState::Turn:
        return "Turn";
    case LabState::Stop:
        return "Stop";
    case LabState::Attack:
        return "Attack";
    case LabState::Hit:
        return "Hit";
    case LabState::Count:
        break;
    }
    return "Unknown";
}

const char* LabStateShortcut(LabState state)
{
    switch (state) {
    case LabState::Idle:
        return "1";
    case LabState::Walk:
        return "2";
    case LabState::Run:
        return "3";
    case LabState::Jump:
        return "4";
    case LabState::Guard:
        return "5";
    case LabState::GuardImpact:
        return "6";
    case LabState::Stagger:
        return "7";
    case LabState::Dodge:
        return "8";
    case LabState::Turn:
        return "9";
    case LabState::Stop:
        return "0";
    case LabState::Attack:
        return "-";
    case LabState::Hit:
        return "=";
    case LabState::Count:
        break;
    }
    return "-";
}

LabPreviewDriver::LabPreviewDriver(const LabPreviewConfig& config)
    : config_(config)
{
    Reset();
}

void LabPreviewDriver::SetState(LabState state)
{
    if (state_ == state) {
        return;
    }
    state_ = state;
    stateTime_ = 0.0f;
    if (state_ == LabState::Jump) {
        jumpTime_ = 0.0f;
    }
    if (state_ == LabState::Walk || state_ == LabState::Run || state_ == LabState::Turn) {
        turnPhase_ = 0.0f;
    }
}

LabState LabPreviewDriver::State() const
{
    return state_;
}

void LabPreviewDriver::Update(float frameDelta)
{
    const float delta = math::Clamp(frameDelta, 0.0f, 0.05f);
    stateTime_ += delta;
    time_ += delta;

    // Speed ramps instead of snapping, so starting, stopping, and switching
    // preview states preserve inertia.
    const float targetSpeed = TargetSpeedForState();
    const float response = targetSpeed > speed_ ? config_.acceleration : config_.deceleration;
    speed_ = math::ExponentialDecay(speed_, targetSpeed, response, delta);

    // Root rotation: walk/run sweep through a turning arc, idle sways subtly.
    float targetYaw = 0.0f;
    if (state_ == LabState::Walk || state_ == LabState::Run) {
        const float turnRate = state_ == LabState::Run ? config_.runTurnRate : config_.walkTurnRate;
        turnPhase_ += delta * turnRate;
        targetYaw = std::sin(turnPhase_) * config_.turnAmplitude;
    } else if (state_ == LabState::Turn) {
        // Turn in place: a slow pivot that reverses at the extremes, so the
        // bank, the hip lead, and the head counter-rotation are all exercised.
        turnPhase_ += delta * config_.turnRate;
        targetYaw = std::sin(turnPhase_) * config_.turnPlaceAmplitude;
    } else if (state_ == LabState::Idle) {
        targetYaw = std::sin(time_ * config_.idleSwayRate) * config_.idleSwayAmplitude;
    }
    facingYaw_ = math::DampAngle(facingYaw_, targetYaw, config_.facingSharpness, delta);

    UpdateJump(delta);
    UpdateCombat();

    // Assemble the synthesized snapshot.
    pose_.snapshot.position = {0.0f, jumpHeight_, 0.0f};
    pose_.snapshot.facingYaw = facingYaw_;
    pose_.snapshot.horizontalSpeed = speed_;
    pose_.snapshot.speedNormalized = math::Saturate(speed_ / config_.runSpeed);
    pose_.snapshot.sprintNormalized = math::Saturate(speed_ / config_.runSpeed);
    pose_.snapshot.grounded = jumpGrounded_;
    pose_.snapshot.dodging = state_ == LabState::Dodge;
    pose_.snapshot.dodgePhase = state_ == LabState::Dodge
        ? std::fmod(stateTime_ / config_.dodgeCycleTime, 1.0f)
        : 0.0f;

    const Vector3 forward{-std::sin(facingYaw_), 0.0f, -std::cos(facingYaw_)};
    pose_.snapshot.velocity.x = forward.x * speed_;
    pose_.snapshot.velocity.z = forward.z * speed_;
    pose_.snapshot.velocity.y = jumpVerticalSpeed_;
}

void LabPreviewDriver::Reset()
{
    state_ = LabState::Idle;
    stateTime_ = 0.0f;
    speed_ = 0.0f;
    facingYaw_ = 0.0f;
    turnPhase_ = 0.0f;
    time_ = 0.0f;
    jumpTime_ = 0.0f;
    jumpHeight_ = 0.0f;
    jumpVerticalSpeed_ = 0.0f;
    jumpGrounded_ = true;
    jumpPhase_ = "Grounded";
    pose_ = LabPose{};
}

const LabPose& LabPreviewDriver::Pose() const
{
    return pose_;
}

float LabPreviewDriver::Speed() const
{
    return speed_;
}

float LabPreviewDriver::FacingYaw() const
{
    return facingYaw_;
}

bool LabPreviewDriver::Grounded() const
{
    return jumpGrounded_;
}

const char* LabPreviewDriver::PhaseName() const
{
    switch (state_) {
    case LabState::Jump:
        return jumpPhase_;
    case LabState::GuardImpact:
        return std::fmod(stateTime_, config_.guardImpactInterval) < 0.10f ? "Impact" : "Settling";
    case LabState::Stagger:
        return std::fmod(stateTime_, config_.staggerCycleTime) < 0.10f ? "Impact" : "Recovery";
    case LabState::Dodge:
        return "Evade";
    case LabState::Walk:
    case LabState::Run:
        return speed_ < TargetSpeedForState() - 0.2f ? "Accelerating"
             : speed_ > TargetSpeedForState() + 0.2f ? "Decelerating"
             : "Cruising";
    case LabState::Stop: {
        const float target = TargetSpeedForState();
        if (target <= 0.0f) {
            return speed_ > 0.4f ? "Braking" : "Settled";
        }
        return speed_ < config_.walkSpeed - 0.2f ? "Accelerating" : "Cruising";
    }
    case LabState::Turn:
        return std::cos(turnPhase_) >= 0.0f ? "Pivot Left" : "Pivot Right";
    case LabState::Attack: {
        const float t = std::fmod(stateTime_, config_.attackCycleTime);
        if (t >= config_.attackPreviewDuration) {
            return "Recover";
        }
        const float phase = math::Saturate(
            t / math::Max(config_.attackPreviewDuration, math::kEpsilon));
        return AttackPhaseName(SampleAttackPhases(phase, config_.attackPhases));
    }
    case LabState::Hit: {
        const float cycle = std::fmod(stateTime_, config_.hitCycleTime);
        return cycle < 0.10f ? "Impact" : cycle < 0.55f ? "Reeling" : "Settling";
    }
    case LabState::Idle:
        return speed_ > 0.05f ? "Settling" : "Breathing";
    case LabState::Guard:
        return "Guard";
    case LabState::Count:
        break;
    }
    return "-";
}

float LabPreviewDriver::TargetSpeedForState() const
{
    switch (state_) {
    case LabState::Walk:
        return config_.walkSpeed;
    case LabState::Run:
        return config_.runSpeed;
    case LabState::Jump:
        return 0.0f;
    case LabState::Dodge:
        return config_.walkSpeed * 0.7f;
    case LabState::Stop:
        return std::fmod(stateTime_, config_.stopCycleTime) < config_.stopCycleTime * 0.5f
            ? config_.walkSpeed
            : 0.0f;
    case LabState::Idle:
    case LabState::Guard:
    case LabState::GuardImpact:
    case LabState::Stagger:
    case LabState::Turn:
    case LabState::Attack:
    case LabState::Hit:
    case LabState::Count:
        break;
    }
    return 0.0f;
}

void LabPreviewDriver::UpdateJump(float frameDelta)
{
    if (state_ != LabState::Jump) {
        jumpHeight_ = 0.0f;
        jumpVerticalSpeed_ = 0.0f;
        jumpGrounded_ = true;
        jumpPhase_ = "Grounded";
        return;
    }

    jumpTime_ += frameDelta;
    const float total = JumpTotalDuration(config_);
    if (jumpTime_ >= total) {
        jumpTime_ = std::fmod(jumpTime_, total);
    }

    const float anticipationEnd = config_.jumpAnticipationTime;
    const float riseEnd = anticipationEnd + config_.jumpRiseTime;
    const float apexEnd = riseEnd + config_.jumpApexTime;
    const float fallEnd = apexEnd + config_.jumpFallTime;
    const float landingEnd = fallEnd + config_.jumpLandingTime;

    // Height is the single source of truth; vertical speed is its measured
    // derivative, so the reported velocity always matches the actual root
    // motion (no piecewise formula mismatches at phase boundaries).
    const float previousHeight = jumpHeight_;
    if (jumpTime_ < anticipationEnd) {
        jumpHeight_ = 0.0f;
        jumpGrounded_ = true;
        jumpPhase_ = "Anticipation";
    } else if (jumpTime_ < riseEnd) {
        const float t = (jumpTime_ - anticipationEnd) / config_.jumpRiseTime;
        const float eased = 1.0f - (1.0f - t) * (1.0f - t);
        jumpHeight_ = config_.jumpHeight * eased;
        jumpGrounded_ = false;
        jumpPhase_ = "Rise";
    } else if (jumpTime_ < apexEnd) {
        const float t = (jumpTime_ - riseEnd) / config_.jumpApexTime;
        jumpHeight_ = config_.jumpHeight * (1.0f + 0.03f * std::sin(t * math::kPi));
        jumpGrounded_ = false;
        jumpPhase_ = "Apex";
    } else if (jumpTime_ < fallEnd) {
        const float t = (jumpTime_ - apexEnd) / config_.jumpFallTime;
        jumpHeight_ = config_.jumpHeight * (1.0f - t * t);
        jumpGrounded_ = false;
        jumpPhase_ = "Fall";
    } else if (jumpTime_ < landingEnd) {
        jumpHeight_ = 0.0f;
        jumpGrounded_ = true;
        jumpPhase_ = "Landing";
    } else {
        jumpHeight_ = 0.0f;
        jumpGrounded_ = true;
        jumpPhase_ = "Recovery";
    }
    jumpVerticalSpeed_ = frameDelta > math::kEpsilon
        ? (jumpHeight_ - previousHeight) / frameDelta
        : 0.0f;
}

void LabPreviewDriver::UpdateCombat()
{
    pose_.combat = CombatPresentationInput{};

    switch (state_) {
    case LabState::Guard:
        pose_.combat.intent = CombatIntent::Guard;
        pose_.combat.guardStrength = 1.0f;
        break;
    case LabState::GuardImpact: {
        pose_.combat.intent = CombatIntent::Guard;
        pose_.combat.guardStrength = 1.0f;
        const float cycle = std::fmod(stateTime_, config_.guardImpactInterval);
        pose_.combat.impact.active = cycle < 0.10f;
        pose_.combat.impact.direction = {0.0f, 0.0f, 1.0f};
        pose_.combat.impact.magnitude = 0.85f;
        pose_.combat.impact.guardPressure = 1.0f;
        break;
    }
    case LabState::Stagger: {
        pose_.combat.intent = CombatIntent::Stagger;
        const float cycle = std::fmod(stateTime_, config_.staggerCycleTime);
        pose_.combat.actionPhase = math::Saturate(cycle / 0.70f);
        pose_.combat.actionIntensity = 1.0f;
        pose_.combat.impact.active = cycle < 0.10f;
        pose_.combat.impact.direction = {1.0f, 0.0f, 0.0f};
        pose_.combat.impact.magnitude = 1.0f;
        break;
    }
    case LabState::Dodge:
        pose_.combat.intent = CombatIntent::Evade;
        pose_.combat.actionPhase = pose_.snapshot.dodgePhase;
        pose_.combat.actionIntensity = 1.0f;
        break;
    case LabState::Attack: {
        const float t = std::fmod(stateTime_, config_.attackCycleTime);
        if (t < config_.attackPreviewDuration) {
            pose_.combat.intent = CombatIntent::Attack;
            pose_.combat.actionPhase = math::Saturate(
                t / math::Max(config_.attackPreviewDuration, math::kEpsilon));
            pose_.combat.actionIntensity = 1.0f;
        } else {
            pose_.combat.intent = CombatIntent::Ready;
        }
        break;
    }
    case LabState::Hit: {
        const float cycle = std::fmod(stateTime_, config_.hitCycleTime);
        pose_.combat.intent = cycle < 0.90f ? CombatIntent::Stagger : CombatIntent::Recovery;
        pose_.combat.actionPhase = math::Saturate(cycle / 0.90f);
        pose_.combat.actionIntensity = 1.0f;
        pose_.combat.impact.active = cycle < 0.08f;
        pose_.combat.impact.direction = {0.0f, 0.0f, 1.0f};
        pose_.combat.impact.magnitude = 1.0f;
        break;
    }
    case LabState::Idle:
    case LabState::Walk:
    case LabState::Run:
    case LabState::Jump:
    case LabState::Turn:
    case LabState::Stop:
    case LabState::Count:
        pose_.combat.intent = CombatIntent::Ready;
        break;
    }
}
