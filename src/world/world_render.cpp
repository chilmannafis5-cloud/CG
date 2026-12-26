#include "world/world.hpp"

#include <algorithm>
#include <cmath>

namespace re {
namespace {

using namespace pal;

Color A(Color c, float alpha) { return fade(c, alpha); }

// ---- ground-plane helpers --------------------------------------------------
void groundDiscFill(Painter& p, const IsoCamera& cam, double cx, double cz, float radius,
                    double y, Color col, int segments = 30) {
    if (col.a == 0 || radius <= 0.0f) return;
    const V2 c = cam.project(cx, cz, y);
    V2 prev = cam.project(cx + radius, cz, y);
    for (int i = 1; i <= segments; ++i) {
        const float a = TAU * static_cast<float>(i) / static_cast<float>(segments);
        const V2 cur = cam.project(cx + std::cos(a) * radius, cz + std::sin(a) * radius, y);
        p.triangle(c, prev, cur, col);
        prev = cur;
    }
}

void groundRing(Painter& p, const IsoCamera& cam, double cx, double cz, float radius, double y,
                float thickPx, Color col, int segments = 48) {
    if (col.a == 0 || radius <= 0.0f) return;
    V2 pts[72];
    segments = std::min(segments, 72);
    for (int i = 0; i < segments; ++i) {
        const float a = TAU * static_cast<float>(i) / static_cast<float>(segments);
        pts[i] = cam.project(cx + std::cos(a) * radius, cz + std::sin(a) * radius, y);
    }
    p.polyline(pts, segments, thickPx, col, true, true);
}

// ---- shared local-space helpers -------------------------------------------
void shadowEllipse(Painter& p, V2 anchor, float rx, float ry, float alpha = 1.0f) {
    p.ellipse(anchor, rx, ry, fade(Shadow, 0.75f * alpha), 24);
}

void ringOfEllipse(Painter& p, V2 c, float rx, float ry, float tilt, float thick, Color col,
                   float a0, float a1, int segs = 34) {
    V2 pts[48];
    segs = std::min(segs, 47);
    for (int i = 0; i <= segs; ++i) {
        const float a = a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(segs);
        const V2 q = rotate({std::cos(a) * rx, std::sin(a) * ry}, tilt);
        pts[i] = c + q;
    }
    p.polyline(pts, segs + 1, thick, col, false, true);
}

// ---- trees -----------------------------------------------------------------
void drawBroadleaf(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha,
                   double time) {
    const float px = cam.pxPerUnit();
    const float u = px * prop.size * scale;  // pixels per world unit for this tree
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    const float sway = std::sin(static_cast<float>(time) * 1.15f + static_cast<float>(prop.seed & 1023U) * 0.37f);
    const float lean = (unitFloat(prop.seed) - 0.5f) * 0.16f * u + sway * 0.035f * u;

    shadowEllipse(p, base + V2{0.28f * u, 0.06f * u}, 0.92f * u, 0.42f * u, alpha);

    const V2 crownBase = base + V2{lean, -1.18f * u};

    // Trunk (tapered strip) + a small branch fork.
    const V2 trunkPts[3] = {base + V2{0.0f, 0.0f}, base + V2{lean * 0.45f, -0.62f * u}, crownBase + V2{0.0f, 0.18f * u}};
    const float trunkW[3] = {0.25f * u, 0.18f * u, 0.11f * u};
    p.strip(trunkPts, trunkW, 3, A(WoodDark, alpha));
    p.line(trunkPts[1], crownBase + V2{0.28f * u, 0.30f * u}, 0.08f * u, A(WoodDark, alpha), true);
    p.line(trunkPts[1], crownBase + V2{-0.24f * u, 0.34f * u}, 0.07f * u, A(WoodDark, alpha), true);
    p.line(base + V2{-0.07f * u, 0.0f}, base + V2{-0.04f * u, -0.58f * u}, 0.045f * u,
           A(WoodLight, alpha * 0.55f), true);

    // Canopy clusters. Deterministic per tree, lit from the upper-left.
    const float rnd = unitFloat(hashU32(prop.seed ^ 0x5EEDU));
    const Color dryTint = rgba(150, 140, 86, 255);
    Color dark = mixColor(LeafDark, dryTint, rnd * 0.20f);
    Color mid = mixColor(Leaf, dryTint, rnd * 0.22f);
    Color light = mixColor(LeafLight, dryTint, rnd * 0.18f);

    const V2 c = crownBase + V2{sway * 0.05f * u, 0.0f};
    // dark silhouette mass
    p.circle(c + V2{0.10f * u, 0.12f * u}, 0.86f * u, A(shade(dark, 0.82f), alpha), 20);
    p.circle(c + V2{-0.56f * u, 0.12f * u}, 0.62f * u, A(shade(dark, 0.90f), alpha), 18);
    p.circle(c + V2{0.58f * u, 0.10f * u}, 0.60f * u, A(shade(dark, 0.88f), alpha), 18);
    p.circle(c + V2{0.02f * u, -0.48f * u}, 0.60f * u, A(dark, alpha), 18);

    // mid-tone clusters
    p.circle(c + V2{-0.30f * u, -0.12f * u}, 0.62f * u, A(mid, alpha), 18);
    p.circle(c + V2{0.34f * u, -0.16f * u}, 0.58f * u, A(mid, alpha), 18);
    p.circle(c + V2{0.0f, -0.46f * u}, 0.54f * u, A(mixColor(mid, light, 0.28f), alpha), 18);
    p.circle(c + V2{-0.52f * u, -0.08f * u}, 0.42f * u, A(mixColor(mid, light, 0.2f), alpha), 16);

    // sunlit leaves (top-left lobes)
    p.circle(c + V2{-0.40f * u, -0.34f * u}, 0.36f * u, A(light, alpha * 0.95f), 16);
    p.circle(c + V2{0.02f * u, -0.62f * u}, 0.34f * u, A(mixColor(light, Parchment, 0.14f), alpha * 0.92f), 16);
    p.circle(c + V2{-0.70f * u, -0.18f * u}, 0.22f * u, A(mixColor(light, Parchment, 0.10f), alpha * 0.85f), 14);

    // leaf texture strokes
    const Color stroke = A(shade(dark, 0.82f), alpha * 0.45f);
    p.line(c + V2{-0.62f * u, 0.10f * u}, c + V2{-0.30f * u, 0.28f * u}, 0.035f * u, stroke, true);
    p.line(c + V2{0.20f * u, 0.24f * u}, c + V2{0.56f * u, 0.10f * u}, 0.035f * u, stroke, true);
    p.line(c + V2{-0.12f * u, -0.20f * u}, c + V2{0.16f * u, -0.32f * u}, 0.03f * u,
           A(mixColor(light, Parchment, 0.3f), alpha * 0.34f), true);
}

void drawConifer(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha,
                 double time) {
    const float px = cam.pxPerUnit();
    const float u = px * prop.size * scale;
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    const float sway = std::sin(static_cast<float>(time) * 1.0f + static_cast<float>(prop.seed & 511U) * 0.6f);
    const float lean = (unitFloat(prop.seed) - 0.5f) * 0.10f * u;

    shadowEllipse(p, base + V2{0.24f * u, 0.05f * u}, 0.72f * u, 0.32f * u, alpha);
    p.line(base, base + V2{lean * 0.5f, -0.85f * u}, 0.16f * u, A(WoodDark, alpha), true);

    struct Tier {
        float y;
        float h;
        float halfW;
    };
    const Tier tiers[4] = {
        {0.60f, 1.05f, 0.92f},
        {1.16f, 1.02f, 0.76f},
        {1.72f, 0.95f, 0.58f},
        {2.24f, 0.90f, 0.40f},
    };
    const Color baseDark = PineDark;
    const Color baseMid = Pine;
    const Color baseLight = rgba(92, 124, 101, 255);

    for (int i = 0; i < 4; ++i) {
        const Tier& t = tiers[i];
        const float sx = lean * (0.55f + 0.15f * static_cast<float>(i)) + sway * (0.03f + 0.022f * static_cast<float>(i)) * u;
        const V2 tip = base + V2{sx, -(t.y + t.h) * u};
        const V2 l = base + V2{sx - t.halfW * u, -t.y * u};
        const V2 r = base + V2{sx + t.halfW * u, -t.y * u};
        const V2 mid = base + V2{sx, -(t.y + 0.12f) * u};
        // shadow underside
        p.polygon({tip + V2{0.07f * u, 0.08f * u}, r + V2{0.08f * u, 0.10f * u},
                   mid + V2{0.05f * u, 0.12f * u}, l + V2{0.05f * u, 0.10f * u}},
                  A(shade(baseDark, 0.82f), alpha));
        // full tier
        p.triangle(tip, l, r, A(baseMid, alpha));
        // lit left half
        p.triangle(tip, l, mid, A(baseLight, alpha * 0.92f));
        p.triangle(tip, base + V2{sx, -(t.y + t.h * 0.42f) * u}, l, A(mixColor(baseLight, Parchment, 0.10f), alpha * 0.55f));
        // needle ribs
        p.line(tip + V2{0.0f, 0.08f * u}, mid, 0.035f * u, A(baseDark, alpha * 0.55f), true);
        p.line(tip + V2{-0.05f * u, 0.16f * u}, l + V2{0.12f * u, 0.0f}, 0.028f * u, A(baseDark, alpha * 0.36f), true);
        p.line(tip + V2{0.05f * u, 0.16f * u}, r + V2{-0.12f * u, 0.0f}, 0.028f * u, A(baseDark, alpha * 0.42f), true);
    }
}

void leafShape(Painter& p, V2 base, float length, float width, float angle, Color col) {
    const V2 dir = fromAngle(angle);
    const V2 n = perp(dir);
    const V2 pts[4] = {
        base,
        base + dir * (length * 0.45f) - n * (width * 0.5f),
        base + dir * length,
        base + dir * (length * 0.45f) + n * (width * 0.5f),
    };
    p.polygon(pts, 4, col);
}

void drawBamboo(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha,
                double time) {
    const float px = cam.pxPerUnit();
    const float u = px * prop.size * scale;
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    Rng rng(static_cast<uint64_t>(prop.seed) * 1315423911ULL + 7ULL);
    shadowEllipse(p, base + V2{0.16f * u, 0.02f * u}, 0.72f * u, 0.30f * u, alpha);

    struct Stalk {
        float dx;
        float height;
        float lean;
        float phase;
        float shade;
        float nodeGap;
        float thickness;
    };
    Stalk stalks[7];
    const int count = 5 + static_cast<int>(rng.nextU32() % 3U);
    for (int i = 0; i < count; ++i) {
        stalks[i].dx = -0.42f + 0.84f * (static_cast<float>(i) + 0.5f) / static_cast<float>(count) + (rng.next() - 0.5f) * 0.10f;
        stalks[i].height = 2.25f + rng.next() * 1.45f;
        stalks[i].lean = (rng.next() - 0.5f) * 0.35f + stalks[i].dx * 0.30f;
        stalks[i].phase = rng.next() * TAU;
        stalks[i].shade = 0.72f + rng.next() * 0.34f;
        stalks[i].nodeGap = 0.46f + rng.next() * 0.10f;
        stalks[i].thickness = 0.055f + rng.next() * 0.022f;
    }
    // Draw back stalks first (more inward / shorter) by cumulative "depth".
    std::sort(stalks, stalks + count, [](const Stalk& a, const Stalk& b) {
        return (a.height + a.dx * 0.4f) < (b.height + b.dx * 0.4f);
    });

    for (int i = 0; i < count; ++i) {
        const Stalk& s = stalks[i];
        const float sway = std::sin(static_cast<float>(time) * 1.35f + s.phase + static_cast<float>(prop.seed & 255U)) *
                           (0.045f + 0.02f * (s.height - 2.2f));
        const V2 b0 = base + V2{s.dx * 0.66f * u, 0.0f};
        const V2 top = base + V2{(s.dx * 0.66f + s.lean + sway) * u, -s.height * u};
        const Color stem = A(shade(Bamboo, s.shade), alpha);
        const Color node = A(shade(BambooDark, s.shade * 0.9f), alpha);

        // Segmented stalk: slightly bow each segment so wind reads in the line.
        const int segs = std::max(3, static_cast<int>(s.height / s.nodeGap));
        V2 pts[10];
        float widths[10];
        for (int k = 0; k <= segs; ++k) {
            const float f = static_cast<float>(k) / static_cast<float>(segs);
            const float bow = std::sin(f * PI) * 0.05f * (s.lean + sway);
            pts[k] = lerp(b0, top, f) + V2{bow * u, 0.0f};
            widths[k] = std::max(1.1f, s.thickness * u * (1.0f - 0.35f * f));
        }
        p.strip(pts, widths, segs + 1, stem);
        for (int k = 1; k < segs; ++k) {
            const V2 q = pts[k];
            p.line(q + V2{-0.055f * u, 0.0f}, q + V2{0.055f * u, 0.0f}, std::max(1.2f, 0.032f * u), node, true);
        }
        // leaves near upper nodes
        const int leafNodes = std::min(3, segs - 1);
        for (int k = 0; k < leafNodes; ++k) {
            const V2 q = pts[segs - 1 - k];
            const float side = ((k + i) % 2 == 0) ? 1.0f : -1.0f;
            const float flutter = std::sin(static_cast<float>(time) * 1.7f + s.phase + static_cast<float>(k)) * 0.08f;
            const Color lc = A(mixColor(Bamboo, LeafLight, 0.35f + 0.25f * static_cast<float>(k)), alpha * 0.92f);
            leafShape(p, q, 0.50f * u, 0.13f * u, -0.55f * side - 0.2f + flutter, lc);
            leafShape(p, q, 0.42f * u, 0.12f * u, 0.28f * side + flutter * 1.3f, A(mixColor(Bamboo, Leaf, 0.45f), alpha * 0.86f));
            leafShape(p, q + V2{0.0f, 0.10f * u}, 0.34f * u, 0.10f * u, -1.15f * side + flutter, A(mixColor(BambooDark, Bamboo, 0.5f), alpha * 0.80f));
        }
    }
}

void drawRock(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha) {
    const float px = cam.pxPerUnit();
    const float u = px * prop.size * scale;
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    const float r = unitFloat(hashU32(prop.seed ^ 0x70CCU));
    shadowEllipse(p, base + V2{0.12f * u, 0.04f * u}, 0.62f * u, 0.26f * u, alpha);

    const float wob = (r - 0.5f) * 0.25f;
    const V2 pts[7] = {
        base + V2{(-0.58f + wob) * u, -0.02f * u},
        base + V2{(-0.46f + wob) * u, -0.38f * u},
        base + V2{(-0.16f + wob) * u, -0.66f * u},
        base + V2{0.20f * u, -0.72f * u},
        base + V2{0.50f * u, -0.44f * u},
        base + V2{0.62f * u, -0.10f * u},
        base + V2{0.34f * u, 0.05f * u},
    };
    const Color rockBase = mixColor(Stone, Soil, 0.20f + r * 0.20f);
    p.polygon({pts[0] + V2{0.06f * u, 0.05f * u}, pts[1] + V2{0.06f * u, 0.05f * u},
               pts[2] + V2{0.08f * u, 0.04f * u}, pts[3] + V2{0.08f * u, 0.04f * u},
               pts[4] + V2{0.08f * u, 0.05f * u}, pts[5] + V2{0.08f * u, 0.05f * u},
               pts[6] + V2{0.05f * u, 0.04f * u}}, A(shade(rockBase, 0.62f), alpha));
    p.polygon(pts, 7, A(rockBase, alpha));
    // lit top-left facet
    const V2 facet[4] = {pts[1], pts[2], pts[3], base + V2{(-0.05f + wob) * u, -0.36f * u}};
    p.polygon(facet, 4, A(mixColor(rockBase, StoneLight, 0.62f), alpha));
    // shaded lower-right facet
    const V2 shadeFacet[3] = {pts[3], pts[4], pts[5]};
    p.polygon(shadeFacet, 3, A(shade(rockBase, 0.80f), alpha));
    p.line(pts[2], base + V2{(-0.05f + wob) * u, -0.36f * u}, 0.035f * u, A(shade(rockBase, 0.55f), alpha * 0.55f), true);
    p.line(pts[0] + V2{0.06f * u, -0.06f * u}, pts[1] + V2{0.14f * u, -0.02f * u}, 0.03f * u, A(LeafDark, alpha * 0.40f), true);
}

void drawLantern(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha,
                 double time) {
    const float px = cam.pxPerUnit();
    const float u = px * prop.size * scale;
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    const float sway = std::sin(static_cast<float>(time) * 1.4f + static_cast<float>(prop.seed & 31U)) * 0.018f * u;
    shadowEllipse(p, base + V2{0.12f * u, 0.02f * u}, 0.36f * u, 0.16f * u, alpha);

    const V2 top = base + V2{0.0f, -2.0f * u};
    // post, arm, base
    p.line(base, top, 0.11f * u, A(WoodDark, alpha), true);
    p.rect(base.x - 0.16f * u, base.y - 0.08f * u, 0.32f * u, 0.12f * u, A(WoodDark, alpha));
    p.line(top, top + V2{0.46f * u, -0.06f * u}, 0.085f * u, A(WoodDark, alpha), true);
    p.line(top + V2{0.30f * u, -0.02f * u}, top + V2{0.42f * u, 0.14f * u}, 0.04f * u, A(Wood, alpha), true);

    const V2 hang = top + V2{0.45f * u + sway, 0.16f * u};
    // glow halo
    p.glow(hang + V2{0.0f, 0.22f * u}, 0.72f * u, A(GoldBright, alpha * 0.35f), 4);
    // paper body
    const float bw = 0.155f * u, bh = 0.24f * u;
    p.quad(hang + V2{-bw, 0.0f}, hang + V2{bw, 0.0f}, hang + V2{bw, bh}, hang + V2{-bw, bh}, A(rgba(232, 196, 122, 255), alpha));
    p.quad(hang + V2{-bw * 0.45f, 0.03f * u}, hang + V2{bw * 0.45f, 0.03f * u}, hang + V2{bw * 0.45f, bh - 0.03f * u}, hang + V2{-bw * 0.45f, bh - 0.03f * u}, A(GoldBright, alpha * 0.85f));
    // caps
    p.rect(hang.x - bw * 1.25f, hang.y - 0.045f * u, bw * 2.5f, 0.055f * u, A(WoodDark, alpha));
    p.rect(hang.x - bw * 1.15f, hang.y + bh - 0.005f * u, bw * 2.3f, 0.05f * u, A(WoodDark, alpha));
    // tassel
    p.line(hang + V2{0.0f, bh + 0.04f * u}, hang + V2{sway * 2.0f, bh + 0.22f * u}, 0.045f * u, A(Cinnabar, alpha), true);
}

void drawTrainingPost(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha) {
    const float px = cam.pxPerUnit();
    const float u = px * prop.size * scale;
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    shadowEllipse(p, base + V2{0.12f * u, 0.02f * u}, 0.36f * u, 0.16f * u, alpha);
    // base
    p.rect(base.x - 0.19f * u, base.y - 0.07f * u, 0.38f * u, 0.11f * u, A(WoodDark, alpha));
    // post
    p.line(base + V2{0.0f, -0.05f * u}, base + V2{0.0f, -1.22f * u}, 0.11f * u, A(Wood, alpha), true);
    // straw torso
    p.ellipse(base + V2{0.0f, -0.80f * u}, 0.21f * u, 0.34f * u, A(rgba(173, 144, 94, 255), alpha));
    p.ellipse(base + V2{-0.05f * u, -0.86f * u}, 0.12f * u, 0.22f * u, A(rgba(203, 174, 118, 255), alpha * 0.85f));
    // crossbar arms
    p.line(base + V2{-0.55f * u, -1.0f * u}, base + V2{0.55f * u, -1.0f * u}, 0.085f * u, A(WoodDark, alpha), true);
    p.line(base + V2{-0.18f * u, -0.66f * u}, base + V2{0.18f * u, -0.66f * u}, 0.045f * u, A(CinnabarDk, alpha * 0.9f), true);
    p.line(base + V2{-0.18f * u, -0.82f * u}, base + V2{0.18f * u, -0.82f * u}, 0.045f * u, A(CinnabarDk, alpha * 0.9f), true);
    // head ball
    p.circle(base + V2{0.0f, -1.32f * u}, 0.16f * u, A(rgba(189, 160, 108, 255), alpha), 14);
    p.circle(base + V2{-0.05f * u, -1.36f * u}, 0.075f * u, A(rgba(219, 193, 141, 255), alpha * 0.8f), 12);
}

// Market stall: counter, goods and a striped cloth awning that sways.
void drawStall(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha,
               double time) {
    const float u = cam.pxPerUnit() * scale;
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    const uint32_t h = hashU32(prop.seed ^ 0x57A11U);
    const Color cloth = mixColor(Cinnabar, Gold, unitFloat(h) * 0.30f);
    const Color clothDk = shade(cloth, 0.66f);
    const Color clothLt = mixColor(cloth, Color{255, 252, 240, cloth.a}, 0.16f);
    const float sway = std::sin(static_cast<float>(time) * 1.7f + unitFloat(h) * TAU) * 0.02f * u;

    shadowEllipse(p, base + V2{0.18f * u, 0.04f * u}, 1.05f * u, 0.42f * u, alpha);

    // posts
    p.line(base + V2{-0.85f * u, 0.0f}, base + V2{-0.78f * u, -1.58f * u}, 0.09f * u,
           A(WoodDark, alpha), true);
    p.line(base + V2{0.85f * u, 0.0f}, base + V2{0.78f * u, -1.58f * u}, 0.09f * u,
           A(WoodDark, alpha), true);

    // counter body + lit top edge
    p.quad(base + V2{-0.86f * u, -0.10f * u}, base + V2{0.86f * u, -0.10f * u},
           base + V2{0.86f * u, -0.55f * u}, base + V2{-0.86f * u, -0.55f * u}, A(Wood, alpha));
    p.quad(base + V2{-0.86f * u, -0.55f * u}, base + V2{0.86f * u, -0.55f * u},
           base + V2{0.78f * u, -0.66f * u}, base + V2{-0.78f * u, -0.66f * u},
           A(WoodLight, alpha));
    for (int i = 1; i < 4; ++i) {
        const float fx = -0.86f + 0.43f * static_cast<float>(i);
        p.line(base + V2{fx * u, -0.13f * u}, base + V2{fx * u, -0.53f * u}, 0.02f * u,
               A(WoodDark, alpha * 0.6f));
    }

    // goods on the counter
    p.circle(base + V2{-0.46f * u, -0.70f * u}, 0.11f * u, A(rgba(196, 120, 68, 255), alpha), 10);
    p.circle(base + V2{-0.25f * u, -0.72f * u}, 0.09f * u,
             A(mixColor(rgba(196, 120, 68, 255), GoldBright, 0.30f), alpha), 10);
    p.circle(base + V2{0.10f * u, -0.70f * u}, 0.12f * u, A(Parchment, alpha), 10);
    p.circle(base + V2{0.35f * u, -0.71f * u}, 0.10f * u, A(JadeDk, alpha), 10);
    p.circle(base + V2{0.55f * u, -0.69f * u}, 0.09f * u, A(Cinnabar, alpha), 10);

    // awning: back edge high, scalloped front edge low
    const V2 al = base + V2{-0.95f * u, -1.74f * u};
    const V2 ar = base + V2{0.95f * u, -1.74f * u};
    const V2 fl = base + V2{-0.88f * u, -1.38f * u + sway};
    const V2 fr = base + V2{0.88f * u, -1.38f * u + sway};
    constexpr int kStripes = 5;
    for (int i = 0; i < kStripes; ++i) {
        const float t0 = static_cast<float>(i) / kStripes;
        const float t1 = static_cast<float>(i + 1) / kStripes;
        p.quad(al + (ar - al) * t0, al + (ar - al) * t1, fl + (fr - fl) * t1, fl + (fr - fl) * t0,
               A((i & 1) ? clothDk : cloth, alpha));
        const V2 f0 = fl + (fr - fl) * t0;
        const V2 f1 = fl + (fr - fl) * t1;
        p.triangle(f0, f1, (f0 + f1) * 0.5f + V2{0.0f, 0.10f * u},
                   A((i & 1) ? cloth : clothLt, alpha));
    }
    p.line(al, ar, 0.05f * u, A(clothDk, alpha), true);
}

// Stone well with a little tiled roof and a hanging bucket.
void drawWell(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha) {
    const float u = cam.pxPerUnit() * scale;
    const V2 base = cam.project(prop.x, prop.z, prop.baseY);
    shadowEllipse(p, base + V2{0.12f * u, 0.05f * u}, 0.86f * u, 0.36f * u, alpha);

    const float rx = 0.62f, ry = 0.30f;
    // stacked stone courses
    for (int i = 0; i < 4; ++i) {
        const float y = -0.34f + 0.085f * static_cast<float>(i);
        p.ellipse(base + V2{0.0f, y * u}, rx * u * (1.0f - 0.02f * static_cast<float>(i)), ry * u,
                  A(i == 3 ? Stone : StoneDark, alpha), 24);
    }
    p.ellipse(base + V2{0.0f, -0.12f * u}, rx * u, ry * u, A(Stone, alpha), 24);
    p.ellipse(base + V2{0.0f, -0.13f * u}, rx * 0.82f * u, ry * 0.82f * u, A(StoneLight, alpha), 24);
    p.ellipse(base + V2{0.0f, -0.14f * u}, rx * 0.62f * u, ry * 0.62f * u, A(WaterDeep, alpha), 22);
    p.ellipse(base + V2{0.0f, -0.15f * u}, rx * 0.38f * u, ry * 0.38f * u, A(WaterMid, alpha * 0.9f), 20);

    // frame + roof
    p.line(base + V2{-0.50f * u, -0.22f * u}, base + V2{-0.42f * u, -1.50f * u}, 0.09f * u,
           A(Wood, alpha), true);
    p.line(base + V2{0.50f * u, -0.22f * u}, base + V2{0.42f * u, -1.50f * u}, 0.09f * u,
           A(Wood, alpha), true);
    p.line(base + V2{-0.46f * u, -0.55f * u}, base + V2{0.46f * u, -0.55f * u}, 0.055f * u,
           A(WoodDark, alpha), true);
    const V2 roofL[3] = {base + V2{-0.85f * u, -1.42f * u}, base + V2{0.0f, -1.24f * u},
                         base + V2{-0.50f * u, -1.88f * u}};
    const V2 roofR[3] = {base + V2{0.85f * u, -1.42f * u}, base + V2{0.0f, -1.24f * u},
                         base + V2{0.50f * u, -1.88f * u}};
    p.polygon(roofL, 3, A(RoofDark, alpha));
    p.polygon(roofR, 3, A(Roof, alpha));
    p.line(base + V2{-0.85f * u, -1.42f * u}, base + V2{-0.50f * u, -1.88f * u}, 0.035f * u,
           A(RoofLight, alpha), true);
    p.line(base + V2{0.85f * u, -1.42f * u}, base + V2{0.50f * u, -1.88f * u}, 0.035f * u,
           A(RoofLight, alpha), true);
    // rope + bucket
    p.line(base + V2{0.0f, -1.26f * u}, base + V2{0.04f * u, -0.64f * u}, 0.025f * u,
           A(WoodDark, alpha), true);
    p.circle(base + V2{0.04f * u, -0.56f * u}, 0.09f * u, A(WoodLight, alpha), 10);
    p.circle(base + V2{0.04f * u, -0.56f * u}, 0.05f * u, A(WoodDark, alpha), 8);
}

// Outer wall segment: rammed-earth face, stone plinth and a wooden walkway.
void drawWall(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha) {
    const float u = cam.pxPerUnit() * scale;
    const double hw = static_cast<double>(prop.w) * 0.5;
    const D2 t{std::cos(static_cast<double>(prop.yaw)), std::sin(static_cast<double>(prop.yaw))};
    const D2 a{prop.x - t.x * hw, prop.z - t.z * hw};
    const D2 b{prop.x + t.x * hw, prop.z + t.z * hw};
    const V2 ga = cam.project(a.x, a.z, 0.0);
    const V2 gb = cam.project(b.x, b.z, 0.0);
    const V2 ta = cam.project(a.x, a.z, static_cast<double>(prop.wallH));
    const V2 tb = cam.project(b.x, b.z, static_cast<double>(prop.wallH));
    const float th = std::max(2.0f, prop.d * 0.9f * u);

    p.line(ga + V2{0.16f * u, 0.06f * u}, gb + V2{0.16f * u, 0.06f * u}, th * 1.4f,
           A(Shadow, 0.50f * alpha), true);
    p.quad(ga, gb, tb, ta, A(rgba(122, 114, 98, 255), alpha));
    p.quad(ta, tb, tb + V2{0.0f, -th}, ta + V2{0.0f, -th}, A(rgba(168, 156, 132, 255), alpha));
    p.line(ga, gb, std::max(1.6f, 0.10f * u), A(StoneDark, alpha), true);
    p.line(ga + (ta - ga) * 0.55f, gb + (tb - gb) * 0.55f, std::max(1.0f, 0.035f * u),
           A(StoneDark, alpha * 0.55f), true);
    p.line(ta + V2{0.0f, -th}, ga, std::max(1.4f, 0.09f * u), A(WoodDark, alpha), true);
    p.line(tb + V2{0.0f, -th}, gb, std::max(1.4f, 0.09f * u), A(WoodDark, alpha), true);
}

// Village gate: pillars, lintel, tiled roof and a hanging lantern.
void drawGate(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha) {
    const float u = cam.pxPerUnit() * scale;
    const double hw = static_cast<double>(prop.w) * 0.5;
    const D2 t{std::cos(static_cast<double>(prop.yaw)), std::sin(static_cast<double>(prop.yaw))};
    const D2 a{prop.x - t.x * hw, prop.z - t.z * hw};
    const D2 b{prop.x + t.x * hw, prop.z + t.z * hw};
    const float h = prop.wallH;
    const V2 ga = cam.project(a.x, a.z, 0.0);
    const V2 gb = cam.project(b.x, b.z, 0.0);
    const V2 ta = cam.project(a.x, a.z, static_cast<double>(h));
    const V2 tb = cam.project(b.x, b.z, static_cast<double>(h));

    p.line(ga + V2{0.12f * u, 0.04f * u}, gb + V2{0.12f * u, 0.04f * u}, 0.16f * u,
           A(Shadow, 0.45f * alpha), true);

    p.ellipse(ga, 0.16f * u, 0.07f * u, A(StoneDark, alpha), 12);
    p.ellipse(gb, 0.16f * u, 0.07f * u, A(StoneDark, alpha), 12);
    p.line(ga, ta, 0.20f * u, A(WoodDark, alpha), true);
    p.line(gb, tb, 0.20f * u, A(WoodDark, alpha), true);
    p.line(ga + V2{0.04f * u, 0.0f}, ta + V2{0.03f * u, 0.0f}, 0.05f * u,
           A(Cinnabar, alpha * 0.9f), true);
    p.line(gb + V2{-0.04f * u, 0.0f}, tb + V2{-0.03f * u, 0.0f}, 0.05f * u,
           A(Cinnabar, alpha * 0.9f), true);

    const V2 la = ta + V2{-0.12f * u, 0.02f * u};
    const V2 lb = tb + V2{0.12f * u, 0.02f * u};
    p.line(la, lb, 0.16f * u, A(Wood, alpha), true);

    const V2 e0 = la + V2{-0.30f * u, -0.02f * u};
    const V2 e1 = lb + V2{0.30f * u, -0.02f * u};
    const V2 r0{(e0.x + e1.x) * 0.5f - 0.62f * u, (e0.y + e1.y) * 0.5f - 0.42f * u};
    const V2 r1{(e0.x + e1.x) * 0.5f + 0.62f * u, (e0.y + e1.y) * 0.5f - 0.42f * u};
    p.quad(e0, e1, r1, r0, A(RoofDark, alpha));
    p.line(e0, r0, 0.05f * u, A(RoofLight, alpha), true);
    p.line(e1, r1, 0.05f * u, A(RoofLight, alpha), true);
    p.line(r0, r1, 0.07f * u, A(Roof, alpha), true);

    const V2 lc{(la.x + lb.x) * 0.5f, (la.y + lb.y) * 0.5f - 0.02f * u};
    p.line(lc, lc + V2{0.0f, 0.16f * u}, 0.02f * u, A(WoodDark, alpha));
    p.circle(lc + V2{0.0f, 0.25f * u}, 0.075f * u, A(GoldBright, alpha), 10);

    if (prop.closed) {
        // Barred for the night: planks, a cross-brace and a red watch lantern.
        const V2 a0 = ga + (ta - ga) * 0.25f;
        const V2 b0 = gb + (tb - gb) * 0.25f;
        const V2 a1 = ga + (ta - ga) * 0.55f;
        const V2 b1 = gb + (tb - gb) * 0.55f;
        p.line(a0, b0, 0.10f * u, A(WoodDark, alpha), true);
        p.line(a1, b1, 0.10f * u, A(Wood, alpha), true);
        p.line(a0, b1, 0.06f * u, A(WoodDark, alpha * 0.9f), true);
        p.line(b0, a1, 0.06f * u, A(WoodDark, alpha * 0.9f), true);
        const V2 gl{(a1.x + b1.x) * 0.5f, (a1.y + b1.y) * 0.5f - 0.22f * u};
        p.glow(gl, 0.22f * u, A(Cinnabar, 0.35f * alpha), 3);
        p.circle(gl, 0.075f * u, A(Cinnabar, alpha), 10);
    }
}

// ---- buildings -------------------------------------------------------------
struct RoofPalette {
    Color front;
    Color left;
    Color right;
    Color back;
    Color edge;
};

void drawHipRoof(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float u,
                 float alpha, float centerY, float hx, float hz, float baseY, float ov,
                 float roofH, float ridgeHalf, const RoofPalette& rc, bool ornaments) {
    const float yTop = baseY + roofH;
    const float yEave = baseY + 0.10f;
    const float c = std::cos(prop.yaw);
    const float s = std::sin(prop.yaw);
    auto L = [&](float lx, float lz, float ly) {
        const double wx = prop.x + static_cast<double>((lx * c - lz * s) * scale);
        const double wz = prop.z + static_cast<double>((lx * s + lz * c) * scale);
        return cam.project(wx, wz, static_cast<double>(ly * scale + prop.baseY));
    };
    (void)centerY;
    (void)u;

    const float ex = hx + ov;
    const float ez = hz + ov;
    // Eave corners with a subtle upturned lift.
    const V2 e0 = L(-ex, -ez, yEave + 0.16f);
    const V2 e1 = L(+ex, -ez, yEave + 0.16f);
    const V2 e2 = L(+ex, +ez, yEave + 0.16f);
    const V2 e3 = L(-ex, +ez, yEave + 0.16f);
    const V2 r0 = L(-ridgeHalf, 0.0f, yTop);
    const V2 r1 = L(+ridgeHalf, 0.0f, yTop);

    // All four slopes, painter-sorted by the depth of their eave edge, so the
    // roof closes correctly at any camera yaw (not only the default one).
    const V2 mids[4] = {(e0 + e1) * 0.5f, (e0 + e3) * 0.5f, (e1 + e2) * 0.5f, (e3 + e2) * 0.5f};
    int order[4] = {0, 1, 2, 3};
    std::sort(order, order + 4, [&mids](int a, int b) { return mids[a].y < mids[b].y; });
    for (int k = 0; k < 4; ++k) {
        switch (order[k]) {
            case 0: p.quad(e0, e1, r1, r0, A(rc.back, alpha)); break;
            case 1: p.polygon({e0, e3, r0}, A(rc.left, alpha)); break;
            case 2: p.polygon({e1, e2, r1}, A(rc.right, alpha)); break;
            default:
                p.polygonGradient({e3, e2, r1, r0}, L(0.0f, ez * 0.35f, yEave + roofH * 0.28f),
                                  A(rc.front, alpha), A(shade(rc.front, 0.88f), alpha));
                break;
        }
    }

    // Tile ribs, only while the front slope is the one facing us.
    if (order[3] == 3) {
        const int ribs = std::max(3, static_cast<int>((hx + hz) * 1.05f));
        for (int i = 1; i < ribs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(ribs);
            const V2 a = lerp(e3, e2, t);
            const V2 b = lerp(r0, r1, t);
            p.line(a + (b - a) * 0.06f, a + (b - a) * 0.94f, std::max(1.0f, 0.032f * u),
                   A(shade(rc.front, 0.76f), alpha * 0.46f), false);
        }
    }
    // Eave shadow line + roof silhouette.
    const V2 outline[4] = {e0, e1, e2, e3};
    p.polyline(outline, 4, std::max(1.4f, 0.075f * u), A(rc.edge, alpha), true, true);
    // Upturned eave tips (front-right and front-left visually).
    p.line(e1, e1 + V2{0.24f * u, -0.05f * u}, std::max(1.4f, 0.075f * u), A(rc.edge, alpha), true);
    p.line(e3, e3 + V2{-0.24f * u, -0.05f * u}, std::max(1.4f, 0.075f * u), A(rc.edge, alpha), true);

    // Ridge cap.
    p.line(r0, r1, std::max(2.0f, 0.15f * u), A(rc.edge, alpha), true);
    p.line(r0 + V2{0.0f, 0.035f * u}, r1 + V2{0.0f, 0.035f * u}, std::max(1.0f, 0.045f * u),
           A(mixColor(rc.front, Parchment, 0.32f), alpha * 0.60f), true);
    if (ornaments) {
        p.line(r0, r0 + V2{-0.20f * u, -0.24f * u}, std::max(1.8f, 0.10f * u), A(Gold, alpha), true);
        p.line(r1, r1 + V2{0.20f * u, -0.24f * u}, std::max(1.8f, 0.10f * u), A(Gold, alpha), true);
        p.circle(r0 + V2{-0.20f * u, -0.25f * u}, 0.075f * u, A(GoldBright, alpha), 12);
        p.circle(r1 + V2{0.20f * u, -0.25f * u}, 0.075f * u, A(GoldBright, alpha), 12);
    }
}

void drawPavilion(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha) {
    const float u = cam.pxPerUnit() * scale;
    const float hx = prop.w * 0.5f, hz = prop.d * 0.5f;
    const float c = std::cos(prop.yaw), s = std::sin(prop.yaw);
    auto L = [&](float lx, float lz, float ly) {
        const double wx = prop.x + static_cast<double>((lx * c - lz * s) * scale);
        const double wz = prop.z + static_cast<double>((lx * s + lz * c) * scale);
        return cam.project(wx, wz, static_cast<double>(ly * scale + prop.baseY));
    };
    // stone platform
    const V2 base0 = L(-hx - 0.3f, -hz - 0.3f, 0.0f), base1 = L(hx + 0.3f, -hz - 0.3f, 0.0f);
    const V2 base2 = L(hx + 0.3f, hz + 0.3f, 0.0f), base3 = L(-hx - 0.3f, hz + 0.3f, 0.0f);
    p.polygon({base0, base1, base2, base3}, A(StoneDark, alpha));
    // shadow
    shadowEllipse(p, cam.project(prop.x + 0.42, prop.z + 0.24, 0.0), (hx + hz) * 0.48f * u,
                  (hx + hz) * 0.22f * u, alpha);
    // columns
    const float cols = prop.wallH;
    const V2 corners[4][2] = {
        {L(-hx, -hz, 0.1f), L(-hx, -hz, cols)},
        {L(hx, -hz, 0.1f), L(hx, -hz, cols)},
        {L(hx, hz, 0.1f), L(hx, hz, cols)},
        {L(-hx, hz, 0.1f), L(-hx, hz, cols)},
    };
    for (int i = 0; i < 4; ++i) {
        p.line(corners[i][0], corners[i][1], 0.18f * u, A(WoodDark, alpha), true);
        p.line(corners[i][0] + V2{-0.03f * u, 0.0f}, corners[i][1] + V2{-0.03f * u, 0.0f}, 0.055f * u,
               A(Wood, alpha * 0.75f), true);
    }
    // lintel beams
    p.line(corners[0][1], corners[1][1], 0.12f * u, A(WoodDark, alpha), true);
    p.line(corners[3][1], corners[2][1], 0.12f * u, A(WoodDark, alpha), true);
    p.line(corners[1][1], corners[2][1], 0.12f * u, A(WoodDark, alpha), true);
    // broken stone blocks
    p.rect(base0.x + 0.12f * u, base0.y - 0.04f * u, 0.5f * u, 0.24f * u, A(mixColor(Stone, LeafDark, 0.35f), alpha));
    p.rect(base3.x - 0.2f * u, base3.y - 0.06f * u, 0.55f * u, 0.22f * u, A(Stone, alpha));
    RoofPalette rc;
    rc.front = rgba(104, 93, 80, 255);
    rc.left = rgba(84, 95, 83, 255);
    rc.right = rgba(73, 87, 77, 255);
    rc.back = rgba(62, 73, 68, 255);
    rc.edge = rgba(51, 59, 56, 255);
    drawHipRoof(p, cam, prop, scale, u, alpha, 0.0f, hx, hz, cols, 0.52f, prop.roofH, std::max(0.4f, hx * 0.5f), rc, false);
}

void drawBuilding(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha) {
    const float px = cam.pxPerUnit();
    const float u = px * scale;
    const float hx = prop.w * 0.5f;
    const float hz = prop.d * 0.5f;
    const float c = std::cos(prop.yaw);
    const float s = std::sin(prop.yaw);
    auto L = [&](float lx, float lz, float ly) {
        const double wx = prop.x + static_cast<double>((lx * c - lz * s) * scale);
        const double wz = prop.z + static_cast<double>((lx * s + lz * c) * scale);
        return cam.project(wx, wz, static_cast<double>(ly * scale + prop.baseY));
    };

    // Which authored facades face the camera? The +z and +x faces carry the
    // door/window art; it must not float over the back walls when the view
    // rotates. viewAng combines the prop's yaw with the camera's.
    const float viewAng = prop.yaw + cam.yaw;
    auto faceVisible = [viewAng](float nx, float nz) {
        const float vc = std::cos(viewAng), vs = std::sin(viewAng);
        const float vx = nx * vc - nz * vs;
        const float vz = nx * vs + nz * vc;
        return (vx + vz) > 0.001f;
    };
    const bool frontVisible = faceVisible(0.0f, 1.0f);
    const bool rightVisible = faceVisible(1.0f, 0.0f);
    const bool showFacades = frontVisible && rightVisible;

    const float wallH = prop.wallH;
    const float roofH = prop.roofH;
    const bool hall = prop.style == 1;
    const bool woodHouse = prop.style == 2;
    const bool tower = prop.style == 3;
    const bool ruin = prop.style == 4;
    if (ruin) {
        drawPavilion(p, cam, prop, scale, alpha);
        return;
    }

    // Ground shadow cast down-right (sun from upper-left).
    shadowEllipse(p, cam.project(prop.x + 0.55, prop.z + 0.34, 0.0), (hx + hz) * 0.52f * u,
                  (hx + hz) * 0.225f * u, alpha);

    const Color wallLit = woodHouse ? rgba(188, 162, 124, 255) : Plaster;
    const Color wallShade = woodHouse ? rgba(152, 125, 94, 255) : PlasterSh;
    const Color timber = WoodDark;
    const Color roofFront = hall ? rgba(62, 84, 88, 255) : Roof;
    const Color roofLeft = hall ? rgba(50, 70, 75, 255) : RoofDark;
    const Color roofRight = hall ? rgba(72, 95, 98, 255) : RoofLight;
    const Color roofBack = shade(roofLeft, 0.82f);
    const Color ridgeEdge = shade(roofLeft, 0.82f);

    const int tiers = tower ? 3 : 1;
    float cumY = 0.0f;
    float tierHx = hx;
    float tierHz = hz;

    for (int tier = 0; tier < tiers; ++tier) {
        const float th = tower ? (tier == 0 ? 2.25f : (tier == 1 ? 1.75f : 1.55f)) : wallH;
        const float bx = tier * 0.55f;  // each tier sits a little higher inside the roof below
        (void)bx;
        const float y0 = cumY;
        const float y1 = cumY + th;
        const float freq = tower ? 1.0f - 0.14f * static_cast<float>(tier) : 1.0f;
        const float ax = hx * freq;
        const float az = hz * freq;

        const V2 c0 = L(-ax, -az, y0), c1 = L(ax, -az, y0), c2 = L(ax, az, y0), c3 = L(-ax, az, y0);
        const V2 t0 = L(-ax, -az, y1), t1 = L(ax, -az, y1), t2 = L(ax, az, y1), t3 = L(-ax, az, y1);

        // Four walls with a stone plinth, painter-sorted by depth so the box
        // reads solid from any camera yaw, not only the default one.
        struct WallFace {
            V2 a, b, ta, tb;
            Color col;
            float depth;
        };
        WallFace faces[4] = {
            {c3, c2, t2, t3, A(wallLit, alpha), 0.0f},                  // +z (lit)
            {c1, c2, t2, t1, A(wallShade, alpha), 0.0f},                // +x (shade)
            {c1, c0, t0, t1, A(shade(wallShade, 0.78f), alpha), 0.0f},  // -z (back)
            {c0, c3, t3, t0, A(shade(wallLit, 0.68f), alpha), 0.0f},    // -x (back)
        };
        for (WallFace& f : faces) f.depth = (f.a.y + f.b.y + f.ta.y + f.tb.y) * 0.25f;
        std::sort(std::begin(faces), std::end(faces),
                  [](const WallFace& f1, const WallFace& f2) { return f1.depth < f2.depth; });
        for (const WallFace& f : faces) {
            p.quad(f.a, f.b, f.tb, f.ta, f.col);
            if (tier == 0) {
                const float pl = 0.34f / std::max(0.2f, th);
                p.quad(f.a, f.b, lerp(f.b, f.tb, pl), lerp(f.a, f.ta, pl), A(Stone, alpha * 0.9f));
            }
        }

        // Subtle gradient band on the lit wall for volume (front view only).
        if ((!tower || tier == 0) && frontVisible) {
            p.quadGradient(t3, t2, lerp(t2, c2, 0.26f), lerp(t3, c3, 0.26f), A(shade(wallLit, 0.92f), alpha),
                           A(shade(wallLit, 0.92f), alpha), A(wallLit, alpha), A(wallLit, alpha));
        }

        // Timber frame, doors and windows on the ground tier.
        const float pxWorld = 1.0f / std::max(1.0f, ax + az);  // unused helper guard
        (void)pxWorld;
        if (tier == 0) {
            auto leftFace = [&](float tx, float ly) { return L(-ax + 2.0f * ax * tx, az, ly); };
            auto rightFace = [&](float tx, float ly) { return L(ax, -az + 2.0f * az * tx, ly); };

            if (showFacades && hall) {
                // Cinnabar columns on the lit facade.
                for (float tx : {0.06f, 0.5f, 0.94f}) {
                    p.line(leftFace(tx, 0.05f), leftFace(tx, y1 - 0.05f), std::max(2.2f, 0.15f * u),
                           A(CinnabarDk, alpha), true);
                    p.line(leftFace(tx, 0.05f) + V2{0.03f * u, 0.0f}, leftFace(tx, y1 - 0.05f) + V2{0.03f * u, 0.0f},
                           std::max(1.2f, 0.055f * u), A(Cinnabar, alpha), true);
                }
                for (float tx : {0.06f, 0.94f}) {
                    p.line(rightFace(tx, 0.05f), rightFace(tx, y1 - 0.05f), std::max(2.2f, 0.13f * u),
                           A(CinnabarDk, alpha), true);
                }
                // Tall central door on the lit face.
                const float dt0 = 0.4f, dt1 = 0.6f;
                const V2 dl = leftFace(dt0, 0.12f), dr = leftFace(dt1, 0.12f);
                const V2 dul = leftFace(dt0, 1.85f), dur = leftFace(dt1, 1.85f);
                p.quad(dl, dr, dur, dul, A(WoodDark, alpha));
                p.quad(lerp(dl, dul, 0.12f), lerp(dr, dur, 0.12f), lerp(dr, dur, 0.86f), lerp(dl, dul, 0.86f), A(Wood, alpha));
                p.line(lerp(dl, dr, 0.5f), lerp(dul, dur, 0.5f), std::max(1.2f, 0.05f * u), A(WoodDark, alpha), true);
                p.line(leftFace(dt0 - 0.025f, 2.0f), leftFace(dt1 + 0.025f, 2.0f), std::max(2.0f, 0.11f * u), A(Gold, alpha), true);
                // Gold name plaque above the door.
                const V2 pl = leftFace(0.43f, 2.12f), pr = leftFace(0.57f, 2.12f);
                const V2 pu = leftFace(0.57f, 2.34f), pv = leftFace(0.43f, 2.34f);
                p.quad(pl, pr, pu, pv, A(Gold, alpha));
                p.line(lerp(pl, pr, 0.25f), lerp(pl, pr, 0.75f), std::max(1.0f, 0.035f * u), A(WoodDark, alpha * 0.75f), true);
                // Side windows (right face).
                for (float wx : {0.22f, 0.52f, 0.80f}) {
                    const float ww = 0.075f;
                    const V2 a = rightFace(wx - ww, 1.05f), b = rightFace(wx + ww, 1.05f);
                    const V2 cc = rightFace(wx + ww, 1.82f), d = rightFace(wx - ww, 1.82f);
                    p.quad(a, b, cc, d, A(WoodDark, alpha));
                    p.quad(lerp(a, b, 0.16f), lerp(a, b, 0.84f), lerp(d, cc, 0.16f), lerp(d, cc, 0.84f), A(rgba(228, 205, 150, 255), alpha * 0.68f));
                    p.line(lerp(a, b, 0.5f), lerp(d, cc, 0.5f), std::max(1.0f, 0.035f * u), A(WoodDark, alpha * 0.8f));
                }
            } else if (showFacades) {
                // Timber frame: vertical posts + horizontal beams.
                const float beam = std::max(1.6f, 0.085f * u);
                p.line(leftFace(0.02f, 0.05f), leftFace(0.02f, y1 - 0.04f), beam, A(timber, alpha), true);
                p.line(leftFace(0.98f, 0.05f), leftFace(0.98f, y1 - 0.04f), beam, A(timber, alpha), true);
                p.line(leftFace(0.33f, 0.05f), leftFace(0.33f, y1 - 0.04f), beam * 0.72f, A(timber, alpha * 0.92f), true);
                p.line(leftFace(0.67f, 0.05f), leftFace(0.67f, y1 - 0.04f), beam * 0.72f, A(timber, alpha * 0.92f), true);
                p.line(leftFace(0.0f, y1 - 0.08f), leftFace(1.0f, y1 - 0.08f), beam, A(timber, alpha), true);
                p.line(leftFace(0.0f, y1 * 0.52f), leftFace(1.0f, y1 * 0.52f), beam * 0.72f, A(timber, alpha * 0.95f), true);
                p.line(rightFace(0.03f, 0.05f), rightFace(0.03f, y1 - 0.04f), beam, A(shade(timber, 0.86f), alpha), true);
                p.line(rightFace(0.50f, 0.05f), rightFace(0.50f, y1 - 0.04f), beam * 0.72f, A(shade(timber, 0.86f), alpha), true);
                p.line(rightFace(0.97f, 0.05f), rightFace(0.97f, y1 - 0.04f), beam, A(shade(timber, 0.86f), alpha), true);
                p.line(rightFace(0.0f, y1 - 0.08f), rightFace(1.0f, y1 - 0.08f), beam, A(shade(timber, 0.86f), alpha), true);
                p.line(rightFace(0.0f, y1 * 0.52f), rightFace(1.0f, y1 * 0.52f), beam * 0.72f, A(shade(timber, 0.86f), alpha), true);

                // Door on lit face between posts 0.33 and 0.67? Put central door at 0.5, so shift posts.
                const float dt0 = 0.42f, dt1 = 0.58f;
                const V2 dl = leftFace(dt0, 0.06f), dr = leftFace(dt1, 0.06f);
                const V2 dul = leftFace(dt0, 1.62f), dur = leftFace(dt1, 1.62f);
                p.quad(dl, dr, dur, dul, A(WoodDark, alpha));
                p.quad(lerp(dl, dul, 0.10f), lerp(dr, dur, 0.10f), lerp(dr, dur, 0.90f), lerp(dl, dul, 0.90f), A(Wood, alpha));
                p.line(lerp(dl, dr, 0.5f), lerp(dul, dur, 0.5f), std::max(1.0f, 0.04f * u), A(WoodDark, alpha), true);
                p.line(leftFace(dt0 - 0.03f, 1.70f), leftFace(dt1 + 0.03f, 1.70f), std::max(1.8f, 0.09f * u), A(WoodDark, alpha), true);
                // Window left of the door and one on the shaded face.
                {
                    const V2 a = leftFace(0.10f, 0.92f), b = leftFace(0.26f, 0.92f);
                    const V2 cc = leftFace(0.26f, 1.44f), d = leftFace(0.10f, 1.44f);
                    p.quad(a, b, cc, d, A(WoodDark, alpha));
                    p.quad(lerp(a, b, 0.14f), lerp(a, b, 0.86f), lerp(d, cc, 0.14f), lerp(d, cc, 0.86f), A(rgba(222, 201, 152, 255), alpha * 0.72f));
                    p.line(lerp(a, b, 0.5f), lerp(d, cc, 0.5f), std::max(1.0f, 0.035f * u), A(WoodDark, alpha * 0.8f));
                    p.line(lerp(lerp(a, b, 0.14f), lerp(d, cc, 0.14f), 0.5f), lerp(lerp(a, b, 0.86f), lerp(d, cc, 0.86f), 0.5f), std::max(1.0f, 0.035f * u), A(WoodDark, alpha * 0.8f));
                }
                {
                    const float wx = 0.50f, ww = 0.095f;
                    const V2 a = rightFace(wx - ww, 0.92f), b = rightFace(wx + ww, 0.92f);
                    const V2 cc = rightFace(wx + ww, 1.44f), d = rightFace(wx - ww, 1.44f);
                    p.quad(a, b, cc, d, A(WoodDark, alpha));
                    p.quad(lerp(a, b, 0.15f), lerp(a, b, 0.85f), lerp(d, cc, 0.15f), lerp(d, cc, 0.85f), A(rgba(205, 187, 144, 255), alpha * 0.68f));
                    p.line(lerp(a, b, 0.5f), lerp(d, cc, 0.5f), std::max(1.0f, 0.035f * u), A(WoodDark, alpha * 0.8f));
                }
            }
        } else if (tower && showFacades) {
            // Slatted upper gallery for the watchtower.
            const float beam = std::max(1.4f, 0.07f * u);
            for (int k = 1; k <= 2; ++k) {
                const float ty = y0 + (y1 - y0) * static_cast<float>(k) / 3.0f;
                p.line(L(-ax, az, ty), L(ax, az, ty), beam, A(timber, alpha), true);
                p.line(L(ax, -az, ty), L(ax, az, ty), beam, A(shade(timber, 0.86f), alpha), true);
            }
            const V2 wa = L(-ax * 0.45f, az, y0 + (y1 - y0) * 0.38f), wb = L(ax * 0.45f, az, y0 + (y1 - y0) * 0.38f);
            const V2 wc = L(ax * 0.45f, az, y0 + (y1 - y0) * 0.68f), wd = L(-ax * 0.45f, az, y0 + (y1 - y0) * 0.68f);
            p.quad(wa, wb, wc, wd, A(rgba(37, 46, 47, 255), alpha));
            p.line(L(ax, -az, y0 + (y1 - y0) * 0.5f), L(ax, az, y0 + (y1 - y0) * 0.5f), beam, A(shade(timber, 0.86f), alpha), true);
        }

        // Roof for this tier.
        RoofPalette rc{roofFront, roofLeft, roofRight, roofBack, ridgeEdge};
        float ov = hall ? 0.72f : 0.56f;
        if (tower) ov = 0.66f - 0.05f * static_cast<float>(tier);
        const float rH = tower ? (tier == 2 ? roofH : 1.15f - 0.12f * static_cast<float>(tier)) : roofH;
        const float ridge = tower ? std::max(0.18f, ax * 0.32f) : std::max(0.45f, ax - az * 0.48f);
        drawHipRoof(p, cam, prop, scale, u, alpha, 0.0f, ax, az, y1, ov, rH, ridge, rc, hall || tier == 2);
        cumY = y1 + rH * 0.50f;
        tierHx = ax;
        tierHz = az;
    }
    (void)tierHx;
    (void)tierHz;

    // Hall front steps down to the ground.
    if (hall && frontVisible) {
        const float stepW = 1.45f;
        const V2 s0 = L(-stepW, hz + 0.02f, 0.0f), s1 = L(stepW, hz + 0.02f, 0.0f);
        const V2 s2 = L(stepW, hz + 0.72f, 0.0f), s3 = L(-stepW, hz + 0.72f, 0.0f);
        p.polygon({s0, s1, s2, s3}, A(StoneLight, alpha));
        p.line(s0, s1, std::max(1.2f, 0.055f * u), A(StoneDark, alpha), true);
        p.line(s3, s2, std::max(1.2f, 0.055f * u), A(StoneDark, alpha), true);
        p.line(lerp(s0, s3, 0.5f), lerp(s1, s2, 0.5f), std::max(1.0f, 0.045f * u), A(Stone, alpha), true);
        p.line(lerp(s3, s2, 0.34f), lerp(s0, s1, 0.34f), std::max(1.0f, 0.04f * u), A(Stone, alpha), true);
        p.line(lerp(s3, s2, 0.67f), lerp(s0, s1, 0.67f), std::max(1.0f, 0.04f * u), A(Stone, alpha), true);
    }
}

// ---- altar -----------------------------------------------------------------
void drawAltar(Painter& p, const IsoCamera& cam, const Prop& prop, float scale, float alpha,
               double time, float charge) {
    const float u = cam.pxPerUnit() * scale;
    const float px = cam.pxPerUnit();
    charge = clamp01(charge);
    const float breath = 0.5f + 0.5f * std::sin(static_cast<float>(time) * 1.8f);
    const Color glowCol = mixColor(Jade, GoldBright, charge);
    const Color runeCol = mixColor(Jade, Gold, charge * 0.85f);

    // Stepped round dais (three projected discs + top disc).
    groundDiscFill(p, cam, prop.x, prop.z, 2.25f * scale, 0.04, A(StoneDark, alpha * 0.95f));
    groundDiscFill(p, cam, prop.x, prop.z, 2.08f * scale, 0.16, A(Stone, alpha));
    groundDiscFill(p, cam, prop.x, prop.z, 1.88f * scale, 0.20, A(StoneLight, alpha));
    groundDiscFill(p, cam, prop.x, prop.z, 1.45f * scale, 0.31, A(rgba(184, 176, 156, 255), alpha));
    groundRing(p, cam, prop.x, prop.z, 1.88f * scale, 0.20f + 0.01f, std::max(1.2f, 0.055f * u), A(StoneDark, alpha * 0.8f));
    groundRing(p, cam, prop.x, prop.z, 1.45f * scale, 0.32f, std::max(1.2f, 0.055f * u), A(StoneDark, alpha * 0.62f));

    // Rotating rune ring on the dais.
    groundRing(p, cam, prop.x, prop.z, 1.62f * scale, 0.33f, std::max(2.0f, 0.085f * u), A(runeCol, alpha * (0.42f + 0.35f * breath)));
    const int runes = 10;
    for (int i = 0; i < runes; ++i) {
        const float a = static_cast<float>(time) * 0.22f + TAU * static_cast<float>(i) / static_cast<float>(runes);
        V2 rp[3];
        const float r0 = 1.78f * scale, r1 = 1.96f * scale;
        rp[0] = cam.project(prop.x + std::cos(a) * r0, prop.z + std::sin(a) * r0, 0.34);
        rp[1] = cam.project(prop.x + std::cos(a + 0.085f) * r0, prop.z + std::sin(a + 0.085f) * r0, 0.34);
        rp[2] = cam.project(prop.x + std::cos(a + 0.042f) * r1, prop.z + std::sin(a + 0.042f) * r1, 0.34);
        p.polygon(rp, 3, A(runeCol, alpha * (0.5f + 0.3f * breath)));
    }

    // Four stone pillars around the dais.
    const float angles[4] = {0.79f, 2.36f, 3.93f, 5.50f};
    struct PillarDraw {
        V2 base;
        V2 top;
        float depth;
        int idx;
    } pillars[4];
    for (int i = 0; i < 4; ++i) {
        const float a = angles[i];
        const double pxw = prop.x + std::cos(a) * 1.74 * scale;
        const double pzw = prop.z + std::sin(a) * 1.74 * scale;
        pillars[i].base = cam.project(pxw, pzw, 0.22);
        pillars[i].top = cam.project(pxw, pzw, 1.62 * static_cast<double>(scale) + 0.22);
        pillars[i].depth = static_cast<float>(std::cos(a) + std::sin(a));
        pillars[i].idx = i;
    }
    std::sort(pillars, pillars + 4, [](const PillarDraw& a, const PillarDraw& b) { return a.depth < b.depth; });
    for (int i = 0; i < 4; ++i) {
        const PillarDraw& pl = pillars[i];
        p.line(pl.base, pl.top, 0.24f * u, A(StoneDark, alpha), true);
        p.line(pl.base + V2{-0.04f * u, 0.0f}, pl.top + V2{-0.04f * u, 0.0f}, 0.11f * u, A(StoneLight, alpha), true);
        p.rect(pl.base.x - 0.21f * u, pl.base.y - 0.07f * u, 0.42f * u, 0.13f * u, A(StoneDark, alpha));
        // cap
        p.rect(pl.top.x - 0.19f * u, pl.top.y - 0.12f * u, 0.38f * u, 0.16f * u, A(mixColor(StoneLight, runeCol, 0.35f), alpha));
        p.circle(pl.top + V2{0.0f, -0.17f * u}, 0.085f * u, A(runeCol, alpha * (0.7f + 0.3f * breath)), 12);
    }

    // Central stone altar block.
    const float bx = 0.72f, bz = 0.44f;  // half extents in local world units
    const float yB = 0.30f, yM = 0.92f, yT = 1.05f;
    auto P = [&](float lx, float lz, float ly) {
        return cam.project(prop.x + static_cast<double>(lx * scale), prop.z + static_cast<double>(lz * scale),
                           static_cast<double>(ly * scale + prop.baseY));
    };
    const V2 b1 = P(bx, -bz, yB), b2 = P(bx, bz, yB), b3 = P(-bx, bz, yB);
    const V2 m1 = P(bx * 0.82f, -bz * 0.82f, yM);
    const V2 m2 = P(bx * 0.82f, bz * 0.82f, yM), m3 = P(-bx * 0.82f, bz * 0.82f, yM);
    const V2 t0 = P(-bx * 0.95f, -bz * 0.95f, yT), t1 = P(bx * 0.95f, -bz * 0.95f, yT);
    const V2 t2 = P(bx * 0.95f, bz * 0.95f, yT), t3 = P(-bx * 0.95f, bz * 0.95f, yT);
    // faces
    p.quad(b3, b2, m2, m3, A(Stone, alpha));
    p.quad(b1, b2, m2, m1, A(StoneDark, alpha));
    p.quad(m3, m2, t2, t3, A(StoneLight, alpha));
    p.quad(m1, m2, t2, t1, A(mixColor(Stone, StoneDark, 0.45f), alpha));
    // top
    p.quad(t0, t1, t2, t3, A(rgba(202, 194, 172, 255), alpha));
    // gold trim & glowing rune lines on lit face
    p.line(m3, m2, std::max(1.6f, 0.07f * u), A(Gold, alpha * 0.9f), true);
    p.line(m1, m2, std::max(1.2f, 0.055f * u), A(shade(Gold, 0.78f), alpha * 0.8f), true);
    p.line(t3, t2, std::max(1.2f, 0.045f * u), A(Gold, alpha * 0.7f), true);
    const Color runeA = A(runeCol, alpha * (0.62f + 0.30f * breath));
    p.line(P(-0.36f, bz * 0.96f, 0.52f), P(-0.10f, bz * 0.96f, 0.72f), std::max(1.4f, 0.06f * u), runeA, true);
    p.line(P(-0.10f, bz * 0.96f, 0.72f), P(0.12f, bz * 0.96f, 0.50f), std::max(1.4f, 0.06f * u), runeA, true);
    p.line(P(0.12f, bz * 0.96f, 0.50f), P(0.36f, bz * 0.96f, 0.72f), std::max(1.4f, 0.06f * u), runeA, true);

    // Floating Gu cocoon above the altar.
    const float bob = 0.11f * std::sin(static_cast<float>(time) * 1.9f);
    const V2 cc = cam.project(prop.x, prop.z, 2.58 + bob);
    const float cw = 0.26f * u * (1.0f + 0.04f * std::sin(static_cast<float>(time) * 2.6f));
    const float ch = 0.46f * u;
    // halo layers
    p.glow(cc, 1.05f * u, A(glowCol, alpha * (0.20f + 0.20f * charge + 0.06f * breath)), 5);
    // orbit rings
    const float spin = static_cast<float>(time);
    ringOfEllipse(p, cc, 0.62f * u, 0.20f * u, 0.36f, std::max(1.6f, 0.055f * u),
                  A(glowCol, alpha * 0.80f), spin * 1.3f, spin * 1.3f + TAU * 0.72f, 36);
    ringOfEllipse(p, cc, 0.48f * u, 0.16f * u, -0.52f, std::max(1.4f, 0.045f * u),
                  A(mixColor(glowCol, Moon, 0.45f), alpha * 0.70f), -spin * 1.7f + 1.2f, -spin * 1.7f + 1.2f + TAU * 0.66f, 34);
    // cocoon silhouette: vertical leaf/diamond with rounded belly
    const V2 tips[8] = {
        cc + V2{0.0f, -ch},
        cc + V2{cw * 0.86f, -ch * 0.36f},
        cc + V2{cw, ch * 0.08f},
        cc + V2{cw * 0.72f, ch * 0.56f},
        cc + V2{0.0f, ch},
        cc + V2{-cw * 0.72f, ch * 0.56f},
        cc + V2{-cw, ch * 0.08f},
        cc + V2{-cw * 0.86f, -ch * 0.36f},
    };
    p.polygon(tips, 8, A(mixColor(JadeDk, Gold, charge * 0.55f), alpha * 0.96f));
    const V2 inner[8] = {
        cc + V2{0.0f, -ch * 0.78f},
        cc + V2{cw * 0.55f, -ch * 0.28f},
        cc + V2{cw * 0.65f, ch * 0.06f},
        cc + V2{cw * 0.46f, ch * 0.44f},
        cc + V2{0.0f, ch * 0.78f},
        cc + V2{-cw * 0.46f, ch * 0.44f},
        cc + V2{-cw * 0.65f, ch * 0.06f},
        cc + V2{-cw * 0.55f, -ch * 0.28f},
    };
    p.polygonGradient(inner, 8, cc + V2{-0.04f * u, -0.08f * u}, A(mixColor(Moon, MoonWhite, 0.35f + 0.35f * charge), alpha),
                      A(mixColor(Jade, GoldBright, charge * 0.7f), alpha * 0.90f));
    // cocoon seam + core
    p.line(cc + V2{0.0f, -ch * 0.72f}, cc + V2{0.0f, ch * 0.72f}, std::max(1.2f, 0.04f * u), A(MoonWhite, alpha * 0.5f), true);
    p.circle(cc + V2{-0.05f * u, -ch * 0.10f}, 0.085f * u, A(MoonWhite, alpha * 0.9f), 14);
    p.circle(cc + V2{-0.055f * u, -ch * 0.12f}, 0.15f * u, A(glowCol, alpha * 0.25f), 16);
    // small rising motes
    for (int i = 0; i < 7; ++i) {
        const float ph = static_cast<float>(i) * 1.71f;
        const float rr = 0.9f + 0.5f * std::sin(ph);
        const float ang = static_cast<float>(time) * (0.35f + 0.05f * static_cast<float>(i % 3)) + ph;
        const float rise = std::fmod(static_cast<float>(time) * 0.28f + static_cast<float>(i) * 0.143f, 1.0f);
        const V2 p3 = cam.project(prop.x + std::cos(ang) * rr, prop.z + std::sin(ang) * rr, 0.6 + rise * 2.7);
        p.circle(p3, std::max(1.2f, 0.045f * u * (1.0f - rise * 0.5f)), A(glowCol, alpha * (1.0f - rise) * 0.85f), 10);
    }
    (void)px;
}

}  // namespace

float propVisualHeight(const Prop& prop) {
    switch (prop.kind) {
        case PropKind::Altar: return 3.6f;
        case PropKind::Hall: return prop.wallH + prop.roofH + 0.5f;
        case PropKind::House: return prop.wallH + prop.roofH + 0.5f;
        case PropKind::Tower: return 8.8f;
        case PropKind::Ruin: return 3.0f;
        case PropKind::Broadleaf: return 3.4f * prop.size;
        case PropKind::Conifer: return 3.7f * prop.size;
        case PropKind::Bamboo: return 4.0f * prop.size;
        case PropKind::Rock: return 0.9f * prop.size;
        case PropKind::Lantern: return 2.6f;
        case PropKind::TrainingPost: return 1.6f;
        case PropKind::Stall: return 2.1f;
        case PropKind::Well: return 2.2f;
        case PropKind::Wall: return 2.2f;
        case PropKind::Gate: return 3.4f;
    }
    return 2.0f;
}

float propVisualRadius(const Prop& prop) {
    switch (prop.kind) {
        case PropKind::Altar: return 3.0f;
        case PropKind::Hall: return 0.5f * (prop.w + prop.d) + 0.7f;
        case PropKind::House: return 0.5f * (prop.w + prop.d) + 0.6f;
        case PropKind::Tower: return 2.4f;
        case PropKind::Ruin: return 3.0f;
        case PropKind::Broadleaf: return 1.3f * prop.size;
        case PropKind::Conifer: return 1.0f * prop.size;
        case PropKind::Bamboo: return 1.0f * prop.size;
        case PropKind::Rock: return 0.7f * prop.size;
        case PropKind::Lantern: return 0.4f;
        case PropKind::TrainingPost: return 0.5f;
        case PropKind::Stall: return 1.1f;
        case PropKind::Well: return 0.9f;
        case PropKind::Wall: return prop.w * 0.5f + 0.4f;
        case PropKind::Gate: return prop.w * 0.5f + 0.8f;
    }
    return 1.0f;
}

void drawWorldProp(Painter& p, const IsoCamera& cam, const Prop& prop, float age, double time,
                   float charge) {
    const float delay = (prop.kind == PropKind::Altar)
                            ? 0.0f
                            : (static_cast<float>((prop.seed * 2654435761U) % 11U) * 0.032f);
    if (prop.kind >= PropKind::Lantern && prop.kind != PropKind::Altar) {
        // Buildings and village fixtures assemble first; flora filters in after.
        // (Seeds still stagger individual pieces.)
    }
    const float raw = clamp01((age - delay) / 0.58f);
    if (raw <= 0.0f) return;
    const float scale = easeOutBack(raw, 1.25f);
    const float alpha = clamp01(raw * 2.4f);

    // Soft creation ring: the Manim "Create" idea applied to world generation.
    if (raw < 1.0f) {
        const float r = propVisualRadius(prop) * (0.35f + 0.65f * easeOutCubic(raw));
        groundRing(p, cam, prop.x, prop.z, r, 0.05, std::max(1.2f, 0.05f * cam.pxPerUnit()),
                   fade(GoldBright, (1.0f - raw) * 0.55f), 32);
    }

    switch (prop.kind) {
        case PropKind::Broadleaf: drawBroadleaf(p, cam, prop, scale, alpha, time); break;
        case PropKind::Conifer: drawConifer(p, cam, prop, scale, alpha, time); break;
        case PropKind::Bamboo: drawBamboo(p, cam, prop, scale, alpha, time); break;
        case PropKind::Rock: drawRock(p, cam, prop, scale, alpha); break;
        case PropKind::Lantern: drawLantern(p, cam, prop, scale, alpha, time); break;
        case PropKind::TrainingPost: drawTrainingPost(p, cam, prop, scale, alpha); break;
        case PropKind::Hall:
        case PropKind::House:
        case PropKind::Tower:
            drawBuilding(p, cam, prop, scale, alpha);
            break;
        case PropKind::Ruin: drawPavilion(p, cam, prop, scale, alpha); break;
        case PropKind::Altar: drawAltar(p, cam, prop, scale, alpha, time, charge); break;
        case PropKind::Stall: drawStall(p, cam, prop, scale, alpha, time); break;
        case PropKind::Well: drawWell(p, cam, prop, scale, alpha); break;
        case PropKind::Wall: drawWall(p, cam, prop, scale, alpha); break;
        case PropKind::Gate: drawGate(p, cam, prop, scale, alpha); break;
    }
}

void drawWorldGround(Painter& p, const World& world, const IsoCamera& cam, double time) {
    const float halfExt = cam.visibleHalfExtent() + 1.2f;
    const int minX = static_cast<int>(std::floor(cam.x - static_cast<double>(halfExt)));
    const int maxX = static_cast<int>(std::ceil(cam.x + static_cast<double>(halfExt)));
    const int minZ = static_cast<int>(std::floor(cam.z - static_cast<double>(halfExt)));
    const int maxZ = static_cast<int>(std::ceil(cam.z + static_cast<double>(halfExt)));
    const float px = cam.pxPerUnit();
    const auto& chunks = world.chunks();

    // 1. Terrain tiles + per-tile ecological detail (tufts, ripples, flowers).
    for (int iz = minZ; iz <= maxZ; ++iz) {
        const int cz = World::floorDiv(iz, CHUNK_SIZE);
        for (int ix = minX; ix <= maxX; ++ix) {
            const int cx = World::floorDiv(ix, CHUNK_SIZE);
            const uint64_t key = World::chunkKey(cx, cz);
            auto it = chunks.find(key);
            if (it == chunks.end()) continue;
            const Chunk& chunk = it->second;
            const int lx = ix - cx * CHUNK_SIZE;
            const int lz = iz - cz * CHUNK_SIZE;
            const TileInfo& tile = chunk.tiles[static_cast<size_t>(lz * CHUNK_SIZE + lx)];

            const double x0 = static_cast<double>(ix), x1 = x0 + 1.0;
            const double z0 = static_cast<double>(iz), z1 = z0 + 1.0;
            // Corners follow the terrace height, so the ground surface stays
            // continuous across slopes and cliffs.
            const V2 a = cam.project(x0, z0, static_cast<double>(world.groundHeight(x0, z0)));
            const V2 b = cam.project(x1, z0, static_cast<double>(world.groundHeight(x1, z0)));
            const V2 c = cam.project(x1, z1, static_cast<double>(world.groundHeight(x1, z1)));
            const V2 d = cam.project(x0, z1, static_cast<double>(world.groundHeight(x0, z1)));
            p.quad(a, b, c, d, tile.color);

            const uint32_t h = hash2i(ix, iz, world.seed() ^ 0xD3C0A7U);
            const float roll = unitFloat(h);
            const float r2 = unitFloat(hashU32(h ^ 0x91E1U));
            const float r3 = unitFloat(hashU32(h ^ 0x2F5AU));
            const TileType type = static_cast<TileType>(tile.type);

            if (type == TileType::Grass || type == TileType::Meadow || type == TileType::DryGrass) {
                if (roll < 0.42f) {
                    const float wx = static_cast<float>(ix) + 0.15f + r2 * 0.7f;
                    const float wz = static_cast<float>(iz) + 0.15f + r3 * 0.7f;
                    const float sway = std::sin(static_cast<float>(time) * 1.5f + wx * 0.8f + wz * 0.7f) * 0.035f;
                    const float hgt = 0.11f + r2 * 0.11f;
                    const Color dark = fade(shade(tile.color, 0.70f), 0.72f);
                    const Color lite = fade(shade(tile.color, 1.18f), 0.62f);
                    const float thick = std::max(1.1f, 0.036f * px);
                    const V2 base = cam.project(wx, wz, 0.0);
                    const V2 tip = cam.project(wx + 0.05 + sway, wz - 0.04 + sway * 0.6f, hgt);
                    p.line(base, tip, thick, dark, true);
                    p.line(base + V2{0.065f * px, 0.02f * px}, tip + V2{0.085f * px, 0.025f * px}, thick * 0.85f, dark, true);
                    p.line(base + V2{-0.055f * px, 0.015f * px}, tip + V2{-0.075f * px, 0.02f * px}, thick * 0.8f, lite, true);
                } else if (roll > 0.977f) {
                    // tiny wildflower
                    const float wx = static_cast<float>(ix) + 0.2f + r2 * 0.6f;
                    const float wz = static_cast<float>(iz) + 0.2f + r3 * 0.6f;
                    const V2 q = cam.project(wx, wz, 0.04);
                    const Color fc = (type == TileType::DryGrass) ? rgba(226, 210, 170, 255) : rgba(238, 226, 190, 255);
                    p.line(cam.project(wx, wz, 0.0), q, std::max(1.0f, 0.03f * px), fade(shade(tile.color, 0.72f), 0.7f), true);
                    p.circle(q + V2{0.0f, -1.5f}, std::max(1.4f, 0.05f * px), fc, 8);
                }
            } else if (type == TileType::DeepWater || type == TileType::Water) {
                if (roll < 0.46f) {
                    const float wx = static_cast<float>(ix) + 0.18f + r2 * 0.35f;
                    const float wz = static_cast<float>(iz) + 0.25f + r3 * 0.5f;
                    const float len = 0.25f + r2 * 0.30f;
                    const float phase = std::sin(static_cast<float>(time) * 1.1f + r3 * TAU + (ix + iz) * 0.4f);
                    const float alpha = 0.22f + 0.22f * (0.5f + 0.5f * phase);
                    const V2 a2 = cam.project(wx + 0.08 * phase, wz, 0.015);
                    const V2 b2 = cam.project(wx + len + 0.08 * phase, wz + 0.03f, 0.015);
                    p.line(a2, b2, std::max(1.1f, 0.038f * px), fade(WaterLight, alpha * 1.4f), true);
                } else if (roll > 0.93f) {
                    // small second ripple following the other diagonal
                    const float wx = static_cast<float>(ix) + 0.3f + r2 * 0.4f;
                    const float wz = static_cast<float>(iz) + 0.2f + r3 * 0.4f;
                    const float phase = std::sin(static_cast<float>(time) * 0.9f + r2 * 9.0f);
                    const V2 a2 = cam.project(wx, wz + 0.04 * phase, 0.015);
                    const V2 b2 = cam.project(wx + 0.08f, wz + 0.26f + 0.04 * phase, 0.015);
                    p.line(a2, b2, std::max(1.0f, 0.034f * px), fade(Moon, 0.22f), true);
                }
            } else if (type == TileType::Rock) {
                if (roll < 0.32f) {
                    const V2 a2 = cam.project(ix + 0.25 + r2 * 0.2, iz + 0.3 + r3 * 0.3, 0.0);
                    const V2 b2 = cam.project(ix + 0.55 + r2 * 0.2, iz + 0.5 + r3 * 0.25, 0.0);
                    p.line(a2, b2, std::max(1.1f, 0.035f * px), fade(shade(tile.color, 0.62f), 0.55f), true);
                }
            }
        }
    }

    // 2. Stone path from the training ground to the Spirit Gu Altar.
    static const D2 path[] = {
        {4.2, 1.6}, {7.6, -1.2}, {11.0, -4.0}, {14.2, -6.2}, {15.5, -7.0},
    };
    const float pathHalf = 0.92f;
    for (int i = 0; i + 1 < 5; ++i) {
        const D2 a = path[i], b = path[i + 1];
        const D2 dir = dnormalized(b - a);
        const D2 nrm = dperp(dir) * static_cast<double>(pathHalf);
        const V2 q0 = cam.project(a.x - nrm.x, a.z - nrm.z, 0.012);
        const V2 q1 = cam.project(a.x + nrm.x, a.z + nrm.z, 0.012);
        const V2 q2 = cam.project(b.x + nrm.x, b.z + nrm.z, 0.012);
        const V2 q3 = cam.project(b.x - nrm.x, b.z - nrm.z, 0.012);
        p.quad(q0, q1, q2, q3, rgba(168, 153, 124, 246));
        const float edge = std::max(1.2f, 0.055f * px);
        p.line(q0, q1, edge, fade(SoilDark, 0.45f));
        p.line(q3, q2, edge, fade(SoilDark, 0.45f));
        p.line(q1, q2, edge, fade(SoilDark, 0.45f));
        p.line(q0, q3, edge, fade(SoilDark, 0.45f));
        // paving slabs
        const float segLen = dlen(b - a);
        const int slabs = std::max(1, static_cast<int>(segLen / 1.15f));
        for (int k = 0; k < slabs; ++k) {
            const float t0 = (static_cast<float>(k) + 0.12f) / static_cast<float>(slabs);
            const float t1 = (static_cast<float>(k) + 0.88f) / static_cast<float>(slabs);
            const D2 m0 = a + (b - a) * static_cast<double>(t0);
            const D2 m1 = a + (b - a) * static_cast<double>(t1);
            const D2 inset = nrm * 0.68;
            const V2 s0 = cam.project(m0.x - inset.x, m0.z - inset.z, 0.016);
            const V2 s1 = cam.project(m0.x + inset.x, m0.z + inset.z, 0.016);
            const V2 s2 = cam.project(m1.x + inset.x, m1.z + inset.z, 0.016);
            const V2 s3 = cam.project(m1.x - inset.x, m1.z - inset.z, 0.016);
            const bool odd = ((static_cast<int>(std::floor(a.x * 3.0 + a.z * 5.0)) + k + i) & 1) != 0;
            p.quad(s0, s1, s2, s3, odd ? rgba(180, 166, 136, 235) : rgba(162, 147, 120, 235));
        }
    }

    // 2b. Market square: worn flagstones, border and a ring around the well.
    {
        const double mx0 = -21.0, mx1 = -11.0, mz0 = 9.0, mz1 = 16.0;
        const int cols = 10, rows = 7;
        for (int r = 0; r < rows; ++r) {
            for (int cI = 0; cI < cols; ++cI) {
                const double xa = mx0 + (mx1 - mx0) * cI / cols;
                const double xb = mx0 + (mx1 - mx0) * (cI + 1) / cols;
                const double za = mz0 + (mz1 - mz0) * r / rows;
                const double zb = mz0 + (mz1 - mz0) * (r + 1) / rows;
                const V2 a = cam.project(xa, za, 0.018), b = cam.project(xb, za, 0.018);
                const V2 c = cam.project(xb, zb, 0.018), d = cam.project(xa, zb, 0.018);
                const bool dark = ((r + cI) & 1) != 0;
                p.quad(a, b, c, d, dark ? rgba(156, 144, 122, 235) : rgba(168, 156, 132, 235));
            }
        }
        const V2 a = cam.project(mx0, mz0, 0.024), b = cam.project(mx1, mz0, 0.024);
        const V2 c = cam.project(mx1, mz1, 0.024), d = cam.project(mx0, mz1, 0.024);
        p.polyline({a, b, c, d}, std::max(1.6f, 0.065f * px), rgba(105, 99, 86, 220), true, true);
        groundRing(p, cam, -16.0, 11.8, 2.1, 0.03, std::max(1.4f, 0.05f * px),
                   rgba(116, 105, 88, 150), 40);
        groundRing(p, cam, -16.0, 11.8, 1.7, 0.03, std::max(1.0f, 0.032f * px),
                   rgba(124, 114, 96, 110), 36);
    }

    // 2c. Streets from the training ground to the market and the clan pavilion.
    {
        auto street = [&](const D2* pts, int n, float halfW) {
            for (int i = 0; i + 1 < n; ++i) {
                const D2 a = pts[i], b = pts[i + 1];
                const D2 dir = dnormalized(b - a);
                const D2 nrm = dperp(dir) * static_cast<double>(halfW);
                auto gp = [&](double sx, double sz) {
                    return cam.project(sx, sz, static_cast<double>(world.groundHeight(sx, sz)) + 0.010);
                };
                const V2 q0 = gp(a.x - nrm.x, a.z - nrm.z);
                const V2 q1 = gp(a.x + nrm.x, a.z + nrm.z);
                const V2 q2 = gp(b.x + nrm.x, b.z + nrm.z);
                const V2 q3 = gp(b.x - nrm.x, b.z - nrm.z);
                p.quad(q0, q1, q2, q3, rgba(160, 149, 128, 215));
                p.line(q0, q1, std::max(1.0f, 0.04f * px), fade(SoilDark, 0.35f));
                p.line(q3, q2, std::max(1.0f, 0.04f * px), fade(SoilDark, 0.35f));
            }
        };
        static const D2 toMarket[] = {{-4.6, 4.6}, {-8.0, 7.2}, {-11.5, 9.6}};
        street(toMarket, 3, 0.72f);

        // Grand central avenue through all three terraces (over the stairways).
        static const D2 grandAvenue[] = {{0.0, 108.0}, {0.0, 40.0}, {0.0, -40.0}, {0.0, -108.0}};
        street(grandAvenue, 4, 4.0f);
        // District cross streets on the upper and lower terraces.
        static const D2 upperCross[] = {{-70.0, -70.0}, {0.0, -70.0}, {70.0, -70.0}};
        street(upperCross, 3, 3.0f);
        static const D2 lowerCross[] = {{-70.0, 70.0}, {0.0, 70.0}, {70.0, 70.0}};
        street(lowerCross, 3, 3.0f);
        // Spur from the avenue up to the clan pavilion.
        static const D2 pavilionSpur[] = {{0.0, -52.0}, {-7.0, -57.0}, {-13.0, -60.0}};
        street(pavilionSpur, 3, 2.5f);
    }

    // 2d. Worked crop plots south-east of the village (farmers' workplace).
    {
        for (int plot = 0; plot < kCropPlotCount; ++plot) {
            const D2& f = kCropPlots[plot];
            const float gy = world.groundHeight(f.x, f.z);
            const double x0 = f.x - 2.2, x1 = f.x + 2.2, z0 = f.z - 1.5, z1 = f.z + 1.5;
            const V2 a = cam.project(x0, z0, gy + 0.020), b = cam.project(x1, z0, gy + 0.020);
            const V2 c = cam.project(x1, z1, gy + 0.020), d = cam.project(x0, z1, gy + 0.020);
            p.quad(a, b, c, d, rgba(112, 94, 64, 235));
            p.polyline({a, b, c, d}, std::max(1.2f, 0.045f * px), rgba(84, 70, 48, 220), true, true);
            for (int row = 1; row < 5; ++row) {
                const double zr = z0 + (z1 - z0) * row / 5.0;
                const V2 r0 = cam.project(x0 + 0.25, zr, gy + 0.030);
                const V2 r1 = cam.project(x1 - 0.25, zr, gy + 0.030);
                p.line(r0, r1, std::max(1.0f, 0.03f * px), rgba(76, 62, 40, 200));
                for (int k = 1; k < 7; ++k) {
                    const double xs = x0 + (x1 - x0) * k / 7.0;
                    const V2 q = cam.project(xs, zr, gy + 0.060);
                    p.line(q, q + V2{0.0f, -0.10f * px}, std::max(1.0f, 0.025f * px),
                           rgba(104, 128, 76, 230), true);
                }
            }
        }
    }

    // 3. Training field: pale flagstones, border, sparring ring and drill marks.
    {
        const double fx0 = -4.2, fx1 = 4.2, fz0 = -1.5, fz1 = 4.5;
        const int cols = 8, rows = 6;
        for (int r = 0; r < rows; ++r) {
            for (int cI = 0; cI < cols; ++cI) {
                const double xa = fx0 + (fx1 - fx0) * cI / cols;
                const double xb = fx0 + (fx1 - fx0) * (cI + 1) / cols;
                const double za = fz0 + (fz1 - fz0) * r / rows;
                const double zb = fz0 + (fz1 - fz0) * (r + 1) / rows;
                const V2 a = cam.project(xa, za, 0.018), b = cam.project(xb, za, 0.018);
                const V2 c = cam.project(xb, zb, 0.018), d = cam.project(xa, zb, 0.018);
                const bool dark = ((r + cI) & 1) != 0;
                p.quad(a, b, c, d, dark ? rgba(164, 152, 129, 245) : rgba(176, 164, 140, 245));
            }
        }
        const V2 a = cam.project(fx0, fz0, 0.024), b = cam.project(fx1, fz0, 0.024);
        const V2 c = cam.project(fx1, fz1, 0.024), d = cam.project(fx0, fz1, 0.024);
        const float border = std::max(1.8f, 0.075f * px);
        p.polyline({a, b, c, d}, border, rgba(105, 99, 86, 235), true, true);
        // Inner sparring circle.
        groundRing(p, cam, 0.0, 1.5, 1.9, 0.03, std::max(1.4f, 0.055f * px), rgba(116, 105, 88, 170), 44);
        groundRing(p, cam, 0.0, 1.5, 1.5, 0.03, std::max(1.0f, 0.035f * px), rgba(124, 114, 96, 120), 40);
        // Corner drill marks.
        const float mk = std::max(1.4f, 0.055f * px);
        const Color mkc = rgba(124, 95, 70, 190);
        const D2 marks[4] = {{fx0 + 0.45, fz0 + 0.45}, {fx1 - 0.45, fz0 + 0.45}, {fx0 + 0.45, fz1 - 0.45}, {fx1 - 0.45, fz1 - 0.45}};
        for (const D2& m : marks) {
            const V2 q0 = cam.project(m.x - 0.22, m.z, 0.03), q1 = cam.project(m.x + 0.22, m.z, 0.03);
            const V2 q2 = cam.project(m.x, m.z - 0.22, 0.03), q3 = cam.project(m.x, m.z + 0.22, 0.03);
            p.line(q0, q1, mk, mkc, true);
            p.line(q2, q3, mk, mkc, true);
        }
    }

    // 4. Stone apse beneath the altar.
    {
        groundDiscFill(p, cam, ALTAR_X, ALTAR_Z, 3.35, 0.012, rgba(152, 148, 134, 242), 40);
        groundDiscFill(p, cam, ALTAR_X, ALTAR_Z, 3.05, 0.014, rgba(168, 162, 145, 242), 40);
        groundRing(p, cam, ALTAR_X, ALTAR_Z, 3.35, 0.016, std::max(1.2f, 0.05f * px), fade(SoilDark, 0.55f), 48);
        // radial paving seams
        for (int i = 0; i < 12; ++i) {
            const float a = TAU * static_cast<float>(i) / 12.0f + 0.13f;
            const V2 r0 = cam.project(ALTAR_X + std::cos(a) * 2.35, ALTAR_Z + std::sin(a) * 2.35, 0.02);
            const V2 r1 = cam.project(ALTAR_X + std::cos(a) * 3.24, ALTAR_Z + std::sin(a) * 3.24, 0.02);
            p.line(r0, r1, std::max(1.0f, 0.035f * px), fade(SoilDark, 0.36f), true);
        }
    }
}

}  // namespace re
