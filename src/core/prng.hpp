#pragma once
// Deterministic per-system PRNG infrastructure.
//
// Architecture (extracted from exploration, adapted to MANIM engine):
//   1. SplitMix64 / mix64 — seed DERIVATION only. Never used for sim draws.
//   2. Xoshiro256++ — the simulation PRNG. Integer ops only; identical
//      sequences on every conforming platform.
//
// Stream architecture: every stochastic draw site derives its own seed from
// (worldSeed, systemId, streamTick), so draws do not depend on which other
// systems ran or in what order, and PRNG state never needs to be saved.
//
// This is an ENGINE system. Gameplay logic uses it via deriveSeed() + system
// IDs; it never knows about villagers, enemies, or stones directly.

#include <cstdint>

namespace re {

// SplitMix64 — strong 64-bit mixer, used for seed derivation only.
struct SplitMix64 {
    uint64_t state;
    explicit SplitMix64(uint64_t s) : state(s) {}
    uint64_t next() {
        uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
};

// Strong 64-bit mixer (SplitMix64 finalizer). Pure function of input.
constexpr uint64_t mix64(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// Derive a per-system stream seed from (worldSeed, systemId, streamTick).
// streamTick must uniquely identify the draw site AND its moment in time.
// Result is stable: same inputs always yield the same stream seed.
constexpr uint64_t deriveSeed(uint64_t worldSeed, uint64_t systemId, uint64_t streamTick) {
    uint64_t h = worldSeed;
    h ^= mix64(systemId + 0x9E3779B97F4A7C15ULL);
    h ^= mix64(streamTick + 0xBF58476D1CE4E5B9ULL);
    return mix64(h + 0x94D049BB133111EBULL);
}

// Xoshiro256++ — the simulation PRNG. Integer ops only; no floating point
// in the draw path, so results are bit-identical across platforms.
struct Xoshiro256pp {
    uint64_t s[4] = {0, 0, 0, 0};

    static Xoshiro256pp fromSeed(uint64_t seed) {
        Xoshiro256pp r{};
        SplitMix64 sm{seed};
        for (int i = 0; i < 4; ++i) r.s[i] = sm.next();
        return r;
    }

    static constexpr uint64_t rotl(uint64_t x, int k) {
        return (x << k) | (x >> (64 - k));
    }

    uint64_t next() {
        const uint64_t result = rotl(s[0] + s[3], 23) + s[0];
        const uint64_t t = s[1] << 17;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl(s[3], 45);
        return result;
    }

    // Uniform in [0, n). Modulo bias is negligible and fully deterministic.
    uint32_t below(uint32_t n) { return static_cast<uint32_t>(next() % n); }
    // Uniform float in [0, 1). Mantissa-only extraction keeps it deterministic.
    float unit() { return static_cast<float>((next() & 0x00FFFFFFULL)) / 16777216.0f; }
};

// Stable system IDs for stream derivation. Changing these changes every
// stochastic result — treat as ABI for the simulation layer.
enum SimSystem : uint64_t {
    SysTerrain = 1,   // tile colour / biome
    SysProps = 2,     // trees, rocks, bamboo, ruins per chunk
    SysEnemy = 3,     // wild enemy spawn type & placement
    SysPickup = 4,    // primeval stone node placement
    SysVillager = 5,  // villager wander, idle, schedule
    SysParticle = 6,  // particle velocity / size jitter
    SysWeather = 7,   // reserved: ambient effects
    SysProjectile = 8,// guided projectiles and missile trails
    SysCombat = 9,    // reserved: damage variance, proc chances
};

}  // namespace re