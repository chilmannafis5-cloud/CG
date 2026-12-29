#include "game/game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace re {
namespace {

// --- tuning -----------------------------------------------------------------
constexpr float PLAYER_SPEED = 5.3f;
constexpr float PLAYER_RADIUS = 0.36f;
constexpr float ATTACK_RANGE = 3.35f;
constexpr float ATTACK_HALF_ARC = 1.12f;
constexpr float ATTACK_DAMAGE = 27.0f;
constexpr float ATTACK_COOLDOWN = 0.34f;
constexpr float CAST_COST = 15.0f;
constexpr float CAST_COOLDOWN = 0.55f;
constexpr float ATTACK_STAMINA = 9.0f;
constexpr float PARRY_WINDOW = 0.16f;  // guard raised this recently = perfect block
constexpr float DODGE_COST = 30.0f;
constexpr float ROLL_DURATION = 0.36f;
constexpr float ALTAR_INTERACT_RANGE = 3.9f;

// Camera zoom limits: the RTS view pulls back far enough to frame the whole
// 300 x 225 m compound, the locked view goes close enough to see the face.
constexpr float RTS_ZOOM_MIN = 0.12f;
constexpr float RTS_ZOOM_MAX = 2.6f;

// Axis-separated slide so walking into a rock or wall glides along it.
bool moveWithSlide(const World& world, D2& pos, double dx, double dz, double extra) {
    bool moved = false;
    if (std::fabs(dx) > 1e-9) {
        double take = dx;
        if (blockedCircle(world, pos.x + take, pos.z, extra)) {
            take *= 0.5;
            if (blockedCircle(world, pos.x + take, pos.z, extra)) take *= 0.5;
        }
        if (!blockedCircle(world, pos.x + take, pos.z, extra)) {
            pos.x += take;
            moved = true;
        }
    }
    if (std::fabs(dz) > 1e-9) {
        double take = dz;
        if (blockedCircle(world, pos.x, pos.z + take, extra)) {
            take *= 0.5;
            if (blockedCircle(world, pos.x, pos.z + take, extra)) take *= 0.5;
        }
        if (!blockedCircle(world, pos.x, pos.z + take, extra)) {
            pos.z += take;
            moved = true;
        }
    }
    return moved;
}

void configureEnemy(Enemy& e, uint8_t variant) {
    e.variant = variant;
    e.knock = {0.0f, 0.0f};
    e.state = EnemyState::Idle;
    e.stateT = 0.0f;
    e.aggro = 0.0f;
    e.hitFlash = 0.0f;
    e.deathT = 0.0f;
    e.removed = false;
    e.alive = true;
    e.lastHitSerial = 0;
    if (variant == 1) {
        // Bloodfang Hound: fast, fragile, short reach.
        e.hp = e.maxHp = 50.0f;
        e.radius = 0.62f;
        e.speed = 3.55f;
        e.attackRange = 2.05f;
        e.hitRange = 2.8f;
        e.damage = 16.0f;  // seven clean bites end a run
        e.windupDur = 0.50f;
        e.strikeDur = 0.14f;
        e.recoverDur = 0.74f;
    } else {
        // Rogue Gu Master: slower, tougher, longer reach.
        e.hp = e.maxHp = 78.0f;
        e.radius = 0.70f;
        e.speed = 2.55f;
        e.attackRange = 2.25f;
        e.hitRange = 3.05f;
        e.damage = 26.0f;  // four hits and the aperture shatters
        e.windupDur = 0.64f;
        e.strikeDur = 0.16f;
        e.recoverDur = 0.95f;
    }
}

}  // namespace

// ============================================================================
// Lifecycle
// ============================================================================

Game::Game() = default;

Game::~Game() { shutdown(); }

bool Game::init(bool enableAudio) {
    loadFonts();
    cam_.setViewport(1280.0f, 720.0f);
    worldTime_ = 0.0;
    uiTime_ = 0.0;
    if (enableAudio) {
        audioReady_ = audio_.init();
    } else {
        audioReady_ = false;
    }
    runIndex_ = 0;
    resetTitle();
    return true;
}

void Game::shutdown() {
    if (audioReady_) {
        audio_.shutdown();
        audioReady_ = false;
    }
    unloadFonts();
}

void Game::setViewport(float w, float h) {
    cam_.setViewport(w, h);
}

void Game::resetTitle() {
    state_ = ScreenState::Title;
    cameraMode_ = CameraMode::Locked;
    helpVisible_ = false;
    villagers_.clear();
    villageBuildings_.clear();
    dayClock_ = 7.0f;
    dayNumber_ = 1;
    merchantNearby_ = false;
    enemies_.clear();
    pickups_.clear();
    projectiles_.clear();
    slashes_.clear();
    rings_.clear();
    particles_.clear();
    floatTexts_.clear();
    ghosts_.clear();
    collectedStones_.clear();
    defeatedEnemies_.clear();
    stones_ = 0;
    stonesCollected_ = 0;
    kills_ = 0;
    damageTaken_ = 0.0f;
    casts_ = 0;
    dodges_ = 0;
    playTime_ = 0.0;
    altarNearby_ = false;
    altarReadyAnnounced_ = false;
    toastT_ = toastDur_ = 0.0f;
    player_ = Player{};
    cam_.snap(titleCenter_.x, titleCenter_.z, 1.0f, 0.55f, 1.6f);
    cam_.snapFocus(0.0f);
    world_.reset(BASE_WORLD_SEED + runIndex_ * 7919U);
    world_.update(cam_.x, cam_.z, worldTime_);
    consumeWorldSpawns();
}

void Game::beginRun() {
    ++runIndex_;
    enemies_.clear();
    pickups_.clear();
    projectiles_.clear();
    slashes_.clear();
    rings_.clear();
    particles_.clear();
    floatTexts_.clear();
    ghosts_.clear();
    collectedStones_.clear();
    defeatedEnemies_.clear();
    stones_ = 0;
    stonesCollected_ = 0;
    kills_ = 0;
    damageTaken_ = 0.0f;
    casts_ = 0;
    dodges_ = 0;
    dodgeCounter_ = 0;
    ghostTimer_ = 0.0f;
    playTime_ = 0.0;
    player_ = Player{};
    cameraMode_ = CameraMode::Locked;
    helpVisible_ = false;
    altarNearby_ = false;
    altarReadyAnnounced_ = false;
    state_ = ScreenState::Playing;
    rtsCenter_ = player_.pos;
    lockedZoom_ = 1.28f;
    dayClock_ = 7.0f;
    dayNumber_ = 1;
    simSched_ = SimScheduler{};  // reset scheduler for a fresh run

    // --- register deterministic simulation systems in fixed order -------------
    // Order matters: enemies resolve before village (wounds propagate),
    // village before pickups/projectiles/effects/cleanup.
    simSched_.registerSystem(static_cast<uint64_t>(SimSystem::SysEnemy), 10,
        [this](float dt) { updateEnemies(dt); });
    simSched_.registerSystem(static_cast<uint64_t>(SimSystem::SysVillager), 20,
        [this](float dt) { updateVillage(dt); });
    simSched_.registerSystem(static_cast<uint64_t>(SimSystem::SysPickup), 30,
        [this](float dt) { updatePickups(dt); });
    simSched_.registerSystem(static_cast<uint64_t>(SimSystem::SysProjectile), 40,
        [this](float dt) { updateProjectiles(dt); });
    simSched_.registerSystem(static_cast<uint64_t>(SimSystem::SysParticle), 50,
        [this](float dt) { updateEffects(dt); });
    simSched_.registerSystem(static_cast<uint64_t>(SimSystem::SysTerrain), 60,
        [this](float dt) { cleanupEntities(); });

    world_.reset(BASE_WORLD_SEED + runIndex_ * 7919U);
    cam_.snap(player_.pos.x, player_.pos.z, lockedZoom_, 0.92f, 4.4f);
    world_.update(cam_.x, cam_.z, worldTime_);
    consumeWorldSpawns();
    buildVillageRegistry();
    spawnVillagers();
    showToast("Gather 5 Primeval Stones, then offer them at the Spirit Gu Altar.", pal::GoldBright, 4.6f);
    if (audioReady_) audio_.play(Sfx::Click, 0.9f, 0.9f);
}

void Game::toggleCameraMode() {
    if (cameraMode_ == CameraMode::Locked) {
        cameraMode_ = CameraMode::Rts;
        rtsCenter_ = {player_.pos.x, player_.pos.z};
        // Start the free camera where the locked camera currently looks.
        rtsCenter_ = {cam_.x, cam_.z};
        cam_.snap(rtsCenter_.x, rtsCenter_.z, std::max(rtsZoom_, 0.74f), RTS_ZOOM_MIN, RTS_ZOOM_MAX);
        rtsZoom_ = cam_.targetZoom;
        showToast("RTS View  -  WASD / middle-drag pans, wheel zooms, Z/X turns, right-click moves.",
                  pal::Parchment, 3.2f);
    } else {
        cameraMode_ = CameraMode::Locked;
        player_.hasMoveOrder = false;
        showToast("Locked View  -  the camera follows Fang Yuan. Hold right-click to guard, Q for Moonlight Gu.",
                  pal::Parchment, 3.0f);
    }
    if (audioReady_) audio_.play(Sfx::Click, 0.9f, 1.05f);
}

void Game::pauseGame() {
    if (state_ != ScreenState::Playing) return;
    state_ = ScreenState::Paused;
    if (audioReady_) audio_.play(Sfx::Click, 0.8f, 0.9f);
}

void Game::resumeGame() {
    if (state_ != ScreenState::Paused) return;
    state_ = ScreenState::Playing;
    if (audioReady_) audio_.play(Sfx::Click, 0.8f, 1.0f);
}

void Game::showToast(const std::string& text, Color color, float dur, bool big) {
    toastText_ = text;
    toastColor_ = color;
    toastT_ = 0.0f;
    toastDur_ = dur;
    toastBig_ = big;
}

// ============================================================================
// Main update
// ============================================================================

void Game::update(float dt, const InputFrame& in) {
    if (dt <= 0.0f) return;
    mousePos_ = in.mouse;
    uiTime_ += dt;
    if (toastT_ < toastDur_) toastT_ += dt;

    InputFrame fin = in;
    if (in.helpPressed) {
        helpVisible_ = !helpVisible_;
        if (audioReady_) audio_.play(Sfx::Click, 0.9f);
    }
    if (helpVisible_ && in.escapePressed) {
        helpVisible_ = false;
        fin.escapePressed = false;
    }
    fin.helpPressed = false;
    if (helpVisible_) fin.quitPressed = false;

    switch (state_) {
        case ScreenState::Title:
            updateTitle(dt, fin);
            break;
        case ScreenState::Playing:
            if (helpVisible_) {
                // Hold the simulation still while the field manual is open.
                cam_.update(0.0f);
            } else {
                updatePlaying(dt, fin);
            }
            break;
        case ScreenState::Paused:
            updateOverlay(dt, fin);
            break;
        case ScreenState::Victory:
        case ScreenState::Defeat:
            updateOverlay(dt, fin);
            break;
    }
}

void Game::updateTitle(float dt, const InputFrame& in) {
    worldTime_ += static_cast<double>(dt);
    const double t = worldTime_;
    cam_.lookAt(titleCenter_.x + std::cos(t * 0.11) * 1.3,
                titleCenter_.z + std::sin(t * 0.09) * 1.0);
    cam_.setZoom(1.0f + 0.035f * std::sin(static_cast<float>(t) * 0.17f), 0.7f, 1.3f);
    cam_.update(dt);
    world_.update(cam_.x, cam_.z, worldTime_);
    consumeWorldSpawns();
    updateEffects(dt);

    if (helpVisible_) return;
    if (in.confirmPressed || in.attackPressed) {
        beginRun();
        return;
    }
    if (in.escapePressed || in.quitPressed) quitRequested_ = true;
}

void Game::updateOverlay(float dt, const InputFrame& in) {
    const float w = cam_.viewW;
    const float h = cam_.viewH;

    if (state_ == ScreenState::Paused) {
        if (helpVisible_) return;
        if (in.confirmPressed || in.escapePressed || in.pausePressed) {
            resumeGame();
            return;
        }
        if (in.restartPressed) {
            beginRun();
            return;
        }
        if (in.quitPressed) {
            quitRequested_ = true;
            return;
        }
        if (in.attackPressed) {
            if (pauseResumeRect(w, h).contains(in.mouse)) {
                resumeGame();
            } else if (pauseRestartRect(w, h).contains(in.mouse)) {
                beginRun();
            } else if (pauseQuitRect(w, h).contains(in.mouse)) {
                quitRequested_ = true;
            }
        }
        return;
    }

    // Victory / Defeat: keep the world breathing behind the result panel.
    worldTime_ += static_cast<double>(dt);
    updateEffects(dt);
    if (cameraMode_ == CameraMode::Rts) {
        cam_.lookAt(rtsCenter_.x, rtsCenter_.z);
        cam_.setZoom(rtsZoom_, RTS_ZOOM_MIN, RTS_ZOOM_MAX);
    } else {
        cam_.lookAt(player_.pos.x, player_.pos.z);
        cam_.setZoom(lockedZoom_ + 0.05f + 0.025f * static_cast<float>(std::sin(worldTime_ * 0.7)),
                     0.9f, 1.6f);
    }
    cam_.update(dt);
    world_.update(cam_.x, cam_.z, worldTime_);
    consumeWorldSpawns();

    if (helpVisible_) return;
    if (in.confirmPressed || in.restartPressed) {
        beginRun();
        return;
    }
    if (in.escapePressed) {
        resetTitle();
        return;
    }
    if (in.quitPressed) {
        quitRequested_ = true;
        return;
    }
    if (in.attackPressed) {
        if (endPrimaryRect(w, h).contains(in.mouse)) {
            beginRun();
        } else if (endSecondaryRect(w, h).contains(in.mouse)) {
            resetTitle();
        }
    }
}

// ============================================================================
// Debug / harness hooks
// ============================================================================

void Game::debugSetPlayer(double x, double z) {
    player_.pos = {x, z};
    player_.vel = {0.0f, 0.0f};
    player_.push = {0.0f, 0.0f};
    player_.rolling = false;
    player_.rollT = 0.0f;
    player_.hasMoveOrder = false;
    if (cameraMode_ == CameraMode::Rts) {
        rtsCenter_ = {x, z};
        cam_.snap(x, z, rtsZoom_, RTS_ZOOM_MIN, RTS_ZOOM_MAX);
    } else {
        cam_.snap(x, z, lockedZoom_, 0.9f, 1.6f);
    }
    world_.update(cam_.x, cam_.z, worldTime_);
    consumeWorldSpawns();
}

void Game::debugSpawnEnemyAt(double x, double z, int variant) { spawnEnemyAt({x, z}, variant); }

void Game::spawnEnemyAt(D2 pos, int variant, bool tide) {
    Enemy e;
    e.nodeId = 0;
    e.chunkKey = 0;
    e.fromChunk = false;
    e.pos = pos;
    e.home = pos;
    e.tide = tide;
    configureEnemy(e, variant == 1 ? 1 : 2);
    const D2 to{player_.pos.x - e.pos.x, player_.pos.z - e.pos.z};
    e.facing = dangle(to);
    e.animT = static_cast<float>((std::fabs(pos.x) + std::fabs(pos.z)) * 1.7);
    enemies_.push_back(e);
}

void Game::debugRestorePlayer() {
    player_.hp = player_.maxHp;
    player_.essence = player_.maxEssence;
    player_.stamina = player_.maxStamina;
    player_.invuln = 0.0f;
    player_.hurtFlash = 0.0f;
    player_.rolling = false;
    player_.rollT = 0.0f;
    player_.rollCooldown = 0.0f;
    player_.attackCooldown = 0.0f;
    player_.castCooldown = 0.0f;
    player_.vel = {0.0f, 0.0f};
    player_.push = {0.0f, 0.0f};
    player_.staminaDelay = 0.0f;
    player_.essenceDelay = 0.0f;
}

// ============================================================================
// Playing update
// ============================================================================

D2 Game::aimPointFromInput(const InputFrame& in) const {
    return cam_.groundAt(in.mouse, cameraMode_ == CameraMode::Locked ? 0.8 : 0.0);
}

bool Game::blockedAt(double x, double z) const {
    return blockedCircle(world_, x, z, 0.0);
}

void Game::updatePlaying(float dt, const InputFrame& in) {
    if (in.pausePressed || in.escapePressed) {
        pauseGame();
        return;
    }
    playTime_ += static_cast<double>(dt);
    worldTime_ += static_cast<double>(dt);
    dayClock_ += dt * (24.0f / DAY_LENGTH_SECONDS);
    if (dayClock_ >= 24.0f) {
        dayClock_ -= 24.0f;
        ++dayNumber_;
    }

    const D2 aim = aimPointFromInput(in);
    if (in.toggleCameraPressed) toggleCameraMode();

    updateCamera(dt, in, aim);
    updatePlayer(dt, in, aim);
    // Deterministic simulation systems run in fixed scheduler order.
    simSched_.tick(dt);
    if (state_ != ScreenState::Playing) return;
    world_.update(cam_.x, cam_.z, worldTime_);
    consumeWorldSpawns();

    const D2 altarPos{ALTAR_X, ALTAR_Z};
    altarNearby_ = ddist(player_.pos, altarPos) < ALTAR_INTERACT_RANGE;
    merchantNearby_ = false;
    for (const Villager& v : villagers_) {
        if (v.merchant && ddist(player_.pos, v.pos) < 2.4) {
            merchantNearby_ = true;
            break;
        }
    }
    pavilionNearby_ =
        treasuryIdx_ >= 0 &&
        ddist(player_.pos, villageBuildings_[static_cast<size_t>(treasuryIdx_)].door) < 3.9;
    nearestVillager_ = -1;
    {
        float best = 2.2f;
        for (size_t i = 0; i < villagers_.size(); ++i) {
            if (villagers_[i].inside) continue;
            const float d = static_cast<float>(ddist(player_.pos, villagers_[i].pos));
            if (d < best) {
                best = d;
                nearestVillager_ = static_cast<int>(i);
            }
        }
    }
    if (in.interactPressed) tryInteract();
    if (state_ != ScreenState::Playing) return;

    if (stones_ >= STONES_NEEDED && !altarReadyAnnounced_) {
        altarReadyAnnounced_ = true;
        showToast("Five stones. Carry them to the Spirit Gu Altar.", pal::GoldBright, 3.4f);
    }
}

uint64_t Game::stateHash() const {
    SimHasher h;
    h.val(BASE_WORLD_SEED + runIndex_ * 7919U);
    h.val(static_cast<uint32_t>(dayNumber_));
    h.val(dayClock_);
    h.val(stones_);
    h.val(kills_);
    h.val(damageTaken_);
    h.val(casts_);
    h.val(dodges_);
    h.val(static_cast<uint32_t>(player_.hp * 100.0f));
    h.val(static_cast<uint32_t>(player_.stamina * 100.0f));
    h.val(static_cast<uint32_t>(player_.essence * 100.0f));
    h.val(player_.pos.x);
    h.val(player_.pos.z);
    h.val(player_.facing);
    h.val(static_cast<uint32_t>(enemies_.size()));
    for (const Enemy& e : enemies_) {
        h.val(e.pos.x);
        h.val(e.pos.z);
        h.val(e.hp);
        h.val(static_cast<uint32_t>(e.state));
        h.val(e.alive ? 1 : 0);
    }
    h.val(static_cast<uint32_t>(villagers_.size()));
    for (const Villager& v : villagers_) {
        h.val(v.pos.x);
        h.val(v.pos.z);
        h.val(v.hp);
        h.val(v.loyalty);
        h.val(v.hungry ? 1 : 0);
        h.val(v.wounded ? 1 : 0);
        h.val(v.unpaid ? 1 : 0);
        h.val(static_cast<uint32_t>(v.role));
    }
    h.val(world_.propCount());
    h.val(static_cast<uint32_t>(world_.loadedChunks()));
    return h.finish();
}

void Game::updateCamera(float dt, const InputFrame& in, D2 aimPoint) {
    // Smooth view rotation: Z / X keys, or middle-drag in Locked view.
    if (std::fabs(in.rotateAxis) > 0.01f) cam_.rotate(in.rotateAxis * 2.3f * dt);

    // Frame the camera around the terrace currently being viewed.
    const D2 focus = (cameraMode_ == CameraMode::Locked) ? player_.pos : rtsCenter_;
    cam_.focusHeight(world_.groundHeight(focus.x, focus.z));

    if (cameraMode_ == CameraMode::Locked) {
        if (in.mmbHeld && std::fabs(in.mouseDelta.x) > 1e-3f) cam_.rotate(in.mouseDelta.x * 0.006f);
        if (std::fabs(in.wheel) > 1e-4f) {
            // Multiplicative zoom: each notch feels the same at any depth.
            lockedZoom_ = clampf(lockedZoom_ * std::exp(in.wheel * 0.10f), 0.92f, 4.4f);
        }
        D2 to{aimPoint.x - player_.pos.x, aimPoint.z - player_.pos.z};
        const float dist = dlen(to);
        D2 target = player_.pos;
        if (dist > 0.05f) {
            // Look-ahead stays roughly constant in pixels as the lens gets closer.
            const float look = std::min(dist, 5.5f) * 0.13f * clampf(1.28f / lockedZoom_, 0.30f, 1.0f);
            const float inv = look / dist;
            target.x += to.x * inv;
            target.z += to.z * inv;
        }
        cam_.lookAt(target.x, target.z);
        cam_.setZoom(lockedZoom_, 0.92f, 4.4f);
    } else {
        if (std::fabs(in.wheel) > 1e-4f) {
            rtsZoom_ = clampf(rtsZoom_ * std::exp(in.wheel * 0.10f), RTS_ZOOM_MIN, RTS_ZOOM_MAX);
        }
        const float mag = std::min(1.0f, std::sqrt(in.moveX * in.moveX + in.moveY * in.moveY));
        if (mag > 0.01f) {
            const D2 dir = cam_.screenDirToWorld(in.moveX, in.moveY);
            const float speed = 15.5f / std::max(0.55f, rtsZoom_);
            rtsCenter_.x += dir.x * static_cast<double>(speed * mag * dt);
            rtsCenter_.z += dir.z * static_cast<double>(speed * mag * dt);
        }
        if (in.mmbHeld && (std::fabs(in.mouseDelta.x) + std::fabs(in.mouseDelta.y)) > 1e-3f) {
            const D2 a = cam_.groundAt(in.mouse, 0.0);
            const D2 b = cam_.groundAt(in.mouse - in.mouseDelta, 0.0);
            rtsCenter_.x -= (a.x - b.x);
            rtsCenter_.z -= (a.z - b.z);
        }
        rtsCenter_.x = std::clamp(rtsCenter_.x, -20000.0, 20000.0);
        rtsCenter_.z = std::clamp(rtsCenter_.z, -20000.0, 20000.0);
        cam_.lookAt(rtsCenter_.x, rtsCenter_.z);
        cam_.setZoom(rtsZoom_, RTS_ZOOM_MIN, RTS_ZOOM_MAX);
    }
    cam_.update(dt);
}

void Game::updatePlayer(float dt, const InputFrame& in, D2 aimPoint) {
    Player& pl = player_;

    // --- timers & regeneration ---------------------------------------------
    pl.animT += dt;
    pl.attackCooldown = std::max(0.0f, pl.attackCooldown - dt);
    pl.castCooldown = std::max(0.0f, pl.castCooldown - dt);
    pl.rollCooldown = std::max(0.0f, pl.rollCooldown - dt);
    pl.invuln = std::max(0.0f, pl.invuln - dt);
    pl.hurtFlash = std::max(0.0f, pl.hurtFlash - dt * 3.0f);
    pl.staminaDelay = std::max(0.0f, pl.staminaDelay - dt);
    pl.essenceDelay = std::max(0.0f, pl.essenceDelay - dt);
    pl.guardBreakT = std::max(0.0f, pl.guardBreakT - dt);
    pl.blockFlash = std::max(0.0f, pl.blockFlash - dt * 4.0f);
    if (pl.attackAnim > 0.0f) pl.attackAnim = std::max(0.0f, pl.attackAnim - dt);

    // --- guard (hold RMB in Locked view) --------------------------------------
    if (in.blockHeld && cameraMode_ == CameraMode::Locked && !pl.rolling && pl.guardBreakT <= 0.0f) {
        if (!pl.blocking) pl.blockT = 0.0f;
        pl.blocking = true;
        pl.blockT += dt;
    } else {
        pl.blocking = false;
        pl.blockT = 0.0f;
    }

    if (pl.staminaDelay <= 0.0f) {
        pl.stamina = std::min(pl.maxStamina, pl.stamina + (pl.blocking ? 27.0f * 0.45f : 27.0f) * dt);
    }
    if (pl.essenceDelay <= 0.0f) pl.essence = std::min(pl.maxEssence, pl.essence + 8.5f * dt);

    // --- knockback ------------------------------------------------------------
    if (std::fabs(pl.push.x) + std::fabs(pl.push.y) > 0.02f) {
        moveWithSlide(world_, pl.pos, static_cast<double>(pl.push.x * dt),
                      static_cast<double>(pl.push.y * dt), PLAYER_RADIUS * 0.8);
        const float decay = std::exp(-10.0f * dt);
        pl.push.x *= decay;
        pl.push.y *= decay;
    } else {
        pl.push = {0.0f, 0.0f};
    }

    // --- RTS right-click move order ------------------------------------------
    if (cameraMode_ == CameraMode::Rts && in.rmbPressed) {
        const D2 target = cam_.groundAt(in.mouse, 0.0);
        if (blockedCircle(world_, target.x, target.z, PLAYER_RADIUS)) {
            showToast("Fang Yuan cannot walk there.", pal::PaperDim, 1.5f);
            if (audioReady_) audio_.play(Sfx::Deny, 0.7f);
            addRing(target, 0.12f, 0.55f, 0.28f, 0.0f, fade(pal::Cinnabar, 0.7f), 0.05f, 0.07);
        } else {
            pl.hasMoveOrder = true;
            pl.moveTarget = target;
            pl.orderAge = 0.0f;
            addRing(target, 0.15f, 1.0f, 0.42f, 0.0f, fade(pal::Jade, 0.9f), 0.06f, 0.07);
            addRing(target, 0.05f, 0.5f, 0.32f, 0.05f, fade(pal::MoonWhite, 0.85f), 0.045f, 0.07);
            if (audioReady_) audio_.play(Sfx::Click, 0.6f, 1.15f);
        }
    }

    // --- actions ----------------------------------------------------------------
    if (in.dodgePressed) doDodge(in);
    if (!pl.rolling && !pl.blocking) {
        if (in.attackPressed || in.attackHeld) doAttack(aimPoint);
        if (in.castPressed || in.castHeld) doCast(aimPoint, in.castPressed);
    }

    // --- rolling along the Bezier dodge path ------------------------------------
    if (pl.rolling) {
        pl.rollT += dt;
        const float u = clamp01(pl.rollT / pl.rollDur);
        const D2 target = pl.rollPath.at(easeInOutSine(u));
        const double dx = target.x - pl.pos.x;
        const double dz = target.z - pl.pos.z;
        if (std::fabs(dx) + std::fabs(dz) > 1e-5) {
            moveWithSlide(world_, pl.pos, dx, dz, PLAYER_RADIUS * 0.78);
        }
        pl.vel = {0.0f, 0.0f};
        pl.facing = pl.rollDir;
        pl.moving = true;
        pl.stepPhase += dt * 19.0f;

        ghostTimer_ -= dt;
        if (ghostTimer_ <= 0.0f) {
            ghostTimer_ = 0.045f;
            addGhost(pl.pos, pl.facing, pl.rollSign * 0.60f * std::sin(PI * u),
                     0.34f * (1.0f - 0.55f * u));
        }
        if (u >= 1.0f) {
            pl.rolling = false;
            pl.rollT = 0.0f;
            addRing(pl.pos, 0.2f, 1.0f, 0.28f, 0.0f, fade(pal::Moon, 0.55f), 0.05f, 0.06);
            addParticles(pl.pos, 0.12, 5, pal::SoilLight, 1.2f, 0.32f, 0.05f, 3.0f, 0.8f);
        }
        return;
    }

    // --- directional movement ---------------------------------------------------
    V2 targetVel{0.0f, 0.0f};
    bool inputMoving = false;
    if (cameraMode_ == CameraMode::Locked) {
        const float mag = std::min(1.0f, std::sqrt(in.moveX * in.moveX + in.moveY * in.moveY));
        if (mag > 0.02f) {
            const D2 d = cam_.screenDirToWorld(in.moveX, in.moveY);
            targetVel = {static_cast<float>(d.x) * PLAYER_SPEED * mag,
                         static_cast<float>(d.z) * PLAYER_SPEED * mag};
            inputMoving = true;
            pl.hasMoveOrder = false;
        }
    }
    if (!inputMoving && pl.hasMoveOrder) {
        const D2 to{pl.moveTarget.x - pl.pos.x, pl.moveTarget.z - pl.pos.z};
        const float dist = dlen(to);
        if (dist < 0.28f) {
            pl.hasMoveOrder = false;
        } else {
            const float inv = 1.0f / dist;
            const float mag = std::min(1.0f, dist / 1.1f);
            targetVel = {static_cast<float>(to.x * inv) * PLAYER_SPEED * 0.94f * mag,
                         static_cast<float>(to.z * inv) * PLAYER_SPEED * 0.94f * mag};
        }
        pl.orderAge += dt;
    }

    if (pl.blocking) {
        // A raised guard is a stance: slow shuffle, no sprinting.
        targetVel.x *= 0.42f;
        targetVel.y *= 0.42f;
    }

    const bool wantsMove = (std::fabs(targetVel.x) + std::fabs(targetVel.y)) > 0.05f;
    const float rate = wantsMove ? 16.0f : 21.0f;
    pl.vel.x = damp(pl.vel.x, targetVel.x, rate, dt);
    pl.vel.y = damp(pl.vel.y, targetVel.y, rate, dt);

    const float speed = length(pl.vel);
    if (speed > 0.35f) {
        moveWithSlide(world_, pl.pos, static_cast<double>(pl.vel.x * dt),
                      static_cast<double>(pl.vel.y * dt), PLAYER_RADIUS);
    }
    pl.moving = speed > 0.45f;
    if (pl.moving) {
        const float prevPhase = pl.stepPhase;
        pl.stepPhase += dt * (5.0f + speed * 1.05f);
        if (std::floor(prevPhase / PI) != std::floor(pl.stepPhase / PI)) {
            // a soft puff of dust at each footfall
            addParticles(pl.pos, 0.06, 2, fade(pal::SoilLight, 0.85f), 0.7f, 0.34f, 0.05f, 1.0f, 0.5f);
        }
    }

    // --- facing -------------------------------------------------------------------
    // Facing intent depends on state:
    //   * blocking   -> face aim point (guard toward threat)
    //   * attacking  -> face attack direction
    //   * moving     -> face movement direction
    //   * idle       -> keep current facing; do NOT spin to follow the mouse.
    // The mouse aim point is only an active intent, not an idle tracker.
    float want = pl.facing;
    if (pl.blocking) {
        const D2 ad{aimPoint.x - pl.pos.x, aimPoint.z - pl.pos.z};
        if (dlen(ad) > 0.4f) want = dangle(ad);
    } else if (pl.attackAnim > 0.0f) {
        want = pl.attackDir;
    } else if (pl.moving) {
        want = std::atan2(pl.vel.y, pl.vel.x);
    }
    // else: idle -> want = pl.facing (no change, no mouse-following spin)
    pl.facing = dampAngle(pl.facing, want, 17.0f, dt);

    // --- visual-facing spring (presentation only) -----------------------------
    // Critically damped spring so the puppet's shown orientation lags slightly
    // behind gameplay facing, giving rotation a weighted, physical feel.
    const float faceRate = 11.0f;
    const float faceDelta = angleDelta(pl.faceVisual, pl.facing);
    const float x = faceRate * dt;
    const float expTerm = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
    const float temp = (pl.faceVel + faceRate * faceDelta) * dt;
    pl.faceVel = (pl.faceVel - faceRate * temp) * expTerm;
    pl.faceVisual = pl.facing - (faceDelta + temp) * expTerm;
    if ((faceDelta > 0.0f) == (pl.faceVisual > pl.facing)) pl.faceVisual = pl.facing;

    // Turn banking: lean into turns proportional to facing change rate.
    const float faceSpeed = std::fabs(faceDelta) / std::max(0.001f, dt);
    pl.leanAmt = damp(pl.leanAmt, faceSpeed * 0.18f, 8.0f, dt);
}

void Game::doAttack(D2 aimPoint) {
    Player& pl = player_;
    if (pl.attackCooldown > 0.0f || pl.rolling) return;
    pl.attackCooldown = ATTACK_COOLDOWN;
    pl.attackAnimDur = 0.28f;
    pl.attackAnim = pl.attackAnimDur;

    const D2 dv{aimPoint.x - pl.pos.x, aimPoint.z - pl.pos.z};
    const float aimAng = dlen(dv) > 0.05f ? dangle(dv) : pl.facing;
    pl.attackDir = aimAng;
    pl.facing = aimAng;
    ++pl.attackSerial;

    // Every swing costs stamina; out of breath, the sabre still moves but cuts shallow.
    float swingDamage = ATTACK_DAMAGE;
    if (pl.stamina >= ATTACK_STAMINA) {
        pl.stamina -= ATTACK_STAMINA;
        pl.staminaDelay = std::max(pl.staminaDelay, 0.55f);
    } else {
        swingDamage *= 0.6f;
    }

    bool any = false;
    for (Enemy& e : enemies_) {
        if (!e.alive) continue;
        const D2 to{e.pos.x - pl.pos.x, e.pos.z - pl.pos.z};
        const float dist = dlen(to);
        if (dist > ATTACK_RANGE + e.radius) continue;
        const float ang = dangle(to);
        const float allowance = ATTACK_HALF_ARC + (dist < 1.15f ? 1.1f : 0.0f);
        if (std::fabs(angleDelta(pl.attackDir, ang)) > allowance) continue;
        damageEnemy(e, swingDamage, pl.pos, 6.2f, false);
        any = true;
    }

    addSlash(pl.pos, pl.attackDir, ATTACK_RANGE, ATTACK_HALF_ARC, 0.30f, 0.46f, 0.86f, pal::MoonWhite);
    addSlash(pl.pos, pl.attackDir, ATTACK_RANGE * 0.95f, ATTACK_HALF_ARC * 0.92f, 0.34f, 0.17f,
             0.86f, fade(pal::GoldBright, 0.95f));
    addParticles(D2{pl.pos.x + std::cos(pl.attackDir) * 1.5, pl.pos.z + std::sin(pl.attackDir) * 1.5},
                 0.5, 3, fade(pal::MoonWhite, 0.8f), 1.6f, 0.22f, 0.04f, 2.0f, 1.0f);
    if (any) cam_.addShake(3.2f);
    if (audioReady_) audio_.play(Sfx::Slash, 0.95f, 1.0f + 0.06f * static_cast<float>(pl.attackSerial & 1U));
}

void Game::doCast(D2 aimPoint, bool announceMistake) {
    Player& pl = player_;
    if (pl.castCooldown > 0.0f || pl.rolling) return;
    if (pl.essence < CAST_COST) {
        if (announceMistake) {
            showToast("Not enough primeval essence.", pal::Moon, 1.6f);
            if (audioReady_) audio_.play(Sfx::Deny, 0.8f);
        }
        return;
    }
    const D2 to{aimPoint.x - pl.pos.x, aimPoint.z - pl.pos.z};
    const float rawDist = dlen(to);
    const D2 dir = rawDist > 0.05f ? D2{to.x / rawDist, to.z / rawDist} : dfromAngle(pl.facing);
    const float dist = clampf(rawDist, 2.8f, 12.5f);
    const D2 target{pl.pos.x + dir.x * dist, pl.pos.z + dir.z * dist};
    const D2 start{pl.pos.x + dir.x * 0.8, pl.pos.z + dir.z * 0.8};
    const float side = ((casts_ & 1) == 0 ? 1.0f : -1.0f) * 0.9f;
    const D2 nrm = dperp(dir);

    Projectile pr;
    pr.path.p0 = start;
    pr.path.p1 = {start.x + dir.x * dist * 0.32 + nrm.x * side * 1.1,
                  start.z + dir.z * dist * 0.32 + nrm.z * side * 1.1};
    pr.path.p2 = {target.x - dir.x * dist * 0.24 - nrm.x * side * 0.75,
                  target.z - dir.z * dist * 0.24 - nrm.z * side * 0.75};
    pr.path.p3 = target;
    pr.dur = 0.42f + dist * 0.032f;
    pr.height = 1.6f;
    pr.radius = 0.95f;
    pr.damage = 34.0f;
    pr.t = 0.0f;
    pr.trailTimer = 0.0f;
    pr.alive = true;
    projectiles_.push_back(pr);

    pl.essence -= CAST_COST;
    pl.essenceDelay = 0.9f;
    pl.castCooldown = CAST_COOLDOWN;
    pl.attackAnimDur = 0.30f;
    pl.attackAnim = 0.30f;
    pl.attackDir = dangle(dir);
    pl.facing = pl.attackDir;
    ++casts_;

    const D2 hand{pl.pos.x + dir.x * 0.75, pl.pos.z + dir.z * 0.75};
    addRing(hand, 0.12f, 1.05f, 0.36f, 0.0f, fade(pal::Moon, 0.85f), 0.055f, 0.8);
    addRing(pl.pos, 0.25f, 1.45f, 0.42f, 0.0f, fade(pal::Jade, 0.55f), 0.05f, 0.06);
    addParticles(hand, 1.2, 10, pal::Moon, 2.2f, 0.40f, 0.055f, 2.0f, 1.8f);
    cam_.addShake(1.2f);
    if (audioReady_) audio_.play(Sfx::Cast, 0.95f, 1.0f + 0.03f * static_cast<float>(casts_ & 3));
}

void Game::doDodge(const InputFrame& in) {
    Player& pl = player_;
    if (pl.rolling || pl.rollCooldown > 0.0f) return;
    if (pl.stamina < DODGE_COST) {
        showToast("Too winded to dodge.", pal::Parchment, 1.4f);
        if (audioReady_) audio_.play(Sfx::Deny, 0.7f);
        return;
    }

    D2 dir = dfromAngle(pl.facing);
    if (cameraMode_ == CameraMode::Locked &&
        (std::fabs(in.moveX) + std::fabs(in.moveY)) > 0.05f) {
        dir = cam_.screenDirToWorld(in.moveX, in.moveY);
    } else if (pl.hasMoveOrder) {
        const D2 to{pl.moveTarget.x - pl.pos.x, pl.moveTarget.z - pl.pos.z};
        if (dlen(to) > 0.2f) dir = dnormalized(to);
    }

    pl.stamina -= DODGE_COST;
    pl.staminaDelay = 0.70f;
    pl.rollCooldown = 0.55f;
    pl.rolling = true;
    pl.rollT = 0.0f;
    pl.rollDur = ROLL_DURATION;
    pl.rollDir = dangle(dir);
    pl.rollSign = (dodgeCounter_++ % 2 == 0) ? 1.0f : -1.0f;
    pl.hasMoveOrder = false;

    const D2 nrm = dperp(dir);
    pl.rollPath.p0 = pl.pos;
    pl.rollPath.p1 = {pl.pos.x + dir.x * 1.55 + nrm.x * 0.55 * pl.rollSign,
                      pl.pos.z + dir.z * 1.55 + nrm.z * 0.55 * pl.rollSign};
    pl.rollPath.p2 = {pl.pos.x + dir.x * 2.75 - nrm.x * 0.42 * pl.rollSign,
                      pl.pos.z + dir.z * 2.75 - nrm.z * 0.42 * pl.rollSign};
    pl.rollPath.p3 = {pl.pos.x + dir.x * 3.6, pl.pos.z + dir.z * 3.6};

    pl.invuln = std::max(pl.invuln, pl.rollDur + 0.05f);
    pl.attackCooldown = std::max(pl.attackCooldown, 0.10f);
    ghostTimer_ = 0.0f;
    ++dodges_;

    addParticles(pl.pos, 0.10, 7, pal::SoilLight, 1.9f, 0.38f, 0.055f, 3.0f, 1.0f);
    addRing(pl.pos, 0.2f, 0.9f, 0.26f, 0.0f, fade(pal::Moon, 0.45f), 0.045f, 0.06);
    if (audioReady_) audio_.play(Sfx::Dodge, 0.9f, 1.0f + 0.05f * static_cast<float>(dodgeCounter_ & 1));
}

// ============================================================================
// Enemies
// ============================================================================

void Game::updateEnemies(float dt) {
    Player& pl = player_;

    for (Enemy& e : enemies_) {
        if (!e.alive) {
            e.deathT += dt;
            e.animT += dt;
            continue;
        }
        e.animT += dt;
        e.hitFlash = std::max(0.0f, e.hitFlash - dt * 5.0f);

        // Knockback impulse.
        if (std::fabs(e.knock.x) + std::fabs(e.knock.y) > 0.05f) {
            moveWithSlide(world_, e.pos, static_cast<double>(e.knock.x * dt),
                          static_cast<double>(e.knock.y * dt), e.radius * 0.8);
            const float decay = std::exp(-8.5f * dt);
            e.knock.x *= decay;
            e.knock.y *= decay;
        } else {
            e.knock = {0.0f, 0.0f};
        }

        // Nearest vulnerable target: the player, or a villager in the open.
        // The player is prioritised while close (they look like the bigger threat).
        D2 targetPos = pl.pos;
        Villager* targetVillager = nullptr;
        float targetDist = static_cast<float>(ddist(e.pos, pl.pos));
        if (targetDist > 4.0f) {
            for (Villager& v : villagers_) {
                if (v.inside || v.wounded) continue;
                const float d = static_cast<float>(ddist(e.pos, v.pos));
                if (d < targetDist) {
                    targetDist = d;
                    targetPos = v.pos;
                    targetVillager = &v;
                }
            }
        }
        const D2 to{targetPos.x - e.pos.x, targetPos.z - e.pos.z};
        const float dist = targetDist;
        const D2 dir = dist > 1e-4f ? D2{to.x / dist, to.z / dist} : D2{1.0, 0.0};
        const float faceTarget = std::atan2(to.z, to.x);
        auto setState = [&e](EnemyState s) {
            e.state = s;
            e.stateT = 0.0f;
        };

        switch (e.state) {
            case EnemyState::Idle: {
                e.aggro = 0.0f;
                if (dist < 9.5f) {
                    setState(EnemyState::Chase);
                    break;
                }
                // Idle guard sway so stationary foes never look frozen.
                const float homeAng = std::atan2(e.home.z, e.home.x) + 0.9f;
                const float wander = homeAng + std::sin(e.animT * 0.45f + e.home.x) * 0.7f;
                e.facing = dampAngle(e.facing, wander, 1.8f, dt);
                break;
            }
            case EnemyState::Chase: {
                e.aggro = 1.0f;
                if (dist > 17.0f) {
                    setState(EnemyState::Idle);
                    break;
                }
                e.facing = dampAngle(e.facing, faceTarget, 10.0f, dt);
                const float stopDist = e.attackRange * 0.86f;
                if (dist > stopDist) {
                    const float sp = e.speed * clamp01((dist - stopDist) / 0.8f + 0.35f);
                    moveWithSlide(world_, e.pos, dir.x * static_cast<double>(sp * dt),
                                  dir.z * static_cast<double>(sp * dt), e.radius * 0.8);
                }
                if (dist <= e.attackRange) {
                    setState(EnemyState::Windup);
                    e.attackDir = faceTarget;
                }
                break;
            }
            case EnemyState::Windup: {
                e.stateT += dt;
                // Brief tracking, then the direction locks and the telegraph is honest.
                if (e.stateT < e.windupDur * 0.35f) {
                    e.attackDir = dampAngle(e.attackDir, faceTarget, 7.5f, dt);
                }
                if (e.stateT >= e.windupDur) {
                    const D2 pto{targetPos.x - e.pos.x, targetPos.z - e.pos.z};
                    const float pd = dlen(pto);
                    const float pAng = pd > 1e-4f ? std::atan2(pto.z, pto.x) : e.attackDir;
                    const bool inCone = std::fabs(angleDelta(e.attackDir, pAng)) < 1.0f;
                    const bool wouldHit = (pd <= e.hitRange && inCone) || pd <= 1.15f;
                    bool parried = false;
                    if (wouldHit) {
                        if (targetVillager != nullptr) {
                            hurtVillager(*targetVillager, e.damage);
                        } else if (pl.rolling || pl.invuln > 0.0f) {
                            addFloatText(pl.pos, 2.2f, "Evaded", pal::Moon, 0.75f, 18.0f);
                        } else {
                            parried = hurtPlayer(e.damage, e.pos, &e);
                        }
                    }
                    if (!parried) {
                        setState(EnemyState::Strike);
                        addSlash(e.pos, e.attackDir, e.hitRange * 0.9f, 0.82f, 0.22f, 0.28f, 0.72f,
                                 e.variant == 1 ? fade(pal::Cinnabar, 0.92f) : fade(pal::Blood, 0.92f));
                        if (audioReady_) audio_.play(Sfx::Slash, 0.32f, 0.62f);
                    }
                    if (state_ != ScreenState::Playing) return;
                }
                break;
            }
            case EnemyState::Strike: {
                e.stateT += dt;
                const D2 ad = dfromAngle(e.attackDir);
                const double lunge = (e.variant == 1 ? 3.3 : 2.3) * static_cast<double>(dt);
                moveWithSlide(world_, e.pos, ad.x * lunge, ad.z * lunge, e.radius * 0.8);
                if (e.stateT >= e.strikeDur) setState(EnemyState::Recover);
                break;
            }
            case EnemyState::Recover: {
                e.stateT += dt;
                if (e.stateT >= e.recoverDur) {
                    setState(dist < 11.0f ? EnemyState::Chase : EnemyState::Idle);
                }
                break;
            }
            case EnemyState::Dead:
                break;
        }

        if (e.state == EnemyState::Windup || e.state == EnemyState::Strike ||
            e.state == EnemyState::Recover) {
            e.facing = dampAngle(e.facing, e.attackDir, 14.0f, dt);
        }
    }

    // Pairwise separation so packs fan out instead of stacking.
    const int n = static_cast<int>(enemies_.size());
    for (int i = 0; i < n; ++i) {
        Enemy& a = enemies_[static_cast<size_t>(i)];
        if (!a.alive) continue;
        for (int j = i + 1; j < n; ++j) {
            Enemy& b = enemies_[static_cast<size_t>(j)];
            if (!b.alive) continue;
            const D2 d{b.pos.x - a.pos.x, b.pos.z - a.pos.z};
            const float len = dlen(d);
            const float minLen = a.radius + b.radius + 0.2f;
            if (len >= minLen || len < 1e-4f) continue;
            const float push = (minLen - len) * 0.5f;
            const D2 pdir{d.x / len, d.z / len};
            moveWithSlide(world_, a.pos, -pdir.x * push, -pdir.z * push, a.radius * 0.8);
            moveWithSlide(world_, b.pos, pdir.x * push, pdir.z * push, b.radius * 0.8);
        }
        // Never let a living enemy stand inside the player.
        const D2 d{pl.pos.x - a.pos.x, pl.pos.z - a.pos.z};
        const float len = dlen(d);
        const float minLen = a.radius + 0.5f;
        if (len < minLen && len > 1e-4f) {
            const float push = minLen - len;
            moveWithSlide(world_, a.pos, -d.x / len * push, -d.z / len * push, a.radius * 0.8);
        }
    }
}

bool Game::hurtPlayer(float dmg, D2 sourcePos, Enemy* attacker) {
    if (state_ != ScreenState::Playing) return false;
    Player& pl = player_;
    if (pl.invuln > 0.0f || pl.rolling) return false;

    // --- guard resolution -----------------------------------------------------
    float finalDmg = dmg;
    float knock = 7.5f;
    bool guarded = false;
    if (pl.blocking && pl.guardBreakT <= 0.0f) {
        const D2 toSource{sourcePos.x - pl.pos.x, sourcePos.z - pl.pos.z};
        const bool frontal = dlen(toSource) < 1e-4f ||
                             std::fabs(angleDelta(pl.facing, dangle(toSource))) < 1.15f;
        if (frontal && pl.blockT <= PARRY_WINDOW) {
            // Perfect guard: no stamina, no damage, the attacker is staggered.
            pl.blockFlash = 1.0f;
            pl.invuln = 0.30f;
            pl.staminaDelay = 0.35f;
            addFloatText(pl.pos, 2.35f, "Parry", pal::GoldBright, 0.9f, 23.0f);
            addRing(pl.pos, 0.25f, 1.8f, 0.34f, 0.0f, fade(pal::GoldBright, 0.95f), 0.06f, 0.06);
            addRing(pl.pos, 0.10f, 0.9f, 0.22f, 0.04f, fade(pal::MoonWhite, 0.9f), 0.05f, 0.06);
            addParticles(pl.pos, 1.2, 12, pal::GoldBright, 3.2f, 0.40f, 0.05f, 4.0f, 1.8f);
            cam_.addShake(3.4f);
            if (audioReady_) audio_.play(Sfx::Hit, 1.0f, 1.35f);
            if (attacker != nullptr) {
                attacker->state = EnemyState::Recover;
                attacker->stateT = -0.55f;  // longer stagger than a normal recovery
                const D2 away = dnormalized(attacker->pos - pl.pos, D2{1.0, 0.0});
                attacker->knock.x += static_cast<float>(away.x) * 7.0f;
                attacker->knock.y += static_cast<float>(away.z) * 7.0f;
                attacker->hitFlash = 1.0f;
            }
            return true;
        }
        if (frontal) {
            const float staminaCost = dmg * 1.45f;
            if (pl.stamina >= staminaCost) {
                pl.stamina -= staminaCost;
                pl.staminaDelay = 0.65f;
                pl.blockFlash = 0.7f;
                guarded = true;
                finalDmg = std::max(1.0f, dmg * 0.12f);
                knock = 2.6f;
            } else {
                // Guard break: the hit lands in full and the arms go numb.
                pl.guardBreakT = 0.85f;
                pl.blocking = false;
                pl.blockT = 0.0f;
                pl.stamina = 0.0f;
                showToast("Guard broken!", pal::Cinnabar, 1.4f);
                addRing(pl.pos, 0.2f, 1.6f, 0.40f, 0.0f, fade(pal::Cinnabar, 0.85f), 0.07f, 0.06);
                addParticles(pl.pos, 1.1, 10, pal::Cinnabar, 2.8f, 0.4f, 0.06f, 5.0f, 1.4f);
                if (audioReady_) audio_.play(Sfx::Deny, 0.9f, 0.7f);
            }
        }
    }

    const float d = std::round(finalDmg);
    pl.hp -= d;
    damageTaken_ += d;
    pl.hurtFlash = guarded ? 0.35f : 1.0f;
    pl.invuln = guarded ? 0.22f : 0.62f;

    D2 away{pl.pos.x - sourcePos.x, pl.pos.z - sourcePos.z};
    D2 dir = dnormalized(away, dfromAngle(pl.facing + PI));
    pl.push.x += static_cast<float>(dir.x) * knock;
    pl.push.y += static_cast<float>(dir.z) * knock;

    if (guarded) {
        addFloatText(pl.pos, 2.35f, "-" + std::to_string(static_cast<int>(d)) + " guarded",
                     pal::Gold, 0.85f, 20.0f);
        addRing(pl.pos, 0.2f, 0.95f, 0.24f, 0.0f, fade(pal::GoldBright, 0.8f), 0.05f, 0.06);
        addParticles(pl.pos, 1.0, 6, pal::GoldBright, 2.4f, 0.32f, 0.05f, 4.0f, 1.2f);
        cam_.addShake(2.2f);
        if (audioReady_) audio_.play(Sfx::Hit, 0.65f, 0.8f);
    } else {
        addFloatText(pl.pos, 2.35f, "-" + std::to_string(static_cast<int>(d)), rgba(255, 128, 106, 255),
                     0.95f, 25.0f);
        addParticles(pl.pos, 1.0, 9, pal::Cinnabar, 3.0f, 0.45f, 0.06f, 6.0f, 1.4f);
        addRing(pl.pos, 0.2f, 1.35f, 0.30f, 0.0f, fade(pal::Cinnabar, 0.7f), 0.06f, 0.06);
        cam_.addShake(6.0f);
        if (audioReady_) audio_.play(Sfx::Hurt, 0.95f, 1.0f);
    }

    if (pl.hp <= 0.0f) {
        pl.hp = 0.0f;
        state_ = ScreenState::Defeat;
        helpVisible_ = false;
        addRing(pl.pos, 0.2f, 3.2f, 0.85f, 0.0f, fade(pal::Cinnabar, 0.8f), 0.08f, 0.07);
        addRing(pl.pos, 0.1f, 1.8f, 0.6f, 0.12f, fade(pal::Blood, 0.7f), 0.06f, 0.07);
        addParticles(pl.pos, 1.1, 26, pal::Cinnabar, 4.2f, 0.9f, 0.07f, 5.5f, 2.4f);
        addParticles(pl.pos, 1.1, 14, pal::RobeMid, 3.0f, 0.8f, 0.065f, 5.0f, 2.0f);
        cam_.addShake(8.0f);
        if (audioReady_) audio_.play(Sfx::Defeat, 1.0f, 1.0f);
    }
    return false;
}

void Game::damageEnemy(Enemy& e, float dmg, D2 sourcePos, float knockPower, bool heavy) {
    if (!e.alive) return;

    e.hp -= dmg;
    e.hitFlash = 1.0f;
    D2 away{e.pos.x - sourcePos.x, e.pos.z - sourcePos.z};
    const float len = dlen(away);
    const D2 dir = len > 1e-3f ? D2{away.x / len, away.z / len} : D2{1.0, 0.0};
    e.knock.x += static_cast<float>(dir.x) * knockPower;
    e.knock.y += static_cast<float>(dir.z) * knockPower;
    if (e.state == EnemyState::Idle) {
        e.state = EnemyState::Chase;
        e.stateT = 0.0f;
    }

    const int shown = static_cast<int>(std::lround(dmg));
    addFloatText(e.pos, 2.35f, "-" + std::to_string(shown),
                 heavy ? pal::Moon : pal::Parchment, heavy ? 0.85f : 0.7f, heavy ? 25.0f : 21.0f);
    const Color hitCol = heavy ? pal::Moon : (e.variant == 1 ? rgba(165, 96, 72, 255) : rgba(128, 92, 110, 255));
    addParticles(e.pos, 1.05, heavy ? 9 : 6, hitCol, heavy ? 3.4f : 2.6f, 0.42f, 0.06f, 6.5f, 1.4f);
    if (audioReady_) audio_.play(Sfx::Hit, 0.85f, heavy ? 0.82f : (1.0f + 0.05f * static_cast<float>(kills_ & 1)));

    if (e.hp <= 0.0f) killEnemy(e);
}

void Game::killEnemy(Enemy& e) {
    e.hp = 0.0f;
    e.alive = false;
    e.deathT = 0.0f;
    e.state = EnemyState::Dead;
    ++kills_;
    if (e.nodeId != 0) defeatedEnemies_.insert(e.nodeId);

    cam_.addShake(4.6f);
    addRing(e.pos, 0.25f, 2.0f, 0.50f, 0.0f, fade(pal::GoldBright, 0.8f), 0.06f, 0.07);
    addRing(e.pos, 0.10f, 1.0f, 0.36f, 0.06f, fade(pal::Moon, 0.7f), 0.05f, 0.07);
    addParticles(e.pos, 1.0, 16, pal::GoldBright, 3.8f, 0.62f, 0.065f, 6.0f, 2.2f);
    addParticles(e.pos, 1.0, 10, e.variant == 1 ? rgba(92, 62, 48, 255) : rgba(74, 62, 70, 255),
                 2.8f, 0.55f, 0.06f, 6.0f, 1.8f);
    addFloatText(e.pos, 2.75f, "Slain", pal::GoldBright, 0.9f, 21.0f);

    const int drops = (e.variant == 2) ? 2 : 1;
    for (int i = 0; i < drops; ++i) addPickupDrop(e.pos, 1);
}

void Game::tryInteract() {
    if (state_ != ScreenState::Playing) return;

    // Market merchant: one Primeval Stone buys a spirit draught.
    if (merchantNearby_) {
        if (player_.hp >= player_.maxHp - 0.5f && player_.stamina >= player_.maxStamina - 0.5f) {
            showToast("The merchant: \"You are unharmed. Come back wounded.\"", pal::PaperDim, 2.2f);
            return;
        }
        const int price = merchantPrice();
        if (stones_ < price) {
            showToast("The merchant wants " + std::to_string(price) + " Primeval Stone" +
                          (price > 1 ? "s" : "") + " for a draught.",
                      pal::PaperDim, 2.2f);
            if (audioReady_) audio_.play(Sfx::Deny, 0.8f);
            return;
        }
        stones_ -= price;
        merchantEarnings_ += price;
        for (Villager& v : villagers_) {
            if (v.merchant) {
                v.playerOpinion = clampf(v.playerOpinion + 0.12f, -1.0f, 1.0f);
                break;
            }
        }
        player_.hp = std::min(player_.maxHp, player_.hp + 45.0f);
        player_.stamina = player_.maxStamina;
        addRing(player_.pos, 0.2f, 1.2f, 0.40f, 0.0f, fade(pal::Jade, 0.8f), 0.06f, 0.06);
        addParticles(player_.pos, 1.0, 10, pal::Jade, 2.4f, 0.50f, 0.05f, 3.5f, 1.6f);
        showToast("Spirit draught: wounds closed, stamina restored.", pal::Jade, 2.2f);
        if (audioReady_) audio_.play(Sfx::Pickup, 0.9f, 1.1f);
        return;
    }

    // Clan pavilion: the player may donate a stone to the treasury.
    if (pavilionNearby_ && treasuryIdx_ >= 0) {
        VillageBuilding& treasury = villageBuildings_[static_cast<size_t>(treasuryIdx_)];
        if (treasury.stock >= TREASURY_STONE_CAP) {
            showToast("The clan treasury is full.", pal::PaperDim, 1.8f);
            return;
        }
        if (stones_ < 1) {
            showToast("You have no Primeval Stone to donate.", pal::PaperDim, 1.8f);
            if (audioReady_) audio_.play(Sfx::Deny, 0.8f);
            return;
        }
        --stones_;
        ++treasury.stock;
        for (Villager& v : villagers_) v.loyalty = clampf(v.loyalty + 0.05f, -1.0f, 1.0f);
        addRing(player_.pos, 0.2f, 1.1f, 0.34f, 0.0f, fade(pal::GoldBright, 0.7f), 0.05f, 0.06);
        showToast("Donated a Primeval Stone to the clan treasury.", pal::Gold, 2.2f);
        if (audioReady_) audio_.play(Sfx::Pickup, 0.8f, 1.05f);
        return;
    }

    const D2 altar{ALTAR_X, ALTAR_Z};
    if (!altarNearby_) {
        // A nearby villager answers instead - their line comes from their state.
        if (nearestVillager_ >= 0) {
            Villager& v = villagers_[static_cast<size_t>(nearestVillager_)];
            std::string line;
            if (v.hungry) {
                line = "\"My stomach is empty. Ask the granary.\"";
            } else if (v.wounded) {
                line = "\"Let me rest - the beasts were inside the walls.\"";
            } else if (v.unpaid) {
                line = "\"No wage, no watch. Let the wolves have the towers.\"";
            } else if (v.loyalty > 0.5f) {
                line = "\"The clan has been good to us. We hold.\"";
            } else if (v.loyalty < -0.4f) {
                line = "\"The clan forgets its people, Fang Yuan.\"";
            } else if (v.merchant && v.playerOpinion > 0.3f) {
                line = "\"A regular customer! Come, look.\"";
            } else {
                switch (static_cast<VillagerRole>(v.role)) {
                    case VillagerRole::Farmer:
                        line = "\"The soil is kind. The grain will hold.\"";
                        break;
                    case VillagerRole::Guard:
                        line = "\"The gates hold and the towers are manned.\"";
                        break;
                    case VillagerRole::Student:
                        line = "\"The elder says I must train my aperture.\"";
                        break;
                    case VillagerRole::Elder:
                        line = "\"Five hundred years, and the mountain remembers.\"";
                        break;
                    default:
                        line = "\"Wine, tools, Gu - ask and I may have it.\"";
                        break;
                }
            }
            v.speech = line;
            v.speechT = 3.4f;
            lastSpeech_ = line;
            if (audioReady_) audio_.play(Sfx::Click, 0.5f, 1.35f);
            return;
        }
        showToast("Nothing to offer here.", pal::PaperDim, 1.4f);
        return;
    }
    if (stones_ >= STONES_NEEDED) {
        state_ = ScreenState::Victory;
        helpVisible_ = false;
        addRing(altar, 1.0f, 6.2f, 0.95f, 0.0f, fade(pal::GoldBright, 0.92f), 0.09f, 0.08);
        addRing(altar, 0.5f, 3.7f, 0.72f, 0.12f, fade(pal::Moon, 0.88f), 0.07f, 0.08);
        addRing(altar, 0.2f, 2.3f, 0.56f, 0.24f, fade(pal::Jade, 0.85f), 0.06f, 0.08);
        addParticles(altar, 2.0, 44, pal::GoldBright, 6.2f, 1.15f, 0.07f, 3.4f, 3.2f);
        addParticles(altar, 2.0, 22, pal::Moon, 4.2f, 0.95f, 0.06f, 3.0f, 3.4f);
        cam_.addShake(3.0f);
        if (audioReady_) {
            audio_.play(Sfx::Altar, 1.0f, 1.0f);
            audio_.play(Sfx::Victory, 0.9f, 1.0f);
        }
    } else {
        showToast("The altar is silent. It requires 5 Primeval Stones (" + std::to_string(stones_) +
                      "/5).",
                  pal::Parchment, 2.8f);
        if (audioReady_) audio_.play(Sfx::Deny, 0.85f);
        addRing(altar, 2.1f, 2.65f, 0.42f, 0.0f, fade(pal::Cinnabar, 0.65f), 0.06f, 0.08);
    }
}

// ============================================================================
// Pickups
// ============================================================================

void Game::addPickupNode(const SpawnRequest& req) {
    if (collectedStones_.count(req.id) != 0) return;
    for (const Pickup& pk : pickups_) {
        if (pk.nodeId == req.id) return;
    }
    const ChunkCoord cc = World::chunkOf(req.x, req.z);
    Pickup pk;
    pk.nodeId = req.id;
    pk.chunkKey = World::chunkKey(cc.cx, cc.cz);
    pk.pos = {req.x, req.z};
    pk.phase = unitFloat(hashU32(static_cast<uint32_t>(req.id) ^ 0x57A7EU)) * TAU;
    pk.age = 0.0f;
    pk.amount = 1;
    pk.dropped = false;
    pk.collected = false;
    pickups_.push_back(pk);
}

void Game::addPickupDrop(D2 pos, int amount) {
    Rng rng(mix64(static_cast<uint64_t>(kills_) * 131ULL + static_cast<uint64_t>(pickups_.size()),
                  0xD809ULL));
    Pickup pk;
    pk.nodeId = 0;
    pk.chunkKey = 0;
    const float ang = rng.next() * TAU;
    const float radius = 0.45f + rng.next() * 0.55f;
    D2 dropPos{pos.x + std::cos(ang) * radius, pos.z + std::sin(ang) * radius};
    for (int i = 0; i < 5 && blockedCircle(world_, dropPos.x, dropPos.z, 0.25); ++i) {
        const float a2 = ang + static_cast<float>(i + 1) * 1.3f;
        dropPos = {pos.x + std::cos(a2) * radius, pos.z + std::sin(a2) * radius};
    }
    pk.pos = dropPos;
    pk.y = 0.55f;
    pk.vx = std::cos(ang) * 1.6f;
    pk.vz = std::sin(ang) * 1.6f;
    pk.vy = 2.6f + rng.next() * 1.2f;
    pk.phase = rng.next() * TAU;
    pk.age = 0.0f;
    pk.amount = amount;
    pk.dropped = true;
    pk.collected = false;
    pickups_.push_back(pk);
}

void Game::collectPickup(Pickup& p) {
    if (p.collected) return;
    p.collected = true;
    if (p.nodeId != 0) collectedStones_.insert(p.nodeId);
    stones_ += p.amount;
    stonesCollected_ += p.amount;

    addRing(p.pos, 0.15f, 0.9f, 0.40f, 0.0f, fade(pal::GoldBright, 0.9f), 0.055f, 0.07);
    addRing(p.pos, 0.10f, 0.55f, 0.30f, 0.04f, fade(pal::MoonWhite, 0.9f), 0.05f, 0.07);
    addParticles(p.pos, 0.8, 9, pal::GoldBright, 2.1f, 0.5f, 0.055f, 2.5f, 2.0f);
    addFloatText(p.pos, 2.05f, "+" + std::to_string(p.amount) + " Primeval Stone", pal::GoldBright,
                 1.0f, 20.0f);
    if (audioReady_) {
        audio_.play(Sfx::Pickup, 0.9f,
                    1.0f + 0.045f * static_cast<float>(std::max(0, std::min(stones_, STONES_NEEDED) - 1)));
    }
    if (stones_ < STONES_NEEDED) {
        showToast("Primeval Stones  " + std::to_string(stones_) + " / " + std::to_string(STONES_NEEDED),
                  pal::GoldBright, 1.9f);
    }
}

void Game::updatePickups(float dt) {
    for (Pickup& pk : pickups_) {
        if (pk.collected) continue;
        pk.age += dt;

        // Little pop-out arc for stones dropped by defeated enemies.
        if (pk.dropped && pk.age < 1.3f) {
            pk.vy -= 14.0f * dt;
            pk.y += pk.vy * dt;
            const D2 np{pk.pos.x + static_cast<double>(pk.vx * dt),
                        pk.pos.z + static_cast<double>(pk.vz * dt)};
            if (!blockedCircle(world_, np.x, np.z, 0.22)) pk.pos = np;
            const float drag = std::exp(-3.2f * dt);
            pk.vx *= drag;
            pk.vz *= drag;
            if (pk.y <= 0.0f) {
                pk.y = 0.0f;
                if (std::fabs(pk.vy) > 1.2f) {
                    pk.vy = -pk.vy * 0.38f;
                    pk.vx *= 0.5f;
                    pk.vz *= 0.5f;
                } else {
                    pk.vy = 0.0f;
                    pk.vx = 0.0f;
                    pk.vz = 0.0f;
                }
            }
        }

        // Magnet pull once Fang Yuan is close enough.
        const D2 to{player_.pos.x - pk.pos.x, player_.pos.z - pk.pos.z};
        const float dist = dlen(to);
        if (dist < 2.5f && state_ == ScreenState::Playing) {
            const D2 dir = dist > 1e-3f ? D2{to.x / dist, to.z / dist} : D2{1.0, 0.0};
            const float pull = dist < 0.7f ? 12.0f : lerpf(9.5f, 2.8f, clamp01(dist / 2.5f));
            const D2 np{pk.pos.x + dir.x * static_cast<double>(pull * dt),
                        pk.pos.z + dir.z * static_cast<double>(pull * dt)};
            if (!blockedCircle(world_, np.x, np.z, 0.2)) pk.pos = np;
            if (dist < 0.62f) collectPickup(pk);
        }
    }
}

// ============================================================================
// Projectiles (Moonlight Gu along a cubic Bezier)
// ============================================================================

void Game::updateProjectiles(float dt) {
    for (Projectile& pr : projectiles_) {
        if (!pr.alive) continue;
        const float prevT = clamp01(pr.t);
        pr.t += dt / pr.dur;
        const float t = clamp01(pr.t);

        // Sparkling trail.
        pr.trailTimer -= dt;
        int guard = 0;
        while (pr.trailTimer <= 0.0f && guard++ < 4) {
            pr.trailTimer += 0.022f;
            const D2 q = pr.path.at(clamp01(prevT + (t - prevT) * 0.5f));
            const double hy = 0.85 + std::sin(PI * t) * pr.height;
            Particle pt;
            pt.pos = q;
            pt.y = hy;
            pt.vel = {(unitFloat(hashU32(static_cast<uint32_t>(particles_.size() + 1))) - 0.5f) * 0.6f,
                      (unitFloat(hashU32(static_cast<uint32_t>(particles_.size() + 7))) - 0.5f) * 0.6f};
            pt.vy = 0.15f;
            pt.gravity = 0.5f;
            pt.drag = 2.5f;
            pt.life = pt.maxLife = 0.34f;
            pt.size = 0.045f + 0.03f * unitFloat(hashU32(static_cast<uint32_t>(particles_.size() + 3)));
            pt.color = (particles_.size() & 1) ? pal::Moon : pal::Jade;
            pt.alive = true;
            if (particles_.size() < 900) particles_.push_back(pt);
        }

        if (pr.t >= 1.0f) {
            pr.alive = false;
            addRing(pr.path.p3, 0.1f, 0.95f, 0.32f, 0.0f, fade(pal::Moon, 0.7f), 0.05f, 0.06);
            addParticles(pr.path.p3, 0.8, 6, pal::Moon, 1.8f, 0.4f, 0.05f, 3.0f, 1.2f);
            continue;
        }

        if (t > 0.06f) {
            // Sweep-test the segment for the nearest enemy body it touches.
            Enemy* hit = nullptr;
            float best = 1e9f;
            const int samples = 4;
            for (int s = 0; s <= samples; ++s) {
                const float st = lerpf(prevT, t, static_cast<float>(s) / static_cast<float>(samples));
                const D2 q = pr.path.at(clamp01(st));
                for (Enemy& e : enemies_) {
                    if (!e.alive) continue;
                    const float d = ddist(q, e.pos);
                    if (d < pr.radius + e.radius && d < best) {
                        best = d;
                        hit = &e;
                    }
                }
            }
            if (hit != nullptr) {
                const D2 center = hit->pos;
                const D2 travel = hit->pos - pr.path.p0;
                const D2 dir = dnormalized(travel);
                const D2 source{center.x - dir.x * 1.6, center.z - dir.z * 1.6};
                const float damage = pr.damage;
                // Snapshot positions so splash is evaluated around the impact point.
                for (Enemy& e : enemies_) {
                    if (!e.alive) continue;
                    if (&e == hit) {
                        damageEnemy(e, damage, source, 7.8f, true);
                    } else if (ddist(center, e.pos) < 2.0f) {
                        damageEnemy(e, damage * 0.55f, center, 5.0f, true);
                    }
                }
                addRing(center, 0.2f, 2.3f, 0.46f, 0.0f, fade(pal::Moon, 0.92f), 0.07f, 0.08);
                addRing(center, 0.1f, 1.35f, 0.36f, 0.04f, fade(pal::Jade, 0.88f), 0.055f, 0.08);
                addRing(center, 0.15f, 0.8f, 0.30f, 0.08f, fade(pal::GoldBright, 0.75f), 0.05f, 0.08);
                addParticles(center, 1.1, 20, pal::Moon, 4.2f, 0.55f, 0.06f, 5.0f, 2.2f);
                addParticles(center, 1.1, 9, pal::Jade, 2.8f, 0.45f, 0.05f, 3.0f, 2.0f);
                addFloatText(center, 2.95f, "Moonlight Gu", pal::Moon, 0.95f, 19.0f);
                cam_.addShake(4.2f);
                if (audioReady_) audio_.play(Sfx::Hit, 1.0f, 0.78f);
                pr.alive = false;
            }
        }
    }
}

// ============================================================================
// Effects
// ============================================================================

void Game::updateEffects(float dt) {
    for (SlashFx& s : slashes_) s.t += dt;
    slashes_.erase(std::remove_if(slashes_.begin(), slashes_.end(),
                                  [](const SlashFx& s) { return s.t >= s.dur; }),
                   slashes_.end());

    for (RingFx& r : rings_) {
        if (r.delay > 0.0f) {
            r.delay -= dt;
        } else {
            r.t += dt;
        }
    }
    rings_.erase(std::remove_if(rings_.begin(), rings_.end(),
                                [](const RingFx& r) { return r.delay <= 0.0f && r.t >= r.dur; }),
                 rings_.end());

    for (Particle& q : particles_) {
        if (!q.alive) continue;
        q.life -= dt;
        if (q.life <= 0.0f) {
            q.alive = false;
            continue;
        }
        q.vy -= q.gravity * dt;
        q.pos.x += static_cast<double>(q.vel.x * dt);
        q.pos.z += static_cast<double>(q.vel.y * dt);
        q.y += static_cast<double>(q.vy * dt);
        const float dr = std::exp(-q.drag * dt);
        q.vel.x *= dr;
        q.vel.y *= dr;
        if (q.y < 0.02 && q.vy < 0.0f) {
            q.y = 0.02;
            q.vy = 0.0f;
            q.vel.x *= 0.55f;
            q.vel.y *= 0.55f;
        }
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
                                    [](const Particle& q) { return !q.alive; }),
                     particles_.end());

    for (FloatText& t : floatTexts_) t.t += dt;
    floatTexts_.erase(std::remove_if(floatTexts_.begin(), floatTexts_.end(),
                                     [](const FloatText& t) { return t.t >= t.dur; }),
                      floatTexts_.end());

    for (Ghost& g : ghosts_) g.t += dt;
    ghosts_.erase(std::remove_if(ghosts_.begin(), ghosts_.end(),
                                 [](const Ghost& g) { return g.t >= g.dur; }),
                  ghosts_.end());

    for (Projectile& pr : projectiles_) {
        if (!pr.alive) continue;
    }
    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(),
                                      [](const Projectile& pr) { return !pr.alive; }),
                       projectiles_.end());
}

void Game::addSlash(D2 pos, float angle, float radius, float arcHalf, float dur, float thickness,
                    float height, Color color) {
    SlashFx s;
    s.pos = pos;
    s.angle = angle;
    s.radius = radius;
    s.arcHalf = arcHalf;
    s.t = 0.0f;
    s.dur = dur;
    s.thickness = thickness;
    s.height = height;
    s.color = color;
    slashes_.push_back(s);
}

void Game::addRing(D2 pos, float r0, float r1, float dur, float delay, Color color, float thick,
                   double y, bool fill) {
    RingFx r;
    r.pos = pos;
    r.r0 = r0;
    r.r1 = r1;
    r.t = 0.0f;
    r.dur = std::max(0.01f, dur);
    r.delay = delay;
    r.thick = thick;
    r.y = y;
    r.color = color;
    r.fill = fill;
    rings_.push_back(r);
}

void Game::addParticles(D2 pos, double y, int count, Color color, float speed, float life, float size,
                        float gravity, float upBias) {
    if (count <= 0) return;
    const size_t base = particles_.size();
    Rng rng(mix64(static_cast<uint64_t>(base) * 17ULL + static_cast<uint64_t>(count), 0xFA27ULL) ^
            static_cast<uint64_t>(std::llround(worldTime_ * 1000.0)));
    for (int i = 0; i < count; ++i) {
        if (particles_.size() >= 950) break;
        const float ang = rng.next() * TAU;
        const float sp = speed * (0.35f + 0.65f * rng.next());
        Particle q;
        q.pos = pos;
        q.y = y;
        q.vel = {std::cos(ang) * sp, std::sin(ang) * sp};
        q.vy = upBias * (0.45f + 0.85f * rng.next());
        q.gravity = gravity;
        q.drag = 1.8f;
        q.life = q.maxLife = life * (0.65f + 0.5f * rng.next());
        q.size = size * (0.7f + 0.6f * rng.next());
        q.color = color;
        q.alive = true;
        particles_.push_back(q);
    }
}

void Game::addFloatText(D2 pos, float y, const std::string& text, Color color, float dur, float size) {
    if (floatTexts_.size() >= 48) return;
    FloatText t;
    t.pos = pos;
    t.y = y;
    t.text = text;
    t.color = color;
    t.t = 0.0f;
    t.dur = dur;
    t.size = size;
    t.rise = 0.95f;
    floatTexts_.push_back(t);
}

void Game::addGhost(D2 pos, float facing, float tilt, float alpha) {
    if (ghosts_.size() >= 24) return;
    Ghost g;
    g.pos = pos;
    g.facing = facing;
    g.tilt = tilt;
    g.t = 0.0f;
    g.dur = 0.30f;
    g.alpha = alpha;
    ghosts_.push_back(g);
}

// ============================================================================
// Spawning & cleanup
// ============================================================================

void Game::spawnEnemyFromRequest(const SpawnRequest& req) {
    if (defeatedEnemies_.count(req.id) != 0) return;
    for (const Enemy& e : enemies_) {
        if (e.nodeId == req.id) return;
    }
    const ChunkCoord cc = World::chunkOf(req.x, req.z);
    Enemy e;
    e.nodeId = req.id;
    e.chunkKey = World::chunkKey(cc.cx, cc.cz);
    e.fromChunk = true;
    e.pos = {req.x, req.z};
    e.home = e.pos;
    configureEnemy(e, req.kind == 1 ? 1 : 2);
    const uint32_t h = hashU32(static_cast<uint32_t>(req.id) ^ static_cast<uint32_t>(req.id >> 32));
    e.facing = unitFloat(h) * TAU;
    e.animT = unitFloat(hashU32(h ^ 0x91A7U)) * 12.0f;
    enemies_.push_back(e);
}

void Game::consumeWorldSpawns() {
    std::vector<SpawnRequest> requests = world_.takeSpawns();
    for (const SpawnRequest& r : requests) {
        if (r.kind == 0) {
            addPickupNode(r);
        } else {
            spawnEnemyFromRequest(r);
        }
    }
}

void Game::cleanupEntities() {
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(),
                                  [this](const Enemy& e) {
                                      if (!e.alive) return e.removed || e.deathT > 0.62f;
                                      if (e.fromChunk && e.state == EnemyState::Idle && e.aggro < 0.01f) {
                                          return world_.chunks().find(e.chunkKey) == world_.chunks().end();
                                      }
                                      return false;
                                  }),
                   enemies_.end());

    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(),
                                  [this](const Pickup& pk) {
                                      if (pk.collected) return true;
                                      if (pk.nodeId != 0) {
                                          // Node pickups persist while their chunk is resident
                                          // (or while the stone is close enough to be collected).
                                          const bool loaded =
                                              world_.chunks().find(pk.chunkKey) != world_.chunks().end();
                                          return !loaded && ddist(pk.pos, player_.pos) > 6.0f;
                                      }
                                      return ddist(pk.pos, player_.pos) > 60.0f;
                                  }),
                   pickups_.end());
}

// __GAME_CPP_END__
}  // namespace re
