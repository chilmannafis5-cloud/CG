#pragma once
// Reverend Engine - small, dependency-free math toolbox.
// Everything in the game is built from these few ideas:
//   * cubic Bezier curves are four points and a t in [0,1]
//   * easing shapes time so motion starts gently and settles softly
//   * integer hashes + value noise make the infinite world deterministic

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "raylib.h"

// raylib defines PI / DEG2RAD / RAD2DEG as macros; replace them with typed
// constants in namespace re so they never collide with our own names.
#ifdef PI
#undef PI
#endif
#ifdef DEG2RAD
#undef DEG2RAD
#endif
#ifdef RAD2DEG
#undef RAD2DEG
#endif

namespace re {

constexpr float PI = 3.14159265358979323846f;
constexpr float TAU = 6.28318530717958647692f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;

// --- float 2D vector (screen pixels, local offsets, ground-plane vectors) ---
struct V2 {
    float x = 0.0f;
    float y = 0.0f;
};

inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
inline V2 operator-(V2 a) { return {-a.x, -a.y}; }
inline V2 operator*(V2 a, float s) { return {a.x * s, a.y * s}; }
inline V2 operator*(float s, V2 a) { return {a.x * s, a.y * s}; }
inline V2 operator/(V2 a, float s) { return {a.x / s, a.y / s}; }
inline V2& operator+=(V2& a, V2 b) { a.x += b.x; a.y += b.y; return a; }
inline V2& operator-=(V2& a, V2 b) { a.x -= b.x; a.y -= b.y; return a; }
inline V2& operator*=(V2& a, float s) { a.x *= s; a.y *= s; return a; }

inline float dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
inline float cross(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }
inline float lengthSq(V2 a) { return a.x * a.x + a.y * a.y; }
inline float length(V2 a) { return std::sqrt(lengthSq(a)); }
inline float distance(V2 a, V2 b) { return length(b - a); }
inline V2 lerp(V2 a, V2 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
inline V2 normalized(V2 v, V2 fallback = {1.0f, 0.0f}) {
    const float len = length(v);
    return len > 1e-6f ? v / len : fallback;
}
inline V2 perp(V2 v) { return {-v.y, v.x}; }
inline V2 fromAngle(float radians) { return {std::cos(radians), std::sin(radians)}; }
inline V2 rotate(V2 v, float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
inline float angleOf(V2 v) { return std::atan2(v.y, v.x); }
inline float angleDelta(float from, float to) {
    float d = std::fmod(to - from + PI, TAU);
    if (d < 0.0f) d += TAU;
    return d - PI;
}

// --- double 2D vector (world ground coordinates: X east, Z south) ---
// World positions are kept in double precision so the procedural canvas can
// grow to huge coordinates without visible jitter (floating-origin friendly).
struct D2 {
    double x = 0.0;
    double z = 0.0;
};

inline D2 operator+(D2 a, D2 b) { return {a.x + b.x, a.z + b.z}; }
inline D2 operator-(D2 a, D2 b) { return {a.x - b.x, a.z - b.z}; }
inline D2 operator*(D2 a, double s) { return {a.x * s, a.z * s}; }
inline D2 operator*(double s, D2 a) { return {a.x * s, a.z * s}; }
inline D2& operator+=(D2& a, D2 b) { a.x += b.x; a.z += b.z; return a; }
inline D2& operator-=(D2& a, D2 b) { a.x -= b.x; a.z -= b.z; return a; }

inline float dlen(D2 a) { return static_cast<float>(std::sqrt(a.x * a.x + a.z * a.z)); }
inline float ddist(D2 a, D2 b) { return dlen(b - a); }
inline D2 dnormalized(D2 v, D2 fallback = {1.0, 0.0}) {
    const float len = dlen(v);
    return len > 1e-6f ? D2{v.x / len, v.z / len} : fallback;
}
inline float dangle(D2 v) { return static_cast<float>(std::atan2(v.z, v.x)); }
inline D2 dfromAngle(float radians) {
    return {std::cos(radians), std::sin(radians)};
}
inline D2 dperp(D2 v) { return {-v.z, v.x}; }

// --- scalars / easing -------------------------------------------------------
inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
inline float clamp01(float v) { return clampf(v, 0.0f, 1.0f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float invLerp(float a, float b, float v) { return (v - a) / (b - a); }
inline float remap(float v, float a, float b, float c, float d) {
    return c + (d - c) * clamp01((v - a) / (b - a));
}
inline float smoothstep(float e0, float e1, float x) {
    const float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
inline float smootherstep(float e0, float e1, float x) {
    const float t = clamp01((x - e0) / (e1 - e0));
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

inline float easeInQuad(float t) { t = clamp01(t); return t * t; }
inline float easeOutQuad(float t) { t = clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t); }
inline float easeInOutQuad(float t) {
    t = clamp01(t);
    return t < 0.5f ? 2.0f * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) * 0.5f;
}
inline float easeInCubic(float t) { t = clamp01(t); return t * t * t; }
inline float easeOutCubic(float t) { t = clamp01(t); const float u = 1.0f - t; return 1.0f - u * u * u; }
inline float easeInOutCubic(float t) {
    t = clamp01(t);
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
}
inline float easeOutQuint(float t) { t = clamp01(t); return 1.0f - std::pow(1.0f - t, 5.0f); }
inline float easeOutExpo(float t) {
    t = clamp01(t);
    return t >= 1.0f ? 1.0f : 1.0f - std::pow(2.0f, -10.0f * t);
}
inline float easeOutBack(float t, float overshoot = 1.70158f) {
    t = clamp01(t);
    const float c3 = overshoot + 1.0f;
    const float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + overshoot * u * u;
}
inline float easeInOutSine(float t) { t = clamp01(t); return -(std::cos(PI * t) - 1.0f) * 0.5f; }
inline float pulse(float t) { return 0.5f + 0.5f * std::sin(t); }

// Frame-rate independent exponential approach. Deterministic for a fixed dt.
inline float damp(float current, float target, float rate, float dt) {
    return target + (current - target) * std::exp(-rate * dt);
}
inline double damp(double current, double target, double rate, double dt) {
    return target + (current - target) * std::exp(-rate * dt);
}
inline float dampAngle(float current, float target, float rate, float dt) {
    return current + angleDelta(current, target) * (1.0f - std::exp(-rate * dt));
}

// --- Cubic Bezier: the one formula the whole engine leans on ---------------
// B(t) = (1-t)^3 P0 + 3(1-t)^2 t P1 + 3(1-t) t^2 P2 + t^3 P3
template <typename P, typename S, typename Mul>
inline P bezier(const P& p0, const P& p1, const P& p2, const P& p3, S t, Mul mul) {
    const S u = S(1) - t;
    const S b0 = u * u * u;
    const S b1 = S(3) * u * u * t;
    const S b2 = S(3) * u * t * t;
    const S b3 = t * t * t;
    return mul(p0, b0) + mul(p1, b1) + mul(p2, b2) + mul(p3, b3);
}

inline V2 cubicBezier(V2 p0, V2 p1, V2 p2, V2 p3, float t) {
    return bezier(p0, p1, p2, p3, t, [](V2 p, float s) { return p * s; });
}
inline V2 cubicTangent(V2 p0, V2 p1, V2 p2, V2 p3, float t) {
    const float u = 1.0f - t;
    return (p1 - p0) * (3.0f * u * u) + (p2 - p1) * (6.0f * u * t) + (p3 - p2) * (3.0f * t * t);
}

struct Cubic {
    V2 p0{};
    V2 p1{};
    V2 p2{};
    V2 p3{};
    V2 at(float t) const { return cubicBezier(p0, p1, p2, p3, t); }
    V2 tangent(float t) const { return cubicTangent(p0, p1, p2, p3, t); }
};

inline D2 cubicBezierD(D2 p0, D2 p1, D2 p2, D2 p3, float t) {
    return bezier(p0, p1, p2, p3, t, [](D2 p, float s) { return p * static_cast<double>(s); });
}

struct DCubic {
    D2 p0{};
    D2 p1{};
    D2 p2{};
    D2 p3{};
    D2 at(float t) const { return cubicBezierD(p0, p1, p2, p3, t); }
};

// --- Color helpers ----------------------------------------------------------
inline Color rgba(int r, int g, int b, int a = 255) {
    return Color{static_cast<unsigned char>(r), static_cast<unsigned char>(g),
                 static_cast<unsigned char>(b), static_cast<unsigned char>(a)};
}
inline Color fade(Color c, float alpha) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(clamp01(alpha) * static_cast<float>(c.a))};
}
inline Color mixColor(Color a, Color b, float t) {
    t = clamp01(t);
    return Color{
        static_cast<unsigned char>(lerpf(static_cast<float>(a.r), static_cast<float>(b.r), t)),
        static_cast<unsigned char>(lerpf(static_cast<float>(a.g), static_cast<float>(b.g), t)),
        static_cast<unsigned char>(lerpf(static_cast<float>(a.b), static_cast<float>(b.b), t)),
        static_cast<unsigned char>(lerpf(static_cast<float>(a.a), static_cast<float>(b.a), t)),
    };
}
inline Color shade(Color c, float factor) {
    return Color{
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.r) * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.g) * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.b) * factor, 0.0f, 255.0f)),
        c.a,
    };
}

// --- Hashing / deterministic noise -----------------------------------------
inline uint32_t hashU32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
inline uint32_t hash2i(int x, int y, uint32_t seed = 0x9e3779b9U) {
    uint32_t h = seed;
    h ^= hashU32(static_cast<uint32_t>(x) + 0x9e3779b9U);
    h = hashU32(h ^ (static_cast<uint32_t>(y) * 0x85ebca6bU));
    return h;
}
inline uint64_t hash64(uint64_t x) {
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}
inline uint64_t mix64(uint64_t a, uint64_t b) {
    return hash64(a ^ (b + 0x9e3779b97f4a7c15ULL + (a << 6) + (a >> 2)));
}
inline float unitFloat(uint32_t h) {
    return static_cast<float>(h & 0x00FFFFFFU) / 16777216.0f;
}
inline float hash2f(int x, int y, uint32_t seed = 0x9e3779b9U) {
    return unitFloat(hash2i(x, y, seed));
}

inline float valueNoise2D(float x, float y, uint32_t seed = 1337U) {
    const int xi = static_cast<int>(std::floor(x));
    const int yi = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(xi);
    const float fy = y - static_cast<float>(yi);
    const float u = fx * fx * (3.0f - 2.0f * fx);
    const float v = fy * fy * (3.0f - 2.0f * fy);
    const float a = hash2f(xi, yi, seed);
    const float b = hash2f(xi + 1, yi, seed);
    const float c = hash2f(xi, yi + 1, seed);
    const float d = hash2f(xi + 1, yi + 1, seed);
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v);
}

inline float fbm2(float x, float y, int octaves, uint32_t seed = 1337U) {
    float amplitude = 0.5f;
    float frequency = 1.0f;
    float sum = 0.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amplitude * valueNoise2D(x * frequency, y * frequency, seed + static_cast<uint32_t>(i) * 7919U);
        norm += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.03f;
    }
    return sum / norm;
}

inline float angleDiff(float a, float b) { return angleDelta(a, b); }

// A tiny deterministic integer RNG for chunk generation and drops.
struct Rng {
    uint64_t state = 0x853c49e6748fea9bULL;
    explicit Rng(uint64_t seed = 1) : state(hash64(seed + 0x9e3779b97f4a7c15ULL)) {}
    uint32_t nextU32() {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return static_cast<uint32_t>((state * 0x2545F4914F6CDD1DULL) >> 32);
    }
    float next() { return static_cast<float>(nextU32() & 0x00FFFFFFU) / 16777216.0f; }
    float range(float lo, float hi) { return lo + (hi - lo) * next(); }
    int rangeI(int lo, int hi) { return lo + static_cast<int>(nextU32() % static_cast<uint32_t>(hi - lo + 1)); }
};

}  // namespace re
