#pragma once

#include <cstdint>

#include "raylib.h"

// Reusable orbit camera for engineering tools and editors. It is intentionally
// independent of gameplay cameras: no collision spring arm, no cursor policy,
// and no player state. Front ends feed it deltas and a focus point.
enum class OrbitPreset : std::uint8_t {
    ThreeQuarter = 0,
    Front,
    Right,
    Back,
    Left,
    Top,
    Count
};

const char* OrbitPresetName(OrbitPreset preset);

struct OrbitCameraConfig {
    float fieldOfView = 45.0f;

    float minDistance = 1.4f;
    float maxDistance = 12.0f;
    float defaultDistance = 4.8f;

    float minPitch = 0.03f;
    float maxPitch = 1.45f;
    float initialPitch = 0.20f;

    float orbitSensitivity = 0.0080f;
    float panSensitivity = 0.0024f;
    float zoomSensitivity = 0.55f;

    float rotationSharpness = 16.0f;
    float zoomSharpness = 14.0f;
    float panSharpness = 12.0f;
    float focusSharpness = 10.0f;

    float initialFocusHeight = 1.0f;
    float minimumCameraHeight = 0.20f;
    int panVerticalMin = -120;
    int panVerticalMax = 180;
};

struct OrbitCameraInput {
    Vector2 orbitDelta{}; // pixels
    Vector2 panDelta{};   // pixels
    float zoomDelta = 0.0f;
};

class OrbitCamera {
public:
    explicit OrbitCamera(const OrbitCameraConfig& config = OrbitCameraConfig{});

    // Snaps to the default three-quarter preset and clears pan.
    void Reset();

    void ApplyPreset(OrbitPreset preset);
    void CyclePreset();
    OrbitPreset Preset() const;

    void Update(const OrbitCameraInput& input, Vector3 focus, float frameDelta);

    Camera3D View() const;
    float Yaw() const;
    float Pitch() const;
    float Distance() const;

private:
    void SnapToTargets();

    OrbitCameraConfig config_{};
    OrbitPreset preset_ = OrbitPreset::ThreeQuarter;

    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float distance_ = 0.0f;
    float targetYaw_ = 0.0f;
    float targetPitch_ = 0.0f;
    float targetDistance_ = 0.0f;

    Vector3 smoothedFocus_{};
    Vector3 pan_{};
    Vector3 panTarget_{};
};
