#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "CharacterContext.hpp"
#include "UiFramework.hpp"

struct PlayerRenderSnapshot;
struct CombatPresentationInput;
struct CharacterDebugFrame;

// Read-only view passed to every gameplay panel. The context is authoritative
// domain data; the optional pointers expose live presentation state for
// debugging without letting UI write back into any subsystem.
struct GameplayUiView {
    const CharacterContext& character;
    const PlayerRenderSnapshot* playerSnapshot = nullptr;
    const CombatPresentationInput* combatInput = nullptr;
    const CharacterDebugFrame* characterDebug = nullptr;
};

enum class PanelId : std::uint8_t {
    Character = 0,
    Status,
    Attributes,
    Cultivation,
    Talents,
    Inventory,
    Equipment,
    Techniques,
    Skills,
    Journal,
    Relationships,
    Faction,
    Statistics,
    Debug,
    DeveloperInspector,
    Count
};

inline constexpr std::size_t kGameplayPanelCount = static_cast<std::size_t>(PanelId::Count);

enum class PanelCategory : std::uint8_t {
    Overview = 0,
    Progression,
    Arsenal,
    World,
    Diagnostics,
    Count
};

inline constexpr std::size_t kPanelCategoryCount = static_cast<std::size_t>(PanelCategory::Count);

const char* PanelCategoryName(PanelCategory category);

// One entry in the panel catalog. Draw functions receive only the immutable
// view and a canvas; panels cannot own gameplay state or mutate the context.
struct GameplayPanelDescriptor {
    PanelId id = PanelId::Character;
    const char* title = "";
    PanelCategory category = PanelCategory::Overview;
    bool developerOnly = false;
    void (*draw)(const GameplayUiView& view, UiCanvas& canvas) = nullptr;
};

class GameplayPanelRegistry {
public:
    void Register(const GameplayPanelDescriptor& descriptor);
    const GameplayPanelDescriptor* Find(PanelId id) const;
    const std::vector<GameplayPanelDescriptor>& Descriptors() const;

private:
    std::vector<GameplayPanelDescriptor> descriptors_;
};

// Registers every built-in panel exactly once.
void RegisterDefaultGameplayPanels(GameplayPanelRegistry& registry);

// Full inspector used by the Developer Inspector panel and the F3 overlay.
void DrawDeveloperInspectorContent(const GameplayUiView& view, UiCanvas& canvas);
