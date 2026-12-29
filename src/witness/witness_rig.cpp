#include "witness/witness_rig.hpp"

#include <algorithm>
#include <cmath>

namespace re::witness {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDeg2Rad = kPi / 180.0f;

Vector3 vAdd(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector3 vScale(Vector3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }

float lerpf_(float a, float b, float t) { return a + (b - a) * t; }

Color shadeColor(Color c, float s) {
    return {
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.r * s), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.g * s), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.b * s), 0, 255)),
        c.a,
    };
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
    return {cp, r, u, f};
}

Matrix Frame3D::boxMatrix(Vector3 localOffset, Vector3 size) const {
    const Vector3 wc = toWorld(localOffset);
    // Column 2 uses -fwd so det([right, up, -fwd]) = +1 (valid winding & normals).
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

void PlayerRigState::update(const Player& pl, float dt, double worldTime) {
    const float safeDt = std::clamp(dt, 0.001f, 0.05f);
    const float breath = std::sin(static_cast<float>(worldTime) * 2.2f);
    const float speed = std::sqrt(pl.vel.x * pl.vel.x + pl.vel.y * pl.vel.y);
    const float speedRatio = std::clamp(speed / 5.3f, 0.0f, 1.0f);
    const float stride = std::sin(pl.stepPhase);
    const float strideOpp = -stride;
    const float strideAbs = std::fabs(std::cos(pl.stepPhase));

    // Baseline dark-xianxia poised sabre guard stance.
    float tHipY = 0.90f + breath * 0.014f;
    float tHipPitch = 0.0f;
    float tHipRoll = 0.0f;
    float tTorsoPitch = 6.0f + breath * 1.3f;
    float tTorsoYaw = -7.0f;
    float tTorsoRoll = 0.0f;
    float tHeadPitch = -4.0f;
    float tLThigh = -4.0f;
    float tLShin = 8.0f;
    float tRThigh = 4.0f;
    float tRShin = 8.0f;
    float tLArmPitch = -22.0f + breath * 1.2f;
    float tLArmRoll = -14.0f;
    float tLForePitch = -56.0f;
    float tRArmPitch = -14.0f + breath * 1.0f;
    float tRArmRoll = 20.0f;
    float tRForePitch = -48.0f;
    float tSwordPitch = -32.0f;
    float tCapePitch = 12.0f + breath * 2.5f;

    if (pl.hp <= 0.0f) {
        tHipY = 0.22f;
        tHipPitch = 84.0f;
        tTorsoPitch = 8.0f;
        tLArmPitch = -10.0f;
        tRArmPitch = 10.0f;
        tCapePitch = 4.0f;
    } else if (pl.rolling) {
        const float u = std::clamp(pl.rollT / std::max(0.05f, pl.rollDur), 0.0f, 1.0f);
        const float surge = std::sin(u * kPi);
        tHipY = lerpf_(0.78f, 0.68f, surge);
        tHipRoll = 8.0f * pl.rollSign * surge;
        tTorsoPitch = 36.0f + 12.0f * surge;
        tTorsoYaw = -16.0f * pl.rollSign * surge;
        tHeadPitch = -24.0f;
        tLThigh = -36.0f;
        tLShin = 46.0f;
        tRThigh = 42.0f;
        tRShin = 20.0f;
        tLArmPitch = -32.0f;
        tLForePitch = -72.0f;
        tRArmPitch = 38.0f;
        tRArmRoll = 26.0f;
        tRForePitch = -22.0f;
        tSwordPitch = 50.0f;
        tCapePitch = 76.0f + 14.0f * surge;
    } else if (pl.attackAnim > 0.0f) {
        const float p =
            1.0f - std::clamp(pl.attackAnim / std::max(0.05f, pl.attackAnimDur), 0.0f, 1.0f);
        if (p < 0.30f) {
            const float s = p / 0.30f;
            tHipY = lerpf_(0.90f, 0.84f, s);
            tTorsoPitch = lerpf_(6.0f, 14.0f, s);
            tTorsoYaw = lerpf_(-7.0f, -38.0f, s);
            tRArmPitch = lerpf_(-14.0f, -68.0f, s);
            tRArmRoll = lerpf_(20.0f, 44.0f, s);
            tRForePitch = lerpf_(-48.0f, -24.0f, s);
            tSwordPitch = lerpf_(-32.0f, -48.0f, s);
            tCapePitch = lerpf_(12.0f, 34.0f, s);
        } else if (p < 0.65f) {
            const float s = (p - 0.30f) / 0.35f;
            tHipY = 0.82f;
            tTorsoPitch = lerpf_(14.0f, 24.0f, s);
            tTorsoYaw = lerpf_(-38.0f, 46.0f, s);
            tRArmPitch = lerpf_(-68.0f, 22.0f, s);
            tRArmRoll = lerpf_(44.0f, -24.0f, s);
            tRForePitch = lerpf_(-24.0f, -14.0f, s);
            tSwordPitch = lerpf_(-48.0f, 34.0f, s);
            tLThigh = 24.0f;
            tRThigh = -24.0f;
            tCapePitch = 46.0f;
        } else {
            const float s = (p - 0.65f) / 0.35f;
            tHipY = lerpf_(0.82f, 0.90f, s);
            tTorsoPitch = lerpf_(24.0f, 6.0f, s);
            tTorsoYaw = lerpf_(46.0f, -7.0f, s);
            tRArmPitch = lerpf_(22.0f, -14.0f, s);
            tRArmRoll = lerpf_(-24.0f, 20.0f, s);
            tRForePitch = lerpf_(-14.0f, -48.0f, s);
            tSwordPitch = lerpf_(34.0f, -32.0f, s);
            tCapePitch = lerpf_(46.0f, 12.0f, s);
        }
    } else if (pl.blocking) {
        tHipY = 0.83f;
        tTorsoPitch = 12.0f;
        tTorsoYaw = 18.0f;
        tLThigh = -16.0f;
        tLShin = 26.0f;
        tRThigh = 14.0f;
        tRShin = 22.0f;
        tLArmPitch = -48.0f;
        tLArmRoll = 12.0f;
        tLForePitch = -76.0f;
        tRArmPitch = -56.0f;
        tRArmRoll = -12.0f;
        tRForePitch = -64.0f;
        tSwordPitch = -18.0f;
        tCapePitch = 20.0f;
    } else if (pl.moving && speedRatio > 0.08f) {
        const float swing = 34.0f * speedRatio;
        tHipY = 0.89f - (1.0f - strideAbs) * 0.055f * speedRatio;
        tTorsoPitch = 12.0f * speedRatio;
        tTorsoYaw = -4.0f + stride * 7.5f * speedRatio;
        tHeadPitch = -8.0f * speedRatio;
        tLThigh = stride * swing;
        tRThigh = strideOpp * swing;
        tLShin = std::max(6.0f, -stride * 34.0f * speedRatio + 10.0f);
        tRShin = std::max(6.0f, -strideOpp * 34.0f * speedRatio + 10.0f);
        tLArmPitch = -22.0f + strideOpp * 16.0f * speedRatio;
        tLForePitch = -62.0f;
        tRArmPitch = -12.0f + stride * 12.0f * speedRatio;
        tRArmRoll = 22.0f;
        tRForePitch = -50.0f;
        tSwordPitch = -26.0f;
        tCapePitch = 20.0f + 22.0f * speedRatio + strideAbs * 6.0f;
    }

    if (!initialized) {
        initialized = true;
        hipY = tHipY;
        hipPitch = tHipPitch;
        hipRoll = tHipRoll;
        torsoPitch = tTorsoPitch;
        torsoYaw = tTorsoYaw;
        torsoRoll = tTorsoRoll;
        headPitch = tHeadPitch;
        lThigh = tLThigh;
        lShin = tLShin;
        rThigh = tRThigh;
        rShin = tRShin;
        lArmPitch = tLArmPitch;
        lArmRoll = tLArmRoll;
        lForePitch = tLForePitch;
        rArmPitch = tRArmPitch;
        rArmRoll = tRArmRoll;
        rForePitch = tRForePitch;
        swordPitch = tSwordPitch;
        capePitch = tCapePitch;
        return;
    }

    const float kBody = pl.rolling ? (1.0f - std::exp(-24.0f * safeDt))
                                   : (1.0f - std::exp(-16.0f * safeDt));
    const float kLimb = 1.0f - std::exp(-18.0f * safeDt);
    const float kCape = 1.0f - std::exp(-10.0f * safeDt);

    hipY = lerpf_(hipY, tHipY, kBody);
    hipPitch = lerpf_(hipPitch, tHipPitch, kBody);
    hipRoll = lerpf_(hipRoll, tHipRoll, kBody);
    torsoPitch = lerpf_(torsoPitch, tTorsoPitch, kLimb);
    torsoYaw = lerpf_(torsoYaw, tTorsoYaw, kLimb);
    torsoRoll = lerpf_(torsoRoll, tTorsoRoll, kLimb);
    headPitch = lerpf_(headPitch, tHeadPitch, kLimb);
    lThigh = lerpf_(lThigh, tLThigh, kLimb);
    lShin = lerpf_(lShin, tLShin, kLimb);
    rThigh = lerpf_(rThigh, tRThigh, kLimb);
    rShin = lerpf_(rShin, tRShin, kLimb);
    lArmPitch = lerpf_(lArmPitch, tLArmPitch, kLimb);
    lArmRoll = lerpf_(lArmRoll, tLArmRoll, kLimb);
    lForePitch = lerpf_(lForePitch, tLForePitch, kLimb);
    rArmPitch = lerpf_(rArmPitch, tRArmPitch, kLimb);
    rArmRoll = lerpf_(rArmRoll, tRArmRoll, kLimb);
    rForePitch = lerpf_(rForePitch, tRForePitch, kLimb);
    swordPitch = lerpf_(swordPitch, tSwordPitch, kLimb);
    capePitch = lerpf_(capePitch, tCapePitch, kCape);
}

void PlayerRigState::draw(const RigBoxDrawFn& drawBox, const Player& pl, float groundY,
                          float cutoutAlpha) const {
    // Dark-xianxia muted mineral & ink palette (zero neon glow).
    Color robeDark{30, 42, 46, 255};
    Color robeMid{46, 64, 68, 255};
    Color robeLight{64, 84, 88, 255};
    Color cloakCol{28, 36, 40, 255};
    Color sashCol{148, 52, 44, 255};  // restrained cinnabar seal accent
    Color skin{190, 166, 144, 255};
    Color hair{24, 24, 28, 255};
    Color leather{62, 46, 34, 255};
    Color bladeSteel{188, 198, 204, 255};
    Color guardBrass{172, 144, 88, 255};

    if (pl.hurtFlash > 0.25f) {
        robeMid = shadeColor({186, 72, 62, 255}, 0.85f);
        robeLight = {216, 108, 96, 255};
    }

    const Frame3D root = Frame3D::fromPosFacing(
        {static_cast<float>(pl.pos.x), groundY, static_cast<float>(pl.pos.z)}, pl.facing);
    const Frame3D hips = root.child({0.0f, hipY, 0.0f}, hipPitch, 0.0f, hipRoll);
    drawBox(hips.boxMatrix({0.0f, 0.0f, 0.0f}, {0.34f, 0.16f, 0.24f}), robeDark, cutoutAlpha);
    drawBox(hips.boxMatrix({0.0f, -0.10f, 0.0f}, {0.38f, 0.14f, 0.28f}), robeMid, cutoutAlpha);

    const Frame3D torso = hips.child({0.0f, 0.08f, 0.0f}, torsoPitch, torsoYaw, torsoRoll);
    drawBox(torso.boxMatrix({0.0f, 0.24f, 0.0f}, {0.42f, 0.48f, 0.26f}), robeMid, cutoutAlpha);
    drawBox(torso.boxMatrix({0.0f, 0.42f, 0.02f}, {0.46f, 0.11f, 0.28f}), robeLight, cutoutAlpha);
    drawBox(torso.boxMatrix({0.0f, 0.03f, 0.0f}, {0.40f, 0.09f, 0.27f}), sashCol, cutoutAlpha);

    // Head + dark hair + topknot.
    const Frame3D head = torso.child({0.0f, 0.50f, 0.02f}, headPitch, 0.0f, 0.0f);
    drawBox(head.boxMatrix({0.0f, 0.13f, 0.0f}, {0.22f, 0.24f, 0.23f}), skin, cutoutAlpha);
    drawBox(head.boxMatrix({0.0f, 0.24f, -0.02f}, {0.24f, 0.09f, 0.25f}), hair, cutoutAlpha);
    drawBox(head.boxMatrix({0.0f, 0.30f, -0.03f}, {0.09f, 0.09f, 0.09f}), hair, cutoutAlpha);

    // Two-segment flowing back cloak.
    const Frame3D capeTop = torso.child({0.0f, 0.45f, -0.15f}, capePitch, 0.0f, 0.0f);
    drawBox(capeTop.boxMatrix({0.0f, -0.22f, 0.0f}, {0.42f, 0.44f, 0.04f}), cloakCol, cutoutAlpha);
    const Frame3D capeBot = capeTop.child({0.0f, -0.44f, 0.0f}, capePitch * 0.45f, 0.0f, 0.0f);
    drawBox(capeBot.boxMatrix({0.0f, -0.18f, 0.0f}, {0.46f, 0.36f, 0.035f}), cloakCol,
            cutoutAlpha);

    // Left arm.
    const Frame3D lSh = torso.child({-0.27f, 0.41f, 0.0f}, lArmPitch, 0.0f, lArmRoll);
    drawBox(lSh.boxMatrix({0.0f, -0.13f, 0.0f}, {0.13f, 0.28f, 0.13f}), robeDark, cutoutAlpha);
    const Frame3D lFo = lSh.child({0.0f, -0.27f, 0.0f}, lForePitch, 0.0f, 0.0f);
    drawBox(lFo.boxMatrix({0.0f, -0.12f, 0.0f}, {0.11f, 0.25f, 0.11f}), robeLight, cutoutAlpha);

    // Right arm + Crescent Sabre.
    const Frame3D rSh = torso.child({0.27f, 0.41f, 0.0f}, rArmPitch, 0.0f, rArmRoll);
    drawBox(rSh.boxMatrix({0.0f, -0.13f, 0.0f}, {0.13f, 0.28f, 0.13f}), robeDark, cutoutAlpha);
    const Frame3D rFo = rSh.child({0.0f, -0.27f, 0.0f}, rForePitch, 0.0f, 0.0f);
    drawBox(rFo.boxMatrix({0.0f, -0.12f, 0.0f}, {0.11f, 0.25f, 0.11f}), robeLight, cutoutAlpha);

    const Frame3D hand = rFo.child({0.0f, -0.25f, 0.03f}, swordPitch, 0.0f, 0.0f);
    drawBox(hand.boxMatrix({0.0f, 0.0f, -0.02f}, {0.045f, 0.045f, 0.24f}), leather, cutoutAlpha);
    drawBox(hand.boxMatrix({0.0f, 0.0f, 0.11f}, {0.20f, 0.045f, 0.045f}), guardBrass, cutoutAlpha);
    drawBox(hand.boxMatrix({0.0f, 0.0f, 0.62f}, {0.032f, 0.075f, 1.00f}), bladeSteel, cutoutAlpha);

    // Articulated legs + boots.
    const Frame3D lTh = hips.child({-0.11f, -0.06f, 0.0f}, lThigh, 0.0f, 0.0f);
    drawBox(lTh.boxMatrix({0.0f, -0.20f, 0.0f}, {0.14f, 0.40f, 0.15f}), robeDark, cutoutAlpha);
    const Frame3D lSn = lTh.child({0.0f, -0.40f, 0.0f}, lShin, 0.0f, 0.0f);
    drawBox(lSn.boxMatrix({0.0f, -0.19f, 0.0f}, {0.12f, 0.38f, 0.13f}), robeMid, cutoutAlpha);
    drawBox(lSn.boxMatrix({0.0f, -0.39f, 0.05f}, {0.13f, 0.09f, 0.22f}), leather, cutoutAlpha);

    const Frame3D rTh = hips.child({0.11f, -0.06f, 0.0f}, rThigh, 0.0f, 0.0f);
    drawBox(rTh.boxMatrix({0.0f, -0.20f, 0.0f}, {0.14f, 0.40f, 0.15f}), robeDark, cutoutAlpha);
    const Frame3D rSn = rTh.child({0.0f, -0.40f, 0.0f}, rShin, 0.0f, 0.0f);
    drawBox(rSn.boxMatrix({0.0f, -0.19f, 0.0f}, {0.12f, 0.38f, 0.13f}), robeMid, cutoutAlpha);
    drawBox(rSn.boxMatrix({0.0f, -0.39f, 0.05f}, {0.13f, 0.09f, 0.22f}), leather, cutoutAlpha);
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
    const Frame3D torso = hips.child({0.0f, 0.07f * sc, 0.0f}, v.walking ? 6.0f : 2.0f);
    drawBox(torso.boxMatrix({0.0f, 0.24f * sc, 0.0f}, {0.40f * sc, 0.48f * sc, 0.24f * sc}),
            robe, cutoutAlpha);
    drawBox(torso.boxMatrix({0.0f, 0.04f * sc, 0.0f}, {0.42f * sc, 0.09f * sc, 0.26f * sc}),
            trim, cutoutAlpha);

    const Frame3D head = torso.child({0.0f, 0.49f * sc, 0.0f});
    drawBox(head.boxMatrix({0.0f, 0.12f * sc, 0.0f}, {0.20f * sc, 0.22f * sc, 0.21f * sc}),
            skin, cutoutAlpha);
    drawBox(head.boxMatrix({0.0f, 0.22f * sc, 0.0f}, {0.23f * sc, 0.08f * sc, 0.23f * sc}),
            hair, cutoutAlpha);

    const Frame3D lArm = torso.child({-0.25f * sc, 0.39f * sc, 0.0f}, -swing * 0.7f, 0.0f, -10.0f);
    drawBox(lArm.boxMatrix({0.0f, -0.22f * sc, 0.0f}, {0.11f * sc, 0.46f * sc, 0.11f * sc}),
            shadeColor(robe, 0.88f), cutoutAlpha);
    const Frame3D rArm = torso.child({0.25f * sc, 0.39f * sc, 0.0f}, swing * 0.7f, 0.0f, 10.0f);
    drawBox(rArm.boxMatrix({0.0f, -0.22f * sc, 0.0f}, {0.11f * sc, 0.46f * sc, 0.11f * sc}),
            shadeColor(robe, 0.88f), cutoutAlpha);

    if (v.role == static_cast<uint8_t>(VillagerRole::Guard)) {
        drawBox(rArm.boxMatrix({0.02f * sc, -0.28f * sc, 0.26f * sc},
                               {0.04f, 0.04f, 1.35f * sc}),
                {78, 62, 48, 255}, cutoutAlpha);
    } else if (v.role == static_cast<uint8_t>(VillagerRole::Lumberjack)) {
        // Wooden-hafted woodcutter's axe with forged iron blade.
        drawBox(rArm.boxMatrix({0.02f * sc, -0.26f * sc, 0.24f * sc},
                               {0.04f, 0.04f, 0.92f * sc}),
                {82, 60, 42, 255}, cutoutAlpha);
        drawBox(rArm.boxMatrix({0.02f * sc, -0.26f * sc, 0.62f * sc},
                               {0.20f * sc, 0.055f, 0.16f * sc}),
                {148, 154, 158, 255}, cutoutAlpha);
    }

    const Frame3D lLeg = hips.child({-0.10f * sc, -0.05f * sc, 0.0f}, swing);
    drawBox(lLeg.boxMatrix({0.0f, -0.38f * sc, 0.0f}, {0.13f * sc, 0.76f * sc, 0.14f * sc}),
            shadeColor(robe, 0.78f), cutoutAlpha);
    const Frame3D rLeg = hips.child({0.10f * sc, -0.05f * sc, 0.0f}, -swing);
    drawBox(rLeg.boxMatrix({0.0f, -0.38f * sc, 0.0f}, {0.13f * sc, 0.76f * sc, 0.14f * sc}),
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
    // Ribcage / torso & broad shoulders.
    drawBox(body.boxMatrix({0.0f, 0.0f, -0.05f}, {0.48f, 0.36f, 0.92f}), furMid, 1.0f);
    drawBox(body.boxMatrix({0.0f, 0.06f, 0.28f}, {0.56f, 0.40f, 0.42f}), furDark, 1.0f);
    // Neck & snout head + pointed ears.
    const Frame3D head = body.child({0.0f, 0.14f, 0.54f}, windup ? -18.0f : 4.0f);
    drawBox(head.boxMatrix({0.0f, 0.02f, 0.16f}, {0.30f, 0.26f, 0.42f}), furDark, 1.0f);
    drawBox(head.boxMatrix({-0.11f, 0.19f, 0.04f}, {0.06f, 0.16f, 0.08f}), furDark, 1.0f);
    drawBox(head.boxMatrix({ 0.11f, 0.19f, 0.04f}, {0.06f, 0.16f, 0.08f}), furDark, 1.0f);
    drawBox(head.boxMatrix({0.0f, 0.05f, 0.37f}, {0.16f, 0.05f, 0.05f}), eyeCol, 1.0f);
    // Tail.
    const Frame3D tail = body.child({0.0f, 0.08f, -0.50f}, -24.0f);
    drawBox(tail.boxMatrix({0.0f, 0.0f, -0.22f}, {0.09f, 0.09f, 0.46f}), furDark, 1.0f);

    if (e.state != EnemyState::Dead) {
        // 4 articulated legs.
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
