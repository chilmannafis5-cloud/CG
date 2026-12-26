#include "OrbitCamera.hpp"

#include <cmath>

#include "MathSmoothing.hpp"

namespace {

struct PresetPose {
    float yaw = 0.0f;
    float pitch = 0.0f;
    float distanceScale = 1.0f;
};

PresetPose PoseForPreset(OrbitPreset preset, const OrbitCameraConfig& config)
{
    constexpr float kPi = math::kPi;
    switch (preset) {
    case OrbitPreset::ThreeQuarter:
        return {kPi - 0.65f, 0.14f, 1.0f};
    case OrbitPreset::Front:
        return {kPi, 0.08f, 1.0f};
    case OrbitPreset::Right:
        return {kPi * 0.5f, 0.12f, 1.0f};
    case OrbitPreset::Back:
        return {0.0f, 0.14f, 1.0f};
    case OrbitPreset::Left:
        return {-kPi * 0.5f, 0.12f, 1.0f};
    case OrbitPreset::Top:
        return {kPi - 0.65f, config.maxPitch - 0.05f, 1.15f};
    case OrbitPreset::Count:
        break;
    }
    return {kPi - 0.65f, config.initialPitch, 1.0f};
}

} // namespace

const char* OrbitPresetName(OrbitPreset preset)
{
    switch (preset) {
    case OrbitPreset::ThreeQuarter:
        return "Three-Quarter";
    case OrbitPreset::Front:
        return "Front";
    case OrbitPreset::Right:
        return "Right";
    case OrbitPreset::Back:
        return "Back";
    case OrbitPreset::Left:
        return "Left";
    case OrbitPreset::Top:
        return "Top";
    case OrbitPreset::Count:
        break;
    }
    return "Unknown";
}

OrbitCamera::OrbitCamera(const OrbitCameraConfig& config)
    : config_(config)
{
    ApplyPreset(OrbitPreset::ThreeQuarter);
    SnapToTargets();
    smoothedFocus_ = {0.0f, config_.initialFocusHeight, 0.0f};
}

void OrbitCamera::Reset()
{
    preset_ = OrbitPreset::ThreeQuarter;
    ApplyPreset(preset_);
    pan_ = {};
    panTarget_ = {};
    SnapToTargets();
}

void OrbitCamera::ApplyPreset(OrbitPreset preset)
{
    preset_ = preset;
    const PresetPose pose = PoseForPreset(preset, config_);
    targetYaw_ = pose.yaw;
    targetPitch_ = math::Clamp(pose.pitch, config_.minPitch, config_.maxPitch);
    targetDistance_ = math::Clamp(config_.defaultDistance * pose.distanceScale,
                                 config_.minDistance,
                                 config_.maxDistance);
}

void OrbitCamera::CyclePreset()
{
    const int count = static_cast<int>(OrbitPreset::Count);
    const int next = (static_cast<int>(preset_) + 1) % count;
    ApplyPreset(static_cast<OrbitPreset>(next));
}

OrbitPreset OrbitCamera::Preset() const
{
    return preset_;
}

void OrbitCamera::Update(const OrbitCameraInput& input, Vector3 focus, float frameDelta)
{
    targetYaw_ += input.orbitDelta.x * config_.orbitSensitivity;
    targetPitch_ = math::Clamp(targetPitch_ + input.orbitDelta.y * config_.orbitSensitivity,
                              config_.minPitch,
                              config_.maxPitch);
    targetDistance_ = math::Clamp(targetDistance_ - input.zoomDelta * config_.zoomSensitivity,
                                 config_.minDistance,
                                 config_.maxDistance);

    const Vector3 right{std::cos(yaw_), 0.0f, -std::sin(yaw_)};
    panTarget_ = Vector3Subtract(
        panTarget_,
        Vector3Scale(right, input.panDelta.x * config_.panSensitivity * targetDistance_));
    panTarget_.y = math::Clamp(panTarget_.y + input.panDelta.y * config_.panSensitivity * targetDistance_,
                              static_cast<float>(config_.panVerticalMin) * 0.01f,
                              static_cast<float>(config_.panVerticalMax) * 0.01f);

    yaw_ = math::DampAngle(yaw_, targetYaw_, config_.rotationSharpness, frameDelta);
    pitch_ = math::ExponentialDecay(pitch_, targetPitch_, config_.rotationSharpness, frameDelta);
    distance_ = math::ExponentialDecay(distance_, targetDistance_, config_.zoomSharpness, frameDelta);
    pan_ = math::ExponentialDecay(pan_, panTarget_, config_.panSharpness, frameDelta);
    smoothedFocus_ = math::ExponentialDecay(smoothedFocus_, focus, config_.focusSharpness, frameDelta);
}

Camera3D OrbitCamera::View() const
{
    const Vector3 focus = Vector3Add(smoothedFocus_, pan_);
    const float cosPitch = std::cos(pitch_);
    const Vector3 offset{std::sin(yaw_) * cosPitch, std::sin(pitch_), std::cos(yaw_) * cosPitch};
    Vector3 position = Vector3Add(focus, Vector3Scale(offset, distance_));
    if (position.y < config_.minimumCameraHeight) {
        position.y = config_.minimumCameraHeight;
    }

    Camera3D camera{};
    camera.position = position;
    camera.target = focus;
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = config_.fieldOfView;
    camera.projection = CAMERA_PERSPECTIVE;
    return camera;
}

float OrbitCamera::Yaw() const
{
    return yaw_;
}

float OrbitCamera::Pitch() const
{
    return pitch_;
}

float OrbitCamera::Distance() const
{
    return distance_;
}

void OrbitCamera::SnapToTargets()
{
    yaw_ = targetYaw_;
    pitch_ = targetPitch_;
    distance_ = targetDistance_;
    pan_ = panTarget_;
}
