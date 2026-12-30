#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <cstdio>
#include <filesystem>
#include <string>

#include "raylib.h"
#include "rlgl.h"
#include "witness/witness_camera.hpp"
#include "witness/witness_scene.hpp"

using re::ALTAR_X;
using re::ALTAR_Z;
using re::D2;
using re::ScreenState;
using re::SimCommand;
using re::Simulation;
using re::witness::WitnessCamera;
using re::witness::WitnessScene;

// ---------------------------------------------------------------------------
// Capture mode: 10 scripted True 3D Witness TPP verification screenshots.
// ---------------------------------------------------------------------------

namespace {

bool saveScreenshot(const std::filesystem::path& dir, const std::string& name) {
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    if (img.data == nullptr) {
        std::printf("[capture] FAILED to read screen for %s\n", name.c_str());
        return false;
    }
    const std::filesystem::path path = dir / (name + ".png");
    ExportImage(img, path.string().c_str());
    UnloadImage(img);
    const bool ok = std::filesystem::exists(path) && std::filesystem::file_size(path) > 1024;
    std::printf("[capture] %s %s\n", ok ? "saved" : "FAILED", path.string().c_str());
    std::fflush(stdout);
    return ok;
}

}  // namespace

int runCapture(const std::string& dirArg) {
    const std::filesystem::path dir = std::filesystem::path(dirArg);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        std::printf("[capture] cannot create directory %s\n", dir.string().c_str());
        return 1;
    }

    Simulation sim;
    WitnessScene scene;
    if (!scene.init()) return 1;
    WitnessCamera cam;
    cam.setViewport(1280, 720);

    double worldTime = 0.0;
    int okCount = 0;
    int failCount = 0;

    auto syncCam = [&](double x, double z, float yawDeg, bool resetCam, int settleFrames = 24) {
        const float gy = sim.debugGroundHeight(x, z);
        cam.setWorld(&sim.debugWorld());
        cam.setGatesClosed(sim.debugGatesClosed());
        const Vector3 feet{static_cast<float>(x), gy, static_cast<float>(z)};
        if (resetCam) cam.reset(feet, yawDeg);
        for (int i = 0; i < settleFrames; ++i) {
            cam.update(kStep, feet, 0.0f);
            worldTime += static_cast<double>(kStep);
        }
    };

    auto shot = [&](const std::string& name, const char* overlayTitle = nullptr,
                    const char* overlayHint = nullptr, Color titleCol = {220, 212, 196, 240}) {
        cam.setViewport(1280, 720);
        cam.setGatesClosed(sim.debugGatesClosed());
        BeginDrawing();
        scene.renderWithPostFX(cam, sim, worldTime, 1280, 720, true);
        if (overlayTitle) {
            DrawRectangle(0, 0, 1280, 720, {12, 16, 20, 176});
            scene.drawUiText(overlayTitle,
                             (1280.0f - scene.measureUiText(overlayTitle, 44.0f, true)) * 0.5f,
                             306.0f, 44.0f, titleCol, true);
            if (overlayHint) {
                scene.drawUiText(overlayHint,
                                 (1280.0f - scene.measureUiText(overlayHint, 18.0f, false)) * 0.5f,
                                 372.0f, 18.0f, {220, 212, 198, 236}, false);
            }
        } else {
            scene.renderMinimalHud(cam, sim, 1280, 720, true);
        }
        const bool ok = saveScreenshot(dir, name);
        EndDrawing();
        if (ok) ++okCount;
        else ++failCount;
    };

    // Setup Dusk village so ProofHall villagers are visible indoors.
    sim.beginRun();
    sim.debugClearEnemies();
    sim.debugSetClock(17.5f);
    sim.debugFastForwardVillage(90.0f);

    // 1. South Gate approach.
    sim.debugTeleportPlayer(0.0, 108.0);
    sim.debugSpawnEnemyAt(0.0, 118.0, 1);
    syncCam(0.0, 108.0, 38.0f, true);
    shot("01_south_gate");

    // 2. ProofHall doorway threshold.
    sim.debugTeleportPlayer(-7.0, 98.0);
    syncCam(-7.0, 98.0, 38.0f, true);
    shot("02_proof_hall_doorway");

    // 3. ProofHall interior.
    sim.debugTeleportPlayer(-12.5, 98.0);
    syncCam(-12.5, 98.0, 38.0f, true);
    shot("03_proof_hall_interior");

    // 4. South Grand Stairway looking north toward Mid terrace.
    sim.debugClearEnemies();
    sim.debugTeleportPlayer(0.0, 44.0);
    syncCam(0.0, 44.0, 12.0f, true);
    shot("04_south_stairway");

    // 5. Market Square (Mid terrace).
    sim.debugSetClock(11.0f);
    sim.debugFastForwardVillage(40.0f);
    const D2 mp = sim.debugMerchantPos();
    sim.debugTeleportPlayer(mp.x + 1.4, mp.z + 1.2);
    syncCam(mp.x + 1.4, mp.z + 1.2, 28.0f, true);
    shot("05_market_square");

    // 6. Spirit Gu Altar (Mid terrace).
    sim.debugTeleportPlayer(ALTAR_X, ALTAR_Z + 3.25);
    syncCam(ALTAR_X, ALTAR_Z + 3.25, 22.0f, true);
    shot("06_spirit_altar");

    // 7. Clan Pavilion framing North World-Spine Landmark (Upper terrace).
    sim.debugTeleportPlayer(-10.0, -56.0);
    syncCam(-10.0, -56.0, 10.0f, true);
    shot("07_clan_pavilion_landmark");

    // 8. Combat (Crescent Sabre + Bloodfang Hound + Moonlight Gu).
    sim.debugTeleportPlayer(-0.6, 2.6);
    sim.debugRestorePlayer();
    sim.debugSpawnEnemyAt(2.2, 2.6, 1);
    sim.debugSpawnEnemyAt(6.0, 3.0, 1);
    {
        SimCommand slash;
        slash.hasAim = true;
        slash.aimPoint = {2.2, 2.6};
        slash.attackPressed = true;
        sim.step(kStep, slash);
        SimCommand cast;
        cast.hasAim = true;
        cast.aimPoint = {6.0, 3.0};
        cast.castPressed = true;
        sim.step(kStep, cast);
        for (int i = 0; i < 12; ++i) {
            sim.step(kStep, SimCommand{});
            (void)sim.drainPresentationEvents();
            worldTime += static_cast<double>(kStep);
        }
    }
    syncCam(sim.debugPlayer().pos.x, sim.debugPlayer().pos.z, 26.0f, true, 6);
    shot("08_combat");

    // 9. Victory overlay.
    sim.debugClearEnemies();
    sim.debugTeleportPlayer(ALTAR_X, ALTAR_Z + 3.25);
    sim.debugSetStones(5);
    {
        SimCommand idle;
        sim.step(kStep, idle);
        SimCommand offer;
        offer.interactPressed = true;
        sim.step(kStep, offer);
        (void)sim.drainPresentationEvents();
    }
    syncCam(ALTAR_X, ALTAR_Z + 3.25, 22.0f, true, 4);
    shot("09_victory", "APERTURE REFINED", "Press R or Enter to Restart  |  Q Quit",
         {198, 174, 122, 240});

    // 10. Defeat overlay.
    sim.beginRun();
    sim.debugTeleportPlayer(-0.6, 2.6);
    sim.debugPlayer().hp = 5.0f;
    sim.debugSpawnEnemyAt(1.4, 2.6, 2);
    for (int i = 0; i < 180 && sim.state() == ScreenState::Playing; ++i) {
        sim.step(kStep, SimCommand{});
        (void)sim.drainPresentationEvents();
        worldTime += static_cast<double>(kStep);
    }
    syncCam(sim.debugPlayer().pos.x, sim.debugPlayer().pos.z, 24.0f, true, 4);
    shot("10_defeat", "DEFEATED", "Press R or Enter to Rise  |  Q Quit", {186, 68, 56, 240});

    scene.shutdown();
    std::printf("\nCAPTURE RESULT: %d saved, %d failed -> %s\n", okCount, failCount,
                dir.string().c_str());
    std::fflush(stdout);
    return failCount == 0 ? 0 : 1;
}
