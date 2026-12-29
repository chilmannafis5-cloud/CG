#include "game/game.hpp"

#include <algorithm>
#include <cmath>

namespace re {
namespace {

constexpr float RTS_ZOOM_MIN = 0.12f;
constexpr float RTS_ZOOM_MAX = 2.6f;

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
    resetTitleView();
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

void Game::resetTitleView() {
    Simulation::resetTitle();
    cameraMode_ = CameraMode::Locked;
    helpVisible_ = false;
    cam_.snap(titleCenter_.x, titleCenter_.z, 1.0f, 0.55f, 1.6f);
    cam_.snapFocus(0.0f);
    renderWorld_.reset(world_.seed());
    syncRenderWorld();
    applyPresentationEvents();
}

void Game::beginRunView() {
    Simulation::beginRun();
    cameraMode_ = CameraMode::Locked;
    helpVisible_ = false;
    rtsCenter_ = player_.pos;
    lockedZoom_ = 1.28f;
    cam_.snap(player_.pos.x, player_.pos.z, lockedZoom_, 0.92f, 4.4f);
    cam_.snapFocus(world_.groundHeight(player_.pos.x, player_.pos.z));
    renderWorld_.reset(world_.seed());
    syncRenderWorld();
    applyPresentationEvents();
}

bool Game::toggleCameraMode() {
    bool cancelOrder = false;
    if (cameraMode_ == CameraMode::Locked) {
        cameraMode_ = CameraMode::Rts;
        rtsCenter_ = {cam_.x, cam_.z};
        cam_.snap(rtsCenter_.x, rtsCenter_.z, std::max(rtsZoom_, 0.74f), RTS_ZOOM_MIN, RTS_ZOOM_MAX);
        rtsZoom_ = cam_.targetZoom;
        showToast("RTS View  -  WASD / middle-drag pans, wheel zooms, Z/X turns, right-click moves.",
                  pal::Parchment, 3.2f);
    } else {
        cameraMode_ = CameraMode::Locked;
        cancelOrder = true;
        showToast("Locked View  -  the camera follows Fang Yuan. Hold right-click to guard, Q for Moonlight Gu.",
                  pal::Parchment, 3.0f);
    }
    if (audioReady_) audio_.play(Sfx::Click, 0.9f, 1.05f);
    return cancelOrder;
}

void Game::applyPresentationEvents() {
    const std::vector<PresentationEvent> events = drainPresentationEvents();
    for (const PresentationEvent& ev : events) {
        if (ev.kind == PresentationEventKind::Shake) {
            cam_.addShake(ev.shake);
        } else if (ev.kind == PresentationEventKind::Sfx) {
            if (audioReady_) audio_.play(ev.sfx, ev.volume, ev.pitch);
        }
    }
}

void Game::syncRenderWorld() {
    renderWorld_.setGatesClosed(gatesClosed_);
    renderWorld_.update(cam_.x, cam_.z, worldTime_);
    (void)renderWorld_.takeSpawns();
}

// ============================================================================
// Input / UI adapters (screen/camera space -> canonical commands)
// ============================================================================

UiCommand Game::translateUiCommand(const InputFrame& in) const {
    UiCommand ui;
    if (helpVisible_) return ui;

    const float w = cam_.viewW;
    const float h = cam_.viewH;

    switch (state_) {
        case ScreenState::Title:
            if (in.confirmPressed || in.attackPressed) ui.beginRun = true;
            else if (in.escapePressed || in.quitPressed) ui.quit = true;
            break;
        case ScreenState::Playing:
            if (in.pausePressed || in.escapePressed) ui.pause = true;
            break;
        case ScreenState::Paused:
            if (in.confirmPressed || in.escapePressed || in.pausePressed) {
                ui.resume = true;
            } else if (in.restartPressed) {
                ui.restart = true;
            } else if (in.quitPressed) {
                ui.quit = true;
            } else if (in.attackPressed) {
                if (pauseResumeRect(w, h).contains(in.mouse)) ui.resume = true;
                else if (pauseRestartRect(w, h).contains(in.mouse)) ui.restart = true;
                else if (pauseQuitRect(w, h).contains(in.mouse)) ui.quit = true;
            }
            break;
        case ScreenState::Victory:
        case ScreenState::Defeat:
            if (in.confirmPressed || in.restartPressed) {
                ui.restart = true;
            } else if (in.escapePressed) {
                ui.returnToTitle = true;
            } else if (in.quitPressed) {
                ui.quit = true;
            } else if (in.attackPressed) {
                if (endPrimaryRect(w, h).contains(in.mouse)) ui.restart = true;
                else if (endSecondaryRect(w, h).contains(in.mouse)) ui.returnToTitle = true;
            }
            break;
    }
    return ui;
}

SimCommand Game::translateSimCommand(const InputFrame& in, bool cancelMoveOrder) const {
    SimCommand cmd;
    const double aimY = (cameraMode_ == CameraMode::Locked) ? 0.8 : 0.0;
    // Shake-free ground projection: camera shake is presentation-only.
    cmd.hasAim = true;
    cmd.aimPoint = cam_.groundAtStable(in.mouse, aimY);

    if (cameraMode_ == CameraMode::Locked) {
        const float mag = std::min(1.0f, std::sqrt(in.moveX * in.moveX + in.moveY * in.moveY));
        if (mag > 0.01f) {
            cmd.moveDir = cam_.screenDirToWorld(in.moveX, in.moveY);
            cmd.moveMag = mag;
        }
        cmd.guardHeld = in.blockHeld;
    } else {
        cmd.moveMag = 0.0f;
        cmd.guardHeld = false;
        if (in.rmbPressed) {
            cmd.issueMoveOrder = true;
            cmd.moveOrderTarget = cam_.groundAtStable(in.mouse, 0.0);
        }
    }

    cmd.attackPressed = in.attackPressed;
    cmd.attackHeld = in.attackHeld;
    cmd.castPressed = in.castPressed;
    cmd.castHeld = in.castHeld;
    cmd.dodgePressed = in.dodgePressed;
    cmd.interactPressed = in.interactPressed;
    cmd.cancelMoveOrder = cancelMoveOrder;
    return cmd;
}

// ============================================================================
// Main update
// ============================================================================

void Game::update(float dt, const InputFrame& in) {
    if (dt <= 0.0f) return;
    mousePos_ = in.mouse;
    uiTime_ += dt;
    tickToast(dt);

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
                cam_.update(0.0f);
            } else {
                updatePlaying(dt, fin);
            }
            break;
        case ScreenState::Paused:
        case ScreenState::Victory:
        case ScreenState::Defeat:
            updateOverlay(dt, fin);
            break;
    }
}

void Game::updateTitle(float dt, const InputFrame& in) {
    // Title camera drift is purely presentation; Simulation::step is never called.
    tickCosmetic(dt);
    const double t = worldTime_;
    cam_.lookAt(titleCenter_.x + std::cos(t * 0.11) * 1.3,
                titleCenter_.z + std::sin(t * 0.09) * 1.0);
    cam_.setZoom(1.0f + 0.035f * std::sin(static_cast<float>(t) * 0.17f), 0.7f, 1.3f);
    cam_.update(dt);
    syncRenderWorld();

    const UiCommand ui = translateUiCommand(in);
    if (ui.beginRun) {
        beginRunView();
        return;
    }
    if (ui.quit) quitRequested_ = true;
}

void Game::updateOverlay(float dt, const InputFrame& in) {
    const UiCommand ui = translateUiCommand(in);

    if (state_ == ScreenState::Paused) {
        if (ui.resume) {
            resumeGame();
            applyPresentationEvents();
        } else if (ui.restart) {
            beginRunView();
        } else if (ui.quit) {
            quitRequested_ = true;
        }
        return;
    }

    // Victory / Defeat: keep effects breathing behind the result panel without
    // stepping gameplay or mutating simulation chunk residency.
    tickCosmetic(dt);
    if (cameraMode_ == CameraMode::Rts) {
        cam_.lookAt(rtsCenter_.x, rtsCenter_.z);
        cam_.setZoom(rtsZoom_, RTS_ZOOM_MIN, RTS_ZOOM_MAX);
    } else {
        cam_.lookAt(player_.pos.x, player_.pos.z);
        cam_.setZoom(lockedZoom_ + 0.05f + 0.025f * static_cast<float>(std::sin(worldTime_ * 0.7)),
                     0.9f, 1.6f);
    }
    cam_.update(dt);
    syncRenderWorld();

    if (ui.restart) {
        beginRunView();
    } else if (ui.returnToTitle) {
        resetTitleView();
    } else if (ui.quit) {
        quitRequested_ = true;
    }
}

void Game::updatePlaying(float dt, const InputFrame& in) {
    const UiCommand ui = translateUiCommand(in);
    if (ui.pause) {
        pauseGame();
        applyPresentationEvents();
        return;
    }

    bool cancelMoveOrder = false;
    if (in.toggleCameraPressed) cancelMoveOrder = toggleCameraMode();

    const SimCommand cmd = translateSimCommand(in, cancelMoveOrder);
    Simulation::step(dt, cmd);
    applyPresentationEvents();

    if (state_ != ScreenState::Playing) helpVisible_ = false;

    updateCamera(dt, in, cmd.aimPoint);
    syncRenderWorld();
}

void Game::updateCamera(float dt, const InputFrame& in, D2 aimPoint) {
    if (std::fabs(in.rotateAxis) > 0.01f) cam_.rotate(in.rotateAxis * 2.3f * dt);

    const D2 focus = (cameraMode_ == CameraMode::Locked) ? player_.pos : rtsCenter_;
    cam_.focusHeight(world_.groundHeight(focus.x, focus.z));

    if (cameraMode_ == CameraMode::Locked) {
        if (in.mmbHeld && std::fabs(in.mouseDelta.x) > 1e-3f) cam_.rotate(in.mouseDelta.x * 0.006f);
        if (std::fabs(in.wheel) > 1e-4f) {
            lockedZoom_ = clampf(lockedZoom_ * std::exp(in.wheel * 0.10f), 0.92f, 4.4f);
        }
        D2 to{aimPoint.x - player_.pos.x, aimPoint.z - player_.pos.z};
        const float dist = dlen(to);
        D2 target = player_.pos;
        if (dist > 0.05f) {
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
            const D2 a = cam_.groundAtStable(in.mouse, 0.0);
            const D2 b = cam_.groundAtStable(in.mouse - in.mouseDelta, 0.0);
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

// ============================================================================
// Debug / harness wrappers
// ============================================================================

void Game::debugSnapView() {
    if (cameraMode_ == CameraMode::Rts) {
        rtsCenter_ = player_.pos;
        cam_.snap(player_.pos.x, player_.pos.z, rtsZoom_, RTS_ZOOM_MIN, RTS_ZOOM_MAX);
    } else {
        cam_.snap(player_.pos.x, player_.pos.z, lockedZoom_, 0.9f, 1.6f);
    }
    cam_.snapFocus(world_.groundHeight(player_.pos.x, player_.pos.z));
    syncRenderWorld();
}

void Game::debugSetPlayer(double x, double z) {
    debugTeleportPlayer(x, z);
    debugSnapView();
}

void Game::startRunHeadless() {
    beginRunView();
}

void Game::setCameraPolicy(CameraMode mode, float viewW, float viewH, D2 rtsCenter, float yawRad,
                           float zoom) {
    cam_.setViewport(viewW, viewH);
    cameraMode_ = mode;
    rtsCenter_ = rtsCenter;
    cam_.yaw = yawRad;
    cam_.targetYaw = yawRad;
    if (mode == CameraMode::Rts) {
        rtsZoom_ = clampf(zoom, RTS_ZOOM_MIN, RTS_ZOOM_MAX);
        cam_.snap(rtsCenter_.x, rtsCenter_.z, rtsZoom_, RTS_ZOOM_MIN, RTS_ZOOM_MAX);
        cam_.snapFocus(world_.groundHeight(rtsCenter_.x, rtsCenter_.z));
    } else {
        lockedZoom_ = clampf(zoom, 0.92f, 4.4f);
        cam_.snap(player_.pos.x, player_.pos.z, lockedZoom_, 0.92f, 4.4f);
        cam_.snapFocus(world_.groundHeight(player_.pos.x, player_.pos.z));
    }
    syncRenderWorld();
}

void Game::stepCanonical(float dt, const SimCommand& cmd, const InputFrame& viewInput) {
    Simulation::step(dt, cmd);
    applyPresentationEvents();
    updateCamera(dt, viewInput, cmd.hasAim ? cmd.aimPoint : player_.pos);
    syncRenderWorld();
}

}  // namespace re
