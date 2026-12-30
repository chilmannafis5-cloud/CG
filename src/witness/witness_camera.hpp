#pragma once
// Candidate A: True 3D Witness third-person camera, exact slice collider
// registry, and 9-ray sight-corridor dithered cutout occlusion system.
//
// Strictly read-only relative to re::Simulation: never writes into gameplay state.

#include <cstdint>
#include <utility>
#include <vector>

#include "raylib.h"
#include "world/proof_slice.hpp"

namespace re {
class World;
}  // namespace re

namespace re::witness {

constexpr float kTerraceY = -8.0f;
constexpr float kFovYDeg = 60.0f;
constexpr float kNearPlane = 0.09f;
constexpr float kFarPlane = 400.0f;
constexpr float kWallClearance = 0.25f;
constexpr float kOcclusionMargin = 0.22f;       // in [0.20, 0.25] m
constexpr float kOcclusionDwellSec = 0.15f;     // 150 ms restore hysteresis
constexpr float kMaxCamStepPerFrame = 0.135f;   // < 0.15 m gate
constexpr float kMaxYawSpeedDeg = 16.0f;        // < 20 deg/s gate
constexpr float kSubjectHeight = 1.75f;
constexpr float kSubjectPelvisY = 1.0f;

struct SliceBox3D {
    Vector3 min{0.0f, 0.0f, 0.0f};
    Vector3 max{0.0f, 0.0f, 0.0f};
    bool solid = true;
    bool cuttable = false;
    bool isGateDoor = false;
    bool isRoof = false;
    bool isCeiling = false;
    bool cuttingOut = false;
    float dwellTimer = 0.0f;
    float alpha = 1.0f;
    uint32_t propSeed = 0;
    const char* name = "";
};

struct SliceCyl3D {
    float x = 0.0f;
    float z = 0.0f;
    float yMin = 0.0f;
    float yMax = 0.0f;
    float radius = 0.2f;
    bool solid = true;
    bool cuttable = true;
    bool cuttingOut = false;
    float dwellTimer = 0.0f;
    float alpha = 1.0f;
    uint32_t propSeed = 0;
    const char* name = "";
};

struct WitnessMetrics {
    float charHeightFrac = 0.0f;
    float feetAnchorYFrac = 0.0f;
    bool inFramingBand = false;
    bool isLowAngle = false;
    float yawDeg = 0.0f;
    float yawSpeedDeg = 0.0f;
    float stepDist = 0.0f;
    float fovYDeg = kFovYDeg;
    bool fovSnapped = false;
    int visibleRays = 9;         // rays clear or passing only alpha <= 0.35 cutout
    int rawBlockedRays = 0;      // rays hitting opaque occluder bounds
    bool anyCutoutActive = false;
    int cutoutOnsetCount = 0;   // transitions false -> true this frame
    int cutoutRestoreCount = 0;  // transitions true -> false this frame
    bool insideSolid = false;
    bool nearPlaneClip = false;
    bool outsideAirVolume = false;
    bool finiteOk = true;
};

struct InteractiveCameraInput {
    bool enabled = false;
    float mouseYawDeltaDeg = 0.0f;
    float mousePitchDeltaDeg = 0.0f;
    float keyYawAxis = 0.0f;    // [-1, 1] from Z/X or Left/Right arrows
    float keyPitchAxis = 0.0f;  // [-1, 1] from Up/Down arrows
    float zoomDelta = 0.0f;     // mouse wheel ticks (+ = zoom in, - = zoom out)
    bool hasLockTarget = false;
    Vector3 lockTargetPos{0.0f, 0.0f, 0.0f};
};

class WitnessCamera {
public:
    WitnessCamera();

    void reset(Vector3 subjectFeetPos, float yawDeg = 38.0f);
    void setWorld(const World* world);
    void setGatesClosed(bool closed);
    void setViewport(int width, int height);

    // Optional manual yaw input rate in [-1, 1] (scaled and clamped to kMaxYawSpeedDeg).
    // Passing npcPos lets Probe 4 test occlusion sweeps against a passing NPC.
    // Trailing interactive parameters are defaulted so headless/automated probes stay deterministic.
    void update(float dt, Vector3 subjectFeetPos, float manualYawAxis = 0.0f,
                bool hasNpc = false, Vector3 npcFeetPos = {0.0f, 0.0f, 0.0f},
                float mouseYawDeltaDeg = 0.0f, bool autoFollowHeading = false,
                Vector3 moveVelXZ = {0.0f, 0.0f, 0.0f});

    // Responsive interactive third-person orbit camera (360° yaw, pitch, scroll zoom,
    // lock-on framing, and solid spring-arm pull-in). Keeps update() frozen for probes.
    void updateInteractive(float dt, Vector3 subjectFeetPos, const InteractiveCameraInput& input);

    // Computes framing metrics for an arbitrary viewport size using current camera pose.
    WitnessMetrics evaluateFramingAt(Vector3 subjectFeetPos, int viewW, int viewH) const;

    const Camera3D& raylibCamera() const { return cam_; }
    const WitnessMetrics& metrics() const { return metrics_; }
    const std::vector<SliceBox3D>& boxes() const { return boxes_; }
    const std::vector<SliceCyl3D>& cylinders() const { return cyls_; }
    float propCutoutAlpha(uint32_t propSeed) const;
    float npcCutoutAlpha() const { return npcAlpha_; }
    bool gatesClosed() const { return gatesClosed_; }
    bool isIndoor() const { return indoorMode_; }
    float yawDeg() const { return yawDeg_; }
    float pitchDeg() const { return pitchDeg_; }
    float boomDist() const { return activeBoom_; }

    // Camera horizontal basis on XZ plane (for camera-relative WASD in interactive mode).
    Vector3 forwardXZ() const;
    Vector3 rightXZ() const;

private:
    void buildSliceRegistry();
    void appendCompoundColliders(const World& world);
    float groundAt(float x, float z) const;
    bool pointInsideAnySolid(Vector3 p, float pad) const;
    Vector3 resolveCollision(Vector3 desired, Vector3 anchor) const;
    void updateOcclusion(float dt, Vector3 subjectFeetPos, bool hasNpc, Vector3 npcFeetPos);
    bool nearPlaneIntersectsSolid(int viewW, int viewH) const;

    Camera3D cam_{};
    float yawDeg_ = 38.0f;
    float desiredYawDeg_ = 38.0f;
    float pitchDeg_ = 18.0f;
    float desiredPitchDeg_ = 18.0f;
    float userBoomDist_ = 11.5f;
    float boomDist_ = 12.0f;
    float camHeightOffset_ = 4.80f;  // clears South wall lip (4.20 + 0.25 = 4.45 m)
    float targetHeightOffset_ = 2.30f;
    float activeBoom_ = 12.0f;
    float activeHeight_ = 4.80f;
    bool indoorMode_ = false;
    int viewW_ = 1280;
    int viewH_ = 720;
    bool initialized_ = false;
    bool gatesClosed_ = false;
    const World* world_ = nullptr;
    float prevFov_ = kFovYDeg;

    std::vector<SliceBox3D> boxes_;
    std::vector<SliceCyl3D> cyls_;
    std::vector<std::pair<uint32_t, float>> fadingProps_;
    bool npcCuttingOut_ = false;
    float npcDwellTimer_ = 0.0f;
    float npcAlpha_ = 1.0f;
    WitnessMetrics metrics_{};
};

// Exact segment/ray helper utilities shared with WitnessScene & Probe suite.
bool rayIntersectsAABB(Vector3 orig, Vector3 dir, float tMax, Vector3 bmin, Vector3 bmax,
                       float pad, float* outT = nullptr);
bool rayIntersectsCylinderY(Vector3 orig, Vector3 dir, float tMax, float cx, float cz,
                            float yMin, float yMax, float radius, float* outT = nullptr);

}  // namespace re::witness
