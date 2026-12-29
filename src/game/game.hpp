#pragma once
// Game layer: the Reverend Insanity-inspired playable slice.
//
// One complete loop:
//   Title -> Gu Yue Village -> gather 5 Primeval Stones -> offer them at the
//   Spirit Gu Altar -> Aperture Refined (victory) / Aperture Shattered (defeat)
//
// The Game class spans four translation units: game.cpp (core loop, player,
// enemies), game_village.cpp (the village simulation), game_render.cpp (world
// presentation) and game_ui.cpp (UI and overlays).
//
// Camera: [C]/[Tab] toggles between Locked (ARPG, follows Fang Yuan) and RTS
// (free-pan, zoom-out, right-click move orders). Movement, combat and world
// generation are all deterministic functions of input + elapsed time.

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

#include "core/audio.hpp"
#include "core/batch.hpp"
#include "core/camera.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "core/scheduler.hpp"
#include "core/simhash.hpp"
#include "core/theme.hpp"
#include "world/nav.hpp"
#include "world/world.hpp"

namespace re {

enum class ScreenState : uint8_t { Title, Playing, Paused, Victory, Defeat };
enum class CameraMode : uint8_t { Locked, Rts };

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
// spawns from this base plus the run index (shared by the game TUs).
constexpr uint32_t BASE_WORLD_SEED = 20261222U;

// Shared UI hit-boxes (screen pixels). Defined here so simulation and rendering
// always agree on where the clickable buttons are.
struct UiRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    bool contains(V2 p) const { return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h; }
};

// All overlays are authored for 1280x720 and uniformly scaled around the
// viewport center so 960x540 (minimum) and larger windows both stay readable.
inline float uiScale(float w, float h) {
    const float s = std::min(w / 1280.0f, h / 720.0f);
    return s < 0.72f ? 0.72f : (s > 1.40f ? 1.40f : s);
}

inline UiRect pausePanelRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 280.0f * s, h * 0.5f - 298.0f * s, 560.0f * s, 596.0f * s};
}
inline UiRect pauseResumeRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 190.0f * s, h * 0.5f + 112.0f * s, 380.0f * s, 46.0f * s};
}
inline UiRect pauseRestartRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 190.0f * s, h * 0.5f + 166.0f * s, 380.0f * s, 46.0f * s};
}
inline UiRect pauseQuitRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 190.0f * s, h * 0.5f + 220.0f * s, 380.0f * s, 46.0f * s};
}

inline UiRect endPanelRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 360.0f * s, h * 0.5f - 284.0f * s, 720.0f * s, 568.0f * s};
}
inline UiRect endPrimaryRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 200.0f * s, h * 0.5f + 140.0f * s, 400.0f * s, 44.0f * s};
}
inline UiRect endSecondaryRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 200.0f * s, h * 0.5f + 194.0f * s, 400.0f * s, 44.0f * s};
}

inline UiRect helpPanelRect(float w, float h) {
    const float s = uiScale(w, h);
    return {w * 0.5f - 430.0f * s, h * 0.5f - 304.0f * s, 860.0f * s, 608.0f * s};
}

struct InputFrame {
    // Screen-aligned movement axes: +x = right, +y = up (W).
    float moveX = 0.0f;
    float moveY = 0.0f;
    V2 mouse{640.0f, 360.0f};
    V2 mouseDelta{0.0f, 0.0f};
    float wheel = 0.0f;
    float rotateAxis = 0.0f;  // -1 / +1 from Z / X: smooth camera yaw

    bool attackPressed = false;
    bool attackHeld = false;
    bool castPressed = false;
    bool castHeld = false;
    bool blockHeld = false;  // hold RMB in Locked view to guard
    bool dodgePressed = false;
    bool interactPressed = false;
    bool toggleCameraPressed = false;
    bool rmbPressed = false;
    bool mmbHeld = false;

    bool confirmPressed = false;
    bool pausePressed = false;
    bool escapePressed = false;
    bool restartPressed = false;
    bool helpPressed = false;
    bool quitPressed = false;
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

    // Guard: hold RMB. blockT times the hold (short window = parry), guardBreakT
    // staggers after the guard is broken by a hit the stamina could not absorb.
    bool blocking = false;
    float blockT = 0.0f;
    float guardBreakT = 0.0f;
    float blockFlash = 0.0f;
    float animT = 0.0f;
    float stepPhase = 0.0f;
    bool moving = false;

    // --- visual smoothing (presentation only, never read by gameplay) ---------
    // faceVisual: smoothed orientation the puppet actually shows on screen.
    // It lags slightly behind pl.facing so rotation reads as weighted mass,
    // not a flat paper cutout snapping instantly.
    float faceVisual = 0.0f;
    float faceVel = 0.0f;
    // leanAmt: turn/momentum lean applied as extra roll on the puppet.
    float leanAmt = 0.0f;

    bool hasMoveOrder = false;
    D2 moveTarget{};
    float orderAge = 0.0f;
};

struct Enemy {
    uint64_t nodeId = 0;
    uint64_t chunkKey = 0;
    bool fromChunk = false;
    uint8_t variant = 0;  // 1 = bloodfang hound, 2 = rogue Gu master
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

enum class VillagerRole : uint8_t { Farmer, Guard, Merchant, Student, Elder };

// A semantic building the simulation can reason about: who works there, where
// its door is, how big it is. Derived from the authored props, not hand-kept
// duplicates.
struct VillageBuilding {
    uint8_t role = 0;  // BuildingRole
    D2 pos{};
    D2 door{};
    float radius = 2.0f;
    int stock = 0;  // resource units held here (spirit spring / clan treasury)
};

// A village inhabitant: pure parameters (position, goal, gait, role, seed).
// There is no animation clip and no skeleton - the puppet is derived from these
// numbers every frame, exactly like the world's props. The simulation fields
// (home, workplace, path, schedule phase) are what make it an agent.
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

    // --- village life -----------------------------------------------------
    int home = -1;        // index into villageBuildings_
    int work = -1;        // index into villageBuildings_
    int lastGoal = -2;    // repath when the scheduled destination changes
    int lastPhase = -1;   // DayPhase this villager last planned for
    std::vector<D2> path;
    int pathIdx = 0;
    bool inside = false;  // home during the night (not drawn)

    // --- resource loop ---------------------------------------------------
    bool keeper = false;  // the spring keeper: well -> treasury by day
    int carry = 0;        // stones currently carried
    bool unpaid = false;  // guard skipped by an empty treasury

    // --- security --------------------------------------------------------
    float hp = 36.0f;       // beasts can maul villagers
    bool wounded = false;   // sent home, out of the trades
    float woundedT = 0.0f;   // rest remaining before recovery (in-game hours worth)

    // --- relationships ---------------------------------------------------
    float loyalty = 0.0f;        // opinion of the clan, -1..1
    float playerOpinion = 0.0f;  // opinion of Fang Yuan, -1..1
    bool hungry = false;         // missed the last meal

    // --- voice ------------------------------------------------------------
    std::string speech;      // current spoken line (empty = silent)
    float speechT = 0.0f;     // seconds the line stays visible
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

class Game {
public:
    Game();
    ~Game();

    bool init(bool enableAudio = true);
    void shutdown();
    bool quitRequested() const { return quitRequested_; }
    ScreenState state() const { return state_; }

    void setViewport(float w, float h);
    void update(float dt, const InputFrame& in);
    void render();

    // --- deterministic test / harness hooks (used by --smoke) ----------------
    Player& debugPlayer() { return player_; }
    const Player& debugPlayer() const { return player_; }
    void debugSetPlayer(double x, double z);
    void debugSetStones(int n) { stones_ = n; }
    void debugSpawnEnemyAt(double x, double z, int variant);
    void debugRestorePlayer();
    int debugEnemyCount() const { return static_cast<int>(enemies_.size()); }
    int debugPickupCount() const { return static_cast<int>(pickups_.size()); }
    int debugStones() const { return stones_; }
    int debugKills() const { return kills_; }
    int debugProjectileCount() const { return static_cast<int>(projectiles_.size()); }
    CameraMode debugCameraMode() const { return cameraMode_; }
    float debugCameraYaw() const { return cam_.yaw; }
    float debugZoom() const { return cam_.targetZoom; }
    void debugSetLockedZoom(float z) { lockedZoom_ = z; }
    void debugResetCameraYaw() {
        cam_.targetYaw = 0.0f;
        cam_.yaw = 0.0f;
    }
    V2 debugProject(double x, double z, double y = 0.0) const { return cam_.project(x, z, y); }
    int debugPropCount() const { return world_.propCount(); }
    int debugChunkCount() const { return world_.loadedChunks(); }
    bool debugAltarNearby() const { return altarNearby_; }
    bool debugHelpVisible() const { return helpVisible_; }
    Enemy* debugLastEnemy() { return enemies_.empty() ? nullptr : &enemies_.back(); }
    int debugVillagerCount() const { return static_cast<int>(villagers_.size()); }
    bool debugMerchantNearby() const { return merchantNearby_; }
    const std::string& debugLastSpeech() const { return lastSpeech_; }
    bool debugMarketDay() const { return marketDay_; }
    D2 debugMerchantPos() const;
    void debugSetClock(float hour) {
        dayClock_ = hour;
        lastVillagePhase_ = -1;  // force the phase entry event to be evaluated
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

    // Bit-stable fingerprint of the entire simulation state. Same seed +
    // same actions must produce the same hash; used by --smoke and replays.
    uint64_t stateHash() const;

private:
    // --- state transitions ---------------------------------------------------
    void resetTitle();
    void beginRun();
    void toggleCameraMode();
    void pauseGame();
    void resumeGame();
    void showToast(const std::string& text, Color color, float dur = 2.6f, bool big = false);

    // --- simulation ----------------------------------------------------------
    void updateTitle(float dt, const InputFrame& in);
    void updateOverlay(float dt, const InputFrame& in);
    void updatePlaying(float dt, const InputFrame& in);
    void updateCamera(float dt, const InputFrame& in, D2 aimPoint);
    void consumeWorldSpawns();
    void spawnEnemyFromRequest(const SpawnRequest& req);
    void addPickupNode(const SpawnRequest& req);
    void addPickupDrop(D2 pos, int amount);
    void updatePlayer(float dt, const InputFrame& in, D2 aimPoint);
    void updateEnemies(float dt);
    void updateVillage(float dt);
    void updateVillagers(float dt);
    void updateResources(float dt);
    void updateSecurity(float dt);
    void hurtVillager(Villager& v, float dmg);
    void spawnEnemyAt(D2 pos, int variant, bool tide = false);
    void startWolfTide();
    void endWolfTide();
    void setVillageGates(bool closed);
    int merchantPrice() const;  // draught price in stones, driven by spring supply
    void spawnVillagers();
    void buildVillageRegistry();
    void updatePickups(float dt);
    void updateProjectiles(float dt);
    void updateEffects(float dt);
    void cleanupEntities();

    D2 aimPointFromInput(const InputFrame& in) const;
    void doAttack(D2 aimPoint);
    void doCast(D2 aimPoint, bool announceMistake);
    void doDodge(const InputFrame& in);
    void tryInteract();
    bool blockedAt(double x, double z) const;
    void movePlayerGround(float dx, float dz);
    bool hurtPlayer(float dmg, D2 sourcePos, Enemy* attacker = nullptr);  // true = parried
    void damageEnemy(Enemy& e, float dmg, D2 sourcePos, float knockPower, bool heavy);
    void killEnemy(Enemy& e);
    void collectPickup(Pickup& p);

    // --- fx helpers ----------------------------------------------------------
    void addSlash(D2 pos, float angle, float radius, float arcHalf, float dur, float thickness,
                  float height, Color color);
    void addRing(D2 pos, float r0, float r1, float dur, float delay, Color color, float thick = 0.07f,
                 double y = 0.06, bool fill = false);
    void addParticles(D2 pos, double y, int count, Color color, float speed, float life, float size,
                      float gravity = 7.0f, float upBias = 1.6f);
    void addFloatText(D2 pos, float y, const std::string& text, Color color, float dur = 0.85f,
                      float size = 20.0f);
    void addGhost(D2 pos, float facing, float tilt, float alpha);

    // --- rendering (game_render.cpp) ----------------------------------------
    void loadFonts();
    void unloadFonts();
    void renderWorld();
    void renderFloatingTexts();
    void renderHud();
    void renderTitle();
    void renderPaused();
    void renderEndScreen();
    void renderHelpOverlay();
    void renderAltarMarker();
    void renderMinimap();

    void drawPickup(Painter& p, const Pickup& pk) const;
    void drawEnemy(Painter& p, const Enemy& e) const;
    void drawVillager(Painter& p, const Villager& v) const;
    void drawPlayer(Painter& p) const;
    void drawGhost(Painter& p, const Ghost& g) const;
    void drawProjectile(Painter& p, const Projectile& pr) const;
    void drawSlash(Painter& p, const SlashFx& s) const;
    void drawPlayerGroundDecals(Painter& p) const;
    void drawEnemyTelegraphs(Painter& p) const;
    void drawPickupGroundDecals(Painter& p) const;
    void drawMoveOrder(Painter& p) const;
    void drawEnemyBars(Painter& p) const;

    // Project a world position at the ground height it stands on.
    V2 worldToScreen(D2 pos, double height = 0.0) const {
        return cam_.project(pos.x, pos.z,
                            static_cast<double>(world_.groundHeight(pos.x, pos.z)) + height);
    }

    // UI helpers (raylib text in screen space, only called after Painter::end).
    float textWidth(const Font& font, const std::string& text, float size, float spacing) const;
    void drawText(const Font& font, const std::string& text, float x, float y, float size, Color col,
                  float spacing = 0.5f) const;
    void drawTextCentered(const Font& font, const std::string& text, float cx, float y, float size,
                          Color col, float spacing = 0.5f) const;
    void drawTextRight(const Font& font, const std::string& text, float rx, float y, float size,
                       Color col, float spacing = 0.5f) const;
    void drawPanel(float x, float y, float w, float h, Color fill, Color edge, float edgeAlpha = 0.5f) const;
    void drawBar(float x, float y, float w, float h, float value, float maxValue, Color fill, Color back) const;
    void drawKeyCap(float x, float y, const std::string& key, const std::string& label, float size) const;

    // --- data -----------------------------------------------------------------
    World world_;
    IsoCamera cam_;
    SoundBank audio_;
    ScreenState state_ = ScreenState::Title;
    CameraMode cameraMode_ = CameraMode::Locked;
    bool quitRequested_ = false;
    bool helpVisible_ = false;
    bool audioReady_ = false;
    uint32_t runIndex_ = 0;

    // Fonts
    Font fontDisplay_{};
    Font fontBody_{};
    Font fontSemi_{};
    Font fontItalic_{};
    bool fontsLoaded_ = false;

    // Last mouse position in screen pixels (for UI hover states).
    V2 mousePos_{640.0f, 360.0f};

    // World / camera timing
    double worldTime_ = 0.0;
    double playTime_ = 0.0;
    double uiTime_ = 0.0;
    float lockedZoom_ = 1.28f;
    float rtsZoom_ = 0.80f;
    D2 rtsCenter_{0.0, 0.0};
    D2 titleCenter_{-2.5, 0.5};

    // Player & entities
    Player player_;
    std::vector<Villager> villagers_;
    // Directional pairwise opinions between villagers (n*n, row-major). Grows
    // with shared time; read by social clustering. n is fixed after spawn.
    std::vector<float> bonds_;
    std::vector<VillageBuilding> villageBuildings_;
    NavGrid nav_;
    float dayClock_ = 7.0f;  // hours 0..24; 1 in-game hour = 20 real seconds
    int dayNumber_ = 1;

    // --- deterministic simulation scheduler -----------------------------------
    // Fixed system order every tick so the simulation is order-independent and
    // reproducible. Registered in beginRun(); ticked in updatePlaying().
    SimScheduler simSched_;

    bool merchantNearby_ = false;
    bool pavilionNearby_ = false;
    int nearestVillager_ = -1;
    std::string lastSpeech_;
    bool marketDay_ = false;
    int merchantEarnings_ = 0;  // stones banked by the peddler, taxed at dusk

    // --- resource loop: the primeval-stone cycle --------------------------
    int wellIdx_ = -1;          // spirit-spring outlet (source stock)
    int treasuryIdx_ = -1;      // clan pavilion (storage + consumers)
    int granaryIdx_ = -1;       // village larder (grain stock)
    float stoneAccum_ = 0.0f;   // regeneration accumulator at the source
    int lastVillagePhase_ = -1; // phase-entry events fire once per transition
    bool academyHalted_ = false;
    int unpaidGuards_ = 0;
    float guardCooldown_ = 0.0f;
    // --- emergent events -------------------------------------------------
    bool wolfTide_ = false;
    int tideWounds_ = 0;
    int tideKills0_ = 0;
    bool gatesClosed_ = false;
    std::vector<Enemy> enemies_;
    std::vector<Pickup> pickups_;
    std::vector<Projectile> projectiles_;
    std::vector<SlashFx> slashes_;
    std::vector<RingFx> rings_;
    std::vector<Particle> particles_;
    std::vector<FloatText> floatTexts_;
    std::vector<Ghost> ghosts_;

    std::unordered_set<uint64_t> collectedStones_;
    std::unordered_set<uint64_t> defeatedEnemies_;

    // Progression / stats
    int stones_ = 0;
    int stonesCollected_ = 0;
    int kills_ = 0;
    float damageTaken_ = 0.0f;
    int casts_ = 0;
    int dodges_ = 0;

    // Dodge/roll helpers
    float ghostTimer_ = 0.0f;
    int dodgeCounter_ = 0;

    // Toast / banner
    std::string toastText_;
    Color toastColor_ = pal::Parchment;
    float toastT_ = 0.0f;
    float toastDur_ = 2.6f;
    bool toastBig_ = false;
    bool altarNearby_ = false;
    bool altarReadyAnnounced_ = false;

    // Rendering scratch (reused; avoids per-frame allocations after warm-up)
    struct RenderItem {
        float depth = 0.0f;
        uint8_t kind = 0;  // 0 prop, 1 pickup, 2 enemy, 3 player, 4 ghost, 5 villager
        const Prop* prop = nullptr;
        int index = -1;
        float age = 0.0f;
    };
    std::vector<RenderItem> renderItems_;
};

}  // namespace re
