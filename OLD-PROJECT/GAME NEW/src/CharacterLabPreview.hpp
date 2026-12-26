#pragma once

#include <cstdint>

#include "CharacterPresentation.hpp"
#include "Player.hpp"

// Preview states are inspection fixtures, not gameplay modes. The driver
// synthesizes PlayerRenderSnapshot and CombatPresentationInput values so the
// presentation stack can be exercised without instantiating gameplay.
//
// The rail order is also the automation scenario order. The first eight keep
// their established shortcut keys; the extended fundamentals use 9, 0, - and =.
enum class LabState : int {
    Idle = 0,
    Walk,
    Run,
    Jump,
    Guard,
    GuardImpact,
    Stagger,
    Dodge,
    Turn,
    Stop,
    Attack,
    Hit,
    Count
};

const char* LabStateName(LabState state);
const char* LabStateShortcut(LabState state);

struct LabPose {
    PlayerRenderSnapshot snapshot{};
    CombatPresentationInput combat{};
};

struct LabPreviewConfig {
    float walkSpeed = 2.2f;
    float runSpeed = 6.8f;
    float acceleration = 9.0f;
    float deceleration = 12.0f;

    float walkTurnRate = 0.85f;
    float runTurnRate = 1.20f;
    float turnAmplitude = 0.60f;
    float idleSwayAmplitude = 0.025f;
    float idleSwayRate = 0.35f;
    float facingSharpness = 8.0f;

    float jumpHeight = 0.90f;
    float jumpAnticipationTime = 0.22f;
    float jumpRiseTime = 0.30f;
    float jumpApexTime = 0.14f;
    float jumpFallTime = 0.28f;
    float jumpLandingTime = 0.14f;
    float jumpRecoveryTime = 0.42f;

    float guardImpactInterval = 1.20f;
    float staggerCycleTime = 1.30f;
    float dodgeCycleTime = 0.90f;
    float turnRate = 1.10f;
    float turnPlaceAmplitude = 1.30f;
    float stopCycleTime = 2.80f;
    // Five-phase proportions of a light attack (fractions of the clip):
    // opening 0.22 (~0.20 s), signal ends 0.32, strike ends 0.58, end pose
    // ends 0.80 (~0.20 s hold), recovery to 1.0. Signal + strike = 0.36 of the
    // clip (>= 340 ms at the default 0.90 s attack), the strike is the
    // shortest phase, and recovery is a real opportunity window.
    float attackPreviewDuration = 0.90f;
    float attackCycleTime = 1.50f;
    float hitCycleTime = 1.40f;
    // Preview phase labels use the same default profile as the presentation.
    AttackPhaseProfile attackPhases{};
};

// Presentation-input synthesizer for the Character Laboratory. It owns only
// preview timers, ramped speed, facing, and the current synthesized pose. It is
// not a simulation: position is fixed except for the jump arc, and no gameplay
// state exists or is mutated.
class LabPreviewDriver {
public:
    explicit LabPreviewDriver(const LabPreviewConfig& config = LabPreviewConfig{});

    void SetState(LabState state);
    LabState State() const;

    void Update(float frameDelta);
    void Reset();

    const LabPose& Pose() const;
    float Speed() const;
    float FacingYaw() const;
    bool Grounded() const;
    const char* PhaseName() const;

private:
    float TargetSpeedForState() const;
    void UpdateJump(float frameDelta);
    void UpdateCombat();

    LabPreviewConfig config_{};
    LabState state_ = LabState::Idle;
    LabPose pose_{};

    float stateTime_ = 0.0f;
    float speed_ = 0.0f;
    float facingYaw_ = 0.0f;
    float turnPhase_ = 0.0f;
    float time_ = 0.0f;

    float jumpTime_ = 0.0f;
    float jumpHeight_ = 0.0f;
    float jumpVerticalSpeed_ = 0.0f;
    bool jumpGrounded_ = true;
    const char* jumpPhase_ = "Grounded";
};
