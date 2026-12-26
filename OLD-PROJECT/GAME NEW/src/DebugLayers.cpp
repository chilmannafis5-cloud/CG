#include "DebugLayers.hpp"

DebugLayerRegistry::DebugLayerRegistry()
    : layers_{{
          {DebugLayerId::Bones, "Bones", "B", KEY_B, true},
          {DebugLayerId::Joints, "Joints", "J", KEY_J, true},
          {DebugLayerId::Axes, "Axes", "X", KEY_X, false},
          {DebugLayerId::Balance, "Balance", "C", KEY_C, true},
          {DebugLayerId::Bounds, "Bounds", "K", KEY_K, false},
          {DebugLayerId::Facing, "Facing", "F", KEY_F, true},
          {DebugLayerId::GroundContact, "Ground Contact", "G", KEY_G, true},
          {DebugLayerId::Wireframe, "Wireframe", "W", KEY_W, false},
      }}
{
}

bool DebugLayerRegistry::Enabled(DebugLayerId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    return index < layers_.size() && layers_[index].enabled;
}

void DebugLayerRegistry::SetEnabled(DebugLayerId id, bool enabled)
{
    const std::size_t index = static_cast<std::size_t>(id);
    if (index < layers_.size()) {
        layers_[index].enabled = enabled;
    }
}

void DebugLayerRegistry::Toggle(DebugLayerId id)
{
    SetEnabled(id, !Enabled(id));
}

bool DebugLayerRegistry::HandleShortcut(KeyboardKey key)
{
    for (DebugLayerDefinition& layer : layers_) {
        if (layer.shortcut == key) {
            layer.enabled = !layer.enabled;
            return true;
        }
    }
    return false;
}

std::size_t DebugLayerRegistry::Count() const
{
    return layers_.size();
}

const DebugLayerDefinition& DebugLayerRegistry::At(std::size_t index) const
{
    static const DebugLayerDefinition fallback{};
    return index < layers_.size() ? layers_[index] : fallback;
}
