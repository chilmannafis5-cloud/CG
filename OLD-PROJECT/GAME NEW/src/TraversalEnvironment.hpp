#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "CollisionWorld.hpp"
#include "raylib.h"

// Presentation-neutral surface classification. The renderer owns the actual
// palette so environment layout never depends on raylib colors.
enum class SurfaceStyle : std::uint8_t {
    SlateFloor,
    SlateStep,
    SlateWall,
    DarkStone,
    PaleStone,
    Moss,
    Timber,
    Banner,
    LanternGlow,
    StoneStain,
    Water,
    DistantStone
};

struct VisualBox {
    Vector3 center{};
    Vector3 size{1.0f, 1.0f, 1.0f};
    Vector3 rotation{};
    SurfaceStyle style = SurfaceStyle::SlateWall;
};

// Layout knobs for the traversal courtyard. Changing these values reshapes the
// test space without touching player or camera code.
struct TraversalEnvironmentConfig {
    float courtyardHalfExtent = 18.0f;
    float floorThickness = 1.0f;
    float floorTileSize = 2.4f;

    float perimeterWallHeight = 2.8f;
    float perimeterWallThickness = 0.65f;
    float perimeterSegmentLength = 4.5f;

    float rampCenterX = -12.0f;
    float rampStartZ = 5.0f;
    float rampWidth = 3.2f;
    float rampRun = 7.0f;
    float rampRise = 1.6f;
    int rampCollisionSteps = 18;
    float rampPlatformSize = 6.0f;

    float stairCenterX = 11.5f;
    float stairStartZ = 4.0f;
    float stairWidth = 3.6f;
    float stairRise = 0.2f;
    float stairRun = 0.45f;
    int stairCount = 12;
    float terraceSize = 7.0f;

    float narrowPassageX = -5.5f;
    float narrowPassageStartZ = 1.5f;
    float narrowPassageLength = 8.5f;
    float narrowPassageWidth = 1.8f;
    float narrowPassageWallHeight = 2.8f;
    float narrowPassageWallThickness = 0.8f;

    Vector3 spawnPosition{0.0f, 0.08f, 8.0f};
    float spawnYaw = 0.0f;
};

// Owns the immutable traversal layout: collision geometry plus the descriptive
// visual boxes consumed by SceneRenderer. It has no player, camera, or renderer
// state and performs no per-frame work.
class TraversalEnvironment {
public:
    static constexpr std::size_t kMaxVisuals = 768;

    explicit TraversalEnvironment(const TraversalEnvironmentConfig& config = TraversalEnvironmentConfig{});

    const CollisionWorld& Collision() const;
    const TraversalEnvironmentConfig& Config() const;
    Vector3 SpawnPosition() const;
    float SpawnYaw() const;

    std::size_t VisualCount() const;
    const VisualBox* VisualData() const;

private:
    void BuildGround();
    void BuildPerimeter();
    void BuildWestRamp();
    void BuildEastStairs();
    void BuildNarrowPassage();
    void BuildCameraTestObstacles();
    void BuildTraversalProps();
    void BuildDecorations();

    void AddCollider(Vector3 center, Vector3 size);
    void AddVisual(Vector3 center, Vector3 size, SurfaceStyle style, Vector3 rotation = {0.0f, 0.0f, 0.0f});
    void AddSolidBox(Vector3 center, Vector3 size, SurfaceStyle style);
    void AddStoneLantern(Vector3 basePosition, float scale);
    void AddBanner(Vector3 basePosition, float height, float yaw);

    TraversalEnvironmentConfig config_{};
    CollisionWorld collision_{};
    std::array<VisualBox, kMaxVisuals> visuals_{};
    std::size_t visualCount_ = 0;
};
