#include "witness/witness_scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "raymath.h"
#include "rlgl.h"
#include "witness/witness_mesh.hpp"
#include "world/proof_slice.hpp"
#include "world/village_layout.hpp"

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
out vec2 fragTexCoord;
out vec4 fragColor;

void main() {
    vec4 wp = matModel * vec4(vertexPosition, 1.0);
    fragWorldPos = wp.xyz;
    // Orthogonal normal transform (avoids per-vertex 3x3 matrix inverse).
    mat3 nmat = mat3(normalize(matModel[0].xyz),
                     normalize(matModel[1].xyz),
                     normalize(matModel[2].xyz));
    fragNormal = normalize(nmat * vertexNormal);
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

// Opaque fast path: ZERO discard, ZERO Bayer table — keeps Intel UHD 620 Hardware Early-Z / HiZ active.
constexpr const char* kWitnessFragOpaqueGLSL = R"GLSL(
#version 330
in vec3 fragWorldPos;
in vec3 fragNormal;
in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;      // Albedo
uniform sampler2D mapNormal;     // Sobel tangent-space normal
uniform sampler2D mapRoughness;  // R=roughness, G=wetness, B=texAO
uniform vec4 colDiffuse;

uniform vec3 uViewPos;
uniform float uFlicker;
uniform float uFogDensity;
uniform vec3 uFogColor;
uniform float uMistBaseY;
uniform float uWorldUVScale;
uniform float uEmissive;
uniform vec4 uLamps[5];

out vec4 finalColor;

vec2 computeUV(vec3 wp, vec3 geomN, vec2 meshUV) {
    if (uWorldUVScale <= 0.0001) return meshUV;
    vec3 an = abs(geomN);
    if (an.y >= an.x && an.y >= an.z) return wp.xz * uWorldUVScale;
    if (an.x >= an.z) return wp.zy * uWorldUVScale;
    return wp.xy * uWorldUVScale;
}

vec3 perturbNormal(vec3 N, vec3 worldPos, vec2 uv, vec3 mapN) {
    vec3 dp1 = dFdx(worldPos);
    vec3 dp2 = dFdy(worldPos);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invMax = inversesqrt(max(dot(T, T), dot(B, B)) + 1e-8);
    mat3 tbn = mat3(T * invMax, B * invMax, N);
    return normalize(tbn * mapN);
}

vec3 evalLamp(vec4 lamp, vec3 wp, vec3 N, vec3 V, vec3 baseCol, float specExp, float wetness, float flicker) {
    vec3 toL = lamp.xyz - wp;
    float dist2 = dot(toL, toL);
    if (dist2 < 196.0) {
        float invD = inversesqrt(max(dist2, 0.0001));
        vec3 L = toL * invD;
        float diff = max(dot(N, L), 0.22); // gentle wrap for timber glow
        float att = 1.0 / (1.0 + 0.13 * dist2);
        vec3 lCol = vec3(1.0, 0.68, 0.34);
        float energy = att * lamp.w * flicker;
        vec3 outL = baseCol * lCol * (diff * energy);
        if (wetness > 0.14) {
            vec3 H = normalize(L + V);
            float ndh = max(dot(N, H), 0.0);
            float spec = pow(ndh, specExp) * wetness * 0.48;
            outL += lCol * (spec * energy);
        }
        return outL;
    }
    return vec3(0.0);
}

void main() {
    vec3 geomN = normalize(fragNormal);
    vec2 uv = computeUV(fragWorldPos, geomN, fragTexCoord);
    vec3 texCol = texture(texture0, uv).rgb;
    vec3 rwa = texture(mapRoughness, uv).rgb;
    float roughness = clamp(rwa.r, 0.08, 0.98);
    float wetness = rwa.g;
    float texAO = rwa.b;

    vec3 baseCol = texCol * colDiffuse.rgb * fragColor.rgb * mix(0.68, 1.0, texAO);

    vec3 lit;
    if (uEmissive > 0.01) {
        lit = mix(baseCol * 0.45, baseCol * (1.08 + 0.06 * uFlicker), uEmissive);
    } else {
        vec3 rawN = texture(mapNormal, uv).xyz * 2.0 - 1.0;
        vec3 N = geomN;
        if (abs(rawN.x) + abs(rawN.y) > 0.02) {
            N = perturbNormal(geomN, fragWorldPos, uv,
                              normalize(vec3(rawN.xy * 0.55, max(0.25, rawN.z))));
        }
        vec3 V = normalize(uViewPos - fragWorldPos);

        // Cold overcast sky + damp clay hemisphere ambient.
        float hemi = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
        vec3 ambient = mix(vec3(0.09, 0.10, 0.11), vec3(0.25, 0.31, 0.34), hemi);

        // Restrained high overcast directional key light (no harsh shadow maps).
        vec3 sunDir = normalize(vec3(0.45, 0.82, 0.35));
        float ndl = max(dot(N, sunDir), 0.0);
        lit = baseCol * (ambient + vec3(0.29, 0.34, 0.37) * ndl);

        // Wetness specular sheen from overcast sky.
        float specExp = mix(10.0, 64.0, (1.0 - roughness) * (0.45 + 0.55 * wetness));
        if (wetness > 0.14) {
            vec3 Hsun = normalize(sunDir + V);
            float specSun = pow(max(dot(N, Hsun), 0.0), specExp) * wetness * 0.24;
            lit += vec3(0.48, 0.58, 0.62) * specSun;
        }

        // Five rationed warm amber lantern lights (explicit unroll, zero dynamic indexing).
        lit += evalLamp(uLamps[0], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[1], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[2], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[3], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[4], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);

        // Subtle cold rim light for silhouette readability against dark mist.
        float r = 1.0 - max(dot(geomN, V), 0.0);
        float rim = r * r * r;
        lit += vec3(0.06, 0.09, 0.11) * rim;
    }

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
in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;      // Albedo
uniform sampler2D mapNormal;     // Sobel tangent-space normal
uniform sampler2D mapRoughness;  // R=roughness, G=wetness, B=texAO
uniform vec4 colDiffuse;

uniform vec3 uViewPos;
uniform float uCutoutAlpha;
uniform float uFlicker;
uniform float uFogDensity;
uniform vec3 uFogColor;
uniform float uMistBaseY;
uniform float uWorldUVScale;
uniform float uEmissive;
uniform vec4 uLamps[5];

out vec4 finalColor;

const float kBayer[16] = float[16](
     0.0/16.0,  8.0/16.0,  2.0/16.0, 10.0/16.0,
    12.0/16.0,  4.0/16.0, 14.0/16.0,  6.0/16.0,
     3.0/16.0, 11.0/16.0,  1.0/16.0,  9.0/16.0,
    15.0/16.0,  7.0/16.0, 13.0/16.0,  5.0/16.0
);

float bayer4x4(vec2 p) {
    ivec2 ip = ivec2(p) & 3;
    return kBayer[ip.y * 4 + ip.x];
}

vec2 computeUV(vec3 wp, vec3 geomN, vec2 meshUV) {
    if (uWorldUVScale <= 0.0001) return meshUV;
    vec3 an = abs(geomN);
    if (an.y >= an.x && an.y >= an.z) return wp.xz * uWorldUVScale;
    if (an.x >= an.z) return wp.zy * uWorldUVScale;
    return wp.xy * uWorldUVScale;
}

vec3 perturbNormal(vec3 N, vec3 worldPos, vec2 uv, vec3 mapN) {
    vec3 dp1 = dFdx(worldPos);
    vec3 dp2 = dFdy(worldPos);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invMax = inversesqrt(max(dot(T, T), dot(B, B)) + 1e-8);
    mat3 tbn = mat3(T * invMax, B * invMax, N);
    return normalize(tbn * mapN);
}

vec3 evalLamp(vec4 lamp, vec3 wp, vec3 N, vec3 V, vec3 baseCol, float specExp, float wetness, float flicker) {
    vec3 toL = lamp.xyz - wp;
    float dist2 = dot(toL, toL);
    if (dist2 < 196.0) {
        float invD = inversesqrt(max(dist2, 0.0001));
        vec3 L = toL * invD;
        float diff = max(dot(N, L), 0.22);
        float att = 1.0 / (1.0 + 0.13 * dist2);
        vec3 lCol = vec3(1.0, 0.68, 0.34);
        float energy = att * lamp.w * flicker;
        vec3 outL = baseCol * lCol * (diff * energy);
        if (wetness > 0.14) {
            vec3 H = normalize(L + V);
            float ndh = max(dot(N, H), 0.0);
            float spec = pow(ndh, specExp) * wetness * 0.48;
            outL += lCol * (spec * energy);
        }
        return outL;
    }
    return vec3(0.0);
}

void main() {
    // Sight-corridor dithered cutout (single pass, zero transparency sorting).
    if (uCutoutAlpha < 0.99) {
        if (bayer4x4(gl_FragCoord.xy) > uCutoutAlpha) discard;
    }

    vec3 geomN = normalize(fragNormal);
    vec2 uv = computeUV(fragWorldPos, geomN, fragTexCoord);
    vec3 texCol = texture(texture0, uv).rgb;
    vec3 rwa = texture(mapRoughness, uv).rgb;
    float roughness = clamp(rwa.r, 0.08, 0.98);
    float wetness = rwa.g;
    float texAO = rwa.b;

    vec3 baseCol = texCol * colDiffuse.rgb * fragColor.rgb * mix(0.68, 1.0, texAO);

    vec3 lit;
    if (uEmissive > 0.01) {
        lit = mix(baseCol * 0.45, baseCol * (1.08 + 0.06 * uFlicker), uEmissive);
    } else {
        vec3 rawN = texture(mapNormal, uv).xyz * 2.0 - 1.0;
        vec3 N = geomN;
        if (abs(rawN.x) + abs(rawN.y) > 0.02) {
            N = perturbNormal(geomN, fragWorldPos, uv,
                              normalize(vec3(rawN.xy * 0.55, max(0.25, rawN.z))));
        }
        vec3 V = normalize(uViewPos - fragWorldPos);

        float hemi = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
        vec3 ambient = mix(vec3(0.09, 0.10, 0.11), vec3(0.25, 0.31, 0.34), hemi);
        vec3 sunDir = normalize(vec3(0.45, 0.82, 0.35));
        float ndl = max(dot(N, sunDir), 0.0);
        lit = baseCol * (ambient + vec3(0.29, 0.34, 0.37) * ndl);

        float specExp = mix(10.0, 64.0, (1.0 - roughness) * (0.45 + 0.55 * wetness));
        if (wetness > 0.14) {
            vec3 Hsun = normalize(sunDir + V);
            float specSun = pow(max(dot(N, Hsun), 0.0), specExp) * wetness * 0.24;
            lit += vec3(0.48, 0.58, 0.62) * specSun;
        }

        lit += evalLamp(uLamps[0], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[1], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[2], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[3], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);
        lit += evalLamp(uLamps[4], fragWorldPos, N, V, baseCol, specExp, wetness, uFlicker);

        float r = 1.0 - max(dot(geomN, V), 0.0);
        float rim = r * r * r;
        lit += vec3(0.06, 0.09, 0.11) * rim;
    }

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

// Volumetric lantern light cone shader (adapted from V.1 ENGGINE-- rl_renderer.cpp).
constexpr const char* kLightConeVertGLSL = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 fragWorldPos;
out vec2 fragTexCoord;
out vec4 fragColor;

void main() {
    vec4 wp = matModel * vec4(vertexPosition, 1.0);
    fragWorldPos = wp.xyz;
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

constexpr const char* kLightConeFragGLSL = R"GLSL(
#version 330
in vec3 fragWorldPos;
in vec2 fragTexCoord;
in vec4 fragColor;

uniform vec3 uViewPos;
uniform float uFlicker;
uniform float uFogDensity;
uniform vec3 uFogColor;

out vec4 finalColor;

void main() {
    float radialFade = clamp(1.0 - fragTexCoord.y, 0.0, 1.0);
    float softCone = radialFade * radialFade * (0.45 + 0.55 * radialFade);
    float distCam = length(uViewPos - fragWorldPos);
    float fogFade = exp(-distCam * uFogDensity * 0.65);
    float alpha = fragColor.a * softCone * fogFade;
    vec3 col = fragColor.rgb * (0.80 + 0.30 * radialFade) * uFlicker;
    finalColor = vec4(col, alpha);
}
)GLSL";

// Unified Dual Post-Processing Shader (adapted from V.1 ENGGINE-- rl_renderer.cpp):
//   uPostMode == 0 -> Dark-Xianxia Atmospheric (9-tap warm bloom + ACES filmic + vignette)
//   uPostMode == 1 -> Crisp Retro (sharpen + ACES + fine grain + Bayer 4x4 dithering)
constexpr const char* kPostFragGLSL = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 uResolution;
uniform int uPostMode;
uniform float uTime;
out vec4 finalColor;

const float kBayer[16] = float[16](
     0.0/16.0,  8.0/16.0,  2.0/16.0, 10.0/16.0,
    12.0/16.0,  4.0/16.0, 14.0/16.0,  6.0/16.0,
     3.0/16.0, 11.0/16.0,  1.0/16.0,  9.0/16.0,
    15.0/16.0,  7.0/16.0, 13.0/16.0,  5.0/16.0
);

float bayer4x4(vec2 p) {
    ivec2 ip = ivec2(p) & 3;
    return kBayer[ip.y * 4 + ip.x];
}

float hashGrain(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec2 res = max(uResolution, vec2(1.0));
    vec2 px = 1.0 / res;

    vec3 col = texture(texture0, fragTexCoord).rgb;
    vec3 bSum = vec3(0.0);
    vec2 offs[8] = vec2[8](
        vec2( 1.5,  1.5), vec2(-1.5,  1.5), vec2( 1.5, -1.5), vec2(-1.5, -1.5),
        vec2( 3.2,  0.0), vec2(-3.2,  0.0), vec2( 0.0,  3.2), vec2( 0.0, -3.2)
    );
    for (int i = 0; i < 8; ++i) {
        vec3 s = texture(texture0, fragTexCoord + offs[i] * px).rgb;
        float lum = dot(s, vec3(0.2126, 0.7152, 0.0722));
        bSum += s * smoothstep(0.62, 1.25, lum);
    }

    vec2 uv = fragTexCoord * 2.0 - 1.0;
    if (uPostMode == 0) {
        col += (bSum * 0.125) * 0.36;
        col = acesToneMap(col * 1.18);
        float l = dot(col, vec3(0.299, 0.587, 0.114));
        col = mix(col * vec3(0.93, 0.99, 1.04), col * vec3(1.06, 1.00, 0.92), smoothstep(0.25, 0.78, l));
        float vig = 1.0 - dot(uv, uv) * 0.20;
        col *= clamp(vig, 0.72, 1.0);
    } else {
        vec3 blur = (texture(texture0, fragTexCoord + vec2(px.x, 0.0)).rgb +
                     texture(texture0, fragTexCoord - vec2(px.x, 0.0)).rgb +
                     texture(texture0, fragTexCoord + vec2(0.0, px.y)).rgb +
                     texture(texture0, fragTexCoord - vec2(0.0, px.y)).rgb) * 0.25;
        col = max(vec3(0.0), col + (col - blur) * 0.36);
        col += (bSum * 0.125) * 0.24;
        col = acesToneMap(col * 1.20);
        col = pow(clamp(col, 0.0, 1.0), vec3(1.05));
        float grain = (hashGrain(gl_FragCoord.xy + fract(uTime * 17.3) * 100.0) - 0.5) * 0.036;
        col = clamp(col + vec3(grain), 0.0, 1.0);
        float dither = (bayer4x4(gl_FragCoord.xy) - 0.5) / 24.0;
        col = floor(clamp(col + dither, 0.0, 1.0) * 24.0 + 0.5) / 24.0;
        float vig = 1.0 - dot(uv, uv) * 0.26;
        col *= clamp(vig, 0.64, 1.0);
    }

    finalColor = vec4(clamp(col, 0.0, 1.0), 1.0);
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

void unloadSharedModel(Model& model) {
    if (model.meshCount == 0 && model.materialCount == 0) return;
    if (model.materials != nullptr && model.materialCount > 0) {
        model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
        model.materials[0].maps[MATERIAL_MAP_NORMAL].texture = Texture2D{};
        model.materials[0].maps[MATERIAL_MAP_ROUGHNESS].texture = Texture2D{};
        model.materials[0].shader = Shader{};
    }
    UnloadModel(model);
    model = Model{};
}

// Allocates a raylib dynamic mesh buffer once (VBO slots: 0=pos, 1=uv, 2=norm, 3=col, 6=idx).
bool initDynamicStream(Mesh& mesh, int& outMaxVerts, int& outMaxTris,
                       std::vector<float>& posS, std::vector<float>& uvS,
                       std::vector<float>& normS, std::vector<unsigned char>& colS,
                       std::vector<unsigned short>& idxS, int maxVerts, int maxTris) {
    if (maxVerts <= 0 || maxTris <= 0 || maxVerts > 65535) return false;
    mesh = Mesh{};
    mesh.vertexCount = maxVerts;
    mesh.triangleCount = maxTris;
    const size_t vc = static_cast<size_t>(maxVerts);
    const size_t ic = static_cast<size_t>(maxTris) * 3u;
    mesh.vertices = static_cast<float*>(RL_CALLOC(vc * 3u, sizeof(float)));
    mesh.texcoords = static_cast<float*>(RL_CALLOC(vc * 2u, sizeof(float)));
    mesh.normals = static_cast<float*>(RL_CALLOC(vc * 3u, sizeof(float)));
    mesh.colors = static_cast<unsigned char*>(RL_CALLOC(vc * 4u, sizeof(unsigned char)));
    mesh.indices = static_cast<unsigned short*>(RL_CALLOC(ic, sizeof(unsigned short)));
    if (!mesh.vertices || !mesh.texcoords || !mesh.normals || !mesh.colors || !mesh.indices) {
        RL_FREE(mesh.vertices);
        RL_FREE(mesh.texcoords);
        RL_FREE(mesh.normals);
        RL_FREE(mesh.colors);
        RL_FREE(mesh.indices);
        mesh = Mesh{};
        return false;
    }
    UploadMesh(&mesh, true);
    outMaxVerts = maxVerts;
    outMaxTris = maxTris;
    posS.reserve(vc * 3u);
    uvS.reserve(vc * 2u);
    normS.reserve(vc * 3u);
    colS.reserve(vc * 4u);
    idxS.reserve(ic);
    return true;
}

bool uploadDynamicStream(Mesh& mesh, int maxVerts, int maxTris,
                         std::vector<float>& posS, std::vector<float>& uvS,
                         std::vector<float>& normS, std::vector<unsigned char>& colS,
                         std::vector<unsigned short>& idxS, const ParametricMesh& pm) {
    if (pm.empty()) return false;
    const int vCount = static_cast<int>(pm.vertices.size());
    const int tCount = static_cast<int>(pm.indices.size() / 3u);
    if (vCount <= 0 || tCount <= 0) return false;
    if (vCount > maxVerts || tCount > maxTris) {
        static bool warned = false;
        if (!warned) {
            std::printf("[witness] WARNING: dynamic player mesh (%d verts, %d tris) exceeds stream (%d, %d)\n",
                        vCount, tCount, maxVerts, maxTris);
            warned = true;
        }
        return false;
    }
    const size_t vc = static_cast<size_t>(vCount);
    const size_t ic = static_cast<size_t>(tCount) * 3u;
    posS.resize(vc * 3u);
    uvS.resize(vc * 2u);
    normS.resize(vc * 3u);
    colS.resize(vc * 4u);
    idxS.resize(ic);
    for (size_t i = 0; i < vc; ++i) {
        const ParametricVertex& v = pm.vertices[i];
        posS[i * 3 + 0] = v.pos.x;
        posS[i * 3 + 1] = v.pos.y;
        posS[i * 3 + 2] = v.pos.z;
        uvS[i * 2 + 0] = v.uv.x;
        uvS[i * 2 + 1] = v.uv.y;
        normS[i * 3 + 0] = v.normal.x;
        normS[i * 3 + 1] = v.normal.y;
        normS[i * 3 + 2] = v.normal.z;
        colS[i * 4 + 0] = v.color.r;
        colS[i * 4 + 1] = v.color.g;
        colS[i * 4 + 2] = v.color.b;
        colS[i * 4 + 3] = v.color.a;
    }
    for (size_t i = 0; i < ic; ++i) {
        const uint32_t id = pm.indices[i];
        idxS[i] = static_cast<unsigned short>(id < vc ? id : 0u);
    }
    UpdateMeshBuffer(mesh, 0, posS.data(), static_cast<int>(vc * 3u * sizeof(float)), 0);
    UpdateMeshBuffer(mesh, 1, uvS.data(), static_cast<int>(vc * 2u * sizeof(float)), 0);
    UpdateMeshBuffer(mesh, 2, normS.data(), static_cast<int>(vc * 3u * sizeof(float)), 0);
    UpdateMeshBuffer(mesh, 3, colS.data(), static_cast<int>(vc * 4u * sizeof(unsigned char)), 0);
    UpdateMeshBuffer(mesh, 6, idxS.data(), static_cast<int>(ic * sizeof(unsigned short)), 0);
    mesh.vertexCount = vCount;
    mesh.triangleCount = tCount;
    return true;
}

void shutdownDynamicStream(Mesh& mesh, int& maxVerts, int& maxTris, bool& ready) {
    if (!ready) return;
    mesh.vertexCount = maxVerts;
    mesh.triangleCount = maxTris;
    UnloadMesh(mesh);
    mesh = Mesh{};
    maxVerts = 0;
    maxTris = 0;
    ready = false;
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
        if (ws.shader.locs != nullptr) {
            ws.shader.locs[SHADER_LOC_MAP_NORMAL] = GetShaderLocation(ws.shader, "mapNormal");
            ws.shader.locs[SHADER_LOC_MAP_ROUGHNESS] =
                GetShaderLocation(ws.shader, "mapRoughness");
        }
        ws.locViewPos = GetShaderLocation(ws.shader, "uViewPos");
        ws.locCutoutAlpha = GetShaderLocation(ws.shader, "uCutoutAlpha");
        ws.locFlicker = GetShaderLocation(ws.shader, "uFlicker");
        ws.locFogDensity = GetShaderLocation(ws.shader, "uFogDensity");
        ws.locFogColor = GetShaderLocation(ws.shader, "uFogColor");
        ws.locMistBaseY = GetShaderLocation(ws.shader, "uMistBaseY");
        ws.locWorldUVScale = GetShaderLocation(ws.shader, "uWorldUVScale");
        ws.locEmissive = GetShaderLocation(ws.shader, "uEmissive");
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
    const float zeroF = 0.0f;
    for (const WitnessShader* ws : {&opaqueShader_, &cutoutShader_}) {
        SetShaderValue(ws->shader, ws->locFogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);
        SetShaderValue(ws->shader, ws->locFogColor, fogColor, SHADER_UNIFORM_VEC3);
        SetShaderValue(ws->shader, ws->locWorldUVScale, &zeroF, SHADER_UNIFORM_FLOAT);
        SetShaderValue(ws->shader, ws->locEmissive, &zeroF, SHADER_UNIFORM_FLOAT);
    }

    // Compile volumetric lantern cone & dual Post-FX shaders (V.1 ENGGINE--).
    lightConeShader_ = LoadShaderFromMemory(kLightConeVertGLSL, kLightConeFragGLSL);
    postShader_ = LoadShaderFromMemory(nullptr, kPostFragGLSL);
    if (lightConeShader_.id == 0 || postShader_.id == 0) {
        std::printf("[witness] ERROR: failed to compile light cone / post-FX shaders\n");
        shutdown();
        return false;
    }
    locConeViewPos_ = GetShaderLocation(lightConeShader_, "uViewPos");
    locConeFlicker_ = GetShaderLocation(lightConeShader_, "uFlicker");
    locConeFogDensity_ = GetShaderLocation(lightConeShader_, "uFogDensity");
    locConeFogColor_ = GetShaderLocation(lightConeShader_, "uFogColor");
    SetShaderValue(lightConeShader_, locConeFogDensity_, &fogDensity, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lightConeShader_, locConeFogColor_, fogColor, SHADER_UNIFORM_VEC3);

    locPostRes_ = GetShaderLocation(postShader_, "uResolution");
    locPostMode_ = GetShaderLocation(postShader_, "uPostMode");
    locPostTime_ = GetShaderLocation(postShader_, "uTime");

    // Startup-bake procedural dark-xianxia PBR-lite textures.
    for (size_t i = 0; i < materials_.size(); ++i) {
        const auto kind = static_cast<WitnessMaterialKind>(i);
        const BakedMaterialData baked = bakeWitnessMaterial(kind, 256, 0x51a7e911U + static_cast<uint32_t>(i) * 97U);
        materials_[i] = uploadWitnessMaterial(baked);
        if (!materials_[i].loaded) {
            std::printf("[witness] ERROR: failed to upload procedural material %zu\n", i);
            shutdown();
            return false;
        }
    }

    // Primitive models.
    unitCube_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    unitCyl_ = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 12));
    unitCube_.materials[0].shader = opaqueShader_.shader;
    unitCyl_.materials[0].shader = opaqueShader_.shader;
    applyMaterialToModel(unitCube_, WitnessMaterialKind::Plain);
    applyMaterialToModel(unitCyl_, WitnessMaterialKind::Plain);

    // ProofHall parametric curved Chinese roof halves (matching WitnessCamera cutout envelopes).
    const float y0 = kTerraceY;
    {
        CurvedRoofParams rp;
        rp.center = {-13.0f, y0, 98.0f};
        rp.halfWidth = 6.9f;
        rp.halfDepth = 7.9f;
        rp.baseY = 5.05f;
        rp.ridgeHeight = 2.95f;
        rp.eaveCurveLift = 0.55f;
        rp.thickness = 0.28f;
        rp.slopeSegments = 8;
        rp.ridgeSegments = 6;
        rp.tileColor = {236, 240, 242, 255};
        rp.trimColor = {128, 114, 102, 255};

        MeshBuilder mbW;
        mbW.addCurvedChineseRoofHalf(rp, -1.0f, true);
        proofHallRoofWest_ = uploadParametricModel(mbW.mesh(), opaqueShader_.shader);
        applyMaterialToModel(proofHallRoofWest_, WitnessMaterialKind::SlateRoofTile);

        MeshBuilder mbE;
        mbE.addCurvedChineseRoofHalf(rp, +1.0f, true);
        proofHallRoofEast_ = uploadParametricModel(mbE.mesh(), opaqueShader_.shader);
        applyMaterialToModel(proofHallRoofEast_, WitnessMaterialKind::SlateRoofTile);
    }

    // Double-tiered South Gate curved Chinese roof (built with ridge along Z, drawn rotated 90 deg Y).
    {
        MeshBuilder mb;
        CurvedRoofParams lower;
        lower.center = {0.0f, 0.0f, 0.0f};
        lower.halfWidth = 2.65f;
        lower.halfDepth = 7.0f;
        lower.baseY = 6.6f;
        lower.ridgeHeight = 1.65f;
        lower.eaveCurveLift = 0.45f;
        lower.thickness = 0.24f;
        lower.slopeSegments = 6;
        lower.ridgeSegments = 5;
        lower.tileColor = {236, 240, 242, 255};
        lower.trimColor = {118, 106, 94, 255};
        mb.addCurvedChineseRoof(lower);

        CurvedRoofParams upper = lower;
        upper.halfWidth = 2.15f;
        upper.halfDepth = 5.6f;
        upper.baseY = 8.4f;
        upper.ridgeHeight = 1.45f;
        upper.eaveCurveLift = 0.42f;
        mb.addCurvedChineseRoof(upper);

        southGateRoof_ = uploadParametricModel(mb.mesh(), opaqueShader_.shader);
        applyMaterialToModel(southGateRoof_, WitnessMaterialKind::SlateRoofTile);
    }

    // Normalized unit curved Chinese roof for compound Halls/Houses/Towers/Gates.
    {
        MeshBuilder mb;
        CurvedRoofParams u;
        u.center = {0.0f, 0.0f, 0.0f};
        u.halfWidth = 0.5f;
        u.halfDepth = 0.5f;
        u.baseY = 0.0f;
        u.ridgeHeight = 1.0f;
        u.eaveCurveLift = 0.22f;
        u.thickness = 0.14f;
        u.slopeSegments = 5;
        u.ridgeSegments = 3;
        u.tileColor = {236, 240, 242, 255};
        u.trimColor = {124, 112, 98, 255};
        mb.addCurvedChineseRoof(u);
        compoundGableRoof_ = uploadParametricModel(mb.mesh(), opaqueShader_.shader);
        applyMaterialToModel(compoundGableRoof_, WitnessMaterialKind::SlateRoofTile);
    }

    // Lathe-turned hanging lantern (iron frame + warm glowing silk body).
    {
        MeshBuilder mbF;
        mbF.addHangingLanternFrame({0.0f, 0.0f, 0.0f}, 1.0f, {42, 36, 32, 255});
        lanternFrame_ = uploadParametricModel(mbF.mesh(), opaqueShader_.shader);
        applyMaterialToModel(lanternFrame_, WitnessMaterialKind::Plain);

        MeshBuilder mbG;
        mbG.addHangingLanternBody({0.0f, 0.0f, 0.0f}, 1.0f, {242, 174, 88, 255});
        lanternGlow_ = uploadParametricModel(mbG.mesh(), opaqueShader_.shader);
        applyMaterialToModel(lanternGlow_, WitnessMaterialKind::Plain);

        MeshBuilder mbC;
        mbC.addVolumetricLightCone(3.4f, 0.48f, {255, 198, 108, 42}, {214, 134, 54, 18}, 16);
        lanternCone_ = uploadParametricModel(mbC.mesh(), lightConeShader_);
    }

    // Parametric dark-xianxia foliage (conifer, broadleaf, bamboo clump).
    {
        MeshBuilder ct, cc;
        MeshBuilder::addConiferTree(ct, cc);
        coniferTrunk_ = uploadParametricModel(ct.mesh(), opaqueShader_.shader);
        coniferCanopy_ = uploadParametricModel(cc.mesh(), opaqueShader_.shader);
        applyMaterialToModel(coniferTrunk_, WitnessMaterialKind::BarkWood);
        applyMaterialToModel(coniferCanopy_, WitnessMaterialKind::DarkFoliage);

        MeshBuilder bt, bc;
        MeshBuilder::addBroadleafTree(bt, bc);
        broadleafTrunk_ = uploadParametricModel(bt.mesh(), opaqueShader_.shader);
        broadleafCanopy_ = uploadParametricModel(bc.mesh(), opaqueShader_.shader);
        applyMaterialToModel(broadleafTrunk_, WitnessMaterialKind::BarkWood);
        applyMaterialToModel(broadleafCanopy_, WitnessMaterialKind::DarkFoliage);

        MeshBuilder ms, mc;
        MeshBuilder::addBambooClump(ms, mc);
        bambooStalks_ = uploadParametricModel(ms.mesh(), opaqueShader_.shader);
        bambooCanopy_ = uploadParametricModel(mc.mesh(), opaqueShader_.shader);
        applyMaterialToModel(bambooStalks_, WitnessMaterialKind::Plain);
        applyMaterialToModel(bambooCanopy_, WitnessMaterialKind::DarkFoliage);
    }

    // Colossal North world-spine fortress-pagoda landmark split by material channel.
    {
        MeshBuilder mbStone, mbTimber, mbRoof;
        MeshBuilder::addPagodaLandmark({0.0f, 8.0f, -138.0f}, 19.0f, 4, 19.0f, 0.76f, 5.5f,
                                       mbStone, mbTimber, mbRoof);
        northPagodaStone_ = uploadParametricModel(mbStone.mesh(), opaqueShader_.shader);
        northPagodaTimber_ = uploadParametricModel(mbTimber.mesh(), opaqueShader_.shader);
        northPagodaRoof_ = uploadParametricModel(mbRoof.mesh(), opaqueShader_.shader);
        applyMaterialToModel(northPagodaStone_, WitnessMaterialKind::MossyStoneWall);
        applyMaterialToModel(northPagodaTimber_, WitnessMaterialKind::WeatheredTimber);
        applyMaterialToModel(northPagodaRoof_, WitnessMaterialKind::SlateRoofTile);
    }

    cutoutQueue_.reserve(48);

    // Zero-alloc dynamic GPU stream for the V.1 parametric cultivator rig.
    playerStream_.ready = initDynamicStream(
        playerStream_.mesh, playerStream_.maxVertices, playerStream_.maxTriangles,
        playerStream_.posScratch, playerStream_.uvScratch, playerStream_.normScratch,
        playerStream_.colScratch, playerStream_.idxScratch, 4096, 8192);
    if (!playerStream_.ready) {
        std::printf("[witness] ERROR: failed to initialize dynamic player mesh stream\n");
        shutdown();
        return false;
    }
    playerMat_ = LoadMaterialDefault();
    playerMat_.shader = opaqueShader_.shader;
    const WitnessMaterialSet& plainMs =
        materials_[static_cast<size_t>(WitnessMaterialKind::Plain)];
    playerMat_.maps[MATERIAL_MAP_DIFFUSE].texture = plainMs.albedo;
    playerMat_.maps[MATERIAL_MAP_NORMAL].texture = plainMs.normal;
    playerMat_.maps[MATERIAL_MAP_ROUGHNESS].texture = plainMs.roughness;
    playerMat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    playerMatLoaded_ = true;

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
    unloadSharedModel(unitCube_);
    unloadSharedModel(unitCyl_);
    unloadSharedModel(proofHallRoofWest_);
    unloadSharedModel(proofHallRoofEast_);
    unloadSharedModel(southGateRoof_);
    unloadSharedModel(compoundGableRoof_);
    unloadSharedModel(lanternFrame_);
    unloadSharedModel(lanternGlow_);
    unloadSharedModel(lanternCone_);
    unloadSharedModel(coniferTrunk_);
    unloadSharedModel(coniferCanopy_);
    unloadSharedModel(broadleafTrunk_);
    unloadSharedModel(broadleafCanopy_);
    unloadSharedModel(bambooStalks_);
    unloadSharedModel(bambooCanopy_);
    unloadSharedModel(northPagodaStone_);
    unloadSharedModel(northPagodaTimber_);
    unloadSharedModel(northPagodaRoof_);

    shutdownDynamicStream(playerStream_.mesh, playerStream_.maxVertices,
                          playerStream_.maxTriangles, playerStream_.ready);
    if (playerMatLoaded_) {
        playerMat_.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
        playerMat_.maps[MATERIAL_MAP_NORMAL].texture = Texture2D{};
        playerMat_.maps[MATERIAL_MAP_ROUGHNESS].texture = Texture2D{};
        playerMat_.shader = Shader{};
        UnloadMaterial(playerMat_);
        playerMat_ = Material{};
        playerMatLoaded_ = false;
    }
    playerMeshBuilder_.clear();

    if (sceneRT_.id != 0) {
        UnloadRenderTexture(sceneRT_);
        sceneRT_ = RenderTexture2D{};
        sceneRTW_ = 0;
        sceneRTH_ = 0;
    }

    for (WitnessMaterialSet& ms : materials_) {
        unloadWitnessMaterial(ms);
    }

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
    if (lightConeShader_.id != 0) UnloadShader(lightConeShader_);
    if (postShader_.id != 0) UnloadShader(postShader_);
    opaqueShader_ = WitnessShader{};
    cutoutShader_ = WitnessShader{};
    lightConeShader_ = Shader{};
    postShader_ = Shader{};
    ready_ = false;
    cacheBuilt_ = false;
    lastLampsWereProofSlice_ = false;
    cutoutLampsDirty_ = true;
    compoundProps_.clear();
    compoundLanterns_.clear();
    cutoutQueue_.clear();
}

void WitnessScene::applyMaterialToModel(Model& model, WitnessMaterialKind mat) {
    if (model.materialCount <= 0 || model.materials == nullptr) return;
    const WitnessMaterialSet& ms = materials_[static_cast<size_t>(mat)];
    model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = ms.albedo;
    model.materials[0].maps[MATERIAL_MAP_NORMAL].texture = ms.normal;
    model.materials[0].maps[MATERIAL_MAP_ROUGHNESS].texture = ms.roughness;
}

void WitnessScene::uploadSurfaceParams(const WitnessShader& ws, float worldUVScale, float emissive) {
    const bool isOpaque = (ws.shader.id == opaqueShader_.shader.id);
    float& lastUV = isOpaque ? lastOpaqueUVScale_ : lastCutoutUVScale_;
    float& lastEm = isOpaque ? lastOpaqueEmissive_ : lastCutoutEmissive_;
    if (std::fabs(worldUVScale - lastUV) > 1e-4f) {
        SetShaderValue(ws.shader, ws.locWorldUVScale, &worldUVScale, SHADER_UNIFORM_FLOAT);
        lastUV = worldUVScale;
    }
    if (std::fabs(emissive - lastEm) > 1e-4f) {
        SetShaderValue(ws.shader, ws.locEmissive, &emissive, SHADER_UNIFORM_FLOAT);
        lastEm = emissive;
    }
}

void WitnessScene::buildCompoundCache(const World& world) {
    compoundProps_.clear();
    compoundLanterns_.clear();

    // First 5 lamps match the exact Proof Slice hanging lantern bulbs.
    compoundLanterns_.push_back({ -4.2f, -3.55f, 110.9f, 1.15f});
    compoundLanterns_.push_back({  4.2f, -3.55f, 110.9f, 1.15f});
    compoundLanterns_.push_back({ -6.4f, -5.05f,  98.0f, 1.15f});
    compoundLanterns_.push_back({-14.6f, -5.40f,  95.3f, 1.55f});
    compoundLanterns_.push_back({-14.6f, -5.40f, 100.7f, 1.55f});

    // Single source of truth: read every authored settlement prop from re::villageProps().
    for (const Prop& p : villageProps()) {
        if (p.kind == PropKind::Wall) continue;      // rendered as merged perimeter slabs
        if (p.kind == PropKind::ProofHall) continue; // rendered by drawProofHall(cam)
        if (p.kind == PropKind::Gate && p.z > 100.0) continue;  // South Gate by drawSouthGateAndWalls

        const float by = world.groundHeight(p.x, p.z);
        compoundProps_.push_back({p, by});

        if (p.kind == PropKind::Lantern) {
            compoundLanterns_.push_back(
                {static_cast<float>(p.x) + 0.42f, by + 2.28f, static_cast<float>(p.z), 1.15f});
        }
    }

    // Hero architectural warm anchor points for Mid and Upper terraces.
    compoundLanterns_.push_back({-14.5f, world.groundHeight(-14.5, -57.5) + 3.2f, -57.5f, 1.35f});
    compoundLanterns_.push_back(
        {static_cast<float>(ALTAR_X), world.groundHeight(ALTAR_X, ALTAR_Z) + 1.8f,
         static_cast<float>(ALTAR_Z), 1.10f});

    cacheBuilt_ = true;
}

void WitnessScene::drawBox(Vector3 bmin, Vector3 bmax, Color tint, float cutoutAlpha,
                           WitnessMaterialKind mat, float worldUVScale, float emissive) {
    const Vector3 center{(bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f,
                         (bmin.z + bmax.z) * 0.5f};
    const Vector3 size{bmax.x - bmin.x, bmax.y - bmin.y, bmax.z - bmin.z};
    drawBoxCenter(center, size, tint, cutoutAlpha, 0.0f, 0.0f, 0.0f, mat, worldUVScale, emissive);
}

void WitnessScene::drawBoxCenter(Vector3 center, Vector3 size, Color tint, float cutoutAlpha,
                                 float rotX, float rotY, float rotZ,
                                 WitnessMaterialKind mat, float worldUVScale, float emissive) {
    if (cutoutAlpha < 0.99f) {
        CutoutDraw cd;
        cd.pos = center;
        cd.size = size;
        cd.rotX = rotX;
        cd.rotY = rotY;
        cd.rotZ = rotZ;
        cd.tint = tint;
        cd.alpha = cutoutAlpha;
        cd.material = mat;
        cd.worldUVScale = worldUVScale;
        cd.emissive = emissive;
        cd.kind = 0;
        cutoutQueue_.push_back(cd);
        return;
    }
    applyMaterialToModel(unitCube_, mat);
    uploadSurfaceParams(opaqueShader_, worldUVScale, emissive);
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
        cd.material = WitnessMaterialKind::Plain;
        cd.kind = 1;
        cutoutQueue_.push_back(cd);
        return;
    }
    applyMaterialToModel(unitCube_, WitnessMaterialKind::Plain);
    uploadSurfaceParams(opaqueShader_, 0.0f, 0.0f);
    unitCube_.transform = worldMat;
    DrawModel(unitCube_, {0.0f, 0.0f, 0.0f}, 1.0f, tint);
    unitCube_.transform = MatrixIdentity();
}

void WitnessScene::drawCyl(float x, float z, float yMin, float yMax, float radius, Color tint,
                           float cutoutAlpha, WitnessMaterialKind mat, float worldUVScale) {
    if (cutoutAlpha < 0.99f) {
        CutoutDraw cd;
        cd.pos = {x, yMin, z};
        cd.size = {radius, yMax - yMin, radius};
        cd.tint = tint;
        cd.alpha = cutoutAlpha;
        cd.material = mat;
        cd.worldUVScale = worldUVScale;
        cd.kind = 2;
        cutoutQueue_.push_back(cd);
        return;
    }
    applyMaterialToModel(unitCyl_, mat);
    uploadSurfaceParams(opaqueShader_, worldUVScale, 0.0f);
    const float h = yMax - yMin;
    DrawModelEx(unitCyl_, {x, yMin, z}, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, h, radius}, tint);
}

void WitnessScene::drawParametricModel(Model& model, Vector3 pos, Vector3 scale, float rotYDeg,
                                       Color tint, WitnessMaterialKind mat, float cutoutAlpha,
                                       float worldUVScale, float emissive) {
    if (cutoutAlpha < 0.99f) {
        CutoutDraw cd;
        cd.model = &model;
        cd.pos = pos;
        cd.size = scale;
        cd.rotY = rotYDeg;
        cd.tint = tint;
        cd.alpha = cutoutAlpha;
        cd.material = mat;
        cd.worldUVScale = worldUVScale;
        cd.emissive = emissive;
        cd.kind = 3;
        cutoutQueue_.push_back(cd);
        return;
    }
    model.materials[0].shader = opaqueShader_.shader;
    applyMaterialToModel(model, mat);
    uploadSurfaceParams(opaqueShader_, worldUVScale, emissive);
    DrawModelEx(model, pos, {0.0f, 1.0f, 0.0f}, rotYDeg, scale, tint);
}

void WitnessScene::drawLantern(Vector3 hookPos, float scale, float cutoutAlpha) {
    drawParametricModel(lanternFrame_, hookPos, {scale, scale, scale}, 0.0f, WHITE,
                        WitnessMaterialKind::Plain, cutoutAlpha, 0.0f, 0.0f);
    drawParametricModel(lanternGlow_, hookPos, {scale, scale, scale}, 0.0f, WHITE,
                        WitnessMaterialKind::Plain, cutoutAlpha, 0.0f, 0.85f);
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
    // Restrained mineral & earth palette (Plain surfaces).
    const Color soilRow{72, 62, 46, 255};
    const Color ridgeDark{42, 49, 52, 255};
    // Gentle near-white tints for baked PBR textures (prevents double-darkening).
    const Color cobbleTint{236, 240, 238, 255};
    const Color cobbleDarkTint{206, 212, 210, 255};
    const Color stoneTint{228, 232, 230, 255};
    const Color plinthTint{188, 192, 190, 255};
    const Color timberFloorTint{224, 214, 202, 255};

    // Expansive damp textured earth Lower terrace floor (y = -8.0).
    drawBox({-180.0f, y0 - 0.5f, 37.5f}, {180.0f, y0, 190.0f}, {232, 236, 230, 255}, 1.0f,
            WitnessMaterialKind::DampEarth, 0.22f);

    // Mid terrace (y = 0.0), South cliff, South stairway, and crop plots.
    if (!indoorCull && tgt.z < 88.0f) {
        drawBox({-152.0f, -0.5f, -37.5f}, {152.0f, 0.0f, 37.5f}, {218, 224, 218, 255}, 1.0f,
                WitnessMaterialKind::DampEarth, 0.22f);
        drawBox({-152.0f, -8.0f, 37.1f}, {-7.0f, 0.1f, 38.3f}, stoneTint, 1.0f,
                WitnessMaterialKind::MossyStoneWall, 0.28f);
        drawBox({7.0f, -8.0f, 37.1f}, {152.0f, 0.1f, 38.3f}, stoneTint, 1.0f,
                WitnessMaterialKind::MossyStoneWall, 0.28f);
        // South grand stairway ramp (z: 30.5 -> 44.5, y: 0 -> -8, len 16.12 m).
        drawBoxCenter({0.0f, -4.0f, 37.5f}, {14.0f, 0.36f, 16.13f}, cobbleDarkTint, 1.0f,
                      29.745f, 0.0f, 0.0f, WitnessMaterialKind::WetCobblestone, 0.44f);
        drawBoxCenter({-7.2f, -3.5f, 37.5f}, {0.45f, 1.15f, 16.13f}, plinthTint, 1.0f,
                      29.745f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
        drawBoxCenter({ 7.2f, -3.5f, 37.5f}, {0.45f, 1.15f, 16.13f}, plinthTint, 1.0f,
                      29.745f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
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
        drawBox({-152.0f, 7.5f, -160.0f}, {152.0f, 8.0f, -37.5f}, {206, 214, 210, 255}, 1.0f,
                WitnessMaterialKind::DampEarth, 0.22f);
        drawBox({-152.0f, 0.0f, -37.9f}, {-7.0f, 8.1f, -36.7f}, stoneTint, 1.0f,
                WitnessMaterialKind::MossyStoneWall, 0.28f);
        drawBox({7.0f, 0.0f, -37.9f}, {152.0f, 8.1f, -36.7f}, stoneTint, 1.0f,
                WitnessMaterialKind::MossyStoneWall, 0.28f);
        // North grand stairway ramp (z: -44.5 -> -30.5, y: +8 -> 0, len 16.12 m).
        drawBoxCenter({0.0f, 4.0f, -37.5f}, {14.0f, 0.36f, 16.13f}, cobbleDarkTint, 1.0f,
                      29.745f, 0.0f, 0.0f, WitnessMaterialKind::WetCobblestone, 0.44f);
        drawBoxCenter({-7.2f, 4.5f, -37.5f}, {0.45f, 1.15f, 16.13f}, plinthTint, 1.0f,
                      29.745f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
        drawBoxCenter({ 7.2f, 4.5f, -37.5f}, {0.45f, 1.15f, 16.13f}, plinthTint, 1.0f,
                      29.745f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
    }

    // Structured road & plaza network rendered directly from villageRoads()
    // (MainAvenue, DistrictRoad/Plaza, Alley, NarrowLane — single source of truth).
    for (const RoadSegment& rs : villageRoads()) {
        if (indoorCull && rs.y > -1.0f) continue;
        if (std::fabs(rs.y - 8.0f) < 0.1f && tgt.z > 28.0f) continue;
        if (std::fabs(rs.y - 0.0f) < 0.1f && tgt.z > 82.0f) continue;
        if (std::fabs(rs.y - (-8.0f)) < 0.1f && tgt.z < 12.0f) continue;
        const bool isMain = (rs.tier == RoadTier::MainAvenue);
        const bool isDistrict = (rs.tier == RoadTier::DistrictRoad);
        const bool isAlley = (rs.tier == RoadTier::Alley);
        const Color rTint = isMain ? cobbleTint
                                   : (isDistrict ? cobbleTint
                                                 : (isAlley ? cobbleDarkTint
                                                            : Color{182, 188, 184, 255}));
        const float uv = isMain ? 0.44f : (isDistrict ? 0.42f : (isAlley ? 0.50f : 0.56f));
        const float topOff = rs.isPlaza ? 0.025f : (isMain ? 0.038f : 0.032f);
        drawBox({rs.minX, rs.y - 0.01f, rs.minZ}, {rs.maxX, rs.y + topOff, rs.maxZ},
                rTint, 1.0f, WitnessMaterialKind::WetCobblestone, uv);
    }

    // ProofHall physical interior weathered timber plank floor (never cuttable).
    drawBox({-18.6f, y0 - 0.01f, 91.4f}, {-7.4f, y0 + 0.05f, 104.6f}, timberFloorTint, 1.0f,
            WitnessMaterialKind::WeatheredTimber, 0.46f);

    // Merged North / West / East compound perimeter walls (distance-culled > 130 m).
    if (!indoorCull) {
        auto drawWallSpan = [&](Vector3 bmin, Vector3 bmax, float plinthH) {
            const float dx = std::max({0.0f, bmin.x - tgt.x, tgt.x - bmax.x});
            const float dz = std::max({0.0f, bmin.z - tgt.z, tgt.z - bmax.z});
            if (dx * dx + dz * dz > 130.0f * 130.0f) return;
            drawBox(bmin, bmax, stoneTint, 1.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
            drawBox({bmin.x - 0.1f, bmin.y, bmin.z - 0.1f},
                    {bmax.x + 0.1f, bmin.y + plinthH, bmax.z + 0.1f}, plinthTint, 1.0f,
                    WitnessMaterialKind::MossyStoneWall, 0.34f);
        };
        const float hx = VILLAGE_HALF_X;
        const float hz = VILLAGE_HALF_Z;
        drawWallSpan({-hx, 8.0f, -hz - 0.4f}, {-4.2f, 12.2f, -hz + 0.4f}, 0.9f);
        drawWallSpan({4.2f, 8.0f, -hz - 0.4f}, {hx, 12.2f, -hz + 0.4f}, 0.9f);
        drawWallSpan({-hx - 0.4f, 8.0f, -hz}, {-hx + 0.4f, 12.2f, -37.5f}, 0.9f);
        drawWallSpan({-hx - 0.4f, 0.0f, -37.5f}, {-hx + 0.4f, 4.2f, -4.2f}, 0.9f);
        drawWallSpan({-hx - 0.4f, 0.0f, 4.2f}, {-hx + 0.4f, 4.2f, 37.5f}, 0.9f);
        drawWallSpan({-hx - 0.4f, -8.0f, 37.5f}, {-hx + 0.4f, -3.8f, hz}, 0.9f);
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

        // Colossal North world-spine fortress-pagoda beyond the North wall (VISION.md §3).
        if (tgt.z < 55.0f) drawNorthLandmark();
    }

    // Small weathered roadside lantern posts with lathe hanging lanterns along the grand avenue.
    const float lampPos[][2] = {{-4.6f, 104.0f}, {4.6f, 104.0f}, {-4.6f, 92.0f}, {4.6f, 92.0f}};
    for (const auto& lp : lampPos) {
        const float dirX = (lp[0] < 0.0f) ? 1.0f : -1.0f;
        drawBoxCenter({lp[0], y0 + 1.4f, lp[1]}, {0.14f, 2.8f, 0.14f}, {222, 214, 204, 255},
                      1.0f, 0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.8f);
        drawBoxCenter({lp[0] + dirX * 0.25f, y0 + 2.75f, lp[1]}, {0.62f, 0.10f, 0.12f},
                      {222, 214, 204, 255}, 1.0f, 0.0f, 0.0f, 0.0f,
                      WitnessMaterialKind::WeatheredTimber, 0.8f);
        drawLantern({lp[0] + dirX * 0.45f, y0 + 2.72f, lp[1]}, 0.72f);
    }
}

void WitnessScene::drawNorthLandmark() {
    drawParametricModel(northPagodaStone_, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 0.0f, WHITE,
                        WitnessMaterialKind::MossyStoneWall, 1.0f, 0.0f, 0.0f);
    drawParametricModel(northPagodaTimber_, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 0.0f, WHITE,
                        WitnessMaterialKind::WeatheredTimber, 1.0f, 0.0f, 0.0f);
    drawParametricModel(northPagodaRoof_, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 0.0f, WHITE,
                        WitnessMaterialKind::SlateRoofTile, 1.0f, 0.0f, 0.0f);
    // Single dim warm sanctuary window — tiny human anchor inside massive indifference.
    drawBoxCenter({0.0f, 72.0f, -124.2f}, {2.4f, 5.2f, 0.6f}, {214, 152, 76, 255},
                  1.0f, 0.0f, 0.0f, 0.0f, WitnessMaterialKind::Plain, 0.0f, 0.90f);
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

    const Color stoneTint{226, 230, 228, 255};
    const Color plinthTint{188, 192, 190, 255};
    const Color plasterTint{224, 218, 206, 255};
    const Color timberTint{232, 224, 214, 255};
    const Color roofTint{232, 238, 240, 255};
    const Color stallCloth{94, 78, 62, 255};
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
                const bool timberWall = (p.style == 3);
                const WitnessMaterialKind wallMat =
                    timberWall ? WitnessMaterialKind::WeatheredTimber
                               : WitnessMaterialKind::WeatheredPlaster;
                const Color wallCol =
                    timberWall ? timberTint
                               : ((p.style == 1) ? mulShade(plasterTint, 1.05f) : plasterTint);
                if (alpha >= 0.99f) {
                    drawBoxCenter({px, y + 0.3f, pz}, {p.w + 0.35f, 0.6f, p.d + 0.35f},
                                  plinthTint, 1.0f, 0.0f, yawDeg, 0.0f,
                                  WitnessMaterialKind::MossyStoneWall, 0.34f);
                }
                drawBoxCenter({px, y + 0.6f + wh * 0.5f, pz}, {p.w, wh, p.d}, wallCol, alpha,
                              0.0f, yawDeg, 0.0f, wallMat, timberWall ? 0.44f : 0.34f);
                // Timber corner posts + recessed front doorway + optional dim amber paper window.
                if (alpha >= 0.99f) {
                    const float cRad = p.yaw;
                    const float ca = std::cos(cRad);
                    const float sa = std::sin(cRad);
                    auto localToWorldXZ = [&](float lx, float lz) -> Vector3 {
                        return {px + lx * ca - lz * sa, y + 0.6f, pz + lx * sa + lz * ca};
                    };
                    const float hw = p.w * 0.5f;
                    const float hd = p.d * 0.5f;
                    const float corners[4][2] = {{-hw, -hd}, {hw, -hd}, {hw, hd}, {-hw, hd}};
                    for (const auto& c : corners) {
                        const Vector3 wc = localToWorldXZ(c[0], c[1]);
                        drawBoxCenter({wc.x, wc.y + wh * 0.5f, wc.z}, {0.18f, wh + 0.04f, 0.18f},
                                      timberTint, 1.0f, 0.0f, yawDeg, 0.0f,
                                      WitnessMaterialKind::WeatheredTimber, 0.6f);
                    }
                    // Front doorway frame (+Z local face)
                    const float dw = std::min(1.15f, p.w * 0.28f);
                    const float dh = std::min(1.85f, wh * 0.80f);
                    const Vector3 doorC = localToWorldXZ(0.0f, hd + 0.03f);
                    drawBoxCenter({doorC.x, doorC.y + dh * 0.5f, doorC.z}, {dw, dh, 0.12f},
                                  {42, 34, 28, 255}, 1.0f, 0.0f, yawDeg);
                    const Vector3 doorL = localToWorldXZ(-dw * 0.5f - 0.05f, hd + 0.05f);
                    const Vector3 doorR = localToWorldXZ( dw * 0.5f + 0.05f, hd + 0.05f);
                    drawBoxCenter({doorL.x, doorL.y + dh * 0.5f, doorL.z}, {0.10f, dh + 0.10f, 0.14f},
                                  timberTint, 1.0f, 0.0f, yawDeg, 0.0f,
                                  WitnessMaterialKind::WeatheredTimber, 0.7f);
                    drawBoxCenter({doorR.x, doorR.y + dh * 0.5f, doorR.z}, {0.10f, dh + 0.10f, 0.14f},
                                  timberTint, 1.0f, 0.0f, yawDeg, 0.0f,
                                  WitnessMaterialKind::WeatheredTimber, 0.7f);
                    // Rationed dim amber lantern paper windows on halls & select homes.
                    if ((p.kind == PropKind::Hall) || (p.seed % 3u) != 0u) {
                        const float wy = std::min(wh * 0.56f, wh - 0.45f);
                        const float wxOff = hw * 0.58f;
                        const Color winGlow{198, 140, 68, 255};
                        const Vector3 winR = localToWorldXZ(wxOff, hd + 0.04f);
                        drawBoxCenter({winR.x, winR.y + wy, winR.z}, {0.72f, 0.56f, 0.08f},
                                      winGlow, 1.0f, 0.0f, yawDeg, 0.0f,
                                      WitnessMaterialKind::Plain, 0.0f, 0.55f);
                        if (p.w >= 4.8f) {
                            const Vector3 winL = localToWorldXZ(-wxOff, hd + 0.04f);
                            drawBoxCenter({winL.x, winL.y + wy, winL.z}, {0.72f, 0.56f, 0.08f},
                                          winGlow, 1.0f, 0.0f, yawDeg, 0.0f,
                                          WitnessMaterialKind::Plain, 0.0f, 0.55f);
                        }
                    }
                }
                drawParametricModel(compoundGableRoof_, {px, y + 0.55f + wh, pz},
                                    {p.w + 1.45f, rh, p.d + 1.45f}, yawDeg, roofTint,
                                    WitnessMaterialKind::SlateRoofTile, alpha, 0.0f, 0.0f);
                break;
            }
            case PropKind::Tower: {
                drawBoxCenter({px, y + 0.8f, pz}, {p.w + 0.45f, 1.6f, p.d + 0.45f}, plinthTint,
                              alpha, 0.0f, yawDeg, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
                drawBoxCenter({px, y + 1.6f + p.wallH * 0.5f, pz}, {p.w, p.wallH, p.d}, timberTint,
                              alpha, 0.0f, yawDeg, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.46f);
                drawParametricModel(compoundGableRoof_, {px, y + 1.55f + p.wallH, pz},
                                    {p.w + 1.8f, p.roofH, p.d + 1.8f}, yawDeg, roofTint,
                                    WitnessMaterialKind::SlateRoofTile, alpha, 0.0f, 0.0f);
                break;
            }
            case PropKind::Altar: {
                drawBoxCenter({px, y + 0.25f, pz}, {4.4f, 0.5f, 4.4f}, plinthTint, 1.0f,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.36f);
                drawBoxCenter({px, y + 0.65f, pz}, {2.8f, 0.35f, 2.8f}, stoneTint, 1.0f,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.36f);
                const float off = 1.65f;
                drawBoxCenter({px - off, y + 1.4f, pz - off}, {0.32f, 2.2f, 0.32f}, stoneTint,
                              1.0f, 0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.45f);
                drawBoxCenter({px + off, y + 1.4f, pz - off}, {0.32f, 2.2f, 0.32f}, stoneTint,
                              1.0f, 0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.45f);
                drawBoxCenter({px - off, y + 1.4f, pz + off}, {0.32f, 2.2f, 0.32f}, stoneTint,
                              1.0f, 0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.45f);
                drawBoxCenter({px + off, y + 1.4f, pz + off}, {0.32f, 2.2f, 0.32f}, stoneTint,
                              1.0f, 0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.45f);
                drawBoxCenter({px, y + 1.85f, pz}, {0.55f, 0.90f, 0.55f}, altarJade, 1.0f,
                              0.0f, 45.0f, 0.0f, WitnessMaterialKind::Plain, 0.0f, 0.65f);
                break;
            }
            case PropKind::Stall: {
                drawBoxCenter({px, y + 0.45f, pz}, {2.0f, 0.9f, 1.1f}, timberTint, alpha, 0.0f,
                              yawDeg, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.55f);
                drawBoxCenter({px - 0.85f, y + 1.1f, pz}, {0.14f, 2.2f, 0.14f}, timberTint, alpha,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.7f);
                drawBoxCenter({px + 0.85f, y + 1.1f, pz}, {0.14f, 2.2f, 0.14f}, timberTint, alpha,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.7f);
                drawBoxCenter({px, y + 2.25f, pz}, {2.35f, 0.18f, 1.65f}, stallCloth, alpha, 0.0f,
                              yawDeg);
                break;
            }
            case PropKind::Well: {
                drawCyl(px, pz, y, y + 0.85f, 0.95f, stoneTint, 1.0f,
                        WitnessMaterialKind::MossyStoneWall, 0.45f);
                drawBoxCenter({px, y + 1.5f, pz}, {2.0f, 0.14f, 0.18f}, timberTint, 1.0f,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.65f);
                drawParametricModel(compoundGableRoof_, {px, y + 2.0f, pz}, {2.4f, 0.75f, 1.8f},
                                    0.0f, roofTint, WitnessMaterialKind::SlateRoofTile, 1.0f,
                                    0.0f, 0.0f);
                break;
            }
            case PropKind::Lantern: {
                drawBoxCenter({px, y + 1.4f, pz}, {0.14f, 2.8f, 0.14f}, timberTint, 1.0f,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.8f);
                drawBoxCenter({px + 0.22f, y + 2.74f, pz}, {0.56f, 0.10f, 0.12f}, timberTint, 1.0f,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.8f);
                drawLantern({px + 0.42f, y + 2.72f, pz}, 0.72f);
                break;
            }
            case PropKind::TrainingPost: {
                drawBoxCenter({px, y + 0.85f, pz}, {0.22f, 1.7f, 0.22f}, timberTint, 1.0f,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.65f);
                drawBoxCenter({px, y + 1.28f, pz}, {0.95f, 0.14f, 0.14f}, timberTint, 1.0f,
                              0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.65f);
                break;
            }
            case PropKind::Broadleaf: {
                const float s = p.size;
                const float rotY = static_cast<float>(p.seed % 360u);
                drawParametricModel(broadleafTrunk_, {px, y, pz}, {s, s, s}, rotY,
                                    {228, 222, 214, 255}, WitnessMaterialKind::BarkWood, alpha);
                drawParametricModel(broadleafCanopy_, {px, y, pz}, {s, s, s}, rotY,
                                    {232, 238, 228, 255}, WitnessMaterialKind::DarkFoliage, alpha);
                break;
            }
            case PropKind::Conifer: {
                const float s = p.size;
                const float rotY = static_cast<float>(p.seed % 360u);
                drawParametricModel(coniferTrunk_, {px, y, pz}, {s, s, s}, rotY,
                                    {226, 220, 212, 255}, WitnessMaterialKind::BarkWood, alpha);
                drawParametricModel(coniferCanopy_, {px, y, pz}, {s, s, s}, rotY,
                                    {214, 228, 218, 255}, WitnessMaterialKind::DarkFoliage, alpha);
                break;
            }
            case PropKind::Bamboo: {
                const float s = p.size;
                const float rotY = static_cast<float>(p.seed % 360u);
                drawParametricModel(bambooStalks_, {px, y, pz}, {s, s, s}, rotY, WHITE,
                                    WitnessMaterialKind::Plain, alpha);
                drawParametricModel(bambooCanopy_, {px, y, pz}, {s, s, s}, rotY,
                                    {222, 240, 218, 255}, WitnessMaterialKind::DarkFoliage, alpha);
                break;
            }
            case PropKind::Rock: {
                const float s = p.size;
                drawBoxCenter({px, y + 0.35f * s, pz}, {1.25f * s, 0.75f * s, 1.05f * s},
                              plinthTint, 1.0f, 0.0f, static_cast<float>(p.seed % 180u), 0.0f,
                              WitnessMaterialKind::MossyStoneWall, 0.50f);
                break;
            }
            case PropKind::Gate: {
                const bool alongZ = std::fabs(std::sin(p.yaw)) > 0.7f;
                if (alongZ) {
                    drawBoxCenter({px, y + 3.6f, pz - 4.6f}, {2.0f, 7.2f, 1.6f}, stoneTint, alpha,
                                  0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
                    drawBoxCenter({px, y + 3.6f, pz + 4.6f}, {2.0f, 7.2f, 1.6f}, stoneTint, alpha,
                                  0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
                    drawBoxCenter({px, y + 5.5f, pz}, {2.4f, 2.0f, 11.4f}, timberTint, alpha,
                                  0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.44f);
                    drawParametricModel(compoundGableRoof_, {px, y + 6.4f, pz},
                                        {4.4f, 1.65f, 13.0f}, 0.0f, roofTint,
                                        WitnessMaterialKind::SlateRoofTile, alpha, 0.0f, 0.0f);
                    if (cam.gatesClosed()) {
                        drawBoxCenter({px, y + 2.1f, pz}, {0.6f, 4.2f, 7.6f}, timberTint, alpha,
                                      0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.48f);
                    }
                } else {
                    drawBoxCenter({px - 4.6f, y + 3.6f, pz}, {1.6f, 7.2f, 2.0f}, stoneTint, alpha,
                                  0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
                    drawBoxCenter({px + 4.6f, y + 3.6f, pz}, {1.6f, 7.2f, 2.0f}, stoneTint, alpha,
                                  0.0f, 0.0f, 0.0f, WitnessMaterialKind::MossyStoneWall, 0.34f);
                    drawBoxCenter({px, y + 5.5f, pz}, {11.4f, 2.0f, 2.4f}, timberTint, alpha,
                                  0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.44f);
                    drawParametricModel(compoundGableRoof_, {px, y + 6.4f, pz},
                                        {4.4f, 1.65f, 13.0f}, 90.0f, roofTint,
                                        WitnessMaterialKind::SlateRoofTile, alpha, 0.0f, 0.0f);
                    if (cam.gatesClosed()) {
                        drawBoxCenter({px, y + 2.1f, pz}, {7.6f, 4.2f, 0.6f}, timberTint, alpha,
                                      0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.48f);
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
    const Color stoneTint{228, 232, 230, 255};
    const Color plinthTint{184, 188, 186, 255};
    const Color timberTint{228, 218, 206, 255};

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

    // Flanking village compound walls (4.2 m tall with dark stone plinth).
    drawBox({-90.0f, y0, 112.1f}, {-5.4f, y0 + 4.2f, 112.9f}, stoneTint, aWallW,
            WitnessMaterialKind::MossyStoneWall, 0.34f);
    drawBox({-90.0f, y0, 111.95f}, {-5.4f, y0 + 0.9f, 113.05f}, plinthTint, aWallW,
            WitnessMaterialKind::MossyStoneWall, 0.34f);
    drawBox({5.4f, y0, 112.1f}, {90.0f, y0 + 4.2f, 112.9f}, stoneTint, aWallE,
            WitnessMaterialKind::MossyStoneWall, 0.34f);
    drawBox({5.4f, y0, 111.95f}, {90.0f, y0 + 0.9f, 113.05f}, plinthTint, aWallE,
            WitnessMaterialKind::MossyStoneWall, 0.34f);

    // Towering gate piers (7.5 m) with heavy stone bases.
    drawBox({-5.4f, y0, 111.4f}, {-3.8f, y0 + 7.5f, 113.6f}, stoneTint, aPierW,
            WitnessMaterialKind::MossyStoneWall, 0.34f);
    drawBox({-5.6f, y0, 111.2f}, {-3.6f, y0 + 1.2f, 113.8f}, plinthTint, aPierW,
            WitnessMaterialKind::MossyStoneWall, 0.34f);
    drawBox({3.8f, y0, 111.4f}, {5.4f, y0 + 7.5f, 113.6f}, stoneTint, aPierE,
            WitnessMaterialKind::MossyStoneWall, 0.34f);
    drawBox({3.6f, y0, 111.2f}, {5.6f, y0 + 1.2f, 113.8f}, plinthTint, aPierE,
            WitnessMaterialKind::MossyStoneWall, 0.34f);

    // Heavy overhead lintel, gatehouse watch chamber, and double-tiered curved Chinese roofs.
    drawBox({-6.0f, y0 + 4.4f, 111.2f}, {6.0f, y0 + 6.6f, 113.8f}, timberTint, aLintel,
            WitnessMaterialKind::WeatheredTimber, 0.44f);
    drawBoxCenter({0.0f, y0 + 7.85f, 112.5f}, {9.4f, 1.55f, 2.8f}, timberTint, aLintel,
                  0.0f, 0.0f, 0.0f, WitnessMaterialKind::WeatheredTimber, 0.44f);
    drawParametricModel(southGateRoof_, {0.0f, y0, 112.5f}, {1.0f, 1.0f, 1.0f}, 90.0f, WHITE,
                        WitnessMaterialKind::SlateRoofTile, aLintel, 0.0f, 0.0f);

    // Two warm lathe-turned hanging lanterns framing the gate threshold.
    drawLantern({-4.2f, y0 + 4.95f, 110.9f}, 0.85f, aPierW);
    drawLantern({ 4.2f, y0 + 4.95f, 110.9f}, 0.85f, aPierE);

    // Gate doors: barred when closed, swung open inside piers when open.
    if (cam.gatesClosed()) {
        drawBox({-3.8f, y0, 112.2f}, {3.8f, y0 + 4.2f, 112.8f}, timberTint, aDoor,
                WitnessMaterialKind::WeatheredTimber, 0.46f);
    } else {
        drawBox({-3.8f, y0, 109.4f}, {-3.5f, y0 + 4.2f, 111.4f}, timberTint, aPierW,
                WitnessMaterialKind::WeatheredTimber, 0.46f);
        drawBox({ 3.5f, y0, 109.4f}, { 3.8f, y0 + 4.2f, 111.4f}, timberTint, aPierE,
                WitnessMaterialKind::WeatheredTimber, 0.46f);
    }
}

void WitnessScene::drawProofHall(const WitnessCamera& cam) {
    const float y0 = kTerraceY;
    const float ceilY = y0 + kProofHall.ceilingH;
    const Color plasterTint{218, 212, 200, 255};
    const Color plinthTint{188, 192, 190, 255};
    const Color timberTint{232, 224, 214, 255};
    const Color counterTint{244, 232, 216, 255};

    // Draw all boxes registered on WitnessCamera using each box's live cutout alpha.
    for (const SliceBox3D& b : cam.boxes()) {
        if (!b.name) continue;
        if (std::strncmp(b.name, "hall_wall_", 10) == 0 ||
            std::strcmp(b.name, "hall_door_lintel") == 0) {
            drawBox(b.min, b.max, plasterTint, b.alpha, WitnessMaterialKind::WeatheredPlaster,
                    0.34f);
            if (b.alpha >= 0.99f) {
                if (b.min.y <= y0 + 0.05f) {
                    drawBox({b.min.x - 0.03f, y0, b.min.z - 0.03f},
                            {b.max.x + 0.03f, y0 + 0.85f, b.max.z + 0.03f}, plinthTint, 1.0f,
                            WitnessMaterialKind::MossyStoneWall, 0.36f);
                }
                drawBox({b.min.x - 0.04f, ceilY - 0.35f, b.min.z - 0.04f},
                        {b.max.x + 0.04f, ceilY, b.max.z + 0.04f}, timberTint, 1.0f,
                        WitnessMaterialKind::WeatheredTimber, 0.50f);
            }
        } else if (std::strcmp(b.name, "hall_counter") == 0) {
            drawBox(b.min, b.max, counterTint, 1.0f, WitnessMaterialKind::WeatheredTimber, 0.55f);
        }
    }

    // Doorframe timber posts flanking the East doorway (1.8 x 2.8 m).
    drawBox({-7.46f, y0, 96.95f}, {-6.94f, y0 + kProofHall.doorHeight + 0.14f, 97.12f},
            timberTint, 1.0f, WitnessMaterialKind::WeatheredTimber, 0.6f);
    drawBox({-7.46f, y0, 98.88f}, {-6.94f, y0 + kProofHall.doorHeight + 0.14f, 99.05f},
            timberTint, 1.0f, WitnessMaterialKind::WeatheredTimber, 0.6f);
    drawBox({-7.48f, y0 + kProofHall.doorHeight, 96.92f},
            {-6.92f, y0 + kProofHall.doorHeight + 0.22f, 99.08f}, timberTint, 1.0f,
            WitnessMaterialKind::WeatheredTimber, 0.6f);

    // Four interior dark timber columns ONLY (filter strictly — never draw tree occlusion cylinders!).
    for (const SliceCyl3D& c : cam.cylinders()) {
        if (!c.name || std::strncmp(c.name, "hall_col_", 9) != 0) continue;
        drawCyl(c.x, c.z, c.yMin, c.yMax, c.radius, {226, 220, 212, 255}, c.alpha,
                WitnessMaterialKind::BarkWood, 0.55f);
    }

    // Structural ceiling beams at y0 + 5.0 m (NEVER cuttable — preserves spatial framing).
    for (float bz = 92.2f; bz <= 104.2f; bz += 3.0f) {
        drawBox({-18.8f, ceilY - 0.22f, bz - 0.14f}, {-7.2f, ceilY + 0.12f, bz + 0.14f},
                timberTint, 1.0f, WitnessMaterialKind::WeatheredTimber, 0.50f);
    }

    // Parametric curved Chinese slate roof halves (each cuts out independently when occluded).
    float aRoofW = 1.0f;
    float aRoofE = 1.0f;
    for (const SliceBox3D& b : cam.boxes()) {
        if (b.name && std::strcmp(b.name, "hall_roof_west") == 0) aRoofW = b.alpha;
        if (b.name && std::strcmp(b.name, "hall_roof_east") == 0) aRoofE = b.alpha;
    }
    drawParametricModel(proofHallRoofWest_, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 0.0f, WHITE,
                        WitnessMaterialKind::SlateRoofTile, aRoofW, 0.0f, 0.0f);
    drawParametricModel(proofHallRoofEast_, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, 0.0f, WHITE,
                        WitnessMaterialKind::SlateRoofTile, aRoofE, 0.0f, 0.0f);

    // Warm rationed lathe hanging lanterns: 1 outside doorway, 2 hanging inside hall.
    drawLantern({-6.4f, y0 + 3.45f, 98.0f}, 0.80f);
    drawLantern({-14.6f, y0 + 3.10f, 95.3f}, 0.80f);
    drawLantern({-14.6f, y0 + 3.10f, 100.7f}, 0.80f);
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

    const Player& pl = sim.debugPlayer();
    const float playerGroundY = sim.debugGroundHeight(pl.pos.x, pl.pos.z);
    playerRig_.update(pl, playerGroundY, dt, worldTime);
    playerMeshBuilder_.clear();
    playerRig_.buildPlayerMesh(playerMeshBuilder_, pl, playerGroundY);
    if (playerStream_.ready && playerMatLoaded_ &&
        uploadDynamicStream(playerStream_.mesh, playerStream_.maxVertices,
                            playerStream_.maxTriangles, playerStream_.posScratch,
                            playerStream_.uvScratch, playerStream_.normScratch,
                            playerStream_.colScratch, playerStream_.idxScratch,
                            playerMeshBuilder_.mesh())) {
        const WitnessMaterialSet& plainMs =
            materials_[static_cast<size_t>(WitnessMaterialKind::Plain)];
        playerMat_.shader = opaqueShader_.shader;
        playerMat_.maps[MATERIAL_MAP_DIFFUSE].texture = plainMs.albedo;
        playerMat_.maps[MATERIAL_MAP_NORMAL].texture = plainMs.normal;
        playerMat_.maps[MATERIAL_MAP_ROUGHNESS].texture = plainMs.roughness;
        playerMat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
        uploadSurfaceParams(opaqueShader_, 0.0f, 0.0f);
        DrawMesh(playerStream_.mesh, playerMat_, MatrixIdentity());
    }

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
        drawBoxCenter({px, py, pz}, {0.24f, 0.36f, 0.24f}, {142, 186, 178, 255}, 1.0f,
                      0.0f, spin, 0.0f, WitnessMaterialKind::Plain, 0.0f, 0.45f);
    }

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
                      {0.62f, 0.10f, 0.22f}, {168, 206, 204, 255}, 1.0f, 0.0f, yawDeg,
                      0.0f, WitnessMaterialKind::Plain, 0.0f, 0.75f);
    }

    if (sim.debugHasLockOn()) {
        const D2 lp = sim.debugLockOnPos();
        const float lx = static_cast<float>(lp.x);
        const float lz = static_cast<float>(lp.z);
        const float ly = sim.debugGroundHeight(lp.x, lp.z);
        const float spin = static_cast<float>(worldTime) * 45.0f;
        drawBoxCenter({lx, ly + 1.35f, lz}, {0.16f, 0.16f, 0.16f}, {214, 186, 126, 255},
                      1.0f, 45.0f, spin, 0.0f, WitnessMaterialKind::Plain, 0.0f, 0.65f);
    }
}

void WitnessScene::drawRainStreaks(const WitnessCamera& cam, const Simulation& sim,
                                   double worldTime) {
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
    lastOpaqueUVScale_ = -1.0f;
    lastOpaqueEmissive_ = -1.0f;
    lastCutoutUVScale_ = -1.0f;
    lastCutoutEmissive_ = -1.0f;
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

    // Pass 1: all opaque draws in one uninterrupted Early-Z pass.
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
            uploadSurfaceParams(cutoutShader_, cd.worldUVScale, cd.emissive);
            if (cd.kind == 0) {
                applyMaterialToModel(unitCube_, cd.material);
                unitCube_.transform = MatrixIdentity();
                if (std::fabs(cd.rotX) > 1e-4f) {
                    DrawModelEx(unitCube_, cd.pos, {1.0f, 0.0f, 0.0f}, cd.rotX, cd.size, cd.tint);
                } else if (std::fabs(cd.rotZ) > 1e-4f) {
                    DrawModelEx(unitCube_, cd.pos, {0.0f, 0.0f, 1.0f}, cd.rotZ, cd.size, cd.tint);
                } else {
                    DrawModelEx(unitCube_, cd.pos, {0.0f, 1.0f, 0.0f}, cd.rotY, cd.size, cd.tint);
                }
            } else if (cd.kind == 1) {
                applyMaterialToModel(unitCube_, WitnessMaterialKind::Plain);
                unitCube_.transform = cd.mat;
                DrawModel(unitCube_, {0.0f, 0.0f, 0.0f}, 1.0f, cd.tint);
                unitCube_.transform = MatrixIdentity();
            } else if (cd.kind == 2) {
                applyMaterialToModel(unitCyl_, cd.material);
                DrawModelEx(unitCyl_, cd.pos, {0.0f, 1.0f, 0.0f}, 0.0f, cd.size, cd.tint);
            } else if (cd.kind == 3 && cd.model != nullptr) {
                cd.model->materials[0].shader = cutoutShader_.shader;
                applyMaterialToModel(*cd.model, cd.material);
                DrawModelEx(*cd.model, cd.pos, {0.0f, 1.0f, 0.0f}, cd.rotY, cd.size, cd.tint);
                cd.model->materials[0].shader = opaqueShader_.shader;
            }
        }
        unitCube_.materials[0].shader = opaqueShader_.shader;
        unitCyl_.materials[0].shader = opaqueShader_.shader;
    }

    // Pass 3: volumetric additive lantern light cones (V.1 ENGGINE-- atmosphere).
    if (lightConeShader_.id != 0) {
        SetShaderValue(lightConeShader_, locConeViewPos_, viewPos, SHADER_UNIFORM_VEC3);
        SetShaderValue(lightConeShader_, locConeFlicker_, &flicker, SHADER_UNIFORM_FLOAT);
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        rlDisableBackfaceCulling();
        for (int i = 0; i < 5; ++i) {
            const float lx = lastLampData_[i * 4 + 0];
            const float ly = lastLampData_[i * 4 + 1];
            const float lz = lastLampData_[i * 4 + 2];
            const float lstr = lastLampData_[i * 4 + 3];
            if (lstr <= 0.01f) continue;
            if (indoorCull && !insideProofHallInterior(lx, lz, 0.0)) continue;
            const float dx = lx - rc.target.x;
            const float dz = lz - rc.target.z;
            if (dx * dx + dz * dz > 38.0f * 38.0f) continue;
            DrawModelEx(lanternCone_, {lx, ly - 0.16f, lz}, {0.0f, 1.0f, 0.0f}, 0.0f,
                        {1.0f, 1.0f, 1.0f}, WHITE);
        }
        rlEnableBackfaceCulling();
        rlEnableDepthMask();
        EndBlendMode();
    }

    if (drawRain && !indoorCull) drawRainStreaks(cam, sim, worldTime);
    EndMode3D();
}

void WitnessScene::blitPostFX(const RenderTexture2D& rt, int dstW, int dstH,
                              double worldTime) const {
    const Rectangle src{0.0f, 0.0f, static_cast<float>(rt.texture.width),
                        -static_cast<float>(rt.texture.height)};
    const Rectangle dst{0.0f, 0.0f, static_cast<float>(dstW), static_cast<float>(dstH)};
    if (postShader_.id != 0) {
        const float res[2] = {static_cast<float>(std::max(1, dstW)),
                              static_cast<float>(std::max(1, dstH))};
        const float t = static_cast<float>(worldTime);
        SetShaderValue(postShader_, locPostRes_, res, SHADER_UNIFORM_VEC2);
        SetShaderValue(postShader_, locPostMode_, &postMode_, SHADER_UNIFORM_INT);
        SetShaderValue(postShader_, locPostTime_, &t, SHADER_UNIFORM_FLOAT);
        BeginShaderMode(postShader_);
        DrawTexturePro(rt.texture, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        EndShaderMode();
    } else {
        DrawTexturePro(rt.texture, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
    }
}

void WitnessScene::renderWithPostFX(const WitnessCamera& cam, const Simulation& sim,
                                    double worldTime, int viewW, int viewH, bool drawRain) {
    if (!ready_) return;
    const int rw = std::max(1, viewW);
    const int rh = std::max(1, viewH);
    if (sceneRT_.id == 0 || sceneRTW_ != rw || sceneRTH_ != rh) {
        if (sceneRT_.id != 0) UnloadRenderTexture(sceneRT_);
        sceneRT_ = LoadRenderTexture(rw, rh);
        sceneRTW_ = rw;
        sceneRTH_ = rh;
    }
    BeginTextureMode(sceneRT_);
    render(cam, sim, worldTime, drawRain);
    EndTextureMode();
    blitPostFX(sceneRT_, rw, rh, worldTime);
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
        drawUiText(pLabel,
                   static_cast<float>(px) + (static_cast<float>(pw) - measureUiText(pLabel, fsz, true)) * 0.5f,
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
        drawUiText("WASD | Mouse Orbit (Tab cursor) | Wheel Zoom | Arrows/Z/X | F Lock | F4 FX | Esc", lx,
                   static_cast<float>(ty) + 106.0f * s, 10.2f * s, {158, 170, 172, 215}, false);
    }
}

}  // namespace re::witness
