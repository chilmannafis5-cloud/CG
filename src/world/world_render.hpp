#pragma once
// World rendering entry points (legacy 2.5D prototype presentation).
// Split from world.hpp so simulation translation units never include camera.hpp
// or batch.hpp.

#include "core/batch.hpp"
#include "core/camera.hpp"
#include "world/world.hpp"

namespace re {

void drawWorldGround(Painter& p, const World& world, const IsoCamera& cam, double time);
void drawWorldProp(Painter& p, const IsoCamera& cam, const Prop& prop, float age, double time,
                   float altarCharge = 0.0f);
float propVisualRadius(const Prop& prop);

}  // namespace re
