#pragma once
// Game presentation/input/UI shell on top of the standalone Simulation.
//
// Simulation owns all gameplay state, canonical streaming, collision, and
// stateHash(). Game owns IsoCamera, camera modes, zoom, shake, UI hit tests,
// the render-only World cache (for free RTS panning), audio playback, fonts,
// and legacy 2.5D rendering.

#include <string>
#include <vector>

#include "core/audio.hpp"
#include "core/batch.hpp"
#include "core/camera.hpp"
#include "sim/simulation.hpp"
#include "world/world_render.hpp"

namespace re {

enum class CameraMode : uint8_t { Locked, Rts };

// Shared UI hit-boxes (screen pixels). Owned by the shell so input hit-tests
// and UI rendering always agree.
struct UiRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    bool contains(V2 p) const { return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h; }
};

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

struct UiCommand {
    bool beginRun = false;
    bool pause = false;
    bool resume = false;
    bool restart = false;
    bool returnToTitle = false;
    bool quit = false;
};

class Game : public Simulation {
public:
    Game();
    ~Game();

    bool init(bool enableAudio = true);
    void shutdown();
    bool quitRequested() const { return quitRequested_; }

    void setViewport(float w, float h);
    void update(float dt, const InputFrame& in);
    void render();

    // --- shell / legacy harness helpers --------------------------------------
    // Combined wrapper for existing smoke/capture tests: calls simulation-only
    // debugTeleportPlayer() then debugSnapView(). Probes must NOT use this.
    void debugSetPlayer(double x, double z);
    void debugSnapView();
    // Shell-only helpers for headless Probe 9 (Camera Independence).
    void startRunHeadless();
    void setCameraPolicy(CameraMode mode, float viewW, float viewH, D2 rtsCenter, float yawRad,
                         float zoom);
    void stepCanonical(float dt, const SimCommand& cmd, const InputFrame& viewInput = InputFrame{});
    CameraMode debugCameraMode() const { return cameraMode_; }
    float debugCameraYaw() const { return cam_.yaw; }
    float debugZoom() const { return cam_.targetZoom; }
    void debugSetLockedZoom(float z) { lockedZoom_ = z; }
    void debugResetCameraYaw() {
        cam_.targetYaw = 0.0f;
        cam_.yaw = 0.0f;
    }
    V2 debugProject(double x, double z, double y = 0.0) const { return cam_.project(x, z, y); }
    bool debugHelpVisible() const { return helpVisible_; }

private:
    // --- shell state transitions & adapters ----------------------------------
    void resetTitleView();
    void beginRunView();
    bool toggleCameraMode();  // returns true when switching RTS -> Locked (cancelMoveOrder)
    UiCommand translateUiCommand(const InputFrame& in) const;
    SimCommand translateSimCommand(const InputFrame& in, bool cancelMoveOrder) const;
    void applyPresentationEvents();
    void syncRenderWorld();

    void updateTitle(float dt, const InputFrame& in);
    void updateOverlay(float dt, const InputFrame& in);
    void updatePlaying(float dt, const InputFrame& in);
    void updateCamera(float dt, const InputFrame& in, D2 aimPoint);

    // --- rendering (game_render.cpp, game_ui.cpp) ----------------------------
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

    V2 worldToScreen(D2 pos, double height = 0.0) const {
        return cam_.project(pos.x, pos.z,
                            static_cast<double>(world_.groundHeight(pos.x, pos.z)) + height);
    }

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

    // --- shell-owned presentation / camera / UI state ------------------------
    IsoCamera cam_;
    // Render-only World cache streamed around the camera so free RTS panning
    // draws anywhere without touching simulation chunk residency or spawns.
    World renderWorld_;
    SoundBank audio_;
    CameraMode cameraMode_ = CameraMode::Locked;
    bool quitRequested_ = false;
    bool helpVisible_ = false;
    bool audioReady_ = false;

    Font fontDisplay_{};
    Font fontBody_{};
    Font fontSemi_{};
    Font fontItalic_{};
    bool fontsLoaded_ = false;

    V2 mousePos_{640.0f, 360.0f};
    double uiTime_ = 0.0;
    float lockedZoom_ = 1.28f;
    float rtsZoom_ = 0.80f;
    D2 rtsCenter_{0.0, 0.0};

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
