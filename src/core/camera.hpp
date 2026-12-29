#pragma once
// Isometric 2.5D camera: an orthographic 2:1 diamond projection of the world
// ground plane (X east, Z south) with height Y drawn straight up.
//
// The world is infinite, so the camera is the floating origin: positions are
// converted to double-precision camera-relative offsets before projection.
// Two behaviors share this one projection:
//   * Locked (ARPG): the camera chases Fang Yuan with damped smoothing.
//   * RTS (free):    the camera pans independently and zooms out.

#include "core/math.hpp"

namespace re {

struct IsoCamera {
    static constexpr float ISO_X = 0.86602540378f;  // cos(30 deg)
    static constexpr float ISO_Y = 0.5f;            // 2:1 diamond
    static constexpr float BASE_SCALE = 30.0f;      // pixels per world unit at zoom 1

    // Current (smoothed) and target camera center in world ground coordinates.
    double x = 0.0;
    double z = 0.0;
    double targetX = 0.0;
    double targetZ = 0.0;
    float zoom = 1.25f;
    float targetZoom = 1.25f;
    // View rotation around the camera center (radians). Smoothed like the rest.
    float yaw = 0.0f;
    float targetYaw = 0.0f;
    // Ground height the camera is framed around (the player's terrace).
    float focusY = 0.0f;
    float targetFocusY = 0.0f;

    float viewW = 1280.0f;
    float viewH = 720.0f;

    // Small deterministic screen shake, in pixels.
    float shake = 0.0f;
    float shakeTime = 0.0f;
    V2 shakeOffset{0.0f, 0.0f};

    void setViewport(float w, float h) {
        viewW = w;
        viewH = h;
    }

    // NOTE: the zoom parameter must not be named `z` - it would shadow the
    // camera's z coordinate and the zoom argument would be lost.
    void snap(double cx, double cz, float zoomTarget, float zmin, float zmax) {
        x = targetX = cx;
        z = targetZ = cz;
        zoom = targetZoom = clampf(zoomTarget, zmin, zmax);
        shake = 0.0f;
        shakeOffset = {0.0f, 0.0f};
    }

    void lookAt(double cx, double cz) {
        targetX = cx;
        targetZ = cz;
    }

    void setZoom(float z, float zmin, float zmax) {
        targetZoom = clampf(z, zmin, zmax);
    }

    void rotate(float delta) { targetYaw += delta; }

    // Frame the camera around a ground height (e.g. the player's terrace).
    void focusHeight(float y) { targetFocusY = y; }
    void snapFocus(float y) { focusY = targetFocusY = y; }

    void addShake(float amount) {
        shake = std::min(shake + amount, 14.0f);
    }

    void update(float dt) {
        // Damped smoothing is evaluated on the fixed simulation step, so the
        // camera is deterministic and independent of frame rate.
        x = damp(x, targetX, 7.5, static_cast<double>(dt));
        z = damp(z, targetZ, 7.5, static_cast<double>(dt));
        zoom = damp(zoom, targetZoom, 7.0f, dt);
        yaw = dampAngle(yaw, targetYaw, 9.0f, dt);
        focusY = damp(focusY, targetFocusY, 6.0f, dt);
        shake = damp(shake, 0.0f, 9.0f, dt);
        if (shake < 0.02f) shake = 0.0f;
        shakeTime += dt;
        if (shake > 0.0f) {
            shakeOffset = {std::sin(shakeTime * 71.0f) * shake,
                           std::cos(shakeTime * 93.0f) * shake * 0.8f};
        } else {
            shakeOffset = {0.0f, 0.0f};
        }
    }

    float pxPerUnit() const { return BASE_SCALE * zoom; }

    // World offset -> camera-rotated ground offset.
    D2 toView(double wx, double wz) const {
        const double c = std::cos(static_cast<double>(yaw));
        const double s = std::sin(static_cast<double>(yaw));
        const double dx = wx - x;
        const double dz = wz - z;
        return {dx * c - dz * s, dx * s + dz * c};
    }

    // Camera-rotated ground offset -> world offset (inverse rotation).
    D2 fromView(double rx, double rz) const {
        const double c = std::cos(static_cast<double>(yaw));
        const double s = std::sin(static_cast<double>(yaw));
        return {rx * c + rz * s, -rx * s + rz * c};
    }

    // Project world ground (wx, wz) plus height wy to screen pixels.
    V2 project(double wx, double wz, double wy = 0.0) const {
        const D2 v = toView(wx, wz);
        const float s = pxPerUnit();
        return {
            viewW * 0.5f + static_cast<float>(v.x - v.z) * ISO_X * s + shakeOffset.x,
            viewH * 0.5f + static_cast<float>(v.x + v.z) * ISO_Y * s -
                (static_cast<float>(wy) - focusY) * s + shakeOffset.y,
        };
    }

    // Inverse projection for picking: screen pixels -> ground point at height wy.
    D2 groundAt(V2 screen, double wy = 0.0) const {
        const float s = pxPerUnit();
        const float dx = screen.x - viewW * 0.5f - shakeOffset.x;
        const float dy = screen.y - viewH * 0.5f - shakeOffset.y +
                         (static_cast<float>(wy) - focusY) * s;
        const float a = dx / (ISO_X * s);  // vx - vz
        const float b = dy / (ISO_Y * s);  // vx + vz
        const D2 v{(a + b) * 0.5f, (b - a) * 0.5f};
        const D2 d = fromView(v.x, v.z);
        return {x + d.x, z + d.z};
    }

    // Shake-free inverse projection for simulation input adapters: camera shake
    // is presentation-only and must never perturb aim or move orders.
    D2 groundAtStable(V2 screen, double wy = 0.0) const {
        const float s = pxPerUnit();
        const float dx = screen.x - viewW * 0.5f;
        const float dy = screen.y - viewH * 0.5f + (static_cast<float>(wy) - focusY) * s;
        const float a = dx / (ISO_X * s);  // vx - vz
        const float b = dy / (ISO_Y * s);  // vx + vz
        const D2 v{(a + b) * 0.5f, (b - a) * 0.5f};
        const D2 d = fromView(v.x, v.z);
        return {x + d.x, z + d.z};
    }

    // Half-size (in world units) of the world-axis-aligned square that covers
    // the viewport. Without rotation the visible region is a diamond with axis
    // vertices; rotating it can stretch its AABB by up to sqrt(2).
    float visibleHalfExtent() const {
        const float s = pxPerUnit();
        const float base =
            (viewW * 0.5f) / (2.0f * ISO_X * s) + (viewH * 0.5f) / (2.0f * ISO_Y * s) + 0.5f;
        const float rot = std::fabs(std::cos(yaw)) + std::fabs(std::sin(yaw));
        return base * rot;
    }

    // Convert screen pixels into a ground direction (+x right, +y up),
    // e.g. for WASD movement. Accounts for the view rotation.
    D2 screenDirToWorld(float right, float up) const {
        if (std::fabs(right) < 1e-5f && std::fabs(up) < 1e-5f) return {0.0, 0.0};
        const float a = right / ISO_X;
        const float b = -up / ISO_Y;
        const D2 base{(a + b) * 0.5f, (b - a) * 0.5f};
        const D2 d = fromView(base.x, base.z);
        return dnormalized(d, {0.0, 0.0});
    }
};

}  // namespace re
