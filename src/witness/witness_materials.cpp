#include "witness/witness_materials.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace re::witness {
namespace {

constexpr float kPi = 3.14159265358979323846f;

float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float smoothstep(float edge0, float edge1, float x) {
    const float t = clamp01((x - edge0) / std::max(1e-6f, edge1 - edge0));
    return t * t * (3.0f - 2.0f * t);
}

uint8_t toByte(float v) {
    return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(v * 255.0f)), 0, 255));
}

Color rgba(int r, int g, int b) {
    return {
        static_cast<unsigned char>(std::clamp(r, 0, 255)),
        static_cast<unsigned char>(std::clamp(g, 0, 255)),
        static_cast<unsigned char>(std::clamp(b, 0, 255)),
        255,
    };
}

Color mixColor(Color a, Color b, float t) {
    const float k = clamp01(t);
    return {
        static_cast<unsigned char>(std::clamp(static_cast<int>(std::lround(lerpf(a.r, b.r, k))), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(std::lround(lerpf(a.g, b.g, k))), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(std::lround(lerpf(a.b, b.b, k))), 0, 255)),
        255,
    };
}

uint32_t hashU32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

uint32_t hash2i(int x, int y, uint32_t seed) {
    uint32_t h = seed;
    h ^= hashU32(static_cast<uint32_t>(x) + 0x9e3779b9U);
    h = hashU32(h ^ (static_cast<uint32_t>(y) * 0x85ebca6bU));
    return h;
}

float unitFloat(uint32_t h) {
    return static_cast<float>(h & 0x00FFFFFFU) / 16777216.0f;
}

float tileableNoise2D(float x, float y, int periodX, int periodY, uint32_t seed) {
    periodX = std::max(1, periodX);
    periodY = std::max(1, periodY);
    const int xi = static_cast<int>(std::floor(x));
    const int yi = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(xi);
    const float fy = y - static_cast<float>(yi);
    const float u = fx * fx * (3.0f - 2.0f * fx);
    const float v = fy * fy * (3.0f - 2.0f * fy);

    auto wrap = [](int v0, int p) -> int {
        const int r = v0 % p;
        return r < 0 ? r + p : r;
    };
    const int x0 = wrap(xi, periodX);
    const int x1 = wrap(xi + 1, periodX);
    const int y0 = wrap(yi, periodY);
    const int y1 = wrap(yi + 1, periodY);

    const float a = unitFloat(hash2i(x0, y0, seed));
    const float b = unitFloat(hash2i(x1, y0, seed));
    const float c = unitFloat(hash2i(x0, y1, seed));
    const float d = unitFloat(hash2i(x1, y1, seed));
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v);
}

float tileableFbm2D(float u, float v, int baseFreqX, int baseFreqY, int octaves, uint32_t seed) {
    float amp = 0.5f;
    float sum = 0.0f;
    float norm = 0.0f;
    int fx = baseFreqX;
    int fy = baseFreqY;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * tileableNoise2D(u * static_cast<float>(fx), v * static_cast<float>(fy),
                                     fx, fy, seed + static_cast<uint32_t>(i) * 7919U);
        norm += amp;
        amp *= 0.5f;
        fx *= 2;
        fy *= 2;
    }
    return norm > 0.0f ? (sum / norm) : 0.0f;
}

struct VoronoiSample {
    float edgeDist = 1.0f;
    uint32_t cellId = 0;
};

VoronoiSample tileableVoronoi2D(float u, float v, int cellsX, int cellsY, uint32_t seed) {
    cellsX = std::max(1, cellsX);
    cellsY = std::max(1, cellsY);
    const float px = u * static_cast<float>(cellsX);
    const float py = v * static_cast<float>(cellsY);
    const int ix = static_cast<int>(std::floor(px));
    const int iy = static_cast<int>(std::floor(py));

    auto wrap = [](int k, int p) -> int {
        const int r = k % p;
        return r < 0 ? r + p : r;
    };

    float f1 = 1e9f;
    float f2 = 1e9f;
    uint32_t bestId = 0;
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            const int cx = ix + ox;
            const int cy = iy + oy;
            const int wx = wrap(cx, cellsX);
            const int wy = wrap(cy, cellsY);
            const uint32_t h = hash2i(wx, wy, seed);
            const float jx = 0.14f + 0.72f * unitFloat(h);
            const float jy = 0.14f + 0.72f * unitFloat(hashU32(h ^ 0x27d4eb2dU));
            const float dx = static_cast<float>(cx) + jx - px;
            const float dy = static_cast<float>(cy) + jy - py;
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d < f1) {
                f2 = f1;
                f1 = d;
                bestId = h;
            } else if (d < f2) {
                f2 = d;
            }
        }
    }
    return {f2 - f1, bestId};
}

Texture2D uploadRGBA8(const std::vector<uint8_t>& bytes, int w, int h, bool mipmap) {
    if (bytes.empty() || w <= 0 || h <= 0) return Texture2D{};
    Image img{};
    img.width = w;
    img.height = h;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    img.data = RL_MALLOC(bytes.size());
    if (img.data == nullptr) return Texture2D{};
    std::memcpy(img.data, bytes.data(), bytes.size());
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (mipmap && w > 1 && h > 1) {
        GenTextureMipmaps(&tex);
        SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    } else {
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    }
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

}  // namespace

BakedMaterialData bakeWitnessMaterial(WitnessMaterialKind kind, int resolution, uint32_t seed) {
    BakedMaterialData out;
    if (kind == WitnessMaterialKind::Plain) {
        out.width = 1;
        out.height = 1;
        out.albedoRGBA = {255, 255, 255, 255};
        out.normalRGBA = {128, 128, 255, 255};
        out.roughnessRGBA = {205, 28, 255, 255};
        return out;
    }

    const int res = std::clamp(resolution, 32, 1024);
    out.width = res;
    out.height = res;
    const size_t pxCount = static_cast<size_t>(res) * static_cast<size_t>(res);
    out.albedoRGBA.resize(pxCount * 4u, 255);
    out.normalRGBA.resize(pxCount * 4u, 128);
    out.roughnessRGBA.resize(pxCount * 4u, 255);

    std::vector<float> heightField(pxCount, 0.5f);

    for (int y = 0; y < res; ++y) {
        const float v = static_cast<float>(y) / static_cast<float>(res);
        for (int x = 0; x < res; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(res);
            const size_t idx =
                static_cast<size_t>(y) * static_cast<size_t>(res) + static_cast<size_t>(x);

            float h = 0.5f;
            Color col = rgba(96, 96, 96);
            float rough = 0.78f;
            float wet = 0.20f;
            float ao = 1.0f;

            switch (kind) {
                case WitnessMaterialKind::WetCobblestone: {
                    const VoronoiSample vor = tileableVoronoi2D(u, v, 7, 7, seed + 101U);
                    const float micro = tileableFbm2D(u, v, 8, 8, 4, seed + 202U);
                    const float puddle = tileableFbm2D(u, v, 2, 2, 3, seed + 303U);
                    const float mortar = smoothstep(0.035f, 0.11f, vor.edgeDist);
                    const float stoneTone = 0.80f + 0.34f * unitFloat(vor.cellId);
                    h = mortar * (0.58f + 0.28f * micro) + (1.0f - mortar) * 0.12f;

                    const float isPuddle = smoothstep(0.56f, 0.72f, puddle);
                    const float rBase =
                        (76.0f * stoneTone + 22.0f * micro) * lerpf(0.45f, 1.0f, mortar);
                    const float gBase =
                        (80.0f * stoneTone + 24.0f * micro) * lerpf(0.54f, 1.0f, mortar);
                    const float bBase =
                        (78.0f * stoneTone + 20.0f * micro) * lerpf(0.48f, 1.0f, mortar);
                    col = rgba(static_cast<int>(rBase * lerpf(1.0f, 0.76f, isPuddle)),
                               static_cast<int>(gBase * lerpf(1.0f, 0.82f, isPuddle)),
                               static_cast<int>(bBase * lerpf(1.0f, 0.86f, isPuddle)));
                    rough = lerpf(0.84f, 0.18f, clamp01(isPuddle * 0.85f + (1.0f - mortar) * 0.45f));
                    wet = clamp01(0.30f + isPuddle * 0.65f);
                    ao = lerpf(0.48f, 1.0f, mortar);
                    break;
                }
                case WitnessMaterialKind::WeatheredTimber: {
                    const float warp = tileableFbm2D(u, v, 4, 4, 3, seed + 401U) * 0.08f;
                    const float grain = tileableFbm2D(u, v + warp, 4, 24, 4, seed + 409U);
                    const float plankPos = std::fmod(v * 6.0f, 1.0f);
                    const int plankRow = static_cast<int>(std::floor(v * 6.0f));
                    const float seam =
                        smoothstep(0.02f, 0.06f, std::min(plankPos, 1.0f - plankPos));
                    const float rowShade = 0.85f + 0.25f * unitFloat(hash2i(plankRow, 17, seed));
                    h = seam * (0.45f + 0.45f * grain) + (1.0f - seam) * 0.08f;

                    const float base =
                        rowShade * lerpf(0.42f, 1.0f, seam) * (0.72f + 0.42f * grain);
                    col = rgba(static_cast<int>(88.0f * base),
                               static_cast<int>(66.0f * base),
                               static_cast<int>(50.0f * base));
                    rough = lerpf(0.92f, 0.64f, grain);
                    wet = 0.15f;
                    ao = lerpf(0.42f, 1.0f, seam);
                    break;
                }
                case WitnessMaterialKind::SlateRoofTile: {
                    const float colPhase = std::fmod(u * 10.0f, 1.0f);
                    const float rowPhase = std::fmod(v * 8.0f, 1.0f);
                    const float arch = std::sin(colPhase * kPi);
                    const float lip = smoothstep(0.04f, 0.16f, rowPhase);
                    const float moss = tileableFbm2D(u, v, 5, 5, 3, seed + 505U);
                    h = (0.35f + 0.55f * arch) * (0.65f + 0.35f * lip);

                    const float mossMask = smoothstep(0.62f, 0.80f, moss);
                    const float shadeTile = (0.74f + 0.32f * arch) * lerpf(0.55f, 1.0f, lip);
                    col = mixColor(
                        rgba(static_cast<int>(54.0f * shadeTile),
                             static_cast<int>(68.0f * shadeTile),
                             static_cast<int>(72.0f * shadeTile)),
                        rgba(56, 74, 52), mossMask * 0.55f);
                    rough = lerpf(0.48f, 0.86f, mossMask);
                    wet = lerpf(0.45f, 0.18f, mossMask);
                    ao = lerpf(0.52f, 1.0f, lip * (0.4f + 0.6f * arch));
                    break;
                }
                case WitnessMaterialKind::WeatheredPlaster: {
                    const float trowel = tileableFbm2D(u, v, 4, 4, 4, seed + 601U);
                    const float stain = tileableFbm2D(u, v * 0.5f, 3, 6, 3, seed + 613U);
                    const float crack = tileableFbm2D(u, v, 10, 10, 2, seed + 631U);
                    const float hairline = 1.0f - smoothstep(0.47f, 0.50f, std::fabs(crack - 0.5f));
                    h = 0.52f + 0.22f * trowel - 0.16f * (1.0f - hairline);

                    const float shade = (0.86f + 0.20f * trowel) * (0.84f + 0.18f * stain);
                    const float dampTint = smoothstep(0.60f, 0.85f, stain);
                    col = mixColor(
                        rgba(static_cast<int>(148.0f * shade),
                             static_cast<int>(142.0f * shade),
                             static_cast<int>(128.0f * shade)),
                        rgba(104, 106, 94), dampTint * 0.42f);
                    rough = lerpf(0.78f, 0.94f, trowel);
                    wet = lerpf(0.14f, 0.28f, dampTint);
                    ao = lerpf(0.82f, 1.0f, trowel * (0.75f + 0.25f * stain));
                    break;
                }
                case WitnessMaterialKind::DampEarth: {
                    const float soil = tileableFbm2D(u, v, 5, 5, 4, seed + 809U);
                    const float micro = tileableFbm2D(u, v, 12, 12, 3, seed + 821U);
                    const VoronoiSample pebbles = tileableVoronoi2D(u, v, 10, 10, seed + 827U);
                    const float pebbleMask = 1.0f - smoothstep(0.08f, 0.16f, 1.0f - pebbles.edgeDist);
                    const float moss = smoothstep(0.58f, 0.80f, tileableFbm2D(u, v, 3, 3, 3, seed + 839U));
                    const float mudPuddle = smoothstep(0.62f, 0.78f, tileableFbm2D(u, v, 2, 2, 3, seed + 853U));
                    h = 0.42f + 0.34f * soil + 0.16f * micro + 0.10f * pebbleMask;

                    const float tone = 0.78f + 0.34f * soil + 0.12f * micro;
                    col = mixColor(
                        rgba(static_cast<int>(64.0f * tone),
                             static_cast<int>(66.0f * tone),
                             static_cast<int>(58.0f * tone)),
                        rgba(48, 64, 46), moss * 0.48f);
                    col = mixColor(col, rgba(48, 52, 50), mudPuddle * 0.32f);
                    rough = lerpf(0.94f, 0.65f, clamp01(mudPuddle * 0.75f + pebbleMask * 0.35f));
                    wet = clamp01(0.22f + mudPuddle * 0.30f);
                    ao = lerpf(0.76f, 1.0f, soil * 0.7f + micro * 0.3f);
                    break;
                }
                case WitnessMaterialKind::DarkFoliage: {
                    const float clump = tileableFbm2D(u, v, 7, 7, 4, seed + 907U);
                    const float needles = tileableFbm2D(u, v, 18, 18, 3, seed + 919U);
                    const float tip = smoothstep(0.32f, 0.78f, clump * 0.65f + needles * 0.35f);
                    h = 0.25f + 0.50f * clump + 0.25f * needles;

                    col = mixColor(rgba(42, 60, 44), rgba(68, 88, 58), tip);
                    rough = lerpf(0.88f, 0.64f, needles);
                    wet = 0.22f;
                    ao = lerpf(0.45f, 1.0f, tip);
                    break;
                }
                case WitnessMaterialKind::BarkWood: {
                    // Vertical furrowed cypress/pine bark (stretched along V — zero horizontal seams).
                    const float warp = tileableFbm2D(u, v, 4, 3, 3, seed + 941U) * 0.12f;
                    const float furrow = tileableFbm2D(u + warp, v, 22, 4, 4, seed + 947U);
                    const float ridge = smoothstep(0.22f, 0.74f, furrow);
                    const float moss = smoothstep(0.66f, 0.85f, tileableFbm2D(u, v, 3, 5, 3, seed + 953U));
                    h = 0.14f + 0.78f * ridge;

                    const float tone = 0.64f + 0.56f * ridge;
                    col = mixColor(
                        rgba(static_cast<int>(78.0f * tone),
                             static_cast<int>(58.0f * tone),
                             static_cast<int>(44.0f * tone)),
                        rgba(48, 64, 44), moss * 0.35f);
                    rough = lerpf(0.96f, 0.78f, ridge);
                    wet = 0.16f;
                    ao = lerpf(0.48f, 1.0f, ridge);
                    break;
                }
                case WitnessMaterialKind::MossyStoneWall:
                default: {
                    const int row = static_cast<int>(std::floor(v * 6.0f));
                    const float shiftedU = u * 4.0f + ((row & 1) ? 0.5f : 0.0f);
                    const int blockCol = (static_cast<int>(std::floor(shiftedU)) % 4 + 4) % 4;
                    const float rowU = shiftedU - std::floor(shiftedU);
                    const float rowV = std::fmod(v * 6.0f, 1.0f);
                    const float gapU = std::min(rowU, 1.0f - rowU);
                    const float gapV = std::min(rowV, 1.0f - rowV);
                    const float blockMask = smoothstep(0.025f, 0.075f, std::min(gapU, gapV));
                    const float n = tileableFbm2D(u, v, 6, 6, 4, seed + 701U);
                    const float blockId = unitFloat(hash2i(blockCol, row, seed));
                    h = blockMask * (0.55f + 0.35f * n) + (1.0f - blockMask) * 0.10f;

                    const float tone = (0.78f + 0.30f * blockId) * (0.78f + 0.32f * n);
                    const float moss = smoothstep(0.58f, 0.78f, n) * (1.0f - blockMask * 0.65f);
                    col = mixColor(
                        rgba(static_cast<int>(88.0f * tone * lerpf(0.45f, 1.0f, blockMask)),
                             static_cast<int>(92.0f * tone * lerpf(0.48f, 1.0f, blockMask)),
                             static_cast<int>(88.0f * tone * lerpf(0.46f, 1.0f, blockMask))),
                        rgba(50, 70, 48), moss);
                    rough = lerpf(0.88f, 0.52f, blockMask * (1.0f - moss));
                    wet = 0.24f;
                    ao = lerpf(0.46f, 1.0f, blockMask);
                    break;
                }
            }

            heightField[idx] = h;
            out.albedoRGBA[idx * 4u + 0u] = col.r;
            out.albedoRGBA[idx * 4u + 1u] = col.g;
            out.albedoRGBA[idx * 4u + 2u] = col.b;
            out.albedoRGBA[idx * 4u + 3u] = 255;

            out.roughnessRGBA[idx * 4u + 0u] = toByte(rough);
            out.roughnessRGBA[idx * 4u + 1u] = toByte(wet);
            out.roughnessRGBA[idx * 4u + 2u] = toByte(ao);
            out.roughnessRGBA[idx * 4u + 3u] = 255;
        }
    }

    // Seamless tangent-space normal map via Sobel finite differences.
    const float strength = 2.6f;
    auto sampleH = [&](int x, int y) -> float {
        const int wx = (x % res + res) % res;
        const int wy = (y % res + res) % res;
        return heightField[static_cast<size_t>(wy) * static_cast<size_t>(res) +
                           static_cast<size_t>(wx)];
    };

    for (int y = 0; y < res; ++y) {
        for (int x = 0; x < res; ++x) {
            const float tl = sampleH(x - 1, y - 1);
            const float t  = sampleH(x,     y - 1);
            const float tr = sampleH(x + 1, y - 1);
            const float l  = sampleH(x - 1, y);
            const float r  = sampleH(x + 1, y);
            const float bl = sampleH(x - 1, y + 1);
            const float b  = sampleH(x,     y + 1);
            const float br = sampleH(x + 1, y + 1);

            const float dX = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
            const float dY = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);
            const float nx = -dX * strength;
            const float ny = -dY * strength;
            const float nz = 1.0f;
            const float invL = 1.0f / std::max(1e-6f, std::sqrt(nx * nx + ny * ny + nz * nz));

            const size_t idx =
                static_cast<size_t>(y) * static_cast<size_t>(res) + static_cast<size_t>(x);
            out.normalRGBA[idx * 4u + 0u] = toByte(nx * invL * 0.5f + 0.5f);
            out.normalRGBA[idx * 4u + 1u] = toByte(ny * invL * 0.5f + 0.5f);
            out.normalRGBA[idx * 4u + 2u] = toByte(nz * invL * 0.5f + 0.5f);
            out.normalRGBA[idx * 4u + 3u] = 255;
        }
    }

    return out;
}

WitnessMaterialSet uploadWitnessMaterial(const BakedMaterialData& data) {
    WitnessMaterialSet set;
    const bool mip = (data.width > 1 && data.height > 1);
    set.albedo = uploadRGBA8(data.albedoRGBA, data.width, data.height, mip);
    set.normal = uploadRGBA8(data.normalRGBA, data.width, data.height, mip);
    set.roughness = uploadRGBA8(data.roughnessRGBA, data.width, data.height, mip);
    set.loaded = (set.albedo.id != 0 && set.normal.id != 0 && set.roughness.id != 0);
    return set;
}

void unloadWitnessMaterial(WitnessMaterialSet& set) {
    if (!set.loaded) return;
    if (set.albedo.id != 0) UnloadTexture(set.albedo);
    if (set.normal.id != 0) UnloadTexture(set.normal);
    if (set.roughness.id != 0) UnloadTexture(set.roughness);
    set = WitnessMaterialSet{};
}

}  // namespace re::witness
