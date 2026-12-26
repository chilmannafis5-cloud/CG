#include "game/game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/batch.hpp"

namespace re {
namespace {

using namespace pal;

// ---- extra pigments --------------------------------------------------------
const Color HoundDark = rgba(58, 42, 36, 255);
const Color HoundMid = rgba(100, 68, 52, 255);
const Color HoundLight = rgba(140, 94, 70, 255);
const Color RogueDark = rgba(46, 38, 50, 255);
const Color RogueMid = rgba(72, 59, 78, 255);
const Color RogueLight = rgba(104, 86, 106, 255);
const Color RogueSkin = rgba(198, 180, 164, 255);
const Color BladeSteel = rgba(224, 234, 226, 255);
const Color EssenceFill = rgba(122, 198, 190, 255);
const Color LifeFill = rgba(198, 76, 56, 255);

Color A(Color c, float alpha) { return fade(c, alpha); }
Color lighten(Color c, float t) { return mixColor(c, Color{255, 252, 240, c.a}, t); }
Color darken(Color c, float t) { return mixColor(c, Ink, t); }

// ---- local transform for paper-cutout characters ---------------------------
// Characters are authored facing screen-right in "world units" (y grows down).
// flip mirrors the whole puppet, sx/sy squash it, rot tilts it around a pivot.
struct Xf {
    V2 o{};
    float u = 30.0f;
    float flip = 1.0f;
    float sx = 1.0f;
    float sy = 1.0f;
    float rot = 0.0f;
    float pivotY = 0.0f;

    V2 P(float x, float y) const {
        float ax = x * flip * sx;
        float ay = y * sy;
        if (rot != 0.0f) {
            const float py = ay + pivotY;
            const float c = std::cos(rot);
            const float s = std::sin(rot);
            const float rx = ax * c - py * s;
            const float ry = ax * s + py * c;
            ax = rx;
            ay = ry - pivotY;
        }
        return {o.x + ax * u, o.y + ay * u};
    }
    float L(float v) const { return v * u; }
};

// ---- world-space ground helpers (projected circles / arcs) ----------------
void gDisc(Painter& p, const IsoCamera& cam, D2 c, float radius, double y, Color col, int segs = 28) {
    if (col.a == 0 || radius <= 0.0f) return;
    const V2 ctr = cam.project(c.x, c.z, y);
    V2 prev = cam.project(c.x + radius, c.z, y);
    for (int i = 1; i <= segs; ++i) {
        const float a = TAU * static_cast<float>(i) / static_cast<float>(segs);
        const V2 cur = cam.project(c.x + std::cos(a) * radius, c.z + std::sin(a) * radius, y);
        p.triangle(ctr, prev, cur, col);
        prev = cur;
    }
}

void gRing(Painter& p, const IsoCamera& cam, D2 c, float radius, double y, float thickWorld, Color col,
           int segs = 48) {
    if (col.a == 0 || radius <= 0.0f) return;
    segs = std::min(segs, 64);
    V2 pts[66];
    for (int i = 0; i < segs; ++i) {
        const float a = TAU * static_cast<float>(i) / static_cast<float>(segs);
        pts[i] = cam.project(c.x + std::cos(a) * radius, c.z + std::sin(a) * radius, y);
    }
    p.polyline(pts, segs, std::max(1.0f, thickWorld * cam.pxPerUnit()), col, true, false);
}

void gArcRibbon(Painter& p, const IsoCamera& cam, D2 c, float radius, double y, float a0, float a1,
                float thickWorld, Color col, bool tapered, int segs = 24) {
    if (a1 <= a0 || col.a == 0) return;
    segs = std::clamp(segs, 2, 38);
    V2 pts[42];
    float widths[42];
    const float px = cam.pxPerUnit();
    for (int i = 0; i <= segs; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(segs);
        const float a = a0 + (a1 - a0) * u;
        pts[i] = cam.project(c.x + std::cos(a) * radius, c.z + std::sin(a) * radius, y);
        float w = thickWorld * px;
        if (tapered) w *= 0.16f + 0.84f * std::pow(std::sin(PI * u), 0.62f);
        widths[i] = std::max(1.0f, w);
    }
    p.strip(pts, widths, segs + 1, col);
}

void gCone(Painter& p, const IsoCamera& cam, D2 c, float radius, double y, float ang, float halfAng,
           Color fill, Color edge, Color sweep, float progress) {
    const float px = cam.pxPerUnit();
    if (fill.a > 0) {
        const int segs = 16;
        const V2 ctr = cam.project(c.x, c.z, y);
        V2 prev = cam.project(c.x + std::cos(ang - halfAng) * radius,
                              c.z + std::sin(ang - halfAng) * radius, y);
        for (int i = 1; i <= segs; ++i) {
            const float a = ang - halfAng + 2.0f * halfAng * static_cast<float>(i) / static_cast<float>(segs);
            const V2 cur = cam.project(c.x + std::cos(a) * radius, c.z + std::sin(a) * radius, y);
            p.triangle(ctr, prev, cur, fill);
            prev = cur;
        }
    }
    if (edge.a > 0) {
        gArcRibbon(p, cam, c, radius, y, ang - halfAng, ang + halfAng, 0.055f, edge, false, 20);
        const V2 o = cam.project(c.x, c.z, y);
        const V2 e0 = cam.project(c.x + std::cos(ang - halfAng) * radius,
                                  c.z + std::sin(ang - halfAng) * radius, y);
        const V2 e1 = cam.project(c.x + std::cos(ang + halfAng) * radius,
                                  c.z + std::sin(ang + halfAng) * radius, y);
        p.line(o, e0, std::max(1.0f, 0.036f * px), edge, true);
        p.line(o, e1, std::max(1.0f, 0.036f * px), edge, true);
    }
    if (sweep.a > 0 && progress > 0.0f) {
        const float a1 = ang - halfAng + 2.0f * halfAng * clamp01(progress);
        gArcRibbon(p, cam, c, radius * 0.96f, y, ang - halfAng, a1, 0.085f, sweep, false, 18);
    }
}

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

namespace {

// ---- transformed (rotatable / squashable) character primitives -------------
void circleXf(Painter& p, const Xf& f, float cx, float cy, float r, Color col, int segs = 14) {
    if (col.a == 0) return;
    segs = std::clamp(segs, 4, 22);
    V2 pts[24];
    for (int i = 0; i < segs; ++i) {
        const float a = TAU * static_cast<float>(i) / static_cast<float>(segs);
        pts[i] = f.P(cx + std::cos(a) * r, cy + std::sin(a) * r);
    }
    p.polygon(pts, segs, col);
}

void ellipseXf(Painter& p, const Xf& f, float cx, float cy, float rx, float ry, Color col, int segs = 14) {
    if (col.a == 0) return;
    segs = std::clamp(segs, 4, 22);
    V2 pts[24];
    for (int i = 0; i < segs; ++i) {
        const float a = TAU * static_cast<float>(i) / static_cast<float>(segs);
        pts[i] = f.P(cx + std::cos(a) * rx, cy + std::sin(a) * ry);
    }
    p.polygon(pts, segs, col);
}

void stripXf(Painter& p, const Xf& f, const float* xs, const float* ys, const float* widths, int count,
             Color col) {
    V2 pts[12];
    float ws[12];
    count = std::min(count, 12);
    for (int i = 0; i < count; ++i) {
        pts[i] = f.P(xs[i], ys[i]);
        ws[i] = std::max(1.0f, widths[i] * f.u);
    }
    p.strip(pts, ws, count, col);
}

}  // namespace

// ============================================================================
// Player (Fang Yuan) - paper-cutout vector puppet
// ============================================================================

void Game::drawGhost(Painter& p, const Ghost& g) const {
    const float u = cam_.pxPerUnit();
    const float k = clamp01(g.t / g.dur);
    const float alpha = g.alpha * (1.0f - k) * (1.0f - k);
    if (alpha <= 0.012f) return;
    const float ux = std::cos(g.facing);
    const float uz = std::sin(g.facing);
    Xf f;
    f.o = cam_.project(g.pos.x, g.pos.z, 0.0) + V2{0.0f, -0.06f * u * std::sin(PI * k)};
    f.u = u;
    f.flip = (ux - uz) < -0.02f ? -1.0f : 1.0f;
    f.sx = 1.06f;
    f.sy = 0.86f;
    f.rot = g.tilt;
    f.pivotY = 0.9f;

    const Color c = mixColor(Moon, Jade, 0.40f);
    const float hem = -0.06f;
    const V2 robe[8] = {
        f.P(-0.28f, -1.36f), f.P(0.28f, -1.36f), f.P(0.25f, -0.98f), f.P(0.45f + hem * 0.4f, -0.10f),
        f.P(0.28f + hem * 0.5f, -0.02f), f.P(-0.42f + hem, -0.06f), f.P(-0.44f + hem, -0.14f), f.P(-0.30f, -0.98f),
    };
    p.polygon(robe, 8, A(c, alpha * 0.82f));
    ellipseXf(p, f, 0.04f, -1.71f, 0.175f, 0.20f, A(c, alpha), 14);
    // sash + sabre streak
    p.line(f.P(-0.30f, -0.95f), f.P(0.26f, -0.93f), 0.075f * u, A(GoldBright, alpha * 0.95f), true);
    p.line(f.P(0.30f, -1.02f), f.P(0.86f, -0.56f), 0.06f * u, A(MoonWhite, alpha), true);
    p.line(f.P(0.44f, -1.32f), f.P(0.64f, -1.38f), 0.03f * u, A(MoonWhite, alpha * 0.55f), true);
}

void Game::drawPlayer(Painter& p) const {
    const Player& pl = player_;
    const float u = cam_.pxPerUnit();
    const V2 anchor = worldToScreen(pl.pos);

    // Roll: Bezier-driven tuck. The puppet squashes, tilts and lifts for a beat.
    float rollArc = 0.0f;
    if (pl.rolling) rollArc = std::sin(PI * clamp01(pl.rollT / pl.rollDur));
    const float squash = 1.0f - 0.30f * rollArc;
    const float rot = pl.rolling ? pl.rollSign * 0.82f * rollArc : 0.0f;
    const float lift = 0.12f * u * rollArc;

    const float stride = (pl.moving && !pl.rolling) ? std::sin(pl.stepPhase) : 0.0f;
    const float walkBob = (pl.moving && !pl.rolling) ? std::fabs(std::sin(pl.stepPhase)) * 0.045f * u : 0.0f;
    const float breath = 0.014f * std::sin(pl.animT * 2.3f) * u;

    // ---- smooth camera-relative facing ---------------------------------------
    // faceWorldDir: which way Fang Yuan points in screen-relative space after
    // applying camera yaw. sideFactor: +1 = screen-right, -1 = screen-left,
    // 0 = straight toward/away from camera (front/back isometric view).
    // frontFactor: +1 = back to camera, -1 = facing camera.
    // Use the smoothed visual-facing so the puppet rotates with weight, not
    // as a flat paper cutout snapping to gameplay facing.
    const float faceWorldDir = std::atan2(std::sin(pl.faceVisual + cam_.yaw),
                                          std::cos(pl.faceVisual + cam_.yaw));
    const float sideFactor = std::cos(faceWorldDir - cam_.yaw);
    const float frontFactor = std::sin(faceWorldDir - cam_.yaw); // +1 back, -1 front
    // flip is now a smooth scale, clamped so the puppet never fully vanishes.
    const float flip = std::clamp(sideFactor, -1.0f, 1.0f);
    const float minW = 0.24f;
    const float sxMag = std::max(minW, std::fabs(flip));
    // Foreshortening: squash vertically when seen head-on (front/back), full
    // height when seen from the side — classic isometric paper-cutout feel.
    const float fore = 1.0f - 0.42f * (1.0f - std::fabs(sideFactor));

    // Weight sway shifts the whole puppet toward the standing leg.
    const float sway = (pl.moving && !pl.rolling) ? std::sin(pl.stepPhase) * 0.035f : 0.0f;

    Xf f;
    f.o = anchor + V2{sway * 0.5f * u, lift - walkBob + breath};
    f.u = u;
    f.flip = flip < 0.0f ? -1.0f : 1.0f;   // mirror direction keeps art readable
    f.sx = (1.0f + (1.0f - squash) * 0.45f) * sxMag;
    f.sy = squash * fore;
    f.rot = rot + pl.leanAmt;   // turn banking: extra roll when changing direction
    f.pivotY = 0.92f;

    const float flick = (pl.invuln > 0.0f && !pl.rolling) ? (0.68f + 0.32f * std::sin(pl.animT * 42.0f)) : 1.0f;
    const bool casting = pl.castCooldown > 0.27f;
    const float atkP = pl.attackAnim > 0.0f
                           ? clamp01(1.0f - pl.attackAnim / std::max(0.01f, pl.attackAnimDur))
                           : -1.0f;

    const Color robeMain = A(RobeMid, flick);
    const Color robeDark = A(RobeDark, flick);
    const Color robeLight = A(RobeLight, flick);
    const Color trim = A(RobeTrim, flick);
    const Color sash = A(Cinnabar, flick);
    const Color sashDk = A(CinnabarDk, flick);
    const Color skin = A(Skin, flick);
    const Color skinSh = A(SkinShade, flick);
    const Color hair = A(Hair, flick);
    const Color boot = A(Boot, flick);

    const float hem = -0.06f + 0.045f * std::sin(pl.animT * 3.0f) + (pl.moving ? -0.06f : 0.0f);

    // ---- legs / boots --------------------------------------------------------
    for (int i = 0; i < 2; ++i) {
        const float side = (i == 0) ? 1.0f : -1.0f;
        const float xoff = (i == 0) ? -0.09f : 0.08f;
        const float sw = stride * 0.17f * side;
        // lift the trailing foot smoothly; plant the leading foot flat.
        const float lift = std::max(0.0f, side * stride) * 0.045f;
        const V2 hip = f.P(xoff + sway * side * 0.5f, -0.48f);
        const V2 foot = f.P(xoff + sw, -0.05f - lift);
        p.line(hip, foot, 0.155f * u, i == 0 ? darken(boot, 0.12f) : boot, true);
        p.ellipse(foot + V2{0.035f * u * f.flip, 0.012f * u}, 0.105f * u, 0.048f * u, boot, 12);
        p.line(foot + V2{-0.05f * u * f.flip, -0.02f * u}, foot + V2{0.09f * u * f.flip, -0.02f * u},
               0.026f * u, A(RobeTrim, 0.36f * flick), true);
    }

    // ---- rear arm (behind the body) -----------------------------------------
    {
        const V2 pts[3] = {f.P(-0.10f, -1.30f), f.P(-0.32f - 0.03f * stride, -1.07f),
                           f.P(-0.25f, -0.86f)};
        const float ws[3] = {0.19f * u, 0.16f * u, 0.105f * u};
        p.strip(pts, ws, 3, robeDark);
        p.circle(pts[2], 0.062f * u, skinSh, 12);
    }

    // ---- robe ---------------------------------------------------------------
    {
        const V2 shade[7] = {
            f.P(-0.28f, -1.36f), f.P(-0.30f, -0.98f), f.P(-0.44f + hem, -0.14f), f.P(-0.42f + hem, -0.06f),
            f.P(-0.10f + hem * 0.7f, -0.04f), f.P(-0.12f, -0.98f), f.P(-0.12f, -1.36f),
        };
        p.polygon(shade, 7, robeDark);

        const V2 mainRobe[8] = {
            f.P(-0.27f, -1.36f), f.P(0.28f, -1.36f), f.P(0.25f, -0.98f), f.P(0.46f + hem * 0.4f, -0.10f),
            f.P(0.28f + hem * 0.5f, -0.015f), f.P(-0.42f + hem, -0.06f), f.P(-0.44f + hem, -0.14f),
            f.P(-0.30f, -0.98f),
        };
        p.polygon(mainRobe, 8, robeMain);

        const V2 lit[7] = {
            f.P(0.10f, -1.34f), f.P(0.28f, -1.36f), f.P(0.25f, -0.98f), f.P(0.46f + hem * 0.4f, -0.10f),
            f.P(0.29f + hem * 0.45f, -0.02f), f.P(0.16f + hem * 0.35f, -0.05f), f.P(0.08f, -0.98f),
        };
        p.polygon(lit, 7, robeLight);

        // thigh shadow slit
        const V2 slit[4] = {f.P(0.02f, -0.96f), f.P(0.15f, -0.96f), f.P(0.26f + hem * 0.4f, -0.10f),
                            f.P(0.12f + hem * 0.45f, -0.07f)};
        p.polygon(slit, 4, A(robeDark, 0.55f * flick));

        // gold hem, doubled
        const V2 hemLine[3] = {f.P(-0.42f + hem, -0.125f), f.P(-0.10f + hem * 0.7f, -0.085f),
                               f.P(0.27f + hem * 0.5f, -0.065f)};
        p.polyline(hemLine, 3, 0.05f * u, trim, false, true);
        p.line(f.P(-0.40f + hem, -0.20f), f.P(0.24f + hem * 0.45f, -0.15f), 0.022f * u, A(trim, 0.55f * flick), true);

        // sash
        const V2 sashQ[4] = {f.P(-0.31f, -1.035f), f.P(0.27f, -1.015f), f.P(0.26f, -0.865f),
                             f.P(-0.32f, -0.885f)};
        p.polygon(sashQ, 4, sash);
        p.line(f.P(-0.31f, -1.03f), f.P(0.27f, -1.01f), 0.028f * u, sashDk, true);
        p.line(f.P(-0.31f, -0.875f), f.P(0.26f, -0.855f), 0.028f * u, sashDk, true);
        const V2 buckle = f.P(0.07f, -0.945f);
        p.circle(buckle, 0.066f * u, trim, 12);
        p.circle(buckle, 0.028f * u, A(Moon, flick), 10);

        // Sash tail: base sway + lean into turns + walking rhythm (lags body slightly).
        const float tasSway = 0.05f * std::sin(pl.animT * 3.4f) + hem * 0.4f
            + pl.leanAmt * 0.35f
            + (pl.moving ? std::sin(pl.stepPhase + 0.5f) * 0.020f : 0.0f);
        const float tx[3] = {0.14f, 0.12f + tasSway * 0.5f, 0.08f + tasSway};
        const float ty[3] = {-0.88f, -0.68f, -0.45f};
        const float tw[3] = {0.075f, 0.062f, 0.032f};
        stripXf(p, f, tx, ty, tw, 3, sash);
        p.circle(f.P(tx[2], ty[2] + 0.01f), 0.036f * u, trim, 8);
    }

    // ---- shoulder mantle + collar --------------------------------------------
    {
        const V2 mantle[6] = {f.P(-0.34f, -1.35f), f.P(-0.14f, -1.47f), f.P(0.14f, -1.47f),
                              f.P(0.34f, -1.35f), f.P(0.27f, -1.20f), f.P(-0.27f, -1.20f)};
        p.polygon(mantle, 6, robeDark);
        const V2 manLit[4] = {f.P(0.02f, -1.46f), f.P(0.14f, -1.47f), f.P(0.34f, -1.35f), f.P(0.27f, -1.20f)};
        p.polygon(manLit, 4, A(robeMain, flick));
        const V2 trimLine[5] = {f.P(-0.325f, -1.345f), f.P(-0.265f, -1.205f), f.P(0.0f, -1.245f),
                                f.P(0.265f, -1.205f), f.P(0.325f, -1.345f)};
        p.polyline(trimLine, 5, 0.042f * u, trim, false, true);
        const V2 collar[4] = {f.P(-0.085f, -1.465f), f.P(0.085f, -1.465f), f.P(0.032f, -1.27f),
                              f.P(-0.032f, -1.27f)};
        p.polygon(collar, 4, A(Parchment, 0.92f * flick));
        p.line(f.P(0.0f, -1.45f), f.P(0.0f, -1.29f), 0.022f * u, A(robeDark, 0.7f * flick), true);
    }

    // ---- neck + head -----------------------------------------------------------
    {
        p.line(f.P(0.02f, -1.49f), f.P(0.03f, -1.58f), 0.125f * u, skinSh, true);
        ellipseXf(p, f, 0.04f, -1.70f, 0.175f, 0.20f, skinSh, 18);
        ellipseXf(p, f, 0.055f, -1.71f, 0.165f, 0.19f, skin, 18);

        // hair cap + sideburn + trailing lock
        const V2 hairCap[9] = {
            f.P(-0.16f, -1.68f), f.P(-0.19f, -1.84f), f.P(-0.10f, -1.975f), f.P(0.06f, -2.015f),
            f.P(0.21f, -1.94f), f.P(0.225f, -1.79f), f.P(0.12f, -1.845f), f.P(0.02f, -1.865f),
            f.P(-0.07f, -1.745f),
        };
        p.polygon(hairCap, 9, hair);
        p.line(f.P(-0.10f, -1.93f), f.P(0.08f, -1.975f), 0.028f * u, A(rgba(72, 86, 84, 255), flick), true);
        circleXf(p, f, -0.035f, -2.045f, 0.088f, hair, 14);
        p.line(f.P(-0.10f, -2.03f), f.P(0.035f, -2.05f), 0.045f * u, trim, true);
        p.line(f.P(-0.17f, -2.055f), f.P(0.12f, -2.095f), 0.032f * u, trim, true);
        circleXf(p, f, 0.125f, -2.097f, 0.036f, A(GoldBright, flick), 8);
        // Hair trailing lock: base sway + lean into turns + walking rhythm.
        const float lockSway = 0.02f * std::sin(pl.animT * 3.2f)
            + pl.leanAmt * 0.30f
            + (pl.moving ? std::sin(pl.stepPhase) * 0.015f : 0.0f);
        const float lx[3] = {-0.115f, -0.165f, -0.145f + lockSway};
        const float ly[3] = {-1.80f, -1.65f, -1.48f};
        const float lw[3] = {0.07f, 0.058f, 0.026f};
        stripXf(p, f, lx, ly, lw, 3, hair);

        // face: smooth front ↔ profile crossfade driven by camera-relative angle.
        // frontFactor < 0 = facing camera; frontFactor > 0 = back to camera.
        const float faceAlpha = clamp01(-frontFactor * 0.8f + 0.35f);
        const float profileAlpha = clamp01(std::fabs(sideFactor) - 0.3f) * 0.9f;
        if (faceAlpha > 0.01f) {
            const float eyeSep = lerpf(0.11f, 0.06f, profileAlpha);
            const float eyeX = 0.085f + std::copysignf(eyeSep * 0.5f, flip);
            circleXf(p, f, eyeX - eyeSep * 0.5f, -1.72f, 0.024f * faceAlpha, Ink, 8);
            circleXf(p, f, eyeX + eyeSep * 0.5f, -1.72f, 0.024f * faceAlpha, Ink, 8);
            p.line(f.P(-0.02f + eyeSep * 0.3f, -1.775f), f.P(0.07f + eyeSep * 0.3f, -1.785f),
                   0.030f * u * faceAlpha, hair, true);
            p.line(f.P(0.12f + eyeSep * 0.3f, -1.785f), f.P(0.20f + eyeSep * 0.3f, -1.775f),
                   0.030f * u * faceAlpha, hair, true);
        }
        if (profileAlpha > 0.01f) {
            // single profile eye + hint of nose bridge
            circleXf(p, f, 0.125f * flip, -1.72f, 0.027f * profileAlpha, Ink, 8);
            p.line(f.P(0.075f * flip, -1.775f), f.P(0.175f * flip, -1.788f),
                   0.032f * u * profileAlpha, hair, true);
        }
        p.line(f.P(0.095f, -1.625f), f.P(0.155f, -1.625f),
               0.024f * u, A(shade(SkinShade, 0.70f), flick), true);
    }

    // ---- front arm + Moonlight sabre -------------------------------------------
    {
        const float swing = casting
                                ? -0.30f
                                : (atkP >= 0.0f
                                       ? lerpf(-1.00f, 1.20f, easeOutCubic(clamp01(atkP * 1.22f)))
                                       : 0.97f + 0.05f * std::sin(pl.animT * 2.1f));
        const float shx = 0.20f;
        const float shy = -1.29f;
        const float armLen = 0.40f;
        const float handX = shx + std::cos(swing) * armLen;
        const float handY = shy + std::sin(swing) * armLen * 0.95f;
        const float elbowX = shx + std::cos(swing - 0.38f) * 0.23f;
        const float elbowY = shy + std::sin(swing - 0.38f) * 0.19f + 0.035f;

        const float sx_[3] = {shx - 0.02f, elbowX, handX};
        const float sy_[3] = {shy + 0.02f, elbowY, handY};
        const float sw_[3] = {0.22f, 0.19f, 0.105f};
        stripXf(p, f, sx_, sy_, sw_, 3, robeMain);
        p.line(f.P(shx, shy - 0.01f), f.P(elbowX, elbowY - 0.025f), 0.05f * u, robeLight, true);
        p.line(f.P(handX - 0.04f, handY - 0.055f), f.P(handX + 0.03f, handY + 0.045f), 0.08f * u, sash, true);

        const float bladeAng = casting ? -0.06f : (swing + (atkP >= 0.0f ? 0.34f : 0.20f));
        const V2 bd{std::cos(bladeAng), std::sin(bladeAng)};
        const V2 bn{-bd.y, bd.x};
        auto BP = [&](float along, float side) {
            return f.P(handX + bd.x * along + bn.x * side, handY + bd.y * along + bn.y * side);
        };

        // blade glow during the swing
        if (atkP >= 0.0f) {
            p.glow(BP(0.55f, 0.0f), 0.48f * u, fade(Moon, 0.28f * (1.0f - atkP * 0.7f)), 3);
        }
        if (casting) {
            p.glow(BP(0.18f, 0.0f), 0.42f * u, fade(Moon, 0.36f * clamp01(pl.castCooldown * 1.6f)), 3);
        }

        // handle + guard
        p.line(BP(-0.18f, 0.0f), BP(0.025f, 0.0f), 0.078f * u, sashDk, true);
        p.line(BP(-0.18f, 0.0f), BP(-0.05f, 0.0f), 0.026f * u, trim, true);
        p.circle(BP(-0.185f, 0.0f), 0.046f * u, trim, 10);
        // curved sabre blade
        const V2 blade[7] = {BP(0.06f, -0.040f), BP(0.38f, -0.052f), BP(0.70f, -0.046f), BP(0.985f, 0.032f),
                             BP(0.74f, 0.086f), BP(0.42f, 0.086f), BP(0.08f, 0.050f)};
        p.polygon(blade, 7, A(BladeSteel, flick));
        const V2 bevel[5] = {BP(0.10f, 0.012f), BP(0.90f, 0.024f), BP(0.74f, 0.086f), BP(0.42f, 0.086f),
                             BP(0.08f, 0.050f)};
        p.polygon(bevel, 5, A(mixColor(Jade, RobeDark, 0.42f), 0.62f * flick));
        p.line(BP(0.08f, -0.034f), BP(0.93f, 0.004f), 0.03f * u, A(MoonWhite, 0.90f * flick), true);
        p.line(BP(0.92f, 0.022f), BP(0.985f, 0.034f), 0.036f * u, A(GoldBright, flick), true);
        p.line(BP(0.045f, -0.118f), BP(0.045f, 0.118f), 0.068f * u, trim, true);

        p.circle(f.P(handX, handY), 0.065f * u, skin, 12);
        p.line(f.P(handX - 0.03f, handY - 0.02f), f.P(handX + 0.035f, handY + 0.03f), 0.022f * u, skinSh, true);
    }

    // ---- guard crescent ----------------------------------------------------------
    if (pl.blocking) {
        const bool parryReady = pl.blockT <= 0.16f;
        const float pulse = parryReady ? 1.0f : 0.45f + 0.20f * std::sin(pl.animT * 6.0f);
        const V2 gc = f.P(0.26f, -1.02f);
        const float gr = 0.52f * u;
        p.arc(gc, gr, -0.95f, 0.95f, 0.075f * u, A(GoldBright, 0.30f + 0.55f * pulse), 22);
        p.arc(gc, gr * 0.88f, -0.82f, 0.82f, 0.030f * u, A(Moon, 0.28f + 0.30f * pulse), 18);
        if (parryReady) p.glow(gc, 0.46f * u, A(GoldBright, 0.22f + 0.20f * pulse), 3);
        if (pl.blockFlash > 0.02f) {
            p.arc(gc, gr * 1.04f, -1.05f, 1.05f, 0.10f * u, A(MoonWhite, 0.75f * pl.blockFlash), 24);
        }
    }
    if (pl.guardBreakT > 0.0f) {
        const float k = clamp01(pl.guardBreakT / 0.85f);
        const V2 gc = f.P(0.26f, -1.02f);
        p.arc(gc, 0.52f * u, -0.95f, 0.95f, 0.075f * u, A(Cinnabar, 0.55f * k), 22);
        for (int i = 0; i < 3; ++i) {
            const float a = -0.7f + 0.7f * static_cast<float>(i);
            const V2 d{std::cos(a), std::sin(a)};
            p.line(gc + d * 0.30f * u, gc + d * 0.62f * u, 0.03f * u, A(Cinnabar, 0.5f * k), true);
        }
    }

    // ---- hurt flash -------------------------------------------------------------
    if (pl.hurtFlash > 0.012f) {
        const Color fc = fade(rgba(255, 132, 108, 255), 0.42f * pl.hurtFlash);
        const V2 flashRobe[6] = {f.P(-0.27f, -1.36f), f.P(0.28f, -1.36f), f.P(0.46f + hem * 0.4f, -0.10f),
                                 f.P(0.28f + hem * 0.5f, -0.015f), f.P(-0.42f + hem, -0.06f), f.P(-0.30f, -0.98f)};
        p.polygon(flashRobe, 6, fc);
        ellipseXf(p, f, 0.04f, -1.70f, 0.18f, 0.205f, fc, 14);
    }
}

// ============================================================================
// Ground decals
// ============================================================================

void Game::drawPlayerGroundDecals(Painter& p) const {
    const Player& pl = player_;
    const float u = cam_.pxPerUnit();
    const V2 base = worldToScreen(pl.pos);
    float shX = 1.0f;
    if (pl.rolling) shX = 0.80f + 0.08f * std::sin(PI * clamp01(pl.rollT / pl.rollDur));
    p.ellipse(base + V2{0.10f * u, 0.02f * u}, 0.52f * u * shX, 0.21f * u * shX, Shadow, 20);
    if (state_ == ScreenState::Title) return;

    const float t = static_cast<float>(worldTime_);
    const float pulse = 0.5f + 0.5f * std::sin(t * 3.0f);
    const Color ringCol = pl.rolling ? Jade : Moon;
    gRing(p, cam_, {pl.pos.x, pl.pos.z}, 0.62f, 0.045, 0.042f, fade(ringCol, 0.48f + 0.20f * pulse), 36);
    for (int i = 0; i < 4; ++i) {
        const float a = TAU * static_cast<float>(i) / 4.0f + PI * 0.25f + t * 0.35f;
        gArcRibbon(p, cam_, {pl.pos.x, pl.pos.z}, 0.75f, 0.05, a - 0.17f, a + 0.17f, 0.05f,
                   fade(Gold, 0.85f), false, 6);
    }
    if (stones_ >= STONES_NEEDED && state_ == ScreenState::Playing) {
        const float r = 3.36f + 0.10f * std::sin(t * 2.4f);
        gRing(p, cam_, {ALTAR_X, ALTAR_Z}, r, 0.045, 0.06f, fade(GoldBright, 0.36f + 0.26f * pulse), 48);
    }
    if (pl.rolling) {
        // motion arc behind the roll
        gArcRibbon(p, cam_, {pl.pos.x, pl.pos.z}, 0.86f, 0.05, pl.rollDir + PI - 0.9f, pl.rollDir + PI + 0.9f,
                   0.07f, fade(Moon, 0.40f), true, 14);
    }
}

void Game::drawPickupGroundDecals(Painter& p) const {
    const float t = static_cast<float>(worldTime_);
    for (const Pickup& pk : pickups_) {
        if (pk.collected) continue;
        const float ph = t * 2.2f + pk.phase;
        const float r = (pk.dropped ? 0.40f : 0.56f) + 0.10f * std::sin(ph);
        gRing(p, cam_, pk.pos, r, 0.05, 0.04f, fade(GoldBright, 0.34f + 0.18f * std::sin(ph + 1.0f)), 24);
        gDisc(p, cam_, pk.pos, pk.dropped ? 0.30f : 0.44f, 0.045, fade(GoldBright, 0.10f), 18);
    }
}

void Game::drawMoveOrder(Painter& p) const {
    const Player& pl = player_;
    if (!pl.hasMoveOrder) return;
    const float t = static_cast<float>(worldTime_);
    const D2 d = pl.moveTarget;
    const D2 delta{d.x - pl.pos.x, d.z - pl.pos.z};
    const float dist = dlen(delta);
    if (dist > 2.2f) {
        const int dots = std::min(10, static_cast<int>(dist));
        for (int i = 1; i <= dots; ++i) {
            const float k = static_cast<float>(i) / static_cast<float>(dots + 1);
            const D2 q{pl.pos.x + delta.x * k, pl.pos.z + delta.z * k};
            const V2 s = cam_.project(q.x, q.z, 0.05);
            p.circle(s, std::max(1.6f, 0.05f * cam_.pxPerUnit()), fade(Jade, 0.18f + 0.28f * k), 8);
        }
    }
    const float pulse = 0.5f + 0.5f * std::sin(t * 7.0f);
    gRing(p, cam_, d, 0.42f + 0.10f * pulse, 0.07, 0.055f, fade(Jade, 0.85f), 28);
    gRing(p, cam_, d, 0.20f, 0.07, 0.05f, fade(MoonWhite, 0.9f), 20);
    gDisc(p, cam_, d, 0.09f, 0.075, fade(MoonWhite, 0.95f), 12);
}

void Game::drawEnemyTelegraphs(Painter& p) const {
    for (const Enemy& e : enemies_) {
        if (!e.alive) continue;
        if (e.state == EnemyState::Windup) {
            const float prog = clamp01(e.stateT / e.windupDur);
            const float radius = e.hitRange + 0.25f;
            const float halfAng = e.variant == 1 ? 0.92f : 0.86f;
            gCone(p, cam_, e.pos, radius, 0.045, e.attackDir, halfAng,
                  fade(Cinnabar, 0.08f + 0.15f * prog), fade(Cinnabar, 0.50f + 0.38f * prog),
                  fade(GoldBright, 0.45f + 0.45f * prog), easeOutCubic(prog));
        } else if (e.state == EnemyState::Strike) {
            const float k = clamp01(e.stateT / e.strikeDur);
            gCone(p, cam_, e.pos, e.hitRange + 0.2f, 0.05, e.attackDir, 0.90f,
                  fade(Blood, 0.20f * (1.0f - k)), fade(Blood, 0.50f * (1.0f - k)), fade(Blood, 0.0f), 0.0f);
        }
    }
}

// ============================================================================
// Primeval Stone pickups
// ============================================================================

void Game::drawPickup(Painter& p, const Pickup& pk) const {
    const float u = cam_.pxPerUnit();
    const float scale = pk.dropped ? 0.86f : 1.0f;
    const float t = static_cast<float>(worldTime_);
    const float bob = 0.10f * std::sin(t * 2.2f + pk.phase);
    const double totalY = static_cast<double>(pk.y) + 0.44 + static_cast<double>(bob);
    const V2 base = worldToScreen(pk.pos);
    const V2 c = worldToScreen(pk.pos, totalY);
    const float spin = t * 1.35f + pk.phase * 1.7f;
    const float wf = 0.42f + 0.58f * std::fabs(std::cos(spin));
    const bool back = std::sin(spin) < 0.0f;
    const float s = u * scale;

    p.glow(c, 0.92f * s, A(GoldBright, 0.28f + 0.08f * std::sin(t * 3.0f + pk.phase)), 4);
    p.line(base + V2{0.0f, -0.04f * s}, c + V2{0.0f, -0.30f * s}, 0.055f * s, A(GoldBright, 0.09f));
    p.line(base + V2{0.0f, -0.04f * s}, c + V2{0.0f, -0.30f * s}, 0.020f * s, A(MoonWhite, 0.16f));

    auto Q = [&](float x, float y) { return c + V2{x * s, y * s}; };
    const V2 T = Q(0.0f, -0.46f), UR = Q(0.24f * wf, -0.12f), R = Q(0.20f * wf, 0.10f);
    const V2 BR = Q(0.12f * wf, 0.24f), B = Q(0.0f, 0.40f), BL = Q(-0.12f * wf, 0.24f);
    const V2 L = Q(-0.20f * wf, 0.10f), UL = Q(-0.24f * wf, -0.12f);

    const Color lit = lighten(GoldBright, 0.20f);
    const Color mid = rgba(212, 166, 86, 255);
    const Color dark = rgba(154, 110, 54, 255);
    const Color leftC = back ? dark : lit;
    const Color rightC = back ? lit : mid;
    const V2 lf[5] = {T, UL, L, BL, B};
    const V2 rf[5] = {T, UR, R, BR, B};
    p.polygon(lf, 5, leftC);
    p.polygon(rf, 5, rightC);
    const V2 under[4] = {L, BL, B, Q(0.0f, 0.14f)};
    p.polygon(under, 4, A(darken(mid, 0.28f), 0.72f));

    // inner "primeval sea" core
    const V2 core[4] = {Q(0.0f, -0.28f), Q(0.105f * wf, 0.02f), Q(0.0f, 0.235f), Q(-0.105f * wf, 0.02f)};
    p.polygon(core, 4, A(mixColor(Moon, Jade, 0.35f), 0.92f));
    const V2 coreHot[4] = {Q(0.0f, -0.12f), Q(0.045f * wf, 0.02f), Q(0.0f, 0.12f), Q(-0.045f * wf, 0.02f)};
    p.polygon(coreHot, 4, A(MoonWhite, 0.95f));

    p.line(T, L, 0.028f * s, A(WoodDark, 0.46f), true);
    p.line(L, B, 0.028f * s, A(WoodDark, 0.46f), true);
    p.line(T, R, 0.028f * s, A(WoodDark, 0.34f), true);
    p.line(R, B, 0.028f * s, A(WoodDark, 0.34f), true);
    p.line(T, B, 0.022f * s, A(Parchment, 0.30f), true);

    const float tw = 0.5f + 0.5f * std::sin(t * 4.0f + pk.phase);
    if (tw > 0.30f) {
        const V2 g = Q(-0.17f * wf, -0.26f);
        const float gl = (0.18f + 0.16f * tw) * s;
        const Color gc = A(MoonWhite, 0.50f + 0.40f * tw);
        p.line(g + V2{-gl, 0.0f}, g + V2{gl, 0.0f}, 0.032f * s, gc);
        p.line(g + V2{0.0f, -gl}, g + V2{0.0f, gl}, 0.032f * s, gc);
        p.circle(g, 0.055f * s, gc, 8);
    }
}

// ============================================================================
// Villagers - parameterised puppets, no clips and no skeletons
// ============================================================================

void Game::drawVillager(Painter& p, const Villager& v) const {
    const float u = cam_.pxPerUnit() * v.scale;
    const V2 anchor = worldToScreen(v.pos);
    const float screenDir = std::cos(v.facing) - std::sin(v.facing);
    const float flip = screenDir < -0.02f ? -1.0f : 1.0f;
    const float stride = v.walking ? std::sin(v.phase) : 0.0f;
    const float bob = v.walking ? std::fabs(std::sin(v.phase)) * 0.035f * u : 0.0f;
    const float breath = 0.010f * std::sin(v.idleT * 2.1f + v.phase) * u;
    const V2 o = anchor + V2{0.0f, -bob + breath};
    auto P = [&](float x, float y) { return o + V2{x * u * flip, y * u}; };

    Color robe = rgba(94, 82, 58, 255);
    Color trim = rgba(146, 129, 101, 255);
    switch (static_cast<VillagerRole>(v.role)) {
        case VillagerRole::Farmer: robe = rgba(94, 82, 58, 255); trim = SoilLight; break;
        case VillagerRole::Guard: robe = rgba(52, 62, 74, 255); trim = Cinnabar; break;
        case VillagerRole::Merchant: robe = rgba(96, 64, 52, 255); trim = Gold; break;
        case VillagerRole::Student: robe = rgba(60, 92, 84, 255); trim = Jade; break;
        case VillagerRole::Elder: robe = rgba(88, 84, 76, 255); trim = Parchment; break;
    }
    const Color robeDk = shade(robe, 0.72f);
    const Color robeLt = lighten(robe, 0.16f);
    const Color skin = Skin;
    const Color hair = Hair;

    p.ellipse(anchor + V2{0.04f * u, 0.02f * u}, 0.34f * u, 0.145f * u, Shadow, 16);

    // legs
    for (int i = 0; i < 2; ++i) {
        const float side = (i == 0) ? -1.0f : 1.0f;
        const float sw = stride * 0.10f * side;
        p.line(P(side * 0.075f, -0.42f), P(side * 0.075f + sw, -0.02f), 0.11f * u,
               i == 0 ? robeDk : robe, true);
    }

    // robe: hem wide, shoulders narrow
    const V2 robePts[6] = {P(-0.19f, -1.10f), P(0.19f, -1.10f), P(0.24f, -0.55f),
                           P(0.27f, -0.06f), P(-0.27f, -0.06f), P(-0.24f, -0.55f)};
    p.polygon(robePts, 6, robe);
    const V2 robeLit[4] = {P(0.05f, -1.09f), P(0.19f, -1.10f), P(0.24f, -0.55f), P(0.27f, -0.06f)};
    p.polygon(robeLit, 4, robeLt);
    p.line(P(-0.25f, -0.10f), P(0.25f, -0.10f), 0.035f * u, trim, true);

    // sash
    const V2 sashQ[4] = {P(-0.205f, -0.62f), P(0.205f, -0.62f), P(0.20f, -0.48f), P(-0.20f, -0.48f)};
    p.polygon(sashQ, 4, trim);
    p.line(P(-0.19f, -0.55f), P(0.19f, -0.55f), 0.02f * u, shade(trim, 0.7f), true);

    // arms, swinging against the stride
    p.line(P(-0.18f, -1.00f), P(-0.26f - 0.03f * stride, -0.55f), 0.085f * u, robeDk, true);
    p.line(P(0.18f, -1.00f), P(0.26f + 0.03f * stride, -0.55f), 0.085f * u, robe, true);
    p.circle(P(0.27f + 0.03f * stride, -0.51f), 0.045f * u, skin, 10);

    // neck + head
    p.line(P(0.0f, -1.10f), P(0.0f, -1.22f), 0.075f * u, SkinShade, true);
    p.circle(P(0.0f, -1.38f), 0.125f * u, skin, 16);
    const V2 hairCap[7] = {P(-0.11f, -1.34f), P(-0.13f, -1.46f), P(-0.05f, -1.53f),
                           P(0.07f, -1.53f), P(0.14f, -1.45f), P(0.12f, -1.35f), P(0.0f, -1.40f)};
    p.polygon(hairCap, 7, hair);
    p.circle(P(0.0f, -1.54f), 0.05f * u, hair, 10);

    // role headwear / props
    if (static_cast<VillagerRole>(v.role) == VillagerRole::Farmer) {
        // conical straw hat
        p.triangle(P(-0.22f, -1.47f), P(0.22f, -1.47f), P(0.0f, -1.66f), rgba(176, 150, 98, 255));
        p.line(P(-0.22f, -1.47f), P(0.22f, -1.47f), 0.025f * u, rgba(120, 100, 64, 255), true);
    } else if (static_cast<VillagerRole>(v.role) == VillagerRole::Guard) {
        // spear
        p.line(P(0.30f, 0.06f), P(0.30f, -1.55f), 0.025f * u, WoodDark, true);
        p.triangle(P(0.26f, -1.55f), P(0.34f, -1.55f), P(0.30f, -1.74f), StoneLight);
    } else if (static_cast<VillagerRole>(v.role) == VillagerRole::Merchant) {
        // fan
        const V2 fanC = P(0.30f, -0.62f);
        p.triangle(fanC, fanC + V2{-0.08f * u, -0.16f * u}, fanC + V2{0.12f * u, -0.10f * u}, Parchment);
        p.line(fanC, fanC + V2{0.02f * u, -0.13f * u}, 0.014f * u, WoodDark, true);
    } else if (static_cast<VillagerRole>(v.role) == VillagerRole::Elder) {
        // walking staff
        p.line(P(0.30f, 0.04f), P(0.26f, -1.30f), 0.03f * u, Wood, true);
        p.circle(P(0.26f, -1.33f), 0.05f * u, Gold, 8);
    }

    // carried primeval stones (the spring keeper's well -> treasury route)
    for (int i = 0; i < v.carry; ++i) {
        const V2 q = P(0.18f + 0.09f * static_cast<float>(i), -0.72f);
        const V2 gem[4] = {q + V2{0.0f, -0.07f * u}, q + V2{0.05f * u, 0.0f},
                           q + V2{0.0f, 0.07f * u}, q + V2{-0.05f * u, 0.0f}};
        p.polygon(gem, 4, GoldBright);
    }
}

// ============================================================================
// Enemies - Bloodfang Hound & Rogue Gu Master
// ============================================================================

namespace {
Color litBy(Color c, float flash, float alpha) {
    return fade(mixColor(c, MoonWhite, clamp01(flash) * 0.68f), alpha);
}
}  // namespace

void Game::drawEnemy(Painter& p, const Enemy& e) const {
    const float u = cam_.pxPerUnit();
    const float t = e.animT;
    float fadeA = 1.0f;
    float fall = 0.0f;
    if (e.state == EnemyState::Dead) {
        fall = easeInCubic(clamp01(e.deathT / 0.34f));
        fadeA = 1.0f - smoothstep(0.26f, 0.62f, e.deathT);
        if (fadeA <= 0.015f) return;
    }

    const V2 anchor = worldToScreen(e.pos);
    const float screenDir = std::cos(e.facing) - std::sin(e.facing);
    const float flip = screenDir < -0.02f ? -1.0f : 1.0f;
    const float flash = e.hitFlash;

    // --- pose from state machine ------------------------------------------
    float windup = 0.0f;
    float lunge = 0.0f;
    float sag = 0.0f;
    if (e.state == EnemyState::Windup) {
        windup = clamp01(e.stateT / std::max(0.01f, e.windupDur));
    } else if (e.state == EnemyState::Strike) {
        lunge = 1.0f - clamp01(e.stateT / std::max(0.01f, e.strikeDur));
    } else if (e.state == EnemyState::Recover) {
        sag = std::sin(clamp01(e.stateT / std::max(0.01f, e.recoverDur)) * PI);
    }
    const float crouch = easeOutCubic(windup);
    const float chaseStep = e.state == EnemyState::Chase ? 1.0f : 0.0f;

    if (e.variant == 1) {
        // ---------------------------------------------------------------- hound
        const float stride = std::sin(t * 12.5f) * chaseStep;
        const float shake = windup > 0.15f ? std::sin(t * 68.0f) * 0.018f * windup : 0.0f;
        Xf f;
        f.o = anchor + V2{shake * u * flip, 0.0f};
        f.u = u;
        f.flip = flip;
        f.sx = 1.0f + 0.16f * lunge + 0.10f * crouch;
        f.sy = 1.0f - 0.15f * crouch + 0.05f * lunge - 0.06f * sag;
        f.rot = -1.14f * fall * flip;
        f.pivotY = 0.0f;
        if (fall > 0.0f) f.o += V2{-0.18f * u * fall * flip, 0.0f};

        const Color cDark = litBy(HoundDark, flash, fadeA);
        const Color cMid = litBy(HoundMid, flash, fadeA);
        const Color cLight = litBy(HoundLight, flash, fadeA);
        const Color cBelly = litBy(rgba(78, 54, 44, 255), flash, fadeA * 0.92f);
        const Color eyeC = fade(mixColor(Cinnabar, GoldBright, 0.25f + 0.55f * crouch), fadeA);

        // tail: tapered, whipping faster while chasing
        {
            const float sway = std::sin(t * (chaseStep > 0.5f ? 9.0f : 2.8f)) * (chaseStep > 0.5f ? 0.16f : 0.07f);
            const float tx[5] = {-0.50f, -0.70f, -0.87f, -0.98f, -1.02f + sway};
            const float ty[5] = {-0.86f, -0.92f, -1.02f, -1.18f, -1.34f + 0.04f * std::fabs(sway)};
            const float tw[5] = {0.20f, 0.17f, 0.13f, 0.085f, 0.03f};
            stripXf(p, f, tx, ty, tw, 5, cMid);
            p.circle(f.P(tx[4], ty[4]), 0.055f * u, cDark, 8);
        }

        // far-side legs
        {
            const float a = stride * 0.20f;
            const float bx[3] = {-0.40f - a, -0.40f - a * 0.5f, -0.38f + a};
            const float by[3] = {-0.62f, -0.32f, 0.03f};
            const float bw[3] = {0.21f, 0.16f, 0.15f};
            stripXf(p, f, bx, by, bw, 3, cDark);
            p.ellipse(f.P(bx[2] + 0.04f, 0.02f), 0.115f * u, 0.055f * u, cDark, 10);

            const float fx_[3] = {0.36f + a, 0.38f + a * 0.5f, 0.40f - a};
            const float fy_[3] = {-0.62f, -0.32f, 0.03f};
            stripXf(p, f, fx_, fy_, bw, 3, cDark);
            p.ellipse(f.P(fx_[2] + 0.04f, 0.02f), 0.115f * u, 0.055f * u, cDark, 10);
        }

        // barrel body
        ellipseXf(p, f, -0.02f, -0.80f, 0.62f, 0.31f, cMid, 18);
        ellipseXf(p, f, -0.02f, -0.70f, 0.48f, 0.15f, cBelly, 16);
        ellipseXf(p, f, -0.10f, -0.92f, 0.42f, 0.12f, cLight, 14);

        // ragged mane along the spine
        for (int i = 0; i < 5; ++i) {
            const float mx = -0.46f + 0.20f * static_cast<float>(i);
            const float mh = 0.20f + 0.05f * std::sin(static_cast<float>(i) * 1.7f + t * 3.0f);
            const float lean = -0.10f - 0.03f * static_cast<float>(i);
            const V2 tuft[3] = {f.P(mx - 0.11f, -0.99f), f.P(mx + lean, -0.99f - mh),
                                f.P(mx + 0.12f, -0.97f)};
            p.polygon(tuft, 3, cDark);
        }

        // near-side legs
        {
            const float a = -stride * 0.20f;
            const float bx[3] = {-0.32f - a, -0.32f - a * 0.5f, -0.30f + a};
            const float by[3] = {-0.62f, -0.31f, 0.035f};
            const float bw[3] = {0.22f, 0.17f, 0.15f};
            stripXf(p, f, bx, by, bw, 3, cMid);
            p.ellipse(f.P(bx[2] + 0.04f, 0.03f), 0.12f * u, 0.06f * u, cDark, 10);

            const float fx_[3] = {0.30f + a, 0.32f + a * 0.5f, 0.32f - a};
            const float fy_[3] = {-0.64f, -0.32f, 0.035f};
            stripXf(p, f, fx_, fy_, bw, 3, cMid);
            p.ellipse(f.P(fx_[2] + 0.04f, 0.03f), 0.12f * u, 0.06f * u, cDark, 10);
        }

        // neck + head
        {
            const float nx[3] = {0.34f, 0.52f, 0.65f};
            const float ny[3] = {-0.82f, -0.92f, -1.02f};
            const float nw[3] = {0.50f, 0.40f, 0.32f};
            stripXf(p, f, nx, ny, nw, 3, cMid);
        }
        // collar with a single gold stud
        p.line(f.P(0.45f, -0.84f), f.P(0.52f, -1.15f), 0.075f * u, cDark, true);
        p.circle(f.P(0.55f, -1.02f), 0.045f * u, litBy(GoldBright, flash, fadeA), 8);

        // ears behind the head
        {
            const V2 earA[3] = {f.P(0.55f, -1.19f), f.P(0.57f, -1.50f), f.P(0.74f, -1.21f)};
            p.polygon(earA, 3, cDark);
            const V2 earB[3] = {f.P(0.72f, -1.18f), f.P(0.82f, -1.43f), f.P(0.90f, -1.15f)};
            p.polygon(earB, 3, cMid);
        }
        ellipseXf(p, f, 0.68f, -1.06f, 0.28f, 0.225f, cMid, 18);
        ellipseXf(p, f, 0.64f, -1.10f, 0.17f, 0.11f, cLight, 12);

        // open jaw when winding up / striking
        const float jawOpen = (e.state == EnemyState::Windup)
                                  ? 0.08f + 0.20f * easeOutCubic(windup)
                                  : (e.state == EnemyState::Strike ? 0.26f * lunge + 0.04f : 0.03f);
        {
            // lower jaw first (behind snout)
            const V2 jaw[4] = {f.P(0.76f, -0.955f + jawOpen * 0.2f), f.P(1.10f, -0.935f + jawOpen * 0.55f),
                               f.P(1.06f, -0.865f + jawOpen), f.P(0.82f, -0.89f + jawOpen)};
            p.polygon(jaw, 4, cDark);
            // teeth on lower jaw
            for (int i = 0; i < 3; ++i) {
                const float tx = 0.86f + 0.08f * static_cast<float>(i);
                const V2 tooth[3] = {f.P(tx, -0.90f + jawOpen * 0.92f), f.P(tx + 0.035f, -0.99f + jawOpen * 0.62f),
                                     f.P(tx + 0.065f, -0.895f + jawOpen * 0.95f)};
                p.polygon(tooth, 3, fade(MoonWhite, fadeA));
            }
            // upper snout
            const V2 snout[5] = {f.P(0.76f, -1.19f), f.P(1.00f, -1.11f), f.P(1.16f, -1.035f),
                                 f.P(1.12f, -0.975f), f.P(0.78f, -0.95f)};
            p.polygon(snout, 5, cMid);
            p.line(f.P(0.80f, -1.16f), f.P(1.08f, -1.075f), 0.055f * u, cLight, true);
            // nose
            circleXf(p, f, 1.135f, -1.015f, 0.062f, cDark, 10);
            // upper fangs
            for (int i = 0; i < 2; ++i) {
                const float tx = 0.94f + 0.11f * static_cast<float>(i);
                const V2 fang[3] = {f.P(tx, -0.965f), f.P(tx + 0.028f, -0.86f + jawOpen * 0.1f),
                                    f.P(tx + 0.062f, -0.965f)};
                p.polygon(fang, 3, fade(MoonWhite, fadeA));
            }
        }

        // glowing eye
        {
            const V2 eye = f.P(0.775f, -1.105f);
            p.glow(eye, 0.26f * u, fade(eyeC, 0.35f + 0.3f * crouch), 3);
            p.circle(eye, 0.062f * u, eyeC, 12);
            p.circle(eye + V2{0.015f * u * flip, 0.0f}, 0.024f * u, fade(Ink, fadeA * 0.85f), 8);
            p.line(f.P(0.68f, -1.20f), f.P(0.865f, -1.155f), 0.055f * u, cDark, true);
        }
        return;
    }

    // ------------------------------------------------------------------ rogue
    // A tall, cloaked rogue Gu Master with a blood-red sabre and an orbiting
    // Blood Gu mote in the off-hand.
    const float stride = std::sin(t * 8.0f) * chaseStep;
    const float bob = std::fabs(std::sin(t * 8.0f)) * 0.05f * chaseStep;
    Xf f;
    f.o = anchor + V2{0.0f, -bob * u};
    f.u = u;
    f.flip = flip;
    f.sx = 1.0f + 0.05f * crouch - 0.04f * sag;
    f.sy = 1.0f - 0.05f * crouch - 0.04f * sag + 0.03f * lunge;
    f.rot = -1.12f * fall * flip;
    f.pivotY = 0.0f;
    if (fall > 0.0f) f.o += V2{-0.22f * u * fall * flip, 0.0f};

    const Color cDark = litBy(RogueDark, flash, fadeA);
    const Color cMid = litBy(RogueMid, flash, fadeA);
    const Color cLight = litBy(RogueLight, flash, fadeA);
    const Color cSkin = litBy(RogueSkin, flash, fadeA);
    const Color cSash = litBy(Cinnabar, flash, fadeA);
    const Color cSashDk = litBy(CinnabarDk, flash, fadeA);
    const Color cHair = litBy(rgba(22, 22, 30, 255), flash, fadeA);
    const Color cGold = litBy(Gold, flash, fadeA);

    const float hem = 0.035f * std::sin(t * 2.6f) - (chaseStep > 0.5f ? 0.05f : 0.0f);
    const float atkPose = (e.state == EnemyState::Windup) ? clamp01(e.stateT / std::max(0.01f, e.windupDur))
                          : (e.state == EnemyState::Strike) ? 2.0f + clamp01(e.stateT / std::max(0.01f, e.strikeDur))
                          : (e.state == EnemyState::Recover) ? 3.0f + clamp01(e.stateT / std::max(0.01f, e.recoverDur))
                                                             : -1.0f;
    const float baseSwing = 0.80f + 0.045f * std::sin(t * 2.2f);
    float swing = baseSwing;
    if (atkPose >= 0.0f && atkPose < 1.0f) {
        swing = lerpf(baseSwing, -1.92f, easeOutCubic(atkPose));
    } else if (atkPose >= 2.0f && atkPose < 3.0f) {
        swing = lerpf(-1.92f, 1.02f, easeOutCubic(atkPose - 2.0f));
    } else if (atkPose >= 3.0f) {
        swing = lerpf(1.02f, baseSwing, easeInOutCubic(clamp01(atkPose - 3.0f)));
    }

    // boots showing under the hem
    for (int i = 0; i < 2; ++i) {
        const float side = (i == 0) ? -1.0f : 1.0f;
        const float sw = -stride * 0.13f * side;
        const V2 top = f.P(side * 0.16f + sw * 0.4f, -0.26f);
        const V2 bottom = f.P(side * 0.19f + sw, -0.025f);
        p.line(top, bottom, 0.19f * u, cDark, true);
        p.ellipse(bottom + V2{0.05f * u * flip, 0.015f * u}, 0.13f * u, 0.06f * u, cDark, 12);
        p.line(bottom + V2{-0.06f * u * flip, -0.025f * u}, bottom + V2{0.11f * u * flip, -0.025f * u},
               0.028f * u, fade(cSash, fadeA * 0.85f), true);
    }

    // far arm + Blood Gu orb
    const V2 orbPos = f.P(-0.40f, -1.16f + 0.035f * std::sin(t * 3.4f));
    {
        const float ox[3] = {-0.15f, -0.38f, -0.39f};
        const float oy[3] = {-1.35f, -1.16f, -1.05f};
        const float ow[3] = {0.24f, 0.21f, 0.15f};
        stripXf(p, f, ox, oy, ow, 3, cDark);
        p.line(f.P(-0.42f, -1.09f), f.P(-0.36f, -1.055f), 0.075f * u, cSashDk, true);
    }

    // cloak / robe
    {
        const V2 sideShade[7] = {f.P(-0.28f, -1.36f), f.P(-0.30f, -0.98f), f.P(-0.52f + hem, -0.12f),
                                 f.P(-0.43f + hem, -0.04f), f.P(-0.10f + hem * 0.6f, -0.03f),
                                 f.P(-0.13f, -0.98f), f.P(-0.12f, -1.36f)};
        p.polygon(sideShade, 7, cDark);

        const V2 robe[8] = {f.P(-0.27f, -1.36f), f.P(0.27f, -1.36f), f.P(0.27f, -0.98f),
                            f.P(0.50f + hem * 0.4f, -0.10f), f.P(0.32f + hem * 0.5f, -0.005f),
                            f.P(-0.43f + hem, -0.045f), f.P(-0.52f + hem, -0.12f), f.P(-0.30f, -0.98f)};
        p.polygon(robe, 8, cMid);

        const V2 lit[6] = {f.P(0.08f, -1.34f), f.P(0.27f, -1.36f), f.P(0.27f, -0.98f),
                           f.P(0.50f + hem * 0.4f, -0.10f), f.P(0.33f + hem * 0.45f, -0.01f),
                           f.P(0.16f + hem * 0.35f, -0.04f)};
        p.polygon(lit, 6, cLight);

        // ragged hem + crimson trim
        const V2 hemPts[5] = {f.P(-0.52f + hem, -0.135f), f.P(-0.22f + hem * 0.8f, -0.075f),
                              f.P(0.05f + hem * 0.6f, -0.11f), f.P(0.32f + hem * 0.5f, -0.06f),
                              f.P(0.49f + hem * 0.4f, -0.12f)};
        p.polyline(hemPts, 5, 0.055f * u, cSash, false, true);
        p.line(f.P(-0.47f + hem, -0.21f), f.P(0.44f + hem * 0.4f, -0.185f), 0.024f * u,
               fade(cGold, fadeA * 0.7f), true);

        // front opening slit
        const V2 slit[4] = {f.P(0.03f, -0.95f), f.P(0.13f, -0.95f), f.P(0.22f + hem * 0.4f, -0.08f),
                            f.P(0.08f + hem * 0.45f, -0.09f)};
        p.polygon(slit, 4, fade(cDark, fadeA * 0.75f));

        // crimson sash
        const V2 sashQ[4] = {f.P(-0.31f, -1.03f), f.P(0.26f, -1.02f), f.P(0.25f, -0.875f), f.P(-0.31f, -0.89f)};
        p.polygon(sashQ, 4, cSash);
        p.line(f.P(-0.31f, -1.025f), f.P(0.26f, -1.015f), 0.03f * u, cSashDk, true);
        const float sway = 0.06f * std::sin(t * 3.1f) + hem * 0.6f;
        const float tx[3] = {0.11f, 0.10f + sway * 0.5f, 0.04f + sway};
        const float ty[3] = {-0.89f, -0.69f, -0.44f};
        const float tw[3] = {0.085f, 0.07f, 0.035f};
        stripXf(p, f, tx, ty, tw, 3, cSash);
        p.circle(f.P(0.11f, -0.95f), 0.062f * u, cGold, 10);
        p.circle(f.P(0.11f, -0.95f), 0.026f * u, fade(cSashDk, fadeA), 8);
    }

    // shoulder mantle with pointed tips
    {
        const V2 mantle[7] = {f.P(-0.42f, -1.37f), f.P(-0.15f, -1.50f), f.P(0.16f, -1.50f),
                              f.P(0.43f, -1.36f), f.P(0.36f, -1.18f), f.P(0.0f, -1.26f), f.P(-0.34f, -1.17f)};
        p.polygon(mantle, 7, cDark);
        const V2 manLit[4] = {f.P(0.03f, -1.49f), f.P(0.16f, -1.50f), f.P(0.43f, -1.36f), f.P(0.36f, -1.18f)};
        p.polygon(manLit, 4, fade(cMid, fadeA));
        p.line(f.P(-0.41f, -1.35f), f.P(-0.33f, -1.19f), 0.042f * u, cSash, true);
        p.line(f.P(-0.33f, -1.19f), f.P(0.0f, -1.27f), 0.042f * u, cSash, true);
        p.line(f.P(0.0f, -1.27f), f.P(0.36f, -1.19f), 0.042f * u, cSash, true);
        p.line(f.P(0.36f, -1.19f), f.P(0.42f, -1.35f), 0.042f * u, cSash, true);
    }

    // hood, head, topknot
    {
        ellipseXf(p, f, -0.015f, -1.755f, 0.235f, 0.25f, cDark, 16);
        // high collar spikes framing the face
        const V2 spikeL[3] = {f.P(-0.22f, -1.72f), f.P(-0.30f, -2.02f), f.P(-0.07f, -1.86f)};
        p.polygon(spikeL, 3, cMid);
        const V2 spikeR[3] = {f.P(0.24f, -1.72f), f.P(0.31f, -1.98f), f.P(0.09f, -1.85f)};
        p.polygon(spikeR, 3, cDark);

        // trailing headband ribbon
        const float rb = std::sin(t * 4.4f) * 0.06f;
        const float rbx[4] = {-0.12f, -0.36f, -0.48f, -0.52f + rb};
        const float rby[4] = {-1.86f, -1.83f + rb * 0.4f, -1.70f + rb, -1.57f + rb * 0.8f};
        const float rbw[4] = {0.085f, 0.075f, 0.06f, 0.03f};
        stripXf(p, f, rbx, rby, rbw, 4, cSash);

        // face
        ellipseXf(p, f, 0.05f, -1.73f, 0.155f, 0.185f, cSkin, 16);
        // hair cap under the hood edge
        const V2 hairCap[7] = {f.P(-0.105f, -1.77f), f.P(-0.14f, -1.90f), f.P(-0.04f, -1.985f),
                               f.P(0.12f, -1.985f), f.P(0.20f, -1.90f), f.P(0.17f, -1.80f),
                               f.P(0.02f, -1.865f)};
        p.polygon(hairCap, 7, cHair);
        // crimson headband
        p.line(f.P(-0.105f, -1.845f), f.P(0.19f, -1.845f), 0.052f * u, cSash, true);
        p.line(f.P(-0.105f, -1.855f), f.P(0.19f, -1.855f), 0.018f * u, cGold, true);
        circleXf(p, f, 0.0f, -2.03f, 0.088f, cHair, 12);
        p.line(f.P(-0.15f, -2.08f), f.P(0.12f, -2.10f), 0.034f * u, cGold, true);
        // narrow, watching eye
        p.line(f.P(0.075f, -1.755f), f.P(0.195f, -1.735f), 0.035f * u, cHair, true);
        circleXf(p, f, 0.14f, -1.712f, 0.032f, fade(mixColor(Cinnabar, GoldBright, 0.25f + 0.35f * crouch), fadeA), 8);
        p.line(f.P(0.10f, -1.64f), f.P(0.17f, -1.63f), 0.028f * u, fade(cSashDk, fadeA * 0.8f), true);
    }

    // front arm + blood sabre
    {
        const float shx = 0.19f;
        const float shy = -1.29f;
        const float armLen = 0.42f;
        const float handX = shx + std::cos(swing) * armLen;
        const float handY = shy + std::sin(swing) * armLen * 0.92f + 0.02f;
        const float elbowX = shx + std::cos(swing - 0.42f) * 0.25f;
        const float elbowY = shy + std::sin(swing - 0.42f) * 0.20f + 0.04f;
        const float ax[3] = {shx - 0.02f, elbowX, handX};
        const float ay[3] = {shy + 0.02f, elbowY, handY};
        const float aw[3] = {0.25f, 0.22f, 0.15f};
        stripXf(p, f, ax, ay, aw, 3, cMid);
        p.line(f.P(shx, shy), f.P(elbowX, elbowY - 0.03f), 0.055f * u, cLight, true);
        // sleeve cuff
        p.line(f.P(handX - 0.065f, handY - 0.08f), f.P(handX + 0.02f, handY + 0.075f), 0.095f * u, cSash, true);

        const float bladeAng = swing + 0.24f;
        const V2 bd{std::cos(bladeAng), std::sin(bladeAng)};
        const V2 bn{-bd.y, bd.x};
        auto BP = [&](float along, float side) {
            const float curve = 0.13f * (along / 1.15f) * (along / 1.15f);
            return f.P(handX + bd.x * along + bn.x * (side + curve),
                       handY + bd.y * along + bn.y * (side + curve));
        };
        const float charge = (e.state == EnemyState::Windup) ? crouch : 0.25f;
        p.glow(BP(0.62f, 0.0f), (0.48f + 0.25f * charge) * u, fade(Cinnabar, 0.26f + 0.25f * charge), 3);
        if (e.state == EnemyState::Strike) {
            p.glow(BP(0.7f, 0.0f), 0.62f * u, fade(Cinnabar, 0.34f * lunge + 0.08f), 3);
        }

        // handle + guard
        p.line(BP(-0.20f, 0.0f), BP(0.03f, 0.0f), 0.085f * u, cHair, true);
        p.line(BP(-0.21f, 0.0f), BP(-0.10f, 0.0f), 0.03f * u, cGold, true);
        p.circle(BP(-0.225f, 0.0f), 0.052f * u, cGold, 10);
        // broad crimson sabre
        const V2 blade[7] = {BP(0.07f, -0.055f), BP(0.46f, -0.105f), BP(0.86f, -0.075f), BP(1.19f, 0.075f),
                             BP(0.86f, 0.105f), BP(0.46f, 0.095f), BP(0.07f, 0.05f)};
        p.polygon(blade, 7, litBy(Cinnabar, flash, fadeA));
        const V2 bevel[5] = {BP(0.10f, 0.015f), BP(1.10f, 0.062f), BP(0.86f, 0.105f), BP(0.46f, 0.095f),
                             BP(0.07f, 0.05f)};
        p.polygon(bevel, 5, litBy(CinnabarDk, flash, fadeA));
        p.line(BP(0.09f, -0.048f), BP(1.12f, 0.04f), 0.035f * u, fade(mixColor(MoonWhite, Cinnabar, 0.35f), fadeA), true);
        p.line(BP(0.05f, -0.125f), BP(0.05f, 0.12f), 0.075f * u, cGold, true);

        p.circle(f.P(handX, handY), 0.064f * u, cSkin, 12);
        p.line(f.P(handX - 0.03f, handY - 0.02f), f.P(handX + 0.035f, handY + 0.03f), 0.022f * u,
               fade(cSashDk, fadeA), true);
    }

    // Blood Gu mote hovering beside the off-hand
    {
        const float pulse = 0.5f + 0.5f * std::sin(t * 5.0f + 1.0f);
        p.glow(orbPos, (0.34f + 0.08f * pulse) * u, fade(Cinnabar, 0.34f + 0.16f * pulse), 4);
        p.circle(orbPos, 0.10f * u, litBy(Cinnabar, flash, fadeA), 12);
        p.circle(orbPos, 0.052f * u, litBy(GoldBright, flash, fadeA), 10);
        for (int i = 0; i < 2; ++i) {
            const float a = t * 3.6f + static_cast<float>(i) * PI;
            const V2 q = orbPos + V2{std::cos(a) * 0.22f * u, std::sin(a) * 0.10f * u - 0.02f * u};
            p.circle(q, 0.032f * u, fade(mixColor(Cinnabar, GoldBright, 0.4f), fadeA), 8);
        }
    }

    if (flash > 0.05f) {
        const V2 fl[6] = {f.P(-0.27f, -1.36f), f.P(0.27f, -1.36f), f.P(0.50f + hem * 0.4f, -0.10f),
                          f.P(0.32f + hem * 0.5f, -0.005f), f.P(-0.43f + hem, -0.045f), f.P(-0.30f, -0.98f)};
        p.polygon(fl, 6, fade(MoonWhite, 0.38f * flash));
        ellipseXf(p, f, 0.02f, -1.74f, 0.20f, 0.23f, fade(MoonWhite, 0.38f * flash), 12);
    }
}

// ============================================================================
// Projectiles, slashes, particles
// ============================================================================

void Game::drawProjectile(Painter& p, const Projectile& pr) const {
    const float u = cam_.pxPerUnit();
    const float t = clamp01(pr.t);
    const float t0 = std::max(0.0f, t - 0.24f);
    const int n = 12;

    // curved trail sampled from the same Bezier the simulation flies along
    V2 pts[16];
    float ws[16];
    float wsGlow[16];
    for (int i = 0; i <= n; ++i) {
        const float fi = static_cast<float>(i) / static_cast<float>(n);
        const float tt = t0 + (t - t0) * fi;
        const D2 q = pr.path.at(tt);
        const double hy = 0.85 + std::sin(PI * tt) * pr.height;
        pts[i] = cam_.project(q.x, q.z, hy);
        const float taper = std::pow(fi, 1.25f);
        ws[i] = std::max(1.0f, (0.10f + 0.22f * taper) * u);
        wsGlow[i] = std::max(1.0f, (0.24f + 0.42f * taper) * u);
    }
    p.strip(pts, wsGlow, n + 1, fade(Jade, 0.14f));
    p.strip(pts, ws, n + 1, fade(Moon, 0.52f));

    const D2 g = pr.path.at(t);
    const float h = 0.85f + std::sin(PI * t) * pr.height + 0.30f;
    const V2 c = cam_.project(g.x, g.z, h);
    const D2 ga = pr.path.at(std::min(1.0f, t + 0.025f));
    const D2 gb = pr.path.at(std::max(0.0f, t - 0.025f));
    V2 tang = normalized(cam_.project(ga.x, ga.z, h) - cam_.project(gb.x, gb.z, h), {1.0f, 0.0f});
    const V2 perp{-tang.y, tang.x};

    p.glow(c, 1.15f * u, fade(Moon, 0.28f), 4);
    p.glow(c, 0.62f * u, fade(Jade, 0.30f), 3);

    // crescent blade: outer arc + inner arc
    V2 cres[17];
    const float R = 0.46f * u;
    const float Rin = 0.29f * u;
    const int arcN = 8;
    for (int i = 0; i <= arcN; ++i) {
        const float a = lerpf(-1.38f, 1.38f, static_cast<float>(i) / static_cast<float>(arcN));
        cres[i] = c + (tang * std::cos(a) + perp * std::sin(a)) * R;
    }
    for (int i = arcN; i >= 0; --i) {
        const float a = lerpf(-1.22f, 1.22f, static_cast<float>(i) / static_cast<float>(arcN));
        cres[arcN + 1 + (arcN - i)] = c - tang * (0.10f * u) + (tang * std::cos(a) + perp * std::sin(a)) * Rin;
    }
    p.polygon(cres, 18, fade(Moon, 0.92f));
    // bright inner edge
    V2 edge[9];
    for (int i = 0; i <= arcN; ++i) {
        const float a = lerpf(-1.20f, 1.20f, static_cast<float>(i) / static_cast<float>(arcN));
        edge[i] = c - tang * (0.02f * u) + (tang * std::cos(a) + perp * std::sin(a)) * (R * 0.82f);
    }
    p.polyline(edge, arcN + 1, std::max(1.5f, 0.07f * u), fade(MoonWhite, 0.95f), false, true);

    // jade core + orbiting motes
    p.circle(c + tang * (-0.06f * u), 0.13f * u, fade(MoonWhite, 0.95f), 12);
    p.circle(c + tang * (-0.06f * u), 0.065f * u, fade(Jade, 0.95f), 10);
    for (int i = 0; i < 4; ++i) {
        const float ph = static_cast<float>(i) * 1.7f + t * 18.0f;
        const V2 q = c - tang * (0.45f * u + 0.16f * u * static_cast<float>(i)) +
                     perp * (std::sin(ph) * (0.22f + 0.05f * static_cast<float>(i)) * u);
        p.circle(q, (0.055f - 0.009f * static_cast<float>(i)) * u, fade(i & 1 ? Jade : MoonWhite, 0.80f), 8);
    }
}

void Game::drawSlash(Painter& p, const SlashFx& s) const {
    const float k = clamp01(s.t / std::max(0.001f, s.dur));
    const float spread = 1.0f - std::pow(1.0f - k, 2.2f);
    const float a0 = s.angle - s.arcHalf + 2.0f * s.arcHalf * clamp01(k * 1.35f - 0.34f);
    const float a1 = s.angle - s.arcHalf + 2.0f * s.arcHalf * clamp01(spread * 1.62f);
    if (a1 - a0 < 0.01f) return;
    const float fadeK = std::pow(1.0f - k, 1.15f);
    const float shrink = 1.0f - 0.28f * k;
    const Color col = fade(s.color, fadeK);

    // broad soft under-sweep near the ground gives the arc weight
    gArcRibbon(p, cam_, s.pos, s.radius * 0.97f, s.height * 0.35, a0, a1, s.thickness * 1.5f * shrink,
               fade(s.color, fadeK * 0.10f), true, 20);
    // outer glow + main blade + white-hot core
    gArcRibbon(p, cam_, s.pos, s.radius, s.height, a0, a1, s.thickness * 2.0f * shrink,
               fade(s.color, fadeK * 0.20f), true, 22);
    gArcRibbon(p, cam_, s.pos, s.radius, s.height, a0, a1, s.thickness * shrink, col, true, 22);
    gArcRibbon(p, cam_, s.pos, s.radius * 0.995f, s.height, a0, a1, s.thickness * 0.40f * shrink,
               fade(MoonWhite, fadeK * 0.86f), true, 22);

    // bright leading tip spark
    const D2 tipD{s.pos.x + std::cos(a1) * s.radius, s.pos.z + std::sin(a1) * s.radius};
    const V2 tip = cam_.project(tipD.x, tipD.z, s.height);
    const float u = cam_.pxPerUnit();
    p.glow(tip, 0.34f * u, fade(s.color, fadeK * 0.45f), 3);
    p.circle(tip, 0.075f * u * (0.6f + 0.6f * (1.0f - k)), fade(MoonWhite, fadeK * 0.9f), 8);
}

void Game::drawEnemyBars(Painter& p) const {
    const float u = cam_.pxPerUnit();
    for (const Enemy& e : enemies_) {
        if (!e.alive) continue;
        const bool hurt = e.hp < e.maxHp - 0.5f;
        const bool engaged = e.state == EnemyState::Windup || e.state == EnemyState::Strike;
        if (!hurt && !engaged) continue;
        const float height = e.variant == 1 ? 1.78f : 2.42f;
        const V2 c = cam_.project(e.pos.x, e.pos.z, height);
        if (c.x < -80.0f || c.x > cam_.viewW + 80.0f || c.y < -40.0f || c.y > cam_.viewH + 40.0f) continue;
        const float w = (e.variant == 1 ? 1.0f : 1.15f) * u;
        const float h = std::max(4.0f, 0.105f * u);
        const float x = c.x - w * 0.5f;
        const float y = c.y;
        const float frac = clamp01(e.hp / e.maxHp);
        p.rect(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, fade(Ink, 0.86f));
        p.rect(x, y, w, h, rgba(70, 50, 46, 255));
        if (frac > 0.005f) {
            p.rect(x, y, w * frac, h, e.variant == 1 ? rgba(190, 78, 58, 255) : rgba(171, 76, 96, 255));
            p.rect(x, y, w * frac, std::max(1.0f, h * 0.34f), fade(Color{255, 255, 255, 255}, 0.16f));
        }
        p.rect(x + w * 0.5f, y, 1.0f, h, fade(Ink, 0.35f));
    }
}

// ============================================================================
// World pass
// ============================================================================

void Game::renderWorld() {
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float u = cam_.pxPerUnit();

    Painter p;
    p.begin();

    // 1. terrain, village paths, water -------------------------------------
    drawWorldGround(p, world_, cam_, worldTime_);

    // 2. ground-level effects ------------------------------------------------
    for (const RingFx& r : rings_) {
        if (r.delay > 0.0f || r.y > 0.5) continue;
        const float k = clamp01(r.t / std::max(0.001f, r.dur));
        const float e = easeOutCubic(k);
        const float radius = lerpf(r.r0, r.r1, e);
        const float alpha = std::pow(1.0f - k, 1.35f);
        if (r.fill) {
            gDisc(p, cam_, r.pos, radius, r.y, fade(r.color, alpha * 0.55f), 30);
        } else {
            const float thick = r.thick * (0.75f + 0.75f * e);
            gRing(p, cam_, r.pos, radius, r.y, thick, fade(r.color, alpha), 44);
            gRing(p, cam_, r.pos, radius * 0.86f, r.y + 0.004, thick * 0.45f, fade(r.color, alpha * 0.45f), 32);
        }
    }

    drawPickupGroundDecals(p);

    // flat contact shadows (drawn before telegraphs so warning cones stay clear)
    for (const Enemy& e : enemies_) {
        if (!e.alive) continue;
        const V2 a = worldToScreen(e.pos);
        float rx = (e.variant == 1 ? 0.68f : 0.56f) * u;
        float ry = rx * 0.40f;
        if (e.state == EnemyState::Strike) {
            rx *= 1.14f;
            ry *= 0.86f;
        }
        p.ellipse(a + V2{0.10f * u, 0.03f * u}, rx * 1.25f, ry * 1.2f, fade(Shadow, 0.55f), 18);
        p.ellipse(a + V2{0.08f * u, 0.02f * u}, rx, ry, Shadow, 18);
    }
    for (const Pickup& pk : pickups_) {
        if (pk.collected) continue;
        const V2 a = worldToScreen(pk.pos);
        const float rx = (pk.dropped ? 0.24f : 0.33f) * u;
        p.ellipse(a + V2{0.04f * u, 0.01f * u}, rx, rx * 0.42f, fade(Shadow, 0.6f), 14);
    }

    drawEnemyTelegraphs(p);
    drawMoveOrder(p);
    if (state_ != ScreenState::Title) drawPlayerGroundDecals(p);

    // 3. depth-sorted world objects ------------------------------------------
    renderItems_.clear();
    const float minX = static_cast<float>(cam_.x) - cam_.visibleHalfExtent() - 8.0f;
    const float maxX = static_cast<float>(cam_.x) + cam_.visibleHalfExtent() + 8.0f;
    const float minZ = static_cast<float>(cam_.z) - cam_.visibleHalfExtent() - 8.0f;
    const float maxZ = static_cast<float>(cam_.z) + cam_.visibleHalfExtent() + 8.0f;

    for (const auto& entry : world_.chunks()) {
        const Chunk& chunk = entry.second;
        const float age = static_cast<float>(worldTime_ - chunk.loadTime);
        for (const Prop& prop : chunk.props) {
            if (prop.x < minX || prop.x > maxX || prop.z < minZ || prop.z > maxZ) continue;
            // Conservative radius cull for very tall / wide village buildings.
            const float r = propVisualRadius(prop) + 1.0f;
            if (static_cast<float>(prop.x) + r < static_cast<float>(cam_.x) - cam_.visibleHalfExtent() - 5.0f ||
                static_cast<float>(prop.x) - r > static_cast<float>(cam_.x) + cam_.visibleHalfExtent() + 5.0f ||
                static_cast<float>(prop.z) + r < static_cast<float>(cam_.z) - cam_.visibleHalfExtent() - 5.0f ||
                static_cast<float>(prop.z) - r > static_cast<float>(cam_.z) + cam_.visibleHalfExtent() + 5.0f) {
                continue;
            }
            RenderItem it;
            it.depth = static_cast<float>(prop.x + prop.z);
            it.kind = 0;
            it.prop = &prop;
            it.age = age;
            renderItems_.push_back(it);
        }
    }
    for (size_t i = 0; i < pickups_.size(); ++i) {
        const Pickup& pk = pickups_[i];
        if (pk.collected) continue;
        RenderItem it;
        it.depth = static_cast<float>(pk.pos.x + pk.pos.z);
        it.kind = 1;
        it.index = static_cast<int>(i);
        renderItems_.push_back(it);
    }
    for (size_t i = 0; i < enemies_.size(); ++i) {
        const Enemy& e = enemies_[i];
        RenderItem it;
        it.depth = static_cast<float>(e.pos.x + e.pos.z);
        it.kind = 2;
        it.index = static_cast<int>(i);
        renderItems_.push_back(it);
    }
    for (size_t i = 0; i < villagers_.size(); ++i) {
        const Villager& v = villagers_[i];
        if (v.inside) continue;  // at home for the night
        RenderItem it;
        it.depth = static_cast<float>(v.pos.x + v.pos.z);
        it.kind = 5;
        it.index = static_cast<int>(i);
        renderItems_.push_back(it);
    }
    if (state_ == ScreenState::Playing || state_ == ScreenState::Paused ||
        state_ == ScreenState::Victory) {
        RenderItem it;
        it.depth = static_cast<float>(player_.pos.x + player_.pos.z) + 0.001f;
        it.kind = 3;
        renderItems_.push_back(it);

        for (size_t i = 0; i < ghosts_.size(); ++i) {
            RenderItem g;
            g.depth = static_cast<float>(ghosts_[i].pos.x + ghosts_[i].pos.z) - 0.002f;
            g.kind = 4;
            g.index = static_cast<int>(i);
            renderItems_.push_back(g);
        }
    }

    std::sort(renderItems_.begin(), renderItems_.end(), [](const RenderItem& a, const RenderItem& b) {
        if (a.depth != b.depth) return a.depth < b.depth;
        if (a.kind != b.kind) return a.kind < b.kind;
        return a.index < b.index;
    });

    const float altarCharge = clamp01(static_cast<float>(stones_) / 5.0f);
    for (const RenderItem& it : renderItems_) {
        switch (it.kind) {
            case 0:
                if (it.prop != nullptr) drawWorldProp(p, cam_, *it.prop, it.age, worldTime_, altarCharge);
                break;
            case 1:
                if (it.index >= 0 && it.index < static_cast<int>(pickups_.size())) {
                    drawPickup(p, pickups_[static_cast<size_t>(it.index)]);
                }
                break;
            case 2:
                if (it.index >= 0 && it.index < static_cast<int>(enemies_.size())) {
                    drawEnemy(p, enemies_[static_cast<size_t>(it.index)]);
                }
                break;
            case 3:
                drawPlayer(p);
                break;
            case 4:
                if (it.index >= 0 && it.index < static_cast<int>(ghosts_.size())) {
                    drawGhost(p, ghosts_[static_cast<size_t>(it.index)]);
                }
                break;
            case 5:
                if (it.index >= 0 && it.index < static_cast<int>(villagers_.size())) {
                    drawVillager(p, villagers_[static_cast<size_t>(it.index)]);
                }
                break;
            default:
                break;
        }
    }

    // 4. air-level effects ---------------------------------------------------
    for (const RingFx& r : rings_) {
        if (r.delay > 0.0f || r.y <= 0.5) continue;
        const float k = clamp01(r.t / std::max(0.001f, r.dur));
        const float e = easeOutCubic(k);
        const float radius = lerpf(r.r0, r.r1, e);
        const float alpha = std::pow(1.0f - k, 1.35f);
        if (r.fill) {
            gDisc(p, cam_, r.pos, radius, r.y, fade(r.color, alpha * 0.55f), 30);
        } else {
            gRing(p, cam_, r.pos, radius, r.y, r.thick * (0.75f + 0.75f * e), fade(r.color, alpha), 44);
        }
    }

    for (const SlashFx& s : slashes_) drawSlash(p, s);
    for (const Projectile& pr : projectiles_) {
        if (pr.alive) drawProjectile(p, pr);
    }

    // drift particles
    for (const Particle& q : particles_) {
        if (!q.alive) continue;
        const float lifeK = clamp01(q.life / std::max(0.01f, q.maxLife));
        const float alpha = std::pow(lifeK, 0.65f);
        const V2 s = cam_.project(q.pos.x, q.pos.z, q.y);
        if (s.x < -20.0f || s.x > w + 20.0f || s.y < -20.0f || s.y > h + 20.0f) continue;
        p.circle(s, std::max(1.2f, q.size * u * (0.55f + 0.55f * lifeK)), fade(q.color, alpha), 8);
    }

    drawEnemyBars(p);

    p.end();

    renderFloatingTexts();
}

void Game::renderFloatingTexts() {
    const float w = cam_.viewW;
    const float h = cam_.viewH;
    const float scale = clampf(cam_.zoom / 1.28f, 0.82f, 1.15f);
    const Font& font = fontsLoaded_ ? fontSemi_ : GetFontDefault();
    for (const FloatText& ft : floatTexts_) {
        const float k = clamp01(ft.t / std::max(0.01f, ft.dur));
        const float alpha = clamp01(k / 0.10f) * (1.0f - smoothstep(0.55f, 1.0f, k));
        if (alpha <= 0.01f) continue;
        const double y = static_cast<double>(ft.y) + static_cast<double>(ft.rise) * static_cast<double>(easeOutCubic(k));
        const V2 s = cam_.project(ft.pos.x, ft.pos.z, y);
        if (s.x < -80.0f || s.x > w + 80.0f || s.y < -40.0f || s.y > h + 40.0f) continue;
        const float size = ft.size * scale * (0.88f + 0.12f * easeOutCubic(k));
        const float pop = 1.0f + 0.10f * (1.0f - easeOutCubic(clamp01(k / 0.16f)));
        const float fs = size * pop;
        const float tw = textWidth(font, ft.text, fs, 0.4f);
        DrawTextEx(font, ft.text.c_str(), Vector2{std::round(s.x - tw * 0.5f + 1.6f), std::round(s.y - fs + 2.2f)},
                   fs, 0.4f, fade(Ink, alpha * 0.72f));
        DrawTextEx(font, ft.text.c_str(), Vector2{std::round(s.x - tw * 0.5f), std::round(s.y - fs)}, fs, 0.4f,
                   fade(ft.color, alpha));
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

// ============================================================================
// Top-level render
// ============================================================================

void Game::render() {
    ClearBackground(Ink);
    renderWorld();

    if (state_ == ScreenState::Playing || state_ == ScreenState::Paused) {
        renderHud();
        renderAltarMarker();
    }
    if (state_ == ScreenState::Title) {
        renderTitle();
    } else if (state_ == ScreenState::Paused) {
        renderPaused();
    } else if (state_ == ScreenState::Victory || state_ == ScreenState::Defeat) {
        renderEndScreen();
    }
    if (helpVisible_) renderHelpOverlay();
}

}  // namespace re
