#pragma once
// Navigation layer for settlements.
//
// A coarse walkability grid is baked from the same collision truth the player
// uses (terrain + prop footprints), then A* routes NPCs around buildings.
// Header-only and settlement-agnostic: Gu Yue Village is the first caller, any
// future settlement can build its own NavGrid from its own bounds.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <vector>

#include "core/math.hpp"
#include "world/world.hpp"

namespace re {

class NavGrid {
public:
    // `staticProps` are authoritative settlement props (e.g. the authored
    // village) that must block navigation even when their chunk is streamed
    // out. Streaming is presentation; the settlement layout is data.
    void build(const World& world, double minX, double minZ, double maxX, double maxZ,
               float cell = 0.5f, float agentRadius = 0.20f,
               const std::vector<Prop>* staticProps = nullptr) {
        originX_ = minX;
        originZ_ = minZ;
        cell_ = cell;
        w_ = std::max(1, static_cast<int>(std::ceil((maxX - minX) / static_cast<double>(cell))));
        h_ = std::max(1, static_cast<int>(std::ceil((maxZ - minZ) / static_cast<double>(cell))));
        blocked_.assign(static_cast<size_t>(w_) * static_cast<size_t>(h_), 0);
        for (int cz = 0; cz < h_; ++cz) {
            for (int cx = 0; cx < w_; ++cx) {
                const D2 c = cellCenter(cx, cz);
                bool block = blockedCircle(world, c.x, c.z, agentRadius);
                if (!block && staticProps != nullptr) {
                    for (const Prop& p : *staticProps) {
                        const double rx = p.x - c.x;
                        const double rz = p.z - c.z;
                        if (rx * rx + rz * rz > 64.0) continue;
                        if (propBlocks(p, c.x, c.z, agentRadius)) {
                            block = true;
                            break;
                        }
                    }
                }
                blocked_[index(cx, cz)] = block ? 1 : 0;
            }
        }
    }

    bool ready() const { return w_ > 0 && h_ > 0; }
    int width() const { return w_; }
    int height() const { return h_; }

    bool walkableCell(int cx, int cz) const {
        if (cx < 0 || cz < 0 || cx >= w_ || cz >= h_) return false;
        return blocked_[index(cx, cz)] == 0;
    }
    bool walkableAt(double x, double z) const { return walkableCell(cellX(x), cellZ(z)); }

    // Nearest walkable point around `center`, searching outward from `radius`.
    D2 nearestWalkable(D2 center, float radius) const {
        if (walkableAt(center.x, center.z)) return center;
        for (float r = radius; r < radius + 14.0f; r += 0.5f) {
            for (int i = 0; i < 16; ++i) {
                const float a = TAU * static_cast<float>(i) / 16.0f;
                const D2 q{center.x + static_cast<double>(std::cos(a) * r),
                           center.z + static_cast<double>(std::sin(a) * r)};
                if (walkableAt(q.x, q.z)) return q;
            }
        }
        return center;
    }

    // Grid A* (8 neighbours, no corner cutting). Returns waypoints in world
    // coordinates with collinear cells collapsed; empty when no path exists.
    std::vector<D2> findPath(D2 from, D2 to) const {
        std::vector<D2> out;
        if (!ready()) return out;
        int sx = cellX(from.x), sz = cellZ(from.z);
        int gx = cellX(to.x), gz = cellZ(to.z);
        if (!snapWalkable(sx, sz) || !snapWalkable(gx, gz)) return out;
        if (sx == gx && sz == gz) return out;

        const int n = w_ * h_;
        const int start = index(sx, sz);
        const int goal = index(gx, gz);
        std::vector<float> gScore(static_cast<size_t>(n), 1e30f);
        std::vector<int> came(static_cast<size_t>(n), -1);
        std::vector<uint8_t> closed(static_cast<size_t>(n), 0);

        auto heur = [gx, gz](int cx, int cz) {
            const int dx = std::abs(cx - gx);
            const int dz = std::abs(cz - gz);
            return static_cast<float>(std::max(dx, dz)) +
                   0.4142f * static_cast<float>(std::min(dx, dz));
        };
        struct Node {
            float f;
            int cell;
        };
        struct Cmp {
            bool operator()(const Node& a, const Node& b) const { return a.f > b.f; }
        };
        std::priority_queue<Node, std::vector<Node>, Cmp> open;
        gScore[static_cast<size_t>(start)] = 0.0f;
        open.push({heur(sx, sz), start});
        bool found = false;
        while (!open.empty()) {
            const Node cur = open.top();
            open.pop();
            if (closed[static_cast<size_t>(cur.cell)] != 0) continue;
            closed[static_cast<size_t>(cur.cell)] = 1;
            if (cur.cell == goal) {
                found = true;
                break;
            }
            const int ccx = cur.cell % w_;
            const int ccz = cur.cell / w_;
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dz == 0) continue;
                    const int nx = ccx + dx;
                    const int nz = ccz + dz;
                    if (!walkableCell(nx, nz)) continue;
                    if (dx != 0 && dz != 0 &&
                        (!walkableCell(ccx + dx, ccz) || !walkableCell(ccx, ccz + dz))) {
                        continue;  // no cutting through wall corners
                    }
                    const int ni = index(nx, nz);
                    if (closed[static_cast<size_t>(ni)] != 0) continue;
                    const float step = (dx != 0 && dz != 0) ? 1.41421f : 1.0f;
                    const float ng = gScore[static_cast<size_t>(cur.cell)] + step;
                    if (ng < gScore[static_cast<size_t>(ni)]) {
                        gScore[static_cast<size_t>(ni)] = ng;
                        came[static_cast<size_t>(ni)] = cur.cell;
                        open.push({ng + heur(nx, nz), ni});
                    }
                }
            }
        }
        if (!found) return out;

        std::vector<int> cells;
        for (int c = goal; c != -1; c = came[static_cast<size_t>(c)]) cells.push_back(c);
        std::reverse(cells.begin(), cells.end());
        for (size_t i = 0; i < cells.size(); ++i) {
            if (i > 0 && i + 1 < cells.size()) {
                const int px = cells[i - 1] % w_, pz = cells[i - 1] / w_;
                const int cx = cells[i] % w_, cz = cells[i] / w_;
                const int nx = cells[i + 1] % w_, nz = cells[i + 1] / w_;
                if ((cx - px) == (nx - cx) && (cz - pz) == (nz - cz)) continue;
            }
            out.push_back(cellCenter(cells[i] % w_, cells[i] / w_));
        }
        if (!out.empty()) out.erase(out.begin());  // current cell
        return out;
    }

private:
    size_t index(int cx, int cz) const {
        return static_cast<size_t>(cz) * static_cast<size_t>(w_) + static_cast<size_t>(cx);
    }
    int cellX(double x) const { return static_cast<int>(std::floor((x - originX_) / static_cast<double>(cell_))); }
    int cellZ(double z) const { return static_cast<int>(std::floor((z - originZ_) / static_cast<double>(cell_))); }
    D2 cellCenter(int cx, int cz) const {
        return {originX_ + (static_cast<double>(cx) + 0.5) * static_cast<double>(cell_),
                originZ_ + (static_cast<double>(cz) + 0.5) * static_cast<double>(cell_)};
    }
    bool snapWalkable(int& cx, int& cz) const {
        if (walkableCell(cx, cz)) return true;
        for (int r = 1; r <= 8; ++r) {
            for (int dz = -r; dz <= r; ++dz) {
                for (int dx = -r; dx <= r; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                    if (walkableCell(cx + dx, cz + dz)) {
                        cx += dx;
                        cz += dz;
                        return true;
                    }
                }
            }
        }
        return false;
    }

    double originX_ = 0.0;
    double originZ_ = 0.0;
    float cell_ = 0.5f;
    int w_ = 0;
    int h_ = 0;
    std::vector<uint8_t> blocked_;
};

}  // namespace re
