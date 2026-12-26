#include "CameraRig.hpp"

#include <cmath>

#include "CollisionWorld.hpp"
#include "MathSmoothing.hpp"
#include "Player.hpp"

CameraRig::CameraRig(const CameraConfig& config, float initialYaw)
    : config_(config)
{
    camera_.up = {0.0f, 1.0f, 0.0f};
    camera_.fovy = config_.fieldOfView;
    camera_.projection = CAMERA_PERSPECTIVE;
    Reset(initialYaw);
}

void CameraRig::Reset(float initialYaw)
{
    desiredYaw_ = math::WrapAngle(initialYaw);
    desiredPitch_ = math::Clamp(config_.initialPitch, config_.minPitch, config_.maxPitch);
    desiredDistance_ = math::Clamp(config_.defaultDistance, config_.minDistance, config_.maxDistance);
    yaw_ = desiredYaw_;
    pitch_ = desiredPitch_;
    zoomDistance_ = desiredDistance_;
    collisionDistance_ = desiredDistance_;
    initialized_ = false;
}

void CameraRig::Update(const CameraInput& input,
                       const PlayerRenderSnapshot& playerSnapshot,
                       const CollisionWorld& collision,
                       float frameDelta)
{
    const float deltaTime = math::Clamp(frameDelta, 0.0f, 0.05f);

    if (!initialized_) {
        yaw_ = desiredYaw_;
        pitch_ = desiredPitch_;
        zoomDistance_ = desiredDistance_;
        collisionDistance_ = desiredDistance_;
        const Vector3 initialRight{std::cos(yaw_), 0.0f, -std::sin(yaw_)};
        smoothedPivot_ = Vector3Add(
            Vector3Add(playerSnapshot.position, config_.pivotOffset),
            Vector3Scale(initialRight, config_.shoulderOffset));
        initialized_ = true;
    }

    const float yawDirection = config_.invertYaw ? 1.0f : -1.0f;
    const float pitchDirection = config_.invertPitch ? -1.0f : 1.0f;
    desiredYaw_ = math::WrapAngle(desiredYaw_ + input.orbitDeltaX * config_.yawSensitivity * yawDirection);
    desiredPitch_ = math::Clamp(desiredPitch_ + input.orbitDeltaY * config_.pitchSensitivity * pitchDirection,
                               config_.minPitch,
                               config_.maxPitch);
    desiredDistance_ = math::Clamp(desiredDistance_ - input.zoomDelta * config_.zoomSensitivity,
                                   config_.minDistance,
                                   config_.maxDistance);

    yaw_ = math::DampAngle(yaw_, desiredYaw_, config_.rotationSharpness, deltaTime);
    pitch_ = math::ExponentialDecay(pitch_, desiredPitch_, config_.rotationSharpness, deltaTime);
    zoomDistance_ = math::ExponentialDecay(zoomDistance_, desiredDistance_, config_.zoomSharpness, deltaTime);

    const Vector3 right{std::cos(yaw_), 0.0f, -std::sin(yaw_)};
    const Vector3 pivotTarget = Vector3Add(
        Vector3Add(playerSnapshot.position, config_.pivotOffset),
        Vector3Scale(right, config_.shoulderOffset));
    smoothedPivot_ = math::ExponentialDecay(smoothedPivot_, pivotTarget, config_.followSharpness, deltaTime);

    const float cosPitch = std::cos(pitch_);
    const Vector3 orbitDirection{
        std::sin(yaw_) * cosPitch,
        std::sin(pitch_),
        std::cos(yaw_) * cosPitch};

    const float minimumAllowedDistance = math::Min(config_.minimumCollisionDistance, zoomDistance_);
    if (config_.collisionEnabled) {
        const float hitDistance = collision.Raycast(smoothedPivot_,
                                                   orbitDirection,
                                                   zoomDistance_,
                                                   config_.collisionRadius);
        float targetCollisionDistance = zoomDistance_;
        if (hitDistance < zoomDistance_) {
            targetCollisionDistance = math::Max(minimumAllowedDistance,
                                                hitDistance - config_.collisionPadding);
        }

        if (targetCollisionDistance < collisionDistance_) {
            collisionDistance_ = targetCollisionDistance;
        } else {
            collisionDistance_ = math::ExponentialDecay(collisionDistance_,
                                                        targetCollisionDistance,
                                                        config_.collisionPushOutSharpness,
                                                        deltaTime);
        }
        collisionDistance_ = math::Clamp(collisionDistance_,
                                         minimumAllowedDistance,
                                         zoomDistance_);
    } else {
        collisionDistance_ = zoomDistance_;
    }

    const Vector3 forwardHorizontal{-std::sin(yaw_), 0.0f, -std::cos(yaw_)};
    const Vector3 aimTarget = Vector3Add(smoothedPivot_,
                                         Vector3Scale(forwardHorizontal, config_.lookAhead));
    camera_.position = Vector3Add(smoothedPivot_, Vector3Scale(orbitDirection, collisionDistance_));
    camera_.target = aimTarget;
    camera_.up = {0.0f, 1.0f, 0.0f};
    camera_.fovy = config_.fieldOfView;
    camera_.projection = CAMERA_PERSPECTIVE;
}

const Camera3D& CameraRig::View() const
{
    return camera_;
}

float CameraRig::Yaw() const
{
    return yaw_;
}

float CameraRig::Pitch() const
{
    return pitch_;
}
