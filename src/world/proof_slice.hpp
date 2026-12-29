#pragma once
// Single source of truth for the Phase 2 Witness Proof Slice geometry.
//
// Pure header with zero camera, renderer, raylib, or UI dependencies so
// simulation collision, NavGrid, NPC interior rules, the frozen 2.5D baseline
// draw, and future Step 2.2 Candidate A 3D rendering all read identical data.

#include <cmath>
#include <cstdint>

#include "core/math.hpp"

namespace re {

struct AxisBox2D {
    double minX = 0.0;
    double maxX = 0.0;
    double minZ = 0.0;
    double maxZ = 0.0;

    constexpr bool contains(double x, double z, double pad = 0.0) const {
        return x > minX - pad && x < maxX + pad && z > minZ - pad && z < maxZ + pad;
    }
};

struct Circle2D {
    double x = 0.0;
    double z = 0.0;
    double r = 0.0;
};

struct ProofHallSpec {
    static constexpr uint32_t kSeed = 715u;  // re-authored lower-terrace Tavern

    // Outer footprint: x in [-19.0, -7.0], z in [91.0, 105.0] on terrace y = -8.0.
    D2 center{-13.0, 98.0};
    double outerW = 12.0;
    double outerD = 14.0;
    double wallThick = 0.40;
    float ceilingH = 5.0f;   // underside of beams / wall height
    float ridgeH = 8.0f;     // roofH = 3.0f

    // Sole doorway on the East facade (wall slab x in [-7.4, -7.0]):
    // clear width 1.80 m (z in [97.1, 98.9]), height 2.80 m.
    D2 doorCenter{-7.2, 98.0};
    double doorWidth = 1.80;
    float doorHeight = 2.8f;

    // Five exact wall slabs (no +0.15 house fudge).
    AxisBox2D walls[5] = {
        {-19.0, -7.0, 91.0, 91.4},    // north wall
        {-19.0, -7.0, 104.6, 105.0},  // south wall
        {-19.0, -18.6, 91.0, 105.0},  // west wall
        {-7.4, -7.0, 91.0, 97.1},     // east wall (north jamb)
        {-7.4, -7.0, 98.9, 105.0},    // east wall (south jamb)
    };

    // Four interior columns (radius 0.20 m, height 5.0 m) as occlusion targets.
    Circle2D columns[4] = {
        {-15.8, 94.5, 0.20},
        {-10.2, 94.5, 0.20},
        {-15.8, 101.5, 0.20},
        {-10.2, 101.5, 0.20},
    };

    // One interior counter box (1.0 x 4.0 m, height 1.1 m).
    AxisBox2D counter{-17.3, -16.3, 96.0, 100.0};
    float counterH = 1.1f;

    // Interior clear volume: 11.2 x 13.2 m.
    AxisBox2D interiorBounds{-18.6, -7.4, 91.4, 104.6};

    // Canonical slice waypoints.
    D2 interiorIdle{-12.5, 98.0};
    D2 exteriorApron{-4.5, 98.0};
    D2 southGatePos{0.0, 112.5};

    // Keep-clear zones for wild prop and wild spawn generation.
    AxisBox2D hallKeepClear{-21.0, -4.5, 89.0, 107.0};
    AxisBox2D streetKeepClear{-5.5, 5.5, 86.0, 118.0};
};

inline constexpr ProofHallSpec kProofHall{};

inline bool proofHallBlocks(double x, double z, double extra) {
    for (const AxisBox2D& w : kProofHall.walls) {
        if (w.contains(x, z, extra)) return true;
    }
    for (const Circle2D& c : kProofHall.columns) {
        const double dx = x - c.x;
        const double dz = z - c.z;
        const double rr = c.r + extra;
        if (dx * dx + dz * dz < rr * rr) return true;
    }
    if (kProofHall.counter.contains(x, z, extra)) return true;
    return false;
}

inline bool inProofSliceKeepClear(double x, double z) {
    return kProofHall.hallKeepClear.contains(x, z) ||
           kProofHall.streetKeepClear.contains(x, z);
}

inline bool insideProofHallInterior(double x, double z, double margin = 0.0) {
    const AxisBox2D& b = kProofHall.interiorBounds;
    return x >= b.minX + margin && x <= b.maxX - margin &&
           z >= b.minZ + margin && z <= b.maxZ - margin;
}

}  // namespace re
