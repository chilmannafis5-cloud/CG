#pragma once

#include "CollisionWorld.hpp"
#include "raylib.h"

// All gameplay tuning for the character controller lives here. Systems read a
// const reference to this structure; only the composition root decides how a
// Player is configured.
struct PlayerConfig {
    float radius = 0.34f;
    float height = 1.75f;
    float skinWidth = 0.002f;

    float walkSpeed = 4.4f;
    float sprintSpeed = 7.2f;
    float groundAcceleration = 34.0f;
    float groundDeceleration = 40.0f;
    float airAcceleration = 12.0f;
    float airDeceleration = 5.0f;

    float turnSharpness = 16.0f;
    float dodgeTurnSharpness = 34.0f;

    float gravity = 26.0f;
    float riseGravityScale = 0.82f;
    float fallGravityScale = 1.28f;
    float jumpSpeed = 8.2f;
    float jumpReleaseMultiplier = 0.45f;
    float maxFallSpeed = 30.0f;
    float coyoteTime = 0.12f;
    float jumpBufferTime = 0.12f;

    float stepHeight = 0.36f;
    float groundSnapDistance = 0.30f;

    float dodgeSpeed = 10.5f;
    float dodgeEndSpeedScale = 0.35f;
    float dodgeDuration = 0.28f;
    float dodgeCooldown = 0.42f;
    bool allowAirDodge = false;
};

// World-space intent. Camera-relative conversion happens in the input layer,
// before simulation, so the Player never reads camera state.
struct PlayerIntent {
    Vector3 moveDirection{};
    bool jumpPressed = false;
    bool jumpHeld = false;
    bool sprintHeld = false;
    bool dodgePressed = false;
};

// Immutable presentation view of the player. Camera, animation, and rendering
// may read it; none of them can write simulation state through it.
struct PlayerRenderSnapshot {
    Vector3 position{};
    Vector3 velocity{};
    float facingYaw = 0.0f;
    float horizontalSpeed = 0.0f;
    float speedNormalized = 0.0f;
    float sprintNormalized = 0.0f;
    float dodgePhase = 0.0f;
    bool grounded = false;
    bool dodging = false;
};

// Deterministic fixed-step character controller. It owns its simulation state
// and the previous kinematic sample used for render interpolation. Collision
// geometry is read-only input; step-up and ground-snap policy stay here.
class Player {
public:
    Player(const PlayerConfig& config, Vector3 spawnPosition, float facingYaw);

    void FixedUpdate(const PlayerIntent& intent, float fixedDelta, const CollisionWorld& world);
    void Reset(Vector3 spawnPosition, float facingYaw, const CollisionWorld& world);

    PlayerRenderSnapshot MakeRenderSnapshot(float alpha) const;
    const PlayerConfig& Config() const;

private:
    struct KinematicState {
        Vector3 position{};
        float facingYaw = 0.0f;
    };

    struct SimulationState {
        Vector3 position{};
        Vector3 velocity{};
        float facingYaw = 0.0f;
        bool grounded = false;
        bool dodging = false;
        bool jumpCutAvailable = false;
        float coyoteTimer = 0.0f;
        float jumpBufferTimer = 0.0f;
        float dodgeTimer = 0.0f;
        float dodgeCooldownTimer = 0.0f;
        Vector3 dodgeDirection{};
    };

    void MoveHorizontal(const CollisionWorld& world, Vector3 displacement);
    bool TryStepUp(const CollisionWorld& world, Vector3 candidate);
    void UpdateFacing(const PlayerIntent& intent, float inputLengthSq, float fixedDelta);

    PlayerConfig config_{};
    SimulationState state_{};
    KinematicState previousKinematic_{};
};
