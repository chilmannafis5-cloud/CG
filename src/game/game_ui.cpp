#include "game/game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace re {
namespace {

using namespace pal;

// ---- extra pigments --------------------------------------------------------
const Color EssenceFill = rgba(122, 198, 190, 255);
const Color LifeFill = rgba(198, 76, 56, 255);

// ---- text helpers ------------------------------------------------------------
float keyCapWidth(const Font& font, const std::string& key, float size) {
    const float tw = MeasureTextEx(font, key.c_str(), size - 2.5f, 0.4f).x;
    return std::max(size + 12.0f, tw + 16.0f);
}

}  // namespace

// ---- fonts / text ------------------------------------------------------------

void Game::loadFonts() {
    if (fontsLoaded_) return;

    // Explicit glyph set: ASCII + Latin-1 (accented world names) + the
    // punctuation the UI actually uses (middle dot, dashes, curly quotes,
    // bullet, ellipsis). Loading the default set drops U+00B7, which showed up
    // as "?" in the HUD.
    static int codepoints[256];
    static int codepointCount = 0;
    if (codepointCount == 0) {
        for (int cp = 32; cp <= 126; ++cp) codepoints[codepointCount++] = cp;
        for (int cp = 0xA0; cp <= 0xFF; ++cp) {
            if (cp == 0xAD) continue;  // soft hyphen: formatting char, never drawn
            codepoints[codepointCount++] = cp;
        }
        for (int cp : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026}) {
            codepoints[codepointCount++] = cp;
        }
    }

    auto load = [](const char* path, int size) -> Font {
        if (FileExists(path)) {
            Font f = LoadFontEx(path, size, codepoints, codepointCount);
            if (f.texture.id != 0 && f.glyphCount > 0) {
                // Mipmaps + trilinear filtering keep downscaled text legible;
                // without them every small label turns to mush.
                GenTextureMipmaps(&f.texture);
                SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
                return f;
            }
        }
        return GetFontDefault();
    };
    fontDisplay_ = load("assets/fonts/Cinzel.ttf", 72);
    fontBody_ = load("assets/fonts/Spectral-Regular.ttf", 40);
    fontSemi_ = load("assets/fonts/Spectral-SemiBold.ttf", 40);
    fontItalic_ = load("assets/fonts/Spectral-Italic.ttf", 40);
    fontsLoaded_ = true;
}

void Game::unloadFonts() {
    if (!fontsLoaded_) return;
    const Font def = GetFontDefault();
    auto unload = [&def](Font& f) {
        if (f.texture.id != 0 && f.texture.id != def.texture.id) UnloadFont(f);
        f = Font{};
    };
    unload(fontDisplay_);
    unload(fontBody_);
    unload(fontSemi_);
    unload(fontItalic_);
    fontsLoaded_ = false;
}

float Game::textWidth(const Font& font, const std::string& text, float size, float spacing) const {
    return MeasureTextEx(font, text.c_str(), size, spacing).x;
}

void Game::drawText(const Font& font, const std::string& text, float x, float y, float size, Color col,
                    float spacing) const {
    if (text.empty()) return;
    DrawTextEx(font, text.c_str(), Vector2{std::round(x), std::round(y)}, size, spacing, col);
}

void Game::drawTextCentered(const Font& font, const std::string& text, float cx, float y, float size,
                            Color col, float spacing) const {
    const float tw = textWidth(font, text, size, spacing);
    drawText(font, text, cx - tw * 0.5f, y, size, col, spacing);
}

void Game::drawTextRight(const Font& font, const std::string& text, float rx, float y, float size,
                         Color col, float spacing) const {
    const float tw = textWidth(font, text, size, spacing);
    drawText(font, text, rx - tw, y, size, col, spacing);
}

void Game::drawPanel(float x, float y, float w, float h, Color fill, Color edge, float edgeAlpha) const {
    DrawRectangleRounded(Rectangle{x - 5.0f, y - 3.0f, w + 10.0f, h + 14.0f}, 0.10f, 8, fade(Ink, 0.30f));
    DrawRectangleRounded(Rectangle{x, y, w, h}, 0.09f, 8, fill);
    DrawRectangleRoundedLinesEx(Rectangle{x, y, w, h}, 0.09f, 8, 1.25f, fade(edge, edgeAlpha));
    // small cinnabar corner seal + top hairline, the recurring Manim-ish accent
    DrawRectangleRounded(Rectangle{x + 12.0f, y + 4.0f, std::max(0.0f, w - 24.0f), 1.5f}, 1.0f, 4,
                         fade(edge, 0.30f * edgeAlpha + 0.10f));
}

void Game::drawBar(float x, float y, float w, float h, float value, float maxValue, Color fill,
                   Color back) const {
    DrawRectangleRounded(Rectangle{x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f}, 0.8f, 6, fade(Ink, 0.85f));
    DrawRectangleRounded(Rectangle{x, y, w, h}, 0.7f, 6, back);
    const float frac = clamp01(maxValue > 0.0f ? value / maxValue : 0.0f);
    if (frac > 0.004f) {
        const float fw = std::max(h * 0.9f, w * frac);
        const float clamped = std::min(fw, w);
        DrawRectangleRounded(Rectangle{x, y, clamped, h}, 0.7f, 6, fill);
        if (clamped > h * 1.4f) {
            DrawRectangleRounded(Rectangle{x + 3.0f, y + 1.2f, clamped - 6.0f, std::max(1.5f, h * 0.34f)},
                                 0.9f, 6, fade(Color{255, 255, 255, 255}, 0.20f));
        }
    }
    // tick marks every quarter
    for (int i = 1; i < 4; ++i) {
        const float tx = x + w * static_cast<float>(i) / 4.0f;
        DrawRectangle(static_cast<int>(tx), static_cast<int>(y + 1.0f), 1, std::max(2, static_cast<int>(h - 2.0f)),
                      fade(Ink, 0.30f));
    }
}

void Game::drawKeyCap(float x, float y, const std::string& key, const std::string& label, float size) const {
    const float h = size + 9.0f;
    const float kw = keyCapWidth(fontSemi_, key, size);
    DrawRectangleRounded(Rectangle{x, y + 1.5f, kw, h}, 0.30f, 6, fade(Ink, 0.55f));
    DrawRectangleRounded(Rectangle{x, y, kw, h}, 0.30f, 6, rgba(36, 45, 46, 245));
    DrawRectangleRoundedLinesEx(Rectangle{x, y, kw, h}, 0.30f, 6, 1.0f, fade(PanelEdge, 0.62f));
    drawTextCentered(fontSemi_, key, x + kw * 0.5f, y + (h - size * 1.26f) * 0.5f + 0.5f, size - 2.5f,
                     Parchment, 0.5f);
    if (!label.empty()) {
        const float ls = size * 0.92f;
        drawText(fontBody_, label, x + kw + 7.0f, y + (h - ls * 1.24f) * 0.5f, ls, PaperDim, 0.3f);
    }
}

// ============================================================================
// UI helpers (screen space; only called after Painter::end)
// ============================================================================

namespace {

float localTextW(const Font& f, const std::string& t, float size, float spacing) {
    return MeasureTextEx(f, t.c_str(), size, spacing).x;
}

void localText(const Font& f, const std::string& t, float x, float y, float size, Color c, float spacing = 0.5f) {
    if (t.empty()) return;
    DrawTextEx(f, t.c_str(), Vector2{std::round(x), std::round(y)}, size, spacing, c);
}

void localTextCentered(const Font& f, const std::string& t, float cx, float y, float size, Color c,
                       float spacing = 0.5f) {
    localText(f, t, cx - localTextW(f, t, size, spacing) * 0.5f, y, size, c, spacing);
}

void localTextRight(const Font& f, const std::string& t, float rx, float y, float size, Color c,
                    float spacing = 0.5f) {
    localText(f, t, rx - localTextW(f, t, size, spacing), y, size, c, spacing);
}

std::string formatClock(double seconds) {
    const int total = static_cast<int>(std::max(0.0, seconds));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", total / 60, total % 60);
    return std::string(buf);
}

void drawDiamond(float cx, float cy, float r, Color fill, Color inner) {
    DrawPoly(Vector2{cx, cy}, 4, r, 0.0f, fill);
    if (inner.a > 0) DrawPoly(Vector2{cx, cy}, 4, r * 0.52f, 0.0f, inner);
}

void drawSeal(const Font& display, float cx, float cy, float r, Color outer, Color inner, float pulse = 0.0f) {
    if (pulse > 0.0f) {
        DrawPoly(Vector2{cx, cy}, 4, r * (1.35f + 0.35f * pulse), 0.0f, fade(outer, 0.16f * (1.0f - 0.5f * pulse)));
    }
    DrawPoly(Vector2{cx, cy}, 4, r, 0.0f, outer);
    DrawPoly(Vector2{cx, cy}, 4, r * 0.70f, 0.0f, fade(Ink, 0.88f));
    DrawPoly(Vector2{cx, cy}, 4, r * 0.34f, 0.0f, inner);
    (void)display;
}

// Filled or outlined primary/secondary action button with a right-aligned key hint.
void drawButton(const Font& display, const Font& semi, const UiRect& r, const std::string& label,
                const std::string& key, bool primary, bool hovered, float s) {
    const float lift = hovered ? -1.5f * s : 0.0f;
    const Rectangle body{r.x, r.y + lift, r.w, r.h};
    DrawRectangleRounded(Rectangle{r.x - 2.0f * s, r.y + lift + 3.0f * s, r.w + 4.0f * s, r.h + 3.0f * s},
                         0.36f, 8, fade(Ink, 0.42f));
    Color fill;
    Color edge;
    Color textCol;
    Color keyCol;
    Color pillFill;
    if (primary) {
        fill = hovered ? mixColor(Gold, GoldBright, 0.62f) : mixColor(Gold, GoldBright, 0.22f);
        edge = mixColor(GoldBright, MoonWhite, hovered ? 0.45f : 0.15f);
        textCol = Ink;
        keyCol = mixColor(Ink, rgba(74, 55, 28, 255), 0.35f);
        pillFill = fade(MoonWhite, hovered ? 0.34f : 0.22f);
    } else {
        fill = hovered ? rgba(48, 62, 62, 248) : rgba(31, 43, 44, 238);
        edge = fade(PanelEdge, hovered ? 0.95f : 0.62f);
        textCol = Parchment;
        keyCol = PaperDim;
        pillFill = fade(Ink, 0.52f);
    }
    DrawRectangleRounded(body, 0.36f, 8, fill);
    DrawRectangleRoundedLinesEx(body, 0.36f, 8, 1.3f * s, edge);

    const float size = 17.5f * s;
    const float kw = std::max(30.0f * s, localTextW(semi, key, 12.0f * s, 0.6f) + 18.0f * s);
    const float kwk = 21.0f * s;
    // key pill
    const float px = r.x + r.w - kw - 13.0f * s;
    const float py = r.y + lift + (r.h - kwk) * 0.5f;
    DrawRectangleRounded(Rectangle{px, py, kw, kwk}, 0.42f, 6, pillFill);
    DrawRectangleRoundedLinesEx(Rectangle{px, py, kw, kwk}, 0.42f, 6, 1.0f * s, fade(edge, 0.50f));
    localTextCentered(semi, key, px + kw * 0.5f, py + (kwk - 12.0f * s * 1.26f) * 0.5f + 0.5f * s, 12.0f * s,
                      keyCol, 0.6f);

    // label, nudged left of the key pill so both sit balanced
    const float labelCx = r.x + (r.w - kw - 8.0f * s) * 0.5f;
    localTextCentered(display, label, labelCx, r.y + lift + (r.h - size * 1.20f) * 0.5f, size, textCol, 1.3f * s);
}

}  // namespace

void Game::renderMinimap() {
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float s = uiScale(w, h);
    const float size = 178.0f * s;
    const float x = w - (24.0f + 178.0f) * s;
    const float y = h - (24.0f + 178.0f) * s;

    drawPanel(x, y, size, size, fade(Panel, 0.90f), PanelEdge, 0.52f);
    localText(fontDisplay_, "QING MAO MOUNTAIN", x + 12.0f * s, y + 9.0f * s, 11.6f * s, Gold, 1.5f * s);
    localTextRight(fontSemi_, "N", x + size - 12.0f * s, y + 8.0f * s, 11.0f * s, PaperDim, 0.5f * s);

    const float mx = x + 9.0f * s;
    const float my = y + 29.0f * s;
    const float mw = size - 18.0f * s;
    const float mh = size - 38.0f * s;
    const Rectangle region{mx, my, mw, mh};
    DrawRectangleRec(region, fade(Ink, 0.62f));
    DrawRectangleLinesEx(region, 1.0f, fade(PanelEdge, 0.42f));

    const float range = 48.0f;
    const float pad = 7.0f * s;
    const float ppu = (mw * 0.5f - pad) / range;
    const Vector2 ctr{mx + mw * 0.5f, my + mh * 0.5f};
    auto rawPt = [&](double wx, double wz) -> Vector2 {
        return {ctr.x + static_cast<float>((wx - player_.pos.x) * ppu),
                ctr.y + static_cast<float>((wz - player_.pos.z) * ppu)};
    };
    auto inside = [&](Vector2 p, float margin) {
        return p.x >= mx + margin && p.x <= mx + mw - margin && p.y >= my + margin && p.y <= my + mh - margin;
    };
    auto clampPt = [&](Vector2 p) -> Vector2 {
        p.x = std::clamp(p.x, mx + pad, mx + mw - pad);
        p.y = std::clamp(p.y, my + pad, my + mh - pad);
        return p;
    };

    // faint grid + village circle for orientation
    for (int i = 1; i < 4; ++i) {
        const float gx = mx + mw * static_cast<float>(i) / 4.0f;
        const float gy = my + mh * static_cast<float>(i) / 4.0f;
        DrawLineEx(Vector2{gx, my}, Vector2{gx, my + mh}, 1.0f, fade(PanelEdge, 0.08f));
        DrawLineEx(Vector2{mx, gy}, Vector2{mx + mw, gy}, 1.0f, fade(PanelEdge, 0.08f));
    }
    const Vector2 village = rawPt(0.0, 0.0);
    const float vrx = VILLAGE_HALF_X * ppu;
    const float vrz = VILLAGE_HALF_Z * ppu;
    {
        // The compound outline, clipped to the minimap panel.
        const float x0 = std::max(village.x - vrx, mx), y0 = std::max(village.y - vrz, my);
        const float x1 = std::min(village.x + vrx, mx + mw), y1 = std::min(village.y + vrz, my + mh);
        if (x1 > x0 && y1 > y0) {
            DrawRectangleLinesEx(Rectangle{x0, y0, x1 - x0, y1 - y0}, 1.0f, fade(Gold, 0.20f));
        }
    }
    DrawCircleV(village, 2.2f * s, fade(Parchment, 0.30f));

    // spirit gu altar (always shown, clamped to the rim when far away)
    {
        const Vector2 raw = rawPt(ALTAR_X, ALTAR_Z);
        const bool in = inside(raw, 2.0f);
        const Vector2 q = clampPt(raw);
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(uiTime_) * 3.2f);
        const bool ready = stones_ >= 5;
        const Color ac = ready ? mixColor(GoldBright, MoonWhite, 0.25f + 0.3f * pulse) : Gold;
        if (ready) {
            DrawCircleLinesV(q, (7.0f + 3.0f * pulse) * s, fade(GoldBright, 0.55f));
        }
        drawDiamond(q.x, q.y, (ready ? 6.2f : 5.2f) * s, ac, ready ? fade(Ink, 0.9f) : fade(Ink, 0.75f));
        if (in) localTextCentered(fontSemi_, "ALTAR", q.x, q.y + 8.0f * s, 9.0f * s, fade(GoldBright, ready ? 0.95f : 0.7f), 0.8f * s);
    }

    // stones
    for (const Pickup& pk : pickups_) {
        if (pk.collected) continue;
        const Vector2 q = rawPt(pk.pos.x, pk.pos.z);
        if (!inside(q, 5.0f)) continue;
        DrawCircleV(q, (pk.dropped ? 2.2f : 3.0f) * s, GoldBright);
        DrawCircleV(q, 1.1f * s, fade(MoonWhite, 0.9f));
    }

    // enemies
    for (const Enemy& e : enemies_) {
        if (!e.alive) continue;
        const Vector2 q = rawPt(e.pos.x, e.pos.z);
        if (!inside(q, 5.0f)) continue;
        const bool hot = e.state == EnemyState::Windup || e.state == EnemyState::Strike;
        DrawCircleV(q, (hot ? 3.6f : 2.7f) * s, hot ? mixColor(Cinnabar, GoldBright, 0.3f) : Cinnabar);
        if (hot) DrawCircleLinesV(q, 5.0f * s, fade(Cinnabar, 0.7f));
    }

    // player arrow at map center
    {
        const V2 f = fromAngle(player_.facing);
        const V2 dir{f.x, f.y};  // map: X right, Z down
        const V2 side{-dir.y, dir.x};
        const Vector2 tip{ctr.x + dir.x * 7.2f * s, ctr.y + dir.y * 7.2f * s};
        const Vector2 l{ctr.x - dir.x * 3.8f * s + side.x * 4.2f * s, ctr.y - dir.y * 3.8f * s + side.y * 4.2f * s};
        const Vector2 rr{ctr.x - dir.x * 3.8f * s - side.x * 4.2f * s, ctr.y - dir.y * 3.8f * s - side.y * 4.2f * s};
        DrawCircleV(ctr, 1.8f * s, fade(Moon, 0.35f));
        DrawTriangle(tip, l, rr, MoonWhite);
        DrawTriangle(tip, rr, l, MoonWhite);
    }
}

void Game::renderAltarMarker() {
    if (state_ != ScreenState::Playing || stones_ < 5 || helpVisible_) return;
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float s = uiScale(w, h);
    const float t = static_cast<float>(uiTime_);
    const V2 raw = worldToScreen({ALTAR_X, ALTAR_Z}, 1.6);
    const float left = 74.0f * s, right = w - 74.0f * s;
    const float top = 124.0f * s, bottom = h - 140.0f * s;
    if (raw.x > left + 40.0f * s && raw.x < right - 40.0f * s && raw.y > top && raw.y < bottom) return;

    V2 p{std::clamp(raw.x, left, right), std::clamp(raw.y, top, bottom)};
    V2 dir = normalized(raw - p, {0.0f, -1.0f});
    const float pulse = 0.5f + 0.5f * std::sin(t * 3.4f);
    // pulsing halo + directional wedge
    DrawCircleV(Vector2{p.x, p.y}, (24.0f + 5.0f * pulse) * s, fade(GoldBright, 0.10f + 0.06f * pulse));
    DrawCircleLinesV(Vector2{p.x, p.y}, (19.0f + 3.5f * pulse) * s, fade(GoldBright, 0.42f + 0.22f * pulse));
    const V2 nrm{-dir.y, dir.x};
    const V2 tip = p + dir * 37.0f * s;
    const V2 b0 = p + dir * 21.0f * s + nrm * 9.0f * s;
    const V2 b1 = p + dir * 21.0f * s - nrm * 9.0f * s;
    DrawTriangle(Vector2{tip.x, tip.y}, Vector2{b0.x, b0.y}, Vector2{b1.x, b1.y}, GoldBright);
    DrawTriangle(Vector2{tip.x, tip.y}, Vector2{b1.x, b1.y}, Vector2{b0.x, b0.y}, GoldBright);
    drawSeal(fontDisplay_, p.x, p.y, 12.5f * s, GoldBright, MoonWhite, pulse);

    const float dist = ddist(player_.pos, D2{ALTAR_X, ALTAR_Z});
    char buf[64];
    std::snprintf(buf, sizeof(buf), "SPIRIT GU ALTAR  ·  %dm", static_cast<int>(std::round(dist)));
    const float tw = localTextW(fontDisplay_, buf, 13.5f * s, 1.6f * s);
    const float ly = p.y + 30.0f * s;
    DrawRectangleRounded(Rectangle{p.x - tw * 0.5f - 11.0f * s, ly - 3.0f * s, tw + 22.0f * s, 23.0f * s},
                         0.5f, 6, fade(Ink, 0.78f));
    localTextCentered(fontDisplay_, buf, p.x, ly, 13.5f * s, GoldBright, 1.6f * s);
}

// ============================================================================
// In-game HUD
// ============================================================================

void Game::renderHud() {
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float s = uiScale(w, h);
    const float MX = 24.0f * s;
    const float MY = 18.0f * s;
    const Player& pl = player_;

    // --- hurt vignette (gradient strips, no post-processing) -----------------
    if (pl.hurtFlash > 0.015f) {
        const float a = clamp01(pl.hurtFlash) * 0.42f;
        const int bw = static_cast<int>(w * 0.17f);
        const int bh = static_cast<int>(h * 0.20f);
        const Color c0 = fade(Cinnabar, a);
        const Color c1 = fade(Cinnabar, 0.0f);
        DrawRectangleGradientV(0, 0, static_cast<int>(w), bh, c0, c1);
        DrawRectangleGradientV(0, static_cast<int>(h) - bh, static_cast<int>(w), bh, c1, c0);
        DrawRectangleGradientH(0, 0, bw, static_cast<int>(h), c0, c1);
        DrawRectangleGradientH(static_cast<int>(w) - bw, 0, bw, static_cast<int>(h), c1, c0);
    }

    // --- villager speech bubbles (world-anchored, UI text) -------------------
    for (const Villager& v : villagers_) {
        if (v.speechT <= 0.0f || v.speech.empty() || v.inside) continue;
        const V2 hp = worldToScreen(v.pos, 2.05);
        const float alpha = clamp01(v.speechT / 0.35f);
        float size = 12.5f * s;
        float tw = textWidth(fontBody_, v.speech, size, 0.2f * s);
        const float maxW = 250.0f * s;
        if (tw > maxW) {
            size *= maxW / tw;
            tw = maxW;
        }
        const float pad = 9.0f * s;
        const float bx = std::clamp(hp.x - tw * 0.5f, 8.0f * s, w - tw - 8.0f * s - pad * 2.0f) + pad;
        const float by = hp.y - 18.0f * s;
        const Rectangle box{bx - pad, by - pad * 0.55f, tw + pad * 2.0f, size + pad * 1.25f};
        DrawRectangleRounded(box, 0.55f, 8, fade(rgba(18, 25, 26, 248), alpha));
        DrawRectangleRoundedLinesEx(box, 0.55f, 8, 1.0f, fade(PanelEdge, 0.5f * alpha));
        DrawTriangle(Vector2{hp.x - 5.0f * s, by + size + pad * 0.6f},
                     Vector2{hp.x + 5.0f * s, by + size + pad * 0.6f},
                     Vector2{hp.x, by + size + pad * 1.5f}, fade(rgba(18, 25, 26, 248), alpha));
        drawText(fontBody_, v.speech, bx, by, size, fade(Parchment, alpha), 0.2f * s);
    }

    // --- top-left: Fang Yuan status ------------------------------------------
    {
        const float px = MX, py = MY, pw = 322.0f * s, ph = 176.0f * s;
        drawPanel(px, py, pw, ph, fade(Panel, 0.93f), PanelEdge, 0.55f);
        DrawRectangleRounded(Rectangle{px + 16.0f * s, py + 15.0f * s, 4.0f * s, 22.0f * s}, 1.0f, 4, Cinnabar);
        drawText(fontDisplay_, "FANG YUAN", px + 28.0f * s, py + 12.0f * s, 22.0f * s, Parchment, 1.5f * s);
        drawTextRight(fontBody_, "GU YUE CLAN", px + pw - 15.0f * s, py + 19.0f * s, 12.0f * s, Gold, 1.5f * s);
        DrawRectangle(static_cast<int>(px + 16.0f * s), static_cast<int>(py + 45.0f * s),
                      static_cast<int>(pw - 32.0f * s), 1, fade(PanelEdge, 0.34f));

        const float bx = px + 16.0f * s;
        const float bw = pw - 32.0f * s;
        const float labelSize = 12.2f * s;
        const float valueSize = 13.0f * s;

        // Vitality
        const float y1 = py + 55.0f * s;
        drawText(fontSemi_, "VITALITY", bx, y1, labelSize, PaperDim, 1.3f * s);
        drawTextRight(fontSemi_, std::to_string(static_cast<int>(std::ceil(std::max(0.0f, pl.hp)))) + " / 100",
                      bx + bw, y1 - 0.5f * s, valueSize, Parchment, 0.5f * s);
        const bool lowHp = pl.hp <= 30.0f;
        Color hpCol = lowHp ? mixColor(LifeFill, mixColor(Cinnabar, MoonWhite, 0.25f), 0.35f + 0.35f * std::sin(static_cast<float>(uiTime_) * 8.0f))
                            : LifeFill;
        drawBar(bx, y1 + 18.0f * s, bw, 10.0f * s, pl.hp, pl.maxHp, hpCol, rgba(46, 30, 28, 255));

        // Primeval essence
        const float y2 = py + 93.0f * s;
        drawText(fontSemi_, "PRIMEVAL ESSENCE", bx, y2, labelSize, PaperDim, 1.3f * s);
        drawTextRight(fontSemi_, std::to_string(static_cast<int>(std::floor(std::max(0.0f, pl.essence)))) + " / 100",
                      bx + bw, y2 - 0.5f * s, valueSize, Parchment, 0.5f * s);
        drawBar(bx, y2 + 18.0f * s, bw, 10.0f * s, pl.essence, pl.maxEssence, EssenceFill, rgba(28, 42, 44, 255));

        // Stamina
        const float y3 = py + 131.0f * s;
        drawText(fontSemi_, "STAMINA", bx, y3, labelSize, PaperDim, 1.3f * s);
        drawTextRight(fontSemi_, std::to_string(static_cast<int>(std::floor(std::max(0.0f, pl.stamina)))) + " / 100",
                      bx + bw, y3 - 0.5f * s, valueSize, Parchment, 0.5f * s);
        drawBar(bx, y3 + 18.0f * s, bw, 8.0f * s, pl.stamina, pl.maxStamina, mixColor(Gold, Parchment, 0.25f),
                rgba(42, 36, 26, 255));
    }

    // --- top-center: objective + stone pips ----------------------------------
    {
        const bool ready = stones_ >= 5;
        const float ow = 452.0f * s, oh = 72.0f * s;
        const float ox = w * 0.5f - ow * 0.5f, oy = MY;
        drawPanel(ox, oy, ow, oh, fade(Panel, 0.91f), ready ? GoldBright : PanelEdge, ready ? 0.78f : 0.50f);
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(uiTime_) * 3.4f);
        drawTextCentered(fontDisplay_, ready ? "OFFERING READY" : "REFINE THE APERTURE", w * 0.5f, oy + 10.0f * s,
                         16.5f * s, ready ? mixColor(GoldBright, MoonWhite, 0.30f * pulse) : Gold, 2.3f * s);

        const std::string label = "Primeval Stones  " + std::to_string(stones_) + " / 5";
        const float labSize = 14.2f * s;
        const float labW = textWidth(fontSemi_, label, labSize, 0.5f * s);
        const float pipGap = 22.0f * s;
        const float groupW = pipGap * 5.0f + 12.0f * s + labW;
        float gx = w * 0.5f - groupW * 0.5f;
        const float pipY = oy + 48.0f * s;
        for (int i = 0; i < 5; ++i) {
            const float cx = gx + pipGap * (static_cast<float>(i) + 0.5f);
            const bool filled = i < stones_;
            if (filled) {
                const float r = (7.6f + (ready ? 0.9f * pulse : 0.0f)) * s;
                DrawPoly(Vector2{cx, pipY}, 4, r * 1.55f, 0.0f, fade(GoldBright, 0.10f + 0.08f * pulse));
                drawDiamond(cx, pipY, r, mixColor(GoldBright, MoonWhite, ready ? 0.2f + 0.2f * pulse : 0.05f),
                            fade(MoonWhite, 0.92f));
            } else {
                drawDiamond(cx, pipY, 7.2f * s, fade(Gold, 0.62f), rgba(20, 30, 31, 255));
            }
        }
        drawText(fontSemi_, label, gx + pipGap * 5.0f + 12.0f * s, oy + 39.5f * s, labSize,
                 ready ? GoldBright : Parchment, 0.5f * s);
    }

    // --- top-right: camera chip + run clock ----------------------------------
    {
        const float cw = 272.0f * s, ch = 72.0f * s;
        const float cx = w - MX - cw, cy = MY;
        const bool locked = cameraMode_ == CameraMode::Locked;
        drawPanel(cx, cy, cw, ch, fade(Panel, 0.90f), PanelEdge, 0.50f);
        drawText(fontDisplay_, "CAMERA", cx + 16.0f * s, cy + 10.0f * s, 12.6f * s, Gold, 2.0f * s);
        drawDiamond(cx + cw - 22.0f * s, cy + 19.0f * s, 4.2f * s, locked ? Moon : Jade, fade(Ink, 0.0f));
        drawText(fontSemi_, locked ? "Locked  ·  ARPG" : "RTS  ·  Free Pan", cx + 16.0f * s, cy + 31.0f * s,
                 17.0f * s, Parchment, 0.4f * s);
        drawText(fontBody_, std::to_string(kills_) + " slain  ·  " + formatClock(playTime_), cx + 16.0f * s,
                 cy + 52.0f * s, 11.6f * s, PaperDim, 0.4f * s);
        // tiny keycap hint
        const std::string hint = "C / Tab";
        const float hw = textWidth(fontSemi_, hint, 10.5f * s, 0.4f * s) + 12.0f * s;
        const float hx = cx + cw - hw - 14.0f * s, hy = cy + 8.0f * s;
        DrawRectangleRounded(Rectangle{hx, hy, hw, 17.0f * s}, 0.4f, 6, rgba(36, 47, 48, 245));
        DrawRectangleRoundedLinesEx(Rectangle{hx, hy, hw, 17.0f * s}, 0.4f, 6, 1.0f, fade(PanelEdge, 0.55f));
        localTextCentered(fontSemi_, hint, hx + hw * 0.5f, hy + 1.3f * s, 10.5f * s, PaperDim, 0.4f * s);
    }

    // --- top-right: coordinate readout (for precise world authoring) --------
    {
        const float cw = 272.0f * s, ch = 130.0f * s;
        const float cx = w - MX - cw, cy = MY + 78.0f * s;
        drawPanel(cx, cy, cw, ch, fade(Panel, 0.86f), PanelEdge, 0.34f);
        const D2 cursor = cam_.groundAt(mousePos_, 0.0);
        char youBuf[48], aimBuf[48], camBuf[64], clockBuf[64];
        std::snprintf(youBuf, sizeof(youBuf), "%.2f , %.2f", player_.pos.x, player_.pos.z);
        std::snprintf(aimBuf, sizeof(aimBuf), "%.2f , %.2f", cursor.x, cursor.z);
        std::snprintf(camBuf, sizeof(camBuf), "zoom %.2f  ·  yaw %d deg", cam_.zoom,
                      static_cast<int>(std::lround(cam_.yaw * 180.0 / static_cast<double>(PI))));
        const int hh = static_cast<int>(dayClock_);
        const int mm = static_cast<int>((dayClock_ - static_cast<float>(hh)) * 60.0f);
        std::snprintf(clockBuf, sizeof(clockBuf), "Day %d  ·  %02d:%02d %s", dayNumber_, hh, mm,
                      phaseName(phaseAt(dayClock_)));
        drawText(fontSemi_, "YOU", cx + 14.0f * s, cy + 9.0f * s, 10.8f * s, Gold, 0.5f * s);
        drawText(fontSemi_, youBuf, cx + 58.0f * s, cy + 9.0f * s, 10.8f * s, Parchment, 0.3f * s);
        drawText(fontSemi_, "AIM", cx + 14.0f * s, cy + 26.0f * s, 10.8f * s, Gold, 0.5f * s);
        drawText(fontSemi_, aimBuf, cx + 58.0f * s, cy + 26.0f * s, 10.8f * s, Parchment, 0.3f * s);
        drawText(fontBody_, camBuf, cx + 14.0f * s, cy + 46.0f * s, 10.4f * s, Muted, 0.3f * s);
        drawText(fontBody_, clockBuf, cx + 14.0f * s, cy + 66.0f * s, 10.4f * s, PaperDim, 0.3f * s);
        char ledgerBuf[80];
        std::snprintf(ledgerBuf, sizeof(ledgerBuf), "WELL %d  ·  TREASURY %d  ·  GRANARY %d",
                      debugWellStones(), debugTreasuryStones(), debugGranaryGrain());
        drawText(fontBody_, ledgerBuf, cx + 14.0f * s, cy + 86.0f * s, 10.4f * s, Muted, 0.3f * s);
        char socialBuf[80];
        std::snprintf(socialBuf, sizeof(socialBuf), "UNPAID %d  ·  HUNGRY %d%s%s", unpaidGuards_,
                      debugHungryVillagers(), academyHalted_ ? "  ·  HALTED" : "",
                      wolfTide_ ? "  ·  TIDE" : "");
        drawText(fontBody_, socialBuf, cx + 14.0f * s, cy + 106.0f * s, 10.4f * s,
                 (unpaidGuards_ > 0 || academyHalted_ || wolfTide_ || debugHungryVillagers() > 0)
                     ? Cinnabar
                     : Muted,
                 0.3f * s);
    }

    // --- toast ----------------------------------------------------------------
    if (toastT_ < toastDur_ && !toastText_.empty()) {
        const float aIn = clamp01(toastT_ / 0.18f);
        const float aOut = clamp01((toastDur_ - toastT_) / 0.42f);
        const float a = std::min(aIn, aOut);
        const float slide = (1.0f - easeOutCubic(clamp01(toastT_ / 0.26f))) * -7.0f * s;
        float fs = (toastBig_ ? 17.0f : 15.2f) * s;
        float tw = textWidth(fontSemi_, toastText_, fs, 0.4f * s);
        const float maxW = std::min(w - 80.0f * s, 760.0f * s);
        if (tw > maxW) {
            fs *= maxW / tw;
            tw = maxW;
        }
        const float pw = tw + 40.0f * s, ph = 36.0f * s;
        const float px = w * 0.5f - pw * 0.5f;
        const float py = MY + 82.0f * s + slide;
        DrawRectangleRounded(Rectangle{px, py, pw, ph}, 0.5f, 8, fade(Ink, 0.78f * a));
        DrawRectangleRoundedLinesEx(Rectangle{px, py, pw, ph}, 0.5f, 8, 1.0f, fade(toastColor_, 0.34f * a));
        localTextCentered(fontSemi_, toastText_, w * 0.5f, py + (ph - fs * 1.25f) * 0.5f, fs, fade(toastColor_, a), 0.4f * s);
    }

    // --- bottom-left: keycaps -------------------------------------------------
    {
        const float kw = 410.0f * s, kh = 72.0f * s;
        const float kx = MX, ky = h - 30.0f * s - kh;
        drawPanel(kx, ky, kw, kh, fade(Panel, 0.84f), PanelEdge, 0.36f);
        const float ks = 11.4f * s;
        auto rowKey = [&](float& x, float y, const std::string& key, const std::string& label) {
            drawKeyCap(x, y, key, label, ks);
            const float wKey = keyCapWidth(fontSemi_, key, ks);
            const float wLbl = textWidth(fontBody_, label, ks * 0.92f, 0.3f);
            x += wKey + 7.0f * s + wLbl + 15.0f * s;
        };
        float x1 = kx + 14.0f * s;
        const float ry1 = ky + 9.0f * s;
        rowKey(x1, ry1, "LMB", "Slash");
        rowKey(x1, ry1, "Q", "Gu");
        rowKey(x1, ry1, "RMB", "Guard");
        rowKey(x1, ry1, "Shift", "Dodge");
        float x2 = kx + 14.0f * s;
        const float ry2 = ky + 37.0f * s;
        rowKey(x2, ry2, "WASD", "Move");
        rowKey(x2, ry2, "E", "Offer");
        rowKey(x2, ry2, "C", "View");
        rowKey(x2, ry2, "H", "Manual");
        rowKey(x2, ry2, "Esc", "Pause");
    }

    // --- bottom-center: altar prompt -----------------------------------------
    if (state_ == ScreenState::Playing && altarNearby_) {
        const bool ready = stones_ >= 5;
        if (ready) {
            const float ks = 13.0f * s;
            const std::string lbl = "Offer 5 Primeval Stones";
            const float kw = keyCapWidth(fontSemi_, "E", ks);
            const float lw = textWidth(fontSemi_, lbl, 16.5f * s, 0.4f * s);
            const float ph = 46.0f * s;
            const float pw = kw + 12.0f * s + lw + 40.0f * s;
            const float px = w * 0.5f - pw * 0.5f;
            const float py = h - 30.0f * s - ph;
            const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(uiTime_) * 4.0f);
            drawPanel(px, py, pw, ph, rgba(28, 39, 36, 246), mixColor(GoldBright, MoonWhite, 0.25f * pulse), 0.82f);
            const float startX = w * 0.5f - (kw + 12.0f * s + lw) * 0.5f;
            drawKeyCap(startX, py + (ph - (ks + 9.0f * s)) * 0.5f, "E", "", ks);
            drawText(fontSemi_, lbl, startX + kw + 12.0f * s, py + (ph - 16.5f * s * 1.25f) * 0.5f, 16.5f * s,
                     Parchment, 0.4f * s);
        } else {
            const std::string a = "SPIRIT GU ALTAR";
            const std::string b = "Requires 5 Primeval Stones  (" + std::to_string(stones_) + " / 5)";
            const float ph = 58.0f * s;
            const float pw = std::max(textWidth(fontSemi_, b, 14.0f * s, 0.3f * s),
                                      textWidth(fontDisplay_, a, 14.0f * s, 2.2f * s)) + 44.0f * s;
            const float px = w * 0.5f - pw * 0.5f;
            const float py = h - 30.0f * s - ph;
            drawPanel(px, py, pw, ph, fade(Panel, 0.92f), PanelEdge, 0.55f);
            drawTextCentered(fontDisplay_, a, w * 0.5f, py + 8.0f * s, 14.0f * s, Gold, 2.2f * s);
            drawTextCentered(fontSemi_, b, w * 0.5f, py + 29.0f * s, 14.0f * s, PaperDim, 0.3f * s);
        }
    }

    // --- bottom-center: merchant prompt --------------------------------------
    if (state_ == ScreenState::Playing && merchantNearby_ && !altarNearby_) {
        const float ks = 13.0f * s;
        const int price = merchantPrice();
        const std::string lbl = "Spirit draught  ·  " + std::to_string(price) +
                                (price > 1 ? " Primeval Stones" : " Primeval Stone");
        const float kw = keyCapWidth(fontSemi_, "E", ks);
        const float lw = textWidth(fontSemi_, lbl, 16.0f * s, 0.4f * s);
        const float ph = 46.0f * s;
        const float pw = kw + 12.0f * s + lw + 40.0f * s;
        const float px = w * 0.5f - pw * 0.5f;
        const float py = h - 30.0f * s - ph;
        drawPanel(px, py, pw, ph, rgba(24, 38, 34, 246), fade(Jade, 0.9f), 0.82f);
        const float startX = w * 0.5f - (kw + 12.0f * s + lw) * 0.5f;
        drawKeyCap(startX, py + (ph - (ks + 9.0f * s)) * 0.5f, "E", "", ks);
        drawText(fontSemi_, lbl, startX + kw + 12.0f * s, py + (ph - 16.0f * s * 1.25f) * 0.5f, 16.0f * s,
                 Parchment, 0.4f * s);
    }

    // --- bottom-center: clan treasury prompt ---------------------------------
    if (state_ == ScreenState::Playing && pavilionNearby_ && !merchantNearby_ && !altarNearby_) {
        const float ks = 13.0f * s;
        const bool full = treasuryIdx_ >= 0 &&
                          villageBuildings_[static_cast<size_t>(treasuryIdx_)].stock >= TREASURY_STONE_CAP;
        const std::string lbl = full ? "Treasury full" : "Donate a Primeval Stone";
        const float kw = keyCapWidth(fontSemi_, "E", ks);
        const float lw = textWidth(fontSemi_, lbl, 16.0f * s, 0.4f * s);
        const float ph = 46.0f * s;
        const float pw = kw + 12.0f * s + lw + 40.0f * s;
        const float px = w * 0.5f - pw * 0.5f;
        const float py = h - 30.0f * s - ph;
        drawPanel(px, py, pw, ph, rgba(32, 29, 24, 246), fade(GoldBright, 0.85f), 0.82f);
        const float startX = w * 0.5f - (kw + 12.0f * s + lw) * 0.5f;
        drawKeyCap(startX, py + (ph - (ks + 9.0f * s)) * 0.5f, "E", "", ks);
        drawText(fontSemi_, lbl, startX + kw + 12.0f * s, py + (ph - 16.0f * s * 1.25f) * 0.5f, 16.0f * s,
                 Parchment, 0.4f * s);
    }

    renderMinimap();
}

// ============================================================================
// Title overlay
// ============================================================================

void Game::renderTitle() {
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float s = uiScale(w, h);
    const float ox = (w - 1280.0f * s) * 0.5f;
    const float oy = (h - 720.0f * s) * 0.5f;
    auto X = [&](float v) { return ox + v * s; };
    auto Y = [&](float v) { return oy + v * s; };
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(uiTime_) * 2.6f);

    // left ink wash in two segments so all text sits on a calm, readable field
    const int wA = static_cast<int>(std::min(w, X(610.0f)));
    const int wB = static_cast<int>(std::min(w, X(960.0f))) - wA;
    DrawRectangleGradientH(0, 0, wA, static_cast<int>(h), fade(Ink, 0.94f), fade(Ink, 0.82f));
    if (wB > 0) DrawRectangleGradientH(wA, 0, wB, static_cast<int>(h), fade(Ink, 0.82f), fade(Ink, 0.0f));
    DrawRectangleGradientV(0, 0, static_cast<int>(w), static_cast<int>(90.0f * s), fade(Ink, 0.62f), fade(Ink, 0.0f));
    const int bottomFade = static_cast<int>(150.0f * s);
    DrawRectangleGradientV(0, static_cast<int>(h) - bottomFade, static_cast<int>(w), bottomFade, fade(Ink, 0.0f),
                           fade(Ink, 0.74f));

    // eyebrow with cinnabar seal
    drawSeal(fontDisplay_, X(83.0f), Y(136.0f), 8.5f * s, Cinnabar, GoldBright);
    drawText(fontDisplay_, "A VECTOR MANIM ARPG  ·  C++17 + RAYLIB", X(106.0f), Y(126.0f), 13.5f * s, Gold, 2.7f * s);

    // masthead
    const std::string t1 = "REVEREND ";
    const std::string t2 = "ENGINE";
    float titleSize = 72.0f * s;
    float titleW = textWidth(fontDisplay_, "REVEREND ENGINE", titleSize, 1.2f * s);
    if (titleW > 770.0f * s) {
        titleSize *= (770.0f * s) / titleW;
    }
    const float tX = X(92.0f), tY = Y(152.0f);
    drawText(fontDisplay_, "REVEREND ENGINE", tX + 3.0f * s, tY + 4.0f * s, titleSize, fade(Ink, 0.60f), 1.2f * s);
    drawText(fontDisplay_, t1, tX, tY, titleSize, Parchment, 1.2f * s);
    const float t1w = textWidth(fontDisplay_, t1, titleSize, 1.2f * s);
    drawText(fontDisplay_, t2, tX + t1w, tY, titleSize, GoldBright, 1.2f * s);

    DrawRectangle(static_cast<int>(X(92.0f)), static_cast<int>(Y(248.0f)), static_cast<int>(66.0f * s),
                  std::max(2, static_cast<int>(3.0f * s)), Gold);
    DrawRectangle(static_cast<int>(X(164.0f)), static_cast<int>(Y(248.0f)), static_cast<int>(14.0f * s),
                  std::max(2, static_cast<int>(3.0f * s)), Cinnabar);

    drawText(fontItalic_, "Refine the aperture. Climb Qing Mao Mountain.", X(92.0f), Y(262.0f), 23.5f * s,
             fade(Parchment, 0.94f), 0.3f * s);

    const Color paraCol = mixColor(PaperDim, Parchment, 0.30f);
    const float pSize = 17.0f * s;
    const float pStep = 27.0f * s;
    drawText(fontBody_, "Fang Yuan begins with nothing but a quiet mind and a crescent sabre.", X(92.0f), Y(308.0f),
             pSize, paraCol, 0.25f * s);
    drawText(fontBody_, "Gather five Primeval Stones, cut down the beasts that guard them, and", X(92.0f),
             Y(308.0f) + pStep, pSize, paraCol, 0.25f * s);
    drawText(fontBody_, "offer them at the Spirit Gu Altar to refine your aperture.", X(92.0f), Y(308.0f) + pStep * 2.0f,
             pSize, paraCol, 0.25f * s);

    // begin button with a breathing halo
    const UiRect beginRect{X(92.0f), Y(424.0f), 380.0f * s, 56.0f * s};
    {
        const float grow = 2.0f + 2.5f * pulse;
        DrawRectangleRoundedLinesEx(Rectangle{beginRect.x - grow * s, beginRect.y - grow * s + 1.0f * s,
                                              beginRect.w + grow * 2.0f * s, beginRect.h + grow * 2.0f * s},
                                    0.4f, 8, 1.4f * s, fade(GoldBright, 0.26f * (1.0f - 0.55f * pulse)));
        const bool hovered = beginRect.contains(mousePos_);
        drawButton(fontDisplay_, fontSemi_, beginRect, "BEGIN THE CLIMB", "ENTER", true, hovered, s);
        drawTextCentered(fontBody_, "or click anywhere to begin", X(92.0f + 190.0f), Y(490.0f), 13.8f * s, PaperDim,
                         0.3f * s);
    }

    // keycap primer
    {
        const float ks = 12.4f * s;
        auto rowKey = [&](float& x, float y, const std::string& key, const std::string& label) {
            drawKeyCap(x, y, key, label, ks);
            x += keyCapWidth(fontSemi_, key, ks) + 7.0f * s + textWidth(fontBody_, label, ks * 0.92f, 0.3f * s) +
                 17.0f * s;
        };
        float x1 = X(92.0f);
        const float r1 = Y(540.0f);
        rowKey(x1, r1, "WASD", "Move");
        rowKey(x1, r1, "LMB", "Slash");
        rowKey(x1, r1, "Q", "Gu");
        rowKey(x1, r1, "RMB", "Guard");
        rowKey(x1, r1, "Shift", "Dodge");
        float x2 = X(92.0f);
        const float r2 = Y(578.0f);
        rowKey(x2, r2, "C / Tab", "View");
        rowKey(x2, r2, "Z / X", "Turn");
        rowKey(x2, r2, "E", "Offer");
        rowKey(x2, r2, "H / F1", "Manual");
        rowKey(x2, r2, "Esc", "Quit");
    }

    drawText(fontBody_, "Inspired by Reverend Insanity  ·  every shape is drawn procedurally from math", X(92.0f),
             Y(674.0f), 13.0f * s, Muted, 0.3f * s);
}

// ============================================================================
// Field manual (help overlay)
// ============================================================================

void Game::renderHelpOverlay() {
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float s = uiScale(w, h);
    DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(h), fade(Ink, 0.80f));

    const UiRect r = helpPanelRect(w, h);
    const float L = r.x, T = r.y;
    drawPanel(L, T, r.w, r.h, rgba(16, 25, 26, 251), PanelEdge, 0.82f);

    DrawRectangleRounded(Rectangle{L + 36.0f * s, T + 36.0f * s, 4.0f * s, 42.0f * s}, 1.0f, 4, Cinnabar);
    drawText(fontDisplay_, "FIELD MANUAL", L + 52.0f * s, T + 34.0f * s, 31.0f * s, Gold, 2.2f * s);
    drawTextRight(fontSemi_, "H / ESC  to close", L + r.w - 36.0f * s, T + 46.0f * s, 13.4f * s, PaperDim, 0.4f * s);
    DrawRectangle(static_cast<int>(L + 36.0f * s), static_cast<int>(T + 94.0f * s),
                  static_cast<int>(r.w - 72.0f * s), 1, fade(PanelEdge, 0.55f));
    DrawRectangle(static_cast<int>(L + 420.0f * s), static_cast<int>(T + 116.0f * s), 1,
                  static_cast<int>(430.0f * s), fade(PanelEdge, 0.28f));

    // ---- left column: controls ---------------------------------------------
    const float lx = L + 36.0f * s;
    drawText(fontDisplay_, "CONTROLS", lx, T + 112.0f * s, 13.5f * s, Gold, 2.3f * s);
    struct HelpRow {
        const char* key;
        const char* desc;
    };
    static const HelpRow kRows[] = {
        {"W A S D", "Move (screen-relative)"},
        {"MOUSE", "Aim sabre and Gu"},
        {"LMB / J", "Crescent Sabre slash"},
        {"Q", "Moonlight Gu (Locked view)"},
        {"RMB (hold)", "Guard: blocks frontal hits"},
        {"SHIFT / SPACE", "Dodge roll (invulnerable)"},
        {"E", "Offer stones at the altar"},
        {"C / TAB", "Toggle Locked / RTS view"},
        {"WHEEL / Z X", "Zoom / rotate the view"},
        {"ESC / P", "Pause the game"},
        {"H / F1", "Open this manual"},
    };
    const float ks = 11.4f * s;
    const int rowCount = static_cast<int>(sizeof(kRows) / sizeof(kRows[0]));
    for (int i = 0; i < rowCount; ++i) {
        const float ry = T + 146.0f * s + static_cast<float>(i) * 31.0f * s;
        drawKeyCap(lx, ry, kRows[i].key, "", ks);
        drawText(fontBody_, kRows[i].desc, lx + 134.0f * s, ry + 0.5f * s, 15.0f * s, fade(Parchment, 0.94f),
                 0.25f * s);
    }
    drawText(fontBody_, "RTS view: right-click ground to move, middle-drag to pan,", lx, T + 482.0f * s, 14.0f * s,
             PaperDim, 0.25f * s);
    drawText(fontBody_, "wheel zooms, Z / X turns the view, WASD glides the map.", lx, T + 502.0f * s, 14.0f * s,
             PaperDim, 0.25f * s);

    // ---- right column: loop + field notes -----------------------------------
    const float rx = L + 444.0f * s;
    drawText(fontDisplay_, "THE LOOP", rx, T + 112.0f * s, 13.5f * s, Gold, 2.3f * s);
    static const char* kSteps[4][2] = {
        {"Gather five Primeval Stones. Four lie around the", "village; slain beasts and rogue Gu Masters drop more."},
        {"Watch the red cone: a foe will strike there.", "Dodge through, then answer with sabre or Moonlight Gu."},
        {"With five stones, follow the gold marker east to", "the Spirit Gu Altar and press E to make the offering."},
        {"The altar refines your aperture and the run is won.", "If Fang Yuan falls, the aperture shatters."},
    };
    for (int i = 0; i < 4; ++i) {
        const float y0 = T + 146.0f * s + static_cast<float>(i) * 54.0f * s;
        DrawPoly(Vector2{rx + 10.0f * s, y0 + 10.0f * s}, 4, 10.5f * s, 0.0f, Gold);
        localTextCentered(fontSemi_, std::to_string(i + 1), rx + 10.0f * s, y0 + 2.6f * s, 12.0f * s, Ink, 0.2f * s);
        drawText(fontBody_, kSteps[i][0], rx + 28.0f * s, y0 - 1.0f * s, 14.6f * s, fade(Parchment, 0.96f), 0.25f * s);
        drawText(fontBody_, kSteps[i][1], rx + 28.0f * s, y0 + 19.5f * s, 14.6f * s, PaperDim, 0.25f * s);
    }

    drawText(fontDisplay_, "FIELD NOTES", rx, T + 382.0f * s, 13.5f * s, Gold, 2.3f * s);
    static const char* kNotes[3][2] = {
        {"Moonlight Gu costs 15 essence and bursts on impact,", "splashing nearby foes along its curved Bezier arc."},
        {"Dodge rolls are invulnerable for the whole roll.", "Stamina returns quickly once you stop spending it."},
        {"Enemies lock their aim partway through the windup -", "step out of the cone, or roll through at the last beat."},
    };
    for (int i = 0; i < 3; ++i) {
        const float y0 = T + 412.0f * s + static_cast<float>(i) * 45.0f * s;
        DrawPoly(Vector2{rx + 6.0f * s, y0 + 8.0f * s}, 4, 3.6f * s, 0.0f, Gold);
        drawText(fontBody_, kNotes[i][0], rx + 18.0f * s, y0 - 1.0f * s, 14.4f * s, fade(Parchment, 0.92f), 0.25f * s);
        drawText(fontBody_, kNotes[i][1], rx + 18.0f * s, y0 + 18.5f * s, 14.4f * s, PaperDim, 0.25f * s);
    }

    drawTextCentered(fontBody_, "H or ESC to close  ·  the game waits while this manual is open",
                     w * 0.5f, T + r.h - 34.0f * s, 13.0f * s, Muted, 0.3f * s);
}

// ============================================================================
// Pause overlay
// ============================================================================

void Game::renderPaused() {
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float s = uiScale(w, h);
    const float cx = w * 0.5f;
    DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(h), fade(Ink, 0.62f));

    const UiRect r = pausePanelRect(w, h);
    const float L = r.x, T = r.y;
    drawPanel(L, T, r.w, r.h, rgba(17, 26, 27, 249), PanelEdge, 0.82f);
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(uiTime_) * 2.8f);
    drawSeal(fontDisplay_, cx, T + 40.0f * s, 14.0f * s, Gold, Cinnabar, pulse);
    drawTextCentered(fontDisplay_, "CULTIVATION INTERRUPTED", cx, T + 64.0f * s, 13.2f * s, Gold, 2.6f * s);
    drawTextCentered(fontDisplay_, "PAUSED", cx, T + 84.0f * s, 58.0f * s, Parchment, 2.6f * s);
    DrawRectangle(static_cast<int>(L + 60.0f * s), static_cast<int>(T + 166.0f * s),
                  static_cast<int>(r.w - 120.0f * s), 1, fade(PanelEdge, 0.50f));

    // three quick stats
    struct Stat {
        std::string label;
        std::string value;
    };
    const Stat stats[3] = {
        {"STONES", std::to_string(stones_) + " / 5"},
        {"FOES SLAIN", std::to_string(kills_)},
        {"TIME", formatClock(playTime_)},
    };
    const float cellW = 144.0f * s, cellH = 64.0f * s, gap = 10.0f * s;
    const float gridW = cellW * 3.0f + gap * 2.0f;
    for (int i = 0; i < 3; ++i) {
        const float sx = cx - gridW * 0.5f + static_cast<float>(i) * (cellW + gap);
        const float sy = T + 186.0f * s;
        DrawRectangleRounded(Rectangle{sx, sy, cellW, cellH}, 0.18f, 6, rgba(30, 42, 43, 232));
        DrawRectangleRoundedLinesEx(Rectangle{sx, sy, cellW, cellH}, 0.18f, 6, 1.0f, fade(PanelEdge, 0.36f));
        drawTextCentered(fontSemi_, stats[i].label, sx + cellW * 0.5f, sy + 9.0f * s, 11.4f * s, Gold, 1.5f * s);
        drawTextCentered(fontDisplay_, stats[i].value, sx + cellW * 0.5f, sy + 26.0f * s, 25.0f * s, Parchment, 0.8f * s);
    }

    drawTextCentered(fontItalic_, "The mountain waits. So does the altar.", cx, T + 274.0f * s, 18.0f * s,
                     fade(PaperDim, 0.96f), 0.3f * s);

    // tip strip
    {
        const float tx = cx - 208.0f * s, ty = T + 318.0f * s, tw = 416.0f * s, th = 68.0f * s;
        DrawRectangleRounded(Rectangle{tx, ty, tw, th}, 0.22f, 6, rgba(29, 41, 41, 190));
        DrawRectangleRounded(Rectangle{tx + 13.0f * s, ty + 14.0f * s, 3.0f * s, th - 28.0f * s}, 1.0f, 4, Gold);
        drawText(fontBody_, "Dodge rolls shrug off all damage. Roll through the red cone,", tx + 27.0f * s, ty + 12.0f * s,
                 15.0f * s, PaperDim, 0.25f * s);
        drawText(fontBody_, "then answer with the sabre or a Moonlight Gu.", tx + 27.0f * s, ty + 35.0f * s, 15.0f * s,
                 PaperDim, 0.25f * s);
    }

    const bool hovResume = pauseResumeRect(w, h).contains(mousePos_);
    const bool hovRestart = pauseRestartRect(w, h).contains(mousePos_);
    const bool hovQuit = pauseQuitRect(w, h).contains(mousePos_);
    drawButton(fontDisplay_, fontSemi_, pauseResumeRect(w, h), "RESUME", "ESC", true, hovResume, s);
    drawButton(fontDisplay_, fontSemi_, pauseRestartRect(w, h), "RESTART RUN", "R", false, hovRestart, s);
    drawButton(fontDisplay_, fontSemi_, pauseQuitRect(w, h), "QUIT GAME", "Q", false, hovQuit, s);

    drawTextCentered(fontBody_, "Pause menu  ·  the world is frozen while you decide", cx, T + 574.0f * s, 13.0f * s,
                     Muted, 0.3f * s);
}

// ============================================================================
// Victory / Defeat
// ============================================================================

void Game::renderEndScreen() {
    const bool win = state_ == ScreenState::Victory;
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float s = uiScale(w, h);
    const float cx = w * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(uiTime_) * 2.4f);

    DrawRectangle(0, 0, static_cast<int>(w), static_cast<int>(h), fade(Ink, win ? 0.56f : 0.68f));
    if (win) {
        DrawRectangleGradientV(0, 0, static_cast<int>(w), static_cast<int>(h), fade(Gold, 0.12f), fade(Ink, 0.0f));
    } else {
        DrawRectangleGradientV(0, 0, static_cast<int>(w), static_cast<int>(h), fade(Cinnabar, 0.24f), fade(Ink, 0.0f));
    }

    const UiRect r = endPanelRect(w, h);
    const float L = r.x, T = r.y;
    const Color accent = win ? Gold : mixColor(Cinnabar, Gold, 0.38f);
    drawPanel(L, T, r.w, r.h, rgba(17, 26, 27, 251), win ? Gold : mixColor(Cinnabar, PanelEdge, 0.40f), 0.80f);

    drawSeal(fontDisplay_, cx, T + 42.0f * s, 17.0f * s, win ? Gold : Cinnabar, win ? GoldBright : MoonWhite, pulse);
    drawTextCentered(fontDisplay_, win ? "APERTURE REFINED" : "APERTURE SHATTERED", cx, T + 72.0f * s, 13.8f * s,
                     accent, 2.8f * s);
    drawTextCentered(fontDisplay_, win ? "VICTORY" : "DEFEAT", cx, T + 92.0f * s, 56.0f * s,
                     win ? Parchment : mixColor(Cinnabar, Parchment, 0.55f), 3.2f * s);

    const float fl1 = T + 162.0f * s;
    const float fl2 = T + 186.0f * s;
    if (win) {
        drawTextCentered(fontItalic_, "Five stones offered. Your aperture stands refined -", cx, fl1, 17.0f * s,
                         fade(Parchment, 0.94f), 0.3f * s);
        drawTextCentered(fontItalic_, "one step further on the long road to eternity.", cx, fl2, 17.0f * s,
                         fade(PaperDim, 0.96f), 0.3f * s);
    } else {
        drawTextCentered(fontItalic_, "The aperture shatters, and the mountain keeps its secrets.", cx, fl1, 17.0f * s,
                         fade(Parchment, 0.94f), 0.3f * s);
        drawTextCentered(fontItalic_, "Rest. Rise. Walk the road again.", cx, fl2, 17.0f * s,
                         fade(PaperDim, 0.96f), 0.3f * s);
    }
    DrawRectangle(static_cast<int>(L + 64.0f * s), static_cast<int>(T + 222.0f * s),
                  static_cast<int>(r.w - 128.0f * s), 1, fade(PanelEdge, 0.46f));

    // stats 3 x 2
    struct Stat {
        std::string label;
        std::string value;
    };
    const std::string stonesValue = win ? "5 / 5" : (std::to_string(stonesCollected_) + " / 5");
    const Stat stats[6] = {
        {win ? "TIME" : "TIME SURVIVED", formatClock(playTime_)},
        {"FOES SLAIN", std::to_string(kills_)},
        {win ? "STONES OFFERED" : "STONES GATHERED", stonesValue},
        {"DAMAGE TAKEN", std::to_string(static_cast<int>(std::lround(damageTaken_)))},
        {"MOONLIGHT CASTS", std::to_string(casts_)},
        {"DODGES", std::to_string(dodges_)},
    };
    const float cellW = 198.0f * s, cellH = 62.0f * s, gapX = 12.0f * s, gapY = 8.0f * s;
    const float gridW = cellW * 3.0f + gapX * 2.0f;
    for (int i = 0; i < 6; ++i) {
        const int col = i % 3;
        const int row = i / 3;
        const float sx = cx - gridW * 0.5f + static_cast<float>(col) * (cellW + gapX);
        const float sy = T + 240.0f * s + static_cast<float>(row) * (cellH + gapY);
        DrawRectangleRounded(Rectangle{sx, sy, cellW, cellH}, 0.18f, 6, rgba(30, 42, 43, 228));
        DrawRectangleRoundedLinesEx(Rectangle{sx, sy, cellW, cellH}, 0.18f, 6, 1.0f, fade(PanelEdge, 0.34f));
        drawTextCentered(fontSemi_, stats[i].label, sx + cellW * 0.5f, sy + 9.0f * s, 11.2f * s, accent, 1.4f * s);
        drawTextCentered(fontDisplay_, stats[i].value, sx + cellW * 0.5f, sy + 27.0f * s, 24.0f * s, Parchment, 0.8f * s);
    }

    const UiRect primary = endPrimaryRect(w, h);
    const UiRect secondary = endSecondaryRect(w, h);
    drawButton(fontDisplay_, fontSemi_, primary, win ? "WALK AGAIN" : "RISE AGAIN", "ENTER", true,
               primary.contains(mousePos_), s);
    drawButton(fontDisplay_, fontSemi_, secondary, "TITLE SCREEN", "ESC", false, secondary.contains(mousePos_), s);
}

}  // namespace re
