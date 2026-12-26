#pragma once

#include "raylib.h"

class CollisionWorld;
struct PlayerRenderSnapshot;

// Presentation-only camera tuning. None of these values are read by gameplay.
struct CameraConfig {
    float fieldOfView = 58.0f;

    float minDistance = 1.15f;
    float maxDistance = 8.5f;
    float defaultDistance = 5.2f;
    float zoomSensitivity = 0.65f;
    float zoomSharpness = 12.0f;

    float yawSensitivity = 0.0028f;
    float pitchSensitivity = 0.0022f;
    float minPitch = -0.14f;
    float maxPitch = 1.15f;
    float initialPitch = 0.30f;
    float rotationSharpness = 28.0f;
    bool invertYaw = false;
    bool invertPitch = false;

    float followSharpness = 16.0f;
    Vector3 pivotOffset{0.0f, 1.38f, 0.0f};
    float shoulderOffset = 0.22f;
    float lookAhead = 0.28f;

    float collisionRadius = 0.28f;
    float collisionPadding = 0.16f;
    float minimumCollisionDistance = 0.45f;
    float collisionPushOutSharpness = 7.0f;
    bool collisionEnabled = true;

    bool lockCursorByDefault = true;
    KeyboardKey cursorToggleKey = KEY_LEFT_ALT;
};

struct CameraInput {
    float orbitDeltaX = 0.0f;
    float orbitDeltaY = 0.0f;
    float zoomDelta = 0.0f;
};

// Third-person spring-arm camera. It observes an immutable player snapshot and
// read-only collision geometry; it never mutates either.
class CameraRig {
public:
    explicit CameraRig(const CameraConfig& config, float initialYaw = 0.0f);

    void Update(const CameraInput& input,
                const PlayerRenderSnapshot& playerSnapshot,
                const CollisionWorld& collision,
                float frameDelta);
    void Reset(float initialYaw);

    const Camera3D& View() const;
    float Yaw() const;
    float Pitch() const;

private:
    CameraConfig config_{};
    Camera3D camera_{};
    Vector3 smoothedPivot_{};

    float desiredYaw_ = 0.0f;
    float desiredPitch_ = 0.0f;
    float desiredDistance_ = 0.0f;
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float zoomDistance_ = 0.0f;
    float collisionDistance_ = 0.0f;
    bool initialized_ = false;
};
