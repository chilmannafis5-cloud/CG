#include "CollisionWorld.hpp"

#include <cmath>
#include <limits>

#include "raymath.h"

namespace {

constexpr float kSkin = 1.0e-4f;

bool CircleOverlapsBoxXZ(float x, float z, float radius, const BoundingBox& box)
{
    const float closestX = x < box.min.x ? box.min.x : (x > box.max.x ? box.max.x : x);
    const float closestZ = z < box.min.z ? box.min.z : (z > box.max.z ? box.max.z : z);
    const float dx = x - closestX;
    const float dz = z - closestZ;
    return (dx * dx + dz * dz) < (radius * radius);
}

bool ClipSlab(float origin, float direction, float slabMin, float slabMax, float& tEnter, float& tExit)
{
    if (std::fabs(direction) < 1.0e-6f) {
        return origin >= slabMin && origin <= slabMax;
    }

    float t1 = (slabMin - origin) / direction;
    float t2 = (slabMax - origin) / direction;
    if (t1 > t2) {
        const float temporary = t1;
        t1 = t2;
        t2 = temporary;
    }

    if (t1 > tEnter) {
        tEnter = t1;
    }
    if (t2 < tExit) {
        tExit = t2;
    }
    return tEnter <= tExit;
}

Vector3 ClampToBox(Vector3 point, const BoundingBox& box)
{
    return {point.x < box.min.x ? box.min.x : (point.x > box.max.x ? box.max.x : point.x),
            point.y < box.min.y ? box.min.y : (point.y > box.max.y ? box.max.y : point.y),
            point.z < box.min.z ? box.min.z : (point.z > box.max.z ? box.max.z : point.z)};
}

Vector3 ClosestPointOnSegment(Vector3 a, Vector3 b, Vector3 point)
{
    const Vector3 ab = Vector3Subtract(b, a);
    const float lengthSq = Vector3LengthSqr(ab);
    float t = 0.0f;
    if (lengthSq > 1.0e-12f) {
        t = Vector3DotProduct(Vector3Subtract(point, a), ab) / lengthSq;
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    }
    return Vector3Add(a, Vector3Scale(ab, t));
}

// Alternating projections between a segment and a box (both convex) converge
// to the closest pair. Eight iterations is well inside visual tolerance and
// keeps the sweep allocation-free.
float SegmentBoxDistance(Vector3 a, Vector3 b, const BoundingBox& box, Vector3& closestBox)
{
    Vector3 guess = Vector3Scale(Vector3Add(a, b), 0.5f);
    for (int i = 0; i < 8; ++i) {
        const Vector3 onBox = ClampToBox(guess, box);
        const Vector3 onSegment = ClosestPointOnSegment(a, b, onBox);
        if (Vector3LengthSqr(Vector3Subtract(onSegment, guess)) < 1.0e-12f) {
            guess = onSegment;
            break;
        }
        guess = onSegment;
    }
    closestBox = ClampToBox(guess, box);
    return Vector3Distance(guess, closestBox);
}

} // namespace

bool CollisionWorld::AddBox(Vector3 center, Vector3 size)
{
    if (count_ >= boxes_.size() || size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f) {
        return false;
    }

    BoundingBox& box = boxes_[count_];
    box.min = {center.x - size.x * 0.5f, center.y - size.y * 0.5f, center.z - size.z * 0.5f};
    box.max = {center.x + size.x * 0.5f, center.y + size.y * 0.5f, center.z + size.z * 0.5f};
    ++count_;
    return true;
}

void CollisionWorld::Clear()
{
    count_ = 0;
}

std::size_t CollisionWorld::Count() const
{
    return count_;
}

const BoundingBox& CollisionWorld::BoundsAt(std::size_t index) const
{
    return boxes_[index];
}

bool CollisionWorld::CylinderOverlaps(Vector3 feet, float radius, float height) const
{
    const float top = feet.y + height;
    for (std::size_t i = 0; i < count_; ++i) {
        const BoundingBox& box = boxes_[i];
        if (top <= box.min.y + kSkin || feet.y >= box.max.y - kSkin) {
            continue;
        }
        if (CircleOverlapsBoxXZ(feet.x, feet.z, radius, box)) {
            return true;
        }
    }
    return false;
}

bool CollisionWorld::TryGetGroundHeight(float x,
                                        float z,
                                        float radius,
                                        float fromY,
                                        float maxDistance,
                                        float& outHeight) const
{
    if (maxDistance < 0.0f) {
        return false;
    }

    const float lowestY = fromY - maxDistance;
    float best = -std::numeric_limits<float>::infinity();
    bool found = false;

    for (std::size_t i = 0; i < count_; ++i) {
        const BoundingBox& box = boxes_[i];
        if (box.max.y > fromY + kSkin || box.max.y < lowestY) {
            continue;
        }
        if (!CircleOverlapsBoxXZ(x, z, radius, box)) {
            continue;
        }
        if (box.max.y > best) {
            best = box.max.y;
            found = true;
        }
    }

    if (found) {
        outHeight = best;
    }
    return found;
}

VerticalMoveResult CollisionWorld::MoveVertical(Vector3 feet,
                                                 float radius,
                                                 float height,
                                                 float deltaY) const
{
    VerticalMoveResult result{};
    result.position = feet;
    if (std::fabs(deltaY) < 1.0e-6f) {
        return result;
    }

    constexpr float kSubstep = 0.05f;
    constexpr int kMaxSubsteps = 16;
    const int requested = static_cast<int>(std::ceil(std::fabs(deltaY) / kSubstep));
    const int substeps = requested < 1 ? 1 : (requested > kMaxSubsteps ? kMaxSubsteps : requested);
    const float stepDelta = deltaY / static_cast<float>(substeps);

    for (int step = 0; step < substeps; ++step) {
        Vector3 candidate = result.position;
        candidate.y += stepDelta;

        if (!CylinderOverlaps(candidate, radius, height)) {
            result.position = candidate;
            continue;
        }

        result.collided = true;
        if (stepDelta < 0.0f) {
            const float previousFeet = result.position.y;
            float landingHeight = -std::numeric_limits<float>::infinity();
            for (std::size_t i = 0; i < count_; ++i) {
                const BoundingBox& box = boxes_[i];
                if (box.max.y > previousFeet + kSkin) {
                    continue;
                }
                if (CircleOverlapsBoxXZ(candidate.x, candidate.z, radius, box) && box.max.y > landingHeight) {
                    landingHeight = box.max.y;
                }
            }
            if (landingHeight > -std::numeric_limits<float>::infinity()) {
                result.position.y = landingHeight;
            }
        } else {
            const float previousTop = result.position.y + height;
            float ceilingHeight = std::numeric_limits<float>::infinity();
            for (std::size_t i = 0; i < count_; ++i) {
                const BoundingBox& box = boxes_[i];
                if (box.min.y < previousTop - kSkin) {
                    continue;
                }
                if (CircleOverlapsBoxXZ(candidate.x, candidate.z, radius, box) && box.min.y < ceilingHeight) {
                    ceilingHeight = box.min.y;
                }
            }
            if (ceilingHeight < std::numeric_limits<float>::infinity()) {
                result.position.y = ceilingHeight - height;
            }
        }
        break;
    }

    return result;
}

float CollisionWorld::Raycast(Vector3 origin,
                              Vector3 direction,
                              float maxDistance,
                              float radius) const
{    if (maxDistance <= 0.0f) {
        return maxDistance;
    }

    const float directionLengthSq = Vector3LengthSqr(direction);
    if (!std::isfinite(directionLengthSq) || directionLengthSq < 1.0e-12f) {
        return maxDistance;
    }

    const Vector3 rayDirection = Vector3Scale(direction, 1.0f / std::sqrt(directionLengthSq));
    float closestHit = maxDistance;

    for (std::size_t i = 0; i < count_; ++i) {
        const BoundingBox& box = boxes_[i];
        const BoundingBox expanded{
            {box.min.x - radius, box.min.y - radius, box.min.z - radius},
            {box.max.x + radius, box.max.y + radius, box.max.z + radius}};

        float tEnter = 0.0f;
        float tExit = maxDistance;
        if (!ClipSlab(origin.x, rayDirection.x, expanded.min.x, expanded.max.x, tEnter, tExit)
            || !ClipSlab(origin.y, rayDirection.y, expanded.min.y, expanded.max.y, tEnter, tExit)
            || !ClipSlab(origin.z, rayDirection.z, expanded.min.z, expanded.max.z, tEnter, tExit)) {
            continue;
        }
        if (tExit < 0.0f || tEnter > maxDistance) {
            continue;
        }

        const float hit = tEnter > 0.0f ? tEnter : 0.0f;
        if (hit < closestHit) {
            closestHit = hit;
        }
    }

    return closestHit;
}

CapsuleSweepHit CollisionWorld::SweepCapsule(Vector3 fromA,
                                            Vector3 fromB,
                                            Vector3 toA,
                                            Vector3 toB,
                                            float radius) const
{
    CapsuleSweepHit result;
    if (count_ == 0 || radius < 0.0f) {
        return result;
    }

    constexpr int kSweepSteps = 16;
    constexpr int kRefineSteps = 8;

    auto distanceAt = [&](float t, Vector3& point) {
        const Vector3 a = Vector3Lerp(fromA, toA, t);
        const Vector3 b = Vector3Lerp(fromB, toB, t);
        float best = std::numeric_limits<float>::max();
        Vector3 bestPoint{};
        for (std::size_t i = 0; i < count_; ++i) {
            Vector3 boxPoint{};
            const float distance = SegmentBoxDistance(a, b, boxes_[i], boxPoint);
            if (distance < best) {
                best = distance;
                bestPoint = boxPoint;
            }
        }
        point = bestPoint;
        return best;
    };

    float previousT = 0.0f;
    for (int i = 0; i <= kSweepSteps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSweepSteps);
        Vector3 point{};
        if (distanceAt(t, point) > radius) {
            previousT = t;
            continue;
        }

        // First substep inside the radius: bisect for the earliest contact.
        float low = previousT;
        float high = t;
        for (int refine = 0; refine < kRefineSteps; ++refine) {
            const float middle = (low + high) * 0.5f;
            Vector3 middlePoint{};
            if (distanceAt(middle, middlePoint) <= radius) {
                high = middle;
            } else {
                low = middle;
            }
        }
        result.hit = true;
        result.fraction = high;
        Vector3 contact{};
        distanceAt(high, contact);
        result.point = contact;
        return result;
    }

    return result;
}
