#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "raylib.h"

// Reusable visualization-layer registry. Layers are named, hotkeyed, and
// independently enabled so future tools can add overlays without growing a
// set of ad-hoc booleans in every front end.
enum class DebugLayerId : std::uint8_t {
    Bones = 0,
    Joints,
    Axes,
    Balance,
    Bounds,
    Facing,
    GroundContact,
    Wireframe,
    Count
};

inline constexpr std::size_t kDebugLayerCount = static_cast<std::size_t>(DebugLayerId::Count);

struct DebugLayerDefinition {
    DebugLayerId id = DebugLayerId::Bones;
    const char* name = "";
    const char* shortcutLabel = "";
    KeyboardKey shortcut = KEY_NULL;
    bool enabled = false;
};

class DebugLayerRegistry {
public:
    DebugLayerRegistry();

    bool Enabled(DebugLayerId id) const;
    void SetEnabled(DebugLayerId id, bool enabled);
    void Toggle(DebugLayerId id);

    // Toggles the layer bound to the key. Returns true when a layer handled it.
    bool HandleShortcut(KeyboardKey key);

    std::size_t Count() const;
    const DebugLayerDefinition& At(std::size_t index) const;

private:
    std::array<DebugLayerDefinition, kDebugLayerCount> layers_{};
};
