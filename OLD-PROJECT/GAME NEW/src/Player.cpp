#include "Player.hpp"

#include <cmath>

#include "MathSmoothing.hpp"

namespace {

Vector3 Horizontal(Vector3 value)
{
    value.y = 0.0f;
    return value;
}

Vector3 ForwardFromYaw(float yaw)
{
    return {-std::sin(yaw), 0.0f, -std::cos(yaw)};
}

float YawFromDirection(Vector3 direction)
{
    return std::atan2(-direction.x, -direction.z);
}

} // namespace

Player::Player(const PlayerConfig& config, Vector3 spawnPosition, float facingYaw)
    : config_(config)
{
    state_.position = spawnPosition;
    state_.facingYaw = facingYaw;

    previousKinematic_.position = spawnPosition;
    previousKinematic_.facingYaw = facingYaw;
}

void Player::Reset(Vector3 spawnPosition, float facingYaw, const CollisionWorld& world)
{
    state_ = SimulationState{};
    state_.position = spawnPosition;
    state_.facingYaw = facingYaw;

    float groundHeight = 0.0f;
    if (world.TryGetGroundHeight(spawnPosition.x,
                                 spawnPosition.z,
                                 config_.radius,
                                 spawnPosition.y + 2.0f,
                                 4.0f,
                                 groundHeight)
        && groundHeight <= spawnPosition.y + 0.5f) {
        state_.position.y = groundHeight + config_.skinWidth;
        state_.grounded = true;
        state_.coyoteTimer = config_.coyoteTime;
    }

    previousKinematic_.position = state_.position;
    previousKinematic_.facingYaw = state_.facingYaw;
}

void Player::FixedUpdate(const PlayerIntent& intent, float fixedDelta, const CollisionWorld& world)
{
    if (fixedDelta <= 0.0f) {
        return;
    }

    previousKinematic_.position = state_.position;
    previousKinematic_.facingYaw = state_.facingYaw;

    // Buffered actions and cooldowns are advanced before movement policy.
    state_.dodgeCooldownTimer = math::Max(0.0f, state_.dodgeCooldownTimer - fixedDelta);
    if (intent.jumpPressed) {
        state_.jumpBufferTimer = config_.jumpBufferTime;
    } else {
        state_.jumpBufferTimer = math::Max(0.0f, state_.jumpBufferTimer - fixedDelta);
    }

    Vector3 inputDirection = Horizontal(intent.moveDirection);
    float inputLengthSq = Vector3LengthSqr(inputDirection);
    if (inputLengthSq > 1.0f) {
        inputDirection = math::SafeNormalize(inputDirection);
        inputLengthSq = 1.0f;
    }

    if (intent.dodgePressed
        && !state_.dodging
        && state_.dodgeCooldownTimer <= 0.0f
        && (state_.grounded || config_.allowAirDodge)) {
        const Vector3 fallback = ForwardFromYaw(state_.facingYaw);
        Vector3 dodgeDirection = inputLengthSq > math::kEpsilon
            ? inputDirection
            : fallback;
        dodgeDirection = math::SafeNormalize(Horizontal(dodgeDirection), fallback);

        state_.dodgeDirection = dodgeDirection;
        state_.dodging = true;
        state_.dodgeTimer = config_.dodgeDuration;
        state_.dodgeCooldownTimer = config_.dodgeDuration + config_.dodgeCooldown;
    }

    // Horizontal intent becomes velocity. Dodging is an exclusive movement
    // mode and never reads camera or animation state.
    if (state_.dodging) {
        const float duration = math::Max(config_.dodgeDuration, math::kEpsilon);
        const float t = math::Saturate(1.0f - state_.dodgeTimer / duration);
        const float speed = math::Lerp(config_.dodgeSpeed,
                                      config_.dodgeSpeed * config_.dodgeEndSpeedScale,
                                      t * t);
        state_.velocity.x = state_.dodgeDirection.x * speed;
        state_.velocity.z = state_.dodgeDirection.z * speed;
    } else {
        const bool hasInput = inputLengthSq > math::kEpsilon;
        const float targetSpeed = intent.sprintHeld ? config_.sprintSpeed : config_.walkSpeed;
        const Vector3 targetVelocity = Vector3Scale(inputDirection, targetSpeed);
        const float acceleration = state_.grounded
            ? (hasInput ? config_.groundAcceleration : config_.groundDeceleration)
            : (hasInput ? config_.airAcceleration : config_.airDeceleration);

        Vector3 horizontalVelocity{state_.velocity.x, 0.0f, state_.velocity.z};
        horizontalVelocity = math::MoveTowards(horizontalVelocity, targetVelocity, acceleration * fixedDelta);
        state_.velocity.x = horizontalVelocity.x;
        state_.velocity.z = horizontalVelocity.z;
    }

    UpdateFacing(intent, inputLengthSq, fixedDelta);

    if (!state_.dodging && state_.jumpBufferTimer > 0.0f && state_.coyoteTimer > 0.0f) {
        state_.velocity.y = config_.jumpSpeed;
        state_.grounded = false;
        state_.coyoteTimer = 0.0f;
        state_.jumpBufferTimer = 0.0f;
        state_.jumpCutAvailable = true;
    }

    if (state_.jumpCutAvailable && !intent.jumpHeld && state_.velocity.y > 0.0f) {
        state_.velocity.y *= config_.jumpReleaseMultiplier;
        state_.jumpCutAvailable = false;
    }
    if (state_.velocity.y <= 0.0f) {
        state_.jumpCutAvailable = false;
    }

    const float gravityScale = (state_.velocity.y > 0.0f && intent.jumpHeld)
        ? config_.riseGravityScale
        : config_.fallGravityScale;
    state_.velocity.y -= config_.gravity * gravityScale * fixedDelta;
    if (state_.velocity.y < -config_.maxFallSpeed) {
        state_.velocity.y = -config_.maxFallSpeed;
    }

    MoveHorizontal(world, {state_.velocity.x * fixedDelta, 0.0f, state_.velocity.z * fixedDelta});

    const float verticalDelta = state_.velocity.y * fixedDelta;
    const VerticalMoveResult vertical = world.MoveVertical(state_.position,
                                                           config_.radius,
                                                           config_.height,
                                                           verticalDelta);
    state_.position = vertical.position;

    const bool hitCeiling = vertical.collided && verticalDelta > 0.0f;
    if (vertical.collided) {
        state_.velocity.y = 0.0f;
        if (verticalDelta < 0.0f) {
            state_.position.y += config_.skinWidth;
            state_.grounded = true;
        } else {
            state_.grounded = false;
        }
    } else {
        state_.grounded = false;
    }

    // Stair descent and small ledge transitions stay glued to the surface. The
    // probe is skipped while rising or after a ceiling hit.
    if (!hitCeiling && state_.velocity.y <= 0.0f) {
        float groundHeight = 0.0f;
        const float probeFrom = state_.position.y + 0.05f;
        const float probeDistance = config_.groundSnapDistance + 0.05f;
        if (world.TryGetGroundHeight(state_.position.x,
                                     state_.position.z,
                                     config_.radius,
                                     probeFrom,
                                     probeDistance,
                                     groundHeight)) {
            const float gap = state_.position.y - groundHeight;
            if (gap >= -0.05f && gap <= probeDistance) {
                state_.position.y = groundHeight + config_.skinWidth;
                state_.velocity.y = 0.0f;
                state_.grounded = true;
            }
        }
    }

    if (state_.grounded) {
        state_.coyoteTimer = config_.coyoteTime;
    } else {
        state_.coyoteTimer = math::Max(0.0f, state_.coyoteTimer - fixedDelta);
    }

    if (state_.dodging) {
        state_.dodgeTimer = math::Max(0.0f, state_.dodgeTimer - fixedDelta);
        if (state_.dodgeTimer <= 0.0f) {
            state_.dodging = false;
        }
    }
}

void Player::MoveHorizontal(const CollisionWorld& world, Vector3 displacement)
{
    const float distance = Vector3Length(displacement);
    if (distance < math::kEpsilon) {
        return;
    }

    constexpr float kMaxSubstep = 0.10f;
    constexpr int kMaxSubsteps = 4;
    const int requested = static_cast<int>(std::ceil(distance / kMaxSubstep));
    const int substeps = math::Clamp(requested, 1, kMaxSubsteps);
    const Vector3 step = Vector3Scale(displacement, 1.0f / static_cast<float>(substeps));

    bool blockX = false;
    bool blockZ = false;

    for (int i = 0; i < substeps; ++i) {
        if (!blockX && std::fabs(step.x) > math::kEpsilon) {
            Vector3 candidate = state_.position;
            candidate.x += step.x;
            if (!world.CylinderOverlaps(candidate, config_.radius, config_.height)) {
                state_.position = candidate;
            } else if (!TryStepUp(world, candidate)) {
                state_.velocity.x = 0.0f;
                blockX = true;
            }
        }

        if (!blockZ && std::fabs(step.z) > math::kEpsilon) {
            Vector3 candidate = state_.position;
            candidate.z += step.z;
            if (!world.CylinderOverlaps(candidate, config_.radius, config_.height)) {
                state_.position = candidate;
            } else if (!TryStepUp(world, candidate)) {
                state_.velocity.z = 0.0f;
                blockZ = true;
            }
        }
    }
}

bool Player::TryStepUp(const CollisionWorld& world, Vector3 candidate)
{
    if (!state_.grounded) {
        return false;
    }

    const float oldY = state_.position.y;
    Vector3 raised = candidate;
    raised.y = oldY + config_.stepHeight;
    if (world.CylinderOverlaps(raised, config_.radius, config_.height)) {
        return false;
    }

    const float searchFrom = oldY + config_.stepHeight + config_.skinWidth;
    const float searchDistance = config_.stepHeight + config_.skinWidth * 2.0f;
    float supportHeight = 0.0f;
    if (!world.TryGetGroundHeight(candidate.x,
                                  candidate.z,
                                  config_.radius,
                                  searchFrom,
                                  searchDistance,
                                  supportHeight)) {
        return false;
    }
    if (supportHeight <= oldY + 0.005f) {
        return false;
    }

    raised.y = supportHeight + config_.skinWidth;
    if (world.CylinderOverlaps(raised, config_.radius, config_.height)) {
        return false;
    }

    state_.position = raised;
    return true;
}

void Player::UpdateFacing(const PlayerIntent& intent, float inputLengthSq, float fixedDelta)
{
    Vector3 facingVector{};
    float sharpness = config_.turnSharpness;

    if (state_.dodging) {
        facingVector = state_.dodgeDirection;
        sharpness = config_.dodgeTurnSharpness;
    } else if (inputLengthSq > math::kEpsilon) {
        facingVector = Horizontal(intent.moveDirection);
    } else {
        facingVector = Horizontal(state_.velocity);
    }

    if (Vector3LengthSqr(facingVector) < math::kEpsilon) {
        return;
    }

    const float targetYaw = YawFromDirection(facingVector);
    state_.facingYaw = math::DampAngle(state_.facingYaw, targetYaw, sharpness, fixedDelta);
}

PlayerRenderSnapshot Player::MakeRenderSnapshot(float alpha) const
{
    PlayerRenderSnapshot snapshot{};
    snapshot.position = math::Interpolate(previousKinematic_.position, state_.position, alpha);
    snapshot.facingYaw = math::InterpolateAngle(previousKinematic_.facingYaw, state_.facingYaw, alpha);
    snapshot.velocity = state_.velocity;
    snapshot.horizontalSpeed = std::sqrt(state_.velocity.x * state_.velocity.x
                                         + state_.velocity.z * state_.velocity.z);
    snapshot.speedNormalized = math::Saturate(snapshot.horizontalSpeed
                                             / math::Max(config_.walkSpeed, math::kEpsilon));
    snapshot.sprintNormalized = math::Saturate(
        (snapshot.horizontalSpeed - config_.walkSpeed)
        / math::Max(config_.sprintSpeed - config_.walkSpeed, math::kEpsilon));
    snapshot.dodgePhase = state_.dodging
        ? math::Saturate(1.0f - state_.dodgeTimer / math::Max(config_.dodgeDuration, math::kEpsilon))
        : 0.0f;
    snapshot.grounded = state_.grounded;
    snapshot.dodging = state_.dodging;
    return snapshot;
}

const PlayerConfig& Player::Config() const
{
    return config_;
}
