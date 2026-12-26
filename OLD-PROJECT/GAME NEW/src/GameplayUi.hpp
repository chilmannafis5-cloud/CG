#pragma once

#include <array>
#include <cstddef>

#include "GameplayPanels.hpp"
#include "UiFramework.hpp"

struct GameplayUiConfig {
    KeyboardKey sheetToggleKey = KEY_TAB;
    KeyboardKey developerOverlayToggleKey = KEY_F3;
    bool startWithSheetVisible = false;
    bool startWithDeveloperOverlay = false;
    float preferredWindowWidth = 1180.0f;
    float preferredWindowHeight = 720.0f;
    float sidebarWidth = 236.0f;
};

// Owns the character sheet window and the developer inspector overlay. It
// consumes immutable GameplayUiView data and UiInputState; it never mutates
// gameplay context or simulation state.
class GameplayUi {
public:
    explicit GameplayUi(const GameplayUiConfig& config = GameplayUiConfig{});

    void ToggleSheet();
    void SetSheetVisible(bool visible);
    bool SheetVisible() const;
    bool CapturesGameplayInput() const;

    void ToggleDeveloperOverlay();
    void SetDeveloperOverlayVisible(bool visible);
    bool DeveloperOverlayVisible() const;

    // True when the UI should receive the mouse wheel this frame instead of
    // the gameplay camera.
    bool ConsumesMouseWheel() const;

    void HandleInput(const UiInputState& input);
    void Draw(const GameplayUiView& view);
    void DrawDeveloperOverlay(const GameplayUiView& view);

    PanelId ActivePanel() const;
    void SetActivePanel(PanelId id);
    const GameplayUiConfig& Config() const;
    const UiFonts& Fonts() const;

private:
    struct PanelItemLayout {
        PanelId id = PanelId::Character;
        PanelCategory category = PanelCategory::Overview;
        Rectangle bounds{};
    };

    void UpdateLayout();
    Rectangle DeveloperOverlayBounds() const;
    void DrawScrollbar(Rectangle track,
                       float contentHeight,
                       float viewHeight,
                       float offset) const;

    GameplayUiConfig config_{};
    UiTheme theme_{};
    UiFonts fonts_{};
    GameplayPanelRegistry panels_{};
    std::array<PanelItemLayout, kGameplayPanelCount> itemLayouts_{};
    std::size_t itemLayoutCount_ = 0;
    PanelId activePanel_ = PanelId::Character;
    bool sheetVisible_ = false;
    bool developerOverlayVisible_ = false;
    Rectangle windowBounds_{};
    Rectangle sidebarBounds_{};
    Rectangle contentBounds_{};
    Rectangle contentHeaderBounds_{};
    float sheetScrollOffset_ = 0.0f;
    float sheetMaxScroll_ = 0.0f;
    float developerScrollOffset_ = 0.0f;
    float developerMaxScroll_ = 0.0f;
    UiInputState lastInput_{};
    int layoutScreenWidth_ = -1;
    int layoutScreenHeight_ = -1;
    bool layoutValid_ = false;
};
