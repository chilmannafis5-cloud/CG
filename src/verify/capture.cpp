#include "verify/harness.hpp"
#include "verify/verify.hpp"

#include <cstdio>
#include <filesystem>
#include <string>

#include "raylib.h"
#include "rlgl.h"

using re::ALTAR_X;
using re::ALTAR_Z;
using re::D2;
using re::InputFrame;
using re::ScreenState;
using re::V2;

// ---------------------------------------------------------------------------
// Capture mode: scripted verification screenshots
// ---------------------------------------------------------------------------

bool saveScreenshot(const std::filesystem::path& dir, const std::string& name) {
    // The capture happens mid-frame, before EndDrawing() would normally flush
    // raylib's render batch. Push pending vertices to the framebuffer first.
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

int runCapture(re::Game& game, const std::string& dirArg) {
    const std::filesystem::path dir = std::filesystem::path(dirArg);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        std::printf("[capture] cannot create directory %s\n", dir.string().c_str());
        return 1;
    }
    Script s{game};
    int okCount = 0;
    int failCount = 0;
    auto shot = [&](const std::string& name) {
        game.setViewport(1280.0f, 720.0f);
        BeginDrawing();
        game.render();
        const bool ok = saveScreenshot(dir, name);
        EndDrawing();
        if (ok) ++okCount;
        else ++failCount;
    };

    // 1. Title screen ---------------------------------------------------------
    s.idle(64, {300.0f, 454.0f});
    shot("title");

    // 2. Locked-view gameplay (opening guidance toast still visible) ----------
    s.beginRun({840.0f, 360.0f});
    s.idle(46, {840.0f, 360.0f});
    shot("gameplay_locked");

    // 2a. Close-up: vector detail at maximum zoom, view rotated -----------------
    {
        game.debugSetLockedZoom(4.2f);
        InputFrame rot;
        rot.mouse = {840.0f, 360.0f};
        rot.rotateAxis = 1.0f;
        for (int i = 0; i < 24; ++i) s.step(rot);
        s.idle(40, {840.0f, 360.0f});
        shot("closeup");
        game.debugSetLockedZoom(1.28f);
        game.debugResetCameraYaw();
        s.idle(34, {840.0f, 360.0f});
    }

    // 2b. Market square: stalls, well, villagers and the peddler's price -------
    {
        const D2 shop = game.debugMerchantPos();
        game.debugSetPlayer(shop.x + 1.0, shop.z + 0.9);
        s.idle(58, {840.0f, 360.0f});
        shot("market");
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(50, {840.0f, 360.0f});
    }

    // 3. RTS-view gameplay (zoomed out; camera toast visible) -----------------
    {
        InputFrame tf;
        tf.mouse = {840.0f, 360.0f};
        tf.toggleCameraPressed = true;
        s.step(tf);
        s.idle(36, {840.0f, 360.0f});
        shot("gameplay_rts");
    }

    // 3b. Rotated view: the same village seen from the far side --------------
    {
        InputFrame rot;
        rot.mouse = {840.0f, 360.0f};
        rot.rotateAxis = 1.0f;
        for (int i = 0; i < 72; ++i) s.step(rot);
        s.idle(24, {840.0f, 360.0f});
        shot("rotated");
        game.debugResetCameraYaw();
        s.idle(20, {840.0f, 360.0f});
    }

    // 3c. Town overview: the whole walled compound at eagle-eye zoom --------
    {
        InputFrame zout;
        zout.mouse = {840.0f, 360.0f};
        zout.wheel = -10.0f;
        s.step(zout);
        s.step(zout);
        s.idle(40, {840.0f, 360.0f});
        shot("town");
        InputFrame zin;
        zin.mouse = {840.0f, 360.0f};
        zin.wheel = 10.0f;
        s.step(zin);
        s.step(zin);
        s.idle(20, {840.0f, 360.0f});
    }

    // 4. Combat: slash arc, Moonlight Gu in flight, enemy telegraphs ----------
    {
        InputFrame tb;
        tb.mouse = {840.0f, 360.0f};
        tb.toggleCameraPressed = true;
        s.step(tb);
        s.idle(18, {840.0f, 360.0f});
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(12, {820.0f, 360.0f});
        game.debugSpawnEnemyAt(1.75, 2.32, 1);
        game.debugSpawnEnemyAt(-2.15, 1.25, 2);
        const V2 aim = game.debugProject(1.75, 2.32, 0.8);
        s.idle(25, aim);
        InputFrame cast;
        cast.mouse = game.debugProject(7.5, 2.35, 0.8);
        cast.castPressed = true;
        s.step(cast);
        InputFrame hold;
        hold.mouse = aim;
        for (int i = 0; i < 4; ++i) s.step(hold);
        InputFrame slash;
        slash.mouse = aim;
        slash.attackPressed = true;
        s.step(slash);
        for (int i = 0; i < 3; ++i) s.step(hold);
        InputFrame guard;
        guard.mouse = aim;
        guard.blockHeld = true;
        s.step(guard);
        s.step(guard);
        shot("combat");
    }

    // 5. Altar ready (five stones, prompt visible, marker pulsing) ------------
    {
        game.debugRestorePlayer();
        game.debugSetStones(5);
        game.debugSetPlayer(re::ALTAR_X, re::ALTAR_Z + 3.2);
        const V2 altarAim = game.debugProject(re::ALTAR_X, re::ALTAR_Z, 0.8);
        s.idle(48, altarAim);
        shot("altar_ready");

        // 6. Field manual overlaying the frozen game -------------------------
        InputFrame hf;
        hf.mouse = altarAim;
        hf.helpPressed = true;
        s.step(hf);
        shot("help");
        InputFrame hc;
        hc.mouse = altarAim;
        hc.helpPressed = true;
        s.step(hc);

        // 7. Pause menu -------------------------------------------------------
        InputFrame pf;
        pf.mouse = {640.0f, 360.0f};
        pf.pausePressed = true;
        s.step(pf);
        shot("pause");

        InputFrame pr;
        pr.mouse = altarAim;
        pr.escapePressed = true;
        s.step(pr);

        // 8. Victory ----------------------------------------------------------
        InputFrame offer;
        offer.mouse = altarAim;
        offer.interactPressed = true;
        s.step(offer);
        s.idle(28, altarAim);
        shot("victory");
    }

    // 9. Defeat ---------------------------------------------------------------
    {
        InputFrame rf;
        rf.mouse = {820.0f, 360.0f};
        rf.restartPressed = true;
        s.step(rf);
        s.idle(10, {820.0f, 360.0f});
        game.debugRestorePlayer();
        game.debugSetPlayer(-0.6, 2.6);
        s.idle(6, {820.0f, 360.0f});
        game.debugRestorePlayer();
        game.debugPlayer().hp = 12.0f;
        game.debugSpawnEnemyAt(1.5, 2.6, 2);
        int guard = 0;
        while (game.state() == ScreenState::Playing && guard++ < 200) s.idle(1, {820.0f, 360.0f});
        s.idle(24, {640.0f, 360.0f});
        shot("defeat");
    }

    std::printf("\nCAPTURE RESULT: %d saved, %d failed -> %s\n", okCount, failCount, dir.string().c_str());
    std::fflush(stdout);
    return failCount == 0 ? 0 : 1;
}
