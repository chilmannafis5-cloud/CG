#include "witness/witness_mesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace re::witness {
namespace {

constexpr float kTau = 6.28318530717958647692f;

float clampf(float v, float lo, float hi) { return std::clamp(v, lo, hi); }
float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }

Vector3 normVec(Vector3 v, Vector3 fallback) {
    const float l2 = v.x * v.x + v.y * v.y + v.z * v.z;
    if (l2 < 1e-10f) return fallback;
    const float inv = 1.0f / std::sqrt(l2);
    return {v.x * inv, v.y * inv, v.z * inv};
}

Color scaleRGB(Color c, float s) {
    return {
        static_cast<unsigned char>(std::clamp(static_cast<int>(std::lround(c.r * s)), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(std::lround(c.g * s)), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(std::lround(c.b * s)), 0, 255)),
        c.a,
    };
}

struct CubicBezier2D {
    Vector2 p0, p1, p2, p3;
    Vector2 at(float t) const {
        const float u = 1.0f - t;
        const float b0 = u * u * u;
        const float b1 = 3.0f * u * u * t;
        const float b2 = 3.0f * u * t * t;
        const float b3 = t * t * t;
        return {b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x,
                b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y};
    }
};

}  // namespace

uint32_t MeshBuilder::pushVertex(Vector3 pos, Vector3 normal, Vector2 uv, Color tint, float ao) {
    const float clampedAo = clampf(ao, 0.25f, 1.15f);
    ParametricVertex v;
    v.pos = pos;
    v.normal = normVec(normal, {0.0f, 1.0f, 0.0f});
    v.uv = uv;
    v.color = scaleRGB(tint, clampedAo);
    mesh_.vertices.push_back(v);
    return static_cast<uint32_t>(mesh_.vertices.size() - 1u);
}

void MeshBuilder::pushTri(uint32_t i0, uint32_t i1, uint32_t i2) {
    mesh_.indices.push_back(i0);
    mesh_.indices.push_back(i1);
    mesh_.indices.push_back(i2);
}

void MeshBuilder::pushQuad(uint32_t i0, uint32_t i1, uint32_t i2, uint32_t i3) {
    pushTri(i0, i1, i2);
    pushTri(i0, i2, i3);
}

void MeshBuilder::addBox(Vector3 bmin, Vector3 bmax, Color tint, float uvScale,
                         float bottomAo, float topAo) {
    const float x0 = bmin.x, y0 = bmin.y, z0 = bmin.z;
    const float x1 = bmax.x, y1 = bmax.y, z1 = bmax.z;
    const float dx = (x1 - x0) * uvScale;
    const float dy = (y1 - y0) * uvScale;
    const float dz = (z1 - z0) * uvScale;

    auto face = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n,
                    Vector2 uva, Vector2 uvb, Vector2 uvc, Vector2 uvd,
                    float aoA, float aoB, float aoC, float aoD) {
        const uint32_t ia = pushVertex(a, n, uva, tint, aoA);
        const uint32_t ib = pushVertex(b, n, uvb, tint, aoB);
        const uint32_t ic = pushVertex(c, n, uvc, tint, aoC);
        const uint32_t id = pushVertex(d, n, uvd, tint, aoD);
        pushQuad(ia, ib, ic, id);
    };

    // +Y top
    face({x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {0, 1, 0},
         {0, 0}, {0, dz}, {dx, dz}, {dx, 0}, topAo, topAo, topAo, topAo);
    // -Y bottom
    face({x0, y0, z1}, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {0, -1, 0},
         {0, 0}, {0, dz}, {dx, dz}, {dx, 0}, bottomAo, bottomAo, bottomAo, bottomAo);
    // +Z south
    face({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1},
         {0, 0}, {dx, 0}, {dx, dy}, {0, dy}, bottomAo, bottomAo, topAo, topAo);
    // -Z north
    face({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0, 0, -1},
         {0, 0}, {dx, 0}, {dx, dy}, {0, dy}, bottomAo, bottomAo, topAo, topAo);
    // +X east
    face({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {1, 0, 0},
         {0, 0}, {dz, 0}, {dz, dy}, {0, dy}, bottomAo, bottomAo, topAo, topAo);
    // -X west
    face({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0},
         {0, 0}, {dz, 0}, {dz, dy}, {0, dy}, bottomAo, bottomAo, topAo, topAo);
}

void MeshBuilder::addLathe(Vector3 baseCenter, const std::vector<Vector2>& profileRY,
                           int radialSegments, Color tint, float bottomAo, float topAo) {
    const int pCount = static_cast<int>(profileRY.size());
    if (pCount < 2 || radialSegments < 3) return;

    // Normalize profile ordering to bottom-to-top for consistent outward CCW winding.
    std::vector<Vector2> ordered = profileRY;
    if (ordered.back().y < ordered.front().y) {
        std::reverse(ordered.begin(), ordered.end());
    }

    float minY = ordered[0].y;
    float maxY = ordered[0].y;
    for (const Vector2& pt : ordered) {
        minY = std::min(minY, pt.y);
        maxY = std::max(maxY, pt.y);
    }
    const float spanY = std::max(1e-4f, maxY - minY);

    const int cols = radialSegments + 1;
    std::vector<uint32_t> grid(static_cast<size_t>(pCount * cols), 0u);

    for (int row = 0; row < pCount; ++row) {
        const float r = std::max(0.0f, ordered[static_cast<size_t>(row)].x);
        const float y = ordered[static_cast<size_t>(row)].y;
        const int rPrev = std::max(0, row - 1);
        const int rNext = std::min(pCount - 1, row + 1);
        const float dr = ordered[static_cast<size_t>(rNext)].x - ordered[static_cast<size_t>(rPrev)].x;
        const float dy = ordered[static_cast<size_t>(rNext)].y - ordered[static_cast<size_t>(rPrev)].y;
        const float nr = dy;
        const float ny = -dr;

        const float yFrac = clamp01((y - minY) / spanY);
        const float ao = lerpf(bottomAo, topAo, yFrac);

        for (int col = 0; col < cols; ++col) {
            const float u = static_cast<float>(col) / static_cast<float>(radialSegments);
            const float ang = u * kTau;
            const float ca = std::cos(ang);
            const float sa = std::sin(ang);
            const Vector3 pos{baseCenter.x + ca * r, baseCenter.y + y, baseCenter.z + sa * r};
            const Vector3 n = normVec({ca * nr, ny, sa * nr}, {0.0f, 1.0f, 0.0f});
            grid[static_cast<size_t>(row * cols + col)] = pushVertex(pos, n, {u, yFrac}, tint, ao);
        }
    }

    for (int row = 0; row + 1 < pCount; ++row) {
        for (int col = 0; col < radialSegments; ++col) {
            const uint32_t a = grid[static_cast<size_t>(row * cols + col)];
            const uint32_t b = grid[static_cast<size_t>(row * cols + col + 1)];
            const uint32_t c = grid[static_cast<size_t>((row + 1) * cols + col + 1)];
            const uint32_t d = grid[static_cast<size_t>((row + 1) * cols + col)];
            pushQuad(a, d, c, b);
        }
    }
}

void MeshBuilder::addCurvedChineseRoofHalf(const CurvedRoofParams& p, float sideSign,
                                           bool includeRidge) {
    const int sSeg = std::max(4, p.slopeSegments);
    const int rSeg = std::max(2, p.ridgeSegments);
    const float yBase = p.center.y + p.baseY;
    const float yRidge = yBase + p.ridgeHeight;

    const CubicBezier2D curve{
        {0.0f, yRidge},
        {sideSign * p.halfWidth * 0.34f, yRidge - p.ridgeHeight * 0.52f},
        {sideSign * p.halfWidth * 0.78f, yBase - p.eaveCurveLift * 0.15f},
        {sideSign * p.halfWidth, yBase + p.eaveCurveLift},
    };

    const int cols = sSeg + 1;
    const int rows = rSeg + 1;
    std::vector<uint32_t> topGrid(static_cast<size_t>(rows * cols), 0u);
    std::vector<uint32_t> botGrid(static_cast<size_t>(rows * cols), 0u);

    for (int rz = 0; rz < rows; ++rz) {
        const float tz = static_cast<float>(rz) / static_cast<float>(rSeg);
        const float zLocal = lerpf(-p.halfDepth, p.halfDepth, tz);
        const float endFactor = std::pow(std::fabs(tz * 2.0f - 1.0f), 3.0f);

        for (int sx = 0; sx < cols; ++sx) {
            const float ts = static_cast<float>(sx) / static_cast<float>(sSeg);
            const Vector2 pt = curve.at(ts);
            const Vector2 ptNext = curve.at(std::min(1.0f, ts + 0.02f));
            const Vector2 ptPrev = curve.at(std::max(0.0f, ts - 0.02f));
            const float dx = ptNext.x - ptPrev.x;
            const float dy = ptNext.y - ptPrev.y;

            const float cornerLift = endFactor * ts * ts * p.eaveCurveLift * 0.85f;
            const Vector3 posTop{p.center.x + pt.x, pt.y + cornerLift, p.center.z + zLocal};
            const Vector3 posBot{posTop.x, posTop.y - p.thickness, posTop.z};

            Vector3 nTop = normVec({-sideSign * dy, sideSign * dx, 0.0f}, {0.0f, 1.0f, 0.0f});
            if (nTop.y < 0.0f) nTop = {-nTop.x, -nTop.y, -nTop.z};
            const Vector3 nBot{-nTop.x, -nTop.y, -nTop.z};

            const float topAo = lerpf(1.04f, 0.86f, ts);
            const float botAo = lerpf(0.58f, 0.44f, ts);
            const Vector2 uv{tz * p.halfDepth * 0.42f, ts * p.halfWidth * 0.42f};

            topGrid[static_cast<size_t>(rz * cols + sx)] =
                pushVertex(posTop, nTop, uv, p.tileColor, topAo);
            botGrid[static_cast<size_t>(rz * cols + sx)] =
                pushVertex(posBot, nBot, uv, p.trimColor, botAo);
        }
    }

    for (int rz = 0; rz < rSeg; ++rz) {
        for (int sx = 0; sx < sSeg; ++sx) {
            const uint32_t t00 = topGrid[static_cast<size_t>(rz * cols + sx)];
            const uint32_t t10 = topGrid[static_cast<size_t>(rz * cols + sx + 1)];
            const uint32_t t11 = topGrid[static_cast<size_t>((rz + 1) * cols + sx + 1)];
            const uint32_t t01 = topGrid[static_cast<size_t>((rz + 1) * cols + sx)];

            const uint32_t b00 = botGrid[static_cast<size_t>(rz * cols + sx)];
            const uint32_t b10 = botGrid[static_cast<size_t>(rz * cols + sx + 1)];
            const uint32_t b11 = botGrid[static_cast<size_t>((rz + 1) * cols + sx + 1)];
            const uint32_t b01 = botGrid[static_cast<size_t>((rz + 1) * cols + sx)];

            if (sideSign > 0.0f) {
                pushQuad(t00, t01, t11, t10);
                pushQuad(b00, b10, b11, b01);
            } else {
                pushQuad(t00, t10, t11, t01);
                pushQuad(b00, b01, b11, b10);
            }
        }
    }

    // Close outer eave fascia lip so upturned roof edge has solid thickness.
    const int edge = sSeg;
    for (int rz = 0; rz < rSeg; ++rz) {
        const uint32_t t0 = topGrid[static_cast<size_t>(rz * cols + edge)];
        const uint32_t t1 = topGrid[static_cast<size_t>((rz + 1) * cols + edge)];
        const uint32_t b1 = botGrid[static_cast<size_t>((rz + 1) * cols + edge)];
        const uint32_t b0 = botGrid[static_cast<size_t>(rz * cols + edge)];
        if (sideSign > 0.0f) {
            pushQuad(b0, b1, t1, t0);
        } else {
            pushQuad(b0, t0, t1, b1);
        }
    }

    // Close both +/-Z gable end faces from yBase up to the curved roof underside
    // so roofs never expose hollow open triangles from street level.
    auto addGableEnd = [&](int rz, float normalZ) {
        const float zFace = p.center.z + lerpf(-p.halfDepth, p.halfDepth,
                                               static_cast<float>(rz) / static_cast<float>(rSeg))
                            - normalZ * std::min(0.08f, p.halfDepth * 0.04f);
        const Vector3 n{0.0f, 0.0f, normalZ};
        const float uvS = std::max(0.25f, p.halfWidth * 0.35f);
        for (int sx = 0; sx < sSeg; ++sx) {
            const float t0 = static_cast<float>(sx) / static_cast<float>(sSeg);
            const float t1 = static_cast<float>(sx + 1) / static_cast<float>(sSeg);
            const Vector2 c0 = curve.at(t0);
            const Vector2 c1 = curve.at(t1);
            const float top0 = std::max(yBase, c0.y - p.thickness * 0.65f);
            const float top1 = std::max(yBase, c1.y - p.thickness * 0.65f);
            const float x0 = p.center.x + c0.x;
            const float x1 = p.center.x + c1.x;
            if (top0 <= yBase + 0.001f && top1 <= yBase + 0.001f) continue;

            const uint32_t vb0 = pushVertex({x0, yBase, zFace}, n, {t0 * uvS, 0.0f}, p.trimColor, 0.62f);
            const uint32_t vb1 = pushVertex({x1, yBase, zFace}, n, {t1 * uvS, 0.0f}, p.trimColor, 0.62f);
            const uint32_t vt1 = pushVertex({x1, top1,  zFace}, n, {t1 * uvS, (top1 - yBase) * 0.35f}, p.trimColor, 0.78f);
            const uint32_t vt0 = pushVertex({x0, top0,  zFace}, n, {t0 * uvS, (top0 - yBase) * 0.35f}, p.trimColor, 0.78f);
            const bool flip = (normalZ < 0.0f) != (sideSign < 0.0f);
            if (flip) {
                pushQuad(vb0, vt0, vt1, vb1);
            } else {
                pushQuad(vb0, vb1, vt1, vt0);
            }
        }
    };
    addGableEnd(0, -1.0f);
    addGableEnd(rSeg, 1.0f);

    if (includeRidge) {
        const float rx = (sideSign < 0.0f) ? -0.22f : 0.0f;
        addBox({p.center.x + rx, yRidge - 0.14f, p.center.z - p.halfDepth - 0.25f},
               {p.center.x + rx + 0.22f, yRidge + 0.30f, p.center.z + p.halfDepth + 0.25f},
               p.trimColor, 0.4f, 0.82f, 1.04f);
    }
}

void MeshBuilder::addCurvedChineseRoof(const CurvedRoofParams& p) {
    addCurvedChineseRoofHalf(p, -1.0f, false);
    addCurvedChineseRoofHalf(p, +1.0f, false);
    const float yRidge = p.center.y + p.baseY + p.ridgeHeight;
    const float rHalfW = std::min(0.24f, p.halfWidth * 0.045f);
    const float rBelow = std::min(0.14f, p.ridgeHeight * 0.06f);
    const float rAbove = std::min(0.32f, p.ridgeHeight * 0.11f);
    const float rOverZ = std::min(0.32f, p.halfDepth * 0.05f);
    addBox({p.center.x - rHalfW, yRidge - rBelow, p.center.z - p.halfDepth - rOverZ},
           {p.center.x + rHalfW, yRidge + rAbove, p.center.z + p.halfDepth + rOverZ},
           p.trimColor, 0.4f, 0.85f, 1.05f);
}

void MeshBuilder::addHangingLanternFrame(Vector3 topHookPos, float scale, Color frameColor) {
    const float s = std::max(0.1f, scale);
    const std::vector<Vector2> capProfile = {
        {0.025f * s, 0.00f * s},
        {0.025f * s, -0.20f * s},
        {0.24f * s, -0.25f * s},
        {0.16f * s, -0.32f * s},
    };
    addLathe(topHookPos, capProfile, 10, frameColor, 0.72f, 0.96f);

    const std::vector<Vector2> tailProfile = {
        {0.16f * s, -0.82f * s},
        {0.12f * s, -0.88f * s},
        {0.04f * s, -0.92f * s},
        {0.022f * s, -1.14f * s},
    };
    addLathe(topHookPos, tailProfile, 8, frameColor, 0.65f, 0.85f);
}

void MeshBuilder::addHangingLanternBody(Vector3 topHookPos, float scale, Color paperColor) {
    const float s = std::max(0.1f, scale);
    const std::vector<Vector2> bodyProfile = {
        {0.15f * s, -0.32f * s},
        {0.26f * s, -0.44f * s},
        {0.29f * s, -0.58f * s},
        {0.24f * s, -0.72f * s},
        {0.14f * s, -0.82f * s},
    };
    addLathe(topHookPos, bodyProfile, 12, paperColor, 1.0f, 1.12f);
}

void MeshBuilder::addConiferTree(MeshBuilder& outTrunk, MeshBuilder& outCanopy) {
    const Color trunkTint{226, 218, 210, 255};
    const Color needleTint{232, 240, 232, 255};
    const std::vector<Vector2> trunkProfile = {
        {0.21f, 0.00f},
        {0.15f, 0.45f},
        {0.11f, 1.65f},
        {0.055f, 2.85f},
    };
    outTrunk.addLathe({0.0f, 0.0f, 0.0f}, trunkProfile, 8, trunkTint, 0.58f, 0.88f);

    struct BoughTier {
        float yBase;
        float radius;
        float height;
        float aoLo;
    };
    const BoughTier tiers[] = {
        {1.25f, 1.45f, 1.35f, 0.46f},
        {2.10f, 1.18f, 1.25f, 0.52f},
        {2.95f, 0.86f, 1.12f, 0.58f},
        {3.75f, 0.48f, 1.02f, 0.65f},
    };
    for (const BoughTier& t : tiers) {
        const std::vector<Vector2> coneProfile = {
            {0.04f, t.yBase + 0.12f},
            {t.radius, t.yBase},
            {t.radius * 0.64f, t.yBase + t.height * 0.42f},
            {t.radius * 0.28f, t.yBase + t.height * 0.78f},
            {0.01f, t.yBase + t.height},
        };
        outCanopy.addLathe({0.0f, 0.0f, 0.0f}, coneProfile, 10, needleTint, t.aoLo, 1.04f);
    }
}

void MeshBuilder::addBroadleafTree(MeshBuilder& outTrunk, MeshBuilder& outCanopy) {
    const Color trunkTint{226, 218, 210, 255};
    const Color leafTint{236, 242, 232, 255};
    const std::vector<Vector2> trunkProfile = {
        {0.28f, 0.00f},
        {0.19f, 0.38f},
        {0.15f, 1.25f},
        {0.11f, 2.25f},
    };
    outTrunk.addLathe({0.0f, 0.0f, 0.0f}, trunkProfile, 8, trunkTint, 0.56f, 0.88f);

    auto addLobe = [&](Vector3 center, float rx, float ry) {
        const std::vector<Vector2> lobeProfile = {
            {0.02f, -ry * 0.82f},
            {rx * 0.66f, -ry * 0.58f},
            {rx, -ry * 0.08f},
            {rx * 0.88f, ry * 0.46f},
            {rx * 0.48f, ry * 0.86f},
            {0.02f, ry},
        };
        outCanopy.addLathe(center, lobeProfile, 10, leafTint, 0.50f, 1.05f);
    };
    addLobe({0.0f, 2.65f, 0.0f}, 1.18f, 0.92f);
    addLobe({-0.52f, 2.32f, 0.36f}, 0.86f, 0.68f);
    addLobe({0.54f, 2.38f, -0.32f}, 0.82f, 0.66f);
}

void MeshBuilder::addBambooClump(MeshBuilder& outStalks, MeshBuilder& outCanopy) {
    const Color stalkCol{84, 104, 68, 255};
    const Color leafTint{228, 244, 224, 255};
    struct Stalk {
        float x, z, r, h;
    };
    const Stalk stalks[] = {
        {-0.24f, -0.20f, 0.048f, 4.45f},
        { 0.24f, -0.18f, 0.044f, 4.95f},
        {-0.18f,  0.24f, 0.042f, 4.20f},
        { 0.22f,  0.22f, 0.052f, 4.70f},
    };
    for (const Stalk& s : stalks) {
        const std::vector<Vector2> stalkProfile = {
            {s.r * 1.12f, 0.0f},
            {s.r, s.h * 0.35f},
            {s.r * 0.92f, s.h * 0.70f},
            {s.r * 0.72f, s.h},
        };
        outStalks.addLathe({s.x, 0.0f, s.z}, stalkProfile, 6, stalkCol, 0.64f, 0.96f);

        const std::vector<Vector2> tuftProfile = {
            {0.02f, s.h - 0.55f},
            {0.58f, s.h - 0.32f},
            {0.44f, s.h + 0.02f},
            {0.02f, s.h + 0.28f},
        };
        outCanopy.addLathe({s.x, 0.0f, s.z}, tuftProfile, 7, leafTint, 0.58f, 1.04f);
    }
}

void MeshBuilder::addVolumetricLightCone(float range, float halfAngleRad, Color coreCol,
                                         Color edgeCol, int radialSegments) {
    const int segs = std::max(8, radialSegments);
    const float baseR = range * std::tan(std::clamp(halfAngleRad, 0.12f, 1.10f));
    auto buildShell = [&](float radiusScale, Color col) {
        const float r = baseR * radiusScale;
        const uint32_t apex = pushVertex({0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.5f, 0.0f},
                                         col, 1.0f);
        std::vector<uint32_t> ring(static_cast<size_t>(segs + 1), 0u);
        for (int i = 0; i <= segs; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(segs);
            const float ang = u * kTau;
            const float ca = std::cos(ang);
            const float sa = std::sin(ang);
            ring[static_cast<size_t>(i)] = pushVertex({ca * r, -range, sa * r},
                                                      {ca, 0.3f, sa}, {u, 1.0f}, col, 1.0f);
        }
        for (int i = 0; i < segs; ++i) {
            pushTri(apex, ring[static_cast<size_t>(i)], ring[static_cast<size_t>(i + 1)]);
        }
    };
    buildShell(1.0f, edgeCol);
    buildShell(0.55f, coreCol);
}

void MeshBuilder::addLoftRings(const std::vector<std::vector<Vector3>>& rings, Color tint,
                               bool closedRing, bool capEnds,
                               float startAo, float endAo) {
    const int rCount = static_cast<int>(rings.size());
    if (rCount < 2) return;
    const int vPerRing = static_cast<int>(rings[0].size());
    if (vPerRing < 3) return;
    for (const auto& ring : rings) {
        if (static_cast<int>(ring.size()) != vPerRing) return;
    }

    auto vSub = [](Vector3 a, Vector3 b) { return Vector3{a.x - b.x, a.y - b.y, a.z - b.z}; };
    auto vAdd = [](Vector3 a, Vector3 b) { return Vector3{a.x + b.x, a.y + b.y, a.z + b.z}; };
    auto vScale = [](Vector3 a, float s) { return Vector3{a.x * s, a.y * s, a.z * s}; };
    auto vCross = [](Vector3 a, Vector3 b) {
        return Vector3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    };
    auto vDot = [](Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; };

    std::vector<uint32_t> grid(static_cast<size_t>(rCount * vPerRing), 0u);
    std::vector<Vector3> centers(static_cast<size_t>(rCount), Vector3{});
    for (int r = 0; r < rCount; ++r) {
        const float vFrac = static_cast<float>(r) / static_cast<float>(rCount - 1);
        const float ao = lerpf(startAo, endAo, vFrac);
        Vector3 rc{};
        for (const Vector3& p : rings[static_cast<size_t>(r)]) rc = vAdd(rc, p);
        rc = vScale(rc, 1.0f / static_cast<float>(vPerRing));
        centers[static_cast<size_t>(r)] = rc;

        for (int i = 0; i < vPerRing; ++i) {
            const Vector3 p = rings[static_cast<size_t>(r)][static_cast<size_t>(i)];
            const Vector3 n = normVec(vSub(p, rc), {0.0f, 1.0f, 0.0f});
            const float uFrac = static_cast<float>(i) / static_cast<float>(vPerRing);
            grid[static_cast<size_t>(r * vPerRing + i)] = pushVertex(p, n, {uFrac, vFrac}, tint, ao);
        }
    }

    // Verify quad winding points outward relative to radial normal.
    const int segs = closedRing ? vPerRing : (vPerRing - 1);
    const Vector3 p0 = rings[0][0];
    const Vector3 p1 = rings[0][1];
    const Vector3 p2 = rings[1][0];
    const Vector3 faceN = vCross(vSub(p1, p0), vSub(p2, p0));
    const Vector3 outDir = vSub(p0, centers[0]);
    const bool flip = (vDot(faceN, outDir) < 0.0f);

    for (int r = 0; r + 1 < rCount; ++r) {
        for (int i = 0; i < segs; ++i) {
            const int in = (i + 1) % vPerRing;
            const uint32_t a = grid[static_cast<size_t>(r * vPerRing + i)];
            const uint32_t b = grid[static_cast<size_t>(r * vPerRing + in)];
            const uint32_t c = grid[static_cast<size_t>((r + 1) * vPerRing + in)];
            const uint32_t d = grid[static_cast<size_t>((r + 1) * vPerRing + i)];
            if (flip) pushQuad(a, d, c, b);
            else pushQuad(a, b, c, d);
        }
    }

    if (capEnds && closedRing) {
        const Vector3 capBotN = normVec(vSub(centers.front(), centers[1]), {0.0f, 1.0f, 0.0f});
        const uint32_t botIdx = pushVertex(centers.front(), capBotN, {0.5f, 0.5f}, tint, startAo);
        for (int i = 0; i < vPerRing; ++i) {
            const int in = (i + 1) % vPerRing;
            if (flip) pushTri(botIdx, grid[static_cast<size_t>(i)], grid[static_cast<size_t>(in)]);
            else pushTri(botIdx, grid[static_cast<size_t>(in)], grid[static_cast<size_t>(i)]);
        }
        const Vector3 capTopN = normVec(vSub(centers.back(), centers[static_cast<size_t>(rCount - 2)]),
                                        {0.0f, -1.0f, 0.0f});
        const uint32_t topIdx = pushVertex(centers.back(), capTopN, {0.5f, 0.5f}, tint, endAo);
        const size_t topOff = static_cast<size_t>((rCount - 1) * vPerRing);
        for (int i = 0; i < vPerRing; ++i) {
            const int in = (i + 1) % vPerRing;
            if (flip) pushTri(topIdx, grid[topOff + static_cast<size_t>(in)], grid[topOff + static_cast<size_t>(i)]);
            else pushTri(topIdx, grid[topOff + static_cast<size_t>(i)], grid[topOff + static_cast<size_t>(in)]);
        }
    }
}

void MeshBuilder::addOrientedBox(Vector3 center, Vector3 right, Vector3 up, Vector3 fwd,
                                 Vector3 halfSize, Color tint, float bottomAo, float topAo) {
    auto vAdd = [](Vector3 a, Vector3 b) { return Vector3{a.x + b.x, a.y + b.y, a.z + b.z}; };
    auto vSub = [](Vector3 a, Vector3 b) { return Vector3{a.x - b.x, a.y - b.y, a.z - b.z}; };
    auto vNeg = [](Vector3 a) { return Vector3{-a.x, -a.y, -a.z}; };
    auto vScale = [](Vector3 a, float s) { return Vector3{a.x * s, a.y * s, a.z * s}; };

    const Vector3 hx = vScale(right, halfSize.x);
    const Vector3 hy = vScale(up, halfSize.y);
    const Vector3 hz = vScale(fwd, halfSize.z);

    const Vector3 p000 = vSub(vSub(vSub(center, hx), hy), hz);
    const Vector3 p100 = vSub(vSub(vAdd(center, hx), hy), hz);
    const Vector3 p110 = vSub(vAdd(vAdd(center, hx), hy), hz);
    const Vector3 p010 = vSub(vAdd(vSub(center, hx), hy), hz);
    const Vector3 p001 = vAdd(vSub(vSub(center, hx), hy), hz);
    const Vector3 p101 = vAdd(vSub(vAdd(center, hx), hy), hz);
    const Vector3 p111 = vAdd(vAdd(vAdd(center, hx), hy), hz);
    const Vector3 p011 = vAdd(vAdd(vSub(center, hx), hy), hz);

    auto face = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n,
                    float aoA, float aoB, float aoC, float aoD) {
        const uint32_t i0 = pushVertex(a, n, {0.0f, 0.0f}, tint, aoA);
        const uint32_t i1 = pushVertex(b, n, {1.0f, 0.0f}, tint, aoB);
        const uint32_t i2 = pushVertex(c, n, {1.0f, 1.0f}, tint, aoC);
        const uint32_t i3 = pushVertex(d, n, {0.0f, 1.0f}, tint, aoD);
        pushQuad(i0, i1, i2, i3);
    };

    // Outward CCW winding verified for right = cross(fwd, up):
    //   right x up = -fwd, fwd x up = right, right x fwd = up.
    face(p000, p100, p110, p010, vNeg(fwd),   bottomAo, bottomAo, topAo, topAo);  // back (-fwd)
    face(p101, p001, p011, p111, fwd,         bottomAo, bottomAo, topAo, topAo);  // front (+fwd)
    face(p100, p101, p111, p110, right,       bottomAo, bottomAo, topAo, topAo);  // right (+right)
    face(p001, p000, p010, p011, vNeg(right), bottomAo, bottomAo, topAo, topAo);  // left (-right)
    face(p010, p110, p111, p011, up,          topAo, topAo, topAo, topAo);        // top (+up)
    face(p001, p101, p100, p000, vNeg(up),    bottomAo, bottomAo, bottomAo, bottomAo);  // bottom (-up)
}

void MeshBuilder::addTri(Vector3 a, Vector3 b, Vector3 c, Vector3 normal,
                         Color ca, Color cb, Color cc) {
    const uint32_t i0 = pushVertex(a, normal, {0.0f, 1.0f}, ca, 1.0f);
    const uint32_t i1 = pushVertex(b, normal, {1.0f, 1.0f}, cb, 1.0f);
    const uint32_t i2 = pushVertex(c, normal, {0.5f, 0.0f}, cc, 1.0f);
    pushTri(i0, i1, i2);
}

void MeshBuilder::addPagodaLandmark(Vector3 baseCenter, float baseRadius, int tiers,
                                    float tierHeight, float taper, float eaveOverhang,
                                    MeshBuilder& outStone, MeshBuilder& outTimber,
                                    MeshBuilder& outRoof) {
    float curY = baseCenter.y;
    float curR = baseRadius;
    const Color stoneTint{228, 232, 234, 255};
    const Color timberTint{215, 205, 198, 255};
    const Color roofTint{225, 232, 236, 255};

    // Massive grounded stone foundation plinth + flanking root-fused buttresses.
    outStone.addBox({baseCenter.x - curR * 1.24f, curY - 2.0f, baseCenter.z - curR * 1.24f},
                    {baseCenter.x + curR * 1.24f, curY + 14.0f, baseCenter.z + curR * 1.24f},
                    stoneTint, 0.08f, 0.55f, 0.88f);
    outStone.addBox({baseCenter.x - curR * 1.55f, curY - 2.0f, baseCenter.z - curR * 0.65f},
                    {baseCenter.x - curR * 0.85f, curY + 34.0f, baseCenter.z + curR * 0.72f},
                    scaleRGB(stoneTint, 0.78f), 0.08f, 0.50f, 0.82f);
    outStone.addBox({baseCenter.x + curR * 0.85f, curY - 2.0f, baseCenter.z - curR * 0.65f},
                    {baseCenter.x + curR * 1.55f, curY + 34.0f, baseCenter.z + curR * 0.72f},
                    scaleRGB(stoneTint, 0.78f), 0.08f, 0.50f, 0.82f);
    curY += 14.0f;

    for (int t = 0; t < std::max(1, tiers); ++t) {
        const float h = tierHeight * (1.0f - 0.06f * static_cast<float>(t));
        MeshBuilder& bodyTarget = (t == 0) ? outStone : outTimber;
        const Color bodyTint = (t == 0) ? stoneTint : timberTint;
        bodyTarget.addBox({baseCenter.x - curR, curY, baseCenter.z - curR},
                          {baseCenter.x + curR, curY + h, baseCenter.z + curR},
                          bodyTint, 0.12f, 0.60f, 0.94f);

        CurvedRoofParams roof;
        roof.center = {baseCenter.x, curY, baseCenter.z};
        roof.halfWidth = curR + eaveOverhang;
        roof.halfDepth = curR + eaveOverhang;
        roof.baseY = h - 0.8f;
        roof.ridgeHeight = 4.2f;
        roof.eaveCurveLift = 1.65f;
        roof.thickness = 0.65f;
        roof.slopeSegments = 6;
        roof.ridgeSegments = 4;
        roof.tileColor = roofTint;
        roof.trimColor = scaleRGB(roofTint, 0.72f);
        outRoof.addCurvedChineseRoof(roof);

        curY += h + 2.0f;
        curR *= taper;
    }

    // Tall bronze/dark-slate spire finial via lathe.
    const std::vector<Vector2> spireProfile = {
        {curR * 0.72f, 0.0f},
        {curR * 0.34f, 2.2f},
        {curR * 0.42f, 3.6f},
        {curR * 0.14f, 7.6f},
        {0.26f, 13.4f},
        {0.03f, 18.0f},
    };
    outRoof.addLathe({baseCenter.x, curY, baseCenter.z}, spireProfile, 10,
                     scaleRGB(roofTint, 1.08f), 0.72f, 1.02f);
}

Model uploadParametricModel(const ParametricMesh& pm, Shader shader) {
    if (pm.empty()) return Model{};
    if (pm.vertices.size() > 65535u) {
        std::printf("[witness] ERROR: ParametricMesh vertex count (%zu) exceeds 16-bit limit\n",
                    pm.vertices.size());
        return Model{};
    }

    Mesh m{};
    const int vCount = static_cast<int>(pm.vertices.size());
    const int tCount = static_cast<int>(pm.indices.size() / 3u);
    const size_t idxCount = static_cast<size_t>(tCount) * 3u;

    m.vertexCount = vCount;
    m.triangleCount = tCount;
    m.vertices = static_cast<float*>(RL_MALLOC(static_cast<size_t>(vCount) * 3u * sizeof(float)));
    m.normals = static_cast<float*>(RL_MALLOC(static_cast<size_t>(vCount) * 3u * sizeof(float)));
    m.texcoords = static_cast<float*>(RL_MALLOC(static_cast<size_t>(vCount) * 2u * sizeof(float)));
    m.colors = static_cast<unsigned char*>(RL_MALLOC(static_cast<size_t>(vCount) * 4u));
    m.indices = static_cast<unsigned short*>(RL_MALLOC(idxCount * sizeof(unsigned short)));

    if (!m.vertices || !m.normals || !m.texcoords || !m.colors || !m.indices) {
        RL_FREE(m.vertices);
        RL_FREE(m.normals);
        RL_FREE(m.texcoords);
        RL_FREE(m.colors);
        RL_FREE(m.indices);
        return Model{};
    }

    for (int i = 0; i < vCount; ++i) {
        const ParametricVertex& v = pm.vertices[static_cast<size_t>(i)];
        m.vertices[i * 3 + 0] = v.pos.x;
        m.vertices[i * 3 + 1] = v.pos.y;
        m.vertices[i * 3 + 2] = v.pos.z;
        m.normals[i * 3 + 0] = v.normal.x;
        m.normals[i * 3 + 1] = v.normal.y;
        m.normals[i * 3 + 2] = v.normal.z;
        m.texcoords[i * 2 + 0] = v.uv.x;
        m.texcoords[i * 2 + 1] = v.uv.y;
        m.colors[i * 4 + 0] = v.color.r;
        m.colors[i * 4 + 1] = v.color.g;
        m.colors[i * 4 + 2] = v.color.b;
        m.colors[i * 4 + 3] = v.color.a;
    }
    for (size_t i = 0; i < idxCount; ++i) {
        const uint32_t idx = pm.indices[i];
        m.indices[i] = static_cast<unsigned short>(idx < pm.vertices.size() ? idx : 0u);
    }

    UploadMesh(&m, false);
    Model model = LoadModelFromMesh(m);
    if (model.materialCount > 0) {
        model.materials[0].shader = shader;
    }
    return model;
}

}  // namespace re::witness
