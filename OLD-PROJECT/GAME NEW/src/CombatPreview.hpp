#pragma once

#include "CharacterPresentation.hpp"
#include "raylib.h"

// Development-only key map for injecting presentation events. These bindings
// are deliberately separate from production gameplay input.
struct CombatPreviewConfig {
    KeyboardKey guardToggle = KEY_G;
    KeyboardKey guardImpact = KEY_I;
    KeyboardKey guardBroken = KEY_O;
    KeyboardKey guardRecovery = KEY_P;
    KeyboardKey guardEvade = KEY_K;
    KeyboardKey dodge = KEY_L;
    KeyboardKey stagger = KEY_T;
    KeyboardKey recovery = KEY_Y;
    KeyboardKey attack = KEY_J;
    KeyboardKey parry = KEY_F;

    KeyboardKey directionForward = KEY_UP;
    KeyboardKey directionRear = KEY_DOWN;
    KeyboardKey directionLeft = KEY_LEFT;
    KeyboardKey directionRight = KEY_RIGHT;

    KeyboardKey lightImpact = KEY_ONE;
    KeyboardKey heavyImpact = KEY_TWO;
    KeyboardKey guardBreakImpact = KEY_THREE;
    KeyboardKey staggerImpulse = KEY_FOUR;
    KeyboardKey balanceLoss = KEY_FIVE;
    KeyboardKey overlayToggle = KEY_F1;

    float guardImpactMagnitude = 0.65f;
    float lightImpactMagnitude = 0.35f;
    float heavyImpactMagnitude = 1.00f;
    float guardBreakMagnitude = 1.20f;
    float staggerImpulseMagnitude = 0.80f;
    float balanceLossMagnitude = 0.50f;

    float evadeDuration = 0.30f;
    float staggerDuration = 0.55f;
    float recoveryDuration = 0.40f;
    float guardRecoveryDuration = 0.35f;
    float attackDuration = 0.90f;
    float parryDuration = 0.30f;
};

// Replaces a future combat system during development. It reads keyboard input
// and emits the same CombatPresentationInput consumed by CharacterPresentation;
// it never touches Player, CollisionWorld, camera, or gameplay state.
class CombatPreviewController {
public:
    explicit CombatPreviewController(const CombatPreviewConfig& config = CombatPreviewConfig{});

    CombatPresentationInput Sample(float deltaTime, float facingYaw);
    void Reset();
    bool GuardActive() const;
    const CombatPreviewConfig& Config() const;

private:
    void StartAction(CombatIntent intent, float duration);
    Vector3 DirectionFromSelection(float facingYaw) const;

    CombatPreviewConfig config_{};
    int directionIndex_ = 0;
    bool guardActive_ = false;
    float actionTimer_ = 0.0f;
    float actionDuration_ = 0.0f;
    CombatIntent actionIntent_ = CombatIntent::Ready;
};
