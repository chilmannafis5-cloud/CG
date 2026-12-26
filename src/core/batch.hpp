#pragma once
// Batched 2D vector painter built on raylib's rlgl immediate layer.
// One rlBegin/rlEnd pair per pass keeps thousands of terrain tiles, trees and
// glow shapes in a handful of GPU draw calls (important on integrated GPUs).

#include <initializer_list>

#include "core/math.hpp"

namespace re {

class Painter {
public:
    void begin();
    void end();

    void vertex(V2 p, Color c);
    void triangle(V2 a, V2 b, V2 c, Color col);
    void triangleGradient(V2 a, V2 b, V2 c, Color ca, Color cb, Color cc);
    void quad(V2 a, V2 b, V2 c, V2 d, Color col);
    void quadGradient(V2 a, V2 b, V2 c, V2 d, Color ca, Color cb, Color cc, Color cd);
    void rect(float x, float y, float w, float h, Color col);

    void line(V2 a, V2 b, float thick, Color col, bool roundCaps = false);
    void polyline(const V2* pts, int count, float thick, Color col, bool closed = false,
                  bool roundJoins = false);
    void polyline(std::initializer_list<V2> pts, float thick, Color col, bool closed = false,
                  bool roundJoins = false);
    void strip(const V2* pts, const float* widths, int count, Color col, bool closed = false);

    void circle(V2 c, float r, Color col, int segments = 20);
    void ellipse(V2 c, float rx, float ry, Color col, int segments = 24);
    void ring(V2 c, float r0, float r1, float a0, float a1, Color col, int segments = 32);
    void arc(V2 c, float radius, float a0, float a1, float thick, Color col, int segments = 24);

    // Convenience: convex/star polygon filled as a fan around its centroid.
    void polygon(const V2* pts, int count, Color col);
    void polygon(std::initializer_list<V2> pts, Color col);
    void polygonGradient(const V2* pts, int count, V2 center, Color centerCol, Color edgeCol);
    void polygonGradient(std::initializer_list<V2> pts, V2 center, Color centerCol, Color edgeCol);
    // Soft layered halo (radial falloff). Used sparingly; no post-processing.
    void glow(V2 c, float radius, Color col, int layers = 4);

private:
    // UV of the opaque white texel inside raylib's shape texture. raylib 6.2's
    // default 2D shader multiplies vertex colour by the sampled texel, so every
    // vertex must sample that white pixel (texture 0 alone renders nothing).
    float whiteU_ = 0.0f;
    float whiteV_ = 0.0f;
};

}  // namespace re
