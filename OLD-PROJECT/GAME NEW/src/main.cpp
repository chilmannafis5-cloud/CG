#include <cmath>
#include <cstdio>
#include <cstring>

#include "CameraRig.hpp"
#include "CharacterPresentation.hpp"
#include "CombatPreview.hpp"
#include "GameplayContext.hpp"
#include "GameplayContextValidation.hpp"
#include "GameplayUi.hpp"
#include "MathSmoothing.hpp"
#include "Player.hpp"
#include "SceneRenderer.hpp"
#include "TraversalEnvironment.hpp"
#include "raylib.h"

namespace {

// Hidden, deterministic front-end automation. It drives the real simulation,
// presentation, camera, and UI pipeline with a scripted input source instead
// of injected keyboard events, captures a frame from the render pipeline, and
// exits with a code. No window is shown and no desktop focus is taken.
struct GameAutomation {
    bool active = false;
    bool contextMode = false; // --auto-context instead of --auto-smoke
    const char* outputDirectory = "reports/game";
    int frame = 0;
    int totalFrames = 360; // 6 s at the fixed 60 Hz step
};

struct FrameInput {
    float moveRight = 0.0f;
    float moveForward = 0.0f;
    float lookDeltaX = 0.0f;
    float lookDeltaY = 0.0f;
    float zoomDelta = 0.0f;
    bool jumpHeld = false;
    bool sprintHeld = false;
    bool jumpPressed = false;
    bool dodgePressed = false;
    bool resetPressed = false;
};

// Scripted smoke sequence: walk, sprint, jump with air control, strafe,
// dodge, then settle. Deterministic in frame count.
FrameInput ScriptedInput(int frame)
{
    FrameInput input{};
    if (frame < 90) {
        input.moveForward = 1.0f;
    } else if (frame < 150) {
        input.moveForward = 1.0f;
        input.sprintHeld = true;
    } else if (frame < 180) {
        input.moveForward = 0.6f;
        input.jumpPressed = frame == 150;
        input.jumpHeld = frame < 168;
    } else if (frame < 240) {
        input.moveRight = 1.0f;
    } else if (frame < 270) {
        input.moveForward = 1.0f;
        input.dodgePressed = frame == 240;
    }
    return input;
}

FrameInput SampleInput(bool cursorLocked, bool ignoreMouseDelta, float wheelDelta)
{
    FrameInput input{};

    const int right = (IsKeyDown(KEY_D) ? 1 : 0) - (IsKeyDown(KEY_A) ? 1 : 0);
    const int forward = (IsKeyDown(KEY_W) ? 1 : 0) - (IsKeyDown(KEY_S) ? 1 : 0);
    input.moveRight = static_cast<float>(right);
    input.moveForward = static_cast<float>(forward);

    if (cursorLocked && !ignoreMouseDelta) {
        const Vector2 mouseDelta = GetMouseDelta();
        input.lookDeltaX = mouseDelta.x;
        input.lookDeltaY = mouseDelta.y;
    }
    input.zoomDelta = wheelDelta;

    input.jumpHeld = IsKeyDown(KEY_SPACE);
    input.sprintHeld = IsKeyDown(KEY_LEFT_SHIFT);
    input.jumpPressed = IsKeyPressed(KEY_SPACE);
    input.dodgePressed = IsKeyPressed(KEY_LEFT_CONTROL) || IsKeyPressed(KEY_C);
    input.resetPressed = IsKeyPressed(KEY_R);

    return input;
}

PlayerIntent BuildPlayerIntent(const FrameInput& input,
                               float cameraYaw,
                               bool jumpPressed,
                               bool dodgePressed)
{
    PlayerIntent intent{};
    intent.jumpPressed = jumpPressed;
    intent.jumpHeld = input.jumpHeld;
    intent.sprintHeld = input.sprintHeld;
    intent.dodgePressed = dodgePressed;

    const Vector3 forward{-std::sin(cameraYaw), 0.0f, -std::cos(cameraYaw)};
    const Vector3 right{std::cos(cameraYaw), 0.0f, -std::sin(cameraYaw)};
    Vector3 move = Vector3Add(Vector3Scale(forward, input.moveForward),
                              Vector3Scale(right, input.moveRight));
    if (Vector3LengthSqr(move) > 1.0f) {
        move = math::SafeNormalize(move);
    }
    intent.moveDirection = move;
    return intent;
}

CameraInput BuildCameraInput(const FrameInput& input)
{
    CameraInput cameraInput{};
    cameraInput.orbitDeltaX = input.lookDeltaX;
    cameraInput.orbitDeltaY = input.lookDeltaY;
    cameraInput.zoomDelta = input.zoomDelta;
    return cameraInput;
}

const char* KeyLabel(KeyboardKey key)
{
    switch (key) {
    case KEY_LEFT_ALT:
        return "Alt";
    case KEY_RIGHT_ALT:
        return "RAlt";
    case KEY_TAB:
        return "Tab";
    case KEY_GRAVE:
        return "Grave";
    case KEY_F1:
        return "F1";
    case KEY_LEFT_CONTROL:
        return "Ctrl";
    case KEY_G:
        return "G";
    case KEY_I:
        return "I";
    case KEY_O:
        return "O";
    case KEY_P:
        return "P";
    case KEY_K:
        return "K";
    case KEY_L:
        return "L";
    case KEY_T:
        return "T";
    case KEY_Y:
        return "Y";
    case KEY_ONE:
        return "1";
    case KEY_TWO:
        return "2";
    case KEY_THREE:
        return "3";
    case KEY_FOUR:
        return "4";
    case KEY_FIVE:
        return "5";
    case KEY_UP:
        return "Up";
    case KEY_DOWN:
        return "Down";
    case KEY_LEFT:
        return "Left";
    case KEY_RIGHT:
        return "Right";
    default:
        return "Key";
    }
}

void DrawControls(const CameraConfig& cameraConfig, bool cursorLocked, const UiFonts& fonts)
{
    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const int panelX = 18;
    const int panelWidth = math::Min(720, math::Max(320, screenWidth - 36));
    const int panelHeight = 110;
    const int panelY = screenHeight - panelHeight - 18;
    constexpr float fontSize = 18.0f;
    const Color textColor{218, 211, 196, 255};

    DrawRectangle(panelX, panelY, panelWidth, panelHeight, Fade({12, 17, 24, 255}, 0.42f));
    DrawRectangleLines(panelX, panelY, panelWidth, panelHeight, Fade({180, 166, 140, 255}, 0.28f));

    DrawTextEx(fonts.ForSize(static_cast<int>(fontSize)),
               "WASD  Move      Mouse  Look      Wheel  Zoom",
               {static_cast<float>(panelX + 14), static_cast<float>(panelY + 12)},
               fontSize,
               0.0f,
               textColor);
    DrawTextEx(fonts.ForSize(static_cast<int>(fontSize)),
               "Space  Jump     Shift  Sprint     Ctrl / C  Dodge",
               {static_cast<float>(panelX + 14), static_cast<float>(panelY + 42)},
               fontSize,
               0.0f,
               textColor);
    DrawTextEx(fonts.ForSize(static_cast<int>(fontSize)),
               TextFormat("R  Respawn      %s  Cursor (%s)      Esc  Quit",
                          KeyLabel(cameraConfig.cursorToggleKey),
                          cursorLocked ? "Locked" : "Free"),
               {static_cast<float>(panelX + 14), static_cast<float>(panelY + 72)},
               fontSize,
               0.0f,
               textColor);
}

void DrawPreviewControls(const CombatPreviewConfig& config,
                         bool visible,
                         bool guardActive,
                         const UiFonts& fonts)
{
    if (!visible) {
        return;
    }

    const int screenWidth = GetScreenWidth();
    const int panelX = 18;
    const int panelY = 18;
    const int panelWidth = math::Min(1180, math::Max(360, screenWidth - 36));
    const int panelHeight = 80;
    constexpr float fontSize = 14.0f;
    const Color textColor{220, 198, 174, 255};

    DrawRectangle(panelX, panelY, panelWidth, panelHeight, Fade({18, 14, 20, 255}, 0.48f));
    DrawRectangleLines(panelX, panelY, panelWidth, panelHeight, Fade({170, 120, 96, 255}, 0.35f));

    DrawTextEx(fonts.ForSize(static_cast<int>(fontSize)),
               TextFormat("PREVIEW  %s Guard [%s]   %s Guard Impact   %s Guard Break   %s Recovery   %s Guard-Evade   %s Dodge",
                          KeyLabel(config.guardToggle),
                          guardActive ? "ON" : "OFF",
                          KeyLabel(config.guardImpact),
                          KeyLabel(config.guardBroken),
                          KeyLabel(config.guardRecovery),
                          KeyLabel(config.guardEvade),
                          KeyLabel(config.dodge)),
               {static_cast<float>(panelX + 12), static_cast<float>(panelY + 8)},
               fontSize,
               0.0f,
               textColor);
    DrawTextEx(fonts.ForSize(static_cast<int>(fontSize)),
               TextFormat("PREVIEW  %s Stagger   %s Recovery   %s/%s/%s/%s Impact Direction   %s Light   %s Heavy   %s Guard Break   %s Stagger   %s Balance   %s Legend",
                          KeyLabel(config.stagger),
                          KeyLabel(config.recovery),
                          KeyLabel(config.directionForward),
                          KeyLabel(config.directionRear),
                          KeyLabel(config.directionLeft),
                          KeyLabel(config.directionRight),
                          KeyLabel(config.lightImpact),
                          KeyLabel(config.heavyImpact),
                          KeyLabel(config.guardBreakImpact),
                          KeyLabel(config.staggerImpulse),
                          KeyLabel(config.balanceLoss),
                          KeyLabel(config.overlayToggle)),
               {static_cast<float>(panelX + 12), static_cast<float>(panelY + 32)},
               fontSize,
               0.0f,
               textColor);
    DrawTextEx(fonts.ForSize(static_cast<int>(fontSize)),
               TextFormat("PREVIEW  %s Attack (five phases)   %s Parry",
                          KeyLabel(config.attack),
                          KeyLabel(config.parry)),
               {static_cast<float>(panelX + 12), static_cast<float>(panelY + 56)},
               fontSize,
               0.0f,
               textColor);
}

} // namespace

int main(int argc, char** argv)
{
    GameAutomation automation;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--auto-smoke") == 0) {
            automation.active = true;
            automation.contextMode = false;
            automation.outputDirectory = "reports/game";
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                automation.outputDirectory = argv[++i];
            }
        } else if (std::strcmp(argv[i], "--auto-context") == 0) {
            automation.active = true;
            automation.contextMode = true;
            automation.outputDirectory = "reports/context";
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                automation.outputDirectory = argv[++i];
            }
        }
    }

    unsigned int windowFlags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT;
    if (automation.active) {
        // Hidden and unthrottled: the run is frame-count driven, not wall-clock.
        windowFlags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIDDEN;
    }
    SetConfigFlags(windowFlags);
    InitWindow(1280, 720, "Wuxia Traversal - Movement & Camera Foundation");
    SetTargetFPS(automation.active ? 0 : 144);
    if (automation.active && !DirectoryExists(automation.outputDirectory)) {
        MakeDirectory(automation.outputDirectory);
    }
    bool automationPassed = false;
    int automationExitCode = 0;

    // All raylib GPU resources live inside this scope so their destructors run
    // before CloseWindow().
    {
        const PlayerConfig playerConfig{};
        const CameraConfig cameraConfig{};
        const CharacterPresentationConfig characterConfig{};
        const CombatPreviewConfig previewConfig{};
        const TraversalEnvironmentConfig environmentConfig{};
        const GameplayUiConfig gameplayUiConfig{};

        TraversalEnvironment environment(environmentConfig);
        Player player(playerConfig, environment.SpawnPosition(), environment.SpawnYaw());
        CameraRig cameraRig(cameraConfig, environment.SpawnYaw());
        CharacterPresentation characterPresentation(characterConfig);
        CombatPreviewController combatPreview(previewConfig);
        GameplayContext gameplayContext;
        SeedDevelopmentCharacter(gameplayContext);
        GameplayUi gameplayUi(gameplayUiConfig);
        SceneRenderer sceneRenderer;
        math::FixedTimestep fixedTimestep(1.0f / 120.0f, 8, 0.05f);

        bool pendingJump = false;
        bool pendingDodge = false;
        bool cursorLocked = cameraConfig.lockCursorByDefault;
        bool cursorAppliedLock = false;
        bool ignoreMouseDelta = true;
        bool showPreviewLegend = true;

        auto ApplyCursorPolicy = [&]() {
            if (automation.active) {
                // A hidden automation window must never touch the desktop
                // cursor or steal focus.
                return;
            }
            const bool wantLock = cursorLocked && !gameplayUi.SheetVisible();
            if (wantLock == cursorAppliedLock) {
                return;
            }
            if (wantLock) {
                DisableCursor();
            } else {
                EnableCursor();
            }
            cursorAppliedLock = wantLock;
        };
        ApplyCursorPolicy();

        if (automation.contextMode) {
            // Hidden, fixed-step context validation: one real pipeline step
            // gives the UI a live snapshot and debug frame, then the
            // deterministic context and UI check suite runs, exports its
            // report, and the front end exits with its code.
            constexpr float fixedDelta = 1.0f / 60.0f;
            const PlayerIntent idleIntent{};
            player.FixedUpdate(idleIntent, fixedDelta, environment.Collision());
            const PlayerRenderSnapshot snapshot = player.MakeRenderSnapshot(1.0f);
            const CombatPresentationInput combatInput =
                combatPreview.Sample(fixedDelta, snapshot.facingYaw);
            characterPresentation.Update(snapshot, combatInput, fixedDelta);
            cameraRig.Update(CameraInput{}, snapshot, environment.Collision(), fixedDelta);

            BeginDrawing();
            ClearBackground({38, 47, 62, 255});
            BeginMode3D(cameraRig.View());
            sceneRenderer.DrawWorld(environment, cameraRig.View());
            characterPresentation.Draw(snapshot, environment.Collision());
            EndMode3D();
            EndDrawing();

            automationExitCode = RunGameplayContextAutomation(gameplayContext,
                                                              gameplayUi,
                                                              snapshot,
                                                              combatInput,
                                                              characterPresentation.DebugFrame(),
                                                              automation.outputDirectory);
        }

        const Vector3 smokeSpawn = environment.SpawnPosition();
        Vector3 smokeFinal = smokeSpawn;
        bool smokeGrounded = false;
        int smokePanelSteps = 0;
        PanelId smokeLastPanel = PanelId::Character;

        while (!automation.contextMode && !WindowShouldClose()) {
            const float frameDelta = automation.active
                ? (1.0f / 60.0f)
                : math::Clamp(GetFrameTime(), 0.0f, 0.05f);

            FrameInput input{};
            if (automation.active) {
                input = ScriptedInput(automation.frame);

                // Exercise the sheet and its keyboard focus traversal through
                // the real UI path: open, step six panels, close.
                UiInputState uiInput{};
                uiInput.mousePosition = {-1.0f, -1.0f};
                if (automation.frame == 300) {
                    gameplayUi.ToggleSheet();
                } else if (automation.frame > 300 && automation.frame <= 330
                           && (automation.frame - 301) % 5 == 0) {
                    uiInput.listStep = 1;
                } else if (automation.frame == 340) {
                    gameplayUi.ToggleSheet();
                }
                gameplayUi.HandleInput(uiInput);
                smokeLastPanel = gameplayUi.ActivePanel();
                if (uiInput.listStep != 0) {
                    ++smokePanelSteps;
                }
            } else {
                UiInputState uiInput{};
                uiInput.mousePosition = GetMousePosition();
                uiInput.mousePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
                uiInput.wheelDelta = GetMouseWheelMove();
                if (gameplayUi.SheetVisible()) {
                    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) {
                        uiInput.listStep = 1;
                    } else if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) {
                        uiInput.listStep = -1;
                    }
                }

                if (IsKeyPressed(gameplayUiConfig.sheetToggleKey)) {
                    gameplayUi.ToggleSheet();
                    ignoreMouseDelta = true;
                    ApplyCursorPolicy();
                }
                if (IsKeyPressed(gameplayUiConfig.developerOverlayToggleKey)) {
                    gameplayUi.ToggleDeveloperOverlay();
                }
                if (IsKeyPressed(cameraConfig.cursorToggleKey) && !gameplayUi.SheetVisible()) {
                    cursorLocked = !cursorLocked;
                    ignoreMouseDelta = true;
                    ApplyCursorPolicy();
                }
                gameplayUi.HandleInput(uiInput);

                input = SampleInput(cursorAppliedLock, ignoreMouseDelta, uiInput.wheelDelta);
                ignoreMouseDelta = false;
                if (gameplayUi.CapturesGameplayInput()) {
                    input = FrameInput{};
                } else if (gameplayUi.ConsumesMouseWheel()) {
                    input.zoomDelta = 0.0f;
                }
            }

            if (input.resetPressed) {
                player.Reset(environment.SpawnPosition(), environment.SpawnYaw(), environment.Collision());
                cameraRig.Reset(environment.SpawnYaw());
                characterPresentation.Reset();
                combatPreview.Reset();
                fixedTimestep.Reset();
                pendingJump = false;
                pendingDodge = false;
            }

            pendingJump = pendingJump || input.jumpPressed;
            pendingDodge = pendingDodge || input.dodgePressed;

            // Simulation: fixed step, independent from rendering.
            fixedTimestep.Advance(frameDelta);
            while (fixedTimestep.HasStep()) {
                const PlayerIntent intent = BuildPlayerIntent(input,
                                                              cameraRig.Yaw(),
                                                              pendingJump,
                                                              pendingDodge);
                pendingJump = false;
                pendingDodge = false;

                player.FixedUpdate(intent, fixedTimestep.FixedDelta(), environment.Collision());
                fixedTimestep.ConsumeStep();
            }

            // Presentation: interpolated transform, preview/combat events,
            // procedural animation, then camera.
            const PlayerRenderSnapshot snapshot = player.MakeRenderSnapshot(fixedTimestep.Alpha());
            const CombatPresentationInput combatInput = combatPreview.Sample(frameDelta, snapshot.facingYaw);
            if (IsKeyPressed(previewConfig.overlayToggle)) {
                showPreviewLegend = !showPreviewLegend;
            }
            characterPresentation.Update(snapshot, combatInput, frameDelta);
            cameraRig.Update(BuildCameraInput(input),
                             snapshot,
                             environment.Collision(),
                             frameDelta);

            BeginDrawing();
            ClearBackground({38, 47, 62, 255});
            sceneRenderer.DrawBackground();

            BeginMode3D(cameraRig.View());
            sceneRenderer.DrawWorld(environment, cameraRig.View());
            characterPresentation.Draw(snapshot, environment.Collision());
            EndMode3D();

            sceneRenderer.DrawAtmosphere();
            DrawControls(cameraConfig, cursorAppliedLock, gameplayUi.Fonts());
            DrawPreviewControls(previewConfig, showPreviewLegend, combatPreview.GuardActive(), gameplayUi.Fonts());

            const GameplayUiView gameplayView{gameplayContext.Player(),
                                              &snapshot,
                                              &combatInput,
                                              &characterPresentation.DebugFrame()};
            gameplayUi.Draw(gameplayView);
            gameplayUi.DrawDeveloperOverlay(gameplayView);

            if (automation.active) {
                smokeFinal = snapshot.position;
                smokeGrounded = snapshot.grounded;
                if (automation.frame == automation.totalFrames - 1) {
                    char shotPath[256];
                    std::snprintf(shotPath, sizeof(shotPath), "%s/smoke.png",
                                  automation.outputDirectory);
                    TakeScreenshot(shotPath);
                }
            }
            EndDrawing();

            if (automation.active) {
                ++automation.frame;
                if (automation.frame >= automation.totalFrames) {
                    break;
                }
            }
        }

        if (automation.contextMode) {
            // The context suite already ran and wrote its own report above.
        } else if (automation.active) {
            const float dx = smokeFinal.x - smokeSpawn.x;
            const float dz = smokeFinal.z - smokeSpawn.z;
            const float displacement = std::sqrt(dx * dx + dz * dz);
            automationPassed = displacement > 0.5f && smokePanelSteps >= 6;

            char reportPath[256];
            std::snprintf(reportPath, sizeof(reportPath), "%s/smoke.md", automation.outputDirectory);
            if (FILE* file = std::fopen(reportPath, "w")) {
                std::fprintf(file, "# Game Front-End Smoke Report\n\n");
                std::fprintf(file, "- Mode: hidden automation, scripted input, fixed 60 Hz\n");
                std::fprintf(file, "- Frames: %d\n", automation.totalFrames);
                std::fprintf(file, "- Spawn: %.2f, %.2f, %.2f\n",
                             static_cast<double>(smokeSpawn.x),
                             static_cast<double>(smokeSpawn.y),
                             static_cast<double>(smokeSpawn.z));
                std::fprintf(file, "- Final: %.2f, %.2f, %.2f\n",
                             static_cast<double>(smokeFinal.x),
                             static_cast<double>(smokeFinal.y),
                             static_cast<double>(smokeFinal.z));
                std::fprintf(file, "- Horizontal displacement: %.2f m\n",
                             static_cast<double>(displacement));
                std::fprintf(file, "- Grounded at exit: %s\n", smokeGrounded ? "yes" : "no");
                std::fprintf(file, "- Sheet keyboard walk: %d steps, final panel id %d\n",
                             smokePanelSteps, static_cast<int>(smokeLastPanel));
                std::fprintf(file, "- Captured frame: smoke.png (render pipeline)\n");
                std::fprintf(file, "- Result: %s\n", automationPassed ? "PASS" : "FAIL");
                std::fclose(file);
            }
            std::printf("auto-smoke: %d frames, displacement %.2f m, %s\n",
                        automation.totalFrames,
                        static_cast<double>(displacement),
                        automationPassed ? "PASS" : "FAIL");
            std::fflush(stdout);
        } else {
            EnableCursor();
        }
    }

    CloseWindow();
    if (automation.contextMode) {
        return automationExitCode;
    }
    return automationPassed ? 0 : (automation.active ? 1 : 0);
}
