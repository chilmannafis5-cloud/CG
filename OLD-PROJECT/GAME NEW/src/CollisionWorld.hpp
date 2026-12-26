#pragma once

#include <array>
#include <cstddef>

#include "raylib.h"

// Result of a vertical move against the static world. The returned position is
// the closest non-penetrating position found; velocity changes belong to the
// caller.
struct VerticalMoveResult {
    Vector3 position{};
    bool collided = false;
};

// Result of sweeping a capsule (a segment with radius) against the static
// boxes. fraction is the earliest contact in [0,1] along the sweep; point is
// the closest box point at contact. When nothing was hit, hit is false and
// fraction is 1.
struct CapsuleSweepHit {
    bool hit = false;
    float fraction = 1.0f;
    Vector3 point{};
};

// Static, immutable-in-practice collision storage for the traversal courtyard.
// It owns axis-aligned boxes only. Gameplay systems query it; they never mutate
// another system's transform through it.
class CollisionWorld {
public:
    static constexpr std::size_t kMaxColliders = 512;

    bool AddBox(Vector3 center, Vector3 size);
    void Clear();

    std::size_t Count() const;
    const BoundingBox& BoundsAt(std::size_t index) const;

    bool CylinderOverlaps(Vector3 feet, float radius, float height) const;

    // Finds the highest walkable top below fromY. Used for step-up probes,
    // ground snapping, and presentation-only contact shadows.
    bool TryGetGroundHeight(float x,
                            float z,
                            float radius,
                            float fromY,
                            float maxDistance,
                            float& outHeight) const;

    // Moves a vertical cylinder by deltaY and resolves against box tops and
    // ceilings. Horizontal collision is intentionally handled by the caller so
    // that step-up remains a gameplay policy.
    VerticalMoveResult MoveVertical(Vector3 feet,
                                    float radius,
                                    float height,
                                    float deltaY) const;

    // Swept sphere approximation against expanded boxes. Returns maxDistance
    // when nothing was hit. The camera uses this for spring-arm push-in.
    float Raycast(Vector3 origin,
                  Vector3 direction,
                  float maxDistance,
                  float radius = 0.0f) const;

    // Sweeps a capsule from one segment to another against the boxes. Used by
    // the combat sandbox for full weapon-shape hit detection instead of a
    // single swept sphere at the tip. Substepped, then bisected: deterministic.
    CapsuleSweepHit SweepCapsule(Vector3 fromA,
                                Vector3 fromB,
                                Vector3 toA,
                                Vector3 toB,
                                float radius) const;

private:
    std::array<BoundingBox, kMaxColliders> boxes_{};
    std::size_t count_ = 0;
};
