#pragma once
// Infinite procedural world.
//
// The world is a pure function of (world seed, X, Z):
//   * terrain colour comes from deterministic value-noise fBm
//   * props (trees, bamboo, rocks, buildings, the altar) come from per-chunk
//     seeded rules; only chunks inside the camera bubble exist in RAM
//   * spawn requests (enemies / primeval stones) are emitted when a chunk
//     enters the bubble and consumed by the game simulation
//
// The player starts in Gu Yue Village (authored subset, still generated through
// the same chunk pipeline). Outside it, the Qing Mao Mountain wilderness goes
// on forever in every direction.

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "core/math.hpp"
#include "core/theme.hpp"
#include "world/proof_slice.hpp"

namespace re {

constexpr int CHUNK_SIZE = 16;
constexpr int CHUNK_TILES = CHUNK_SIZE * CHUNK_SIZE;
constexpr int CHUNK_RADIUS = 4;  // 9x9 chunks around the streaming anchor

constexpr double SPAWN_X = -0.6;
constexpr double SPAWN_Z = 2.6;
constexpr double ALTAR_X = 15.5;
constexpr double ALTAR_Z = -7.0;
// The settlement is a walled rectangular compound (reference map), one gate in
// the middle of each side.
// Playable-scale re-scope: 300 x 225 m core (option B), tiers 8 m apart.
constexpr float VILLAGE_HALF_X = 150.0f;
constexpr float VILLAGE_HALF_Z = 112.5f;
constexpr float VILLAGE_TIER_EDGE = 37.5f;  // z of the tier boundaries inside the walls

// Worked crop plots: drawn on the ground and registered by the village
// simulation, so both read the same coordinates.
constexpr D2 kCropPlots[] = {{6.5, 60.0}, {10.5, 62.5}};  // lower terrace, south fields
constexpr int kCropPlotCount = static_cast<int>(sizeof(kCropPlots) / sizeof(kCropPlots[0]));

enum class TileType : uint8_t {
    DeepWater = 0,
    Water = 1,
    Shore = 2,
    Sand = 3,
    Grass = 4,
    Meadow = 5,
    DryGrass = 6,
    Rock = 7,
};

enum class PropKind : uint8_t {
    Broadleaf = 0,
    Conifer = 1,
    Bamboo = 2,
    Rock = 3,
    Lantern = 4,
    TrainingPost = 5,
    Hall = 6,
    House = 7,
    Tower = 8,
    Altar = 9,
    Ruin = 10,
    Stall = 11,
    Well = 12,
    Wall = 13,
    Gate = 14,
    ProofHall = 15,
};

struct TileInfo {
    Color color{};
    uint8_t type = 0;
    uint8_t variant = 0;
};

// Semantic role of an authored building, consumed by the village simulation.
enum class BuildingRole : uint8_t {
    None = 0,
    Pavilion,
    Academy,
    Shrine,
    Inn,
    Tavern,
    TeaHouse,
    MarketStall,
    Well,
    Altar,
    GuardPost,  // watchtower or village gate
    Home,
    Field,      // worked crop plot (a place, not a building)
    Granary,    // the village larder
};

struct Prop {
    PropKind kind = PropKind::Broadleaf;
    double x = 0.0;
    double z = 0.0;
    float yaw = 0.0f;
    float w = 1.0f;
    float d = 1.0f;
    float wallH = 1.0f;
    float roofH = 1.0f;
    float size = 1.0f;
    uint8_t style = 0;
    uint8_t role = 0;  // BuildingRole for authored village buildings, else None
    bool closed = false;  // runtime gate state (set by the village simulation)
    float baseY = 0.0f;   // ground height at (x,z), filled when the chunk loads
    uint32_t seed = 0;
};

// kind: 0 = primeval stone pickup, 1 = hound, 2 = rogue cultivator
struct SpawnRequest {
    uint64_t id = 0;
    double x = 0.0;
    double z = 0.0;
    uint8_t kind = 0;
    uint8_t variant = 0;
};

struct Chunk {
    int cx = 0;
    int cz = 0;
    double loadTime = 0.0;
    std::array<TileInfo, CHUNK_TILES> tiles{};
    std::vector<Prop> props;
};

struct ChunkCoord {
    int cx = 0;
    int cz = 0;
};

class World {
public:
    explicit World(uint32_t seed = 20261222U);

    void reset(uint32_t seed);
    // Canonical gate state: stored on World so collision never depends on chunk
    // residency; also synced onto loaded gate props for presentation.
    void setGatesClosed(bool closed);
    bool gatesClosed() const { return gatesClosed_; }
    // Loads chunks entering the anchor bubble (and emits spawn requests for
    // them), then evicts chunks that fell outside. `time` is world time in
    // seconds and drives the assemble-in age.
    void update(double anchorX, double anchorZ, double time);
    std::vector<SpawnRequest> takeSpawns();

    // Pure deterministic prop generation for a single chunk (authored + wild),
    // with no spawn side-effects and no chunk residency dependency.
    const std::vector<Prop>& propsForChunk(int cx, int cz) const;

    uint32_t seed() const { return seed_; }
    const std::unordered_map<uint64_t, Chunk>& chunks() const { return chunks_; }
    int loadedChunks() const { return static_cast<int>(chunks_.size()); }
    int propCount() const;

    // Terrain queries (pure functions of seed + coordinates).
    // Gameplay ground height in world units (meters): the village is a terrace
    // on the mountainside, climbing north and falling south, with grand
    // stairways through the gates. 0 is the village terrace.
    float groundHeight(double x, double z) const;
    float elevationAt(double x, double z) const;
    float moistureAt(double x, double z) const;
    TileInfo computeTile(int ix, int iz) const;
    bool isWalkable(double x, double z) const;

    static uint64_t chunkKey(int cx, int cz) {
        return (static_cast<uint64_t>(static_cast<uint32_t>(cx)) << 32) |
               static_cast<uint32_t>(cz);
    }
    static int floorDiv(int a, int b) {
        return a >= 0 ? a / b : -((-a + b - 1) / b);
    }
    static ChunkCoord chunkOf(double x, double z) {
        return {static_cast<int>(std::floor(x / CHUNK_SIZE)),
                static_cast<int>(std::floor(z / CHUNK_SIZE))};
    }

private:
    void loadChunk(int cx, int cz, double time);
    void emitVillageSpawns(int cx, int cz);
    void generateWildProps(int cx, int cz, std::vector<Prop>& props) const;
    void emitWildSpawns(int cx, int cz, const std::vector<Prop>& props);

    uint32_t seed_ = 20261222U;
    bool gatesClosed_ = false;
    std::unordered_map<uint64_t, Chunk> chunks_;
    mutable std::unordered_map<uint64_t, std::vector<Prop>> propCache_;
    std::vector<SpawnRequest> pendingSpawns_;
};

// --- Authored village -------------------------------------------------------
// Gu Yue Village props (deterministic, embedded in the chunk pipeline).
const std::vector<Prop>& villageProps();

// --- Shared collision (world + navigation + gameplay use the same truth) ----
bool propBlocks(const Prop& p, double x, double z, double extra);
bool propBlocks(const Prop& p, double x, double z, double extra, bool gateClosed);
bool blockedCircle(const World& world, double x, double z, double extra);

}  // namespace re
