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

// Opaque fast path: ZERO discard, ZERO Bayer table — keeps Intel UHD 620 Hardware Early-Z / HiZ active.
constexpr const char* kWitnessFragOpaqueGLSL = R"GLSL(
#version 330
in vec3 fragWorldPos;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec4 colDiffuse;
uniform vec3 uViewPos;
uniform float uFlicker;
uniform float uFogDensity;
uniform vec3 uFogColor;
uniform float uMistBaseY;
uniform vec4 uLamps[5];

out vec4 finalColor;

vec3 evalLamp(vec4 lamp, vec3 wp, vec3 N, vec3 baseCol, float flicker) {
    vec3 toL = lamp.xyz - wp;
    float dist2 = dot(toL, toL);
    if (dist2 < 196.0) {
        float invD = inversesqrt(max(dist2, 0.0001));
        vec3 L = toL * invD;
        float diff = max(dot(N, L), 0.25); // gentle wrap for timber glow
        float att = 1.0 / (1.0 + 0.14 * dist2);
        return baseCol * vec3(1.0, 0.68, 0.34) * (diff * att * lamp.w * flicker);
    }
    return vec3(0.0);
}

void main() {
    vec3 baseCol = colDiffuse.rgb * fragColor.rgb;
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(uViewPos - fragWorldPos);

    // Pure ALU triangle-wave grain so stone/timber slabs carry weight without sin/cos.
    vec3 q = abs(fract(fragWorldPos * vec3(0.37, 0.49, 0.31)) - 0.5) * 4.0 - 1.0;
    float g = q.x * q.z + q.y * 0.5;
    baseCol *= (0.94 + 0.04 * g);

    // Cold overcast sky + damp clay hemisphere ambient.
    float hemi = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 ambient = mix(vec3(0.09, 0.10, 0.11), vec3(0.24, 0.29, 0.32), hemi);

    // Restrained high overcast directional key light (no harsh shadow maps).
    vec3 sunDir = normalize(vec3(0.45, 0.82, 0.35));
    float ndl = max(dot(N, sunDir), 0.0);
    vec3 lit = baseCol * (ambient + vec3(0.28, 0.32, 0.35) * ndl);

    // Five rationed warm amber lantern lights (explicit unroll, zero dynamic indexing).
    lit += evalLamp(uLamps[0], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[1], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[2], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[3], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[4], fragWorldPos, N, baseCol, uFlicker);

    // Subtle cold rim light for silhouette readability against dark mist.
    float r = 1.0 - max(dot(N, V), 0.0);
    float rim = r * r * r;
    lit += vec3(0.06, 0.09, 0.11) * rim;

    // Dense exponential distance + fast rational low-lying height mist.
    float distCam = length(uViewPos - fragWorldPos);
    float fz = distCam * uFogDensity;
    float distFog = 1.0 - exp(-fz * fz * 1.15);
    float h = max(0.0, fragWorldPos.y - uMistBaseY);
    float heightFactor = 1.0 / (1.0 + h * 0.13);
    float fog = clamp(distFog * (0.72 + 0.38 * heightFactor), 0.0, 0.96);

    vec3 outCol = mix(lit, uFogColor, fog);
    finalColor = vec4(outCol, 1.0);
}
)GLSL";

// Sight-corridor dithered cutout path (used strictly when cutoutAlpha < 0.99).
constexpr const char* kWitnessFragCutoutGLSL = R"GLSL(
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
uniform float uMistBaseY;
uniform vec4 uLamps[5];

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

vec3 evalLamp(vec4 lamp, vec3 wp, vec3 N, vec3 baseCol, float flicker) {
    vec3 toL = lamp.xyz - wp;
    float dist2 = dot(toL, toL);
    if (dist2 < 196.0) {
        float invD = inversesqrt(max(dist2, 0.0001));
        vec3 L = toL * invD;
        float diff = max(dot(N, L), 0.25); // gentle wrap for timber glow
        float att = 1.0 / (1.0 + 0.14 * dist2);
        return baseCol * vec3(1.0, 0.68, 0.34) * (diff * att * lamp.w * flicker);
    }
    return vec3(0.0);
}

void main() {
    // Sight-corridor dithered cutout (single pass, zero transparency sorting).
    if (uCutoutAlpha < 0.99) {
        if (bayer4x4(gl_FragCoord.xy) > uCutoutAlpha) discard;
    }

    vec3 baseCol = colDiffuse.rgb * fragColor.rgb;
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(uViewPos - fragWorldPos);

    // Pure ALU triangle-wave grain so stone/timber slabs carry weight without sin/cos.
    vec3 q = abs(fract(fragWorldPos * vec3(0.37, 0.49, 0.31)) - 0.5) * 4.0 - 1.0;
    float g = q.x * q.z + q.y * 0.5;
    baseCol *= (0.94 + 0.04 * g);

    // Cold overcast sky + damp clay hemisphere ambient.
    float hemi = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 ambient = mix(vec3(0.09, 0.10, 0.11), vec3(0.24, 0.29, 0.32), hemi);

    // Restrained high overcast directional key light (no harsh shadow maps).
    vec3 sunDir = normalize(vec3(0.45, 0.82, 0.35));
    float ndl = max(dot(N, sunDir), 0.0);
    vec3 lit = baseCol * (ambient + vec3(0.28, 0.32, 0.35) * ndl);

    // Five rationed warm amber lantern lights (explicit unroll, zero dynamic indexing).
    lit += evalLamp(uLamps[0], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[1], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[2], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[3], fragWorldPos, N, baseCol, uFlicker);
    lit += evalLamp(uLamps[4], fragWorldPos, N, baseCol, uFlicker);

    // Subtle cold rim light for silhouette readability against dark mist.
    float r = 1.0 - max(dot(N, V), 0.0);
    float rim = r * r * r;
    lit += vec3(0.06, 0.09, 0.11) * rim;

    // Dense exponential distance + fast rational low-lying height mist.
    float distCam = length(uViewPos - fragWorldPos);
    float fz = distCam * uFogDensity;
    float distFog = 1.0 - exp(-fz * fz * 1.15);
    float h = max(0.0, fragWorldPos.y - uMistBaseY);
    float heightFactor = 1.0 / (1.0 + h * 0.13);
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

    auto loadWitnessShader = [](WitnessShader& ws, const char* fragSrc, const char* label) -> bool {
        ws.shader = LoadShaderFromMemory(kWitnessVertGLSL, fragSrc);
        if (ws.shader.id == 0) {
            std::printf("[witness] ERROR: failed to compile Witness %s GLSL shader\n", label);
            return false;
        }
        ws.locViewPos = GetShaderLocation(ws.shader, "uViewPos");
        ws.locCutoutAlpha = GetShaderLocation(ws.shader, "uCutoutAlpha");
        ws.locFlicker = GetShaderLocation(ws.shader, "uFlicker");
        ws.locFogDensity = GetShaderLocation(ws.shader, "uFogDensity");
        ws.locFogColor = GetShaderLocation(ws.shader, "uFogColor");
        ws.locMistBaseY = GetShaderLocation(ws.shader, "uMistBaseY");
        ws.locLamps = GetShaderLocation(ws.shader, "uLamps");
        if (ws.locLamps < 0) ws.locLamps = GetShaderLocation(ws.shader, "uLamps[0]");
        return true;
    };

    if (!loadWitnessShader(opaqueShader_, kWitnessFragOpaqueGLSL, "opaque")) {
        return false;
    }
    if (!loadWitnessShader(cutoutShader_, kWitnessFragCutoutGLSL, "cutout")) {
        UnloadShader(opaqueShader_.shader);
        opaqueShader_ = WitnessShader{};
        return false;
    }

    // Upload static fog constants once per shader.
    const float fogDensity = 0.021f;
    const float fogColor[3] = {0.102f, 0.141f, 0.165f};
    SetShaderValue(opaqueShader_.shader, opaqueShader_.locFogDensity, &fogDensity,
                   SHADER_UNIFORM_FLOAT);
    SetShaderValue(opaqueShader_.shader, opaqueShader_.locFogColor, fogColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(cutoutShader_.shader, cutoutShader_.locFogDensity, &fogDensity,
                   SHADER_UNIFORM_FLOAT);
    SetShaderValue(cutoutShader_.shader, cutoutShader_.locFogColor, fogColor, SHADER_UNIFORM_VEC3);

    unitCube_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    unitCyl_ = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 12));
    unitCube_.materials[0].shader = opaqueShader_.shader;
    unitCyl_.materials[0].shader = opaqueShader_.shader;

    cutoutQueue_.reserve(32);

    // Load clean System UI typography (Segoe UI, fallback Spectral).
    auto tryLoadUiFont = [](const char* path, int pxSize, Font& out) -> bool {
        if (!FileExists(path)) return false;
        Font f = LoadFontEx(path, pxSize, nullptr, 95);
        if (f.texture.id == 0) return false;
        GenTextureMipmaps(&f.texture);
        SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
        out = f;
        return true;
    };
    uiFontLoaded_ = tryLoadUiFont("C:/Windows/Fonts/segoeui.ttf", 32, uiFont_) ||
                    tryLoadUiFont("assets/fonts/Spectral-Regular.ttf", 32, uiFont_) ||
                    tryLoadUiFont("../assets/fonts/Spectral-Regular.ttf", 32, uiFont_);
    uiFontBoldLoaded_ = tryLoadUiFont("C:/Windows/Fonts/seguisb.ttf", 48, uiFontBold_) ||
                        tryLoadUiFont("C:/Windows/Fonts/segoeuib.ttf", 48, uiFontBold_) ||
                        tryLoadUiFont("assets/fonts/Spectral-SemiBold.ttf", 48, uiFontBold_) ||
                        tryLoadUiFont("../assets/fonts/Spectral-SemiBold.ttf", 48, uiFontBold_);

    ready_ = true;
    lastLampsWereProofSlice_ = false;
    cutoutLampsDirty_ = true;
    return true;
}

void WitnessScene::shutdown() {
    if (!ready_) return;
    UnloadModel(unitCube_);
    UnloadModel(unitCyl_);
    if (uiFontLoaded_) {
        UnloadFont(uiFont_);
        uiFontLoaded_ = false;
    }
    if (uiFontBoldLoaded_) {
        UnloadFont(uiFontBold_);
        uiFontBoldLoaded_ = false;
    }
    if (opaqueShader_.shader.id != 0) UnloadShader(opaqueShader_.shader);
    if (cutoutShader_.shader.id != 0) UnloadShader(cutoutShader_.shader);
    opaqueShader_ = WitnessShader{};
    cutoutShader_ = WitnessShader{};
    ready_ = false;
    cacheBuilt_ = false;
    lastLampsWereProofSlice_ = false;
    cutoutLampsDirty_ = true;
    compoundProps_.clear();
    compoundLanterns_.clear();
    cutoutQueue_.clear();
}

void WitnessScene::buildCompoundCache(const World& world) {
    compoundProps_.clear();
    compoundLanterns_.clear();

    // First 5 lamps are the exact Proof Slice baseline lanterns (unchanged behavior).
    compoundLanterns_.push_back({ -4.2f, -3.5f, 110.9f, 1.15f});
    compoundLanterns_.push_back({  4.2f, -3.5f, 110.9f, 1.15f});
    compoundLanterns_.push_back({ -6.4f, -5.0f,  98.0f, 1.15f});
    compoundLanterns_.push_back({-14.6f, -5.4f,  95.3f, 1.55f});
    compoundLanterns_.push_back({-14.6f, -5.4f, 100.7f, 1.55f});

    // Single source of truth: read every authored settlement prop from re::villageProps().
    for (const Prop& p : villageProps()) {
        if (p.kind == PropKind::Wall) continue;      // rendered as 6 merged perimeter slabs
        if (p.kind == PropKind::ProofHall) continue; // rendered by drawProofHall(cam)
        if (p.kind == PropKind::Gate && p.z > 100.0) continue;  // South Gate by drawSouthGateAndWalls

        const float by = world.groundHeight(p.x, p.z);
        compoundProps_.push_back({p, by});

        if (p.kind == PropKind::Lantern) {
            compoundLanterns_.push_back(
                {static_cast<float>(p.x), by + 2.55f, static_cast<float>(p.z), 1.15f});
        }
    }

    // Hero architectural warm anchor points for Mid and Upper terraces.
    compoundLanterns_.push_back({-14.5f, world.groundHeight(-14.5, -57.5) + 3.2f, -57.5f, 1.35f});
    compoundLanterns_.push_back(
        {static_cast<float>(ALTAR_X), world.groundHeight(ALTAR_X, ALTAR_Z) + 1.8f,
         static_cast<float>(ALTAR_Z), 1.10f});

    cacheBuilt_ = true;
}

void WitnessScene::drawBox(Vector3 bmin, Vector3 bmax, Color tint, float cutoutAlpha) {
    const Vector3 center{(bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f,
                         (bmin.z + bmax.z) * 0.5f};
    const Vector3 size{bmax.x - bmin.x, bmax.y - bmin.y, bmax.z - bmin.z};
    drawBoxCenter(center, size, tint, cutoutAlpha);
}

void WitnessScene::drawBoxCenter(Vector3 center, Vector3 size, Color tint, float cutoutAlpha,
                                 float rotX, float rotY, float rotZ) {
    if (cutoutAlpha < 0.99f) {
        CutoutDraw cd;
        cd.pos = center;
        cd.size = size;
        cd.rotX = rotX;
        cd.rotY = rotY;
        cd.rotZ = rotZ;
        cd.tint = tint;
        cd.alpha = cutoutAlpha;
        cd.kind = 0;
        cutoutQueue_.push_back(cd);
        return;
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
    if (cutoutAlpha < 0.99f) {
        CutoutDraw cd;
        cd.mat = worldMat;
        cd.tint = tint;
        cd.alpha = cutoutAlpha;
        cd.kind = 1;
        cutoutQueue_.push_back(cd);
        return;
    }
    unitCube_.transform = worldMat;
    DrawModel(unitCube_, {0.0f, 0.0f, 0.0f}, 1.0f, tint);
    unitCube_.transform = MatrixIdentity();
}

void WitnessScene::drawCyl(float x, float z, float yMin, float yMax, float radius, Color tint,
                           float cutoutAlpha) {
    if (cutoutAlpha < 0.99f) {
        CutoutDraw cd;
        cd.pos = {x, yMin, z};
        cd.size = {radius, yMax - yMin, radius};
        cd.tint = tint;
        cd.alpha = cutoutAlpha;
        cd.kind = 2;
        cutoutQueue_.push_back(cd);
        return;
    }
    const float h = yMax - yMin;
    DrawModelEx(unitCyl_, {x, yMin, z}, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, h, radius}, tint);
}

void WitnessScene::drawEnvironment(const WitnessCamera& cam, bool indoorCull) {
    const Camera3D& rc = cam.raylibCamera();
    const Vector3 tgt = rc.target;
    const Vector3 cp = rc.position;
    float fwdX = tgt.x - cp.x;
    float fwdZ = tgt.z - cp.z;
    const float fLen = std::sqrt(fwdX * fwdX + fwdZ * fwdZ);
    if (fLen > 1e-4f) {
        fwdX /= fLen;
        fwdZ /= fLen;
    } else {
        fwdX = 0.0f;
        fwdZ = -1.0f;
    }

    const float y0 = kTerraceY;
    // Restrained mineral & earth palette.
    const Color dampClay{58, 60, 54, 255};
    const Color dampClayMid{54, 57, 52, 255};
    const Color dampClayUpper{50, 54, 50, 255};
    const Color cliffStone{60, 62, 60, 255};
    const Color flagstone{84, 86, 82, 255};
    const Color flagstoneDark{66, 68, 64, 255};
    const Color darkWoodFloor{78, 60, 46, 255};
    const Color soilRow{72, 62, 46, 255};
    const Color ridgeDark{42, 49, 52, 255};
    const Color wallStone{74, 78, 76, 255};
    const Color wallPlinth{54, 56, 54, 255};

    // Expansive damp earth Lower terrace floor (y = -8.0).
    drawBox({-180.0f, y0 - 0.5f, 37.5f}, {180.0f, y0, 190.0f}, dampClay);

    // Mid terrace (y = 0.0), South cliff, South stairway, and crop plots (emerge north of Proof Slice).
    if (!indoorCull && tgt.z < 88.0f) {
        drawBox({-152.0f, -0.5f, -37.5f}, {152.0f, 0.0f, 37.5f}, dampClayMid);
        drawBox({-152.0f, -8.0f, 37.1f}, {-7.0f, 0.1f, 38.3f}, cliffStone);
        drawBox({7.0f, -8.0f, 37.1f}, {152.0f, 0.1f, 38.3f}, cliffStone);
        // South grand stairway ramp (z: 30.5 -> 44.5, y: 0 -> -8, len 16.12 m).
        drawBoxCenter({0.0f, -4.0f, 37.5f}, {14.0f, 0.36f, 16.13f}, flagstoneDark, 1.0f, 29.745f);
        drawBoxCenter({-7.2f, -3.5f, 37.5f}, {0.45f, 1.15f, 16.13f}, wallPlinth, 1.0f, 29.745f);
        drawBoxCenter({ 7.2f, -3.5f, 37.5f}, {0.45f, 1.15f, 16.13f}, wallPlinth, 1.0f, 29.745f);
        if (tgt.x > -30.0f) {
            for (int i = 0; i < kCropPlotCount; ++i) {
                const float px = static_cast<float>(kCropPlots[i].x);
                const float pz = static_cast<float>(kCropPlots[i].z);
                drawBoxCenter({px, y0 + 0.04f, pz}, {4.2f, 0.08f, 3.0f}, soilRow);
            }
        }
    }

    // Upper terrace (y = +8.0), North cliff, and North grand stairway.
    if (!indoorCull && tgt.z < 28.0f) {
        drawBox({-152.0f, 7.5f, -160.0f}, {152.0f, 8.0f, -37.5f}, dampClayUpper);
        drawBox({-152.0f, 0.0f, -37.9f}, {-7.0f, 8.1f, -36.7f}, cliffStone);
        drawBox({7.0f, 0.0f, -37.9f}, {152.0f, 8.1f, -36.7f}, cliffStone);
        // North grand stairway ramp (z: -44.5 -> -30.5, y: +8 -> 0, len 16.12 m).
        drawBoxCenter({0.0f, 4.0f, -37.5f}, {14.0f, 0.36f, 16.13f}, flagstoneDark, 1.0f, 29.745f);
        drawBoxCenter({-7.2f, 4.5f, -37.5f}, {0.45f, 1.15f, 16.13f}, wallPlinth, 1.0f, 29.745f);
        drawBoxCenter({ 7.2f, 4.5f, -37.5f}, {0.45f, 1.15f, 16.13f}, wallPlinth, 1.0f, 29.745f);
    }

    // Grand avenue flagstones (Lower terrace Proof Slice segment).
    drawBox({-4.0f, y0 - 0.01f, 60.0f}, {4.0f, y0 + 0.03f, 134.0f}, flagstoneDark);
    for (int z = 62; z < 132; z += 4) {
        drawBox({-3.6f, y0 + 0.01f, static_cast<float>(z)},
                {3.6f, y0 + 0.04f, static_cast<float>(z + 3)},
                ((z / 4) & 1) ? flagstone : mulShade(flagstone, 0.90f));
    }

    // Central avenue flagstones on Mid and Upper terraces (culled in Proof Slice).
    if (tgt.z < 70.0f) {
        drawBox({-3.8f, -0.01f, -30.5f}, {3.8f, 0.03f, 30.5f}, flagstoneDark);
    }
    if (tgt.z < 10.0f) {
        drawBox({-3.8f, 7.99f, -112.0f}, {3.8f, 8.03f, -44.5f}, flagstoneDark);
    }

    // ProofHall exterior threshold apron stone connecting street to East doorway.
    drawBox({-7.4f, y0 - 0.01f, 95.8f}, {-3.8f, y0 + 0.045f, 100.2f}, flagstone);

    // ProofHall physical interior plank floor (never cuttable).
    drawBox({-18.6f, y0 - 0.01f, 91.4f}, {-7.4f, y0 + 0.05f, 104.6f}, darkWoodFloor);

    // Merged North / West / East compound perimeter walls (distance-culled > 130 m).
    if (!indoorCull) {
        auto drawWallSpan = [&](Vector3 bmin, Vector3 bmax, float plinthH) {
            const float dx = std::max({0.0f, bmin.x - tgt.x, tgt.x - bmax.x});
            const float dz = std::max({0.0f, bmin.z - tgt.z, tgt.z - bmax.z});
            if (dx * dx + dz * dz > 130.0f * 130.0f) return;
            drawBox(bmin, bmax, wallStone);
            drawBox({bmin.x - 0.1f, bmin.y, bmin.z - 0.1f},
                    {bmax.x + 0.1f, bmin.y + plinthH, bmax.z + 0.1f}, wallPlinth);
        };
        const float hx = VILLAGE_HALF_X;
        const float hz = VILLAGE_HALF_Z;
        // North wall (Upper terrace y = +8.0), split around North Gate.
        drawWallSpan({-hx, 8.0f, -hz - 0.4f}, {-4.2f, 12.2f, -hz + 0.4f}, 0.9f);
        drawWallSpan({4.2f, 8.0f, -hz - 0.4f}, {hx, 12.2f, -hz + 0.4f}, 0.9f);
        // West wall (Upper / Mid split for West Gate / Lower).
        drawWallSpan({-hx - 0.4f, 8.0f, -hz}, {-hx + 0.4f, 12.2f, -37.5f}, 0.9f);
        drawWallSpan({-hx - 0.4f, 0.0f, -37.5f}, {-hx + 0.4f, 4.2f, -4.2f}, 0.9f);
        drawWallSpan({-hx - 0.4f, 0.0f, 4.2f}, {-hx + 0.4f, 4.2f, 37.5f}, 0.9f);
        drawWallSpan({-hx - 0.4f, -8.0f, 37.5f}, {-hx + 0.4f, -3.8f, hz}, 0.9f);
        // East wall (Upper / Mid split for East Gate / Lower).
        drawWallSpan({hx - 0.4f, 8.0f, -hz}, {hx + 0.4f, 12.2f, -37.5f}, 0.9f);
        drawWallSpan({hx - 0.4f, 0.0f, -37.5f}, {hx + 0.4f, 4.2f, -4.2f}, 0.9f);
        drawWallSpan({hx - 0.4f, 0.0f, 4.2f}, {hx + 0.4f, 4.2f, 37.5f}, 0.9f);
        drawWallSpan({hx - 0.4f, -8.0f, 37.5f}, {hx + 0.4f, -3.8f, hz}, 0.9f);

        // Oppressive distant mountain ridges strictly outside the walled compound.
        struct Massif {
            float x, z, w, h, d;
            float shade;
        };
        const Massif mountains[] = {
            {-185.0f,  -60.0f,  52.0f, 68.0f, 110.0f, 0.84f},
            { 185.0f,  -55.0f,  52.0f, 64.0f, 110.0f, 0.82f},
            {-180.0f,   95.0f,  44.0f, 52.0f, 110.0f, 0.80f},
            { 180.0f,   95.0f,  44.0f, 48.0f, 110.0f, 0.78f},
            { -95.0f, -205.0f, 120.0f, 76.0f,  44.0f, 0.76f},
            {  95.0f, -205.0f, 120.0f, 72.0f,  44.0f, 0.74f},
            { -60.0f,  165.0f,  96.0f, 42.0f,  34.0f, 0.76f},
            {  60.0f,  165.0f,  96.0f, 40.0f,  34.0f, 0.74f},
        };
        for (const Massif& m : mountains) {
            const float dx = m.x - tgt.x;
            const float dz = m.z - tgt.z;
            if (dx * dx + dz * dz > 220.0f * 220.0f) continue;
            const float dot = (m.x - cp.x) * fwdX + (m.z - cp.z) * fwdZ;
            if (dot < -45.0f) continue;
            drawBoxCenter({m.x, y0 + m.h * 0.5f - 1.0f, m.z}, {m.w, m.h, m.d},
                          mulShade(ridgeDark, m.shade));
        }

        // Colossal North world-spine monolith rising beyond the North wall (VISION.md §3).
        if (tgt.z < 55.0f) drawNorthLandmark();
    }

    // Small weathered roadside lanterns along the grand avenue (environmental warmth).
    const float lampPos[][2] = {{-4.6f, 104.0f}, {4.6f, 104.0f}, {-4.6f, 92.0f}, {4.6f, 92.0f}};
    for (const auto& lp : lampPos) {
        drawBoxCenter({lp[0], y0 + 1.3f, lp[1]}, {0.14f, 2.6f, 0.14f}, {56, 44, 34, 255});
        drawBoxCenter({lp[0], y0 + 2.55f, lp[1]}, {0.34f, 0.36f, 0.34f}, {198, 134, 62, 255});
    }
}

void WitnessScene::drawNorthLandmark() {
    // Colossal dark charcoal-stone root-fused fortress-pagoda at (0, -138), rising y = +8 -> +108.
    const float baseY = 8.0f;
    const float cx = 0.0f;
    const float cz = -138.0f;
    const Color plinth{36, 40, 42, 255};
    const Color shaft{30, 35, 38, 255};
    const Color rootStone{26, 31, 33, 255};
    const Color eave{24, 32, 36, 255};
    const Color sanctuaryGlow{168, 114, 58, 255};

    // Massive base plinth + tapering dark tower shaft.
    drawBoxCenter({cx, baseY + 12.0f, cz}, {44.0f, 24.0f, 32.0f}, plinth);
    drawBoxCenter({cx, baseY + 38.0f, cz}, {30.0f, 34.0f, 22.0f}, shaft);
    drawBoxCenter({cx, baseY + 66.0f, cz}, {21.0f, 26.0f, 16.0f}, mulShade(shaft, 0.92f));
    drawBoxCenter({cx, baseY + 89.0f, cz}, {13.0f, 22.0f, 11.0f}, mulShade(shaft, 0.85f));
    // Three overhanging ancient slate eave tiers.
    drawBoxCenter({cx, baseY + 25.0f, cz}, {52.0f, 3.0f, 38.0f}, eave);
    drawBoxCenter({cx, baseY + 55.0f, cz}, {38.0f, 2.8f, 28.0f}, eave);
    drawBoxCenter({cx, baseY + 79.0f, cz}, {27.0f, 2.4f, 21.0f}, eave);
    drawBoxCenter({cx, baseY + 100.5f, cz}, {18.0f, 2.2f, 15.0f}, eave);
    // Flanking cliff-root buttresses anchoring monolith into the mountain ridge.
    drawBoxCenter({cx - 23.0f, baseY + 18.0f, cz + 4.0f}, {14.0f, 36.0f, 18.0f}, rootStone, 1.0f,
                  0.0f, 0.0f, 12.0f);
    drawBoxCenter({cx + 23.0f, baseY + 18.0f, cz + 4.0f}, {14.0f, 36.0f, 18.0f}, rootStone, 1.0f,
                  0.0f, 0.0f, -12.0f);
    // Single dim warm sanctuary window — tiny human anchor inside massive indifference.
    drawBoxCenter({cx, baseY + 64.0f, cz + 8.3f}, {2.2f, 4.6f, 0.5f}, sanctuaryGlow);
}

void WitnessScene::drawCompoundProps(const WitnessCamera& cam, bool indoorCull) {
    const Camera3D& rc = cam.raylibCamera();
    const Vector3 tgt = rc.target;
    const Vector3 cpCam = rc.position;
    float fwdX = tgt.x - cpCam.x;
    float fwdZ = tgt.z - cpCam.z;
    const float fLen = std::sqrt(fwdX * fwdX + fwdZ * fwdZ);
    if (fLen > 1e-4f) {
        fwdX /= fLen;
        fwdZ /= fLen;
    } else {
        fwdX = 0.0f;
        fwdZ = -1.0f;
    }
    auto inViewXZ = [&](float x, float z, float maxDist2, float backPad) -> bool {
        const float dx = x - tgt.x;
        const float dz = z - tgt.z;
        if (dx * dx + dz * dz > maxDist2) return false;
        const float dot = (x - cpCam.x) * fwdX + (z - cpCam.z) * fwdZ;
        return dot >= -backPad;
    };

    const Color stonePlinth{60, 62, 60, 255};
    const Color plaster{112, 108, 98, 255};
    const Color timber{64, 46, 36, 255};
    const Color roofSlate{46, 58, 62, 255};
    const Color stallCloth{94, 78, 62, 255};
    const Color lanternGlow{224, 156, 76, 255};
    const Color pineLeaf{40, 56, 46, 255};
    const Color bambooLeaf{54, 74, 54, 255};
    const Color broadLeaf{48, 64, 46, 255};
    const Color rockCol{68, 70, 68, 255};
    const Color altarJade{142, 186, 178, 255};

    for (const CachedProp& cp : compoundProps_) {
        const Prop& p = cp.prop;
        const float px = static_cast<float>(p.x);
        const float pz = static_cast<float>(p.z);
        if (indoorCull) {
            const float dxDoor = px - (-7.0f);
            const float dzDoor = pz - 98.0f;
            if (dxDoor * dxDoor + dzDoor * dzDoor > 26.0f * 26.0f) continue;
        }

        float maxD2 = 1764.0f;  // 42 m default (fog-matched)
        float backPad = 6.0f;
        switch (p.kind) {
            case PropKind::Hall:
            case PropKind::House:
            case PropKind::Tower:
            case PropKind::Altar:
            case PropKind::Gate:
                maxD2 = 3364.0f;  // 58 m
                backPad = 10.0f;
                break;
            case PropKind::TrainingPost:
            case PropKind::Rock:
                maxD2 = 900.0f;   // 30 m
                backPad = 4.0f;
                break;
            default:
                break;
        }
        if (!inViewXZ(px, pz, maxD2, backPad)) continue;

        const float y = cp.baseY;
        const float yawDeg = -p.yaw * (180.0f / 3.14159265f);
        const float alpha = cam.propCutoutAlpha(p.seed);

        switch (p.kind) {
            case PropKind::Hall:
            case PropKind::House: {
                const float wh = p.wallH;
                const float rh = p.roofH;
                const Color wallCol =
                    (p.style == 1) ? mulShade(plaster, 1.06f)
                                   : ((p.style == 3) ? mulShade(timber, 1.18f) : plaster);
                if (alpha >= 0.99f) {
                    drawBoxCenter({px, y + 0.3f, pz}, {p.w + 0.35f, 0.6f, p.d + 0.35f}, stonePlinth,
                                  1.0f, 0.0f, yawDeg);
                }
                drawBoxCenter({px, y + 0.6f + wh * 0.5f, pz}, {p.w, wh, p.d}, wallCol, alpha, 0.0f,
                              yawDeg);
                drawBoxCenter({px, y + 0.6f + wh + rh * 0.32f, pz},
                              {p.w + 1.1f, rh * 0.65f, p.d + 1.1f}, roofSlate, alpha, 0.0f, yawDeg);
                break;
            }
            case PropKind::Tower: {
                drawBoxCenter({px, y + 0.8f, pz}, {p.w + 0.45f, 1.6f, p.d + 0.45f}, stonePlinth,
                              alpha, 0.0f, yawDeg);
                drawBoxCenter({px, y + 1.6f + p.wallH * 0.5f, pz}, {p.w, p.wallH, p.d}, timber,
                              alpha, 0.0f, yawDeg);
                drawBoxCenter({px, y + 1.6f + p.wallH + p.roofH * 0.35f, pz},
                              {p.w + 1.5f, p.roofH * 0.7f, p.d + 1.5f}, roofSlate, alpha, 0.0f,
                              yawDeg);
                break;
            }
            case PropKind::Altar: {
                drawBoxCenter({px, y + 0.25f, pz}, {4.4f, 0.5f, 4.4f}, stonePlinth);
                drawBoxCenter({px, y + 0.65f, pz}, {2.8f, 0.35f, 2.8f}, mulShade(stonePlinth, 1.25f));
                const float off = 1.65f;
                drawBoxCenter({px - off, y + 1.4f, pz - off}, {0.32f, 2.2f, 0.32f}, stonePlinth);
                drawBoxCenter({px + off, y + 1.4f, pz - off}, {0.32f, 2.2f, 0.32f}, stonePlinth);
                drawBoxCenter({px - off, y + 1.4f, pz + off}, {0.32f, 2.2f, 0.32f}, stonePlinth);
                drawBoxCenter({px + off, y + 1.4f, pz + off}, {0.32f, 2.2f, 0.32f}, stonePlinth);
                drawBoxCenter({px, y + 1.85f, pz}, {0.55f, 0.90f, 0.55f}, altarJade, 1.0f, 0.0f,
                              45.0f);
                break;
            }
            case PropKind::Stall: {
                drawBoxCenter({px, y + 0.45f, pz}, {2.0f, 0.9f, 1.1f}, timber, alpha, 0.0f, yawDeg);
                drawBoxCenter({px - 0.85f, y + 1.1f, pz}, {0.14f, 2.2f, 0.14f}, timber, alpha);
                drawBoxCenter({px + 0.85f, y + 1.1f, pz}, {0.14f, 2.2f, 0.14f}, timber, alpha);
                drawBoxCenter({px, y + 2.25f, pz}, {2.35f, 0.18f, 1.65f}, stallCloth, alpha, 0.0f,
                              yawDeg);
                break;
            }
            case PropKind::Well: {
                drawCyl(px, pz, y, y + 0.85f, 0.95f, stonePlinth);
                drawBoxCenter({px, y + 1.5f, pz}, {2.0f, 0.14f, 0.18f}, timber);
                drawBoxCenter({px, y + 2.15f, pz}, {2.2f, 0.25f, 1.5f}, roofSlate);
                break;
            }
            case PropKind::Lantern: {
                drawBoxCenter({px, y + 1.3f, pz}, {0.14f, 2.6f, 0.14f}, timber);
                drawBoxCenter({px, y + 2.55f, pz}, {0.34f, 0.36f, 0.34f}, lanternGlow);
                break;
            }
            case PropKind::TrainingPost: {
                drawBoxCenter({px, y + 0.85f, pz}, {0.22f, 1.7f, 0.22f}, timber);
                drawBoxCenter({px, y + 1.28f, pz}, {0.95f, 0.14f, 0.14f}, mulShade(timber, 1.15f));
                break;
            }
            case PropKind::Broadleaf: {
                const float h = 3.2f * p.size;
                drawCyl(px, pz, y, y + h * 0.55f, 0.22f * p.size, timber, alpha);
                drawBoxCenter({px, y + h * 0.72f, pz}, {2.4f * p.size, 1.8f * p.size, 2.4f * p.size},
                              broadLeaf, alpha, 0.0f, static_cast<float>(p.seed % 90u));
                break;
            }
            case PropKind::Conifer: {
                const float h = 4.6f * p.size;
                drawCyl(px, pz, y, y + h * 0.4f, 0.20f * p.size, timber, alpha);
                drawBoxCenter({px, y + h * 0.55f, pz}, {2.2f * p.size, 1.6f * p.size, 2.2f * p.size},
                              pineLeaf, alpha, 0.0f, static_cast<float>(p.seed % 90u));
                drawBoxCenter({px, y + h * 0.86f, pz}, {1.35f * p.size, 1.8f * p.size, 1.35f * p.size},
                              mulShade(pineLeaf, 1.08f), alpha, 0.0f, 45.0f);
                break;
            }
            case PropKind::Bamboo: {
                const float h = 4.8f * p.size;
                drawCyl(px, pz, y, y + h, 0.09f * p.size, {74, 88, 62, 255}, alpha);
                drawBoxCenter({px, y + h * 0.86f, pz}, {1.5f * p.size, 1.2f * p.size, 1.5f * p.size},
                              bambooLeaf, alpha);
                break;
            }
            case PropKind::Rock: {
                const float s = p.size;
                drawBoxCenter({px, y + 0.35f * s, pz}, {1.25f * s, 0.75f * s, 1.05f * s}, rockCol,
                              1.0f, 0.0f, static_cast<float>(p.seed % 180u));
                break;
            }
            case PropKind::Gate: {
                const bool alongZ = std::fabs(std::sin(p.yaw)) > 0.7f;
                if (alongZ) {
                    drawBoxCenter({px, y + 3.6f, pz - 4.6f}, {2.0f, 7.2f, 1.6f}, stonePlinth, alpha);
                    drawBoxCenter({px, y + 3.6f, pz + 4.6f}, {2.0f, 7.2f, 1.6f}, stonePlinth, alpha);
                    drawBoxCenter({px, y + 5.5f, pz}, {2.4f, 2.0f, 11.4f}, timber, alpha);
                    drawBoxCenter({px, y + 6.9f, pz}, {4.0f, 0.5f, 12.8f}, roofSlate, alpha);
                    if (cam.gatesClosed()) {
                        drawBoxCenter({px, y + 2.1f, pz}, {0.6f, 4.2f, 7.6f}, timber, alpha);
                    }
                } else {
                    drawBoxCenter({px - 4.6f, y + 3.6f, pz}, {1.6f, 7.2f, 2.0f}, stonePlinth, alpha);
                    drawBoxCenter({px + 4.6f, y + 3.6f, pz}, {1.6f, 7.2f, 2.0f}, stonePlinth, alpha);
                    drawBoxCenter({px, y + 5.5f, pz}, {11.4f, 2.0f, 2.4f}, timber, alpha);
                    drawBoxCenter({px, y + 6.9f, pz}, {12.8f, 0.5f, 4.0f}, roofSlate, alpha);
                    if (cam.gatesClosed()) {
                        drawBoxCenter({px, y + 2.1f, pz}, {7.6f, 4.2f, 0.6f}, timber, alpha);
                    }
                }
                break;
            }
            default:
                break;
        }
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
            if (b.alpha >= 0.99f) {
                // Low stone foundation plinth along wall base.
                if (b.min.y <= y0 + 0.05f) {
                    drawBox({b.min.x - 0.03f, y0, b.min.z - 0.03f},
                            {b.max.x + 0.03f, y0 + 0.85f, b.max.z + 0.03f}, plinth, 1.0f);
                }
                // Dark timber top plate.
                drawBox({b.min.x - 0.04f, ceilY - 0.35f, b.min.z - 0.04f},
                        {b.max.x + 0.04f, ceilY, b.max.z + 0.04f}, timber, 1.0f);
            }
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

void WitnessScene::drawEntities(const WitnessCamera& cam, const Simulation& sim, double worldTime,
                                bool indoorCull) {
    const float dt = (lastWorldTime_ > 0.0 && worldTime >= lastWorldTime_)
                         ? std::clamp(static_cast<float>(worldTime - lastWorldTime_), 0.001f, 0.05f)
                         : (1.0f / 60.0f);
    lastWorldTime_ = worldTime;

    const RigBoxDrawFn rigDraw = [this](const Matrix& m, Color tint, float alpha) {
        drawBoxMatrix(m, tint, alpha);
    };

    const Vector3 tgt = cam.raylibCamera().target;

    // Articulated player rig (exponential pose damping, zero pop transitions).
    const Player& pl = sim.debugPlayer();
    const float playerGroundY = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
    playerRig_.update(pl, dt, worldTime);
    playerRig_.draw(rigDraw, pl, playerGroundY, 1.0f);

    // Precompute camera -> player ray for foreground NPC sight-corridor fading.
    const Vector3 cp = cam.raylibCamera().position;
    const Vector3 pp{static_cast<float>(pl.pos.x), playerGroundY + 1.0f,
                     static_cast<float>(pl.pos.z)};
    const Vector3 seg{pp.x - cp.x, pp.y - cp.y, pp.z - cp.z};
    const float segLen = std::sqrt(seg.x * seg.x + seg.y * seg.y + seg.z * seg.z);
    const Vector3 segDir = segLen > 0.05f ? Vector3{seg.x / segLen, seg.y / segLen, seg.z / segLen}
                                          : Vector3{0.0f, 0.0f, 1.0f};
    float fwdX = tgt.x - cp.x;
    float fwdZ = tgt.z - cp.z;
    const float fLen = std::sqrt(fwdX * fwdX + fwdZ * fwdZ);
    if (fLen > 1e-4f) {
        fwdX /= fLen;
        fwdZ /= fLen;
    } else {
        fwdX = 0.0f;
        fwdZ = -1.0f;
    }
    auto inFrontXZ = [&](float x, float z) -> bool {
        return ((x - cp.x) * fwdX + (z - cp.z) * fwdZ) >= -6.0f;
    };

    // Articulated visible villagers within draw radius (only alive && !inside).
    for (const Villager& v : sim.debugVillagers()) {
        if (!v.alive || v.inside) continue;
        const float vx = static_cast<float>(v.pos.x);
        const float vz = static_cast<float>(v.pos.z);
        if (indoorCull) {
            const float ddx = vx - (-7.0f);
            const float ddz = vz - 98.0f;
            if (ddx * ddx + ddz * ddz > 28.0f * 28.0f) continue;
        }
        const float dx = vx - tgt.x;
        const float dz = vz - tgt.z;
        if (dx * dx + dz * dz > 52.0f * 52.0f || !inFrontXZ(vx, vz)) continue;
        const float vy = sim.debugGroundHeight(v.pos.x, v.pos.z);
        float npcAlpha = 1.0f;
        if (segLen > 0.2f &&
            rayIntersectsCylinderY(cp, segDir, segLen - 0.1f, vx, vz, vy, vy + 1.70f, 0.35f)) {
            npcAlpha = std::min(0.28f, cam.npcCutoutAlpha());
        }
        drawVillagerRig(rigDraw, v, vy, npcAlpha);
    }

    // Articulated enemies (Bloodfang Hound with windup crouch / lunge / stride).
    for (const Enemy& e : sim.debugEnemies()) {
        if (!e.alive && e.deathT > 1.8f) continue;
        const float ex = static_cast<float>(e.pos.x);
        const float ez = static_cast<float>(e.pos.z);
        if (indoorCull) {
            const float ddx = ex - (-7.0f);
            const float ddz = ez - 98.0f;
            if (ddx * ddx + ddz * ddz > 28.0f * 28.0f) continue;
        }
        const float dx = ex - tgt.x;
        const float dz = ez - tgt.z;
        if (dx * dx + dz * dz > 58.0f * 58.0f || !inFrontXZ(ex, ez)) continue;
        const float ey = sim.debugGroundHeight(e.pos.x, e.pos.z);
        drawHoundRig(rigDraw, e, ey, worldTime);
    }

    // Primeval Stone pickups (restrained mineral-jade crystal, zero neon).
    for (const Pickup& pk : sim.debugPickups()) {
        if (pk.collected) continue;
        const float px = static_cast<float>(pk.pos.x);
        const float pz = static_cast<float>(pk.pos.z);
        if (indoorCull) {
            const float ddx = px - (-7.0f);
            const float ddz = pz - 98.0f;
            if (ddx * ddx + ddz * ddz > 28.0f * 28.0f) continue;
        }
        const float dx = px - tgt.x;
        const float dz = pz - tgt.z;
        if (dx * dx + dz * dz > 42.0f * 42.0f || !inFrontXZ(px, pz)) continue;
        const float py = sim.debugGroundHeight(pk.pos.x, pk.pos.z) + pk.y + 0.30f +
                         0.08f * std::sin(static_cast<float>(worldTime) * 2.6f + pk.phase);
        const float spin = static_cast<float>(worldTime) * 55.0f + pk.phase * 40.0f;
        drawBoxCenter({px, py, pz}, {0.24f, 0.36f, 0.24f}, {142, 186, 178, 255}, 1.0f, 0.0f, spin);
    }

    // Restrained pale moon-jade 3D projectile crescents (zero neon bloom per Charter §2).
    for (const Projectile& pr : sim.debugProjectiles()) {
        if (!pr.alive) continue;
        const float u = clamp01(pr.t);
        const D2 q = pr.path.at(u);
        const float py = sim.debugGroundHeight(q.x, q.z) + 0.85f + std::sin(PI * u) * pr.height;
        const D2 d0 = pr.path.at(std::max(0.0f, u - 0.03f));
        const D2 d1 = pr.path.at(std::min(1.0f, u + 0.03f));
        const float yawDeg = -std::atan2(static_cast<float>(d1.z - d0.z),
                                         static_cast<float>(d1.x - d0.x)) *
                                 (180.0f / 3.14159265f) +
                             90.0f;
        drawBoxCenter({static_cast<float>(q.x), py, static_cast<float>(q.z)},
                      {0.62f, 0.10f, 0.22f}, {168, 206, 204, 255}, 1.0f, 0.0f, yawDeg);
    }

    // Restrained gold/bone 3D diamond lock-on reticle (zero neon).
    if (sim.debugHasLockOn()) {
        const D2 lp = sim.debugLockOnPos();
        const float lx = static_cast<float>(lp.x);
        const float lz = static_cast<float>(lp.z);
        const float ly = sim.debugGroundHeight(lp.x, lp.z);
        const float spin = static_cast<float>(worldTime) * 45.0f;
        drawBoxCenter({lx, ly + 1.35f, lz}, {0.16f, 0.16f, 0.16f}, {214, 186, 126, 255},
                      1.0f, 45.0f, spin);
    }
}

void WitnessScene::drawRainStreaks(const WitnessCamera& cam, const Simulation& sim,
                                   double worldTime) {
    // Presentation-only deterministic rain; suppressed inside ProofHall interior volume.
    const Camera3D& rc = cam.raylibCamera();
    const float baseY = sim.debugGroundHeight(rc.target.x, rc.target.z);
    const float ceilY = kTerraceY + kProofHall.ceilingH;
    const float t = static_cast<float>(worldTime);

    rlBegin(RL_LINES);
    rlColor4ub(162, 182, 190, 96);
    constexpr int kDrops = 220;
    for (int i = 0; i < kDrops; ++i) {
        const uint32_t s = static_cast<uint32_t>(i * 7919 + 1337);
        const float rx = rc.target.x + (hashUnit(s) - 0.5f) * 34.0f;
        const float rz = rc.target.z + (hashUnit(s + 17U) - 0.5f) * 34.0f;
        const float phase = std::fmod(hashUnit(s + 53U) * 14.0f + t * 13.5f, 14.0f);
        const float ry = baseY + 14.0f - phase;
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
    if (!cacheBuilt_) buildCompoundCache(sim.debugWorld());

    const Camera3D& rc = cam.raylibCamera();
    const float viewPos[3] = {rc.position.x, rc.position.y, rc.position.z};
    const float t = static_cast<float>(worldTime);
    const float flicker = 0.94f + 0.06f * std::sin(t * 4.3f);
    const float mistBaseY = std::clamp(rc.target.y - 2.3f, -8.0f, 8.0f);

    // Select 5 lanterns: exact Proof Slice set in the South Gate/ProofHall zone
    // (cached so SetShaderValueV is uploaded once), nearest 5 elsewhere.
    const bool inProofSlice = (rc.target.z > 75.0f && std::fabs(rc.target.x) < 35.0f) ||
                              compoundLanterns_.size() <= 5;
    if (!(inProofSlice && lastLampsWereProofSlice_)) {
        std::memset(lastLampData_, 0, sizeof(lastLampData_));
        if (inProofSlice) {
            const size_t n = std::min<size_t>(5, compoundLanterns_.size());
            for (size_t i = 0; i < n; ++i) {
                lastLampData_[i * 4 + 0] = compoundLanterns_[i].x;
                lastLampData_[i * 4 + 1] = compoundLanterns_[i].y;
                lastLampData_[i * 4 + 2] = compoundLanterns_[i].z;
                lastLampData_[i * 4 + 3] = compoundLanterns_[i].strength;
            }
        } else {
            struct Cand {
                float d2;
                size_t idx;
            };
            std::vector<Cand> cands;
            cands.reserve(compoundLanterns_.size());
            for (size_t i = 0; i < compoundLanterns_.size(); ++i) {
                const float dx = compoundLanterns_[i].x - rc.target.x;
                const float dy = compoundLanterns_[i].y - rc.target.y;
                const float dz = compoundLanterns_[i].z - rc.target.z;
                cands.push_back({dx * dx + dy * dy + dz * dz, i});
            }
            std::partial_sort(cands.begin(), cands.begin() + 5, cands.end(),
                              [](const Cand& a, const Cand& b) { return a.d2 < b.d2; });
            for (size_t i = 0; i < 5; ++i) {
                const LampEntry& le = compoundLanterns_[cands[i].idx];
                lastLampData_[i * 4 + 0] = le.x;
                lastLampData_[i * 4 + 1] = le.y;
                lastLampData_[i * 4 + 2] = le.z;
                lastLampData_[i * 4 + 3] = le.strength;
            }
        }
        if (opaqueShader_.locLamps >= 0) {
            SetShaderValueV(opaqueShader_.shader, opaqueShader_.locLamps, lastLampData_,
                            SHADER_UNIFORM_VEC4, 5);
        }
        cutoutLampsDirty_ = true;
        lastLampsWereProofSlice_ = inProofSlice;
    }

    auto uploadFrameUniforms = [&](const WitnessShader& ws) {
        SetShaderValue(ws.shader, ws.locViewPos, viewPos, SHADER_UNIFORM_VEC3);
        SetShaderValue(ws.shader, ws.locFlicker, &flicker, SHADER_UNIFORM_FLOAT);
        SetShaderValue(ws.shader, ws.locMistBaseY, &mistBaseY, SHADER_UNIFORM_FLOAT);
    };

    cutoutQueue_.clear();
    lastCutoutAlpha_ = -1.0f;
    uploadFrameUniforms(opaqueShader_);
    unitCube_.materials[0].shader = opaqueShader_.shader;
    unitCyl_.materials[0].shader = opaqueShader_.shader;

    const Player& pl = sim.debugPlayer();
    const bool indoorCull = insideProofHallInterior(pl.pos.x, pl.pos.z, 0.0) &&
                            insideProofHallInterior(rc.position.x, rc.position.z, -0.3) &&
                            rc.position.y < (kTerraceY + kProofHall.ceilingH);

    ClearBackground(mistClearColor());
    rlSetClipPlanes(kNearPlane, kFarPlane);
    BeginMode3D(rc);
    // Pass 1: all opaque draws in one uninterrupted Early-Z pass (front-to-back).
    drawEntities(cam, sim, worldTime, indoorCull);
    drawProofHall(cam);
    drawSouthGateAndWalls(cam);
    drawCompoundProps(cam, indoorCull);
    drawEnvironment(cam, indoorCull);

    // Pass 2: deferred cutout draws in one uninterrupted shader pass (zero ping-ponging).
    if (!cutoutQueue_.empty()) {
        uploadFrameUniforms(cutoutShader_);
        if (cutoutLampsDirty_) {
            if (cutoutShader_.locLamps >= 0) {
                SetShaderValueV(cutoutShader_.shader, cutoutShader_.locLamps, lastLampData_,
                                SHADER_UNIFORM_VEC4, 5);
            }
            cutoutLampsDirty_ = false;
        }
        unitCube_.materials[0].shader = cutoutShader_.shader;
        unitCyl_.materials[0].shader = cutoutShader_.shader;
        for (const CutoutDraw& cd : cutoutQueue_) {
            if (std::fabs(cd.alpha - lastCutoutAlpha_) > 1e-4f) {
                SetShaderValue(cutoutShader_.shader, cutoutShader_.locCutoutAlpha, &cd.alpha,
                               SHADER_UNIFORM_FLOAT);
                lastCutoutAlpha_ = cd.alpha;
            }
            if (cd.kind == 0) {
                unitCube_.transform = MatrixIdentity();
                if (std::fabs(cd.rotX) > 1e-4f) {
                    DrawModelEx(unitCube_, cd.pos, {1.0f, 0.0f, 0.0f}, cd.rotX, cd.size, cd.tint);
                } else if (std::fabs(cd.rotZ) > 1e-4f) {
                    DrawModelEx(unitCube_, cd.pos, {0.0f, 0.0f, 1.0f}, cd.rotZ, cd.size, cd.tint);
                } else {
                    DrawModelEx(unitCube_, cd.pos, {0.0f, 1.0f, 0.0f}, cd.rotY, cd.size, cd.tint);
                }
            } else if (cd.kind == 1) {
                unitCube_.transform = cd.mat;
                DrawModel(unitCube_, {0.0f, 0.0f, 0.0f}, 1.0f, cd.tint);
                unitCube_.transform = MatrixIdentity();
            } else {
                DrawModelEx(unitCyl_, cd.pos, {0.0f, 1.0f, 0.0f}, 0.0f, cd.size, cd.tint);
            }
        }
        unitCube_.materials[0].shader = opaqueShader_.shader;
        unitCyl_.materials[0].shader = opaqueShader_.shader;
    }

    if (drawRain && !indoorCull) drawRainStreaks(cam, sim, worldTime);
    EndMode3D();
}

void WitnessScene::drawUiText(const char* text, float x, float y, float fontSize, Color color,
                              bool bold) const {
    const Font& font = (bold && uiFontBoldLoaded_)
                           ? uiFontBold_
                           : (uiFontLoaded_ ? uiFont_ : GetFontDefault());
    const float spacing = bold ? (fontSize * 0.03f) : (fontSize * 0.02f);
    DrawTextEx(font, text, {std::floor(x), std::floor(y)}, fontSize, spacing, color);
}

float WitnessScene::measureUiText(const char* text, float fontSize, bool bold) const {
    const Font& font = (bold && uiFontBoldLoaded_)
                           ? uiFontBold_
                           : (uiFontLoaded_ ? uiFont_ : GetFontDefault());
    const float spacing = bold ? (fontSize * 0.03f) : (fontSize * 0.02f);
    return MeasureTextEx(font, text, fontSize, spacing).x;
}

void WitnessScene::renderMinimalHud(const WitnessCamera& cam, const Simulation& sim, int viewW,
                                    int viewH, bool showTelemetry) const {
    const float sx = static_cast<float>(viewW) / 1280.0f;
    const float sy = static_cast<float>(viewH) / 720.0f;
    const float s = std::clamp(std::min(sx, sy), 0.72f, 1.40f);
    const int pad = static_cast<int>(18.0f * s);

    // Subtle restrained top-left identity badge inside safe rect.
    const Player& pl = sim.debugPlayer();
    const CharacterIdentity& cid = sim.debugCharacter();
    const int bw = static_cast<int>(248.0f * s);
    const int bh = static_cast<int>(64.0f * s);
    DrawRectangle(pad, pad, bw, bh, {16, 21, 25, 186});
    DrawRectangleLines(pad, pad, bw, bh, {164, 148, 118, 115});
    char hdrBuf[96];
    std::snprintf(hdrBuf, sizeof(hdrBuf), "%s  |  Grade %s (%d%%)", cid.name.c_str(),
                  aptitudeGradeName(cid.aptitude), cid.aperturePct);
    drawUiText(hdrBuf, static_cast<float>(pad) + 12.0f * s, static_cast<float>(pad) + 7.0f * s,
               14.0f * s, {226, 218, 202, 240}, true);
    char vitBuf[64];
    std::snprintf(vitBuf, sizeof(vitBuf), "HP %.0f/%.0f  |  Stones %d/%d", pl.hp, pl.maxHp,
                  sim.debugStones(), STONES_NEEDED);
    drawUiText(vitBuf, static_cast<float>(pad) + 12.0f * s, static_cast<float>(pad) + 27.0f * s,
               12.5f * s, {204, 118, 106, 232}, false);
    const float clk = sim.debugDayClock();
    const int hr = static_cast<int>(clk) % 24;
    std::snprintf(vitBuf, sizeof(vitBuf), "%s (%02d:00)  |  Rank %d", phaseName(phaseAt(clk)), hr,
                  sim.debugPlayerRank());
    drawUiText(vitBuf, static_cast<float>(pad) + 12.0f * s, static_cast<float>(pad) + 44.0f * s,
               12.0f * s, {178, 190, 194, 220}, false);

    // Restrained oppressive presence signal when a higher-rank entity is nearby.
    const float pressure = sim.debugAuraPressure();
    if (pressure > 0.05f) {
        const int pw = static_cast<int>(304.0f * s);
        const int ph = static_cast<int>(26.0f * s);
        const int px = (viewW - pw) / 2;
        const int py = pad;
        DrawRectangle(px, py, pw, ph, {24, 18, 20, 192});
        DrawRectangle(px + 2, py + ph - 5, static_cast<int>((pw - 4) * std::min(1.0f, pressure)), 3,
                      {168, 56, 48, 225});
        DrawRectangleLines(px, py, pw, ph, {168, 72, 62, 165});
        const char* pLabel = "OPPRESSIVE PRESENCE - HIGHER RANK";
        const float fsz = 11.5f * s;
        drawUiText(pLabel, static_cast<float>(px) + (static_cast<float>(pw) - measureUiText(pLabel, fsz, true)) * 0.5f,
                   static_cast<float>(py) + 5.0f * s, fsz, {222, 192, 182, 235}, true);
    }

    if (showTelemetry) {
        const WitnessMetrics& m = cam.metrics();
        const LoadoutSummary& ls = sim.debugLoadoutSummary();
        const int tw = static_cast<int>(320.0f * s);
        const int th = static_cast<int>(130.0f * s);
        const int tx = viewW - pad - tw;
        const int ty = pad;
        DrawRectangle(tx, ty, tw, th, {16, 21, 25, 192});
        DrawRectangleLines(tx, ty, tw, th, {164, 148, 118, 115});
        char line[96];
        const float lx = static_cast<float>(tx) + 12.0f * s;
        const float fsz = 12.0f * s;
        std::snprintf(line, sizeof(line), "H: %.1f%%  Anchor: %.2f  Band: %s",
                      m.charHeightFrac * 100.0f, m.feetAnchorYFrac, m.inFramingBand ? "OK" : "OUT");
        drawUiText(line, lx, static_cast<float>(ty) + 10.0f * s, fsz, {224, 216, 200, 235}, true);
        std::snprintf(line, sizeof(line), "Yaw: %.1f deg (%.1f/s)  dCam: %.3f m",
                      m.yawDeg, m.yawSpeedDeg, m.stepDist);
        drawUiText(line, lx, static_cast<float>(ty) + 29.0f * s, fsz, {194, 206, 208, 230}, false);
        std::snprintf(line, sizeof(line), "VisRays: %d/9  RawBlk: %d  Cutout: %s",
                      m.visibleRays, m.rawBlockedRays, m.anyCutoutActive ? "ON" : "OFF");
        drawUiText(line, lx, static_cast<float>(ty) + 48.0f * s, fsz, {194, 206, 208, 230}, false);
        std::snprintf(line, sizeof(line), "Pos: (%.2f, %.2f)  Gates: %s",
                      pl.pos.x, pl.pos.z, cam.gatesClosed() ? "CLOSED" : "OPEN");
        drawUiText(line, lx, static_cast<float>(ty) + 67.0f * s, fsz, {194, 206, 208, 230}, false);
        std::snprintf(line, sizeof(line), "Rank %d  Wt %.1f  Str %.0f  Agi %.2fx",
                      sim.debugPlayerRank(), ls.totalWeight, ls.totalStrain, ls.effectiveAgility);
        drawUiText(line, lx, static_cast<float>(ty) + 86.0f * s, fsz, {194, 206, 208, 230}, false);
        drawUiText("WASD | MMB/Tab look | Z/X yaw | F lock | F3 | Esc", lx,
                   static_cast<float>(ty) + 106.0f * s, 11.0f * s, {158, 170, 172, 215}, false);
    }
}

}  // namespace re::witness
