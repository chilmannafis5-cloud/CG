#include "UiFramework.hpp"

#include <cstring>

namespace {

// Prefer the platform's native UI face. Every path is optional; if none exist
// the UI falls back to raylib's default font and keeps working.
const char* FindSystemUiFont()
{
#if defined(_WIN32)
    constexpr const char* candidates[] = {
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "C:/Windows/Fonts/arial.ttf",
    };
#elif defined(__APPLE__)
    constexpr const char* candidates[] = {
        "/System/Library/Fonts/SFNS.ttf",
        "/System/Library/Fonts/SFNSDisplay.ttf",
        "/Library/Fonts/Arial.ttf",
    };
#else
    constexpr const char* candidates[] = {
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/inter/Inter-Regular.ttf",
        "/usr/share/fonts/truetype/roboto/unhinted/RobotoTTF/Roboto-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    };
#endif
    for (const char* path : candidates) {
        if (FileExists(path)) {
            return path;
        }
    }
    return nullptr;
}

} // namespace

UiFonts::UiFonts()
{
    const char* path = FindSystemUiFont();
    bool loadedAny = false;

    if (path != nullptr) {
        for (std::size_t i = 0; i < kSizeCount; ++i) {
            fonts_[i] = LoadFontEx(path, sizes_[i], nullptr, 0);
            if (fonts_[i].texture.id != 0) {
                owned_[i] = true;
                loadedAny = true;
                SetTextureFilter(fonts_[i].texture, TEXTURE_FILTER_BILINEAR);
            } else {
                fonts_[i] = GetFontDefault();
            }
        }
    }

    if (!loadedAny) {
        for (std::size_t i = 0; i < kSizeCount; ++i) {
            fonts_[i] = GetFontDefault();
        }
    }
}

UiFonts::~UiFonts()
{
    for (std::size_t i = 0; i < kSizeCount; ++i) {
        if (owned_[i] && fonts_[i].texture.id != 0) {
            UnloadFont(fonts_[i]);
        }
    }
}

const Font& UiFonts::ForSize(int fontSize) const
{
    std::size_t best = 0;
    int bestDistance = sizes_[0] > fontSize ? sizes_[0] - fontSize : fontSize - sizes_[0];
    for (std::size_t i = 1; i < kSizeCount; ++i) {
        const int distance = sizes_[i] > fontSize ? sizes_[i] - fontSize : fontSize - sizes_[i];
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return fonts_[best];
}

UiCanvas::UiCanvas(Rectangle bounds, const UiTheme& theme, const UiFonts& fonts, float scrollOffset)
    : bounds_(bounds),
      theme_(theme),
      fonts_(fonts),
      scrollOffset_(scrollOffset)
{
    if (bounds_.width > 0.0f && bounds_.height > 0.0f) {
        BeginScissorMode(static_cast<int>(bounds_.x),
                         static_cast<int>(bounds_.y),
                         static_cast<int>(bounds_.width),
                         static_cast<int>(bounds_.height));
        scissorActive_ = true;
    }
}

UiCanvas::~UiCanvas()
{
    if (scissorActive_) {
        EndScissorMode();
    }
}

float UiCanvas::ScreenY() const
{
    return bounds_.y + cursorY_ - scrollOffset_;
}

bool UiCanvas::IsVisible(float height) const
{
    const float y = ScreenY();
    return y + height > bounds_.y && y < bounds_.y + bounds_.height;
}

void UiCanvas::Advance(float height)
{
    cursorY_ += height;
}

void UiCanvas::DrawTextAt(const char* text, int fontSize, Color color, float x, float y) const
{
    DrawTextEx(fonts_.ForSize(fontSize),
               text,
               {x, y},
               static_cast<float>(fontSize),
               0.0f,
               color);
}

float UiCanvas::MeasureTextAt(const char* text, int fontSize) const
{
    return MeasureTextEx(fonts_.ForSize(fontSize), text, static_cast<float>(fontSize), 0.0f).x;
}

void UiCanvas::Heading(const char* text)
{
    const float height = static_cast<float>(theme_.titleFontSize) + 10.0f;
    if (IsVisible(height)) {
        DrawTextAt(text,
                   theme_.titleFontSize,
                   theme_.headerText,
                   bounds_.x + theme_.indent,
                   ScreenY());
    }
    Advance(height);
}

void UiCanvas::Section(const char* text)
{
    Spacer(6.0f);
    const float height = static_cast<float>(theme_.sectionFontSize) + 10.0f;
    if (IsVisible(height)) {
        const float y = ScreenY();
        DrawTextAt(text,
                   theme_.sectionFontSize,
                   theme_.accent,
                   bounds_.x + theme_.indent,
                   y);
        DrawRectangle(static_cast<int>(bounds_.x + theme_.indent),
                      static_cast<int>(y + static_cast<float>(theme_.sectionFontSize) + 2.0f),
                      static_cast<int>(bounds_.width - theme_.indent * 2.0f),
                      1,
                      Fade(theme_.accent, 0.35f));
    }
    Advance(height);
}

void UiCanvas::Divider()
{
    constexpr float height = 14.0f;
    if (IsVisible(height)) {
        DrawRectangle(static_cast<int>(bounds_.x + theme_.indent),
                      static_cast<int>(ScreenY() + 6.0f),
                      static_cast<int>(bounds_.width - theme_.indent * 2.0f),
                      1,
                      Fade(theme_.panelBorder, 0.6f));
    }
    Advance(height);
}

void UiCanvas::Spacer(float height)
{
    Advance(height);
}

void UiCanvas::Text(const char* text)
{
    const float height = static_cast<float>(theme_.bodyFontSize) + 4.0f;
    if (IsVisible(height)) {
        DrawTextAt(text,
                   theme_.bodyFontSize,
                   theme_.bodyText,
                   bounds_.x + theme_.indent,
                   ScreenY());
    }
    Advance(height);
}

void UiCanvas::MutedText(const char* text)
{
    const float height = static_cast<float>(theme_.smallFontSize) + 4.0f;
    if (IsVisible(height)) {
        DrawTextAt(text,
                   theme_.smallFontSize,
                   theme_.mutedText,
                   bounds_.x + theme_.indent,
                   ScreenY());
    }
    Advance(height);
}

void UiCanvas::WrappedText(const char* text)
{
    WrappedText(text, theme_.bodyFontSize, theme_.bodyText);
}

void UiCanvas::WrappedText(const char* text, int fontSize, Color color)
{
    if (text == nullptr || text[0] == '\0') {
        return;
    }

    const float maxWidth = bounds_.width - theme_.indent * 2.0f;
    const float lineHeight = static_cast<float>(fontSize) + 6.0f;
    const float startY = ScreenY();

    const char* cursor = text;
    int lineIndex = 0;
    char candidate[256];
    char line[256];

    while (*cursor != '\0') {
        while (*cursor == ' ') {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }

        std::size_t take = 0;
        std::size_t lastBreak = 0;
        while (cursor[take] != '\0' && take + 1 < sizeof(candidate)) {
            candidate[take] = cursor[take];
            candidate[take + 1] = '\0';
            if (cursor[take] == ' ') {
                lastBreak = take;
            }
            if (MeasureTextAt(candidate, fontSize) > maxWidth && take > 0) {
                break;
            }
            ++take;
        }

        std::size_t lineLength = take;
        if (cursor[take] != '\0' && lastBreak > 0) {
            lineLength = lastBreak;
        }
        if (lineLength == 0) {
            lineLength = take > 0 ? take : 1;
        }
        if (lineLength >= sizeof(line)) {
            lineLength = sizeof(line) - 1;
        }

        std::memcpy(line, cursor, lineLength);
        line[lineLength] = '\0';

        const float lineY = startY + static_cast<float>(lineIndex) * lineHeight;
        if (lineY + lineHeight >= bounds_.y && lineY <= bounds_.y + bounds_.height) {
            DrawTextAt(line,
                       fontSize,
                       color,
                       bounds_.x + theme_.indent,
                       lineY);
        }

        ++lineIndex;
        cursor += lineLength;
    }

    Advance(static_cast<float>(lineIndex) * lineHeight);
}

void UiCanvas::Row(const char* label, const char* value)
{
    Row(label, value, theme_.bodyText);
}

void UiCanvas::Row(const char* label, const char* value, Color valueColor)
{
    const float height = theme_.rowHeight;
    if (IsVisible(height)) {
        const float rawLabelWidth = bounds_.width * 0.44f;
        const float labelWidth = rawLabelWidth > 240.0f ? 240.0f : rawLabelWidth;
        const float y = ScreenY();
        DrawTextAt(label,
                   theme_.bodyFontSize,
                   theme_.mutedText,
                   bounds_.x + theme_.indent,
                   y + 3.0f);
        DrawTextAt(value,
                   theme_.bodyFontSize,
                   valueColor,
                   bounds_.x + theme_.indent + labelWidth,
                   y + 3.0f);
    }
    Advance(height);
}

void UiCanvas::ProgressBar(const char* label, float value, float maximum, Color fill)
{
    const float height = static_cast<float>(theme_.bodyFontSize) + 20.0f;
    if (IsVisible(height)) {
        const float y = ScreenY();
        const float barWidth = bounds_.width - theme_.indent * 2.0f;
        const char* valueText = TextFormat("%.0f / %.0f", value, maximum);
        const float valueWidth = MeasureTextAt(valueText, theme_.smallFontSize);

        DrawTextAt(label,
                   theme_.bodyFontSize,
                   theme_.bodyText,
                   bounds_.x + theme_.indent,
                   y);
        DrawTextAt(valueText,
                   theme_.smallFontSize,
                   theme_.mutedText,
                   bounds_.x + bounds_.width - theme_.indent - valueWidth,
                   y + 1.0f);

        float fraction = maximum > 0.0f ? value / maximum : 0.0f;
        if (fraction < 0.0f) {
            fraction = 0.0f;
        } else if (fraction > 1.0f) {
            fraction = 1.0f;
        }

        const int barY = static_cast<int>(y + static_cast<float>(theme_.bodyFontSize) + 4.0f);
        DrawRectangle(static_cast<int>(bounds_.x + theme_.indent),
                      barY,
                      static_cast<int>(barWidth),
                      7,
                      Fade(theme_.panelBorder, 0.5f));
        DrawRectangle(static_cast<int>(bounds_.x + theme_.indent),
                      barY,
                      static_cast<int>(barWidth * fraction),
                      7,
                      fill);
    }
    Advance(height);
}

void UiCanvas::ListItem(const char* title, const char* detail)
{
    const float titleHeight = static_cast<float>(theme_.bodyFontSize) + 4.0f;
    if (IsVisible(titleHeight)) {
        DrawTextAt(title,
                   theme_.bodyFontSize,
                   theme_.headerText,
                   bounds_.x + theme_.indent,
                   ScreenY());
    }
    Advance(titleHeight);

    if (detail != nullptr && detail[0] != '\0') {
        WrappedText(detail, theme_.smallFontSize, theme_.mutedText);
    }
    Spacer(6.0f);
}

float UiCanvas::MeasureText(const char* text, int fontSize) const
{
    return MeasureTextAt(text, fontSize);
}
