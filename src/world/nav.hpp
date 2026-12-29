#pragma once
// Navigation layer for settlements (pooled zero-alloc A*, dynamic obstacle
// masks, and off-mesh links — upgraded from Ve-eng's nav_grid.hpp).
//
// A coarse walkability grid is baked from the same collision truth the player
// uses (terrain + prop footprints). Gates and barricades toggle through
// dynamicBlocked_ without rebuilding the grid, and off-mesh links connect
// stairs, bridges, or portals seamlessly.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/math.hpp"
#include "world/world.hpp"

namespace re {

struct OffMeshLink {
    int fromCx = 0;
    int fromCz = 0;
    int toCx = 0;
    int toCz = 0;
    float cost = 1.0f;
    uint32_t linkTag = 0u;
    bool bidirectional = true;
};

class NavGrid {
public:
    // `staticProps` are authoritative settlement props (e.g. the authored
    // village) that must block navigation even when their chunk is streamed
    // out. Streaming is presentation; the settlement layout is data.
    void build(const World& world, double minX, double minZ, double maxX, double maxZ,
               float cell = 0.5f, float agentRadius = 0.20f,
               const std::vector<Prop>* staticProps = nullptr) {
        initGrid(minX, minZ, maxX, maxZ, cell);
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
                staticBlocked_[index(cx, cz)] = block ? 1 : 0;
            }
        }
    }

    // Builds an empty walkable grid (for standalone tests or custom rooms).
    void buildEmpty(double minX, double minZ, double maxX, double maxZ, float cell = 0.5f) {
        initGrid(minX, minZ, maxX, maxZ, cell);
    }

    void setStaticBlockedRect(double x0, double z0, double x1, double z1,
                              bool blocked = true, double pad = 0.0) {
        markRect(staticBlocked_, x0, z0, x1, z1, blocked ? 1 : 0, pad);
    }

    void clearDynamicObstacles() {
        std::fill(dynamicBlocked_.begin(), dynamicBlocked_.end(), static_cast<uint8_t>(0));
    }

    void setDynamicBlockedRect(double x0, double z0, double x1, double z1,
                               bool blocked, double pad = 0.0) {
        markRect(dynamicBlocked_, x0, z0, x1, z1, blocked ? 1 : 0, pad);
    }

    void clearOffMeshLinks() { offMeshLinks_.clear(); }

    void addOffMeshLink(D2 fromPos, D2 toPos, float cost = 1.0f,
                        uint32_t linkTag = 0u, bool bidirectional = true) {
        if (!ready()) return;
        OffMeshLink link;
        link.fromCx = std::clamp(cellX(fromPos.x), 0, w_ - 1);
        link.fromCz = std::clamp(cellZ(fromPos.z), 0, h_ - 1);
        link.toCx = std::clamp(cellX(toPos.x), 0, w_ - 1);
        link.toCz = std::clamp(cellZ(toPos.z), 0, h_ - 1);
        link.cost = std::max(0.05f, cost);
        link.linkTag = linkTag;
        link.bidirectional = bidirectional;
        offMeshLinks_.push_back(link);
    }

    const std::vector<OffMeshLink>& offMeshLinks() const { return offMeshLinks_; }

    bool ready() const { return w_ > 0 && h_ > 0; }
    int width() const { return w_; }
    int height() const { return h_; }

    bool contains(double x, double z) const {
        if (!ready()) return false;
        const int cx = cellX(x);
        const int cz = cellZ(z);
        return cx >= 0 && cx < w_ && cz >= 0 && cz < h_;
    }

    bool walkableCell(int cx, int cz) const {
        if (cx < 0 || cz < 0 || cx >= w_ || cz >= h_) return false;
        const size_t i = index(cx, cz);
        return staticBlocked_[i] == 0 && dynamicBlocked_[i] == 0;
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

    // Pooled generation-stamped Grid A* (8 neighbours, no corner cutting,
    // plus off-mesh link relaxation). Zero heap allocations per query after warmup.
    std::vector<D2> findPath(D2 from, D2 to, int maxExpansions = 0) const {
        std::vector<D2> out;
        if (!ready()) return out;
        int sx = cellX(from.x), sz = cellZ(from.z);
        int gx = cellX(to.x), gz = cellZ(to.z);
        if (!snapWalkable(sx, sz) || !snapWalkable(gx, gz)) return out;
        if (sx == gx && sz == gz) return out;

        if (++generation_ == 0u) {
            std::fill(closedGen_.begin(), closedGen_.end(), 0u);
            std::fill(openGen_.begin(), openGen_.end(), 0u);
            generation_ = 1u;
        }
        const uint32_t gen = generation_;
        heap_.clear();

        const int start = static_cast<int>(index(sx, sz));
        const int goal = static_cast<int>(index(gx, gz));

        auto heur = [gx, gz](int cx, int cz) {
            const int dx = std::abs(cx - gx);
            const int dz = std::abs(cz - gz);
            return static_cast<float>(std::max(dx, dz)) +
                   0.4142f * static_cast<float>(std::min(dx, dz));
        };

        gScore_[static_cast<size_t>(start)] = 0.0f;
        came_[static_cast<size_t>(start)] = -1;
        openGen_[static_cast<size_t>(start)] = gen;
        pushHeap({heur(sx, sz), start});

        auto tryRelax = [&](int fromCell, int nx, int nz, float stepCost) {
            if (!walkableCell(nx, nz)) return;
            const size_t ni = index(nx, nz);
            if (closedGen_[ni] == gen) return;
            const float ng = gScore_[static_cast<size_t>(fromCell)] + stepCost;
            if (openGen_[ni] != gen || ng < gScore_[ni]) {
                openGen_[ni] = gen;
                gScore_[ni] = ng;
                came_[ni] = fromCell;
                pushHeap({ng + heur(nx, nz), static_cast<int>(ni)});
            }
        };

        bool found = false;
        int expansions = 0;
        while (!heap_.empty()) {
            if (maxExpansions > 0 && ++expansions > maxExpansions) break;
            const HeapItem cur = popHeap();
            const size_t ci = static_cast<size_t>(cur.cell);
            if (closedGen_[ci] == gen) continue;
            closedGen_[ci] = gen;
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
                    const float step = (dx != 0 && dz != 0) ? 1.41421f : 1.0f;
                    tryRelax(cur.cell, nx, nz, step);
                }
            }
            for (const OffMeshLink& link : offMeshLinks_) {
                if (link.fromCx == ccx && link.fromCz == ccz) {
                    tryRelax(cur.cell, link.toCx, link.toCz, link.cost);
                } else if (link.bidirectional && link.toCx == ccx && link.toCz == ccz) {
                    tryRelax(cur.cell, link.fromCx, link.fromCz, link.cost);
                }
            }
        }
        if (!found) return out;

        cellsScratch_.clear();
        for (int c = goal; c != -1; c = came_[static_cast<size_t>(c)]) {
            cellsScratch_.push_back(c);
        }
        std::reverse(cellsScratch_.begin(), cellsScratch_.end());
        for (size_t i = 0; i < cellsScratch_.size(); ++i) {
            if (i > 0 && i + 1 < cellsScratch_.size()) {
                const int px = cellsScratch_[i - 1] % w_, pz = cellsScratch_[i - 1] / w_;
                const int cx = cellsScratch_[i] % w_, cz = cellsScratch_[i] / w_;
                const int nx = cellsScratch_[i + 1] % w_, nz = cellsScratch_[i + 1] / w_;
                if ((cx - px) == (nx - cx) && (cz - pz) == (nz - cz)) continue;
            }
            out.push_back(cellCenter(cellsScratch_[i] % w_, cellsScratch_[i] / w_));
        }
        if (!out.empty()) out.erase(out.begin());  // current cell
        return out;
    }

private:
    struct HeapItem {
        float f;
        int cell;
    };

    void initGrid(double minX, double minZ, double maxX, double maxZ, float cell) {
        originX_ = minX;
        originZ_ = minZ;
        cell_ = std::max(0.25f, cell);
        w_ = std::max(1, static_cast<int>(std::ceil((maxX - minX) / static_cast<double>(cell_))));
        h_ = std::max(1, static_cast<int>(std::ceil((maxZ - minZ) / static_cast<double>(cell_))));
        const size_t n = static_cast<size_t>(w_) * static_cast<size_t>(h_);
        staticBlocked_.assign(n, 0);
        dynamicBlocked_.assign(n, 0);
        gScore_.assign(n, 0.0f);
        came_.assign(n, -1);
        closedGen_.assign(n, 0u);
        openGen_.assign(n, 0u);
        offMeshLinks_.clear();
        heap_.clear();
        heap_.reserve(n / 4u + 16u);
        cellsScratch_.clear();
        generation_ = 1u;
    }

    void markRect(std::vector<uint8_t>& layer, double x0, double z0, double x1, double z1,
                  uint8_t val, double pad) {
        if (!ready()) return;
        const double minX = std::min(x0, x1) - pad;
        const double maxX = std::max(x0, x1) + pad;
        const double minZ = std::min(z0, z1) - pad;
        const double maxZ = std::max(z0, z1) + pad;
        const int cx0 = std::clamp(cellX(minX), 0, w_ - 1);
        const int cx1 = std::clamp(cellX(maxX), 0, w_ - 1);
        const int cz0 = std::clamp(cellZ(minZ), 0, h_ - 1);
        const int cz1 = std::clamp(cellZ(maxZ), 0, h_ - 1);
        for (int cz = cz0; cz <= cz1; ++cz) {
            for (int cx = cx0; cx <= cx1; ++cx) {
                layer[index(cx, cz)] = val;
            }
        }
    }

    void pushHeap(HeapItem item) const {
        heap_.push_back(item);
        std::push_heap(heap_.begin(), heap_.end(),
                       [](const HeapItem& a, const HeapItem& b) { return a.f > b.f; });
    }

    HeapItem popHeap() const {
        std::pop_heap(heap_.begin(), heap_.end(),
                      [](const HeapItem& a, const HeapItem& b) { return a.f > b.f; });
        const HeapItem top = heap_.back();
        heap_.pop_back();
        return top;
    }

    size_t index(int cx, int cz) const {
        return static_cast<size_t>(cz) * static_cast<size_t>(w_) + static_cast<size_t>(cx);
    }
    int cellX(double x) const {
        return static_cast<int>(std::floor((x - originX_) / static_cast<double>(cell_)));
    }
    int cellZ(double z) const {
        return static_cast<int>(std::floor((z - originZ_) / static_cast<double>(cell_)));
    }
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
    std::vector<uint8_t> staticBlocked_;
    std::vector<uint8_t> dynamicBlocked_;
    std::vector<OffMeshLink> offMeshLinks_;

    // Pooled generation-stamped scratch buffers for zero-allocation A*.
    mutable std::vector<float> gScore_;
    mutable std::vector<int> came_;
    mutable std::vector<uint32_t> closedGen_;
    mutable std::vector<uint32_t> openGen_;
    mutable std::vector<HeapItem> heap_;
    mutable std::vector<int> cellsScratch_;
    mutable uint32_t generation_ = 1u;
};

}  // namespace re
