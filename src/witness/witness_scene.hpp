#pragma once
// Candidate A: Lightweight True 3D Proof Slice renderer for Intel UHD 620.
//
// Single GLSL 330 shader: cold overcast hemisphere lighting, 5 rationed warm
// amber lantern lights, exponential distance + low-lying height mist, and
// screen-space Bayer 4x4 dithered cutout for sight-corridor occlusion.
//
// Reads Simulation state strictly as const references.

#include "raylib.h"
#include "sim/simulation.hpp"
#include "witness/witness_camera.hpp"
#include "witness/witness_rig.hpp"

namespace re::witness {

class WitnessScene {
public:
    WitnessScene() = default;
    ~WitnessScene();

    bool init();
    void shutdown();
    bool ready() const { return ready_; }

    // Renders the entire Proof Slice 3D frame (weather + architecture + entities).
    void render(const WitnessCamera& cam, const Simulation& sim, double worldTime,
                bool drawRain = true);

    // Draws a restrained, dark-xianxia corner HUD + safe-rect aware layout.
    void renderMinimalHud(const WitnessCamera& cam, const Simulation& sim, int viewW, int viewH,
                          bool showTelemetry) const;

    // Sky/mist clear color for consistency between screen and RenderTexture passes.
    Color mistClearColor() const { return {26, 36, 42, 255}; }

private:
    void drawBox(Vector3 bmin, Vector3 bmax, Color tint, float cutoutAlpha = 1.0f);
    void drawBoxCenter(Vector3 center, Vector3 size, Color tint, float cutoutAlpha = 1.0f,
                       float rotX = 0.0f, float rotY = 0.0f, float rotZ = 0.0f);
    void drawBoxMatrix(const Matrix& worldMat, Color tint, float cutoutAlpha = 1.0f);
    void drawCyl(float x, float z, float yMin, float yMax, float radius, Color tint,
                 float cutoutAlpha = 1.0f);
    void drawEnvironment();
    void drawSouthGateAndWalls(const WitnessCamera& cam);
    void drawProofHall(const WitnessCamera& cam);
    void drawEntities(const WitnessCamera& cam, const Simulation& sim, double worldTime);
    void drawRainStreaks(const WitnessCamera& cam, double worldTime);

    bool ready_ = false;
    Shader shader_{};
    Model unitCube_{};
    Model unitCyl_{};
    PlayerRigState playerRig_{};
    double lastWorldTime_ = 0.0;
    float lastCutoutAlpha_ = -1.0f;

    int locViewPos_ = -1;
    int locCutoutAlpha_ = -1;
    int locFlicker_ = -1;
    int locFogDensity_ = -1;
    int locFogColor_ = -1;
};

}  // namespace re::witness
