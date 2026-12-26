#include "CombatPreview.hpp"

#include <cmath>

#include "MathSmoothing.hpp"

CombatPreviewController::CombatPreviewController(const CombatPreviewConfig& config)
    : config_(config)
{
}

void CombatPreviewController::StartAction(CombatIntent intent, float duration)
{
    actionIntent_ = intent;
    actionDuration_ = math::Max(duration, math::kEpsilon);
    actionTimer_ = actionDuration_;
}

Vector3 CombatPreviewController::DirectionFromSelection(float facingYaw) const
{
    const Vector3 forward{-std::sin(facingYaw), 0.0f, -std::cos(facingYaw)};
    const Vector3 right{std::cos(facingYaw), 0.0f, -std::sin(facingYaw)};

    switch (directionIndex_) {
    case 0:
        return forward;
    case 1:
        return Vector3Negate(forward);
    case 2:
        return Vector3Negate(right);
    case 3:
        return right;
    default:
        return forward;
    }
}

CombatPresentationInput CombatPreviewController::Sample(float deltaTime, float facingYaw)
{
    const float dt = math::Clamp(deltaTime, 0.0f, 0.05f);
    actionTimer_ = math::Max(0.0f, actionTimer_ - dt);

    CombatPresentationInput output{};
    ImpactPresentation impact{};

    if (IsKeyPressed(config_.guardToggle)) {
        guardActive_ = !guardActive_;
    }
    if (IsKeyPressed(config_.directionForward)) {
        directionIndex_ = 0;
    }
    if (IsKeyPressed(config_.directionRear)) {
        directionIndex_ = 1;
    }
    if (IsKeyPressed(config_.directionLeft)) {
        directionIndex_ = 2;
    }
    if (IsKeyPressed(config_.directionRight)) {
        directionIndex_ = 3;
    }

    const Vector3 direction = DirectionFromSelection(facingYaw);
    auto triggerImpact = [&impact, &direction](float magnitude, bool guardBroken, float guardPressure) {
        impact.active = true;
        impact.direction = direction;
        impact.magnitude = magnitude;
        impact.guardPressure = guardPressure;
        impact.guardBroken = guardBroken;
    };

    if (IsKeyPressed(config_.guardImpact)) {
        triggerImpact(config_.guardImpactMagnitude, false, guardActive_ ? 1.0f : 0.0f);
    }
    if (IsKeyPressed(config_.guardBroken)) {
        triggerImpact(config_.guardBreakMagnitude, true, 1.0f);
        guardActive_ = false;
        StartAction(CombatIntent::Stagger, config_.staggerDuration);
    }
    if (IsKeyPressed(config_.guardRecovery)) {
        guardActive_ = true;
        StartAction(CombatIntent::Recovery, config_.guardRecoveryDuration);
    }
    if (IsKeyPressed(config_.guardEvade)) {
        guardActive_ = false;
        StartAction(CombatIntent::Evade, config_.evadeDuration);
    }
    if (IsKeyPressed(config_.dodge)) {
        StartAction(CombatIntent::Evade, config_.evadeDuration);
    }
    if (IsKeyPressed(config_.stagger)) {
        guardActive_ = false;
        StartAction(CombatIntent::Stagger, config_.staggerDuration);
    }
    if (IsKeyPressed(config_.recovery)) {
        StartAction(CombatIntent::Recovery, config_.recoveryDuration);
    }
    if (IsKeyPressed(config_.attack)) {
        StartAction(CombatIntent::Attack, config_.attackDuration);
    }
    if (IsKeyPressed(config_.parry)) {
        StartAction(CombatIntent::Parry, config_.parryDuration);
    }
    if (IsKeyPressed(config_.lightImpact)) {
        triggerImpact(config_.lightImpactMagnitude, false, guardActive_ ? 0.55f : 0.0f);
    }
    if (IsKeyPressed(config_.heavyImpact)) {
        triggerImpact(config_.heavyImpactMagnitude, false, guardActive_ ? 0.85f : 0.0f);
    }
    if (IsKeyPressed(config_.guardBreakImpact)) {
        triggerImpact(config_.guardBreakMagnitude, true, 1.0f);
        guardActive_ = false;
        StartAction(CombatIntent::Stagger, config_.staggerDuration);
    }
    if (IsKeyPressed(config_.staggerImpulse)) {
        triggerImpact(config_.staggerImpulseMagnitude, false, 0.0f);
        StartAction(CombatIntent::Stagger, config_.staggerDuration);
    }
    if (IsKeyPressed(config_.balanceLoss)) {
        triggerImpact(config_.balanceLossMagnitude, false, 0.0f);
        StartAction(CombatIntent::Stagger, config_.recoveryDuration);
    }

    if (actionTimer_ > 0.0f) {
        output.intent = actionIntent_;
        output.actionPhase = math::Saturate(1.0f - actionTimer_ / actionDuration_);
        output.actionIntensity = 1.0f;
    } else {
        output.intent = guardActive_ ? CombatIntent::Guard : CombatIntent::Ready;
    }

    output.guardStrength = guardActive_ ? 1.0f : 0.0f;
    output.impact = impact;
    return output;
}

void CombatPreviewController::Reset()
{
    directionIndex_ = 0;
    guardActive_ = false;
    actionTimer_ = 0.0f;
    actionDuration_ = 0.0f;
    actionIntent_ = CombatIntent::Ready;
}

bool CombatPreviewController::GuardActive() const
{
    return guardActive_;
}

const CombatPreviewConfig& CombatPreviewController::Config() const
{
    return config_;
}
