#pragma once
// Deterministic RNG infrastructure. See GrandPlan pillar 4.
//
// Two layers:
//   1. SplitMix64 / mix64 — seed DERIVATION only. Never used for sim draws.
//   2. Xoshiro256++ — the simulation PRNG. Integer ops only; identical
//      sequences on every conforming platform.
//
// Stream architecture: every stochastic draw site derives its own seed from
// (worldSeed, systemId, streamTick), so draws do not depend on which other
// systems ran or in what order, and PRNG state never needs to be saved.

#include <cstdint>

namespace ins {

struct SplitMix64 {
    uint64_t state;
    uint64_t next() {
        uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
};

// Strong 64-bit mixer (SplitMix64 finalizer).
constexpr uint64_t mix64(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// Deterministic stream seed from (world seed, system id, stream tick).
// streamTick must uniquely identify the draw site AND its moment in time.
constexpr uint64_t deriveSeed(uint64_t worldSeed, uint64_t systemId, uint64_t streamTick) {
    uint64_t h = worldSeed;
    h ^= mix64(systemId + 0x9E3779B97F4A7C15ULL);
    h ^= mix64(streamTick + 0xBF58476D1CE4E5B9ULL);
    return mix64(h + 0x94D049BB133111EBULL);
}

// Simulation system ids. STABLE — changing these changes every result and
// invalidates the golden hash (HANDOVER.md).
enum SimSystem : uint64_t {
    SysGossip = 1,
    SysDayEvent = 2,  // reserved, unused in Phase 1
    SysGu = 3,        // reserved, Phase F3
    SysEncounter = 4, // reserved
    SysRumor = 5,     // Phase 2: inter-region rumor spread
    SysGuard = 6,     // Phase 2: guard shakedowns / expulsions
};

struct Xoshiro256pp {
    uint64_t s[4] = {0, 0, 0, 0};

    static constexpr uint64_t rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

    static Xoshiro256pp fromSeed(uint64_t seed) {
        Xoshiro256pp r{};
        SplitMix64 sm{seed};
        for (int i = 0; i < 4; ++i) r.s[i] = sm.next();
        return r;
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
    // Uniform per-mille in [0, 1000).
    uint32_t perMill() { return static_cast<uint32_t>(next() % 1000); }
};

} // namespace ins
