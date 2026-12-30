#pragma once
// Parametric dark-xianxia architecture & lantern mesh builder for Witness 3D.
// Adapted from V.1 ENGGINE-- mesh_builder.cpp: concave cubic Bezier curved
// Chinese eaves with gable flare & soffits, lathe-turned hanging lanterns,
// and monumental multi-tier fortress-pagoda landmark with analytic vertex AO.

#include <cstdint>
#include <vector>

#include "raylib.h"

namespace re::witness {

struct ParametricVertex {
    Vector3 pos{};
    Vector3 normal{0.0f, 1.0f, 0.0f};
    Vector2 uv{};
    Color color{255, 255, 255, 255};
};

struct ParametricMesh {
    std::vector<ParametricVertex> vertices;
    std::vector<uint32_t> indices;

    bool empty() const { return vertices.empty() || indices.size() < 3u; }
    void clear() {
        vertices.clear();
        indices.clear();
    }
};

struct CurvedRoofParams {
    Vector3 center{};
    float halfWidth = 6.9f;
    float halfDepth = 7.9f;
    float baseY = 5.05f;
    float ridgeHeight = 2.95f;
    float eaveCurveLift = 0.55f;
    float thickness = 0.28f;
    int slopeSegments = 8;
    int ridgeSegments = 6;
    Color tileColor{235, 240, 242, 255};
    Color trimColor{120, 108, 96, 255};
};

class MeshBuilder {
public:
    void addBox(Vector3 bmin, Vector3 bmax, Color tint = WHITE, float uvScale = 0.35f,
                float bottomAo = 0.65f, float topAo = 1.0f);

    // Bottom-to-top normalized lathe (safe for top-to-bottom hanging lantern profiles).
    void addLathe(Vector3 baseCenter, const std::vector<Vector2>& profileRY,
                  int radialSegments, Color tint = WHITE,
                  float bottomAo = 0.72f, float topAo = 1.02f);

    // Builds one symmetric concave Bezier slope (-1 = west, +1 = east) with soffit.
    void addCurvedChineseRoofHalf(const CurvedRoofParams& p, float sideSign,
                                  bool includeRidge = false);

    // Builds both concave Bezier slopes + central ridge beam.
    void addCurvedChineseRoof(const CurvedRoofParams& p);

    // Lathe iron suspension cord/cap/tassel and glowing silk body around topHookPos.
    void addHangingLanternFrame(Vector3 topHookPos, float scale, Color frameColor);
    void addHangingLanternBody(Vector3 topHookPos, float scale, Color paperColor);

    // Parametric dark-xianxia foliage (split by BarkWood/Stalk vs DarkFoliage channel).
    static void addConiferTree(MeshBuilder& outTrunk, MeshBuilder& outCanopy);
    static void addBroadleafTree(MeshBuilder& outTrunk, MeshBuilder& outCanopy);
    static void addBambooClump(MeshBuilder& outStalks, MeshBuilder& outCanopy);

    // Two-layer downward volumetric lantern cone (apex at origin, uv.y=0 apex -> 1 base).
    void addVolumetricLightCone(float range, float halfAngleRad, Color coreCol, Color edgeCol,
                                int radialSegments = 16);

    // Monumental world-spine fortress-pagoda split cleanly by baked material channel.
    static void addPagodaLandmark(Vector3 baseCenter, float baseRadius, int tiers,
                                  float tierHeight, float taper, float eaveOverhang,
                                  MeshBuilder& outStone, MeshBuilder& outTimber,
                                  MeshBuilder& outRoof);

    // Appends a lofted tube through ordered cross-section rings (optional end caps).
    void addLoftRings(const std::vector<std::vector<Vector3>>& rings, Color tint,
                      bool closedRing = true, bool capEnds = true,
                      float startAo = 0.72f, float endAo = 0.98f);

    // Appends an oriented world-space box from explicit orthonormal basis axes.
    void addOrientedBox(Vector3 center, Vector3 right, Vector3 up, Vector3 fwd,
                        Vector3 halfSize, Color tint,
                        float bottomAo = 0.72f, float topAo = 1.0f);

    // Appends a single triangle with explicit normal and UV (for Jian tip / custom detail).
    void addTri(Vector3 a, Vector3 b, Vector3 c, Vector3 normal, Color ca, Color cb, Color cc);

    // Clears vertices & indices while keeping allocated capacity (zero-alloc per-frame reuse).
    void clear() { mesh_.clear(); }

    const ParametricMesh& mesh() const { return mesh_; }

private:
    uint32_t pushVertex(Vector3 pos, Vector3 normal, Vector2 uv, Color tint, float ao);
    void pushTri(uint32_t i0, uint32_t i1, uint32_t i2);
    void pushQuad(uint32_t i0, uint32_t i1, uint32_t i2, uint32_t i3);

    ParametricMesh mesh_;
};

// Uploads a ParametricMesh (<= 65535 verts) into a raylib Model with `shader` assigned.
Model uploadParametricModel(const ParametricMesh& pm, Shader shader);

}  // namespace re::witness
