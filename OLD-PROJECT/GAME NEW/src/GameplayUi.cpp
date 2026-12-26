#include "GameplayUi.hpp"

namespace {

float ClampScroll(float value, float maxScroll)
{
    if (value < 0.0f) {
        return 0.0f;
    }
    if (value > maxScroll) {
        return maxScroll;
    }
    return value;
}

const char* KeyLabel(KeyboardKey key)
{
    switch (key) {
    case KEY_TAB:
        return "Tab";
    case KEY_F2:
        return "F2";
    case KEY_F3:
        return "F3";
    case KEY_GRAVE:
        return "Grave";
    case KEY_U:
        return "U";
    default:
        return "Key";
    }
}

} // namespace

GameplayUi::GameplayUi(const GameplayUiConfig& config)
    : config_(config),
      sheetVisible_(config.startWithSheetVisible),
      developerOverlayVisible_(config.startWithDeveloperOverlay)
{
    RegisterDefaultGameplayPanels(panels_);
}

void GameplayUi::ToggleSheet()
{
    SetSheetVisible(!sheetVisible_);
}

void GameplayUi::SetSheetVisible(bool visible)
{
    if (sheetVisible_ == visible) {
        return;
    }
    sheetVisible_ = visible;
    sheetScrollOffset_ = 0.0f;
    sheetMaxScroll_ = 0.0f;
}

bool GameplayUi::SheetVisible() const
{
    return sheetVisible_;
}

bool GameplayUi::CapturesGameplayInput() const
{
    return sheetVisible_;
}

void GameplayUi::ToggleDeveloperOverlay()
{
    SetDeveloperOverlayVisible(!developerOverlayVisible_);
}

void GameplayUi::SetDeveloperOverlayVisible(bool visible)
{
    if (developerOverlayVisible_ == visible) {
        return;
    }
    developerOverlayVisible_ = visible;
    developerScrollOffset_ = 0.0f;
    developerMaxScroll_ = 0.0f;
}

bool GameplayUi::DeveloperOverlayVisible() const
{
    return developerOverlayVisible_;
}

bool GameplayUi::ConsumesMouseWheel() const
{
    return sheetVisible_ || developerOverlayVisible_;
}

void GameplayUi::HandleInput(const UiInputState& input)
{
    lastInput_ = input;

    if (!sheetVisible_ && !developerOverlayVisible_) {
        return;
    }

    UpdateLayout();

    if (sheetVisible_) {
        if (input.wheelDelta != 0.0f &&
            CheckCollisionPointRec(input.mousePosition, contentBounds_)) {
            sheetScrollOffset_ = ClampScroll(sheetScrollOffset_ - input.wheelDelta * 56.0f,
                                             sheetMaxScroll_);
        }

        if (input.listStep != 0 && itemLayoutCount_ > 0) {
            // Keyboard focus traversal follows the visible sidebar order and
            // wraps, so the sheet is usable without a pointer.
            std::size_t activeIndex = 0;
            for (std::size_t i = 0; i < itemLayoutCount_; ++i) {
                if (itemLayouts_[i].id == activePanel_) {
                    activeIndex = i;
                    break;
                }
            }
            const int count = static_cast<int>(itemLayoutCount_);
            int next = (static_cast<int>(activeIndex) + input.listStep) % count;
            if (next < 0) {
                next += count;
            }
            SetActivePanel(itemLayouts_[static_cast<std::size_t>(next)].id);
        }

        if (input.mousePressed) {
            for (std::size_t i = 0; i < itemLayoutCount_; ++i) {
                if (CheckCollisionPointRec(input.mousePosition, itemLayouts_[i].bounds)) {
                    SetActivePanel(itemLayouts_[i].id);
                    break;
                }
            }
        }
        return;
    }

    if (input.wheelDelta != 0.0f) {
        developerScrollOffset_ = ClampScroll(
            developerScrollOffset_ - input.wheelDelta * 56.0f, developerMaxScroll_);
    }
}

void GameplayUi::Draw(const GameplayUiView& view)
{
    if (!sheetVisible_) {
        return;
    }

    UpdateLayout();
    const UiTheme& theme = theme_;
    const CharacterContext& character = view.character;

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {0, 0, 0, 112});
    DrawRectangleRec(windowBounds_, theme.windowBackground);
    DrawRectangleLinesEx(windowBounds_, 1.0f, theme.panelBorder);

    // Header -----------------------------------------------------------------
    const Rectangle headerBounds{
        windowBounds_.x, windowBounds_.y, windowBounds_.width, 66.0f};
    DrawRectangleRec(headerBounds, Fade(theme.panelBackground, 0.88f));

    DrawText(character.identity.name.c_str(),
             static_cast<int>(headerBounds.x + 18.0f),
             static_cast<int>(headerBounds.y + 10.0f),
             theme.titleFontSize + 2,
             theme.headerText);
    if (!character.identity.title.empty()) {
        DrawText(character.identity.title.c_str(),
                 static_cast<int>(headerBounds.x + 18.0f),
                 static_cast<int>(headerBounds.y + 39.0f),
                 theme.smallFontSize,
                 theme.mutedText);
    }

    const char* realmText = TextFormat("%s - %s",
                                       GetRealmDefinition(character.cultivation.realm).name,
                                       RealmStageName(character.cultivation.stage));
    const int realmWidth = MeasureText(realmText, theme.bodyFontSize);
    DrawText(realmText,
             static_cast<int>(headerBounds.x + headerBounds.width - 18.0f - static_cast<float>(realmWidth)),
             static_cast<int>(headerBounds.y + 12.0f),
             theme.bodyFontSize,
             theme.accent);

    const char* qiText = TextFormat("Qi %.0f / %.0f",
                                    character.vitals.qi,
                                    character.attributes.Final(AttributeId::Qi));
    const int qiWidth = MeasureText(qiText, theme.smallFontSize);
    DrawText(qiText,
             static_cast<int>(headerBounds.x + headerBounds.width - 18.0f - static_cast<float>(qiWidth)),
             static_cast<int>(headerBounds.y + 40.0f),
             theme.smallFontSize,
             theme.mutedText);

    DrawRectangle(static_cast<int>(headerBounds.x),
                  static_cast<int>(headerBounds.y + headerBounds.height),
                  static_cast<int>(headerBounds.width),
                  1,
                  theme.panelBorder);

    // Sidebar ----------------------------------------------------------------
    DrawRectangleRec(sidebarBounds_, Fade(theme.panelBackground, 0.60f));
    DrawRectangle(static_cast<int>(sidebarBounds_.x + sidebarBounds_.width),
                  static_cast<int>(sidebarBounds_.y),
                  1,
                  static_cast<int>(sidebarBounds_.height),
                  Fade(theme.panelBorder, 0.7f));

    PanelCategory previousCategory = PanelCategory::Count;
    for (std::size_t i = 0; i < itemLayoutCount_; ++i) {
        const PanelItemLayout& item = itemLayouts_[i];
        const GameplayPanelDescriptor* descriptor = panels_.Find(item.id);
        if (descriptor == nullptr) {
            continue;
        }

        if (item.category != previousCategory) {
            previousCategory = item.category;
            DrawText(PanelCategoryName(item.category),
                     static_cast<int>(sidebarBounds_.x + 14.0f),
                     static_cast<int>(item.bounds.y - 20.0f),
                     theme.smallFontSize - 2,
                     theme.accentMuted);
        }

        const bool selected = item.id == activePanel_;
        const bool hovered = CheckCollisionPointRec(lastInput_.mousePosition, item.bounds);
        if (selected) {
            DrawRectangleRec(item.bounds, Fade(theme.accent, 0.18f));
            DrawRectangle(static_cast<int>(item.bounds.x),
                          static_cast<int>(item.bounds.y),
                          3,
                          static_cast<int>(item.bounds.height),
                          theme.accent);
        } else if (hovered) {
            DrawRectangleRec(item.bounds, Fade(theme.panelBorder, 0.22f));
        }

        DrawText(descriptor->title,
                 static_cast<int>(item.bounds.x + 12.0f),
                 static_cast<int>(item.bounds.y + 4.0f),
                 theme.bodyFontSize,
                 selected ? theme.headerText : theme.bodyText);

        if (descriptor->developerOnly) {
            const char* tag = "DEV";
            const int tagWidth = MeasureText(tag, theme.smallFontSize - 2);
            DrawText(tag,
                     static_cast<int>(item.bounds.x + item.bounds.width - 8.0f - static_cast<float>(tagWidth)),
                     static_cast<int>(item.bounds.y + 5.0f),
                     theme.smallFontSize - 2,
                     theme.warning);
        }
    }

    // Content ----------------------------------------------------------------
    DrawRectangleRec(contentBounds_, Fade(theme.panelBackground, 0.32f));
    DrawRectangleRec(contentHeaderBounds_, Fade(theme.panelBackground, 0.90f));

    const GameplayPanelDescriptor* active = panels_.Find(activePanel_);
    if (active != nullptr) {
        DrawText(active->title,
                 static_cast<int>(contentHeaderBounds_.x + 16.0f),
                 static_cast<int>(contentHeaderBounds_.y + 10.0f),
                 theme.sectionFontSize,
                 theme.headerText);
        if (active->developerOnly) {
            const char* tag = "DEVELOPER";
            const int tagWidth = MeasureText(tag, theme.smallFontSize);
            DrawText(tag,
                     static_cast<int>(contentHeaderBounds_.x + contentHeaderBounds_.width - 16.0f - static_cast<float>(tagWidth)),
                     static_cast<int>(contentHeaderBounds_.y + 12.0f),
                     theme.smallFontSize,
                     theme.warning);
        }
    }

    DrawRectangle(static_cast<int>(contentBounds_.x),
                  static_cast<int>(contentBounds_.y + contentHeaderBounds_.height),
                  static_cast<int>(contentBounds_.width),
                  1,
                  Fade(theme.panelBorder, 0.6f));

    const Rectangle canvasBounds{
        contentBounds_.x,
        contentBounds_.y + contentHeaderBounds_.height + 1.0f,
        contentBounds_.width - 10.0f,
        contentBounds_.height - contentHeaderBounds_.height - 9.0f};

    float contentHeight = 0.0f;
    {
        UiCanvas canvas(canvasBounds, theme_, fonts_, sheetScrollOffset_);
        if (active != nullptr && active->draw != nullptr) {
            active->draw(view, canvas);
        }
        contentHeight = canvas.ContentHeight();
    }

    sheetMaxScroll_ = contentHeight > canvasBounds.height
                          ? contentHeight - canvasBounds.height
                          : 0.0f;
    sheetScrollOffset_ = ClampScroll(sheetScrollOffset_, sheetMaxScroll_);
    DrawScrollbar({canvasBounds.x + canvasBounds.width + 2.0f,
                   canvasBounds.y,
                   4.0f,
                   canvasBounds.height},
                  contentHeight,
                  canvasBounds.height,
                  sheetScrollOffset_);

    // Footer -----------------------------------------------------------------
    const Rectangle footerBounds{
        windowBounds_.x,
        windowBounds_.y + windowBounds_.height - 34.0f,
        windowBounds_.width,
        34.0f};
    DrawRectangleRec(footerBounds, Fade(theme.panelBackground, 0.88f));
    DrawText(TextFormat("%s  Close     Mouse Wheel  Scroll     Click  Select Panel",
                        KeyLabel(config_.sheetToggleKey)),
             static_cast<int>(footerBounds.x + 16.0f),
             static_cast<int>(footerBounds.y + 9.0f),
             theme.smallFontSize,
             theme.mutedText);
}

void GameplayUi::DrawDeveloperOverlay(const GameplayUiView& view)
{
    if (!developerOverlayVisible_ || sheetVisible_) {
        return;
    }

    const Rectangle bounds = DeveloperOverlayBounds();
    DrawRectangleRec(bounds, Fade(theme_.windowBackground, 0.93f));
    DrawRectangleLinesEx(bounds, 1.0f, theme_.panelBorder);

    DrawRectangle(static_cast<int>(bounds.x),
                  static_cast<int>(bounds.y),
                  static_cast<int>(bounds.width),
                  34,
                  Fade(theme_.panelBackground, 0.92f));
    DrawText("DEVELOPER INSPECTOR",
             static_cast<int>(bounds.x + 12.0f),
             static_cast<int>(bounds.y + 8.0f),
             theme_.sectionFontSize,
             theme_.accent);
    const char* tag = KeyLabel(config_.developerOverlayToggleKey);
    const int tagWidth = MeasureText(tag, theme_.smallFontSize);
    DrawText(tag,
             static_cast<int>(bounds.x + bounds.width - 12.0f - static_cast<float>(tagWidth)),
             static_cast<int>(bounds.y + 10.0f),
             theme_.smallFontSize,
             theme_.mutedText);

    const Rectangle canvasBounds{
        bounds.x, bounds.y + 35.0f, bounds.width - 10.0f, bounds.height - 35.0f - 8.0f};

    float contentHeight = 0.0f;
    {
        UiCanvas canvas(canvasBounds, theme_, fonts_, developerScrollOffset_);
        DrawDeveloperInspectorContent(view, canvas);
        contentHeight = canvas.ContentHeight();
    }

    developerMaxScroll_ = contentHeight > canvasBounds.height
                              ? contentHeight - canvasBounds.height
                              : 0.0f;
    developerScrollOffset_ = ClampScroll(developerScrollOffset_, developerMaxScroll_);
    DrawScrollbar({canvasBounds.x + canvasBounds.width + 2.0f,
                   canvasBounds.y,
                   4.0f,
                   canvasBounds.height},
                  contentHeight,
                  canvasBounds.height,
                  developerScrollOffset_);
}

PanelId GameplayUi::ActivePanel() const
{
    return activePanel_;
}

void GameplayUi::SetActivePanel(PanelId id)
{
    if (panels_.Find(id) == nullptr) {
        return;
    }
    if (activePanel_ != id) {
        activePanel_ = id;
        sheetScrollOffset_ = 0.0f;
    }
}

const GameplayUiConfig& GameplayUi::Config() const
{
    return config_;
}

const UiFonts& GameplayUi::Fonts() const
{
    return fonts_;
}

void GameplayUi::UpdateLayout()
{
    const int screenWidthPixels = GetScreenWidth();
    const int screenHeightPixels = GetScreenHeight();
    if (layoutValid_ &&
        screenWidthPixels == layoutScreenWidth_ &&
        screenHeightPixels == layoutScreenHeight_) {
        return;
    }
    layoutScreenWidth_ = screenWidthPixels;
    layoutScreenHeight_ = screenHeightPixels;
    layoutValid_ = true;

    const float screenWidth = static_cast<float>(screenWidthPixels);
    const float screenHeight = static_cast<float>(screenHeightPixels);

    const float availableWidth = screenWidth - 48.0f > 320.0f ? screenWidth - 48.0f : 320.0f;
    const float availableHeight = screenHeight - 48.0f > 240.0f ? screenHeight - 48.0f : 240.0f;
    const float width = config_.preferredWindowWidth < availableWidth
                            ? config_.preferredWindowWidth
                            : availableWidth;
    const float height = config_.preferredWindowHeight < availableHeight
                             ? config_.preferredWindowHeight
                             : availableHeight;

    windowBounds_ = {(screenWidth - width) * 0.5f, (screenHeight - height) * 0.5f, width, height};

    constexpr float headerHeight = 67.0f;
    constexpr float footerHeight = 34.0f;
    float sidebarWidth = config_.sidebarWidth;
    const float maxSidebarWidth = width * 0.35f;
    if (sidebarWidth > maxSidebarWidth) {
        sidebarWidth = maxSidebarWidth;
    }

    sidebarBounds_ = {windowBounds_.x,
                      windowBounds_.y + headerHeight,
                      sidebarWidth,
                      windowBounds_.height - headerHeight - footerHeight};
    contentBounds_ = {sidebarBounds_.x + sidebarBounds_.width + 1.0f,
                      sidebarBounds_.y,
                      windowBounds_.width - sidebarBounds_.width - 1.0f,
                      sidebarBounds_.height};
    contentHeaderBounds_ = {contentBounds_.x, contentBounds_.y, contentBounds_.width, 40.0f};

    itemLayoutCount_ = 0;
    float y = sidebarBounds_.y + 12.0f;
    for (std::size_t categoryIndex = 0; categoryIndex < kPanelCategoryCount; ++categoryIndex) {
        const PanelCategory category = static_cast<PanelCategory>(categoryIndex);
        bool wroteHeader = false;
        for (const GameplayPanelDescriptor& descriptor : panels_.Descriptors()) {
            if (descriptor.category != category) {
                continue;
            }
            if (itemLayoutCount_ >= itemLayouts_.size()) {
                return;
            }
            if (!wroteHeader) {
                y += 22.0f;
                wroteHeader = true;
            }
            PanelItemLayout& item = itemLayouts_[itemLayoutCount_++];
            item.id = descriptor.id;
            item.category = category;
            item.bounds = {sidebarBounds_.x + 10.0f, y, sidebarBounds_.width - 20.0f, 24.0f};
            y += 28.0f;
        }
    }
}

Rectangle GameplayUi::DeveloperOverlayBounds() const
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float width = 470.0f;
    return {screenWidth - width - 18.0f, 18.0f, width, screenHeight - 36.0f};
}

void GameplayUi::DrawScrollbar(Rectangle track,
                               float contentHeight,
                               float viewHeight,
                               float offset) const
{
    if (contentHeight <= viewHeight || viewHeight <= 0.0f) {
        return;
    }

    const float ratio = viewHeight / contentHeight;
    float thumbHeight = track.height * ratio;
    if (thumbHeight < 28.0f) {
        thumbHeight = 28.0f;
    }
    if (thumbHeight > track.height) {
        thumbHeight = track.height;
    }

    const float maxScroll = contentHeight - viewHeight;
    const float t = maxScroll > 0.0f ? offset / maxScroll : 0.0f;
    const float thumbY = track.y + (track.height - thumbHeight) * t;

    DrawRectangleRec(track, Fade(theme_.panelBorder, 0.25f));
    DrawRectangleRounded({track.x, thumbY, track.width, thumbHeight},
                         0.6f,
                         4,
                         Fade(theme_.accent, 0.55f));
}
