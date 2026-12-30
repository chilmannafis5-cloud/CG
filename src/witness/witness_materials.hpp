#pragma once
// Startup-baked procedural dark-xianxia PBR-lite material maps for Witness 3D.
// Adapted from V.1 ENGGINE-- material_baker.cpp: deterministic tileable Voronoi,
// periodic fBm, Sobel finite-difference normal maps, and packed Roughness/Wetness/AO.

#include <cstdint>
#include <vector>

#include "raylib.h"

namespace re::witness {

enum class WitnessMaterialKind : uint8_t {
    Plain = 0,
    WetCobblestone,
    MossyStoneWall,
    WeatheredTimber,
    SlateRoofTile,
    WeatheredPlaster,
    DampEarth,
    DarkFoliage,
    BarkWood,
    Count
};

struct BakedMaterialData {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> albedoRGBA;
    std::vector<uint8_t> normalRGBA;
    std::vector<uint8_t> roughnessRGBA;  // R=roughness, G=wetness, B=texAO
};

struct WitnessMaterialSet {
    Texture2D albedo{};
    Texture2D normal{};
    Texture2D roughness{};
    bool loaded = false;
};

BakedMaterialData bakeWitnessMaterial(WitnessMaterialKind kind, int resolution = 256,
                                      uint32_t seed = 0x51a7e911U);
WitnessMaterialSet uploadWitnessMaterial(const BakedMaterialData& data);
void unloadWitnessMaterial(WitnessMaterialSet& set);

}  // namespace re::witness
