#pragma once
// Visual identity: "Vector Manim" - muted earth pigments, ink, parchment,
// cinnabar seals and jade/moonlight accents. No textures, no bloom, no fog.
// Every visible thing is a procedural vector drawn from math.

#include "raylib.h"

namespace re::pal {

// Ink & paper (UI)
inline constexpr Color Ink        = {20, 26, 27, 255};
inline constexpr Color InkSoft    = {29, 38, 39, 255};
inline constexpr Color Panel      = {20, 30, 31, 226};
inline constexpr Color PanelEdge  = {201, 163, 91, 120};
inline constexpr Color Parchment  = {235, 226, 206, 255};
inline constexpr Color PaperDim   = {190, 181, 160, 255};
inline constexpr Color Muted      = {143, 148, 137, 255};

// Pigments
inline constexpr Color Gold       = {201, 163, 91, 255};
inline constexpr Color GoldBright = {240, 210, 140, 255};
inline constexpr Color Cinnabar   = {181, 66, 47, 255};
inline constexpr Color CinnabarDk = {122, 43, 35, 255};
inline constexpr Color Jade       = {112, 170, 152, 255};
inline constexpr Color JadeDk     = {64, 107, 100, 255};
inline constexpr Color Moon       = {188, 233, 224, 255};
inline constexpr Color MoonWhite  = {244, 251, 245, 255};
inline constexpr Color Blood      = {156, 45, 42, 255};

// Character palette
inline constexpr Color RobeDark   = {42, 60, 62, 255};
inline constexpr Color RobeMid    = {58, 84, 82, 255};
inline constexpr Color RobeLight  = {82, 112, 105, 255};
inline constexpr Color RobeTrim   = {203, 178, 121, 255};
inline constexpr Color Skin       = {217, 185, 154, 255};
inline constexpr Color SkinShade  = {186, 148, 118, 255};
inline constexpr Color Hair       = {24, 30, 32, 255};
inline constexpr Color Boot       = {28, 32, 33, 255};

// World palette
inline constexpr Color SoilLight  = {181, 165, 132, 255};
inline constexpr Color Soil       = {146, 129, 101, 255};
inline constexpr Color SoilDark   = {106, 94, 77, 255};
inline constexpr Color Stone      = {143, 144, 135, 255};
inline constexpr Color StoneLight = {181, 177, 163, 255};
inline constexpr Color StoneDark  = {94, 99, 96, 255};
inline constexpr Color Wood       = {112, 83, 58, 255};
inline constexpr Color WoodDark   = {74, 55, 42, 255};
inline constexpr Color WoodLight  = {151, 116, 82, 255};
inline constexpr Color Roof       = {68, 86, 89, 255};
inline constexpr Color RoofDark   = {48, 63, 67, 255};
inline constexpr Color RoofLight  = {94, 113, 113, 255};
inline constexpr Color Plaster    = {194, 182, 158, 255};
inline constexpr Color PlasterSh  = {164, 152, 130, 255};
inline constexpr Color LeafDark   = {55, 80, 60, 255};
inline constexpr Color Leaf       = {82, 110, 76, 255};
inline constexpr Color LeafLight  = {120, 142, 94, 255};
inline constexpr Color PineDark   = {42, 69, 63, 255};
inline constexpr Color Pine       = {63, 94, 81, 255};
inline constexpr Color Bamboo     = {113, 136, 86, 255};
inline constexpr Color BambooDark = {74, 98, 69, 255};
inline constexpr Color WaterDeep  = {46, 82, 92, 255};
inline constexpr Color WaterMid   = {63, 101, 107, 255};
inline constexpr Color WaterLight = {88, 124, 122, 255};
inline constexpr Color Shadow     = {22, 28, 29, 76};
inline constexpr Color ShadeSoft  = {22, 28, 29, 44};

}  // namespace re::pal
