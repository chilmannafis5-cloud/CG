#pragma once
// Candidate A: True 3D Witness renderer for Intel UHD 620.
//
// Dual GLSL 330 shaders (opaque Early-Z fast path + Bayer 4x4 cutout path):
// startup-baked dark-xianxia PBR-lite textures (Albedo, Sobel Normal,
// Roughness/Wetness/AO), parametric curved Chinese architecture & lathe
// lanterns, cold overcast hemisphere lighting, 5 rationed warm amber lantern
// lights with wet specular glints, exponential distance + height mist.
//
// Reads Simulation state strictly as const references.

#include <array>
#include <vector>

#include "raylib.h"
#include "sim/simulation.hpp"
#include "witness/witness_camera.hpp"
#include "witness/witness_materials.hpp"
#include "witness/witness_mesh.hpp"
#include "witness/witness_rig.hpp"
#include "world/world.hpp"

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

    // Renders into internal offscreen RT and presents with V.1 dual Post-FX shader
    // (Mode 0: Atmospheric ACES/bloom/vignette, Mode 1: Crisp Retro Bayer 4x4).
    void renderWithPostFX(const WitnessCamera& cam, const Simulation& sim, double worldTime,
                          int viewW, int viewH, bool drawRain = true);
    void blitPostFX(const RenderTexture2D& rt, int dstW, int dstH, double worldTime) const;
    void togglePostMode() { postMode_ = (postMode_ == 0) ? 1 : 0; }
    int postMode() const { return postMode_; }

    // Draws a restrained, dark-xianxia corner HUD + safe-rect aware layout.
    void renderMinimalHud(const WitnessCamera& cam, const Simulation& sim, int viewW, int viewH,
                          bool showTelemetry) const;

    // Clean System UI typography helpers (Segoe UI / Spectral fallback).
    void drawUiText(const char* text, float x, float y, float fontSize, Color color,
                    bool bold = false) const;
    float measureUiText(const char* text, float fontSize, bool bold = false) const;

    // Sky/mist clear color for consistency between screen and RenderTexture passes.
    Color mistClearColor() const { return {26, 36, 42, 255}; }

private:
    struct WitnessShader {
        Shader shader{};
        int locViewPos = -1;
        int locCutoutAlpha = -1;
        int locFlicker = -1;
        int locFogDensity = -1;
        int locFogColor = -1;
        int locMistBaseY = -1;
        int locWorldUVScale = -1;
        int locEmissive = -1;
        int locLamps = -1;
    };

    void buildCompoundCache(const World& world);
    void applyMaterialToModel(Model& model, WitnessMaterialKind mat);
    void uploadSurfaceParams(const WitnessShader& ws, float worldUVScale, float emissive);
    void drawBox(Vector3 bmin, Vector3 bmax, Color tint, float cutoutAlpha = 1.0f,
                 WitnessMaterialKind mat = WitnessMaterialKind::Plain, float worldUVScale = 0.0f,
                 float emissive = 0.0f);
    void drawBoxCenter(Vector3 center, Vector3 size, Color tint, float cutoutAlpha = 1.0f,
                       float rotX = 0.0f, float rotY = 0.0f, float rotZ = 0.0f,
                       WitnessMaterialKind mat = WitnessMaterialKind::Plain,
                       float worldUVScale = 0.0f, float emissive = 0.0f);
    void drawBoxMatrix(const Matrix& worldMat, Color tint, float cutoutAlpha = 1.0f);
    void drawCyl(float x, float z, float yMin, float yMax, float radius, Color tint,
                 float cutoutAlpha = 1.0f, WitnessMaterialKind mat = WitnessMaterialKind::Plain,
                 float worldUVScale = 0.0f);
    void drawParametricModel(Model& model, Vector3 pos, Vector3 scale, float rotYDeg, Color tint,
                             WitnessMaterialKind mat, float cutoutAlpha = 1.0f,
                             float worldUVScale = 0.0f, float emissive = 0.0f);
    void drawLantern(Vector3 hookPos, float scale, float cutoutAlpha = 1.0f);
    void drawEnvironment(const WitnessCamera& cam, bool indoorCull);
    void drawNorthLandmark();
    void drawCompoundProps(const WitnessCamera& cam, bool indoorCull);
    void drawSouthGateAndWalls(const WitnessCamera& cam);
    void drawProofHall(const WitnessCamera& cam);
    void drawEntities(const WitnessCamera& cam, const Simulation& sim, double worldTime,
                      bool indoorCull);
    void drawRainStreaks(const WitnessCamera& cam, const Simulation& sim, double worldTime);

    struct CachedProp {
        Prop prop{};
        float baseY = 0.0f;
    };
    struct LampEntry {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float strength = 1.0f;
    };

    struct CutoutDraw {
        Model* model = nullptr;
        Vector3 pos{};
        Vector3 size{};
        float rotX = 0.0f;
        float rotY = 0.0f;
        float rotZ = 0.0f;
        Color tint{};
        float alpha = 1.0f;
        Matrix mat{};
        WitnessMaterialKind material = WitnessMaterialKind::Plain;
        float worldUVScale = 0.0f;
        float emissive = 0.0f;
        uint8_t kind = 0;  // 0 = boxCenter, 1 = boxMatrix, 2 = cyl, 3 = parametric model
    };

    bool ready_ = false;
    bool cacheBuilt_ = false;
    bool lastLampsWereProofSlice_ = false;
    bool cutoutLampsDirty_ = true;
    float lastLampData_[20]{};
    WitnessShader opaqueShader_{};
    WitnessShader cutoutShader_{};
    Shader lightConeShader_{};
    Shader postShader_{};
    int locConeViewPos_ = -1;
    int locConeFlicker_ = -1;
    int locConeFogDensity_ = -1;
    int locConeFogColor_ = -1;
    int locPostRes_ = -1;
    int locPostMode_ = -1;
    int locPostTime_ = -1;
    RenderTexture2D sceneRT_{};
    int sceneRTW_ = 0;
    int sceneRTH_ = 0;
    int postMode_ = 0;
    std::array<WitnessMaterialSet, static_cast<size_t>(WitnessMaterialKind::Count)> materials_{};

    Model unitCube_{};
    Model unitCyl_{};
    Model proofHallRoofWest_{};
    Model proofHallRoofEast_{};
    Model southGateRoof_{};
    Model compoundGableRoof_{};
    Model lanternFrame_{};
    Model lanternGlow_{};
    Model lanternCone_{};
    Model coniferTrunk_{};
    Model coniferCanopy_{};
    Model broadleafTrunk_{};
    Model broadleafCanopy_{};
    Model bambooStalks_{};
    Model bambooCanopy_{};
    Model northPagodaStone_{};
    Model northPagodaTimber_{};
    Model northPagodaRoof_{};

    struct DynamicGpuStream {
        Mesh mesh{};
        int maxVertices = 0;
        int maxTriangles = 0;
        bool ready = false;
        std::vector<float> posScratch;
        std::vector<float> uvScratch;
        std::vector<float> normScratch;
        std::vector<unsigned char> colScratch;
        std::vector<unsigned short> idxScratch;
    };

    Font uiFont_{};
    Font uiFontBold_{};
    bool uiFontLoaded_ = false;
    bool uiFontBoldLoaded_ = false;
    PlayerRigState playerRig_{};
    DynamicGpuStream playerStream_{};
    Material playerMat_{};
    bool playerMatLoaded_ = false;
    MeshBuilder playerMeshBuilder_{};
    double lastWorldTime_ = 0.0;
    float lastCutoutAlpha_ = -1.0f;
    float lastOpaqueUVScale_ = -1.0f;
    float lastOpaqueEmissive_ = -1.0f;
    float lastCutoutUVScale_ = -1.0f;
    float lastCutoutEmissive_ = -1.0f;

    std::vector<CachedProp> compoundProps_;
    std::vector<LampEntry> compoundLanterns_;
    std::vector<CutoutDraw> cutoutQueue_;
};

}  // namespace re::witness
