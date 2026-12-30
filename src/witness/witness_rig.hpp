#pragma once
// Parametric 3D character rigs for Candidate A Witness presentation.
//
// Player rig upgraded from V.1 ENGGINE-- (equation_anim.cpp + character_rig.cpp):
//   * analytical 2-bone IK limbs lofted with parallel-transport rings
//   * 2nd-order critically damped springs for lean, bank, twist, and bob
//   * diamond-section tapered Jian sword held cleanly clear of legs & ground
//   * 5x7 Verlet cloth robe/cape with capsule collision & ground clamp
//
// Strictly read-only relative to re::Simulation: zero write-back into simulation.

#include <functional>
#include <vector>

#include "raylib.h"
#include "sim/simulation.hpp"
#include "witness/witness_mesh.hpp"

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

struct SecondOrderSpring {
    float value = 0.0f;
    float vel = 0.0f;
    float freqHz = 4.5f;
    float damping = 0.78f;

    void reset(float v = 0.0f) {
        value = v;
        vel = 0.0f;
    }
    float step(float target, float dt);
};

struct VerletClothGrid {
    int cols = 5;
    int rows = 7;
    float restDx = 0.12f;
    float restDy = 0.16f;
    float restDiag = 0.20f;
    std::vector<Vector3> pos;
    std::vector<Vector3> prevPos;
    bool ready = false;

    void init(int numCols, int numRows, float width, float height, Vector3 rootPos);
    void resetAtPins(const std::vector<Vector3>& topRowPins, Vector3 hangDir);
    void step(const std::vector<Vector3>& topRowPins, Vector3 capP0, Vector3 capP1,
              float capRadius, float groundY, Vector3 windDir, float windStrength,
              float timeSec, float dt);
    void appendToMesh(MeshBuilder& mb, Color clothColor, Color hemTrimColor) const;

private:
    size_t idx(int c, int r) const { return static_cast<size_t>(r * cols + c); }
    void solveConstraint(size_t a, size_t b, float restLen, float stiffness, bool pinA, bool pinB);
};

struct PlayerRigState {
    bool initialized = false;
    Vector3 prevRootPos{};
    float stepPhase = 0.0f;
    float timeSec = 0.0f;
    SecondOrderSpring leanForward{0.0f, 0.0f, 4.4f, 0.78f};
    SecondOrderSpring bankSide{0.0f, 0.0f, 4.0f, 0.74f};
    SecondOrderSpring torsoTwist{0.0f, 0.0f, 5.4f, 0.72f};
    SecondOrderSpring bodyBob{0.0f, 0.0f, 5.0f, 0.80f};
    VerletClothGrid cape;

    void update(const Player& pl, float groundY, float dt, double worldTime);
    void buildPlayerMesh(MeshBuilder& mb, const Player& pl, float groundY) const;
};

void drawVillagerRig(const RigBoxDrawFn& drawBox, const Villager& v, float groundY,
                     float cutoutAlpha = 1.0f);

void drawHoundRig(const RigBoxDrawFn& drawBox, const Enemy& e, float groundY, double worldTime);

}  // namespace re::witness
