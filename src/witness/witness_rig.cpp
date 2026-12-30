#include "witness/witness_rig.hpp"

#include <algorithm>
#include <cmath>

namespace re::witness {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTau = 6.28318530717958647692f;
constexpr float kDeg2Rad = kPi / 180.0f;

float clampf(float v, float lo, float hi) { return std::clamp(v, lo, hi); }
float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float easeOutCubic(float t) {
    const float u = 1.0f - clamp01(t);
    return 1.0f - u * u * u;
}
float easeInCubic(float t) {
    const float x = clamp01(t);
    return x * x * x;
}

Vector3 vAdd(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector3 vSub(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector3 vScale(Vector3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
float vDot(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3 vCross(Vector3 a, Vector3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
float vLenSq(Vector3 v) { return vDot(v, v); }
float vLen(Vector3 v) { return std::sqrt(vLenSq(v)); }
Vector3 vNorm(Vector3 v, Vector3 fallback) {
    const float l2 = vLenSq(v);
    if (l2 < 1e-10f) return fallback;
    return vScale(v, 1.0f / std::sqrt(l2));
}

Color shadeColor(Color c, float s) {
    return {
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.r * s), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.g * s), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.b * s), 0, 255)),
        c.a,
    };
}

struct TwoBoneIKResult {
    Vector3 root{};
    Vector3 mid{};
    Vector3 end{};
};

TwoBoneIKResult solveTwoBoneIK(Vector3 rootPos, Vector3 targetPos, Vector3 poleHint,
                               float upperLen, float lowerLen) {
    TwoBoneIKResult res;
    res.root = rootPos;
    const float l1 = std::max(1e-4f, upperLen);
    const float l2 = std::max(1e-4f, lowerLen);

    const Vector3 toTarget = vSub(targetPos, rootPos);
    const float rawDist = vLen(toTarget);
    const float minReach = std::fabs(l1 - l2) + 1e-3f;
    const float maxReach = (l1 + l2) - 1e-3f;
    const Vector3 axis = (rawDist > 1e-5f) ? vScale(toTarget, 1.0f / rawDist) : Vector3{0.0f, -1.0f, 0.0f};
    const float d = clampf(rawDist, minReach, maxReach);

    const float cosAlpha = clampf((l1 * l1 + d * d - l2 * l2) / (2.0f * l1 * d), -1.0f, 1.0f);
    const float sinAlpha = std::sqrt(std::max(0.0f, 1.0f - cosAlpha * cosAlpha));

    const Vector3 toPole = vSub(poleHint, rootPos);
    Vector3 bendDir = vSub(toPole, vScale(axis, vDot(toPole, axis)));
    if (vLenSq(bendDir) < 1e-6f) {
        const Vector3 fb = (std::fabs(axis.z) < 0.9f) ? Vector3{0.0f, 0.0f, 1.0f}
                                                      : Vector3{1.0f, 0.0f, 0.0f};
        bendDir = vCross(axis, fb);
    }
    bendDir = vNorm(bendDir, {0.0f, 0.0f, 1.0f});

    res.mid = vAdd(vAdd(rootPos, vScale(axis, l1 * cosAlpha)), vScale(bendDir, l1 * sinAlpha));
    res.end = vAdd(rootPos, vScale(axis, d));
    return res;
}

float evaluateActionCurve(float u, float windupEnd, float hitAt, float coilDepth) {
    u = clamp01(u);
    const float wEnd = clampf(windupEnd, 0.05f, 0.6f);
    const float hAt = clampf(hitAt, wEnd + 0.05f, 0.9f);
    if (u < wEnd) {
        return -coilDepth * std::sin((u / wEnd) * kPi * 0.5f);
    }
    if (u < hAt) {
        return lerpf(-coilDepth, 1.0f, easeOutCubic((u - wEnd) / (hAt - wEnd)));
    }
    return 1.0f - easeInCubic((u - hAt) / (1.0f - hAt));
}

void addLoftedLimb(MeshBuilder& mb, Vector3 a, Vector3 b, Vector3 c,
                   float rA, float rB, float rC, int sides, Color col) {
    const Vector3 pts[3] = {a, b, c};
    const float radii[3] = {rA, rB, rC};
    const Vector3 tangents[3] = {
        vNorm(vSub(b, a), {0.0f, -1.0f, 0.0f}),
        vNorm(vSub(c, a), {0.0f, -1.0f, 0.0f}),
        vNorm(vSub(c, b), {0.0f, -1.0f, 0.0f}),
    };

    const Vector3 initRef = (std::fabs(tangents[0].y) > 0.92f) ? Vector3{1.0f, 0.0f, 0.0f}
                                                               : Vector3{0.0f, 1.0f, 0.0f};
    Vector3 prevU = vNorm(vCross(initRef, tangents[0]), {1.0f, 0.0f, 0.0f});

    std::vector<std::vector<Vector3>> rings(3);
    for (int r = 0; r < 3; ++r) {
        const Vector3 t = tangents[r];
        Vector3 u = prevU;
        if (r > 0) {
            Vector3 proj = vSub(prevU, vScale(t, vDot(prevU, t)));
            if (vLenSq(proj) < 1e-6f) {
                const Vector3 fb = (std::fabs(t.y) > 0.92f) ? Vector3{1.0f, 0.0f, 0.0f}
                                                            : Vector3{0.0f, 1.0f, 0.0f};
                proj = vCross(fb, t);
            }
            u = vNorm(proj, prevU);
        }
        const Vector3 v = vNorm(vCross(t, u), {0.0f, 0.0f, 1.0f});
        prevU = u;

        rings[static_cast<size_t>(r)].resize(static_cast<size_t>(sides));
        for (int i = 0; i < sides; ++i) {
            const float ang = (static_cast<float>(i) / static_cast<float>(sides)) * kTau;
            const Vector3 off = vAdd(vScale(u, std::cos(ang) * radii[r]),
                                     vScale(v, std::sin(ang) * radii[r]));
            rings[static_cast<size_t>(r)][static_cast<size_t>(i)] = vAdd(pts[r], off);
        }
    }
    mb.addLoftRings(rings, col, true, true, 0.72f, 0.98f);
}

void pushBoxInFrame(MeshBuilder& mb, const Frame3D& frame, Vector3 localCenter,
                    Vector3 halfSize, Color col, float aoBottom = 0.72f, float aoTop = 1.0f) {
    mb.addOrientedBox(frame.toWorld(localCenter), frame.right, frame.up, frame.fwd,
                      halfSize, col, aoBottom, aoTop);
}

void addJianSword(MeshBuilder& mb, const Frame3D& handFrame) {
    const Color gripCol{52, 34, 28, 255};
    const Color bronzeCol{182, 148, 88, 255};
    const Color bladeCol{188, 198, 206, 255};
    const Color tipCol{226, 232, 236, 255};

    // Leather grip, bronze pommel, and winged Jian crossguard.
    pushBoxInFrame(mb, handFrame, {0.0f, 0.0f, -0.09f}, {0.021f, 0.025f, 0.105f}, gripCol, 0.75f, 0.95f);
    pushBoxInFrame(mb, handFrame, {0.0f, 0.0f, -0.20f}, {0.032f, 0.032f, 0.026f}, bronzeCol, 0.78f, 1.0f);
    pushBoxInFrame(mb, handFrame, {0.0f, 0.0f,  0.02f}, {0.088f, 0.024f, 0.022f}, bronzeCol, 0.80f, 1.0f);

    // Double-edged diamond-section blade tapering cleanly along +fwd.
    auto bladeRing = [&](float z, float halfW, float halfT) -> std::vector<Vector3> {
        return {
            handFrame.toWorld({ halfW,  0.0f,  z}),
            handFrame.toWorld({ 0.0f,   halfT, z}),
            handFrame.toWorld({-halfW,  0.0f,  z}),
            handFrame.toWorld({ 0.0f,  -halfT, z}),
        };
    };
    const float zBase = 0.042f;
    const float zMid = 0.56f;
    const float zTip = 0.92f;
    const std::vector<std::vector<Vector3>> rings = {
        bladeRing(zBase, 0.036f, 0.011f),
        bladeRing(zMid,  0.026f, 0.008f),
        bladeRing(zTip,  0.004f, 0.002f),
    };
    mb.addLoftRings(rings, bladeCol, true, false, 0.86f, 1.0f);

    const Vector3 tip = handFrame.toWorld({0.0f, 0.0f, zTip + 0.03f});
    const auto& last = rings.back();
    for (size_t i = 0; i < 4; ++i) {
        const Vector3 a = last[i];
        const Vector3 b = last[(i + 1) % 4];
        const Vector3 n = vNorm(vCross(vSub(b, a), vSub(tip, a)), handFrame.fwd);
        mb.addTri(a, b, tip, n, bladeCol, bladeCol, tipCol);
    }
}

Vector3 closestPointOnSegment(Vector3 p, Vector3 a, Vector3 b) {
    const Vector3 ab = vSub(b, a);
    const float lenSq = vLenSq(ab);
    if (lenSq < 1e-6f) return a;
    return vAdd(a, vScale(ab, clamp01(vDot(vSub(p, a), ab) / lenSq)));
}

}  // namespace

Frame3D Frame3D::fromPosFacing(Vector3 pos, float facingRad) {
    const float fx = std::cos(facingRad);
    const float fz = std::sin(facingRad);
    // cross(fwd, up=(0,1,0)) = (-fz, 0, fx) -> character's true right side.
    return {pos, {-fz, 0.0f, fx}, {0.0f, 1.0f, 0.0f}, {fx, 0.0f, fz}};
}

Vector3 Frame3D::toWorld(Vector3 local) const {
    return vAdd(pos, vAdd(vAdd(vScale(right, local.x), vScale(up, local.y)), vScale(fwd, local.z)));
}

Frame3D Frame3D::child(Vector3 localOffset, float pitchDeg, float yawDeg, float rollDeg) const {
    Vector3 cp = toWorld(localOffset);
    Vector3 r = right;
    Vector3 u = up;
    Vector3 f = fwd;

    if (std::fabs(yawDeg) > 0.001f) {
        const float a = yawDeg * kDeg2Rad;
        const float c = std::cos(a);
        const float s = std::sin(a);
        const Vector3 nr = vAdd(vScale(r, c), vScale(f, -s));
        f = vAdd(vScale(r, s), vScale(f, c));
        r = nr;
    }
    if (std::fabs(pitchDeg) > 0.001f) {
        const float a = pitchDeg * kDeg2Rad;
        const float c = std::cos(a);
        const float s = std::sin(a);
        const Vector3 nu = vAdd(vScale(u, c), vScale(f, -s));
        f = vAdd(vScale(u, s), vScale(f, c));
        u = nu;
    }
    if (std::fabs(rollDeg) > 0.001f) {
        const float a = rollDeg * kDeg2Rad;
        const float c = std::cos(a);
        const float s = std::sin(a);
        const Vector3 nr = vAdd(vScale(r, c), vScale(u, s));
        u = vAdd(vScale(r, -s), vScale(u, c));
        r = nr;
    }
    return {cp, vNorm(r, right), vNorm(u, up), vNorm(f, fwd)};
}

Matrix Frame3D::boxMatrix(Vector3 localOffset, Vector3 size) const {
    const Vector3 wc = toWorld(localOffset);
    Matrix m{};
    m.m0 = right.x * size.x;
    m.m4 = up.x * size.y;
    m.m8 = -fwd.x * size.z;
    m.m12 = wc.x;
    m.m1 = right.y * size.x;
    m.m5 = up.y * size.y;
    m.m9 = -fwd.y * size.z;
    m.m13 = wc.y;
    m.m2 = right.z * size.x;
    m.m6 = up.z * size.y;
    m.m10 = -fwd.z * size.z;
    m.m14 = wc.z;
    m.m3 = 0.0f;
    m.m7 = 0.0f;
    m.m11 = 0.0f;
    m.m15 = 1.0f;
    return m;
}

float SecondOrderSpring::step(float target, float dt) {
    const float safeDt = clampf(dt, 0.0f, 0.05f);
    if (safeDt <= 1e-6f) return value;
    const float omega = kTau * std::max(0.1f, freqHz);
    const float zeta = std::max(0.05f, damping);
    const float h = safeDt * 0.5f;
    for (int i = 0; i < 2; ++i) {
        const float acc = omega * omega * (target - value) - 2.0f * zeta * omega * vel;
        vel += acc * h;
        value += vel * h;
    }
    return value;
}

void VerletClothGrid::init(int numCols, int numRows, float width, float height, Vector3 rootPos) {
    cols = std::clamp(numCols, 2, 10);
    rows = std::clamp(numRows, 2, 12);
    restDx = std::max(0.03f, width / static_cast<float>(cols - 1));
    restDy = std::max(0.03f, height / static_cast<float>(rows - 1));
    restDiag = std::sqrt(restDx * restDx + restDy * restDy);
    const size_t total = static_cast<size_t>(cols * rows);
    pos.assign(total, rootPos);
    prevPos.assign(total, rootPos);
    ready = true;
}

void VerletClothGrid::resetAtPins(const std::vector<Vector3>& topRowPins, Vector3 hangDir) {
    if (!ready || topRowPins.size() < static_cast<size_t>(cols)) return;
    const Vector3 hDir = vNorm(hangDir, {0.0f, -1.0f, 0.0f});
    for (int c = 0; c < cols; ++c) {
        const Vector3 pin = topRowPins[static_cast<size_t>(c)];
        for (int r = 0; r < rows; ++r) {
            const Vector3 p = vAdd(pin, vScale(hDir, static_cast<float>(r) * restDy));
            const size_t k = idx(c, r);
            pos[k] = p;
            prevPos[k] = p;
        }
    }
}

void VerletClothGrid::solveConstraint(size_t a, size_t b, float restLen, float stiffness,
                                      bool pinA, bool pinB) {
    if (pinA && pinB) return;
    const Vector3 delta = vSub(pos[b], pos[a]);
    const float dist = vLen(delta);
    if (dist < 1e-6f) return;
    const Vector3 corr = vScale(delta, ((dist - restLen) / dist) * stiffness);
    if (pinA) {
        pos[b] = vSub(pos[b], corr);
    } else if (pinB) {
        pos[a] = vAdd(pos[a], corr);
    } else {
        pos[a] = vAdd(pos[a], vScale(corr, 0.5f));
        pos[b] = vSub(pos[b], vScale(corr, 0.5f));
    }
}

void VerletClothGrid::step(const std::vector<Vector3>& topRowPins, Vector3 capP0, Vector3 capP1,
                           float capRadius, float groundY, Vector3 windDir, float windStrength,
                           float timeSec, float dt) {
    if (!ready || topRowPins.size() < static_cast<size_t>(cols)) return;
    const float safeDt = clampf(dt, 0.0f, 0.033f);
    if (safeDt <= 1e-6f) return;

    for (int c = 0; c < cols; ++c) {
        const size_t k = idx(c, 0);
        pos[k] = topRowPins[static_cast<size_t>(c)];
        prevPos[k] = pos[k];
    }

    const Vector3 wDir = vNorm(windDir, {1.0f, 0.0f, 0.0f});
    const Vector3 lateral{-wDir.z, 0.0f, wDir.x};
    const float drag = 0.96f;
    const float dt2 = safeDt * safeDt;
    const Vector3 gravity{0.0f, -9.8f, 0.0f};

    for (int r = 1; r < rows; ++r) {
        const float rw = static_cast<float>(r) / static_cast<float>(rows - 1);
        for (int c = 0; c < cols; ++c) {
            const size_t k = idx(c, r);
            const Vector3 cur = pos[k];
            Vector3 vel = vScale(vSub(cur, prevPos[k]), drag);
            const float vl = vLen(vel);
            if (vl > 0.30f) vel = vScale(vel, 0.30f / vl);

            const float wave = 0.65f + 0.35f * std::sin(timeSec * 5.2f + c * 1.15f + r * 0.72f);
            const float flutter = std::cos(timeSec * 7.4f + r * 1.3f) * 0.25f;
            const Vector3 windAcc = vScale(
                vAdd(vScale(wDir, windStrength * wave), vScale(lateral, windStrength * flutter)),
                0.35f + 0.85f * rw);

            prevPos[k] = cur;
            pos[k] = vAdd(vAdd(cur, vel), vScale(vAdd(gravity, windAcc), dt2));
        }
    }

    const float floorY = groundY + 0.04f;
    for (int iter = 0; iter < 3; ++iter) {
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                if (c + 1 < cols) {
                    solveConstraint(idx(c, r), idx(c + 1, r), restDx, 0.92f, r == 0, r == 0);
                }
                if (r + 1 < rows) {
                    solveConstraint(idx(c, r), idx(c, r + 1), restDy, 0.98f, r == 0, false);
                }
                if (c + 1 < cols && r + 1 < rows) {
                    solveConstraint(idx(c, r), idx(c + 1, r + 1), restDiag, 0.55f, r == 0, false);
                    solveConstraint(idx(c + 1, r), idx(c, r + 1), restDiag, 0.55f, r == 0, false);
                }
            }
        }
        for (int c = 0; c < cols; ++c) {
            pos[idx(c, 0)] = topRowPins[static_cast<size_t>(c)];
        }
        for (int r = 1; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                Vector3& p = pos[idx(c, r)];
                const Vector3 closest = closestPointOnSegment(p, capP0, capP1);
                const Vector3 away = vSub(p, closest);
                const float d = vLen(away);
                if (d < capRadius) {
                    const Vector3 push = (d > 1e-5f) ? vScale(away, 1.0f / d)
                                                     : Vector3{0.0f, 0.0f, -1.0f};
                    p = vAdd(closest, vScale(push, capRadius));
                }
                if (p.y < floorY) p.y = floorY;
            }
        }
    }
}

void VerletClothGrid::appendToMesh(MeshBuilder& mb, Color clothColor, Color hemTrimColor) const {
    if (!ready) return;
    const size_t total = pos.size();
    std::vector<Vector3> smoothN(total, Vector3{0.0f, 0.0f, 0.0f});
    for (int r = 0; r < rows - 1; ++r) {
        for (int c = 0; c < cols - 1; ++c) {
            const size_t i00 = idx(c, r);
            const size_t i10 = idx(c + 1, r);
            const size_t i11 = idx(c + 1, r + 1);
            const size_t i01 = idx(c, r + 1);
            const Vector3 n1 = vCross(vSub(pos[i10], pos[i00]), vSub(pos[i11], pos[i00]));
            const Vector3 n2 = vCross(vSub(pos[i11], pos[i00]), vSub(pos[i01], pos[i00]));
            smoothN[i00] = vAdd(smoothN[i00], vAdd(n1, n2));
            smoothN[i10] = vAdd(smoothN[i10], n1);
            smoothN[i11] = vAdd(smoothN[i11], vAdd(n1, n2));
            smoothN[i01] = vAdd(smoothN[i01], n2);
        }
    }
    for (Vector3& n : smoothN) n = vNorm(n, {0.0f, 0.0f, -1.0f});

    for (int side = 0; side < 2; ++side) {
        const float nSign = (side == 0) ? 1.0f : -1.0f;
        for (int r = 0; r < rows - 1; ++r) {
            const float v0 = static_cast<float>(r) / static_cast<float>(rows - 1);
            const float v1 = static_cast<float>(r + 1) / static_cast<float>(rows - 1);
            const bool isHem = (r + 1 == rows - 1);
            const float ao0 = lerpf(0.76f, 0.96f, v0) * ((side == 0) ? 1.0f : 0.80f);
            const float ao1 = lerpf(0.76f, 0.96f, v1) * ((side == 0) ? 1.0f : 0.80f);
            for (int c = 0; c < cols - 1; ++c) {
                const bool border = (c == 0 || c + 1 == cols - 1);
                const Color b0 = (border && v0 > 0.65f) ? hemTrimColor : clothColor;
                const Color b1 = (isHem || (border && v1 > 0.65f)) ? hemTrimColor : clothColor;
                const size_t i00 = idx(c, r);
                const size_t i10 = idx(c + 1, r);
                const size_t i11 = idx(c + 1, r + 1);
                const size_t i01 = idx(c, r + 1);
                const Vector3 n00 = vScale(smoothN[i00], nSign);
                const Vector3 n10 = vScale(smoothN[i10], nSign);
                const Vector3 n11 = vScale(smoothN[i11], nSign);
                const Vector3 n01 = vScale(smoothN[i01], nSign);
                const Color c00 = shadeColor(b0, ao0);
                const Color c10 = shadeColor(b0, ao0);
                const Color c11 = shadeColor(b1, ao1);
                const Color c01 = shadeColor(b1, ao1);
                const Vector3 avgN = vNorm(vAdd(vAdd(n00, n10), vAdd(n11, n01)), {0.0f, 0.0f, -nSign});
                if (side == 0) {
                    mb.addTri(pos[i00], pos[i10], pos[i11], avgN, c00, c10, c11);
                    mb.addTri(pos[i00], pos[i11], pos[i01], avgN, c00, c11, c01);
                } else {
                    mb.addTri(pos[i00], pos[i11], pos[i10], avgN, c00, c11, c10);
                    mb.addTri(pos[i00], pos[i01], pos[i11], avgN, c00, c01, c11);
                }
            }
        }
    }
}

void PlayerRigState::update(const Player& pl, float groundY, float dt, double worldTime) {
    const float safeDt = clampf(dt, 0.001f, 0.05f);
    timeSec = static_cast<float>(worldTime);
    const Vector3 rootPos{static_cast<float>(pl.pos.x), groundY, static_cast<float>(pl.pos.z)};
    const float speed = std::sqrt(pl.vel.x * pl.vel.x + pl.vel.y * pl.vel.y);
    const float speedNorm = clamp01(speed / 5.3f);

    const bool needReset = !initialized || (vLen(vSub(rootPos, prevRootPos)) > 3.0f);
    if (needReset) {
        initialized = true;
        prevRootPos = rootPos;
        stepPhase = 0.0f;
        leanForward.reset(0.0f);
        bankSide.reset(0.0f);
        torsoTwist.reset(0.0f);
        bodyBob.reset(0.0f);
        cape.init(5, 7, 0.50f, 0.96f, rootPos);
        const Frame3D root = Frame3D::fromPosFacing(rootPos, pl.facing);
        std::vector<Vector3> pins(5);
        for (int c = 0; c < 5; ++c) {
            const float u = static_cast<float>(c) / 4.0f - 0.5f;
            pins[static_cast<size_t>(c)] = root.toWorld({u * 0.44f, 1.38f, -0.14f});
        }
        cape.resetAtPins(pins, vAdd(vScale(root.fwd, -0.22f), {0.0f, -1.0f, 0.0f}));
        return;
    }
    prevRootPos = rootPos;

    if (speed > 0.15f) {
        stepPhase += (6.2f + speed * 0.72f) * safeDt;
    } else {
        stepPhase = lerpf(stepPhase, std::round(stepPhase / kPi) * kPi, 1.0f - std::exp(-6.0f * safeDt));
    }

    // Target torso posture (positive leanForward tilts torso FORWARD via -pitchDeg in Frame3D!).
    float tLean = speedNorm * 10.5f;
    float tTwist = 0.0f;
    float tBob = (speed > 0.15f) ? (std::fabs(std::sin(stepPhase)) * 0.04f * speedNorm)
                                 : (std::sin(timeSec * 2.1f) * 0.012f);
    float tBank = 0.0f;

    if (pl.hp <= 0.0f) {
        tLean = 72.0f;
        tBob = -0.62f;
    } else if (pl.rolling) {
        const float u = clamp01(pl.rollT / std::max(0.05f, pl.rollDur));
        const float surge = std::sin(u * kPi);
        tLean = 28.0f * surge + 12.0f;
        tTwist = 14.0f * pl.rollSign * surge;
        tBob = -0.22f * surge;
        tBank = 10.0f * pl.rollSign * surge;
    } else if (pl.attackAnim > 0.0f) {
        const float p = 1.0f - clamp01(pl.attackAnim / std::max(0.05f, pl.attackAnimDur));
        const float curve = evaluateActionCurve(p, 0.26f, 0.48f, 0.36f);
        tTwist = -curve * 42.0f;
        tLean = 8.0f + std::max(0.0f, curve) * 14.0f;
        tBob = -std::max(0.0f, curve) * 0.06f;
    } else if (pl.blocking) {
        tLean = 12.0f;
        tTwist = -16.0f;
        tBob = -0.05f;
    } else if (pl.castCooldown > 0.25f) {
        tLean = -5.0f;
        tBob = 0.03f;
    }

    leanForward.step(tLean, safeDt);
    bankSide.step(tBank, safeDt);
    torsoTwist.step(tTwist, safeDt);
    bodyBob.step(tBob, safeDt);

    const Frame3D root = Frame3D::fromPosFacing(rootPos, pl.facing);
    const Frame3D pelvis = root.child({0.0f, 0.88f + bodyBob.value, 0.0f},
                                      -leanForward.value * 0.35f, torsoTwist.value * 0.30f,
                                      bankSide.value * 0.45f);
    const Frame3D chest = pelvis.child({0.0f, 0.41f, 0.0f},
                                       -leanForward.value * 0.65f, torsoTwist.value * 0.70f,
                                       bankSide.value * 0.55f);

    std::vector<Vector3> pins(static_cast<size_t>(cape.cols));
    for (int c = 0; c < cape.cols; ++c) {
        const float u = static_cast<float>(c) / static_cast<float>(cape.cols - 1) - 0.5f;
        pins[static_cast<size_t>(c)] = chest.toWorld({u * 0.44f, 0.13f - std::fabs(u) * 0.03f, -0.14f});
    }
    const Vector3 relWind{
        -pl.vel.x * 1.15f - 1.2f,
        0.0f,
        -pl.vel.y * 1.15f + 0.8f,
    };
    const float windMag = std::max(0.5f, vLen(relWind));
    cape.step(pins, root.toWorld({0.0f, 0.36f, 0.0f}), chest.toWorld({0.0f, 0.06f, 0.0f}),
              0.24f, groundY, vScale(relWind, 1.0f / windMag), windMag, timeSec, safeDt);
}

void PlayerRigState::buildPlayerMesh(MeshBuilder& mb, const Player& pl, float groundY) const {
    const Vector3 rootPos{static_cast<float>(pl.pos.x), groundY, static_cast<float>(pl.pos.z)};
    const float speed = std::sqrt(pl.vel.x * pl.vel.x + pl.vel.y * pl.vel.y);
    const float speedNorm = clamp01(speed / 5.3f);

    Color coatCol{32, 42, 48, 255};
    Color innerRobeCol{48, 60, 64, 255};
    Color crimsonTrim{146, 48, 40, 255};
    const Color bronzeCol{182, 148, 90, 255};
    const Color skinCol{194, 168, 146, 255};
    const Color hairCol{24, 26, 30, 255};
    const Color bootCol{34, 28, 24, 255};

    if (pl.hurtFlash > 0.25f) {
        coatCol = shadeColor({186, 72, 62, 255}, 0.82f);
        innerRobeCol = {210, 102, 92, 255};
    }

    const Frame3D root = Frame3D::fromPosFacing(rootPos, pl.facing);
    const Frame3D pelvis = root.child({0.0f, 0.88f + bodyBob.value, 0.0f},
                                      -leanForward.value * 0.35f, torsoTwist.value * 0.30f,
                                      bankSide.value * 0.45f);
    const Frame3D chest = pelvis.child({0.0f, 0.41f, 0.0f},
                                       -leanForward.value * 0.65f, torsoTwist.value * 0.70f,
                                       bankSide.value * 0.55f);
    const Frame3D head = chest.child({0.0f, 0.31f, 0.02f},
                                     leanForward.value * 0.45f, -torsoTwist.value * 0.35f, 0.0f);

    // 1. Tailored dark-xianxia robe, crimson waist sash, bronze clasp, collar & pauldrons.
    pushBoxInFrame(mb, pelvis, {0.0f, 0.06f, 0.0f}, {0.165f, 0.135f, 0.105f}, innerRobeCol, 0.70f, 0.92f);
    pushBoxInFrame(mb, pelvis, {0.0f, 0.11f, 0.0f}, {0.180f, 0.052f, 0.120f}, crimsonTrim, 0.80f, 1.0f);
    pushBoxInFrame(mb, pelvis, {0.0f, 0.11f, 0.115f}, {0.052f, 0.042f, 0.020f}, bronzeCol, 0.86f, 1.0f);

    pushBoxInFrame(mb, chest, {0.0f, -0.02f, 0.0f}, {0.195f, 0.215f, 0.120f}, coatCol, 0.72f, 0.98f);
    pushBoxInFrame(mb, chest, {0.0f, 0.04f, 0.112f}, {0.068f, 0.165f, 0.020f}, crimsonTrim, 0.78f, 1.0f);
    pushBoxInFrame(mb, chest, {0.0f, 0.185f, -0.03f}, {0.135f, 0.058f, 0.095f}, coatCol, 0.75f, 0.98f);
    pushBoxInFrame(mb, chest, {-0.225f, 0.115f, 0.0f}, {0.092f, 0.052f, 0.112f}, coatCol, 0.76f, 1.0f);
    pushBoxInFrame(mb, chest, { 0.225f, 0.115f, 0.0f}, {0.092f, 0.052f, 0.112f}, coatCol, 0.76f, 1.0f);

    // 2. Refined head proportions + topknot + bronze cultivator hairpin.
    pushBoxInFrame(mb, head, {0.0f, 0.02f, 0.0f}, {0.092f, 0.110f, 0.100f}, skinCol, 0.78f, 1.0f);
    pushBoxInFrame(mb, head, {0.0f, 0.08f, -0.02f}, {0.102f, 0.072f, 0.108f}, hairCol, 0.72f, 0.94f);
    pushBoxInFrame(mb, head, {0.0f, 0.175f, -0.03f}, {0.044f, 0.048f, 0.044f}, hairCol, 0.75f, 0.96f);
    pushBoxInFrame(mb, head, {0.0f, 0.175f, -0.03f}, {0.092f, 0.011f, 0.011f}, bronzeCol, 0.90f, 1.0f);

    // 3. Analytical 2-bone IK lofted legs & fitted dark boots.
    float footLX = -0.135f, footLY = 0.0f, footLZ = std::sin(stepPhase) * 0.30f * speedNorm;
    float footRX =  0.135f, footRY = 0.0f, footRZ = -footLZ;
    if (pl.rolling) {
        // Low athletic evasive dash stride (leading knee drives forward, trailing leg extends).
        const float surge = std::sin(clamp01(pl.rollT / std::max(0.05f, pl.rollDur)) * kPi);
        footLZ = 0.34f * surge;
        footLY = 0.10f * surge;
        footRZ = -0.44f * surge;
        footRY = 0.08f * surge;
    } else if (speed > 0.15f) {
        footLY = std::max(0.0f, std::cos(stepPhase)) * 0.12f * speedNorm;
        footRY = std::max(0.0f, -std::cos(stepPhase)) * 0.12f * speedNorm;
    }

    const TwoBoneIKResult legL = solveTwoBoneIK(
        pelvis.toWorld({-0.125f, -0.02f, 0.0f}),
        root.toWorld({footLX, footLY, footLZ}),
        pelvis.toWorld({-0.13f, -0.35f, 0.65f}), 0.45f, 0.45f);
    const TwoBoneIKResult legR = solveTwoBoneIK(
        pelvis.toWorld({ 0.125f, -0.02f, 0.0f}),
        root.toWorld({footRX, footRY, footRZ}),
        pelvis.toWorld({ 0.13f, -0.35f, 0.65f}), 0.45f, 0.45f);

    addLoftedLimb(mb, legL.root, legL.mid, legL.end, 0.084f, 0.066f, 0.048f, 6, innerRobeCol);
    addLoftedLimb(mb, legR.root, legR.mid, legR.end, 0.084f, 0.066f, 0.048f, 6, innerRobeCol);

    const Frame3D bootL = root.child(
        {vDot(vSub(legL.end, root.pos), root.right),
         vDot(vSub(legL.end, root.pos), root.up) + 0.04f,
         vDot(vSub(legL.end, root.pos), root.fwd) + 0.03f});
    const Frame3D bootR = root.child(
        {vDot(vSub(legR.end, root.pos), root.right),
         vDot(vSub(legR.end, root.pos), root.up) + 0.04f,
         vDot(vSub(legR.end, root.pos), root.fwd) + 0.03f});
    pushBoxInFrame(mb, bootL, {0.0f, 0.0f, 0.0f}, {0.052f, 0.044f, 0.102f}, bootCol, 0.68f, 0.90f);
    pushBoxInFrame(mb, bootR, {0.0f, 0.0f, 0.0f}, {0.052f, 0.044f, 0.102f}, bootCol, 0.68f, 0.90f);

    // 4. Analytical 2-bone IK arms + poised Jian sword grip (positive pitch = blade UP!).
    const float stride = std::sin(stepPhase) * 0.22f * speedNorm;
    Vector3 leftHandLocal{-0.28f, -0.16f, 0.08f - stride * 0.55f};
    Vector3 rightHandLocal{0.34f, -0.06f, 0.18f + stride * 0.25f};
    float swordPitch = 42.0f;  // unmistakable wuxia upward poise clear of legs/floor
    float swordYaw = 26.0f;    // angled gracefully outward from right shoulder

    if (pl.rolling) {
        leftHandLocal = {-0.28f, -0.06f, 0.26f};
        rightHandLocal = {0.34f, -0.08f, -0.16f};
        swordPitch = -18.0f;
        swordYaw = 162.0f;  // tucked cleanly backward along right flank during dash
    } else if (pl.attackAnim > 0.0f) {
        const float p = 1.0f - clamp01(pl.attackAnim / std::max(0.05f, pl.attackAnimDur));
        const float curve = evaluateActionCurve(p, 0.26f, 0.48f, 0.36f);
        const float u = clamp01((curve + 0.36f) / 1.36f);
        rightHandLocal = {lerpf(0.42f, -0.32f, u),
                          lerpf(0.24f, -0.08f, u),
                          0.30f + 0.24f * std::sin(p * kPi)};
        leftHandLocal = {-0.30f, 0.02f, -0.10f};
        swordYaw = lerpf(56.0f, -68.0f, u);
        swordPitch = lerpf(32.0f, -12.0f, u);
    } else if (pl.blocking) {
        leftHandLocal = {-0.14f, 0.02f, 0.32f};
        rightHandLocal = {0.16f, 0.08f, 0.30f};
        swordPitch = 32.0f;
        swordYaw = -54.0f;  // horizontal guard blade braced cleanly across chest
    } else if (pl.castCooldown > 0.25f) {
        leftHandLocal = {-0.10f, 0.14f, 0.40f};  // two-finger Dao seal raised
        rightHandLocal = {0.32f, -0.04f, 0.18f};
        swordPitch = 28.0f;
    }

    const TwoBoneIKResult armL = solveTwoBoneIK(
        chest.toWorld({-0.225f, 0.09f, 0.0f}),
        chest.toWorld(leftHandLocal),
        chest.toWorld({-0.42f, -0.18f, -0.45f}), 0.31f, 0.30f);
    const TwoBoneIKResult armR = solveTwoBoneIK(
        chest.toWorld({ 0.225f, 0.09f, 0.0f}),
        chest.toWorld(rightHandLocal),
        chest.toWorld({ 0.42f, -0.18f, -0.45f}), 0.31f, 0.30f);

    addLoftedLimb(mb, armL.root, armL.mid, armL.end, 0.064f, 0.052f, 0.040f, 6, coatCol);
    addLoftedLimb(mb, armR.root, armR.mid, armR.end, 0.064f, 0.052f, 0.040f, 6, coatCol);

    const Frame3D handR = chest.child(
        {vDot(vSub(armR.end, chest.pos), chest.right),
         vDot(vSub(armR.end, chest.pos), chest.up),
         vDot(vSub(armR.end, chest.pos), chest.fwd)},
        swordPitch, swordYaw, 0.0f);
    addJianSword(mb, handR);

    // 5. Flowing 5x7 Verlet cloth robe/cape behind shoulders.
    cape.appendToMesh(mb, coatCol, crimsonTrim);
}

void drawVillagerRig(const RigBoxDrawFn& drawBox, const Villager& v, float groundY,
                     float cutoutAlpha) {
    Color robe{92, 82, 68, 255};
    Color trim{120, 106, 84, 255};
    if (v.role == static_cast<uint8_t>(VillagerRole::Guard)) {
        robe = {74, 62, 56, 255};
        trim = {142, 74, 58, 255};
    } else if (v.role == static_cast<uint8_t>(VillagerRole::Elder)) {
        robe = {62, 74, 72, 255};
        trim = {138, 128, 100, 255};
    } else if (v.role == static_cast<uint8_t>(VillagerRole::Farmer)) {
        robe = {84, 82, 62, 255};
    } else if (v.role == static_cast<uint8_t>(VillagerRole::Lumberjack)) {
        robe = {108, 76, 52, 255};
        trim = {74, 54, 38, 255};
    }
    const Color skin{186, 162, 138, 255};
    const Color hair{34, 30, 28, 255};
    const float sc = std::clamp(v.scale, 0.90f, 1.08f);
    const float swing = v.walking ? (std::sin(v.phase) * 28.0f) : 0.0f;
    const float bob = v.walking ? (std::fabs(std::cos(v.phase)) * 0.03f) : 0.0f;

    const Frame3D root = Frame3D::fromPosFacing(
        {static_cast<float>(v.pos.x), groundY, static_cast<float>(v.pos.z)}, v.facing);
    const Frame3D hips = root.child({0.0f, (0.86f + bob) * sc, 0.0f});
    const Frame3D torso = hips.child({0.0f, 0.07f * sc, 0.0f}, v.walking ? -5.0f : -2.0f);
    drawBox(torso.boxMatrix({0.0f, 0.24f * sc, 0.0f}, {0.36f * sc, 0.46f * sc, 0.22f * sc}),
            robe, cutoutAlpha);
    drawBox(torso.boxMatrix({0.0f, 0.04f * sc, 0.0f}, {0.38f * sc, 0.085f * sc, 0.24f * sc}),
            trim, cutoutAlpha);

    const Frame3D head = torso.child({0.0f, 0.48f * sc, 0.0f});
    drawBox(head.boxMatrix({0.0f, 0.115f * sc, 0.0f}, {0.185f * sc, 0.21f * sc, 0.195f * sc}),
            skin, cutoutAlpha);
    drawBox(head.boxMatrix({0.0f, 0.21f * sc, 0.0f}, {0.21f * sc, 0.075f * sc, 0.21f * sc}),
            hair, cutoutAlpha);

    const Frame3D lArm = torso.child({-0.23f * sc, 0.38f * sc, 0.0f}, -swing * 0.7f, 0.0f, -8.0f);
    drawBox(lArm.boxMatrix({0.0f, -0.22f * sc, 0.0f}, {0.10f * sc, 0.44f * sc, 0.10f * sc}),
            shadeColor(robe, 0.88f), cutoutAlpha);
    const Frame3D rArm = torso.child({0.23f * sc, 0.38f * sc, 0.0f}, swing * 0.7f, 0.0f, 8.0f);
    drawBox(rArm.boxMatrix({0.0f, -0.22f * sc, 0.0f}, {0.10f * sc, 0.44f * sc, 0.10f * sc}),
            shadeColor(robe, 0.88f), cutoutAlpha);

    if (v.role == static_cast<uint8_t>(VillagerRole::Guard)) {
        drawBox(rArm.boxMatrix({0.02f * sc, -0.28f * sc, 0.26f * sc},
                               {0.04f, 0.04f, 1.35f * sc}),
                {78, 62, 48, 255}, cutoutAlpha);
    } else if (v.role == static_cast<uint8_t>(VillagerRole::Lumberjack)) {
        drawBox(rArm.boxMatrix({0.02f * sc, -0.26f * sc, 0.24f * sc},
                               {0.04f, 0.04f, 0.92f * sc}),
                {82, 60, 42, 255}, cutoutAlpha);
        drawBox(rArm.boxMatrix({0.02f * sc, -0.26f * sc, 0.62f * sc},
                               {0.20f * sc, 0.055f, 0.16f * sc}),
                {148, 154, 158, 255}, cutoutAlpha);
    }

    const Frame3D lLeg = hips.child({-0.095f * sc, -0.05f * sc, 0.0f}, swing);
    drawBox(lLeg.boxMatrix({0.0f, -0.38f * sc, 0.0f}, {0.12f * sc, 0.76f * sc, 0.13f * sc}),
            shadeColor(robe, 0.78f), cutoutAlpha);
    const Frame3D rLeg = hips.child({0.095f * sc, -0.05f * sc, 0.0f}, -swing);
    drawBox(rLeg.boxMatrix({0.0f, -0.38f * sc, 0.0f}, {0.12f * sc, 0.76f * sc, 0.13f * sc}),
            shadeColor(robe, 0.78f), cutoutAlpha);
}

void drawHoundRig(const RigBoxDrawFn& drawBox, const Enemy& e, float groundY, double worldTime) {
    const Color furDark{48, 38, 36, 255};
    const Color furMid{66, 52, 48, 255};
    const Color eyeCol = (e.state == EnemyState::Windup) ? Color{196, 62, 52, 255}
                                                         : Color{162, 128, 92, 255};
    const bool windup = (e.state == EnemyState::Windup);
    const bool strike = (e.state == EnemyState::Strike);
    const float run = (e.state == EnemyState::Chase || strike)
                          ? std::sin(static_cast<float>(worldTime) * 14.0f + e.animT) * 34.0f
                          : std::sin(static_cast<float>(worldTime) * 3.0f + e.animT) * 6.0f;
    const float bodyY = (e.state == EnemyState::Dead) ? 0.18f : (windup ? 0.44f : 0.58f);
    const float pitch = windup ? 14.0f : (strike ? -16.0f : 0.0f);

    const Frame3D root = Frame3D::fromPosFacing(
        {static_cast<float>(e.pos.x), groundY, static_cast<float>(e.pos.z)}, e.facing);
    const Frame3D body = root.child({0.0f, bodyY, 0.0f}, pitch);
    drawBox(body.boxMatrix({0.0f, 0.0f, -0.05f}, {0.48f, 0.36f, 0.92f}), furMid, 1.0f);
    drawBox(body.boxMatrix({0.0f, 0.06f, 0.28f}, {0.56f, 0.40f, 0.42f}), furDark, 1.0f);
    const Frame3D head = body.child({0.0f, 0.14f, 0.54f}, windup ? -18.0f : 4.0f);
    drawBox(head.boxMatrix({0.0f, 0.02f, 0.16f}, {0.30f, 0.26f, 0.42f}), furDark, 1.0f);
    drawBox(head.boxMatrix({-0.11f, 0.19f, 0.04f}, {0.06f, 0.16f, 0.08f}), furDark, 1.0f);
    drawBox(head.boxMatrix({ 0.11f, 0.19f, 0.04f}, {0.06f, 0.16f, 0.08f}), furDark, 1.0f);
    drawBox(head.boxMatrix({0.0f, 0.05f, 0.37f}, {0.16f, 0.05f, 0.05f}), eyeCol, 1.0f);
    const Frame3D tail = body.child({0.0f, 0.08f, -0.50f}, -24.0f);
    drawBox(tail.boxMatrix({0.0f, 0.0f, -0.22f}, {0.09f, 0.09f, 0.46f}), furDark, 1.0f);

    if (e.state != EnemyState::Dead) {
        const Frame3D fl = body.child({-0.20f, -0.10f, 0.34f}, run);
        drawBox(fl.boxMatrix({0.0f, -0.24f, 0.0f}, {0.12f, 0.48f, 0.12f}), furDark, 1.0f);
        const Frame3D fr = body.child({ 0.20f, -0.10f, 0.34f}, -run);
        drawBox(fr.boxMatrix({0.0f, -0.24f, 0.0f}, {0.12f, 0.48f, 0.12f}), furDark, 1.0f);
        const Frame3D bl = body.child({-0.20f, -0.10f, -0.34f}, -run);
        drawBox(bl.boxMatrix({0.0f, -0.24f, 0.0f}, {0.13f, 0.48f, 0.13f}), furDark, 1.0f);
        const Frame3D br = body.child({ 0.20f, -0.10f, -0.34f}, run);
        drawBox(br.boxMatrix({0.0f, -0.24f, 0.0f}, {0.13f, 0.48f, 0.13f}), furDark, 1.0f);
    }
}

}  // namespace re::witness
