#include "TraversalEnvironment.hpp"

#include <cmath>
#include <cstdint>

#include "MathSmoothing.hpp"

namespace {

float Hash01(std::uint32_t value)
{
    value ^= value >> 16u;
    value *= 0x7feb352du;
    value ^= value >> 15u;
    value *= 0x846ca68bu;
    value ^= value >> 16u;
    return static_cast<float>(value & 0x00ffffffu) / 16777215.0f;
}

Vector3 RotatedRight(float yaw)
{
    return {std::cos(yaw), 0.0f, -std::sin(yaw)};
}

} // namespace

TraversalEnvironment::TraversalEnvironment(const TraversalEnvironmentConfig& config)
    : config_(config)
{
    BuildGround();
    BuildPerimeter();
    BuildWestRamp();
    BuildEastStairs();
    BuildNarrowPassage();
    BuildCameraTestObstacles();
    BuildTraversalProps();
    BuildDecorations();
}

const CollisionWorld& TraversalEnvironment::Collision() const
{
    return collision_;
}

const TraversalEnvironmentConfig& TraversalEnvironment::Config() const
{
    return config_;
}

Vector3 TraversalEnvironment::SpawnPosition() const
{
    return config_.spawnPosition;
}

float TraversalEnvironment::SpawnYaw() const
{
    return config_.spawnYaw;
}

std::size_t TraversalEnvironment::VisualCount() const
{
    return visualCount_;
}

const VisualBox* TraversalEnvironment::VisualData() const
{
    return visuals_.data();
}

void TraversalEnvironment::AddCollider(Vector3 center, Vector3 size)
{
    if (!collision_.AddBox(center, size)) {
        TraceLog(LOG_WARNING, "TraversalEnvironment: collision capacity exhausted");
    }
}

void TraversalEnvironment::AddVisual(Vector3 center, Vector3 size, SurfaceStyle style, Vector3 rotation)
{
    if (visualCount_ >= visuals_.size()) {
        TraceLog(LOG_WARNING, "TraversalEnvironment: visual capacity exhausted");
        return;
    }

    VisualBox& box = visuals_[visualCount_];
    box.center = center;
    box.size = size;
    box.rotation = rotation;
    box.style = style;
    ++visualCount_;
}

void TraversalEnvironment::AddSolidBox(Vector3 center, Vector3 size, SurfaceStyle style)
{
    AddCollider(center, size);
    AddVisual(center, size, style);
}

void TraversalEnvironment::AddStoneLantern(Vector3 basePosition, float scale)
{
    const float s = math::Max(scale, 0.25f);
    const Vector3 p = basePosition;

    AddCollider({p.x, p.y + 0.70f * s, p.z}, {0.50f * s, 1.40f * s, 0.50f * s});

    AddVisual({p.x, p.y + 0.11f * s, p.z}, {0.62f * s, 0.22f * s, 0.62f * s}, SurfaceStyle::DarkStone);
    AddVisual({p.x, p.y + 0.30f * s, p.z}, {0.36f * s, 0.18f * s, 0.36f * s}, SurfaceStyle::SlateWall);
    AddVisual({p.x, p.y + 0.65f * s, p.z}, {0.20f * s, 0.62f * s, 0.20f * s}, SurfaceStyle::DarkStone);
    AddVisual({p.x, p.y + 1.11f * s, p.z}, {0.44f * s, 0.32f * s, 0.44f * s}, SurfaceStyle::LanternGlow);
    AddVisual({p.x, p.y + 1.31f * s, p.z}, {0.68f * s, 0.10f * s, 0.68f * s}, SurfaceStyle::PaleStone);
    AddVisual({p.x, p.y + 1.48f * s, p.z}, {0.14f * s, 0.24f * s, 0.14f * s}, SurfaceStyle::DarkStone);
}

void TraversalEnvironment::AddBanner(Vector3 basePosition, float height, float yaw)
{
    const float h = math::Max(height, 1.5f);
    AddCollider({basePosition.x, basePosition.y + h * 0.5f, basePosition.z}, {0.10f, h, 0.10f});

    AddVisual({basePosition.x, basePosition.y + h * 0.5f, basePosition.z}, {0.08f, h, 0.08f}, SurfaceStyle::Timber);
    AddVisual({basePosition.x, basePosition.y + h + 0.05f, basePosition.z}, {0.16f, 0.16f, 0.16f}, SurfaceStyle::PaleStone);

    const Vector3 right = RotatedRight(yaw);
    AddVisual({basePosition.x + right.x * 0.30f, basePosition.y + h * 0.72f, basePosition.z + right.z * 0.30f},
              {0.56f, h * 0.34f, 0.025f},
              SurfaceStyle::Banner,
              {0.0f, yaw, 0.0f});
}

void TraversalEnvironment::BuildGround()
{
    const float h = config_.courtyardHalfExtent;
    const float thickness = config_.floorThickness;

    AddCollider({0.0f, -thickness * 0.5f, 0.0f}, {h * 2.0f, thickness, h * 2.0f});
    AddVisual({0.0f, -0.085f, 0.0f}, {h * 2.0f, 0.11f, h * 2.0f}, SurfaceStyle::DarkStone);

    const float requestedTile = math::Max(config_.floorTileSize, 0.5f);
    const int tileCount = math::Max(1, static_cast<int>(std::ceil((h * 2.0f) / requestedTile)));
    const float tileSize = (h * 2.0f) / static_cast<float>(tileCount);

    for (int z = 0; z < tileCount; ++z) {
        for (int x = 0; x < tileCount; ++x) {
            const float px = -h + (static_cast<float>(x) + 0.5f) * tileSize;
            const float pz = -h + (static_cast<float>(z) + 0.5f) * tileSize;
            const std::uint32_t seed = static_cast<std::uint32_t>(x * 73856093) ^ static_cast<std::uint32_t>(z * 19349663);
            const float gap = 0.035f + Hash01(seed) * 0.025f;
            AddVisual({px, -0.035f, pz}, {tileSize - gap, 0.07f, tileSize - gap}, SurfaceStyle::SlateFloor);
        }
    }

    for (int i = 0; i < 10; ++i) {
        const std::uint32_t seed = 0x51a7u + static_cast<std::uint32_t>(i) * 17u;
        const float px = (Hash01(seed) - 0.5f) * h * 1.55f;
        const float pz = (Hash01(seed + 1u) - 0.5f) * h * 1.55f;
        const float sx = 0.8f + Hash01(seed + 2u) * 2.4f;
        const float sz = 0.4f + Hash01(seed + 3u) * 1.2f;
        AddVisual({px, 0.006f, pz}, {sx, 0.012f, sz}, SurfaceStyle::StoneStain, {0.0f, Hash01(seed + 4u) * math::kTwoPi, 0.0f});
    }
}

void TraversalEnvironment::BuildPerimeter()
{
    const float h = config_.courtyardHalfExtent;
    const float thickness = config_.perimeterWallThickness;
    const float requestedSegment = math::Max(config_.perimeterSegmentLength, 1.0f);

    for (int side = 0; side < 4; ++side) {
        const int segments = math::Max(1, static_cast<int>(std::ceil((h * 2.0f) / requestedSegment)));
        const float segmentLength = (h * 2.0f) / static_cast<float>(segments);

        for (int i = 0; i < segments; ++i) {
            const std::uint32_t seed = static_cast<std::uint32_t>(side * 4096 + i);
            const float height = config_.perimeterWallHeight * (0.70f + Hash01(seed) * 0.30f);
            const float along = -h + (static_cast<float>(i) + 0.5f) * segmentLength;

            Vector3 center{};
            Vector3 size{};
            if (side == 0 || side == 1) {
                center = {along, height * 0.5f, (side == 0 ? -1.0f : 1.0f) * (h - thickness * 0.5f)};
                size = {segmentLength + 0.03f, height, thickness};
            } else {
                center = {(side == 2 ? -1.0f : 1.0f) * (h - thickness * 0.5f), height * 0.5f, along};
                size = {thickness, height, segmentLength + 0.03f};
            }

            AddSolidBox(center, size, SurfaceStyle::SlateWall);
            AddVisual({center.x, height + 0.055f, center.z},
                      {size.x * (side < 2 ? 0.96f : 1.08f), 0.11f, size.z * (side < 2 ? 1.08f : 0.96f)},
                      SurfaceStyle::PaleStone);
        }
    }

    const float cornerInset = thickness * 0.5f;
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            const Vector3 center{
                static_cast<float>(sx) * (h - cornerInset),
                2.1f,
                static_cast<float>(sz) * (h - cornerInset)};
            AddSolidBox(center, {1.15f, 4.2f, 1.15f}, SurfaceStyle::DarkStone);
            AddVisual({center.x, 4.25f, center.z}, {1.4f, 0.16f, 1.4f}, SurfaceStyle::PaleStone);
        }
    }
}

void TraversalEnvironment::BuildWestRamp()
{
    const float x = config_.rampCenterX;
    const float startZ = config_.rampStartZ;
    const float run = math::Max(config_.rampRun, 1.0f);
    const float rise = math::Max(config_.rampRise, 0.2f);
    const float width = math::Max(config_.rampWidth, 1.0f);
    const float endZ = startZ - run;
    const float slopeLength = std::sqrt(run * run + rise * rise);
    const float angle = std::atan2(rise, run);

    const int steps = math::Clamp(config_.rampCollisionSteps, 4, 64);
    const float segmentRun = run / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        const float top = rise * static_cast<float>(i + 1) / static_cast<float>(steps);
        const float centerZ = startZ - segmentRun * (static_cast<float>(i) + 0.5f);
        AddCollider({x, top * 0.5f, centerZ}, {width, top, segmentRun + 0.03f});
    }

    const float visualThickness = 0.20f;
    const float desiredTopAtCenter = rise * 0.5f + rise / static_cast<float>(steps) * 0.5f;
    const float visualCenterY = desiredTopAtCenter - visualThickness * 0.5f * std::cos(angle);
    const float visualCenterZ = startZ - run * 0.5f;
    AddVisual({x, visualCenterY, visualCenterZ},
              {width, visualThickness, slopeLength},
              SurfaceStyle::SlateStep,
              {angle, 0.0f, 0.0f});
    AddVisual({x - width * 0.5f - 0.07f, visualCenterY + 0.10f, visualCenterZ},
              {0.14f, 0.20f, slopeLength},
              SurfaceStyle::PaleStone,
              {angle, 0.0f, 0.0f});
    AddVisual({x + width * 0.5f + 0.07f, visualCenterY + 0.10f, visualCenterZ},
              {0.14f, 0.20f, slopeLength},
              SurfaceStyle::PaleStone,
              {angle, 0.0f, 0.0f});

    const float platformSize = math::Max(config_.rampPlatformSize, 2.0f);
    const float platformZ = endZ - platformSize * 0.5f;
    const float slab = 0.08f;
    AddSolidBox({x, (rise - slab) * 0.5f, platformZ},
                {platformSize, rise - slab, platformSize},
                SurfaceStyle::SlateWall);
    AddSolidBox({x, rise - slab * 0.5f, platformZ},
                {platformSize + 0.02f, slab, platformSize + 0.02f},
                SurfaceStyle::SlateFloor);
    AddSolidBox({x, rise + 0.35f, platformZ - platformSize * 0.5f + 0.25f},
                {platformSize, 0.70f, 0.50f},
                SurfaceStyle::SlateWall);
    AddVisual({x, rise + 0.72f, platformZ - platformSize * 0.5f + 0.25f},
              {platformSize * 0.98f, 0.10f, 0.60f},
              SurfaceStyle::PaleStone);
}

void TraversalEnvironment::BuildEastStairs()
{
    const float x = config_.stairCenterX;
    const float startZ = config_.stairStartZ;
    const float rise = math::Max(config_.stairRise, 0.05f);
    const float run = math::Max(config_.stairRun, 0.10f);
    const float width = math::Max(config_.stairWidth, 1.0f);
    const int count = math::Clamp(config_.stairCount, 2, 32);
    const float endZ = startZ - run * static_cast<float>(count);

    for (int i = 0; i < count; ++i) {
        const float top = rise * static_cast<float>(i + 1);
        const float centerZ = startZ - run * (static_cast<float>(i) + 0.5f);
        AddSolidBox({x, top * 0.5f, centerZ}, {width, top, run + 0.02f}, SurfaceStyle::SlateStep);
        AddVisual({x, top + 0.006f, centerZ - run * 0.40f},
                  {width * 0.98f, 0.012f, 0.07f},
                  SurfaceStyle::PaleStone);
    }

    const float terraceHeight = rise * static_cast<float>(count);
    const float terraceSize = math::Max(config_.terraceSize, 3.0f);
    const float terraceZ = endZ - terraceSize * 0.5f;
    const float slab = 0.08f;

    AddSolidBox({x, (terraceHeight - slab) * 0.5f, terraceZ},
                {terraceSize, terraceHeight - slab, terraceSize},
                SurfaceStyle::SlateWall);
    AddSolidBox({x, terraceHeight - slab * 0.5f, terraceZ},
                {terraceSize + 0.02f, slab, terraceSize + 0.02f},
                SurfaceStyle::SlateFloor);

    AddSolidBox({x, terraceHeight + 0.35f, terraceZ - terraceSize * 0.5f + 0.20f},
                {terraceSize, 0.70f, 0.40f},
                SurfaceStyle::SlateWall);
    AddSolidBox({x - terraceSize * 0.5f + 0.20f, terraceHeight + 0.35f, terraceZ},
                {0.40f, 0.70f, terraceSize},
                SurfaceStyle::SlateWall);
    AddSolidBox({x + terraceSize * 0.5f - 0.20f, terraceHeight + 0.35f, terraceZ},
                {0.40f, 0.70f, terraceSize},
                SurfaceStyle::SlateWall);
    AddVisual({x, terraceHeight + 0.72f, terraceZ - terraceSize * 0.5f + 0.20f},
              {terraceSize, 0.10f, 0.50f},
              SurfaceStyle::PaleStone);
}

void TraversalEnvironment::BuildNarrowPassage()
{
    const float x = config_.narrowPassageX;
    const float startZ = config_.narrowPassageStartZ;
    const float length = math::Max(config_.narrowPassageLength, 2.0f);
    const float gap = math::Max(config_.narrowPassageWidth, 0.8f);
    const float thickness = math::Max(config_.narrowPassageWallThickness, 0.25f);
    const float height = math::Max(config_.narrowPassageWallHeight, 1.8f);
    const float centerZ = startZ - length * 0.5f;

    const float leftX = x - gap * 0.5f - thickness * 0.5f;
    const float rightX = x + gap * 0.5f + thickness * 0.5f;

    AddSolidBox({leftX, height * 0.5f, centerZ}, {thickness, height, length}, SurfaceStyle::SlateWall);
    AddSolidBox({rightX, height * 0.5f, centerZ}, {thickness, height, length}, SurfaceStyle::SlateWall);
    AddVisual({leftX, height + 0.06f, centerZ}, {thickness * 1.10f, 0.12f, length}, SurfaceStyle::PaleStone);
    AddVisual({rightX, height + 0.06f, centerZ}, {thickness * 1.10f, 0.12f, length}, SurfaceStyle::PaleStone);

    AddSolidBox({x, height + 0.30f, startZ - length * 0.55f},
                {gap + thickness * 2.0f, 0.60f, 0.90f},
                SurfaceStyle::DarkStone);

    AddVisual({x - gap * 0.5f + 0.04f, 1.45f, centerZ + 1.2f}, {0.08f, 0.24f, 0.24f}, SurfaceStyle::LanternGlow);
    AddVisual({x + gap * 0.5f - 0.04f, 1.45f, centerZ - 1.2f}, {0.08f, 0.24f, 0.24f}, SurfaceStyle::LanternGlow);
}

void TraversalEnvironment::BuildCameraTestObstacles()
{
    const Vector3 stele{4.2f, 0.0f, -3.6f};
    AddSolidBox({stele.x, 0.18f, stele.z}, {1.60f, 0.36f, 1.40f}, SurfaceStyle::DarkStone);
    AddSolidBox({stele.x, 2.00f, stele.z}, {1.00f, 3.60f, 0.80f}, SurfaceStyle::SlateWall);
    AddVisual({stele.x, 3.92f, stele.z}, {1.40f, 0.22f, 1.10f}, SurfaceStyle::PaleStone);
    AddVisual({stele.x, 4.07f, stele.z}, {0.50f, 0.12f, 0.50f}, SurfaceStyle::DarkStone);

    AddSolidBox({-2.2f, 1.0f, -6.0f}, {4.6f, 2.0f, 0.6f}, SurfaceStyle::SlateWall);
    AddSolidBox({0.0f, 1.0f, -7.7f}, {0.6f, 2.0f, 4.0f}, SurfaceStyle::SlateWall);
    AddVisual({-2.2f, 2.06f, -6.0f}, {4.7f, 0.12f, 0.7f}, SurfaceStyle::PaleStone);
    AddVisual({0.0f, 2.06f, -7.7f}, {0.7f, 0.12f, 4.1f}, SurfaceStyle::PaleStone);

    AddSolidBox({1.6f, 1.6f, -1.0f}, {0.9f, 3.2f, 0.9f}, SurfaceStyle::DarkStone);
    AddVisual({1.6f, 3.28f, -1.0f}, {1.15f, 0.16f, 1.15f}, SurfaceStyle::PaleStone);
    AddSolidBox({6.4f, 1.2f, -6.8f}, {0.8f, 2.4f, 0.8f}, SurfaceStyle::SlateWall);
    AddVisual({6.4f, 2.46f, -6.8f}, {1.0f, 0.12f, 1.0f}, SurfaceStyle::PaleStone);

    AddSolidBox({0.5f, 0.5f, -8.2f}, {5.0f, 1.0f, 0.5f}, SurfaceStyle::SlateWall);
    AddVisual({0.5f, 1.06f, -8.2f}, {5.1f, 0.12f, 0.6f}, SurfaceStyle::PaleStone);
}

void TraversalEnvironment::BuildTraversalProps()
{
    AddSolidBox({4.2f, 0.09f, 7.0f}, {2.2f, 0.18f, 1.5f}, SurfaceStyle::SlateStep);
    AddSolidBox({6.8f, 0.15f, 7.0f}, {2.2f, 0.30f, 1.5f}, SurfaceStyle::SlateStep);
    AddSolidBox({9.2f, 0.25f, 7.0f}, {2.0f, 0.50f, 2.0f}, SurfaceStyle::SlateWall);

    AddSolidBox({-1.5f, 0.35f, -10.5f}, {2.4f, 0.70f, 2.4f}, SurfaceStyle::SlateWall);
    AddSolidBox({1.2f, 0.70f, -11.8f}, {2.0f, 1.40f, 2.0f}, SurfaceStyle::DarkStone);
    AddSolidBox({-0.8f, 1.05f, -13.3f}, {2.0f, 2.10f, 2.0f}, SurfaceStyle::SlateWall);

    AddSolidBox({5.5f, 0.4f, -13.3f}, {0.6f, 0.8f, 0.6f}, SurfaceStyle::DarkStone);
    AddSolidBox({5.5f, 0.4f, -10.5f}, {0.6f, 0.8f, 0.6f}, SurfaceStyle::DarkStone);
    AddSolidBox({5.5f, 0.9f, -11.9f}, {0.6f, 0.2f, 3.4f}, SurfaceStyle::SlateStep);

    AddSolidBox({-8.8f, 0.3f, -12.0f}, {2.0f, 0.6f, 2.2f}, SurfaceStyle::SlateWall);
    AddSolidBox({-6.2f, 0.3f, -12.0f}, {2.0f, 0.6f, 2.2f}, SurfaceStyle::SlateWall);

    AddSolidBox({-9.5f, 0.6f, 7.5f}, {2.0f, 1.2f, 2.0f}, SurfaceStyle::SlateWall);
}

void TraversalEnvironment::BuildDecorations()
{
    AddStoneLantern({-8.5f, 0.0f, 7.0f}, 1.0f);
    AddStoneLantern({7.0f, 0.0f, 8.0f}, 0.9f);

    const float stairRise = math::Max(config_.stairRise, 0.05f);
    const int stairCount = math::Clamp(config_.stairCount, 2, 32);
    const float stairRun = math::Max(config_.stairRun, 0.10f);
    const float terraceHeight = stairRise * static_cast<float>(stairCount);
    const float terraceZ = config_.stairStartZ - stairRun * static_cast<float>(stairCount)
        - math::Max(config_.terraceSize, 3.0f) * 0.5f;
    AddStoneLantern({config_.stairCenterX - 2.0f, terraceHeight, terraceZ + 2.0f}, 0.85f);

    const float rampPlatformZ = config_.rampStartZ - math::Max(config_.rampRun, 1.0f)
        - math::Max(config_.rampPlatformSize, 2.0f) * 0.5f;
    AddStoneLantern({config_.rampCenterX + 1.6f, math::Max(config_.rampRise, 0.2f), rampPlatformZ + 1.2f}, 0.8f);

    AddBanner({-15.0f, 0.0f, -14.5f}, 3.4f, 0.3f);
    AddBanner({15.0f, 0.0f, 2.0f}, 3.0f, -0.4f);

    const float h = config_.courtyardHalfExtent;
    for (int i = 0; i < 12; ++i) {
        const std::uint32_t seed = 0x9001u + static_cast<std::uint32_t>(i) * 31u;
        const float angle = Hash01(seed) * math::kTwoPi;
        const float ring = h - 1.2f - Hash01(seed + 1u) * 1.8f;
        AddVisual({std::cos(angle) * ring, 0.014f, std::sin(angle) * ring},
                  {0.9f + Hash01(seed + 2u) * 2.0f, 0.016f, 0.45f + Hash01(seed + 3u) * 0.9f},
                  SurfaceStyle::Moss,
                  {0.0f, angle, 0.0f});
    }

    AddVisual({-3.0f, 0.014f, 2.0f}, {2.6f, 0.014f, 1.2f}, SurfaceStyle::Water, {0.0f, 0.4f, 0.0f});
    AddVisual({8.0f, 0.014f, -1.0f}, {1.7f, 0.014f, 0.9f}, SurfaceStyle::Water, {0.0f, -0.3f, 0.0f});
    AddVisual({-7.0f, 0.014f, -8.0f}, {2.1f, 0.014f, 1.0f}, SurfaceStyle::Water, {0.0f, 0.9f, 0.0f});

    AddVisual({2.0f, 0.18f, 3.0f}, {1.8f, 0.30f, 0.7f}, SurfaceStyle::DarkStone, {0.0f, 0.5f, -0.2f});
    AddCollider({2.0f, 0.15f, 3.0f}, {1.6f, 0.30f, 0.8f});
    AddVisual({-6.0f, 0.14f, 4.0f}, {1.4f, 0.24f, 0.6f}, SurfaceStyle::SlateWall, {0.0f, -0.7f, 0.16f});
    AddCollider({-6.0f, 0.12f, 4.0f}, {1.3f, 0.24f, 0.7f});

    // Distant silhouettes beyond the courtyard walls add depth through the
    // same exponential fog treatment used by the playable geometry.
    const float distantZ = -h - 8.0f;
    AddVisual({9.0f, 3.8f, distantZ}, {7.0f, 4.2f, 4.0f}, SurfaceStyle::DistantStone);
    AddVisual({9.0f, 6.2f, distantZ}, {8.5f, 0.6f, 5.2f}, SurfaceStyle::DistantStone);
    AddVisual({9.0f, 7.2f, distantZ}, {5.0f, 2.0f, 3.0f}, SurfaceStyle::DistantStone);
    AddVisual({9.0f, 8.5f, distantZ}, {6.5f, 0.5f, 4.2f}, SurfaceStyle::DistantStone);
    AddVisual({9.0f, 9.2f, distantZ}, {0.4f, 1.2f, 0.4f}, SurfaceStyle::DistantStone);

    AddVisual({-13.0f, 2.4f, -h - 11.0f}, {5.0f, 3.0f, 3.5f}, SurfaceStyle::DistantStone);
    AddVisual({-13.0f, 4.3f, -h - 11.0f}, {6.0f, 0.5f, 4.0f}, SurfaceStyle::DistantStone);
    AddVisual({-13.0f, 5.1f, -h - 11.0f}, {3.2f, 1.4f, 2.5f}, SurfaceStyle::DistantStone);
}
