#pragma once
// Hierarchical articulated 3D rigs for Candidate A Witness presentation.
//
// Inspired by local-basis Frame3D transform hierarchies and exponential pose
// damping. Strictly read-only relative to re::Simulation: zero write-back into
// simulation state, zero external model/texture assets, Intel UHD 620 friendly.

#include <functional>

#include "raylib.h"
#include "sim/simulation.hpp"

namespace re::witness {

struct Frame3D {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 right{1.0f, 0.0f, 0.0f};  // character's right (cross(fwd, up))
    Vector3 up{0.0f, 1.0f, 0.0f};
    Vector3 fwd{0.0f, 0.0f, -1.0f};   // facing direction

    // Converts Simulation facing radians (cos=X, sin=Z) into a right-handed basis.
    static Frame3D fromPosFacing(Vector3 pos, float facingRad);

    Vector3 toWorld(Vector3 local) const;
    Frame3D child(Vector3 localOffset, float pitchDeg = 0.0f, float yawDeg = 0.0f,
                  float rollDeg = 0.0f) const;

    // Maps raylib unit cube ([-0.5, 0.5]^3) into world space with det > 0.
    Matrix boxMatrix(Vector3 localOffset, Vector3 size) const;
};

using RigBoxDrawFn = std::function<void(const Matrix& worldMat, Color tint, float cutoutAlpha)>;

struct PlayerRigState {
    bool initialized = false;
    float hipY = 0.90f;
    float hipPitch = 0.0f;
    float hipRoll = 0.0f;
    float torsoPitch = 6.0f;
    float torsoYaw = -6.0f;
    float torsoRoll = 0.0f;
    float headPitch = -4.0f;
    float lThigh = -4.0f;
    float lShin = 8.0f;
    float rThigh = 4.0f;
    float rShin = 8.0f;
    float lArmPitch = -22.0f;
    float lArmRoll = -14.0f;
    float lForePitch = -56.0f;
    float rArmPitch = -14.0f;
    float rArmRoll = 20.0f;
    float rForePitch = -48.0f;
    float swordPitch = -32.0f;
    float capePitch = 12.0f;

    void update(const Player& pl, float dt, double worldTime);
    void draw(const RigBoxDrawFn& drawBox, const Player& pl, float groundY,
              float cutoutAlpha = 1.0f) const;
};

void drawVillagerRig(const RigBoxDrawFn& drawBox, const Villager& v, float groundY,
                     float cutoutAlpha = 1.0f);

void drawHoundRig(const RigBoxDrawFn& drawBox, const Enemy& e, float groundY, double worldTime);

}  // namespace re::witness
