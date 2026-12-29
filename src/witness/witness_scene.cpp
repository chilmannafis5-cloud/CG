#include "witness/witness_scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "raymath.h"
#include "rlgl.h"
#include "world/proof_slice.hpp"

namespace re::witness {
namespace {

constexpr const char* kWitnessVertGLSL = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 fragWorldPos;
out vec3 fragNormal;
out vec4 fragColor;

void main() {
    vec4 wp = matModel * vec4(vertexPosition, 1.0);
    fragWorldPos = wp.xyz;
    // Orthogonal normal transform (avoids per-vertex 3x3 matrix inverse).
    mat3 nmat = mat3(normalize(matModel[0].xyz),
                     normalize(matModel[1].xyz),
                     normalize(matModel[2].xyz));
    fragNormal = normalize(nmat * vertexNormal);
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

constexpr const char* kWitnessFragGLSL = R"GLSL(
#version 330
in vec3 fragWorldPos;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec4 colDiffuse;
uniform vec3 uViewPos;
uniform float uCutoutAlpha;
uniform float uFlicker;
uniform float uFogDensity;
uniform vec3 uFogColor;

out vec4 finalColor;

const float kBayer[16] = float[16](
     0.0/16.0,  8.0/16.0,  2.0/16.0, 10.0/16.0,
    12.0/16.0,  4.0/16.0, 14.0/16.0,  6.0/16.0,
     3.0/16.0, 11.0/16.0,  1.0/16.0,  9.0/16.0,
    15.0/16.0,  7.0/16.0, 13.0/16.0,  5.0/16.0
);

// 4x4 Bayer ordered dither threshold in [0, 1).
float bayer4x4(vec2 p) {
    ivec2 ip = ivec2(p) & 3;
    return kBayer[ip.y * 4 + ip.x];
}

void main() {
    // Sight-corridor dithered cutout (single pass, zero transparency sorting).
    if (uCutoutAlpha < 0.99) {
        if (bayer4x4(gl_FragCoord.xy) > uCutoutAlpha) discard;
    }

    vec3 baseCol = colDiffuse.rgb * fragColor.rgb;
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(uViewPos - fragWorldPos);

    // Subtle procedural grain so large stone/timber slabs carry weight without textures.
    float g = sin(fragWorldPos.x * 2.3 + fragWorldPos.z * 1.9) *
              cos(fragWorldPos.y * 3.1 - fragWorldPos.x * 1.1);
    baseCol *= (0.94 + 0.06 * g);

    // Cold overcast sky + damp clay hemisphere ambient.
    float hemi = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 ambient = mix(vec3(0.09, 0.10, 0.11), vec3(0.24, 0.29, 0.32), hemi);

    // Restrained high overcast directional key light (no harsh shadow maps).
    vec3 sunDir = normalize(vec3(0.45, 0.82, 0.35));
    float ndl = max(dot(N, sunDir), 0.0);
    vec3 lit = baseCol * (ambient + vec3(0.28, 0.32, 0.35) * ndl);

    // Five rationed warm amber lantern lights (2 gate, 1 doorway, 2 interior hearth).
    vec3 warmCol = vec3(1.0, 0.68, 0.34);
    const vec3 lamps[5] = vec3[5](
        vec3(-4.2, -3.5, 110.9),  // South Gate west lantern
        vec3( 4.2, -3.5, 110.9),  // South Gate east lantern
        vec3(-6.4, -5.0,  98.0),  // ProofHall doorway lantern
        vec3(-14.6, -5.4, 95.3),  // Interior north hearth/lantern
        vec3(-14.6, -5.4, 100.7)  // Interior south hearth/lantern
    );

    for (int i = 0; i < 5; ++i) {
        vec3 toL = lamps[i] - fragWorldPos;
        float dist2 = dot(toL, toL);
        if (dist2 < 196.0) {
            float invD = inversesqrt(max(dist2, 0.0001));
            vec3 L = toL * invD;
            float diff = max(dot(N, L), 0.25); // gentle wrap for timber glow
            float att = 1.0 / (1.0 + 0.14 * dist2);
            float strength = (i >= 3) ? 1.55 : 1.15;
            lit += baseCol * warmCol * (diff * att * strength * uFlicker);
        }
    }

    // Subtle cold rim light for silhouette readability against dark mist.
    float r = 1.0 - max(dot(N, V), 0.0);
    float rim = r * r * r;
    lit += vec3(0.06, 0.09, 0.11) * rim;

    // Dense exponential distance + low-lying height mist.
    float distCam = length(uViewPos - fragWorldPos);
    float fz = distCam * uFogDensity;
    float distFog = 1.0 - exp(-fz * fz * 1.15);
    float heightFactor = exp(-max(0.0, fragWorldPos.y + 8.0) * 0.11);
    float fog = clamp(distFog * (0.72 + 0.38 * heightFactor), 0.0, 0.96);

    vec3 outCol = mix(lit, uFogColor, fog);
    finalColor = vec4(outCol, 1.0);
}
)GLSL";

float hashUnit(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return static_cast<float>(x & 0x00FFFFFFU) / static_cast<float>(0x01000000U);
}

Color mulShade(Color c, float s) {
    return {
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.r * s), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.g * s), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.b * s), 0, 255)),
        c.a,
    };
}

}  // namespace

WitnessScene::~WitnessScene() { shutdown(); }

bool WitnessScene::init() {
    if (ready_) return true;

    shader_ = LoadShaderFromMemory(kWitnessVertGLSL, kWitnessFragGLSL);
    if (shader_.id == 0) {
        std::printf("[witness] ERROR: failed to compile Witness GLSL shader\n");
        return false;
    }

    locViewPos_ = GetShaderLocation(shader_, "uViewPos");
    locCutoutAlpha_ = GetShaderLocation(shader_, "uCutoutAlpha");
    locFlicker_ = GetShaderLocation(shader_, "uFlicker");
    locFogDensity_ = GetShaderLocation(shader_, "uFogDensity");
    locFogColor_ = GetShaderLocation(shader_, "uFogColor");

    unitCube_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    unitCyl_ = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 12));
    unitCube_.materials[0].shader = shader_;
    unitCyl_.materials[0].shader = shader_;

    ready_ = true;
    return true;
}

void WitnessScene::shutdown() {
    if (!ready_) return;
    UnloadModel(unitCube_);
    UnloadModel(unitCyl_);
    UnloadShader(shader_);
    shader_ = Shader{};
    ready_ = false;
}

void WitnessScene::drawBox(Vector3 bmin, Vector3 bmax, Color tint, float cutoutAlpha) {
    const Vector3 center{(bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f,
                         (bmin.z + bmax.z) * 0.5f};
    const Vector3 size{bmax.x - bmin.x, bmax.y - bmin.y, bmax.z - bmin.z};
    drawBoxCenter(center, size, tint, cutoutAlpha);
}

void WitnessScene::drawBoxCenter(Vector3 center, Vector3 size, Color tint, float cutoutAlpha,
                                 float rotX, float rotY, float rotZ) {
    if (std::fabs(cutoutAlpha - lastCutoutAlpha_) > 1e-4f) {
        SetShaderValue(shader_, locCutoutAlpha_, &cutoutAlpha, SHADER_UNIFORM_FLOAT);
        lastCutoutAlpha_ = cutoutAlpha;
    }
    unitCube_.transform = MatrixIdentity();
    if (std::fabs(rotX) > 1e-4f) {
        DrawModelEx(unitCube_, center, {1.0f, 0.0f, 0.0f}, rotX, size, tint);
    } else if (std::fabs(rotZ) > 1e-4f) {
        DrawModelEx(unitCube_, center, {0.0f, 0.0f, 1.0f}, rotZ, size, tint);
    } else {
        DrawModelEx(unitCube_, center, {0.0f, 1.0f, 0.0f}, rotY, size, tint);
    }
}

void WitnessScene::drawBoxMatrix(const Matrix& worldMat, Color tint, float cutoutAlpha) {
    if (std::fabs(cutoutAlpha - lastCutoutAlpha_) > 1e-4f) {
        SetShaderValue(shader_, locCutoutAlpha_, &cutoutAlpha, SHADER_UNIFORM_FLOAT);
        lastCutoutAlpha_ = cutoutAlpha;
    }
    unitCube_.transform = worldMat;
    DrawModel(unitCube_, {0.0f, 0.0f, 0.0f}, 1.0f, tint);
    unitCube_.transform = MatrixIdentity();
}

void WitnessScene::drawCyl(float x, float z, float yMin, float yMax, float radius, Color tint,
                           float cutoutAlpha) {
    if (std::fabs(cutoutAlpha - lastCutoutAlpha_) > 1e-4f) {
        SetShaderValue(shader_, locCutoutAlpha_, &cutoutAlpha, SHADER_UNIFORM_FLOAT);
        lastCutoutAlpha_ = cutoutAlpha;
    }
    const float h = yMax - yMin;
    DrawModelEx(unitCyl_, {x, yMin, z}, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, h, radius}, tint);
}

void WitnessScene::drawEnvironment() {
    const float y0 = kTerraceY;
    // Restrained mineral & earth palette.
    const Color dampClay{58, 60, 54, 255};
    const Color flagstone{84, 86, 82, 255};
    const Color flagstoneDark{66, 68, 64, 255};
    const Color darkWoodFloor{78, 60, 46, 255};
    const Color ridgeDark{42, 49, 52, 255};

    // Expansive damp earth terrace floor.
    drawBox({-180.0f, y0 - 0.5f, 40.0f}, {180.0f, y0, 190.0f}, dampClay);

    // Grand avenue flagstones (x in [-4, 4], z in [60, 134]).
    drawBox({-4.0f, y0 - 0.01f, 60.0f}, {4.0f, y0 + 0.03f, 134.0f}, flagstoneDark);
    for (int z = 62; z < 132; z += 4) {
        drawBox({-3.6f, y0 + 0.01f, static_cast<float>(z)},
                {3.6f, y0 + 0.04f, static_cast<float>(z + 3)},
                ((z / 4) & 1) ? flagstone : mulShade(flagstone, 0.90f));
    }

    // ProofHall exterior threshold apron stone connecting street to East doorway.
    drawBox({-7.4f, y0 - 0.01f, 95.8f}, {-3.8f, y0 + 0.045f, 100.2f}, flagstone);

    // ProofHall physical interior plank floor (never cuttable).
    drawBox({-18.6f, y0 - 0.01f, 91.4f}, {-7.4f, y0 + 0.05f, 104.6f}, darkWoodFloor);

    // Oppressive distant mountain & cliff massifs swallowed by slate-teal mist.
    struct Massif {
        float x, z, w, h, d;
        float shade;
    };
    const Massif mountains[] = {
        {-52.0f, 52.0f, 46.0f, 42.0f, 24.0f, 0.90f},
        {  0.0f, 38.0f, 70.0f, 58.0f, 26.0f, 0.78f},
        { 58.0f, 50.0f, 52.0f, 46.0f, 24.0f, 0.85f},
        {-76.0f, 100.0f, 28.0f, 44.0f, 66.0f, 0.82f},
        { 76.0f, 104.0f, 30.0f, 40.0f, 72.0f, 0.80f},
        {-38.0f, 158.0f, 60.0f, 36.0f, 24.0f, 0.76f},
        { 36.0f, 162.0f, 64.0f, 38.0f, 24.0f, 0.74f},
    };
    for (const Massif& m : mountains) {
        drawBoxCenter({m.x, y0 + m.h * 0.5f - 1.0f, m.z}, {m.w, m.h, m.d},
                      mulShade(ridgeDark, m.shade));
    }

    // Small weathered roadside lanterns along the grand avenue (environmental warmth).
    const float lampPos[][2] = {{-4.6f, 104.0f}, {4.6f, 104.0f}, {-4.6f, 92.0f}, {4.6f, 92.0f}};
    for (const auto& lp : lampPos) {
        drawBoxCenter({lp[0], y0 + 1.3f, lp[1]}, {0.14f, 2.6f, 0.14f}, {56, 44, 34, 255});
        drawBoxCenter({lp[0], y0 + 2.55f, lp[1]}, {0.34f, 0.36f, 0.34f}, {198, 134, 62, 255});
    }
}

void WitnessScene::drawSouthGateAndWalls(const WitnessCamera& cam) {
    const float y0 = kTerraceY;
    const Color stone{78, 82, 80, 255};
    const Color stonePlinth{56, 58, 56, 255};
    const Color timber{62, 46, 36, 255};
    const Color eaveSlate{44, 58, 60, 255};
    const Color lanternGlow{235, 168, 86, 255};

    auto boxAlpha = [&](const char* name) -> float {
        for (const SliceBox3D& b : cam.boxes()) {
            if (b.name && std::strcmp(b.name, name) == 0) return b.alpha;
        }
        return 1.0f;
    };

    const float aPierW = boxAlpha("south_gate_pier_w");
    const float aPierE = boxAlpha("south_gate_pier_e");
    const float aLintel = boxAlpha("south_gate_lintel");
    const float aWallW = boxAlpha("village_wall_sw");
    const float aWallE = boxAlpha("village_wall_se");
    const float aDoor = boxAlpha("south_gate_door");

    // Flanking village compound walls (4.2 m tall with dark stone cap).
    drawBox({-90.0f, y0, 112.1f}, {-5.4f, y0 + 4.2f, 112.9f}, stone, aWallW);
    drawBox({-90.0f, y0, 111.95f}, {-5.4f, y0 + 0.9f, 113.05f}, stonePlinth, aWallW);
    drawBox({5.4f, y0, 112.1f}, {90.0f, y0 + 4.2f, 112.9f}, stone, aWallE);
    drawBox({5.4f, y0, 111.95f}, {90.0f, y0 + 0.9f, 113.05f}, stonePlinth, aWallE);

    // Towering gate piers (7.5 m) with heavy stone bases.
    drawBox({-5.4f, y0, 111.4f}, {-3.8f, y0 + 7.5f, 113.6f}, stone, aPierW);
    drawBox({-5.6f, y0, 111.2f}, {-3.6f, y0 + 1.2f, 113.8f}, stonePlinth, aPierW);
    drawBox({3.8f, y0, 111.4f}, {5.4f, y0 + 7.5f, 113.6f}, stone, aPierE);
    drawBox({3.6f, y0, 111.2f}, {5.6f, y0 + 1.2f, 113.8f}, stonePlinth, aPierE);

    // Heavy overhead lintel & gatehouse watch chamber.
    drawBox({-6.0f, y0 + 4.4f, 111.2f}, {6.0f, y0 + 6.6f, 113.8f}, timber, aLintel);
    // Double-tiered overhanging slate eaves (reaching y0 + 9.2 m).
    drawBoxCenter({0.0f, y0 + 6.9f, 112.5f}, {13.6f, 0.45f, 4.4f}, eaveSlate, aLintel);
    drawBoxCenter({0.0f, y0 + 7.95f, 112.5f}, {9.4f, 1.45f, 2.8f}, timber, aLintel);
    drawBoxCenter({0.0f, y0 + 8.95f, 112.5f}, {11.6f, 0.50f, 3.8f}, eaveSlate, aLintel);

    // Two warm hanging lanterns framing the gate threshold.
    drawBoxCenter({-4.2f, y0 + 4.5f, 110.9f}, {0.36f, 0.44f, 0.36f}, lanternGlow, aPierW);
    drawBoxCenter({ 4.2f, y0 + 4.5f, 110.9f}, {0.36f, 0.44f, 0.36f}, lanternGlow, aPierE);

    // Gate doors: barred when closed, swung open inside piers when open.
    if (cam.gatesClosed()) {
        drawBox({-3.8f, y0, 112.2f}, {3.8f, y0 + 4.2f, 112.8f}, timber, aDoor);
    } else {
        drawBox({-3.8f, y0, 109.4f}, {-3.5f, y0 + 4.2f, 111.4f}, timber, aPierW);
        drawBox({ 3.5f, y0, 109.4f}, { 3.8f, y0 + 4.2f, 111.4f}, timber, aPierE);
    }
}

void WitnessScene::drawProofHall(const WitnessCamera& cam) {
    const float y0 = kTerraceY;
    const float ceilY = y0 + kProofHall.ceilingH;
    const Color plaster{116, 112, 102, 255};
    const Color plinth{74, 72, 68, 255};
    const Color timber{64, 46, 36, 255};
    const Color counterWood{92, 66, 46, 255};
    const Color roofSlate{48, 62, 66, 255};
    const Color lanternGlow{235, 168, 86, 255};

    // Draw all boxes registered on WitnessCamera using each box's live cutout alpha.
    for (const SliceBox3D& b : cam.boxes()) {
        if (!b.name) continue;
        if (std::strncmp(b.name, "hall_wall_", 10) == 0 ||
            std::strcmp(b.name, "hall_door_lintel") == 0) {
            drawBox(b.min, b.max, plaster, b.alpha);
            // Low stone foundation plinth along wall base.
            if (b.min.y <= y0 + 0.05f) {
                drawBox({b.min.x - 0.03f, y0, b.min.z - 0.03f},
                        {b.max.x + 0.03f, y0 + 0.85f, b.max.z + 0.03f}, plinth, b.alpha);
            }
            // Dark timber top plate.
            drawBox({b.min.x - 0.04f, ceilY - 0.35f, b.min.z - 0.04f},
                    {b.max.x + 0.04f, ceilY, b.max.z + 0.04f}, timber, b.alpha);
        } else if (std::strcmp(b.name, "hall_counter") == 0) {
            drawBox(b.min, b.max, counterWood, 1.0f);
        }
    }

    // Doorframe timber posts flanking the East doorway (1.8 x 2.8 m).
    drawBox({-7.46f, y0, 96.95f}, {-6.94f, y0 + kProofHall.doorHeight + 0.14f, 97.12f}, timber);
    drawBox({-7.46f, y0, 98.88f}, {-6.94f, y0 + kProofHall.doorHeight + 0.14f, 99.05f}, timber);
    drawBox({-7.48f, y0 + kProofHall.doorHeight, 96.92f},
            {-6.92f, y0 + kProofHall.doorHeight + 0.22f, 99.08f}, timber);

    // Four interior columns (using live cutout alpha when in sight corridor).
    for (const SliceCyl3D& c : cam.cylinders()) {
        drawCyl(c.x, c.z, c.yMin, c.yMax, c.radius, timber, c.alpha);
    }

    // Structural ceiling beams at y0 + 5.0 m (NEVER cuttable — preserves spatial framing).
    for (float bz = 92.2f; bz <= 104.2f; bz += 3.0f) {
        drawBox({-18.8f, ceilY - 0.22f, bz - 0.14f}, {-7.2f, ceilY + 0.12f, bz + 0.14f}, timber);
    }
    // Ridge beam.
    drawBox({-13.2f, y0 + kProofHall.ridgeH - 0.25f, 90.4f},
            {-12.8f, y0 + kProofHall.ridgeH + 0.15f, 105.6f}, timber);

    // Pitched slate roof slopes (fade out cleanly if intersecting sight corridor).
    float aRoofW = 1.0f;
    float aRoofE = 1.0f;
    for (const SliceBox3D& b : cam.boxes()) {
        if (b.name && std::strcmp(b.name, "hall_roof_west") == 0) aRoofW = b.alpha;
        if (b.name && std::strcmp(b.name, "hall_roof_east") == 0) aRoofE = b.alpha;
    }
    drawBoxCenter({-16.3f, y0 + 6.45f, 98.0f}, {7.6f, 0.28f, 15.6f}, roofSlate, aRoofW, 0.0f, 0.0f,
                  26.57f);
    drawBoxCenter({ -9.7f, y0 + 6.45f, 98.0f}, {7.6f, 0.28f, 15.6f}, roofSlate, aRoofE, 0.0f, 0.0f,
                  -26.57f);

    // Warm rationed lanterns: 1 outside doorway, 2 hanging inside hall.
    drawBoxCenter({-6.4f, y0 + 3.0f, 98.0f}, {0.34f, 0.42f, 0.34f}, lanternGlow);
    drawBoxCenter({-14.6f, y0 + 2.6f, 95.3f}, {0.32f, 0.40f, 0.32f}, lanternGlow);
    drawBoxCenter({-14.6f, y0 + 2.6f, 100.7f}, {0.32f, 0.40f, 0.32f}, lanternGlow);
}

void WitnessScene::drawEntities(const WitnessCamera& cam, const Simulation& sim, double worldTime) {
    const float y0 = kTerraceY;
    const float dt = (lastWorldTime_ > 0.0 && worldTime >= lastWorldTime_)
                         ? std::clamp(static_cast<float>(worldTime - lastWorldTime_), 0.001f, 0.05f)
                         : (1.0f / 60.0f);
    lastWorldTime_ = worldTime;

    const RigBoxDrawFn rigDraw = [this](const Matrix& m, Color tint, float alpha) {
        drawBoxMatrix(m, tint, alpha);
    };

    // Articulated player rig (exponential pose damping, zero pop transitions).
    const Player& pl = sim.debugPlayer();
    playerRig_.update(pl, dt, worldTime);
    playerRig_.draw(rigDraw, pl, y0, 1.0f);

    // Precompute camera -> player ray for foreground NPC sight-corridor fading.
    const Vector3 cp = cam.raylibCamera().position;
    const Vector3 pp{static_cast<float>(pl.pos.x), y0 + 1.0f, static_cast<float>(pl.pos.z)};
    const Vector3 seg{pp.x - cp.x, pp.y - cp.y, pp.z - cp.z};
    const float segLen = std::sqrt(seg.x * seg.x + seg.y * seg.y + seg.z * seg.z);
    const Vector3 segDir = segLen > 0.05f ? Vector3{seg.x / segLen, seg.y / segLen, seg.z / segLen}
                                          : Vector3{0.0f, 0.0f, 1.0f};

    // Articulated visible villagers near the slice (only !v.inside).
    for (const Villager& v : sim.debugVillagers()) {
        if (v.inside) continue;
        if (std::fabs(v.pos.z - 98.0) > 40.0 || std::fabs(v.pos.x) > 45.0) continue;
        float npcAlpha = 1.0f;
        if (segLen > 0.2f &&
            rayIntersectsCylinderY(cp, segDir, segLen - 0.1f, static_cast<float>(v.pos.x),
                                   static_cast<float>(v.pos.z), y0, y0 + 1.70f, 0.35f)) {
            npcAlpha = std::min(0.28f, cam.npcCutoutAlpha());
        }
        drawVillagerRig(rigDraw, v, y0, npcAlpha);
    }

    // Articulated enemies (Bloodfang Hound with windup crouch / lunge / stride).
    for (const Enemy& e : sim.debugEnemies()) {
        if (!e.alive && e.deathT > 1.8f) continue;
        if (std::fabs(e.pos.z - 98.0) > 45.0 || std::fabs(e.pos.x) > 45.0) continue;
        drawHoundRig(rigDraw, e, y0, worldTime);
    }

    // Restrained pale moon-jade 3D projectile crescents (zero neon bloom per Charter §2).
    for (const Projectile& pr : sim.debugProjectiles()) {
        if (!pr.alive) continue;
        const float u = clamp01(pr.t);
        const D2 q = pr.path.at(u);
        const float py = y0 + 0.85f + std::sin(PI * u) * pr.height;
        const D2 d0 = pr.path.at(std::max(0.0f, u - 0.03f));
        const D2 d1 = pr.path.at(std::min(1.0f, u + 0.03f));
        const float yawDeg = -std::atan2(static_cast<float>(d1.z - d0.z),
                                         static_cast<float>(d1.x - d0.x)) *
                                 (180.0f / 3.14159265f) +
                             90.0f;
        drawBoxCenter({static_cast<float>(q.x), py, static_cast<float>(q.z)},
                      {0.62f, 0.10f, 0.22f}, {168, 206, 204, 255}, 1.0f, 0.0f, yawDeg);
    }
}

void WitnessScene::drawRainStreaks(const WitnessCamera& cam, double worldTime) {
    // Presentation-only deterministic rain; suppressed inside ProofHall interior volume.
    const Camera3D& rc = cam.raylibCamera();
    const float y0 = kTerraceY;
    const float ceilY = y0 + kProofHall.ceilingH;
    const float t = static_cast<float>(worldTime);

    rlBegin(RL_LINES);
    rlColor4ub(162, 182, 190, 96);
    constexpr int kDrops = 220;
    for (int i = 0; i < kDrops; ++i) {
        const uint32_t s = static_cast<uint32_t>(i * 7919 + 1337);
        const float rx = rc.target.x + (hashUnit(s) - 0.5f) * 34.0f;
        const float rz = rc.target.z + (hashUnit(s + 17U) - 0.5f) * 34.0f;
        const float phase = std::fmod(hashUnit(s + 53U) * 14.0f + t * 13.5f, 14.0f);
        const float ry = y0 + 14.0f - phase;
        // Strict interior suppression (Q7): no rain falls through the roof into the room.
        if (insideProofHallInterior(rx, rz, 0.0) && ry < ceilY) continue;
        rlVertex3f(rx, ry, rz);
        rlVertex3f(rx - 0.14f, ry - 0.85f, rz + 0.06f);
    }
    rlEnd();
}

void WitnessScene::render(const WitnessCamera& cam, const Simulation& sim, double worldTime,
                          bool drawRain) {
    if (!ready_) return;
    const Camera3D& rc = cam.raylibCamera();
    const float viewPos[3] = {rc.position.x, rc.position.y, rc.position.z};
    const float t = static_cast<float>(worldTime);
    const float flicker = 0.94f + 0.06f * std::sin(t * 4.3f);
    const float fogDensity = 0.021f;
    const float fogColor[3] = {0.102f, 0.141f, 0.165f};

    lastCutoutAlpha_ = -1.0f;
    SetShaderValue(shader_, locViewPos_, viewPos, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locFlicker_, &flicker, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locFogDensity_, &fogDensity, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locFogColor_, fogColor, SHADER_UNIFORM_VEC3);

    ClearBackground(mistClearColor());
    rlSetClipPlanes(kNearPlane, kFarPlane);
    BeginMode3D(rc);
    drawEnvironment();
    drawSouthGateAndWalls(cam);
    drawProofHall(cam);
    drawEntities(cam, sim, worldTime);
    if (drawRain) drawRainStreaks(cam, worldTime);
    EndMode3D();
}

void WitnessScene::renderMinimalHud(const WitnessCamera& cam, const Simulation& sim, int viewW,
                                    int viewH, bool showTelemetry) const {
    const float sx = static_cast<float>(viewW) / 1280.0f;
    const float sy = static_cast<float>(viewH) / 720.0f;
    const float s = std::clamp(std::min(sx, sy), 0.72f, 1.40f);
    const int pad = static_cast<int>(18.0f * s);

    // Subtle restrained top-left title badge inside safe rect.
    DrawRectangle(pad, pad, static_cast<int>(210.0f * s), static_cast<int>(44.0f * s),
                  {18, 24, 28, 170});
    DrawRectangleLines(pad, pad, static_cast<int>(210.0f * s), static_cast<int>(44.0f * s),
                       {164, 148, 118, 110});
    DrawText("WITNESS SLICE - 3D", pad + static_cast<int>(12.0f * s),
             pad + static_cast<int>(8.0f * s), static_cast<int>(13.0f * s), {220, 212, 196, 225});
    const Player& pl = sim.debugPlayer();
    char vitBuf[64];
    std::snprintf(vitBuf, sizeof(vitBuf), "HP %.0f/%.0f", pl.hp, pl.maxHp);
    DrawText(vitBuf, pad + static_cast<int>(12.0f * s), pad + static_cast<int>(24.0f * s),
             static_cast<int>(11.0f * s), {196, 108, 96, 220});

    if (showTelemetry) {
        const WitnessMetrics& m = cam.metrics();
        const int tw = static_cast<int>(310.0f * s);
        const int th = static_cast<int>(108.0f * s);
        const int tx = viewW - pad - tw;
        const int ty = pad;
        DrawRectangle(tx, ty, tw, th, {18, 24, 28, 185});
        DrawRectangleLines(tx, ty, tw, th, {164, 148, 118, 110});
        char line[96];
        std::snprintf(line, sizeof(line), "H: %.1f%%  Anchor: %.2f  Band: %s",
                      m.charHeightFrac * 100.0f, m.feetAnchorYFrac, m.inFramingBand ? "OK" : "OUT");
        DrawText(line, tx + 10, ty + 10, static_cast<int>(11.0f * s), {220, 212, 196, 230});
        std::snprintf(line, sizeof(line), "Yaw: %.1f deg (%.1f/s)  dCam: %.3f m",
                      m.yawDeg, m.yawSpeedDeg, m.stepDist);
        DrawText(line, tx + 10, ty + 28, static_cast<int>(11.0f * s), {190, 202, 204, 230});
        std::snprintf(line, sizeof(line), "VisRays: %d/9  RawBlk: %d  Cutout: %s",
                      m.visibleRays, m.rawBlockedRays, m.anyCutoutActive ? "ON" : "OFF");
        DrawText(line, tx + 10, ty + 46, static_cast<int>(11.0f * s), {190, 202, 204, 230});
        std::snprintf(line, sizeof(line), "Pos: (%.2f, %.2f)  Gates: %s",
                      pl.pos.x, pl.pos.z, cam.gatesClosed() ? "CLOSED" : "OPEN");
        DrawText(line, tx + 10, ty + 64, static_cast<int>(11.0f * s), {190, 202, 204, 230});
        DrawText("WASD|MMB/Tab look|Z/X yaw|R rise|F3|Esc", tx + 10,
                 ty + 84, static_cast<int>(10.0f * s), {150, 160, 162, 210});
    }
}

}  // namespace re::witness
