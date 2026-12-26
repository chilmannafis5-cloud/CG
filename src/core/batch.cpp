#include "core/batch.hpp"

#include <cmath>

#include "rlgl.h"

namespace re {

void Painter::begin() {
    // Sample raylib's shape texture (its atlas contains a pure white texel) so
    // the stock 2D shader outputs the vertex colour unmodified. This mirrors
    // what raylib's own DrawRectangle/DrawPoly do internally and keeps our
    // triangle stream in the same rlgl batch as later raylib draw calls.
    const Texture2D shapes = GetShapesTexture();
    const Rectangle sr = GetShapesTextureRectangle();
    if (shapes.id != 0 && shapes.width > 0 && shapes.height > 0) {
        rlSetTexture(shapes.id);
        whiteU_ = sr.x / static_cast<float>(shapes.width);
        whiteV_ = sr.y / static_cast<float>(shapes.height);
    } else {
        whiteU_ = 0.0f;
        whiteV_ = 0.0f;
    }
    // raylib 6.2 enables back-face culling at init. Procedural vector geometry
    // is emitted with mixed winding (quads built from arbitrary point order),
    // so culling would silently drop valid shapes. Disable it for the pass and
    // restore the engine default afterwards.
    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);
    rlNormal3f(0.0f, 0.0f, 1.0f);
}

void Painter::end() {
    rlEnd();
    rlSetTexture(0);
    rlEnableBackfaceCulling();
}

void Painter::vertex(V2 p, Color c) {
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlTexCoord2f(whiteU_, whiteV_);
    rlVertex2f(p.x, p.y);
}

void Painter::triangle(V2 a, V2 b, V2 c, Color col) {
    vertex(a, col);
    vertex(b, col);
    vertex(c, col);
}

void Painter::triangleGradient(V2 a, V2 b, V2 c, Color ca, Color cb, Color cc) {
    vertex(a, ca);
    vertex(b, cb);
    vertex(c, cc);
}

void Painter::quad(V2 a, V2 b, V2 c, V2 d, Color col) {
    triangle(a, b, c, col);
    triangle(a, c, d, col);
}

void Painter::quadGradient(V2 a, V2 b, V2 c, V2 d, Color ca, Color cb, Color cc, Color cd) {
    triangleGradient(a, b, c, ca, cb, cc);
    triangleGradient(a, c, d, ca, cc, cd);
}

void Painter::rect(float x, float y, float w, float h, Color col) {
    quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, col);
}

void Painter::line(V2 a, V2 b, float thick, Color col, bool roundCaps) {
    const V2 d = b - a;
    const float len = length(d);
    if (len < 1e-4f || thick <= 0.0f) return;
    const V2 n = perp(d / len) * (thick * 0.5f);
    quad(a - n, b - n, b + n, a + n, col);
    if (roundCaps) {
        circle(a, thick * 0.5f, col, 10);
        circle(b, thick * 0.5f, col, 10);
    }
}

void Painter::polyline(const V2* pts, int count, float thick, Color col, bool closed,
                       bool roundJoins) {
    if (!pts || count < 2) return;
    for (int i = 0; i + 1 < count; ++i) {
        line(pts[i], pts[i + 1], thick, col, roundJoins);
    }
    if (closed) {
        line(pts[count - 1], pts[0], thick, col, roundJoins);
    }
}

void Painter::polyline(std::initializer_list<V2> pts, float thick, Color col, bool closed,
                       bool roundJoins) {
    polyline(pts.begin(), static_cast<int>(pts.size()), thick, col, closed, roundJoins);
}

void Painter::strip(const V2* pts, const float* widths, int count, Color col, bool closed) {
    if (!pts || !widths || count < 2) return;
    const int segs = closed ? count : count - 1;
    for (int i = 0; i < segs; ++i) {
        const int j = (i + 1) % count;
        V2 a = pts[i];
        V2 b = pts[j];
        const V2 d = b - a;
        const float len = length(d);
        if (len < 1e-4f) continue;
        const V2 n = perp(d / len);
        const V2 a0 = a - n * (widths[i] * 0.5f);
        const V2 a1 = a + n * (widths[i] * 0.5f);
        const V2 b0 = b - n * (widths[j] * 0.5f);
        const V2 b1 = b + n * (widths[j] * 0.5f);
        quad(a0, b0, b1, a1, col);
    }
}

void Painter::circle(V2 c, float r, Color col, int segments) {
    if (r <= 0.0f || col.a == 0) return;
    // Adaptive tessellation: a circle covers ~r pixels, so more segments are
    // only needed as the camera zooms in. Keeps close-ups smooth and cheap.
    segments = std::max(segments, std::min(72, static_cast<int>(r * 1.15f)));
    segments = std::max(3, segments);
    for (int i = 0; i < segments; ++i) {
        const float a0 = TAU * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = TAU * static_cast<float>(i + 1) / static_cast<float>(segments);
        triangleGradient(c, c + fromAngle(a0) * r, c + fromAngle(a1) * r, col, col, col);
    }
}

void Painter::ellipse(V2 c, float rx, float ry, Color col, int segments) {
    if (rx <= 0.0f || ry <= 0.0f || col.a == 0) return;
    segments = std::max(segments, std::min(72, static_cast<int>(std::max(rx, ry) * 1.15f)));
    segments = std::max(6, segments);
    for (int i = 0; i < segments; ++i) {
        const float a0 = TAU * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = TAU * static_cast<float>(i + 1) / static_cast<float>(segments);
        const V2 p0 = {c.x + std::cos(a0) * rx, c.y + std::sin(a0) * ry};
        const V2 p1 = {c.x + std::cos(a1) * rx, c.y + std::sin(a1) * ry};
        triangle(c, p0, p1, col);
    }
}

void Painter::ring(V2 c, float r0, float r1, float a0, float a1, Color col, int segments) {
    if (r1 <= r0 || a1 <= a0) return;
    segments = std::max(segments, std::min(72, static_cast<int>(r1 * 1.15f)));
    segments = std::max(2, segments);
    for (int i = 0; i < segments; ++i) {
        const float t0 = a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(segments);
        const float t1 = a0 + (a1 - a0) * static_cast<float>(i + 1) / static_cast<float>(segments);
        const V2 d0 = fromAngle(t0);
        const V2 d1 = fromAngle(t1);
        quad(c + d0 * r0, c + d1 * r0, c + d1 * r1, c + d0 * r1, col);
    }
}

void Painter::arc(V2 c, float radius, float a0, float a1, float thick, Color col, int segments) {
    if (a1 <= a0 || radius <= 0.0f) return;
    segments = std::max(segments, std::min(72, static_cast<int>(radius * 1.15f)));
    segments = std::max(2, segments);
    for (int i = 0; i < segments; ++i) {
        const float t0 = a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(segments);
        const float t1 = a0 + (a1 - a0) * static_cast<float>(i + 1) / static_cast<float>(segments);
        const V2 d0 = fromAngle(t0);
        const V2 d1 = fromAngle(t1);
        const float w0 = thick * 0.5f / std::max(radius, 1.0f);
        const float w1 = thick * 0.5f / std::max(radius, 1.0f);
        // Slight angular overlap hides seams between segments.
        quad(c + fromAngle(t0 - w0) * (radius - thick * 0.5f),
             c + fromAngle(t1 + w1) * (radius - thick * 0.5f),
             c + fromAngle(t1 + w1) * (radius + thick * 0.5f),
             c + fromAngle(t0 - w0) * (radius + thick * 0.5f), col);
    }
}

void Painter::polygon(const V2* pts, int count, Color col) {
    if (!pts || count < 3) return;
    V2 c{0.0f, 0.0f};
    for (int i = 0; i < count; ++i) c += pts[i];
    c = c / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        triangle(c, pts[i], pts[(i + 1) % count], col);
    }
}

void Painter::polygon(std::initializer_list<V2> pts, Color col) {
    polygon(pts.begin(), static_cast<int>(pts.size()), col);
}

void Painter::polygonGradient(const V2* pts, int count, V2 center, Color centerCol, Color edgeCol) {
    if (!pts || count < 3) return;
    for (int i = 0; i < count; ++i) {
        triangleGradient(center, pts[i], pts[(i + 1) % count], centerCol, edgeCol, edgeCol);
    }
}

void Painter::polygonGradient(std::initializer_list<V2> pts, V2 center, Color centerCol, Color edgeCol) {
    polygonGradient(pts.begin(), static_cast<int>(pts.size()), center, centerCol, edgeCol);
}

void Painter::glow(V2 c, float radius, Color col, int layers) {
    layers = std::max(1, layers);
    for (int i = 0; i < layers; ++i) {
        const float t = static_cast<float>(i + 1) / static_cast<float>(layers);
        const float r = radius * t;
        const float a = (1.0f - t) * 0.55f + 0.05f;
        circle(c, r, fade(col, a), 22);
    }
}

}  // namespace re
