#pragma once

#include <array>
#include <cstddef>

#include "raylib.h"

// Reusable immediate-mode drawing layer for gameplay UI. It is deliberately
// independent of any gameplay type: panels receive a UiCanvas and decide what
// to present. All layout is top-down and clipped to the supplied rectangle.

struct UiTheme {
    Color windowBackground{18, 23, 31, 244};
    Color panelBackground{23, 29, 38, 240};
    Color panelBorder{72, 84, 100, 255};
    Color headerText{228, 218, 198, 255};
    Color bodyText{212, 213, 208, 255};
    Color mutedText{148, 156, 166, 255};
    Color accent{198, 162, 96, 255};
    Color accentMuted{132, 108, 66, 255};
    Color positive{116, 186, 130, 255};
    Color negative{204, 106, 96, 255};
    Color warning{214, 172, 92, 255};
    Color health{198, 92, 88, 255};
    Color qi{104, 162, 214, 255};
    Color stamina{146, 186, 110, 255};

    int titleFontSize = 22;
    int sectionFontSize = 18;
    int bodyFontSize = 16;
    int smallFontSize = 14;

    float rowHeight = 24.0f;
    float indent = 12.0f;
};

// Input captured by the hosting front end. The canvas never polls devices, so
// UI behavior stays deterministic and testable.
struct UiInputState {
    Vector2 mousePosition{};
    bool mousePressed = false;
    float wheelDelta = 0.0f;
    // Keyboard list navigation for the focused widget (panel sidebar): -1/ +1
    // move one entry, larger values step further. 0 = no keyboard step.
    int listStep = 0;
};

// Owns the platform system-UI font at every text size used by the interface.
// Construct after InitWindow and destroy before CloseWindow, like any other
// raylib GPU resource. Falls back to raylib's default font when no system font
// is available.
class UiFonts {
public:
    UiFonts();
    ~UiFonts();

    UiFonts(const UiFonts&) = delete;
    UiFonts& operator=(const UiFonts&) = delete;

    const Font& ForSize(int fontSize) const;

private:
    static constexpr std::size_t kSizeCount = 5;
    std::array<Font, kSizeCount> fonts_{};
    std::array<int, kSizeCount> sizes_{{12, 14, 16, 18, 22}};
    std::array<bool, kSizeCount> owned_{};
};

class UiCanvas {
public:
    UiCanvas(Rectangle bounds,
             const UiTheme& theme,
             const UiFonts& fonts,
             float scrollOffset = 0.0f);
    ~UiCanvas();

    UiCanvas(const UiCanvas&) = delete;
    UiCanvas& operator=(const UiCanvas&) = delete;

    Rectangle Bounds() const { return bounds_; }
    const UiTheme& Theme() const { return theme_; }
    float ContentHeight() const { return cursorY_; }
    float ScrollOffset() const { return scrollOffset_; }

    void Heading(const char* text);
    void Section(const char* text);
    void Divider();
    void Spacer(float height);

    void Text(const char* text);
    void MutedText(const char* text);
    void WrappedText(const char* text);
    void WrappedText(const char* text, int fontSize, Color color);

    void Row(const char* label, const char* value);
    void Row(const char* label, const char* value, Color valueColor);
    void ProgressBar(const char* label, float value, float maximum, Color fill);
    void ListItem(const char* title, const char* detail);

    // Width of text as it will be drawn at the given size with this canvas's
    // font set. Panels use it to wrap composed lines without hardcoding widths.
    float MeasureText(const char* text, int fontSize) const;

private:
    float ScreenY() const;
    bool IsVisible(float height) const;
    void Advance(float height);
    void DrawTextAt(const char* text, int fontSize, Color color, float x, float y) const;
    float MeasureTextAt(const char* text, int fontSize) const;

    Rectangle bounds_{};
    const UiTheme& theme_;
    const UiFonts& fonts_;
    float scrollOffset_ = 0.0f;
    float cursorY_ = 0.0f;
    bool scissorActive_ = false;
};
