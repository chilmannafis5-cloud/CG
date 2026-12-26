#pragma once

#include <cmath>

#include "MathSmoothing.hpp"
#include "raylib.h"
#include "raymath.h"

// Documented rotation helpers for raylib's row-vector matrix convention.
//
// Verified numerically (see CHANGELOG v0.11.0):
//   MatrixRotateXYZ(e) == Rz * Ry * Rx
//   Q(QuaternionMultiply(a, b)) == MatrixMultiply(Q(b), Q(a))
// Therefore the Euler XYZ equivalent of MatrixRotateXYZ is qx * qy * qz, and a
// child's world rotation composes as q_world = q_parent * q_local.
// raylib's QuaternionFromEuler/QuaternionToEuler use a different internal
// order and must not be mixed with Euler values authored for MatrixRotateXYZ.
namespace math {

inline Quaternion QuatFromEulerXYZ(Vector3 euler)
{
    const Quaternion qx = QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, euler.x);
    const Quaternion qy = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, euler.y);
    const Quaternion qz = QuaternionFromAxisAngle({0.0f, 0.0f, 1.0f}, euler.z);
    return QuaternionMultiply(QuaternionMultiply(qx, qy), qz);
}

// Inverse of QuatFromEulerXYZ. For R = Rz*Ry*Rx (row-vector):
// pitch = atan2(-m9, m10), yaw = asin(m8), roll = atan2(-m4, m0).
inline Vector3 EulerXYZFromQuat(Quaternion q)
{
    const Matrix m = QuaternionToMatrix(q);
    return {std::atan2(-m.m9, m.m10),
            std::asin(Clamp(m.m8, -1.0f, 1.0f)),
            std::atan2(-m.m4, m.m0)};
}

// Rotation angle of q in radians, in [0, pi].
inline float QuatAngle(Quaternion q)
{
    return 2.0f * std::acos(Clamp(std::fabs(q.w), 0.0f, 1.0f));
}

// Relative rotation of a child in its parent's frame:
// q_relative = inverse(q_parent) * q_child.
inline Quaternion QuatRelative(Quaternion parent, Quaternion child)
{
    return QuaternionMultiply(QuaternionInvert(parent), child);
}

} // namespace math
