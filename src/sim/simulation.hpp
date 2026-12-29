#pragma once
// Headless deterministic simulation layer (camera- and presentation-independent).
//
// Simulation owns all gameplay state: world streaming (anchored strictly to
// simulation state, never to any camera), player, enemies, villagers, economy,
// canonical gate state, projectiles, pickups, and stateHash().
//
// Simulation has zero camera, viewport, window, or UI dependencies, and zero
// virtual hooks back into presentation. Presentation cues (screen shake, SFX)
// flow out through presentationEvents_.

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

#include "core/audio.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "core/scheduler.hpp"
#include "core/simhash.hpp"
#include "core/snapshot.hpp"
#include "core/theme.hpp"
#include "sim/cultivation.hpp"
#include "sim/forensics.hpp"
#include "world/nav.hpp"
#include "world/world.hpp"

namespace re {

enum class ScreenState : uint8_t { Title, Playing, Paused, Victory, Defeat };

// --- village clock ----------------------------------------------------------
// One in-game hour is 20 real seconds (a full day in 8 minutes). The clock is
// the single driver of every daily schedule.
constexpr float DAY_LENGTH_SECONDS = 480.0f;
enum class DayPhase : uint8_t { Night, Dawn, Day, Dusk };

inline DayPhase phaseAt(float hour) {
    if (hour >= 5.0f && hour < 8.0f) return DayPhase::Dawn;
    if (hour >= 8.0f && hour < 17.0f) return DayPhase::Day;
    if (hour >= 17.0f && hour < 22.0f) return DayPhase::Dusk;
    return DayPhase::Night;
}

inline const char* phaseName(DayPhase p) {
    switch (p) {
        case DayPhase::Dawn: return "Dawn";
        case DayPhase::Day: return "Day";
        case DayPhase::Dusk: return "Dusk";
        default: return "Night";
    }
}

// Number of Primeval Stones required by the Spirit Gu Altar.
constexpr int STONES_NEEDED = 5;
// Capacity of the clan pavilion treasury (shared by simulation and HUD).
constexpr int TREASURY_STONE_CAP = 18;
// Base world seed: every run derives its deterministic world, village and
// spawns from this base plus the run index.
constexpr uint32_t BASE_WORLD_SEED = 20261222U;

// Canonical world-space simulation input. Produced by the presentation/input
// adapter (or directly by headless probes) with zero screen or viewport data.
struct SimCommand {
    D2 moveDir{0.0, 0.0};        // world-space XZ direction
    float moveMag = 0.0f;        // 0..1 movement magnitude
    bool hasAim = false;
    D2 aimPoint{0.0, 0.0};       // world-space XZ aim point
    bool attackPressed = false;
    bool attackHeld = false;
    bool castPressed = false;
    bool castHeld = false;
    bool guardHeld = false;      // explicit canonical guard intent
    bool dodgePressed = false;   // dir priority: moveDir > move order > facing
    bool interactPressed = false;
    bool issueMoveOrder = false;
    D2 moveOrderTarget{0.0, 0.0};
    bool cancelMoveOrder = false;
    bool toggleLockOn = false;
};

enum class BufferedAction : uint8_t { None, Attack, Cast, Dodge };

enum class PresentationEventKind : uint8_t { Shake, Sfx };

struct PresentationEvent {
    PresentationEventKind kind = PresentationEventKind::Shake;
    float shake = 0.0f;
    Sfx sfx = Sfx::Click;
    float volume = 1.0f;
    float pitch = 1.0f;
};

enum class EnemyState : uint8_t { Idle, Chase, Windup, Strike, Recover, Dead };

struct Player {
    D2 pos{SPAWN_X, SPAWN_Z};
    V2 vel{0.0f, 0.0f};   // ground velocity (x -> world X, y -> world Z)
    V2 push{0.0f, 0.0f};  // impulse knockback, decays
    float facing = 0.65f; // world XZ angle (radians)

    float hp = 100.0f;
    float maxHp = 100.0f;
    float essence = 100.0f;
    float maxEssence = 100.0f;
    float stamina = 100.0f;
    float maxStamina = 100.0f;

    float attackCooldown = 0.0f;
    float attackAnim = 0.0f;
    float attackAnimDur = 0.28f;
    float attackDir = 0.0f;
    uint32_t attackSerial = 0;

    float castCooldown = 0.0f;
    float rollCooldown = 0.0f;
    bool rolling = false;
    float rollT = 0.0f;
    float rollDur = 0.36f;
    DCubic rollPath{};
    float rollDir = 0.0f;
    float rollSign = 1.0f;

    float hurtFlash = 0.0f;
    float invuln = 0.0f;
    float staminaDelay = 0.0f;
    float essenceDelay = 0.0f;

    // Guard: blockT times the hold (short window = parry), guardBreakT
    // staggers after the guard is broken by a hit the stamina could not absorb.
    bool blocking = false;
    float blockT = 0.0f;
    float guardBreakT = 0.0f;
    float blockFlash = 0.0f;
    float animT = 0.0f;
    float stepPhase = 0.0f;
    bool moving = false;

    // --- visual smoothing (presentation only, never read by gameplay) ---------
    float faceVisual = 0.0f;
    float faceVel = 0.0f;
    float leanAmt = 0.0f;

    bool hasMoveOrder = false;
    D2 moveTarget{};
    float orderAge = 0.0f;

    BufferedAction bufferedAction = BufferedAction::None;
    float bufferTimer = 0.0f;
    D2 bufferAim{0.0, 0.0};
    D2 bufferMoveDir{0.0, 0.0};
    float bufferMoveMag = 0.0f;

    int cultivationRank = 1;
    CharacterIdentity identity;
    LoadoutProfile loadout;
    LoadoutSummary cachedLoadout{};
    float auraPressure = 0.0f;
};

struct Enemy {
    uint32_t uid = 0;
    uint64_t nodeId = 0;
    uint64_t chunkKey = 0;
    bool fromChunk = false;
    uint8_t variant = 0;  // 1 = bloodfang hound, 2 = rogue Gu master
    int cultivationRank = 1;
    D2 pos{};
    D2 home{};
    V2 knock{0.0f, 0.0f};

    float hp = 60.0f;
    float maxHp = 60.0f;
    float facing = 0.0f;
    float radius = 0.7f;
    float speed = 2.8f;
    float attackRange = 2.1f;
    float hitRange = 2.9f;
    float damage = 16.0f;
    float windupDur = 0.55f;
    float strikeDur = 0.15f;
    float recoverDur = 0.85f;

    EnemyState state = EnemyState::Idle;
    float stateT = 0.0f;
    float animT = 0.0f;
    float aggro = 0.0f;
    float hitFlash = 0.0f;
    float deathT = 0.0f;
    float attackDir = 0.0f;
    uint32_t lastHitSerial = 0;
    bool alive = true;
    bool removed = false;
    bool tide = false;  // spawned by the wolf tide (retreats at dawn)
    std::vector<D2> path;
    int pathIdx = 0;
    float repathT = 0.0f;
};

struct Pickup {
    uint64_t nodeId = 0;  // 0 = enemy drop (not persisted across chunk reloads)
    uint64_t chunkKey = 0;
    D2 pos{};
    float y = 0.0f;
    float vx = 0.0f;
    float vz = 0.0f;
    float vy = 0.0f;
    float age = 0.0f;
    float phase = 0.0f;
    int amount = 1;
    bool dropped = false;
    bool collected = false;
};

enum class VillagerRole : uint8_t { Farmer, Guard, Merchant, Student, Elder, Lumberjack };

struct VillageBuilding {
    uint8_t role = 0;  // BuildingRole
    D2 pos{};
    D2 door{};
    float radius = 2.0f;
    int stock = 0;
    bool hasInterior = false;
    uint32_t seed = 0;
};

struct Villager {
    D2 pos{};
    D2 target{};
    float facing = 0.0f;
    float speed = 1.05f;
    float waitT = 0.0f;
    float phase = 0.0f;
    float idleT = 0.0f;
    float scale = 1.0f;
    uint8_t role = 0;
    uint32_t seed = 0;
    uint32_t rng = 1;
    bool walking = false;
    bool merchant = false;

    int home = -1;
    int work = -1;
    int lastGoal = -2;
    int lastPhase = -1;
    std::vector<D2> path;
    int pathIdx = 0;
    bool inside = false;

    bool keeper = false;
    int carry = 0;
    bool unpaid = false;

    float hp = 36.0f;
    bool alive = true;
    bool wounded = false;
    float woundedT = 0.0f;

    float loyalty = 0.0f;
    float playerOpinion = 0.0f;
    bool hungry = false;

    std::string speech;
    float speechT = 0.0f;
};

struct Projectile {
    DCubic path{};
    float t = 0.0f;
    float dur = 0.6f;
    float height = 1.75f;
    float radius = 0.85f;
    float damage = 34.0f;
    float trailTimer = 0.0f;
    bool alive = true;
};

struct SlashFx {
    D2 pos{};
    float angle = 0.0f;
    float radius = 3.2f;
    float arcHalf = 1.15f;
    float t = 0.0f;
    float dur = 0.32f;
    float thickness = 0.36f;
    float height = 0.82f;
    Color color{};
};

struct RingFx {
    D2 pos{};
    float r0 = 0.3f;
    float r1 = 2.0f;
    float t = 0.0f;
    float dur = 0.55f;
    float delay = 0.0f;
    float thick = 0.07f;
    double y = 0.06;
    Color color{};
    bool fill = false;
};

struct Particle {
    D2 pos{};
    double y = 0.6;
    V2 vel{0.0f, 0.0f};
    float vy = 0.0f;
    float gravity = 7.0f;
    float drag = 1.6f;
    float life = 0.5f;
    float maxLife = 0.5f;
    float size = 0.08f;
    Color color{};
    bool alive = true;
};

struct FloatText {
    D2 pos{};
    float y = 1.4f;
    std::string text;
    Color color{};
    float t = 0.0f;
    float dur = 0.85f;
    float size = 20.0f;
    float rise = 1.0f;
};

struct Ghost {
    D2 pos{};
    float facing = 0.0f;
    float tilt = 0.0f;
    float t = 0.0f;
    float dur = 0.30f;
    float alpha = 0.30f;
};

class Simulation {
public:
    Simulation() = default;
    ~Simulation() = default;

    // --- lifecycle & canonical stepping --------------------------------------
    void resetTitle();
    void beginRun();
    void beginRunWithCharacter(const CharacterIdentity& id);
    void pauseGame();
    void resumeGame();
    void step(float dt, const SimCommand& cmd);
    // Advances cosmetic timers/effects while paused on Title or end screens,
    // without running gameplay simulation or changing chunk residency.
    void tickCosmetic(float dt);
    void tickToast(float dt);

    ScreenState state() const { return state_; }
    std::vector<PresentationEvent> drainPresentationEvents();

    // --- deterministic test / harness hooks ----------------------------------
    Player& debugPlayer() { return player_; }
    const Player& debugPlayer() const { return player_; }
    // Simulation-only relocation: moves player, streams world around player,
    // consumes spawns. Never touches any presentation state.
    void debugTeleportPlayer(double x, double z);
    void debugSetStones(int n) { stones_ = n; }
    void debugSpawnEnemyAt(double x, double z, int variant, int rank = 1);
    void debugRestorePlayer();
    int debugPlayerRank() const { return player_.cultivationRank; }
    const CharacterIdentity& debugCharacter() const { return player_.identity; }
    void debugSetCharacter(const CharacterIdentity& id);
    std::vector<uint8_t> serializeCoreSnapshot() const;
    bool deserializeCoreSnapshot(const std::vector<uint8_t>& bytes);
    float debugAuraPressure() const { return player_.auraPressure; }
    const LoadoutProfile& debugLoadout() const { return player_.loadout; }
    const LoadoutSummary& debugLoadoutSummary() const { return player_.cachedLoadout; }
    void debugSetPlayerRank(int rank);
    void debugEquipModule(const EquipmentModule& mod);
    bool debugUnequipModule(uint32_t moduleId);
    bool debugSetModuleActive(uint32_t moduleId, bool active);
    const TraceLedger& debugTraceLedger() const { return traceLedger_; }
    const RumorNetwork& debugRumorNetwork() const { return rumorNet_; }
    const InvestigatorReport& debugInvestigator() const { return investigator_; }
    int debugApplyConcealment(D2 center, double radius, uint32_t channels, int rank);
    std::vector<TraceHit> debugRunTrackerQuery(D2 origin, double range, uint32_t channels,
                                               int trackerRank) const;
    int debugShareRumors(uint32_t speakerSeed, uint32_t listenerSeed);
    InvestigatorReport debugRunInvestigatorSweep(D2 origin, double range, int trackerRank);
    int debugEnemyCount() const { return static_cast<int>(enemies_.size()); }
    int debugPickupCount() const { return static_cast<int>(pickups_.size()); }
    int debugStones() const { return stones_; }
    int debugKills() const { return kills_; }
    int debugProjectileCount() const { return static_cast<int>(projectiles_.size()); }
    int debugPropCount() const { return world_.propCount(); }
    int debugChunkCount() const { return world_.loadedChunks(); }
    bool debugHasLockOn() const { return findLockedEnemy() != nullptr; }
    D2 debugLockOnPos() const;
    BufferedAction debugBufferedAction() const { return player_.bufferedAction; }
    bool debugAltarNearby() const { return altarNearby_; }
    Enemy* debugLastEnemy() { return enemies_.empty() ? nullptr : &enemies_.back(); }
    int debugVillagerCount() const;
    int debugTimberStock() const { return timberStock_; }
    int debugBarricadeIntegrity() const { return barricadeIntegrity_; }
    bool debugLumberjackAlive() const;
    D2 debugLumberjackPos() const;
    bool debugVillageDesperate() const { return villageDesperate_; }
    void debugSetTimberStock(int n);
    void debugSetBarricadeIntegrity(int n);
    bool debugMerchantNearby() const { return merchantNearby_; }
    const std::string& debugLastSpeech() const { return lastSpeech_; }
    bool debugMarketDay() const { return marketDay_; }
    D2 debugMerchantPos() const;
    void debugSetClock(float hour) {
        dayClock_ = hour;
        lastVillagePhase_ = -1;
    }
    int debugWellStones() const;
    int debugTreasuryStones() const;
    void debugSetWellStones(int n);
    void debugSetTreasuryStones(int n);
    int debugUnpaidGuards() const { return unpaidGuards_; }
    bool debugAcademyHalted() const { return academyHalted_; }
    int debugGuardsOnDuty() const;
    int debugMerchantPrice() const { return merchantPrice(); }
    int debugMerchantEarnings() const { return merchantEarnings_; }
    D2 debugPavilionDoor() const;
    int debugWoundedVillagers() const;
    int debugVillagersFleeing() const;
    float debugAverageLoyalty() const;
    void debugSetLoyalty(float val);
    float debugMaxBond() const;
    int debugGranaryGrain() const;
    void debugSetGranaryGrain(int n);
    int debugHungryVillagers() const;
    float debugMerchantOpinion() const;
    void debugSetMerchantOpinion(float val);
    bool debugWolfTideActive() const { return wolfTide_; }
    void debugSetDay(int d) { dayNumber_ = d; }
    bool debugGatesClosed() const { return gatesClosed_; }
    int debugTideWolves() const {
        int n = 0;
        for (const Enemy& e : enemies_) {
            if (e.tide && e.alive) ++n;
        }
        return n;
    }
    D2 debugGuardOnDutyPost() const;
    D2 debugVillagerPos(int i) const;
    void debugFastForwardCombat(float seconds);
    void debugClearEnemies() { enemies_.clear(); }
    int debugVillagersInside() const;
    int debugVillageBuildingCount() const { return static_cast<int>(villageBuildings_.size()); }
    void debugFastForwardVillage(float seconds);
    bool debugNavBlocked(double x, double z) const { return !nav_.walkableAt(x, z); }
    bool debugNavReachable(D2 a, D2 b) const { return !nav_.findPath(a, b).empty(); }
    float debugGroundHeight(double x, double z) const { return world_.groundHeight(x, z); }
    const World& debugWorld() const { return world_; }
    const std::vector<Enemy>& debugEnemies() const { return enemies_; }
    const std::vector<Villager>& debugVillagers() const { return villagers_; }
    int debugProofHallBuildingIdx() const;
    const std::vector<Projectile>& debugProjectiles() const { return projectiles_; }
    const std::vector<Pickup>& debugPickups() const { return pickups_; }
    int debugDodges() const { return dodges_; }
    int debugCasts() const { return casts_; }
    float debugDayClock() const { return dayClock_; }

    // Bit-stable fingerprint of the entire simulation state.
    uint64_t stateHash() const;

protected:
    void showToast(const std::string& text, Color color, float dur = 2.6f, bool big = false);
    void emitShake(float amount);
    void emitSfx(Sfx sfx, float volume = 1.0f, float pitch = 1.0f);

    void consumeWorldSpawns();
    void spawnEnemyFromRequest(const SpawnRequest& req);
    void addPickupNode(const SpawnRequest& req);
    void addPickupDrop(D2 pos, int amount);
    void updatePlayer(float dt, const SimCommand& cmd);
    void updateEnemies(float dt);
    void updateVillage(float dt);
    void updateVillagers(float dt);
    void updateResources(float dt);
    void updateSecurity(float dt);
    void hurtVillager(Villager& v, float dmg);
    void killVillager(Villager& v, bool byPlayer);
    void spawnEnemyAt(D2 pos, int variant, bool tide = false, int rank = 1);
    void refreshPlayerLoadout();
    double simDayTime() const {
        return static_cast<double>(dayNumber_ - 1) + static_cast<double>(dayClock_) / 24.0;
    }
    InvestigatorReport runInvestigatorSweep(D2 origin, double range, int trackerRank);
    void startWolfTide();
    void endWolfTide();
    void setVillageGates(bool closed);
    int merchantPrice() const;
    void spawnVillagers();
    void buildVillageRegistry();
    void updatePickups(float dt);
    void updateProjectiles(float dt);
    void updateEffects(float dt);
    void cleanupEntities();

    void doAttack(D2 aimPoint);
    void doCast(D2 aimPoint, bool announceMistake);
    void doDodge(const SimCommand& cmd);
    const Enemy* findLockedEnemy() const;
    void tryInteract();
    bool blockedAt(double x, double z) const;
    void movePlayerGround(float dx, float dz);
    bool hurtPlayer(float dmg, D2 sourcePos, Enemy* attacker = nullptr);
    void damageEnemy(Enemy& e, float dmg, D2 sourcePos, float knockPower, bool heavy);
    void killEnemy(Enemy& e);
    void collectPickup(Pickup& p);

    void addSlash(D2 pos, float angle, float radius, float arcHalf, float dur, float thickness,
                  float height, Color color);
    void addRing(D2 pos, float r0, float r1, float dur, float delay, Color color, float thick = 0.07f,
                 double y = 0.06, bool fill = false);
    void addParticles(D2 pos, double y, int count, Color color, float speed, float life, float size,
                      float gravity = 7.0f, float upBias = 1.6f);
    void addFloatText(D2 pos, float y, const std::string& text, Color color, float dur = 0.85f,
                      float size = 20.0f);
    void addGhost(D2 pos, float facing, float tilt, float alpha);

    // --- canonical simulation state ------------------------------------------
    World world_;
    ScreenState state_ = ScreenState::Title;
    uint32_t runIndex_ = 0;

    double worldTime_ = 0.0;
    double playTime_ = 0.0;
    D2 titleCenter_{-2.5, 0.5};

    Player player_;
    std::vector<Villager> villagers_;
    std::vector<float> bonds_;
    std::vector<VillageBuilding> villageBuildings_;
    NavGrid nav_;
    float dayClock_ = 7.0f;
    int dayNumber_ = 1;

    SimScheduler simSched_;

    bool merchantNearby_ = false;
    bool pavilionNearby_ = false;
    int nearestVillager_ = -1;
    std::string lastSpeech_;
    bool marketDay_ = false;
    int merchantEarnings_ = 0;

    int wellIdx_ = -1;
    int treasuryIdx_ = -1;
    int granaryIdx_ = -1;
    int lumberYardIdx_ = -1;
    int timberStock_ = 18;
    int barricadeIntegrity_ = 100;
    bool villageDesperate_ = false;
    float stoneAccum_ = 0.0f;
    int lastVillagePhase_ = -1;
    bool academyHalted_ = false;
    int unpaidGuards_ = 0;
    float guardCooldown_ = 0.0f;

    bool wolfTide_ = false;
    int tideWounds_ = 0;
    int tideKills0_ = 0;
    bool gatesClosed_ = false;

    TraceLedger traceLedger_;
    RumorNetwork rumorNet_;
    InvestigatorReport investigator_;

    std::vector<Enemy> enemies_;
    uint32_t nextEnemyUid_ = 1;
    uint32_t lockedEnemyUid_ = 0;
    std::vector<Pickup> pickups_;
    std::vector<Projectile> projectiles_;
    std::vector<SlashFx> slashes_;
    std::vector<RingFx> rings_;
    std::vector<Particle> particles_;
    std::vector<FloatText> floatTexts_;
    std::vector<Ghost> ghosts_;

    std::unordered_set<uint64_t> collectedStones_;
    std::unordered_set<uint64_t> defeatedEnemies_;

    int stones_ = 0;
    int stonesCollected_ = 0;
    int kills_ = 0;
    float damageTaken_ = 0.0f;
    int casts_ = 0;
    int dodges_ = 0;

    float ghostTimer_ = 0.0f;
    int dodgeCounter_ = 0;

    std::string toastText_;
    Color toastColor_ = pal::Parchment;
    float toastT_ = 0.0f;
    float toastDur_ = 2.6f;
    bool toastBig_ = false;
    bool altarNearby_ = false;
    bool altarReadyAnnounced_ = false;

    std::vector<PresentationEvent> presentationEvents_;
};

}  // namespace re
