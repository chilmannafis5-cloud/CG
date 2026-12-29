#include "world/world.hpp"

#include <algorithm>
#include <cmath>

#include "core/prng.hpp"

namespace re {
namespace {

Prop makeProp(PropKind kind, double x, double z, uint32_t seed = 0) {
    Prop p;
    p.kind = kind;
    p.x = x;
    p.z = z;
    p.seed = seed;
    return p;
}

Prop makeBuilding(PropKind kind, double x, double z, float w, float d, float wallH, float roofH,
                  uint8_t style, uint32_t seed) {
    Prop p = makeProp(kind, x, z, seed);
    p.w = w;
    p.d = d;
    p.wallH = wallH;
    p.roofH = roofH;
    p.style = style;
    p.size = 1.0f;
    return p;
}

}  // namespace

// The authored start area: Gu Yue Village on Qing Mao Mountain. These props are
// still injected through the chunk pipeline so the rest of the world remains
// purely procedural.
const std::vector<Prop>& villageProps() {
    static const std::vector<Prop> props = [] {
        std::vector<Prop> v;
        auto building = [&v](PropKind k, double x, double z, float w, float d, float wallH,
                             float roofH, uint8_t style, uint32_t seed) {
            v.push_back(makeBuilding(k, x, z, w, d, wallH, roofH, style, seed));
        };
        auto fixture = [&v](PropKind k, double x, double z, uint32_t seed) {
            v.push_back(makeProp(k, x, z, seed));
        };

        // =====================================================================
        // Gu Yue Village - the canon settlement from the opening arc:
        //   * the clan pavilion at the center of authority (ch. 1, 4)
        //   * an academy and its hostel (ch. 4, 57)
        //   * bamboo houses "in great numbers" (ch. 17)
        //   * three taverns and an inn (ch. 12, 13, 57)
        //   * the Spirit Gu Altar that anchors the opening loop
        // Laid out as a lived-in mountain village rather than a level.
        // =====================================================================

        // --- Spirit Gu Altar (east; the offering site) -----------------------
        {
            Prop p = makeProp(PropKind::Altar, ALTAR_X, ALTAR_Z, 0xA17A2);
            p.size = 1.0f;
            v.push_back(p);
        }

        // --- clan pavilion quarter (Upper terrace, authority center) --------
        building(PropKind::Hall, -14.5, -62.0, 9.0f, 7.0f, 3.5f, 3.1f, 1, 101);
        building(PropKind::Hall, -9.5, -5.5, 7.4f, 5.0f, 2.65f, 2.35f, 1, 102);   // academy (Mid)
        building(PropKind::Hall, -32.0, -66.0, 3.8f, 3.2f, 1.9f, 1.5f, 2, 103);   // ancestor shrine
        building(PropKind::Tower, -4.2, -11.8, 2.6f, 2.6f, 6.0f, 1.6f, 3, 104);   // watchtower
        building(PropKind::House, -16.5, -3.0, 4.4f, 3.6f, 2.05f, 1.55f, 0, 105); // academy hostel

        // --- market square quarter (west; stalls around a well) --------------
        building(PropKind::House, -10.6, 6.6, 4.2f, 3.6f, 2.10f, 1.55f, 2, 106); // tea house
        building(PropKind::House, -23.5, 7.0, 5.0f, 4.0f, 2.20f, 1.75f, 3, 107); // tavern: green bamboo wine
        building(PropKind::House, -18.5, 18.8, 4.8f, 3.9f, 2.15f, 1.65f, 0, 108);
        building(PropKind::House, -8.5, 19.5, 4.4f, 3.6f, 2.05f, 1.55f, 2, 109);
        fixture(PropKind::Well, -16.0, 11.8, 600);

        const double stalls[][2] = {
            {-20.2, 10.0}, {-19.4, 14.6}, {-15.2, 16.2}, {-11.8, 14.2}, {-12.2, 10.2}, {-16.6, 8.6},
        };
        for (int i = 0; i < 6; ++i) fixture(PropKind::Stall, stalls[i][0], stalls[i][1], 610u + static_cast<uint32_t>(i));

        // --- inn + southern residential rows --------------------------------
        building(PropKind::Hall, 19.0, 9.5, 6.0f, 4.6f, 2.4f, 1.9f, 0, 110);  // inn
        building(PropKind::House, 9.6, 7.8, 5.0f, 4.0f, 2.15f, 1.70f, 0, 111);
        building(PropKind::House, 2.5, 15.5, 4.8f, 3.8f, 2.10f, 1.60f, 2, 112);
        building(PropKind::House, 12.8, 16.8, 4.6f, 3.7f, 2.10f, 1.60f, 3, 113); // tavern
        building(PropKind::House, -3.0, 22.0, 5.0f, 4.0f, 2.20f, 1.70f, 2, 114);
        building(PropKind::Tower, 14.5, 13.0, 2.4f, 2.4f, 5.2f, 1.4f, 3, 115);

        // --- eastern / northern housing ring --------------------------------
        building(PropKind::House, 8.6, -10.6, 4.6f, 3.8f, 2.10f, 1.65f, 0, 116);
        building(PropKind::House, 14.5, 4.0, 4.4f, 3.6f, 2.05f, 1.55f, 2, 117);
        building(PropKind::House, 18.5, -1.0, 4.2f, 3.4f, 2.00f, 1.50f, 0, 118);
        building(PropKind::House, 9.0, -16.5, 4.8f, 3.8f, 2.10f, 1.60f, 2, 119);
        building(PropKind::House, -2.5, -18.0, 4.4f, 3.6f, 2.05f, 1.55f, 0, 120);
        building(PropKind::House, -18.0, -19.0, 5.4f, 4.4f, 2.25f, 1.75f, 3, 121);
        building(PropKind::House, 20.5, -14.5, 4.6f, 3.8f, 2.10f, 1.65f, 0, 122);
        building(PropKind::House, 24.0, 5.5, 4.6f, 3.8f, 2.10f, 1.60f, 2, 123);
        building(PropKind::House, -25.0, -1.5, 4.4f, 3.6f, 2.05f, 1.55f, 0, 124);
        building(PropKind::House, -6.0, -22.5, 5.0f, 4.0f, 2.15f, 1.65f, 2, 125);

        // --- lanterns along the streets, plaza and altar approach -----------
        const double lanterns[][2] = {
            {-4.8, -2.0}, {4.8, -2.0}, {-4.8, 5.0}, {4.8, 5.0},
            {13.5, -5.2}, {17.6, -8.8},
            {-6.5, 5.5}, {-11.0, 8.4}, {-21.0, 8.6}, {-21.2, 15.6}, {-10.8, 16.8},
            {-5.0, -6.0}, {-12.0, -9.5}, {-19.0, -9.8},
            {8.0, 3.0}, {15.0, 1.0}, {17.5, 8.0}, {1.0, 12.0},
        };
        for (int i = 0; i < 18; ++i) {
            Prop p = makeProp(PropKind::Lantern, lanterns[i][0], lanterns[i][1], 200u + static_cast<uint32_t>(i));
            p.size = 1.0f;
            v.push_back(p);
        }

        // --- practice posts along the training field ------------------------
        const double posts[][2] = {
            {-3.2, -0.9}, {-1.6, -0.9}, {0.0, -0.9}, {1.6, -0.9}, {3.2, -0.9},
            {3.8, 0.9}, {3.8, 3.0}, {-3.6, 1.2}, {-3.6, 3.3}, {0.2, 4.1}, {-1.8, 4.1},
        };
        for (int i = 0; i < 11; ++i) {
            Prop p = makeProp(PropKind::TrainingPost, posts[i][0], posts[i][1], 300u + static_cast<uint32_t>(i));
            p.size = 1.0f;
            v.push_back(p);
        }

        // --- district build-out: Upper (clan), Lower (market & dorms) --------
        // Every added building takes an existing simulation role (home, guard
        // post, stall, tavern) so nothing is decorative-only.
        struct DistrictBuilding {
            PropKind kind;
            BuildingRole role;
            double x, z;
            float w, d, wallH, roofH;
            uint8_t style;
        };
        const DistrictBuilding districts[] = {
            // Upper terrace: clan retainers and a watch post near the north gate.
            {PropKind::House, BuildingRole::Home, -30.0, -52.0, 5.0f, 4.0f, 2.15f, 1.65f, 2},
            {PropKind::House, BuildingRole::Home, -8.0, -48.0, 4.6f, 3.8f, 2.10f, 1.60f, 0},
            {PropKind::House, BuildingRole::Home, 12.0, -55.0, 5.2f, 4.2f, 2.20f, 1.70f, 2},
            {PropKind::House, BuildingRole::Home, 28.0, -46.0, 4.4f, 3.6f, 2.05f, 1.55f, 0},
            {PropKind::Tower, BuildingRole::GuardPost, -12.0, -90.0, 2.4f, 2.4f, 5.2f, 1.4f, 3},
            // Lower terrace: market row, dorms and a tavern.
            {PropKind::House, BuildingRole::Home, -40.0, 50.0, 5.0f, 4.0f, 2.15f, 1.65f, 0},
            {PropKind::House, BuildingRole::Home, -25.0, 72.0, 4.6f, 3.8f, 2.10f, 1.60f, 2},
            {PropKind::House, BuildingRole::Home, -5.0, 78.0, 5.0f, 4.0f, 2.15f, 1.65f, 0},
            {PropKind::House, BuildingRole::Home, 15.0, 74.0, 4.4f, 3.6f, 2.05f, 1.55f, 2},
            {PropKind::House, BuildingRole::Home, 35.0, 62.0, 5.0f, 4.0f, 2.15f, 1.65f, 0},
            {PropKind::House, BuildingRole::Home, 45.0, 45.0, 4.4f, 3.6f, 2.05f, 1.55f, 2},
            {PropKind::Stall, BuildingRole::MarketStall, -32.0, 52.0, 1.0f, 1.0f, 1.0f, 1.0f, 0},
            {PropKind::Stall, BuildingRole::MarketStall, -22.0, 56.0, 1.0f, 1.0f, 1.0f, 1.0f, 0},
            {PropKind::Stall, BuildingRole::MarketStall, -12.0, 52.0, 1.0f, 1.0f, 1.0f, 1.0f, 0},
            {PropKind::Stall, BuildingRole::MarketStall, 22.0, 56.0, 1.0f, 1.0f, 1.0f, 1.0f, 0},
            {PropKind::ProofHall, BuildingRole::Tavern, kProofHall.center.x, kProofHall.center.z,
             static_cast<float>(kProofHall.outerW), static_cast<float>(kProofHall.outerD),
             kProofHall.ceilingH, kProofHall.ridgeH - kProofHall.ceilingH, 3},
        };
        constexpr int kDistrictCount = static_cast<int>(sizeof(districts) / sizeof(districts[0]));
        for (int i = 0; i < kDistrictCount; ++i) {
            const DistrictBuilding& db = districts[i];
            Prop p = makeBuilding(db.kind, db.x, db.z, db.w, db.d, db.wallH, db.roofH, db.style,
                                  700u + static_cast<uint32_t>(i));
            p.role = static_cast<uint8_t>(db.role);
            v.push_back(p);
        }

        // --- greenery: bamboo groves and mountain trees between buildings ---
        struct TreeDef {
            double x;
            double z;
            PropKind kind;
            float size;
        };
        const TreeDef trees[] = {
            {-14.5, -1.0, PropKind::Conifer, 1.25f}, {-14.0, -9.8, PropKind::Broadleaf, 1.20f},
            {-12.0, 7.2, PropKind::Conifer, 1.10f},   {-7.5, 13.0, PropKind::Broadleaf, 1.18f},
            {-2.0, 12.4, PropKind::Bamboo, 1.10f},    {4.8, 12.0, PropKind::Broadleaf, 1.22f},
            {13.8, 11.5, PropKind::Conifer, 1.15f},   {18.0, 9.2, PropKind::Broadleaf, 1.20f},
            {21.0, 3.0, PropKind::Bamboo, 1.05f},     {22.0, -3.8, PropKind::Broadleaf, 1.18f},
            {19.6, -12.2, PropKind::Conifer, 1.20f},  {12.5, -14.8, PropKind::Broadleaf, 1.24f},
            {5.5, -14.8, PropKind::Conifer, 1.10f},   {-1.2, -15.8, PropKind::Broadleaf, 1.20f},
            {-9.6, -13.8, PropKind::Conifer, 1.16f},  {-14.8, 4.0, PropKind::Bamboo, 1.02f},
            {17.8, -1.2, PropKind::Bamboo, 1.00f},
            {-24.0, 12.5, PropKind::Bamboo, 1.08f},   {-24.5, 16.5, PropKind::Conifer, 1.12f},
            {-7.0, 9.0, PropKind::Bamboo, 1.05f},     {-4.5, 16.5, PropKind::Broadleaf, 1.16f},
            {6.5, 18.5, PropKind::Conifer, 1.10f},    {16.0, 20.0, PropKind::Bamboo, 1.02f},
            {22.5, 14.0, PropKind::Broadleaf, 1.18f}, {25.0, -6.0, PropKind::Conifer, 1.15f},
            {-24.0, -13.0, PropKind::Bamboo, 1.06f},  {-20.0, -22.0, PropKind::Conifer, 1.12f},
            {3.0, -20.5, PropKind::Bamboo, 1.08f},    {15.5, -20.0, PropKind::Conifer, 1.12f},
            {-11.5, 21.5, PropKind::Broadleaf, 1.14f}, {9.5, 21.0, PropKind::Broadleaf, 1.16f},
        };
        for (int i = 0; i < 31; ++i) {
            Prop p = makeProp(trees[i].kind, trees[i].x, trees[i].z, 400u + static_cast<uint32_t>(i));
            p.size = trees[i].size;
            v.push_back(p);
        }

        // --- boulders --------------------------------------------------------
        const double rocks[][2] = {
            {-13.2, 1.8}, {6.0, 9.8}, {18.2, 6.0}, {-6.8, -14.5}, {13.8, 14.0}, {2.8, -13.6},
            {-21.5, 2.5}, {21.0, -9.0}, {-3.5, 19.0},
        };
        for (int i = 0; i < 9; ++i) {
            Prop p = makeProp(PropKind::Rock, rocks[i][0], rocks[i][1], 500u + static_cast<uint32_t>(i));
            p.size = 0.85f + 0.12f * static_cast<float>(i % 3);
            v.push_back(p);
        }

        // --- outer wall: a rectangle with four gates -------------------------
        // Canon: the village has four doors and outer walls, with defensive
        // towers standing higher than the walls (ch. 149). The reference map
        // shows a walled compound with fields inside, so the walls are straight
        // with one gate in the middle of each side.
        {
            constexpr double kHX = static_cast<double>(VILLAGE_HALF_X);
            constexpr double kHZ = static_cast<double>(VILLAGE_HALF_Z);
            constexpr double kSegLen = 3.0;
            constexpr double kGateHalf = 4.2;  // half-width of each gate opening
            uint32_t segSeed = 900u;

            auto addWall = [&](double x0, double z0, double x1, double z1) {
                const double dx = x1 - x0;
                const double dz = z1 - z0;
                const double len = std::sqrt(dx * dx + dz * dz);
                if (len < 0.5) return;
                const int n = std::max(1, static_cast<int>(std::lround(len / kSegLen)));
                const double yaw = std::atan2(dz, dx);
                for (int i = 0; i < n; ++i) {
                    const double t0 = (static_cast<double>(i) + 0.5) / static_cast<double>(n);
                    Prop p = makeProp(PropKind::Wall, x0 + dx * t0, z0 + dz * t0, segSeed++);
                    p.yaw = static_cast<float>(yaw);
                    p.w = static_cast<float>(len / static_cast<double>(n) * 1.06);
                    p.d = 0.55f;
                    p.wallH = 1.70f;
                    v.push_back(p);
                }
            };
            // Each side is split around its central gate.
            addWall(-kHX, -kHZ, -kGateHalf, -kHZ);  // north
            addWall(kGateHalf, -kHZ, kHX, -kHZ);
            addWall(-kHX, kHZ, -kGateHalf, kHZ);    // south
            addWall(kGateHalf, kHZ, kHX, kHZ);
            addWall(-kHX, -kHZ, -kHX, -kGateHalf);  // west
            addWall(-kHX, kGateHalf, -kHX, kHZ);
            addWall(kHX, -kHZ, kHX, -kGateHalf);    // east
            addWall(kHX, kGateHalf, kHX, kHZ);

            // Corner posts anchor the compound.
            const D2 corners[4] = {{-kHX, -kHZ}, {kHX, -kHZ}, {kHX, kHZ}, {-kHX, kHZ}};
            for (int i = 0; i < 4; ++i) {
                Prop p = makeProp(PropKind::Wall, corners[i].x, corners[i].z,
                                  980u + static_cast<uint32_t>(i));
                p.yaw = 0.0f;
                p.w = 2.4f;
                p.d = 2.4f;
                p.wallH = 2.05f;
                v.push_back(p);
            }

            // Four gates at the side midpoints.
            const D2 gatePos[4] = {{0.0, -kHZ}, {0.0, kHZ}, {-kHX, 0.0}, {kHX, 0.0}};
            const float gateYaw[4] = {0.0f, 0.0f, static_cast<float>(PI * 0.5),
                                      static_cast<float>(PI * 0.5)};
            for (int g = 0; g < 4; ++g) {
                Prop p = makeProp(PropKind::Gate, gatePos[g].x, gatePos[g].z,
                                  950u + static_cast<uint32_t>(g));
                p.yaw = gateYaw[g];
                p.w = static_cast<float>(kGateHalf * 2.0);
                p.wallH = 2.55f;
                v.push_back(p);
            }
        }

        // Semantic roles for the village simulation. The seed is each authored
        // building's identity, so this is the single place roles are decided.
        for (Prop& p : v) {
            if (p.role != 0) continue;  // explicit roles win
            switch (p.seed) {
                case 101: p.role = static_cast<uint8_t>(BuildingRole::Pavilion); break;
                case 102: p.role = static_cast<uint8_t>(BuildingRole::Academy); break;
                case 103: p.role = static_cast<uint8_t>(BuildingRole::Shrine); break;
                case 104:
                case 115: p.role = static_cast<uint8_t>(BuildingRole::GuardPost); break;
                case 106: p.role = static_cast<uint8_t>(BuildingRole::TeaHouse); break;
                case 107:
                case 113: p.role = static_cast<uint8_t>(BuildingRole::Tavern); break;
                case 110: p.role = static_cast<uint8_t>(BuildingRole::Inn); break;
                case 108: p.role = static_cast<uint8_t>(BuildingRole::Granary); break;
                default:
                    if (p.kind == PropKind::House) p.role = static_cast<uint8_t>(BuildingRole::Home);
                    else if (p.kind == PropKind::Stall) p.role = static_cast<uint8_t>(BuildingRole::MarketStall);
                    else if (p.kind == PropKind::Well) p.role = static_cast<uint8_t>(BuildingRole::Well);
                    else if (p.kind == PropKind::Altar) p.role = static_cast<uint8_t>(BuildingRole::Altar);
                    else if (p.kind == PropKind::Gate) p.role = static_cast<uint8_t>(BuildingRole::GuardPost);
                    break;
            }
        }
        return v;
    }();
    return props;
}

namespace {

struct VillageStone {
    uint64_t id;
    double x;
    double z;
};
const VillageStone kVillageStones[] = {
    {1, 5.4, 4.1},
    {2, -6.6, 9.8},
    {3, 9.4, -2.9},
    {4, 17.6, -9.6},
};

bool nearAnyProp(const std::vector<Prop>& props, double x, double z, double radius) {
    for (const Prop& p : props) {
        const double dx = p.x - x;
        const double dz = p.z - z;
        if (dx * dx + dz * dz < radius * radius) return true;
    }
    return false;
}

}  // namespace

World::World(uint32_t seed) { reset(seed); }

void World::reset(uint32_t seed) {
    seed_ = seed == 0 ? 20261222U : seed;
    gatesClosed_ = false;
    chunks_.clear();
    propCache_.clear();
    pendingSpawns_.clear();
}

void World::setGatesClosed(bool closed) {
    gatesClosed_ = closed;
    for (auto& entry : chunks_) {
        for (Prop& p : entry.second.props) {
            if (p.kind == PropKind::Gate) p.closed = closed;
        }
    }
}

int World::propCount() const {
    int n = 0;
    for (const auto& kv : chunks_) n += static_cast<int>(kv.second.props.size());
    return n;
}

float World::groundHeight(double x, double z) const {
    // The village sits on a terrace of the mountain: the ground climbs to the
    // north and falls away to the south, with the wall lines as terrace edges.
    // Grand stairways (through the north and south gates) are the only slope.
    constexpr double kEdge = static_cast<double>(VILLAGE_TIER_EDGE);
    constexpr double kRamp = 7.0;
    constexpr double kStairHalfW = 7.0;
    constexpr float kStep = 8.0f;

    // Terraces belong to the settlement; they fade out east and west.
    const float core = 1.0f - smoothstep(VILLAGE_HALF_X + 4.0f, VILLAGE_HALF_X + 30.0f,
                                        static_cast<float>(std::fabs(x)));
    if (core <= 0.001f) return 0.0f;

    const bool onStair = std::fabs(x) <= kStairHalfW;
    const double n0 = -kEdge - kRamp;  // top of the north stairway
    const double n1 = -kEdge + kRamp;  // foot of it
    if (z <= n0) return kStep * core;
    if (z < n1) {
        if (!onStair) return (z < -kEdge ? kStep : 0.0f) * core;
        const float t = clamp01(static_cast<float>((n1 - z) / (2.0 * kRamp)));
        return kStep * t * core;
    }
    const double s0 = kEdge - kRamp;
    const double s1 = kEdge + kRamp;
    if (z >= s1) return -kStep * core;
    if (z > s0) {
        if (!onStair) return (z > kEdge ? -kStep : 0.0f) * core;
        const float t = clamp01(static_cast<float>((z - s0) / (2.0 * kRamp)));
        return -kStep * t * core;
    }
    return 0.0f;
}

float World::elevationAt(double x, double z) const {
    const float fx = static_cast<float>(x);
    const float fz = static_cast<float>(z);
    const float base = fbm2(fx * 0.028f, fz * 0.028f, 4, seed_);
    const float detail = fbm2(fx * 0.11f + 51.0f, fz * 0.11f - 23.0f, 2, seed_ + 99U);
    float e = 0.335f + 0.64f * base + (detail - 0.5f) * 0.10f;

    // Flatten the plateau under the walled compound: fully level inside the
    // walls, blending back into the mountain terrain just beyond them.
    const float dx = std::max(0.0f, static_cast<float>(std::fabs(x)) - VILLAGE_HALF_X);
    const float dz = std::max(0.0f, static_cast<float>(std::fabs(z)) - VILLAGE_HALF_Z);
    const float d = std::sqrt(dx * dx + dz * dz);
    const float village = 1.0f - smoothstep(4.0f, 18.0f, d);
    e = lerpf(e, 0.68f, village);
    return clampf(e, 0.0f, 1.0f);
}

float World::moistureAt(double x, double z) const {
    const float fx = static_cast<float>(x);
    const float fz = static_cast<float>(z);
    return fbm2(fx * 0.041f + 311.0f, fz * 0.041f - 177.0f, 3, seed_ ^ 0x00A5C3U);
}

TileInfo World::computeTile(int ix, int iz) const {
    const double x = static_cast<double>(ix) + 0.5;
    const double z = static_cast<double>(iz) + 0.5;
    const float e = elevationAt(x, z);
    const float m = moistureAt(x, z);
    const uint32_t h = hash2i(ix, iz, seed_ ^ 0x51A7U);
    const float jitter = (unitFloat(h) - 0.5f) * 0.085f;

    TileInfo info{};
    info.variant = static_cast<uint8_t>(h & 0xFFU);
    Color base{};
    if (e < 0.315f) {
        info.type = static_cast<uint8_t>(TileType::DeepWater);
        base = pal::WaterDeep;
    } else if (e < 0.395f) {
        info.type = static_cast<uint8_t>(TileType::Water);
        base = mixColor(pal::WaterMid, pal::WaterDeep, clamp01((e - 0.315f) / 0.08f));
    } else if (e < 0.435f) {
        info.type = static_cast<uint8_t>(TileType::Shore);
        base = mixColor(pal::WaterLight, rgba(146, 138, 112, 255), clamp01((e - 0.395f) / 0.04f));
    } else if (e < 0.47f) {
        info.type = static_cast<uint8_t>(TileType::Sand);
        base = rgba(148, 136, 110, 255);
    } else if (e > 0.80f) {
        info.type = static_cast<uint8_t>(TileType::Rock);
        base = mixColor(pal::StoneDark, pal::Stone, clamp01((e - 0.80f) / 0.16f));
    } else if (m < 0.40f) {
        info.type = static_cast<uint8_t>(TileType::DryGrass);
        base = rgba(116, 112, 82, 255);
    } else if (m > 0.59f) {
        info.type = static_cast<uint8_t>(TileType::Meadow);
        base = rgba(92, 112, 82, 255);
    } else {
        info.type = static_cast<uint8_t>(TileType::Grass);
        base = rgba(82, 99, 74, 255);
    }
    info.color = shade(base, 1.0f + jitter);
    return info;
}

bool World::isWalkable(double x, double z) const {
    return elevationAt(x, z) >= 0.435f;
}

void World::update(double anchorX, double anchorZ, double time) {
    const ChunkCoord center = chunkOf(anchorX, anchorZ);
    for (int dz = -CHUNK_RADIUS; dz <= CHUNK_RADIUS; ++dz) {
        for (int dx = -CHUNK_RADIUS; dx <= CHUNK_RADIUS; ++dx) {
            const int cx = center.cx + dx;
            const int cz = center.cz + dz;
            const uint64_t key = chunkKey(cx, cz);
            if (chunks_.find(key) == chunks_.end()) {
                loadChunk(cx, cz, time);
            }
        }
    }
    // One chunk of hysteresis keeps movement along a boundary from thrashing.
    for (auto it = chunks_.begin(); it != chunks_.end();) {
        const int dx = std::abs(it->second.cx - center.cx);
        const int dz = std::abs(it->second.cz - center.cz);
        if (dx > CHUNK_RADIUS + 1 || dz > CHUNK_RADIUS + 1) {
            it = chunks_.erase(it);
        } else {
            ++it;
        }
    }
}

std::vector<SpawnRequest> World::takeSpawns() {
    std::vector<SpawnRequest> out;
    out.swap(pendingSpawns_);
    return out;
}

const std::vector<Prop>& World::propsForChunk(int cx, int cz) const {
    const uint64_t key = chunkKey(cx, cz);
    auto it = propCache_.find(key);
    if (it != propCache_.end()) return it->second;

    std::vector<Prop> props;
    for (const Prop& p : villageProps()) {
        const ChunkCoord pc = chunkOf(p.x, p.z);
        if (pc.cx == cx && pc.cz == cz) props.push_back(p);
    }
    generateWildProps(cx, cz, props);
    for (Prop& p : props) p.baseY = groundHeight(p.x, p.z);
    return propCache_.emplace(key, std::move(props)).first->second;
}

void World::loadChunk(int cx, int cz, double time) {
    Chunk chunk;
    chunk.cx = cx;
    chunk.cz = cz;
    chunk.loadTime = time;

    const int baseX = cx * CHUNK_SIZE;
    const int baseZ = cz * CHUNK_SIZE;
    for (int lz = 0; lz < CHUNK_SIZE; ++lz) {
        for (int lx = 0; lx < CHUNK_SIZE; ++lx) {
            chunk.tiles[static_cast<size_t>(lz * CHUNK_SIZE + lx)] = computeTile(baseX + lx, baseZ + lz);
        }
    }

    chunk.props = propsForChunk(cx, cz);
    for (Prop& p : chunk.props) {
        if (p.kind == PropKind::Gate) p.closed = gatesClosed_;
    }
    emitVillageSpawns(cx, cz);
    emitWildSpawns(cx, cz, chunk.props);

    chunks_.emplace(chunkKey(cx, cz), std::move(chunk));
}

void World::emitVillageSpawns(int cx, int cz) {
    for (const VillageStone& s : kVillageStones) {
        const ChunkCoord c = chunkOf(s.x, s.z);
        if (c.cx == cx && c.cz == cz) {
            SpawnRequest r;
            r.id = s.id;
            r.x = s.x;
            r.z = s.z;
            r.kind = 0;
            pendingSpawns_.push_back(r);
        }
    }
}

void World::generateWildProps(int cx, int cz, std::vector<Prop>& props) const {
    const double originX = static_cast<double>(cx * CHUNK_SIZE);
    const double originZ = static_cast<double>(cz * CHUNK_SIZE);

    const uint64_t ck = chunkKey(cx, cz);
    Xoshiro256pp propRng = Xoshiro256pp::fromSeed(deriveSeed(seed_, SysProps, ck));
    const float centerX = static_cast<float>((cx + 0.5) * CHUNK_SIZE);
    const float centerZ = static_cast<float>((cz + 0.5) * CHUNK_SIZE);
    const float centerDist = std::sqrt(centerX * centerX + centerZ * centerZ);

    auto insideVillage = [](double x, double z, double radius) {
        return x * x + z * z < radius * radius;
    };

    // Occasional ruined pavilion in the deep wilderness (SysProps).
    if (centerDist > 46.0f && propRng.unit() < 0.085f) {
        const double rx = originX + CHUNK_SIZE * 0.5 + (propRng.unit() - 0.5f) * 5.0;
        const double rz = originZ + CHUNK_SIZE * 0.5 + (propRng.unit() - 0.5f) * 5.0;
        if (elevationAt(rx, rz) > 0.50f && !inProofSliceKeepClear(rx, rz)) {
            Prop ruin = makeBuilding(PropKind::Ruin, rx, rz, 4.4f, 3.4f, 1.35f, 1.15f, 4,
                                     static_cast<uint32_t>(propRng.next()));
            ruin.yaw = (propRng.next() & 1U) ? 0.0f : (PI * 0.5f);
            props.push_back(ruin);
        }
    }

    // Trees and bamboo (SysProps).
    for (int i = 0; i < 26; ++i) {
        const double x = originX + static_cast<double>(propRng.unit()) * CHUNK_SIZE;
        const double z = originZ + static_cast<double>(propRng.unit()) * CHUNK_SIZE;
        const float forest = fbm2(static_cast<float>(x) * 0.046f + 13.7f,
                                  static_cast<float>(z) * 0.046f - 8.1f, 3, seed_ ^ 0x1F3U);
        const float accept = propRng.unit();
        const float roll = propRng.unit();
        if (insideVillage(x, z, 25.5)) continue;
        if (inProofSliceKeepClear(x, z)) continue;
        const float e = elevationAt(x, z);
        if (e < 0.455f) continue;
        if (accept > 0.10f + forest * 0.52f) continue;
        if (nearAnyProp(props, x, z, 1.15)) continue;

        const float moisture = moistureAt(x, z);
        PropKind kind = PropKind::Broadleaf;
        if (e > 0.78f && roll < 0.55f) {
            Prop p = makeProp(PropKind::Rock, x, z, static_cast<uint32_t>(propRng.next()));
            p.size = 0.55f + propRng.unit() * 0.55f;
            props.push_back(p);
            continue;
        } else if (forest > 0.53f && moisture > 0.50f && roll < 0.34f) {
            kind = PropKind::Bamboo;
        } else if (forest > 0.58f && roll < 0.40f) {
            kind = PropKind::Conifer;
        }
        Prop p = makeProp(kind, x, z, static_cast<uint32_t>(propRng.next()));
        p.size = (kind == PropKind::Bamboo) ? (0.86f + propRng.unit() * 0.34f)
                                            : (0.86f + propRng.unit() * 0.56f);
        props.push_back(p);
    }

    // Scattered boulders (SysProps).
    for (int i = 0; i < 5; ++i) {
        const double x = originX + static_cast<double>(propRng.unit()) * CHUNK_SIZE;
        const double z = originZ + static_cast<double>(propRng.unit()) * CHUNK_SIZE;
        const float roll = propRng.unit();
        if (insideVillage(x, z, 25.5)) continue;
        if (inProofSliceKeepClear(x, z)) continue;
        if (elevationAt(x, z) < 0.46f) continue;
        if (roll > 0.24f) continue;
        if (nearAnyProp(props, x, z, 1.4)) continue;
        Prop p = makeProp(PropKind::Rock, x, z, static_cast<uint32_t>(propRng.next()));
        p.size = 0.48f + propRng.unit() * 0.62f;
        props.push_back(p);
    }
}

void World::emitWildSpawns(int cx, int cz, const std::vector<Prop>& props) {
    const double originX = static_cast<double>(cx * CHUNK_SIZE);
    const double originZ = static_cast<double>(cz * CHUNK_SIZE);
    const uint64_t ck = chunkKey(cx, cz);
    Xoshiro256pp enemyRng = Xoshiro256pp::fromSeed(deriveSeed(seed_, SysEnemy, ck));
    Xoshiro256pp pickupRng = Xoshiro256pp::fromSeed(deriveSeed(seed_, SysPickup, ck));

    auto insideVillage = [](double x, double z, double radius) {
        return x * x + z * z < radius * radius;
    };

    // Pocket helper: find a clear land spot inside the chunk.
    auto findSpot = [&](double minDistFromOrigin, double propClearance, double& outX,
                        double& outZ, Xoshiro256pp& rng) -> bool {
        for (int attempt = 0; attempt < 18; ++attempt) {
            const double x =
                originX + 1.6 + static_cast<double>(rng.unit()) * (CHUNK_SIZE - 3.2);
            const double z =
                originZ + 1.6 + static_cast<double>(rng.unit()) * (CHUNK_SIZE - 3.2);
            if (insideVillage(x, z, minDistFromOrigin)) continue;
            if (inProofSliceKeepClear(x, z)) continue;
            if (elevationAt(x, z) < 0.455f) continue;
            if (nearAnyProp(props, x, z, propClearance)) continue;
            outX = x;
            outZ = z;
            return true;
        }
        return false;
    };

    // Wild enemies (hounds and rogue cultivators) — SysEnemy stream.
    const float enemyRoll = enemyRng.unit();
    const int enemyCount = enemyRoll < 0.16f ? 2 : (enemyRoll < 0.60f ? 1 : 0);
    for (int i = 0; i < enemyCount; ++i) {
        double ex = 0.0, ez = 0.0;
        if (!findSpot(28.0, 1.5, ex, ez, enemyRng)) continue;
        SpawnRequest r;
        r.id = mix64(ck, 0xE000ULL + static_cast<uint64_t>(i));
        r.x = ex;
        r.z = ez;
        r.kind = (enemyRng.unit() < 0.62f) ? 1 : 2;  // hound or rogue cultivator
        r.variant = r.kind;
        pendingSpawns_.push_back(r);
    }

    // Primeval stone node (the wild counterpart of the four village stones) — SysPickup stream.
    if (pickupRng.unit() < 0.62f) {
        double sx = 0.0, sz = 0.0;
        if (findSpot(26.0, 1.3, sx, sz, pickupRng)) {
            SpawnRequest r;
            r.id = mix64(ck, 0xA11CEULL);
            r.x = sx;
            r.z = sz;
            r.kind = 0;
            pendingSpawns_.push_back(r);
        }
    }
}

// ---------------------------------------------------------------------------
// Shared collision: terrain + every prop in the surrounding chunks. Used by
// gameplay movement and by the village navigation grid, so both always agree.
// ---------------------------------------------------------------------------
bool propBlocks(const Prop& p, double x, double z, double extra, bool gateClosed) {
    const double dx = x - p.x;
    const double dz = z - p.z;
    switch (p.kind) {
        case PropKind::ProofHall:
            return proofHallBlocks(x, z, extra);
        case PropKind::Hall:
        case PropKind::House:
        case PropKind::Tower:
        case PropKind::Ruin:
        case PropKind::Wall: {
            const double c = std::cos(static_cast<double>(p.yaw));
            const double s = std::sin(static_cast<double>(p.yaw));
            const double lx = dx * c + dz * s;
            const double lz = -dx * s + dz * c;
            const double hx = p.w * 0.5 + 0.15 + extra;
            const double hz = p.d * 0.5 + 0.15 + extra;
            return std::fabs(lx) < hx && std::fabs(lz) < hz;
        }
        case PropKind::Altar:
            return dx * dx + dz * dz < (2.2 + extra) * (2.2 + extra);
        case PropKind::Gate: {
            if (!gateClosed) return false;  // open passage: gates are the weak points
            const double c = std::cos(static_cast<double>(p.yaw));
            const double s = std::sin(static_cast<double>(p.yaw));
            const double lx = dx * c + dz * s;
            const double lz = -dx * s + dz * c;
            return std::fabs(lx) < p.w * 0.5 + extra && std::fabs(lz) < 0.55 + extra;
        }
        default:
            break;
    }
    double r = 0.3;
    switch (p.kind) {
        case PropKind::Broadleaf: r = 0.36 * p.size; break;
        case PropKind::Conifer: r = 0.30 * p.size; break;
        case PropKind::Bamboo: r = 0.50 * p.size; break;
        case PropKind::Rock: r = 0.52 * p.size; break;
        case PropKind::Lantern: r = 0.20; break;
        case PropKind::TrainingPost: r = 0.22; break;
        case PropKind::Stall: r = 1.00; break;
        case PropKind::Well: r = 0.80; break;
        default: break;
    }
    const double rr = r + extra;
    return dx * dx + dz * dz < rr * rr;
}

bool propBlocks(const Prop& p, double x, double z, double extra) {
    return propBlocks(p, x, z, extra, p.closed);
}

bool blockedCircle(const World& world, double x, double z, double extra) {
    if (!world.isWalkable(x, z)) return true;

    // Terrace cliffs: a step taller than a person is a wall, not a slope.
    // Stairways (gentle slopes) stay walkable.
    {
        const float h = world.groundHeight(x, z);
        constexpr double kProbe = 0.35;
        constexpr float kMaxStep = 0.6f;
        if (std::fabs(world.groundHeight(x + kProbe, z) - h) > kMaxStep ||
            std::fabs(world.groundHeight(x - kProbe, z) - h) > kMaxStep ||
            std::fabs(world.groundHeight(x, z + kProbe) - h) > kMaxStep ||
            std::fabs(world.groundHeight(x, z - kProbe) - h) > kMaxStep) {
            return true;
        }
    }
    if (extra > 0.01) {
        const double e = extra * 0.8;
        if (!world.isWalkable(x + e, z) || !world.isWalkable(x - e, z) ||
            !world.isWalkable(x, z + e) || !world.isWalkable(x, z - e)) {
            return true;
        }
    }

    const bool gatesClosed = world.gatesClosed();

    // Layer 1: static authored settlement props + canonical gate state.
    // Always authoritative regardless of chunk residency.
    // Broad-phase 144.0 (12 m radius) covers ProofHall's 9.22 m corner reach.
    for (const Prop& p : villageProps()) {
        const double rx = p.x - x;
        const double rz = p.z - z;
        if (rx * rx + rz * rz > 144.0) continue;
        if (propBlocks(p, x, z, extra, gatesClosed)) return true;
    }

    // Layer 2: chunk props (loaded chunks when resident; pure generation when
    // unloaded) so collision never depends on which chunks happen to be loaded.
    const ChunkCoord cc = World::chunkOf(x, z);
    const auto& chunks = world.chunks();
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int ncx = cc.cx + dx;
            const int ncz = cc.cz + dz;
            auto it = chunks.find(World::chunkKey(ncx, ncz));
            if (it != chunks.end()) {
                for (const Prop& p : it->second.props) {
                    const double rx = p.x - x;
                    const double rz = p.z - z;
                    if (rx * rx + rz * rz > 144.0) continue;
                    if (propBlocks(p, x, z, extra, gatesClosed)) return true;
                }
            } else {
                const std::vector<Prop>& props = world.propsForChunk(ncx, ncz);
                for (const Prop& p : props) {
                    const double rx = p.x - x;
                    const double rz = p.z - z;
                    if (rx * rx + rz * rz > 144.0) continue;
                    if (propBlocks(p, x, z, extra, gatesClosed)) return true;
                }
            }
        }
    }
    return false;
}

}  // namespace re
