#include "witness/witness_camera.hpp"

#include <algorithm>
#include <cmath>

#include "world/world.hpp"

namespace re::witness {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDeg2Rad = kPi / 180.0f;

float vecLen(Vector3 v) {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

Vector3 vecSub(Vector3 a, Vector3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vector3 vecAdd(Vector3 a, Vector3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vector3 vecScale(Vector3 v, float s) {
    return {v.x * s, v.y * s, v.z * s};
}

Vector3 vecCross(Vector3 a, Vector3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vector3 vecNorm(Vector3 v) {
    const float l = vecLen(v);
    if (l < 1e-6f) return {0.0f, 0.0f, 1.0f};
    return {v.x / l, v.y / l, v.z / l};
}

bool isFiniteVec(Vector3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool pointInBox(Vector3 p, Vector3 bmin, Vector3 bmax, float pad) {
    return p.x > bmin.x - pad && p.x < bmax.x + pad && p.y > bmin.y - pad && p.y < bmax.y + pad &&
           p.z > bmin.z - pad && p.z < bmax.z + pad;
}

bool pointInCyl(Vector3 p, const SliceCyl3D& c, float pad) {
    if (p.y <= c.yMin - pad || p.y >= c.yMax + pad) return false;
    const float dx = p.x - c.x;
    const float dz = p.z - c.z;
    const float r = c.radius + pad;
    return dx * dx + dz * dz < r * r;
}

float wrapDeg180(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

Vector3 projectPoint(Vector3 world, const Camera3D& cam, int viewW, int viewH) {
    const float aspect = static_cast<float>(viewW) / static_cast<float>(std::max(1, viewH));
    const Vector3 fwd = vecNorm(vecSub(cam.target, cam.position));
    const Vector3 right = vecNorm(vecCross(fwd, cam.up));
    const Vector3 up = vecCross(right, fwd);
    const Vector3 d = vecSub(world, cam.position);
    const float vz = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
    if (vz <= 0.01f) return {-1.0f, -1.0f, -1.0f};
    const float vx = d.x * right.x + d.y * right.y + d.z * right.z;
    const float vy = d.x * up.x + d.y * up.y + d.z * up.z;
    const float f = 1.0f / std::tan(cam.fovy * 0.5f * kDeg2Rad);
    const float ndcX = (vx * f / aspect) / vz;
    const float ndcY = (vy * f) / vz;
    const float sx = (ndcX * 0.5f + 0.5f) * static_cast<float>(viewW);
    const float sy = (0.5f - ndcY * 0.5f) * static_cast<float>(viewH);
    return {sx, sy, vz};
}

}  // namespace

bool rayIntersectsAABB(Vector3 orig, Vector3 dir, float tMax, Vector3 bmin, Vector3 bmax,
                       float pad, float* outT) {
    float tmin = 0.0f;
    float tmax = tMax;
    const float o[3] = {orig.x, orig.y, orig.z};
    const float d[3] = {dir.x, dir.y, dir.z};
    const float mn[3] = {bmin.x - pad, bmin.y - pad, bmin.z - pad};
    const float mx[3] = {bmax.x + pad, bmax.y + pad, bmax.z + pad};

    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-6f) {
            if (o[i] < mn[i] || o[i] > mx[i]) return false;
        } else {
            const float inv = 1.0f / d[i];
            float t1 = (mn[i] - o[i]) * inv;
            float t2 = (mx[i] - o[i]) * inv;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    if (outT) *outT = tmin;
    return true;
}

bool rayIntersectsCylinderY(Vector3 orig, Vector3 dir, float tMax, float cx, float cz,
                            float yMin, float yMax, float radius, float* outT) {
    const float ox = orig.x - cx;
    const float oz = orig.z - cz;
    const float a = dir.x * dir.x + dir.z * dir.z;
    float tHit = tMax + 1.0f;

    if (a > 1e-6f) {
        const float b = 2.0f * (ox * dir.x + oz * dir.z);
        const float c = ox * ox + oz * oz - radius * radius;
        const float disc = b * b - 4.0f * a * c;
        if (disc >= 0.0f) {
            const float sq = std::sqrt(disc);
            const float ts[2] = {(-b - sq) / (2.0f * a), (-b + sq) / (2.0f * a)};
            for (float t : ts) {
                if (t >= 0.0f && t <= tMax) {
                    const float y = orig.y + dir.y * t;
                    if (y >= yMin && y <= yMax && t < tHit) tHit = t;
                }
            }
        }
    }
    if (std::fabs(dir.y) > 1e-6f) {
        const float caps[2] = {yMin, yMax};
        for (float cy : caps) {
            const float t = (cy - orig.y) / dir.y;
            if (t >= 0.0f && t <= tMax && t < tHit) {
                const float hx = ox + dir.x * t;
                const float hz = oz + dir.z * t;
                if (hx * hx + hz * hz <= radius * radius) tHit = t;
            }
        }
    }
    if (tHit <= tMax) {
        if (outT) *outT = tHit;
        return true;
    }
    return false;
}

WitnessCamera::WitnessCamera() {
    cam_.up = {0.0f, 1.0f, 0.0f};
    cam_.fovy = kFovYDeg;
    cam_.projection = CAMERA_PERSPECTIVE;
    buildSliceRegistry();
}

void WitnessCamera::buildSliceRegistry() {
    boxes_.clear();
    cyls_.clear();
    const float y0 = kTerraceY;
    const float ceilY = y0 + kProofHall.ceilingH;

    // 1. ProofHall: 5 exact wall slabs (cuttable so interiors stay legible).
    const char* wallNames[5] = {
        "hall_wall_north", "hall_wall_south", "hall_wall_west",
        "hall_wall_east_n", "hall_wall_east_s",
    };
    for (int i = 0; i < 5; ++i) {
        const AxisBox2D& w = kProofHall.walls[i];
        SliceBox3D b;
        b.min = {static_cast<float>(w.minX), y0, static_cast<float>(w.minZ)};
        b.max = {static_cast<float>(w.maxX), ceilY, static_cast<float>(w.maxZ)};
        b.solid = true;
        b.cuttable = true;
        b.name = wallNames[i];
        boxes_.push_back(b);
    }

    // 2. Doorway lintel above the 2.8 m East facade door.
    {
        SliceBox3D lintel;
        lintel.min = {-7.4f, y0 + kProofHall.doorHeight, 97.1f};
        lintel.max = {-7.0f, ceilY, 98.9f};
        lintel.solid = true;
        lintel.cuttable = true;
        lintel.name = "hall_door_lintel";
        boxes_.push_back(lintel);
    }

    // 3. ProofHall counter (solid, low, non-cuttable).
    {
        const AxisBox2D& c = kProofHall.counter;
        SliceBox3D b;
        b.min = {static_cast<float>(c.minX), y0, static_cast<float>(c.minZ)};
        b.max = {static_cast<float>(c.maxX), y0 + kProofHall.counterH, static_cast<float>(c.maxZ)};
        b.solid = true;
        b.cuttable = false;
        b.name = "hall_counter";
        boxes_.push_back(b);
    }

    // 4. Four ProofHall interior columns (solid, cuttable occlusion targets).
    const char* colNames[4] = {"hall_col_nw", "hall_col_ne", "hall_col_sw", "hall_col_se"};
    for (int i = 0; i < 4; ++i) {
        const Circle2D& c = kProofHall.columns[i];
        SliceCyl3D cyl;
        cyl.x = static_cast<float>(c.x);
        cyl.z = static_cast<float>(c.z);
        cyl.yMin = y0;
        cyl.yMax = ceilY;
        cyl.radius = static_cast<float>(c.r);
        cyl.solid = true;
        cyl.cuttable = true;
        cyl.name = colNames[i];
        cyls_.push_back(cyl);
    }

    // 5. ProofHall pitched roof envelope (solid, cuttable; ceiling beams are separate non-cuttable).
    {
        SliceBox3D roofW;
        roofW.min = {-19.8f, ceilY + 0.15f, 90.2f};
        roofW.max = {-13.0f, y0 + kProofHall.ridgeH, 105.8f};
        roofW.solid = true;
        roofW.cuttable = true;
        roofW.isRoof = true;
        roofW.name = "hall_roof_west";
        boxes_.push_back(roofW);

        SliceBox3D roofE;
        roofE.min = {-13.0f, ceilY + 0.15f, 90.2f};
        roofE.max = {-6.2f, y0 + kProofHall.ridgeH, 105.8f};
        roofE.solid = true;
        roofE.cuttable = true;
        roofE.isRoof = true;
        roofE.name = "hall_roof_east";
        boxes_.push_back(roofE);
    }

    // 6. South Gate (0, 112.5) towering timber-and-stone gatehouse + flanking walls.
    {
        SliceBox3D pierW;
        pierW.min = {-5.4f, y0, 111.4f};
        pierW.max = {-3.8f, y0 + 7.5f, 113.6f};
        pierW.solid = true;
        pierW.cuttable = true;
        pierW.name = "south_gate_pier_w";
        boxes_.push_back(pierW);

        SliceBox3D pierE;
        pierE.min = {3.8f, y0, 111.4f};
        pierE.max = {5.4f, y0 + 7.5f, 113.6f};
        pierE.solid = true;
        pierE.cuttable = true;
        pierE.name = "south_gate_pier_e";
        boxes_.push_back(pierE);

        SliceBox3D lintel;
        lintel.min = {-6.0f, y0 + 4.4f, 111.2f};
        lintel.max = {6.0f, y0 + 6.6f, 113.8f};
        lintel.solid = true;
        lintel.cuttable = true;
        lintel.name = "south_gate_lintel";
        boxes_.push_back(lintel);

        SliceBox3D gateDoor;
        gateDoor.min = {-3.8f, y0, 112.2f};
        gateDoor.max = {3.8f, y0 + 4.2f, 112.8f};
        gateDoor.solid = gatesClosed_;
        gateDoor.cuttable = true;
        gateDoor.isGateDoor = true;
        gateDoor.name = "south_gate_door";
        boxes_.push_back(gateDoor);

        SliceBox3D wallW;
        wallW.min = {-150.0f, y0, 112.1f};
        wallW.max = {-5.4f, y0 + 4.2f, 112.9f};
        wallW.solid = true;
        wallW.cuttable = true;
        wallW.name = "village_wall_sw";
        boxes_.push_back(wallW);

        SliceBox3D wallE;
        wallE.min = {5.4f, y0, 112.1f};
        wallE.max = {150.0f, y0 + 4.2f, 112.9f};
        wallE.solid = true;
        wallE.cuttable = true;
        wallE.name = "village_wall_se";
        boxes_.push_back(wallE);
    }
}

void WitnessCamera::setWorld(const World* world) {
    if (world == world_) return;
    world_ = world;
    buildSliceRegistry();
    if (world_ != nullptr) appendCompoundColliders(*world_);
    fadingProps_.clear();
}

void WitnessCamera::appendCompoundColliders(const World& world) {
    // Single source of truth: mirror WitnessScene::drawCompoundProps footprints & heights.
    for (const Prop& p : villageProps()) {
        if (p.kind == PropKind::Wall) continue;
        if (p.kind == PropKind::ProofHall) continue;
        if (p.kind == PropKind::Gate && p.z > 100.0) continue;

        const float px = static_cast<float>(p.x);
        const float pz = static_cast<float>(p.z);
        const float y = world.groundHeight(p.x, p.z);

        switch (p.kind) {
            case PropKind::Hall:
            case PropKind::House: {
                SliceBox3D b;
                b.min = {px - p.w * 0.5f - 0.55f, y, pz - p.d * 0.5f - 0.55f};
                b.max = {px + p.w * 0.5f + 0.55f, y + 0.6f + p.wallH + p.roofH * 0.65f,
                         pz + p.d * 0.5f + 0.55f};
                b.solid = true;
                b.cuttable = true;
                b.propSeed = p.seed;
                b.name = "compound_building";
                boxes_.push_back(b);
                break;
            }
            case PropKind::Tower: {
                SliceBox3D b;
                b.min = {px - p.w * 0.5f - 0.75f, y, pz - p.d * 0.5f - 0.75f};
                b.max = {px + p.w * 0.5f + 0.75f, y + 1.6f + p.wallH + p.roofH * 0.70f,
                         pz + p.d * 0.5f + 0.75f};
                b.solid = true;
                b.cuttable = true;
                b.propSeed = p.seed;
                b.name = "compound_tower";
                boxes_.push_back(b);
                break;
            }
            case PropKind::Stall: {
                SliceBox3D b;
                b.min = {px - 1.2f, y, pz - 0.9f};
                b.max = {px + 1.2f, y + 2.4f, pz + 0.9f};
                b.solid = false;
                b.cuttable = true;
                b.propSeed = p.seed;
                b.name = "compound_stall";
                boxes_.push_back(b);
                break;
            }
            case PropKind::Gate: {
                const bool alongZ = std::fabs(std::sin(p.yaw)) > 0.7f;
                SliceBox3D gh;
                if (alongZ) {
                    gh.min = {px - 2.0f, y, pz - 6.4f};
                    gh.max = {px + 2.0f, y + 7.2f, pz + 6.4f};
                } else {
                    gh.min = {px - 6.4f, y, pz - 2.0f};
                    gh.max = {px + 6.4f, y + 7.2f, pz + 2.0f};
                }
                gh.solid = true;
                gh.cuttable = true;
                gh.propSeed = p.seed;
                gh.name = "compound_gate";
                boxes_.push_back(gh);

                SliceBox3D door;
                if (alongZ) {
                    door.min = {px - 0.35f, y, pz - 3.8f};
                    door.max = {px + 0.35f, y + 4.2f, pz + 3.8f};
                } else {
                    door.min = {px - 3.8f, y, pz - 0.35f};
                    door.max = {px + 3.8f, y + 4.2f, pz + 0.35f};
                }
                door.solid = gatesClosed_;
                door.cuttable = true;
                door.isGateDoor = true;
                door.propSeed = p.seed;
                door.name = "compound_gate_door";
                boxes_.push_back(door);
                break;
            }
            case PropKind::Broadleaf: {
                SliceCyl3D c;
                c.x = px;
                c.z = pz;
                c.yMin = y;
                c.yMax = y + 3.2f * p.size;
                c.radius = 1.2f * p.size;
                c.solid = false;
                c.cuttable = true;
                c.propSeed = p.seed;
                c.name = "compound_broadleaf";
                cyls_.push_back(c);
                break;
            }
            case PropKind::Conifer: {
                SliceCyl3D c;
                c.x = px;
                c.z = pz;
                c.yMin = y;
                c.yMax = y + 4.6f * p.size;
                c.radius = 1.2f * p.size;
                c.solid = false;
                c.cuttable = true;
                c.propSeed = p.seed;
                c.name = "compound_conifer";
                cyls_.push_back(c);
                break;
            }
            case PropKind::Bamboo: {
                SliceCyl3D c;
                c.x = px;
                c.z = pz;
                c.yMin = y;
                c.yMax = y + 4.8f * p.size;
                c.radius = 0.8f * p.size;
                c.solid = false;
                c.cuttable = true;
                c.propSeed = p.seed;
                c.name = "compound_bamboo";
                cyls_.push_back(c);
                break;
            }
            default:
                break;
        }
    }

    // Retaining cliff walls between terraces (split around x in [-7, +7] stair openings).
    auto addCliff = [&](Vector3 bmin, Vector3 bmax, const char* name) {
        SliceBox3D c;
        c.min = bmin;
        c.max = bmax;
        c.solid = true;
        c.cuttable = true;
        c.propSeed = 0;
        c.name = name;
        boxes_.push_back(c);
    };
    addCliff({-152.0f, -8.0f, 37.1f}, {-7.0f, 0.1f, 38.3f}, "cliff_south_w");
    addCliff({7.0f, -8.0f, 37.1f}, {152.0f, 0.1f, 38.3f}, "cliff_south_e");
    addCliff({-152.0f, 0.0f, -37.9f}, {-7.0f, 8.1f, -36.7f}, "cliff_north_w");
    addCliff({7.0f, 0.0f, -37.9f}, {152.0f, 8.1f, -36.7f}, "cliff_north_e");
}

float WitnessCamera::propCutoutAlpha(uint32_t propSeed) const {
    if (propSeed == 0 || fadingProps_.empty()) return 1.0f;
    for (const auto& fp : fadingProps_) {
        if (fp.first == propSeed) return fp.second;
    }
    return 1.0f;
}

void WitnessCamera::setGatesClosed(bool closed) {
    gatesClosed_ = closed;
    for (SliceBox3D& b : boxes_) {
        if (b.isGateDoor) b.solid = closed;
    }
}

void WitnessCamera::setViewport(int width, int height) {
    viewW_ = std::max(1, width);
    viewH_ = std::max(1, height);
}

Vector3 WitnessCamera::forwardXZ() const {
    const float r = yawDeg_ * kDeg2Rad;
    return vecNorm({-std::sin(r), 0.0f, -std::cos(r)});
}

Vector3 WitnessCamera::rightXZ() const {
    return vecNorm(vecCross(forwardXZ(), {0.0f, 1.0f, 0.0f}));
}

void WitnessCamera::reset(Vector3 subjectFeetPos, float yawDeg) {
    yawDeg_ = yawDeg;
    desiredYawDeg_ = yawDeg;
    pitchDeg_ = 18.0f;
    desiredPitchDeg_ = 18.0f;
    userBoomDist_ = 11.5f;
    prevFov_ = kFovYDeg;
    cam_.fovy = kFovYDeg;
    indoorMode_ = insideProofHallInterior(subjectFeetPos.x, subjectFeetPos.z, 0.0);
    activeBoom_ = indoorMode_ ? 5.2f : boomDist_;
    activeHeight_ = indoorMode_ ? 3.15f : camHeightOffset_;
    const float r = yawDeg_ * kDeg2Rad;
    const Vector3 offset{std::sin(r) * activeBoom_, activeHeight_, std::cos(r) * activeBoom_};
    const Vector3 anchor{subjectFeetPos.x, subjectFeetPos.y + kSubjectPelvisY, subjectFeetPos.z};
    Vector3 rawDesired = vecAdd(subjectFeetPos, offset);
    if (indoorMode_) {
        const float maxCeilY = kTerraceY + kProofHall.ceilingH - 0.45f;
        rawDesired.y = std::min(rawDesired.y, maxCeilY);
        const Vector3 seg = vecSub(rawDesired, anchor);
        const float segLen = vecLen(seg);
        if (segLen > 0.2f) {
            const Vector3 dir = vecScale(seg, 1.0f / segLen);
            float bestT = segLen;
            for (const SliceBox3D& b : boxes_) {
                if (!b.solid || (b.isGateDoor && !gatesClosed_)) continue;
                float tHit = 0.0f;
                if (rayIntersectsAABB(anchor, dir, bestT, b.min, b.max, kWallClearance + 0.05f,
                                      &tHit)) {
                    bestT = std::min(bestT, tHit);
                }
            }
            if (bestT < segLen) {
                rawDesired = vecAdd(anchor, vecScale(dir, std::max(1.8f, bestT - 0.15f)));
            }
        }
    }
    cam_.target = {subjectFeetPos.x, subjectFeetPos.y + targetHeightOffset_, subjectFeetPos.z};
    cam_.position = resolveCollision(rawDesired, anchor);
    for (SliceBox3D& b : boxes_) {
        b.cuttingOut = false;
        b.dwellTimer = 0.0f;
        b.alpha = 1.0f;
    }
    for (SliceCyl3D& c : cyls_) {
        c.cuttingOut = false;
        c.dwellTimer = 0.0f;
        c.alpha = 1.0f;
    }
    npcCuttingOut_ = false;
    npcDwellTimer_ = 0.0f;
    npcAlpha_ = 1.0f;
    fadingProps_.clear();
    initialized_ = true;
    metrics_ = evaluateFramingAt(subjectFeetPos, viewW_, viewH_);
    metrics_.yawDeg = yawDeg_;
}

float WitnessCamera::groundAt(float x, float z) const {
    return world_ ? world_->groundHeight(x, z) : kTerraceY;
}

bool WitnessCamera::pointInsideAnySolid(Vector3 p, float pad) const {
    if (p.y < groundAt(p.x, p.z) + pad) return true;
    for (const SliceBox3D& b : boxes_) {
        if (!b.solid) continue;
        if (pointInBox(p, b.min, b.max, pad)) return true;
    }
    for (const SliceCyl3D& c : cyls_) {
        if (!c.solid) continue;
        if (pointInCyl(p, c, pad)) return true;
    }
    return false;
}

Vector3 WitnessCamera::resolveCollision(Vector3 desired, Vector3 anchor) const {
    Vector3 p = desired;
    // Keep camera strictly above subject head height (zero routine low-angle frames).
    const float floorY = groundAt(desired.x, desired.z);
    const float minAirY = std::max(floorY + kWallClearance + 0.2f,
                                   anchor.y - kSubjectPelvisY + kSubjectHeight + 0.55f);
    if (p.y < minAirY) p.y = minAirY;

    if (!pointInsideAnySolid(p, kWallClearance)) return p;

    // Charter §9 Fallback #2: Hull slide along minimum-penetration horizontal/upward axis.
    const Vector3 slideCandidates[] = {
        {0.0f, 0.45f, 0.0f},   {0.0f, 0.90f, 0.0f},
        {0.65f, 0.0f, 0.0f},  {-0.65f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.65f},  {0.0f, 0.0f, -0.65f},
        {1.15f, 0.0f, 0.0f},  {-1.15f, 0.0f, 0.0f},
        {0.0f, 0.0f, 1.15f},  {0.0f, 0.0f, -1.15f},
    };
    for (const Vector3& delta : slideCandidates) {
        Vector3 cand = vecAdd(p, delta);
        if (cand.y < minAirY) cand.y = minAirY;
        if (!pointInsideAnySolid(cand, kWallClearance)) return cand;
    }

    // Charter §9 Fallback #3: Hull pull-in along anchor->desired while preserving clearance.
    const Vector3 dir = vecSub(desired, anchor);
    const float total = vecLen(dir);
    if (total > 0.2f) {
        const Vector3 n = vecScale(dir, 1.0f / total);
        for (float d = total - 0.3f; d >= 2.0f; d -= 0.3f) {
            Vector3 cand = vecAdd(anchor, vecScale(n, d));
            if (cand.y < minAirY) cand.y = minAirY;
            if (!pointInsideAnySolid(cand, kWallClearance)) return cand;
        }
    }
    // Last-resort safe vertical offset directly above anchor.
    return {anchor.x, std::max(minAirY, floorY + kProofHall.ridgeH + 1.0f), anchor.z};
}

bool WitnessCamera::nearPlaneIntersectsSolid(int viewW, int viewH) const {
    const float aspect = static_cast<float>(viewW) / static_cast<float>(std::max(1, viewH));
    const float halfH = kNearPlane * std::tan(cam_.fovy * 0.5f * kDeg2Rad);
    const float halfW = halfH * aspect;
    const Vector3 fwd = vecNorm(vecSub(cam_.target, cam_.position));
    const Vector3 right = vecNorm(vecCross(fwd, cam_.up));
    const Vector3 up = vecCross(right, fwd);
    const Vector3 center = vecAdd(cam_.position, vecScale(fwd, kNearPlane));

    const Vector3 samples[5] = {
        center,
        vecAdd(vecAdd(center, vecScale(right, halfW)), vecScale(up, halfH)),
        vecAdd(vecAdd(center, vecScale(right, -halfW)), vecScale(up, halfH)),
        vecAdd(vecAdd(center, vecScale(right, halfW)), vecScale(up, -halfH)),
        vecAdd(vecAdd(center, vecScale(right, -halfW)), vecScale(up, -halfH)),
    };
    for (const Vector3& s : samples) {
        if (pointInsideAnySolid(s, 0.0f)) return true;
    }
    return false;
}

void WitnessCamera::updateOcclusion(float dt, Vector3 subjectFeetPos, bool hasNpc,
                                    Vector3 npcFeetPos) {
    const Vector3 right = rightXZ();
    const float rLat[3] = {-0.24f, 0.0f, 0.24f};
    const float yOff[3] = {0.28f, 0.95f, 1.58f};

    Vector3 targets[9];
    int idx = 0;
    for (int yi = 0; yi < 3; ++yi) {
        for (int xi = 0; xi < 3; ++xi) {
            targets[idx++] = {
                subjectFeetPos.x + right.x * rLat[xi],
                subjectFeetPos.y + yOff[yi],
                subjectFeetPos.z + right.z * rLat[xi],
            };
        }
    }

    float segMinX = cam_.position.x;
    float segMaxX = cam_.position.x;
    float segMinZ = cam_.position.z;
    float segMaxZ = cam_.position.z;
    for (int i = 0; i < 9; ++i) {
        segMinX = std::min(segMinX, targets[i].x);
        segMaxX = std::max(segMaxX, targets[i].x);
        segMinZ = std::min(segMinZ, targets[i].z);
        segMaxZ = std::max(segMaxZ, targets[i].z);
    }
    segMinX -= 0.8f;
    segMaxX += 0.8f;
    segMinZ -= 0.8f;
    segMaxZ += 0.8f;

    int onsets = 0;
    int restores = 0;
    bool anyActive = false;

    for (SliceBox3D& b : boxes_) {
        const bool enabled = !b.isGateDoor || gatesClosed_;
        if (!enabled || !b.cuttable) continue;
        const bool inBroad =
            !(b.max.x < segMinX || b.min.x > segMaxX || b.max.z < segMinZ || b.min.z > segMaxZ);
        if (!b.cuttingOut && b.alpha >= 0.99f && !inBroad) continue;
        bool hitStrict = false;
        bool hitMargin = false;
        for (int i = 0; i < 9; ++i) {
            const Vector3 seg = vecSub(targets[i], cam_.position);
            const float dist = vecLen(seg);
            if (dist < 0.05f) continue;
            const Vector3 dir = vecScale(seg, 1.0f / dist);
            if (rayIntersectsAABB(cam_.position, dir, dist - 0.05f, b.min, b.max, 0.0f)) {
                hitStrict = true;
                hitMargin = true;
                break;
            }
            if (b.cuttingOut &&
                rayIntersectsAABB(cam_.position, dir, dist - 0.05f, b.min, b.max,
                                  kOcclusionMargin)) {
                hitMargin = true;
            }
        }
        const bool wasCutting = b.cuttingOut;
        if (hitStrict || (b.cuttingOut && hitMargin)) {
            b.cuttingOut = true;
            b.dwellTimer = kOcclusionDwellSec;
            b.alpha = std::max(0.14f, b.alpha - 0.26f);  // <= 0.35 in 3 frames (~50 ms)
        } else if (b.dwellTimer > 0.0f) {
            b.dwellTimer = std::max(0.0f, b.dwellTimer - dt);
        } else {
            b.cuttingOut = false;
            b.alpha = std::min(1.0f, b.alpha + 0.16f);
        }
        if (!wasCutting && b.cuttingOut) ++onsets;
        if (wasCutting && !b.cuttingOut) ++restores;
        if (b.cuttingOut || b.alpha < 0.99f) anyActive = true;
    }

    for (SliceCyl3D& c : cyls_) {
        if (!c.cuttable) continue;
        const bool inBroad = !(c.x + c.radius < segMinX || c.x - c.radius > segMaxX ||
                               c.z + c.radius < segMinZ || c.z - c.radius > segMaxZ);
        if (!c.cuttingOut && c.alpha >= 0.99f && !inBroad) continue;
        bool hitStrict = false;
        bool hitMargin = false;
        for (int i = 0; i < 9; ++i) {
            const Vector3 seg = vecSub(targets[i], cam_.position);
            const float dist = vecLen(seg);
            if (dist < 0.05f) continue;
            const Vector3 dir = vecScale(seg, 1.0f / dist);
            if (rayIntersectsCylinderY(cam_.position, dir, dist - 0.05f, c.x, c.z, c.yMin, c.yMax,
                                       c.radius)) {
                hitStrict = true;
                hitMargin = true;
                break;
            }
            if (c.cuttingOut &&
                rayIntersectsCylinderY(cam_.position, dir, dist - 0.05f, c.x, c.z, c.yMin, c.yMax,
                                       c.radius + kOcclusionMargin)) {
                hitMargin = true;
            }
        }
        const bool wasCutting = c.cuttingOut;
        if (hitStrict || (c.cuttingOut && hitMargin)) {
            c.cuttingOut = true;
            c.dwellTimer = kOcclusionDwellSec;
            c.alpha = std::max(0.14f, c.alpha - 0.26f);
        } else if (c.dwellTimer > 0.0f) {
            c.dwellTimer = std::max(0.0f, c.dwellTimer - dt);
        } else {
            c.cuttingOut = false;
            c.alpha = std::min(1.0f, c.alpha + 0.16f);
        }
        if (!wasCutting && c.cuttingOut) ++onsets;
        if (wasCutting && !c.cuttingOut) ++restores;
        if (c.cuttingOut || c.alpha < 0.99f) anyActive = true;
    }

    // Foreground blocking NPC cutout: identical 9-ray corridor + dwell + ramp.
    if (hasNpc) {
        bool hitStrict = false;
        bool hitMargin = false;
        for (int i = 0; i < 9; ++i) {
            const Vector3 seg = vecSub(targets[i], cam_.position);
            const float dist = vecLen(seg);
            if (dist < 0.05f) continue;
            const Vector3 dir = vecScale(seg, 1.0f / dist);
            if (rayIntersectsCylinderY(cam_.position, dir, dist - 0.05f, npcFeetPos.x, npcFeetPos.z,
                                       npcFeetPos.y, npcFeetPos.y + 1.70f, 0.28f)) {
                hitStrict = true;
                hitMargin = true;
                break;
            }
            if (npcCuttingOut_ &&
                rayIntersectsCylinderY(cam_.position, dir, dist - 0.05f, npcFeetPos.x, npcFeetPos.z,
                                       npcFeetPos.y, npcFeetPos.y + 1.70f,
                                       0.28f + kOcclusionMargin)) {
                hitMargin = true;
            }
        }
        const bool wasCutting = npcCuttingOut_;
        if (hitStrict || (npcCuttingOut_ && hitMargin)) {
            npcCuttingOut_ = true;
            npcDwellTimer_ = kOcclusionDwellSec;
            npcAlpha_ = std::max(0.14f, npcAlpha_ - 0.26f);
        } else if (npcDwellTimer_ > 0.0f) {
            npcDwellTimer_ = std::max(0.0f, npcDwellTimer_ - dt);
        } else {
            npcCuttingOut_ = false;
            npcAlpha_ = std::min(1.0f, npcAlpha_ + 0.16f);
        }
        if (!wasCutting && npcCuttingOut_) ++onsets;
        if (wasCutting && !npcCuttingOut_) ++restores;
        if (npcCuttingOut_ || npcAlpha_ < 0.99f) anyActive = true;
    } else {
        npcCuttingOut_ = false;
        npcDwellTimer_ = 0.0f;
        npcAlpha_ = 1.0f;
    }

    // Measure post-cutout ray visibility (rays blocked only by opaque alpha > 0.35 count as blocked).
    int rawBlocked = 0;
    int visible = 0;
    for (int i = 0; i < 9; ++i) {
        const Vector3 seg = vecSub(targets[i], cam_.position);
        const float dist = vecLen(seg);
        if (dist < 0.05f) {
            ++visible;
            continue;
        }
        const Vector3 dir = vecScale(seg, 1.0f / dist);
        bool hitRaw = false;
        bool hitOpaqueAfterCutout = false;

        for (const SliceBox3D& b : boxes_) {
            const bool enabled = !b.isGateDoor || gatesClosed_;
            if (!enabled) continue;
            if (b.max.x < segMinX || b.min.x > segMaxX || b.max.z < segMinZ || b.min.z > segMaxZ) {
                continue;
            }
            if (rayIntersectsAABB(cam_.position, dir, dist - 0.05f, b.min, b.max, 0.0f)) {
                hitRaw = true;
                if (b.alpha > 0.35f) hitOpaqueAfterCutout = true;
            }
        }
        for (const SliceCyl3D& c : cyls_) {
            if (c.x + c.radius < segMinX || c.x - c.radius > segMaxX ||
                c.z + c.radius < segMinZ || c.z - c.radius > segMaxZ) {
                continue;
            }
            if (rayIntersectsCylinderY(cam_.position, dir, dist - 0.05f, c.x, c.z, c.yMin, c.yMax,
                                       c.radius)) {
                hitRaw = true;
                if (c.alpha > 0.35f) hitOpaqueAfterCutout = true;
            }
        }
        if (hasNpc) {
            if (rayIntersectsCylinderY(cam_.position, dir, dist - 0.05f, npcFeetPos.x, npcFeetPos.z,
                                       npcFeetPos.y, npcFeetPos.y + 1.70f, 0.28f)) {
                hitRaw = true;
                if (npcAlpha_ > 0.35f) hitOpaqueAfterCutout = true;
            }
        }
        if (hitRaw) ++rawBlocked;
        if (!hitOpaqueAfterCutout) ++visible;
    }

    fadingProps_.clear();
    auto recordFading = [&](uint32_t seed, float alpha) {
        if (seed == 0 || alpha >= 0.99f) return;
        for (auto& fp : fadingProps_) {
            if (fp.first == seed) {
                fp.second = std::min(fp.second, alpha);
                return;
            }
        }
        fadingProps_.push_back({seed, alpha});
    };
    for (const SliceBox3D& b : boxes_) recordFading(b.propSeed, b.alpha);
    for (const SliceCyl3D& c : cyls_) recordFading(c.propSeed, c.alpha);

    metrics_.rawBlockedRays = rawBlocked;
    metrics_.visibleRays = visible;
    metrics_.anyCutoutActive = anyActive;
    metrics_.cutoutOnsetCount = onsets;
    metrics_.cutoutRestoreCount = restores;
}

WitnessMetrics WitnessCamera::evaluateFramingAt(Vector3 subjectFeetPos, int viewW, int viewH) const {
    WitnessMetrics m = metrics_;
    const Vector3 headWorld{subjectFeetPos.x, subjectFeetPos.y + kSubjectHeight, subjectFeetPos.z};
    const Vector3 pFeet = projectPoint(subjectFeetPos, cam_, viewW, viewH);
    const Vector3 pHead = projectPoint(headWorld, cam_, viewW, viewH);
    const float hInv = 1.0f / static_cast<float>(std::max(1, viewH));
    m.charHeightFrac = (pFeet.z > 0.01f && pHead.z > 0.01f) ? (pFeet.y - pHead.y) * hInv : 0.0f;
    m.feetAnchorYFrac = (pFeet.z > 0.01f) ? (pFeet.y * hInv) : -1.0f;
    m.inFramingBand = (m.charHeightFrac >= 0.08f && m.charHeightFrac <= 0.16f) &&
                      (m.feetAnchorYFrac >= 0.50f && m.feetAnchorYFrac <= 0.85f);
    m.isLowAngle = (cam_.position.y < subjectFeetPos.y + kSubjectHeight) ||
                   (cam_.target.y >= cam_.position.y);
    m.fovYDeg = cam_.fovy;
    m.fovSnapped = std::fabs(cam_.fovy - prevFov_) > 1e-4f;
    m.insideSolid = pointInsideAnySolid(cam_.position, 0.0f);
    m.nearPlaneClip = nearPlaneIntersectsSolid(viewW, viewH);
    m.outsideAirVolume = (cam_.position.y < groundAt(cam_.position.x, cam_.position.z) + 0.05f);
    m.finiteOk = isFiniteVec(cam_.position) && isFiniteVec(cam_.target);
    return m;
}

void WitnessCamera::update(float dt, Vector3 subjectFeetPos, float manualYawAxis,
                           bool hasNpc, Vector3 npcFeetPos, float mouseYawDeltaDeg,
                           bool autoFollowHeading, Vector3 moveVelXZ) {
    if (!initialized_) {
        reset(subjectFeetPos, yawDeg_);
        return;
    }
    const float safeDt = std::max(1e-4f, dt);

    // Rate-limited yaw (strictly <= kMaxYawSpeedDeg for automated/auto-follow;
    // direct mouse orbit applies immediately for responsive interactive feel).
    const float prevYaw = yawDeg_;
    if (std::fabs(mouseYawDeltaDeg) > 1e-4f) {
        desiredYawDeg_ = wrapDeg180(desiredYawDeg_ + mouseYawDeltaDeg);
        const float mAlpha = 1.0f - std::exp(-18.0f * safeDt);
        yawDeg_ = wrapDeg180(yawDeg_ + wrapDeg180(desiredYawDeg_ - yawDeg_) * mAlpha);
    } else {
        if (std::fabs(manualYawAxis) > 0.01f) {
            desiredYawDeg_ = wrapDeg180(desiredYawDeg_ + manualYawAxis * kMaxYawSpeedDeg * safeDt);
        } else if (autoFollowHeading) {
            const float spd2 = moveVelXZ.x * moveVelXZ.x + moveVelXZ.z * moveVelXZ.z;
            if (spd2 > 0.64f) {
                // Place camera behind player's travel direction (-moveVelXZ).
                const float targetYaw =
                    std::atan2(-moveVelXZ.x, -moveVelXZ.z) * (180.0f / kPi);
                const float err = wrapDeg180(targetYaw - desiredYawDeg_);
                desiredYawDeg_ = wrapDeg180(desiredYawDeg_ + err * std::min(1.0f, 1.4f * safeDt));
            }
        }
        const float dyaw = wrapDeg180(desiredYawDeg_ - yawDeg_);
        const float maxStepYaw = kMaxYawSpeedDeg * safeDt;
        yawDeg_ = wrapDeg180(yawDeg_ + std::clamp(dyaw, -maxStepYaw, maxStepYaw));
    }
    const float actualYawSpeed = std::fabs(wrapDeg180(yawDeg_ - prevYaw)) / safeDt;

    const bool subjectIndoors = insideProofHallInterior(subjectFeetPos.x, subjectFeetPos.z, -0.15);
    indoorMode_ = subjectIndoors;
    const float boomAlpha = 1.0f - std::exp(-5.5f * safeDt);
    const float targetBoom = subjectIndoors ? 5.2f : boomDist_;
    const float targetHeight = subjectIndoors ? 3.15f : camHeightOffset_;
    activeBoom_ += (targetBoom - activeBoom_) * boomAlpha;
    activeHeight_ += (targetHeight - activeHeight_) * boomAlpha;

    const float r = yawDeg_ * kDeg2Rad;
    const Vector3 desiredOffset{std::sin(r) * activeBoom_, activeHeight_, std::cos(r) * activeBoom_};
    const Vector3 anchor{subjectFeetPos.x, subjectFeetPos.y + kSubjectPelvisY, subjectFeetPos.z};
    Vector3 rawDesired = vecAdd(subjectFeetPos, desiredOffset);
    if (subjectIndoors) {
        const float maxCeilY = kTerraceY + kProofHall.ceilingH - 0.45f;
        const float minAirY = subjectFeetPos.y + kSubjectHeight + 0.55f;
        rawDesired.y = std::clamp(rawDesired.y, minAirY, maxCeilY);
        const Vector3 seg = vecSub(rawDesired, anchor);
        const float segLen = vecLen(seg);
        if (segLen > 0.2f) {
            const Vector3 dir = vecScale(seg, 1.0f / segLen);
            float bestT = segLen;
            for (const SliceBox3D& b : boxes_) {
                if (!b.solid || (b.isGateDoor && !gatesClosed_)) continue;
                float tHit = 0.0f;
                if (rayIntersectsAABB(anchor, dir, bestT, b.min, b.max, kWallClearance + 0.05f,
                                      &tHit)) {
                    bestT = std::min(bestT, tHit);
                }
            }
            if (bestT < segLen) {
                rawDesired = vecAdd(anchor, vecScale(dir, std::max(1.8f, bestT - 0.15f)));
            }
        }
    }
    const Vector3 prevPos = cam_.position;
    const bool camIndoors = insideProofHallInterior(prevPos.x, prevPos.z, 0.05);
    Vector3 resolvedPos = resolveCollision(rawDesired, anchor);

    // Smooth doorway glide: when camera and subject are on opposite sides of the
    // ProofHall wall, guide through the physical East doorway instead of clipping.
    if (subjectIndoors != camIndoors) {
        const Vector3 seg = vecSub(rawDesired, prevPos);
        const float segLen = vecLen(seg);
        bool blockedByHallWall = false;
        if (segLen > 0.05f) {
            const Vector3 dir = vecScale(seg, 1.0f / segLen);
            const size_t wallCount = std::min<size_t>(6, boxes_.size());
            for (size_t bi = 0; bi < wallCount; ++bi) {
                const SliceBox3D& b = boxes_[bi];
                if (!b.solid) continue;
                float tHit = 0.0f;
                if (rayIntersectsAABB(prevPos, dir, segLen, b.min, b.max, kWallClearance, &tHit)) {
                    blockedByHallWall = true;
                    break;
                }
            }
        }
        if (blockedByHallWall) {
            const float doorY = kTerraceY + 2.40f;
            if (std::fabs(prevPos.z - 98.0f) > 0.45f || prevPos.y > kTerraceY + 2.48f) {
                resolvedPos = {camIndoors ? -7.95f : -6.45f, doorY, 98.0f};
            } else {
                resolvedPos = {subjectIndoors ? -8.10f : -6.30f, doorY, 98.0f};
            }
        }
    }

    // Smooth critically damped follow with strict per-frame step clamp (< 0.15 m gate).
    const float followAlpha = 1.0f - std::exp(-9.0f * safeDt);
    Vector3 nextPos{
        prevPos.x + (resolvedPos.x - prevPos.x) * followAlpha,
        prevPos.y + (resolvedPos.y - prevPos.y) * followAlpha,
        prevPos.z + (resolvedPos.z - prevPos.z) * followAlpha,
    };
    const Vector3 delta = vecSub(nextPos, prevPos);
    const float dist = vecLen(delta);
    if (dist > kMaxCamStepPerFrame) {
        nextPos = vecAdd(prevPos, vecScale(delta, kMaxCamStepPerFrame / dist));
    }
    // Final safety guarantee: never step into solid geometry.
    if (pointInsideAnySolid(nextPos, kWallClearance)) {
        const Vector3 fullDelta = vecSub(nextPos, prevPos);
        auto tryAxis = [&](Vector3 cand) {
            const Vector3 d = vecSub(cand, prevPos);
            const float l = vecLen(d);
            if (l > kMaxCamStepPerFrame) {
                cand = vecAdd(prevPos, vecScale(d, kMaxCamStepPerFrame / l));
            }
            return cand;
        };
        const Vector3 candX = tryAxis({prevPos.x + fullDelta.x, prevPos.y, prevPos.z});
        const Vector3 candY = tryAxis({prevPos.x, prevPos.y + fullDelta.y, prevPos.z});
        const Vector3 candZ = tryAxis({prevPos.x, prevPos.y, prevPos.z + fullDelta.z});
        if (!pointInsideAnySolid(candX, kWallClearance)) {
            nextPos = candX;
        } else if (!pointInsideAnySolid(candY, kWallClearance)) {
            nextPos = candY;
        } else if (!pointInsideAnySolid(candZ, kWallClearance)) {
            nextPos = candZ;
        } else {
            nextPos = resolveCollision(nextPos, anchor);
            const Vector3 safeDelta = vecSub(nextPos, prevPos);
            const float safeDist = vecLen(safeDelta);
            if (safeDist > kMaxCamStepPerFrame) {
                nextPos = vecAdd(prevPos, vecScale(safeDelta, kMaxCamStepPerFrame / safeDist));
            }
        }
        if (pointInsideAnySolid(nextPos, 0.0f)) {
            nextPos = prevPos;
        }
    }

    const Vector3 desiredTarget{
        subjectFeetPos.x,
        subjectFeetPos.y + targetHeightOffset_,
        subjectFeetPos.z,
    };
    Vector3 nextTarget{
        cam_.target.x + (desiredTarget.x - cam_.target.x) * followAlpha,
        cam_.target.y + (desiredTarget.y - cam_.target.y) * followAlpha,
        cam_.target.z + (desiredTarget.z - cam_.target.z) * followAlpha,
    };
    // Guarantee downward pitch at all times (Q8: zero low-angle frames).
    if (nextTarget.y >= nextPos.y - 0.15f) nextTarget.y = nextPos.y - 0.15f;

    cam_.position = nextPos;
    cam_.target = nextTarget;
    cam_.fovy = kFovYDeg;

    const float stepDist = vecLen(vecSub(cam_.position, prevPos));

    updateOcclusion(safeDt, subjectFeetPos, hasNpc, npcFeetPos);
    const WitnessMetrics fm = evaluateFramingAt(subjectFeetPos, viewW_, viewH_);
    metrics_.charHeightFrac = fm.charHeightFrac;
    metrics_.feetAnchorYFrac = fm.feetAnchorYFrac;
    metrics_.inFramingBand = fm.inFramingBand;
    metrics_.isLowAngle = fm.isLowAngle;
    metrics_.yawDeg = yawDeg_;
    metrics_.yawSpeedDeg = actualYawSpeed;
    metrics_.stepDist = stepDist;
    metrics_.fovYDeg = cam_.fovy;
    metrics_.fovSnapped = fm.fovSnapped;
    metrics_.insideSolid = fm.insideSolid;
    metrics_.nearPlaneClip = fm.nearPlaneClip;
    metrics_.outsideAirVolume = fm.outsideAirVolume;
    metrics_.finiteOk = fm.finiteOk;
    prevFov_ = cam_.fovy;
}

void WitnessCamera::updateInteractive(float dt, Vector3 subjectFeetPos,
                                      const InteractiveCameraInput& input) {
    if (!initialized_) {
        reset(subjectFeetPos, yawDeg_);
        activeBoom_ = indoorMode_ ? std::min(userBoomDist_, 5.2f) : userBoomDist_;
    }
    const float safeDt = std::max(1e-4f, dt);

    // 1. Responsive 360° yaw (mouse + Z/X + Arrows) with smooth lock-on assist when idle.
    const float prevYaw = yawDeg_;
    const bool manualYaw =
        std::fabs(input.mouseYawDeltaDeg) > 1e-4f || std::fabs(input.keyYawAxis) > 0.01f;
    if (manualYaw) {
        desiredYawDeg_ =
            wrapDeg180(desiredYawDeg_ + input.mouseYawDeltaDeg + input.keyYawAxis * 95.0f * safeDt);
    } else if (input.hasLockTarget) {
        const float targetYaw =
            std::atan2(subjectFeetPos.x - input.lockTargetPos.x,
                       subjectFeetPos.z - input.lockTargetPos.z) *
            (180.0f / kPi);
        const float err = wrapDeg180(targetYaw - desiredYawDeg_);
        desiredYawDeg_ = wrapDeg180(desiredYawDeg_ + err * std::min(1.0f, 5.5f * safeDt));
    }
    const float rotAlpha = 1.0f - std::exp(-22.0f * safeDt);
    yawDeg_ = wrapDeg180(yawDeg_ + wrapDeg180(desiredYawDeg_ - yawDeg_) * rotAlpha);
    const float actualYawSpeed = std::fabs(wrapDeg180(yawDeg_ - prevYaw)) / safeDt;

    // 2. Smooth vertical pitch orbit clamped cleanly in [10°, 52°].
    desiredPitchDeg_ = std::clamp(
        desiredPitchDeg_ + input.mousePitchDeltaDeg + input.keyPitchAxis * 55.0f * safeDt,
        10.0f, 52.0f);
    pitchDeg_ += (desiredPitchDeg_ - pitchDeg_) * rotAlpha;

    // 3. Scroll-wheel zoom with automatic indoor pull-in.
    userBoomDist_ = std::clamp(userBoomDist_ - input.zoomDelta * 1.15f, 4.5f, 18.0f);
    const bool subjectIndoors = insideProofHallInterior(subjectFeetPos.x, subjectFeetPos.z, -0.15);
    indoorMode_ = subjectIndoors;
    const float targetBoom = subjectIndoors ? std::min(userBoomDist_, 5.2f) : userBoomDist_;
    const float zoomAlpha = 1.0f - std::exp(-10.0f * safeDt);
    activeBoom_ += (targetBoom - activeBoom_) * zoomAlpha;

    // 4. Spherical orbit position around subject shoulder/chest anchor.
    const Vector3 anchor{subjectFeetPos.x, subjectFeetPos.y + 1.35f, subjectFeetPos.z};
    const float yawRad = yawDeg_ * kDeg2Rad;
    const float pitchRad = pitchDeg_ * kDeg2Rad;
    const float horiz = activeBoom_ * std::cos(pitchRad);
    const float vert = activeBoom_ * std::sin(pitchRad);
    Vector3 rawDesired{
        anchor.x + std::sin(yawRad) * horiz,
        anchor.y + vert,
        anchor.z + std::cos(yawRad) * horiz,
    };
    if (subjectIndoors) {
        const float maxCeilY = kTerraceY + kProofHall.ceilingH - 0.45f;
        const float minAirY = subjectFeetPos.y + 1.85f;
        rawDesired.y = std::clamp(rawDesired.y, minAirY, maxCeilY);
    }
    const float rawGroundY = groundAt(rawDesired.x, rawDesired.z);
    if (rawDesired.y < rawGroundY + 0.55f) rawDesired.y = rawGroundY + 0.55f;

    // 5. Spring-arm ray pull-in against solid walls, gates, cliffs, and pillars.
    Vector3 resolvedPos = rawDesired;
    const Vector3 armVec = vecSub(rawDesired, anchor);
    const float armLen = vecLen(armVec);
    if (armLen > 0.2f) {
        const Vector3 dir = vecScale(armVec, 1.0f / armLen);
        float bestT = armLen;
        for (const SliceBox3D& b : boxes_) {
            if (!b.solid || (b.isGateDoor && !gatesClosed_)) continue;
            float tHit = 0.0f;
            if (rayIntersectsAABB(anchor, dir, bestT, b.min, b.max, kWallClearance, &tHit)) {
                bestT = std::min(bestT, tHit);
            }
        }
        for (const SliceCyl3D& c : cyls_) {
            if (!c.solid) continue;
            float tHit = 0.0f;
            if (rayIntersectsCylinderY(anchor, dir, bestT, c.x, c.z, c.yMin, c.yMax,
                                       c.radius + kWallClearance, &tHit)) {
                bestT = std::min(bestT, tHit);
            }
        }
        if (bestT < armLen) {
            resolvedPos = vecAdd(anchor, vecScale(dir, std::max(1.6f, bestT - kWallClearance)));
        }
    }
    const float resGroundY = groundAt(resolvedPos.x, resolvedPos.z);
    if (resolvedPos.y < resGroundY + 0.55f) resolvedPos.y = resGroundY + 0.55f;
    if (pointInsideAnySolid(resolvedPos, kWallClearance)) {
        resolvedPos = resolveCollision(resolvedPos, anchor);
    }

    // 6. Crisp exponential follow (no 0.135 m/frame clamp so mouse orbit feels instant).
    const Vector3 prevPos = cam_.position;
    const float followAlpha = 1.0f - std::exp(-18.0f * safeDt);
    Vector3 nextPos{
        prevPos.x + (resolvedPos.x - prevPos.x) * followAlpha,
        prevPos.y + (resolvedPos.y - prevPos.y) * followAlpha,
        prevPos.z + (resolvedPos.z - prevPos.z) * followAlpha,
    };
    const float nextGroundY = groundAt(nextPos.x, nextPos.z);
    if (nextPos.y < nextGroundY + 0.55f) nextPos.y = nextGroundY + 0.55f;
    if (pointInsideAnySolid(nextPos, 0.0f)) nextPos = resolvedPos;

    const Vector3 desiredTarget{
        subjectFeetPos.x,
        subjectFeetPos.y + (subjectIndoors ? 1.45f : 1.75f),
        subjectFeetPos.z,
    };
    Vector3 nextTarget{
        cam_.target.x + (desiredTarget.x - cam_.target.x) * followAlpha,
        cam_.target.y + (desiredTarget.y - cam_.target.y) * followAlpha,
        cam_.target.z + (desiredTarget.z - cam_.target.z) * followAlpha,
    };
    if (nextTarget.y >= nextPos.y - 0.15f) nextTarget.y = nextPos.y - 0.15f;

    cam_.position = nextPos;
    cam_.target = nextTarget;
    cam_.fovy = kFovYDeg;

    const float stepDist = vecLen(vecSub(cam_.position, prevPos));
    updateOcclusion(safeDt, subjectFeetPos, false, {0.0f, 0.0f, 0.0f});
    const WitnessMetrics fm = evaluateFramingAt(subjectFeetPos, viewW_, viewH_);
    metrics_.charHeightFrac = fm.charHeightFrac;
    metrics_.feetAnchorYFrac = fm.feetAnchorYFrac;
    metrics_.inFramingBand = fm.inFramingBand;
    metrics_.isLowAngle = fm.isLowAngle;
    metrics_.yawDeg = yawDeg_;
    metrics_.yawSpeedDeg = actualYawSpeed;
    metrics_.stepDist = stepDist;
    metrics_.fovYDeg = cam_.fovy;
    metrics_.fovSnapped = fm.fovSnapped;
    metrics_.insideSolid = fm.insideSolid;
    metrics_.nearPlaneClip = fm.nearPlaneClip;
    metrics_.outsideAirVolume = fm.outsideAirVolume;
    metrics_.finiteOk = fm.finiteOk;
    prevFov_ = cam_.fovy;
}

}  // namespace re::witness
