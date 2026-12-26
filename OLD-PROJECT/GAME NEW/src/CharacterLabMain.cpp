#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "AutomationSupport.hpp"
#include "BiomechanicsMetrics.hpp"
#include "CharacterBuilder.hpp"
#include "CharacterLabPreview.hpp"
#include "CharacterLabUi.hpp"
#include "CharacterPresentation.hpp"
#include "CollisionWorld.hpp"
#include "CombatSandbox.hpp"
#include "DebugLayers.hpp"
#include "FrameProfiler.hpp"
#include "LabSessionRecorder.hpp"
#include "MathSmoothing.hpp"
#include "OrbitCamera.hpp"
#include "PropertyInspector.hpp"
#include "WorldSandbox.hpp"
#include "raylib.h"
#include "rlgl.h"

namespace {

// Lab-only tuning exposed through the reusable property inspector. Values are
// owned by main and edited live; they never enter gameplay.
struct LabTunables {
    float autoOrbitSpeed = 90.0f;
    float previewTimeScale = 1.0f;
    float jointMarkerScale = 1.0f;
    int hierarchyAlpha = 150;
    bool cameraFollowsJump = true;
    bool attackPreview = false;
    float attackPreviewPhase = 0.5f;
};

Color MixColor(Color from, Color to, float t)
{
    t = math::Saturate(t);
    return {
        static_cast<unsigned char>(static_cast<float>(from.r) + (static_cast<float>(to.r) - static_cast<float>(from.r)) * t),
        static_cast<unsigned char>(static_cast<float>(from.g) + (static_cast<float>(to.g) - static_cast<float>(from.g)) * t),
        static_cast<unsigned char>(static_cast<float>(from.b) + (static_cast<float>(to.b) - static_cast<float>(from.b)) * t),
        255};
}

void DrawStudioBackdrop()
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();

    const Color top{110, 114, 120, 255};
    const Color bottom{190, 192, 194, 255};
    constexpr int bands = 48;
    for (int i = 0; i < bands; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(bands - 1);
        t = t * t * (3.0f - 2.0f * t);
        DrawRectangle(0, i * height / bands, width, height / bands + 1, MixColor(top, bottom, t));
    }

    const Vector2 center{static_cast<float>(width) * 0.5f, static_cast<float>(height) * 0.50f};
    for (int i = 10; i >= 1; --i) {
        const float scale = static_cast<float>(i) / 10.0f;
        DrawEllipse(static_cast<int>(center.x),
                    static_cast<int>(center.y),
                    static_cast<float>(width) * 0.40f * scale,
                    static_cast<float>(height) * 0.26f * scale,
                    Fade(Color{255, 255, 255, 255}, 0.020f));
    }
}

void DrawStudioFloor()
{
    constexpr float gridExtent = 24.0f;
    DrawPlane({0.0f, 0.0f, 0.0f}, {80.0f, 80.0f}, {168, 170, 170, 255});

    for (int i = -static_cast<int>(gridExtent); i <= static_cast<int>(gridExtent); ++i) {
        const bool major = i % 5 == 0;
        const Color color = major ? Fade(Color{52, 58, 66, 255}, 0.24f)
                                  : Fade(Color{52, 58, 66, 255}, 0.09f);
        DrawLine3D({static_cast<float>(i), 0.002f, -gridExtent},
                   {static_cast<float>(i), 0.002f, gridExtent},
                   color);
        DrawLine3D({-gridExtent, 0.002f, static_cast<float>(i)},
                   {gridExtent, 0.002f, static_cast<float>(i)},
                   color);
    }

    DrawLine3D({-gridExtent, 0.004f, 0.0f}, {gridExtent, 0.004f, 0.0f}, Fade(Color{210, 96, 88, 255}, 0.45f));
    DrawLine3D({0.0f, 0.004f, -gridExtent}, {0.0f, 0.004f, gridExtent}, Fade(Color{88, 142, 210, 255}, 0.45f));

    constexpr int ringSegments = 96;
    const float ringRadii[] = {1.5f, 2.4f, 3.5f};
    for (float radius : ringRadii) {
        const float strength = radius < 2.0f ? 0.30f : 0.18f;
        for (int segment = 0; segment < ringSegments; ++segment) {
            const float a0 = static_cast<float>(segment) / ringSegments * math::kTwoPi;
            const float a1 = static_cast<float>(segment + 1) / ringSegments * math::kTwoPi;
            DrawLine3D({std::cos(a0) * radius, 0.006f, std::sin(a0) * radius},
                       {std::cos(a1) * radius, 0.006f, std::sin(a1) * radius},
                       Fade(Color{44, 50, 58, 255}, strength));
        }
    }
}

void DrawVignette()
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    constexpr int bands = 12;
    for (int i = 0; i < bands; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(bands);
        const unsigned char alpha = static_cast<unsigned char>(26.0f * (1.0f - t) * (1.0f - t));
        const int bandHeight = height / bands + 1;
        const int bandWidth = width / bands + 1;
        DrawRectangle(0, i * height / bands, width, bandHeight, {0, 0, 0, alpha});
        DrawRectangle(0, height - (i + 1) * height / bands, width, bandHeight, {0, 0, 0, alpha});
        DrawRectangle(i * width / bands, 0, bandWidth, height, {0, 0, 0, alpha});
        DrawRectangle(width - (i + 1) * width / bands, 0, bandWidth, height, {0, 0, 0, alpha});
    }
}

Vector3 JointPosition(const CharacterDebugJoint& joint)
{
    return {joint.world.m12, joint.world.m13, joint.world.m14};
}

Color JointColor(std::size_t index, std::size_t count)
{
    const float t = count > 1 ? static_cast<float>(index) / static_cast<float>(count - 1) : 0.0f;
    return MixColor(Color{92, 156, 214, 255}, Color{214, 168, 96, 255}, t);
}

bool IsKeyJoint(std::size_t index)
{
    const PartId keyJoints[] = {
        PartId::Root, PartId::Pelvis, PartId::Chest, PartId::Head,
        PartId::HandLeft, PartId::HandRight, PartId::BootLeft, PartId::BootRight};
    for (PartId id : keyJoints) {
        if (index == static_cast<std::size_t>(id)) {
            return true;
        }
    }
    return false;
}

void DrawFacingArrow(const PlayerRenderSnapshot& snapshot)
{
    const Vector3 forward{-std::sin(snapshot.facingYaw), 0.0f, -std::cos(snapshot.facingYaw)};
    const Vector3 arrowStart{snapshot.position.x, 0.02f, snapshot.position.z};
    const Vector3 arrowEnd = Vector3Add(arrowStart, Vector3Scale(forward, 0.9f));
    const Vector3 arrowRight{std::cos(snapshot.facingYaw), 0.0f, -std::sin(snapshot.facingYaw)};
    DrawLine3D(arrowStart, arrowEnd, Fade({198, 162, 96, 255}, 0.85f));
    DrawLine3D(arrowEnd,
               Vector3Add(Vector3Add(arrowEnd, Vector3Scale(forward, -0.18f)),
                          Vector3Scale(arrowRight, 0.10f)),
               Fade({198, 162, 96, 255}, 0.85f));
    DrawLine3D(arrowEnd,
               Vector3Add(Vector3Add(arrowEnd, Vector3Scale(forward, -0.18f)),
                          Vector3Scale(arrowRight, -0.10f)),
               Fade({198, 162, 96, 255}, 0.85f));
}

void DrawCharacterDebug(const CharacterDebugFrame& frame,
                        const PlayerRenderSnapshot& snapshot,
                        const DebugLayerRegistry& layers,
                        const LabTunables& tunables)
{
    if (layers.Enabled(DebugLayerId::Bones)) {
        for (std::size_t i = 0; i < frame.jointCount; ++i) {
            const int parent = frame.joints[i].parent;
            if (parent < 0) {
                continue;
            }
            Color color = JointColor(i, frame.jointCount);
            color.a = static_cast<unsigned char>(tunables.hierarchyAlpha);
            DrawLine3D(JointPosition(frame.joints[i]),
                       JointPosition(frame.joints[static_cast<std::size_t>(parent)]),
                       color);
        }
    }

    if (layers.Enabled(DebugLayerId::Joints)) {
        const float radius = 0.018f * tunables.jointMarkerScale;
        for (std::size_t i = 0; i < frame.jointCount; ++i) {
            Color color = JointColor(i, frame.jointCount);
            color.a = 220;
            DrawSphereEx(JointPosition(frame.joints[i]), radius, 5, 7, color);
        }
    }

    if (layers.Enabled(DebugLayerId::Axes)) {
        constexpr float axisLength = 0.12f;
        for (std::size_t i = 0; i < frame.jointCount; ++i) {
            if (!IsKeyJoint(i)) {
                continue;
            }
            const Matrix& world = frame.joints[i].world;
            const Vector3 origin{world.m12, world.m13, world.m14};
            DrawLine3D(origin,
                       Vector3Add(origin, {world.m0 * axisLength, world.m1 * axisLength, world.m2 * axisLength}),
                       {210, 90, 85, 220});
            DrawLine3D(origin,
                       Vector3Add(origin, {world.m4 * axisLength, world.m5 * axisLength, world.m6 * axisLength}),
                       {110, 200, 110, 220});
            DrawLine3D(origin,
                       Vector3Add(origin, {world.m8 * axisLength, world.m9 * axisLength, world.m10 * axisLength}),
                       {90, 145, 220, 220});
        }
    }

    if (layers.Enabled(DebugLayerId::Balance)) {
        const Vector3 leftFoot = frame.leftFoot;
        const Vector3 rightFoot = frame.rightFoot;
        const float supportTotal = frame.mechanics.supportLeft + frame.mechanics.supportRight;
        const Vector3 supportCenter = supportTotal > math::kEpsilon
            ? Vector3Lerp(leftFoot, rightFoot, frame.mechanics.supportRight / supportTotal)
            : Vector3Lerp(leftFoot, rightFoot, 0.5f);

        DrawSphereEx(frame.centerOfMass, 0.060f, 8, 10, {224, 184, 96, 220});
        DrawLine3D(leftFoot, rightFoot, Fade({200, 170, 120, 255}, 0.55f));
        DrawLine3D(frame.centerOfMass, supportCenter, Fade({224, 184, 96, 255}, 0.60f));
        DrawLine3D(frame.centerOfMass, {frame.centerOfMass.x, 0.0f, frame.centerOfMass.z},
                   Fade({224, 184, 96, 255}, 0.35f));
        DrawSphereEx(supportCenter, 0.045f, 6, 8, {180, 200, 220, 200});
        DrawSphereEx({frame.centerOfMass.x, 0.01f, frame.centerOfMass.z}, 0.035f, 5, 7,
                     Fade({224, 184, 96, 255}, 0.80f));
        DrawSphereEx(leftFoot, 0.055f, 6, 8,
                     Fade({205, 92, 82, 255}, 0.30f + 0.70f * frame.mechanics.supportLeft));
        DrawSphereEx(rightFoot, 0.055f, 6, 8,
                     Fade({92, 150, 215, 255}, 0.30f + 0.70f * frame.mechanics.supportRight));
    }

    if (layers.Enabled(DebugLayerId::GroundContact)) {
        const Vector3 leftGround{frame.leftFoot.x, 0.0f, frame.leftFoot.z};
        const Vector3 rightGround{frame.rightFoot.x, 0.0f, frame.rightFoot.z};
        DrawLine3D(frame.leftFoot, leftGround, Fade({205, 92, 82, 255}, 0.50f));
        DrawLine3D(frame.rightFoot, rightGround, Fade({92, 150, 215, 255}, 0.50f));
        DrawSphereEx(leftGround, 0.035f, 5, 7, Fade({205, 92, 82, 255}, 0.60f));
        DrawSphereEx(rightGround, 0.035f, 5, 7, Fade({92, 150, 215, 255}, 0.60f));
    }

    if (layers.Enabled(DebugLayerId::Bounds)) {
        Vector3 minimum{1.0e9f, 1.0e9f, 1.0e9f};
        Vector3 maximum{-1.0e9f, -1.0e9f, -1.0e9f};
        for (std::size_t i = 0; i < frame.jointCount; ++i) {
            const Vector3 position = JointPosition(frame.joints[i]);
            minimum.x = position.x < minimum.x ? position.x : minimum.x;
            minimum.y = position.y < minimum.y ? position.y : minimum.y;
            minimum.z = position.z < minimum.z ? position.z : minimum.z;
            maximum.x = position.x > maximum.x ? position.x : maximum.x;
            maximum.y = position.y > maximum.y ? position.y : maximum.y;
            maximum.z = position.z > maximum.z ? position.z : maximum.z;
        }
        const Vector3 corners[8] = {
            {minimum.x, minimum.y, minimum.z},
            {maximum.x, minimum.y, minimum.z},
            {minimum.x, maximum.y, minimum.z},
            {maximum.x, maximum.y, minimum.z},
            {minimum.x, minimum.y, maximum.z},
            {maximum.x, minimum.y, maximum.z},
            {minimum.x, maximum.y, maximum.z},
            {maximum.x, maximum.y, maximum.z}};
        const int edges[12][2] = {
            {0, 1}, {1, 3}, {3, 2}, {2, 0},
            {4, 5}, {5, 7}, {7, 6}, {6, 4},
            {0, 4}, {1, 5}, {2, 6}, {3, 7}};
        for (const auto& edge : edges) {
            DrawLine3D(corners[edge[0]], corners[edge[1]], Fade({198, 162, 96, 255}, 0.40f));
        }
    }

    if (layers.Enabled(DebugLayerId::Facing)) {
        DrawFacingArrow(snapshot);
    }
}

// Command-line automation mode. It drives the same preview and presentation
// code path as the interactive laboratory, but with a fixed timestep, a hidden
// window, and scripted scenario transitions, so validation runs unattended and
// deterministically without stealing focus from the developer. Frames are read
// back from the render pipeline (raylib framebuffer), never from the desktop.
//
// Per-frame CPU samples feed a median-based performance gate: a shared
// machine's occasional stalls do not move the median, while a real regression
// does.
struct AutomationFrameTimes {
    static constexpr std::size_t kCapacity = 512;

    std::array<float, kCapacity> samples{};
    std::size_t count = 0;

    void Push(float milliseconds)
    {
        if (count < samples.size()) {
            samples[count++] = milliseconds;
        }
    }

    void Reset()
    {
        count = 0;
    }

    float Percentile(float fraction) const
    {
        if (count == 0) {
            return 0.0f;
        }
        std::array<float, kCapacity> sorted = samples;
        std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(count));
        const float clamped = math::Clamp(fraction, 0.0f, 1.0f);
        const std::size_t index = static_cast<std::size_t>(
            clamped * static_cast<float>(count - 1) + 0.5f);
        return sorted[index < count ? index : count - 1];
    }

    float Maximum() const
    {
        return Percentile(1.0f);
    }
};

struct AutomationRun {
    bool active = false;
    bool combatMode = false;
    bool worldMode = false;
    bool perceptionMode = false;
    bool updateBaseline = false;
    const char* outputDirectory = "reports/automation";
    std::size_t scenarioIndex = 0;
    int frameInScenario = 0;
    int settleFrames = 330; // 5.5 s at the fixed 60 Hz step
    int exportedScenarios = 0;
    int failedScenarios = 0;
    bool finished = false;

    // Unattended gates. Frame times are CPU time up to (not including)
    // EndDrawing, so a hidden window's swap behavior cannot pollute them.
    PerformanceGate performance{};
    AutomationFrameTimes frameTimes{};
    int regressionFailures = 0;
    int visualFailures = 0;
    int performanceFailures = 0;
};

void ResetAutomationScenarioStats(AutomationRun& run)
{
    run.frameTimes.Reset();
}

// Number of scenarios the active automation mode runs, one per mode.
std::size_t AutomationScenarioCount(const AutomationRun& run)
{
    if (run.worldMode) {
        return static_cast<std::size_t>(WorldScriptScenario::Count);
    }
    if (run.perceptionMode) {
        return static_cast<std::size_t>(PerceptionScenario::Count);
    }
    if (run.combatMode) {
        return static_cast<std::size_t>(CombatScenario::Count) - 1;
    }
    return static_cast<std::size_t>(LabState::Count);
}

void ExportAutomationScenario(AutomationRun& run,
                              const LabUiModel& uiModel,
                              const OrbitCamera& camera,
                              const BiomechanicsMetricsSampler& metrics,
                              const char* scenario,
                              int extraFailures)
{
    char reportPath[192] = "";
    if (ExportLaboratoryReport(uiModel, camera, reportPath, sizeof(reportPath))) {
        if (!DirectoryExists(run.outputDirectory)) {
            MakeDirectory(run.outputDirectory);
        }
        char target[256];
        std::snprintf(target, sizeof(target), "%s/%s.md", run.outputDirectory, scenario);
        std::remove(target);
        if (std::rename(reportPath, target) == 0) {
            ++run.exportedScenarios;
        }
    }

    if (run.updateBaseline) {
        metrics.SaveBaseline("recordings/baseline.biometrics", scenario);
    }

    char shotPath[256];
    std::snprintf(shotPath, sizeof(shotPath), "%s/%s.png", run.outputDirectory, scenario);
    TakeScreenshot(shotPath);

    int failures = extraFailures;
    for (std::size_t i = 0; i < kMetricCount; ++i) {
        const MetricId id = static_cast<MetricId>(i);
        if (ClassifyMetric(id, metrics.History(id).Maximum()) == MetricStatus::Failure) {
            ++failures;
        }
    }

    // Regression gate: a loaded baseline turns metric deltas into a pass/fail
    // comparison. Updating the baseline intentionally skips the gate.
    int regressions = 0;
    if (metrics.HasBaseline() && !run.updateBaseline) {
        for (std::size_t i = 0; i < kMetricCount; ++i) {
            if (metrics.Regressed(static_cast<MetricId>(i))) {
                ++regressions;
            }
        }
        run.regressionFailures += regressions;
        failures += regressions;
    }

    // Visual gate: compare the captured framebuffer with the stored reference.
    char referencePath[256];
    std::snprintf(referencePath, sizeof(referencePath),
                  "recordings/visual/%s.png", scenario);
    const Image screen = LoadImageFromScreen();
    const ImageComparison comparison =
        CompareImageToReference(screen, referencePath, 12, 0.005f);
    if (run.updateBaseline) {
        SaveImageReference(screen, referencePath);
    } else if (comparison.referenceAvailable && !comparison.passed) {
        ++run.visualFailures;
        ++failures;
    }
    UnloadImage(screen);

    // Performance gate: median frame time against an absolute budget and a
    // relative regression limit. Median, not mean: robust to OS preemption.
    const float typicalMs = run.frameTimes.Percentile(0.5f);
    const float p90Ms = run.frameTimes.Percentile(0.9f);
    const float maximumMs = run.frameTimes.Maximum();
    float baselineMs = -1.0f;
    // Budget: 30 FPS floor for a debug lab on shared hardware. The relative
    // limit is deliberately generous (2x) because process CPU time still
    // varies with machine load; it catches genuine regressions, not noise.
    // A tight budget needs a dedicated benchmark machine.
    const bool performancePassed = run.performance.Evaluate(scenario,
                                                            typicalMs,
                                                            maximumMs,
                                                            33.3f,
                                                            1.0f,
                                                            baselineMs);
    if (!performancePassed && !run.updateBaseline) {
        ++run.performanceFailures;
        ++failures;
    }
    if (run.updateBaseline) {
        run.performance.Set(scenario, typicalMs, maximumMs);
    }

    if (failures > 0) {
        ++run.failedScenarios;
    }
    std::printf("auto-validate %-13s failures=%d | cpu %.2f ms median (%.2f p90, %.2f max, base %.2f) | visual %.3f%% %s\n",
                scenario,
                failures,
                static_cast<double>(typicalMs),
                static_cast<double>(p90Ms),
                static_cast<double>(maximumMs),
                static_cast<double>(baselineMs),
                static_cast<double>(comparison.differingRatio) * 100.0,
                comparison.referenceAvailable
                    ? (comparison.passed ? "ok" : "FAIL")
                    : (run.updateBaseline ? "saved" : "no reference"));
    std::fflush(stdout);
}

} // namespace

int main(int argc, char** argv)
{
    AutomationRun automation;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--auto-validate") == 0) {
            automation.active = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                automation.outputDirectory = argv[++i];
            }
        } else if (std::strcmp(argv[i], "--auto-combat") == 0) {
            automation.active = true;
            automation.combatMode = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                automation.outputDirectory = argv[++i];
            }
        } else if (std::strcmp(argv[i], "--auto-world") == 0) {
            automation.active = true;
            automation.worldMode = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                automation.outputDirectory = argv[++i];
            }
        } else if (std::strcmp(argv[i], "--auto-perception") == 0) {
            automation.active = true;
            automation.perceptionMode = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                automation.outputDirectory = argv[++i];
            }
        } else if (std::strcmp(argv[i], "--update-baseline") == 0) {
            automation.updateBaseline = true;
        }
    }

    unsigned int windowFlags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT;
    if (automation.active) {
        // Hidden and unthrottled: the run is frame-count driven and the
        // performance gate measures CPU time, not swap-block time.
        windowFlags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIDDEN;
        automation.performance.Load("recordings/baseline.performance");
        if (!DirectoryExists("recordings/visual")) {
            MakeDirectory("recordings/visual");
        }
    }
    SetConfigFlags(windowFlags);
    InitWindow(1280, 720, "Character Laboratory - Procedural Body Workspace");
    SetWindowMinSize(960, 600);
    SetTargetFPS(automation.active ? 0 : 144);

    {
        UiFonts fonts;

        CharacterPresentationConfig characterConfig{};
        characterConfig.body.quality.limbSegments = 24;
        characterConfig.body.quality.torsoSegments = 28;
        characterConfig.body.quality.clothSegments = 14;
        characterConfig.body.quality.sphereRings = 22;
        characterConfig.body.quality.sphereSlices = 30;
        characterConfig.body.quality.bootSegments = 18;
        characterConfig.body.quality.shadowSegments = 32;
        characterConfig.shadowOpacity = 0.12f;

        CharacterPresentation character(characterConfig);
        CollisionWorld ground;
        ground.AddBox({0.0f, -0.5f, 0.0f}, {60.0f, 1.0f, 60.0f});

        OrbitCameraConfig orbitConfig{};
        // Perception automation frames the whole sensing layout from above;
        // every other mode keeps its established framing.
        orbitConfig.defaultDistance = automation.active
            ? (automation.perceptionMode ? 12.0f : 2.6f)
            : 3.6f;
        orbitConfig.fieldOfView = 42.0f;
        OrbitCamera camera(orbitConfig);
        LabPreviewConfig previewConfig{};
        LabPreviewDriver preview(previewConfig);

        DebugLayerRegistry layers;
        LabTunables tunables;
        PropertyInspector properties;
        properties.AddFloat("PREVIEW", "Time Scale", &tunables.previewTimeScale, 0.05f, 2.0f, 0.05f);
        properties.AddFloat("CAMERA", "Orbit Speed", &tunables.autoOrbitSpeed, 0.0f, 360.0f, 10.0f);
        properties.AddBool("CAMERA", "Follow Jump", &tunables.cameraFollowsJump);
        properties.AddFloat("DEBUG", "Joint Marker Scale", &tunables.jointMarkerScale, 0.25f, 4.0f, 0.25f);
        properties.AddInt("DEBUG", "Hierarchy Alpha", &tunables.hierarchyAlpha, 30, 255, 15);
        properties.AddBool("COMBAT", "Attack Preview", &tunables.attackPreview);
        properties.AddFloat("COMBAT", "Attack Phase", &tunables.attackPreviewPhase, 0.0f, 1.0f, 0.01f);

        LabSessionRecorder recorder;
        FrameProfiler profiler;
        BiomechanicsMetricsSampler metrics;
        CombatSandbox sandbox;
        WorldSandbox worldSandbox;
        PerceptionSandbox perceptionSandbox;
        PerceptionMetricsSampler perceptionMetrics;
        LabInspectorPage page = LabInspectorPage::Body;
        int selectedJoint = 0;
        bool reportRequested = false;
        char actionMessage[192] = "";
        float actionMessageTime = 0.0f;

        auto setAction = [&actionMessage, &actionMessageTime](const char* text) {
            std::snprintf(actionMessage, sizeof(actionMessage), "%s", text);
            actionMessageTime = 4.0f;
        };
        auto setActionFormat = [&actionMessage, &actionMessageTime](const char* format, const char* value) {
            std::snprintf(actionMessage, sizeof(actionMessage), format, value);
            actionMessageTime = 4.0f;
        };
        const char* baselinePath = "recordings/baseline.biometrics";

        bool cursorLocked = true;
        bool ignoreMouseDelta = true;
        bool autoOrbit = true;
        bool showChannels = true;
        bool showInspector = true;
        bool showHelp = true;
        bool showUi = true;
        bool paused = false;
        bool screenshotRequested = false;
        int screenshotIndex = 0;
        float inspectorScroll = 0.0f;

        DisableCursor();

        while (!WindowShouldClose()) {
            const std::clock_t frameCpuStart = std::clock();
            // Automation uses a fixed timestep so runs are deterministic and
            // independent of machine speed.
            const float frameDelta = automation.active
                ? (1.0f / 60.0f)
                : math::Clamp(GetFrameTime(), 0.0f, 0.05f);
            profiler.BeginFrame();

            LabPose activePose = preview.Pose();
            bool playbackFrame = false;
            float playbackDelta = frameDelta;

            if (automation.active && automation.frameInScenario == 0) {
                paused = false;
                autoOrbit = false;
                ResetAutomationScenarioStats(automation);
                // Deterministic scene setup: every automation capture uses the
                // same framed view instead of inheriting interactive camera
                // state. Perception runs use the top view so the whole sensing
                // layout (cones, vision lines, memory markers) is in frame.
                camera.ApplyPreset(automation.perceptionMode ? OrbitPreset::Top
                                                             : OrbitPreset::Front);
                if (automation.worldMode) {
                    worldSandbox.SetScenario(static_cast<WorldScriptScenario>(automation.scenarioIndex));
                    worldSandbox.RunAll();
                    metrics.LoadBaseline(baselinePath, WorldScriptScenarioName(worldSandbox.Scenario()));
                } else if (automation.perceptionMode) {
                    perceptionSandbox.SetScenario(static_cast<PerceptionScenario>(automation.scenarioIndex));
                    perceptionMetrics.Reset();
                    // Show the Perception page in the capture so its layout is
                    // rendered by the pipeline, not just compiled.
                    page = LabInspectorPage::Perception;
                    metrics.LoadBaseline(baselinePath, PerceptionScenarioName(perceptionSandbox.Scenario()));
                } else if (automation.combatMode) {
                    sandbox.SetScenario(static_cast<CombatScenario>(1 + automation.scenarioIndex));
                    metrics.LoadBaseline(baselinePath, CombatScenarioName(sandbox.Scenario()));
                } else {
                    const LabState scenarioState = static_cast<LabState>(automation.scenarioIndex);
                    preview.SetState(scenarioState);
                    metrics.LoadBaseline(baselinePath, LabStateName(scenarioState));
                }
            }

            {
                ScopedProfileTimer updateTimer(profiler, ProfileSection::Update);

                if (IsKeyPressed(KEY_LEFT_ALT) || IsKeyPressed(KEY_RIGHT_ALT)) {
                    cursorLocked = !cursorLocked;
                    ignoreMouseDelta = true;
                    if (cursorLocked) {
                        DisableCursor();
                    } else {
                        EnableCursor();
                    }
                }

                const KeyboardKey stateKeys[] = {
                    KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE, KEY_SIX,
                    KEY_SEVEN, KEY_EIGHT, KEY_NINE, KEY_ZERO, KEY_MINUS, KEY_EQUAL};
                for (std::size_t i = 0; i < sizeof(stateKeys) / sizeof(stateKeys[0]); ++i) {
                    if (IsKeyPressed(stateKeys[i])) {
                        preview.SetState(static_cast<LabState>(i));
                        paused = false;
                        // Baselines are per scenario; switching scenario loads
                        // the matching one, or clear.
                        metrics.LoadBaseline(baselinePath, LabStateName(static_cast<LabState>(i)));
                    }
                }

                const KeyboardKey layerKeys[] = {
                    KEY_B, KEY_J, KEY_X, KEY_C, KEY_K, KEY_F, KEY_G, KEY_W};
                for (KeyboardKey key : layerKeys) {
                    if (IsKeyPressed(key)) {
                        layers.HandleShortcut(key);
                    }
                }

                if (IsKeyPressed(KEY_O)) {
                    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
                        worldSandbox.CycleScenario(1);
                        setActionFormat("World scenario: %s",
                                        WorldScriptScenarioName(worldSandbox.Scenario()));
                    } else {
                        const int next = (static_cast<int>(sandbox.Scenario()) + 1)
                            % static_cast<int>(CombatScenario::Count);
                        sandbox.SetScenario(static_cast<CombatScenario>(next));
                        setActionFormat("Combat scenario: %s",
                                        CombatScenarioName(sandbox.Scenario()));
                    }
                }

                if (IsKeyPressed(KEY_N)) {
                    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)
                        || worldSandbox.Finished()) {
                        worldSandbox.Reset();
                        setAction("World script restarted");
                    } else {
                        worldSandbox.StepOnce();
                        const WorldSandboxReport& worldReport = worldSandbox.Report();
                        const WorldScriptStepResult& last = worldReport.results[worldReport.steps - 1];
                        std::snprintf(actionMessage, sizeof(actionMessage),
                                      "World step %d/%d: %s %s",
                                      static_cast<int>(worldReport.steps),
                                      static_cast<int>(worldSandbox.StepCount()),
                                      WorldStepKindName(last.kind),
                                      last.passed ? "PASS" : "FAIL");
                        actionMessageTime = 4.0f;
                    }
                }

                // Perception: Q advances one script step (free decay steps once
                // the script is done), Shift+Q cycles scenarios. Automation
                // advances exactly one fixed step per frame.
                bool perceptionStepped = false;
                if (automation.active && automation.perceptionMode) {
                    perceptionStepped = perceptionSandbox.StepOnce();
                } else if (IsKeyPressed(KEY_Q)) {
                    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
                        perceptionSandbox.CycleScenario(1);
                        perceptionMetrics.Reset();
                        setActionFormat("Perception scenario: %s",
                                        PerceptionScenarioName(perceptionSandbox.Scenario()));
                    } else if (perceptionSandbox.Finished()) {
                        perceptionSandbox.StepFree();
                        perceptionStepped = true;
                        setAction("Perception free step (memory decay)");
                    } else {
                        perceptionStepped = perceptionSandbox.StepOnce();
                    }
                }
                if (perceptionStepped) {
                    const PerceptionStepStats& stats = perceptionSandbox.LastStep().stats;
                    PerceptionFrameInput input;
                    input.visible = stats.visible;
                    input.occluded = stats.occluded;
                    input.heard = stats.heard;
                    input.memoryEntries = stats.memoryEntries;
                    input.meanConfidence = stats.meanConfidence;
                    input.evictions = stats.evictions;
                    perceptionMetrics.BeginFrame(input);
                }

                if (IsKeyPressed(KEY_T)) {
                    autoOrbit = !autoOrbit;
                }
                if (IsKeyPressed(KEY_M)) {
                    showChannels = !showChannels;
                }
                if (IsKeyPressed(KEY_I)) {
                    showInspector = !showInspector;
                }
                if (IsKeyPressed(KEY_H)) {
                    showHelp = !showHelp;
                }
                if (IsKeyPressed(KEY_U)) {
                    showUi = !showUi;
                }
                if (IsKeyPressed(KEY_V)) {
                    camera.CyclePreset();
                }
                if (IsKeyPressed(KEY_R)) {
                    camera.Reset();
                }
                if (IsKeyPressed(KEY_TAB)) {
                    const int count = static_cast<int>(LabInspectorPage::Count);
                    page = static_cast<LabInspectorPage>((static_cast<int>(page) + 1) % count);
                }
                if (IsKeyPressed(KEY_LEFT_BRACKET)) {
                    --selectedJoint;
                }
                if (IsKeyPressed(KEY_RIGHT_BRACKET)) {
                    ++selectedJoint;
                }
                if (IsKeyPressed(KEY_SPACE)) {
                    paused = !paused;
                }
                if (IsKeyPressed(KEY_COMMA)) {
                    tunables.attackPreview = !tunables.attackPreview;
                    setActionFormat("Attack preview: %s",
                                    tunables.attackPreview ? "locked phase" : "running cycle");
                }
                if (IsKeyPressed(KEY_PERIOD) || IsKeyPressedRepeat(KEY_PERIOD)) {
                    const float direction = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))
                        ? -0.05f
                        : 0.05f;
                    tunables.attackPreviewPhase = math::Clamp(
                        tunables.attackPreviewPhase + direction, 0.0f, 1.0f);
                    tunables.attackPreview = true;
                }
                if (IsKeyPressed(KEY_P)) {
                    screenshotRequested = true;
                }

                if (page == LabInspectorPage::Properties) {
                    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) {
                        properties.MoveSelection(1);
                    }
                    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) {
                        properties.MoveSelection(-1);
                    }
                    const bool fine = IsKeyDown(KEY_LEFT_SHIFT);
                    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT)) {
                        properties.AdjustSelection(1, fine);
                    }
                    if (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT)) {
                        properties.AdjustSelection(-1, fine);
                    }
                    if (IsKeyPressed(KEY_BACKSPACE)) {
                        properties.ResetSelection();
                    }
                }

                // The inspector scrolls when its content is taller than the
                // panel (the page layouts target the 960x600 minimum).
                if (showInspector) {
                    if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressedRepeat(KEY_PAGE_UP)) {
                        inspectorScroll = math::Max(0.0f, inspectorScroll - 120.0f);
                    }
                    if (IsKeyPressed(KEY_PAGE_DOWN) || IsKeyPressedRepeat(KEY_PAGE_DOWN)) {
                        inspectorScroll += 120.0f;
                    }
                    if (IsKeyPressed(KEY_HOME)) {
                        inspectorScroll = 0.0f;
                    }
                }

                if (IsKeyPressed(KEY_F5)) {
                    reportRequested = true;
                }
                if (IsKeyPressed(KEY_F6)) {
                    if (recorder.IsRecording()) {
                        recorder.StopRecording();
                    } else {
                        recorder.StartRecording();
                        paused = false;
                    }
                }
                if (IsKeyPressed(KEY_F7)) {
                    if (recorder.IsPlaying()) {
                        recorder.StopPlayback();
                    } else if (recorder.BeginPlayback()) {
                        paused = false;
                    }
                }
                if (IsKeyPressed(KEY_F8)) {
                    if (!DirectoryExists("recordings")) {
                        MakeDirectory("recordings");
                    }
                    const bool saved = recorder.Save("recordings/session.labrec");
                    setAction(saved ? "Recording saved to recordings/session.labrec"
                                    : "Recording save failed (nothing recorded?)");
                }
                if (IsKeyPressed(KEY_F9)) {
                    const bool loaded = recorder.Load("recordings/session.labrec");
                    setAction(loaded ? "Recording loaded from recordings/session.labrec"
                                     : "Recording load failed");
                }
                if (IsKeyPressed(KEY_F10)) {
                    if (!DirectoryExists("recordings")) {
                        MakeDirectory("recordings");
                    }
                    const char* scenario = LabStateName(preview.State());
                    const bool saved = metrics.SaveBaseline(baselinePath, scenario);
                    setActionFormat(saved ? "Baseline saved for %s" : "Baseline save failed for %s",
                                    scenario);
                }
                if (IsKeyPressed(KEY_F11)) {
                    const char* scenario = LabStateName(preview.State());
                    const bool loaded = metrics.LoadBaseline(baselinePath, scenario);
                    setActionFormat(loaded ? "Baseline loaded for %s" : "No baseline for %s",
                                    scenario);
                }

                Vector2 mouseDelta{};
                if (!ignoreMouseDelta) {
                    mouseDelta = GetMouseDelta();
                }
                ignoreMouseDelta = false;

                OrbitCameraInput cameraInput{};
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                    cameraInput.orbitDelta = mouseDelta;
                }
                if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
                    cameraInput.panDelta = mouseDelta;
                }
                const float wheel = GetMouseWheelMove();
                if (showInspector && GetMouseX() >= static_cast<float>(GetScreenWidth()) - 358.0f
                    && GetMouseY() >= 78.0f) {
                    // Wheel over the inspector scrolls it instead of zooming.
                    inspectorScroll = math::Max(0.0f, inspectorScroll - wheel * 60.0f);
                } else {
                    cameraInput.zoomDelta = wheel;
                }
                if (autoOrbit) {
                    cameraInput.orbitDelta.x += tunables.autoOrbitSpeed * frameDelta;
                }

                if (recorder.IsPlaying()) {
                    LabPose recordedPose;
                    float recordedDelta = 0.0f;
                    if (recorder.AdvancePlayback(recordedPose, recordedDelta)) {
                        activePose = recordedPose;
                        playbackDelta = recordedDelta;
                        playbackFrame = true;
                    }
                }

                if (!playbackFrame && !paused) {
                    preview.Update(frameDelta * tunables.previewTimeScale);
                    activePose = preview.Pose();
                }

                if (recorder.IsRecording()) {
                    recorder.Record(activePose, frameDelta);
                }

                camera.Update(cameraInput,
                              (automation.active && automation.perceptionMode)
                                  // Center the top view on the perception fixture
                                  // space beside the character preview.
                                  ? Vector3{2.4f, 0.4f, -3.0f}
                                  : Vector3{0.0f,
                                            1.0f + (tunables.cameraFollowsJump ? activePose.snapshot.position.y : 0.0f),
                                            0.0f},
                              frameDelta);
            }

            {
                ScopedProfileTimer presentationTimer(profiler, ProfileSection::Presentation);
                if (!paused || playbackFrame) {
                    const float presentationDelta = playbackFrame
                        ? playbackDelta
                        : frameDelta * tunables.previewTimeScale;
                    character.Update(activePose.snapshot,
                                     sandbox.DrivesCombat() ? sandbox.Combat() : activePose.combat,
                                     presentationDelta);
                }
                profiler.SetMeshBuildMilliseconds(character.DebugFrame().mesh.buildMilliseconds);
            }

            BeginDrawing();
            {
                ScopedProfileTimer sceneTimer(profiler, ProfileSection::Scene3D);
                ClearBackground({18, 22, 30, 255});
                DrawStudioBackdrop();

                BeginMode3D(camera.View());
                DrawStudioFloor();
                if (layers.Enabled(DebugLayerId::Wireframe)) {
                    rlEnableWireMode();
                }
                character.Draw(activePose.snapshot, ground);
                // Engineering fixtures are scene dressing for their inspector
                // pages (and for the automation run of that domain). Drawing
                // everything at once occluded the character preview.
                const bool showCombatFixtures = automation.active
                    ? automation.combatMode
                    : (sandbox.DrivesCombat() || page == LabInspectorPage::Combat);
                const bool showWorldFixtures = automation.active
                    ? automation.worldMode
                    : page == LabInspectorPage::World;
                const bool showPerceptionFixtures = automation.active
                    ? automation.perceptionMode
                    : page == LabInspectorPage::Perception;
                if (showCombatFixtures) {
                    sandbox.Draw();
                }
                if (showWorldFixtures) {
                    // The world sandbox lives in its own logical space; draw it
                    // beside the character so neither hides the other.
                    worldSandbox.Draw({2.4f, 0.0f, 0.0f});
                }
                if (showPerceptionFixtures) {
                    perceptionSandbox.Draw({2.4f, 0.0f, 0.0f});
                }
                if (layers.Enabled(DebugLayerId::Wireframe)) {
                    rlDisableWireMode();
                }
                DrawCharacterDebug(character.DebugFrame(), activePose.snapshot, layers, tunables);
                EndMode3D();

                DrawVignette();
            }

            const CharacterDebugFrame& debugFrame = character.DebugFrame();
            const int jointCount = static_cast<int>(debugFrame.jointCount);
            if (jointCount > 0) {
                selectedJoint %= jointCount;
                if (selectedJoint < 0) {
                    selectedJoint += jointCount;
                }
            }

            // Objective biomechanics sampling on the exact transforms that
            // produced this frame.
            sandbox.SetAttackPhaseOverride(
                tunables.attackPreview && sandbox.Scenario() == CombatScenario::AttackSweep
                    ? tunables.attackPreviewPhase
                    : -1.0f);
            sandbox.Update(frameDelta, debugFrame);
            metrics.BeginFrame(debugFrame, activePose.snapshot, frameDelta, sandbox.MetricInput());

            actionMessageTime = math::Max(0.0f, actionMessageTime - frameDelta);
            if (actionMessageTime <= 0.0f) {
                actionMessage[0] = '\0';
            }

            LabUiModel uiModel{};
            uiModel.state = preview.State();
            uiModel.phaseName = preview.PhaseName();
            uiModel.pose = &activePose;
            uiModel.autoOrbit = autoOrbit;
            uiModel.paused = paused;
            uiModel.showChannels = showChannels;
            uiModel.showInspector = showInspector;
            uiModel.showHelp = showHelp;
            uiModel.showUi = showUi;
            uiModel.page = page;
            uiModel.selectedJoint = selectedJoint;
            uiModel.cameraPreset = camera.Preset();
            uiModel.cameraYaw = camera.Yaw();
            uiModel.cameraPitch = camera.Pitch();
            uiModel.cameraDistance = camera.Distance();
            uiModel.debugFrame = &debugFrame;
            uiModel.definition = &characterConfig.body;
            uiModel.layers = &layers;
            uiModel.properties = &properties;
            uiModel.profile = &profiler.Profile();
            uiModel.recorder = &recorder;
            uiModel.metrics = &metrics;
            uiModel.sandbox = &sandbox;
            uiModel.world = &worldSandbox;
            // Perception content appears only when it is the subject: its
            // inspector page or its automation mode.
            const bool perceptionFocused = automation.active
                ? automation.perceptionMode
                : page == LabInspectorPage::Perception;
            uiModel.perception = perceptionFocused ? &perceptionSandbox : nullptr;
            uiModel.perceptionMetrics = perceptionFocused ? &perceptionMetrics : nullptr;
            uiModel.inspectorScroll = inspectorScroll;
            uiModel.notice = actionMessage;

            if (reportRequested) {
                char reportPath[192] = "";
                if (ExportLaboratoryReport(uiModel, camera, reportPath, sizeof(reportPath))) {
                    setActionFormat("Report: %s", reportPath);
                } else {
                    setAction("Report export failed");
                }
                reportRequested = false;
            }

            {
                ScopedProfileTimer uiTimer(profiler, ProfileSection::Ui);
                DrawCharacterLaboratoryUi(uiModel, fonts);
            }

            if (screenshotRequested) {
                if (!DirectoryExists("screenshots")) {
                    MakeDirectory("screenshots");
                }
                const std::time_t now = std::time(nullptr);
                const std::tm* localTime = std::localtime(&now);
                char baseName[128] = "screenshots/lab_capture";
                if (localTime != nullptr) {
                    std::strftime(baseName, sizeof(baseName),
                                  "screenshots/lab_%Y-%m-%d_%H-%M-%S", localTime);
                }
                char fileName[160];
                std::snprintf(fileName, sizeof(fileName), "%s_%02d.png", baseName, screenshotIndex);
                ++screenshotIndex;
                TakeScreenshot(fileName);
                screenshotRequested = false;
            }

            if (automation.active) {
                ++automation.frameInScenario;
                if (automation.frameInScenario >= automation.settleFrames) {
                    const char* scenarioName = automation.worldMode
                        ? WorldScriptScenarioName(worldSandbox.Scenario())
                        : automation.perceptionMode
                            ? PerceptionScenarioName(perceptionSandbox.Scenario())
                            : automation.combatMode
                                ? CombatScenarioName(sandbox.Scenario())
                                : LabStateName(uiModel.state);
                    const int extraFailures = automation.worldMode
                        ? static_cast<int>(worldSandbox.Report().failed)
                        : automation.perceptionMode
                            ? static_cast<int>(perceptionSandbox.Report().failed)
                            : 0;
                    ExportAutomationScenario(automation, uiModel, camera, metrics,
                                             scenarioName, extraFailures);
                    automation.frameInScenario = 0;
                    ++automation.scenarioIndex;
                    if (automation.scenarioIndex >= AutomationScenarioCount(automation)) {
                        automation.finished = true;
                    }
                }
            }

            const bool automationDone = automation.active && automation.finished;
            if (automation.active) {
                // Process CPU time, not wall time: descheduling on a shared
                // machine does not inflate the sample, so the gate measures
                // work rather than contention. Up to the draw submission.
                const double milliseconds =
                    1000.0 * static_cast<double>(std::clock() - frameCpuStart)
                    / static_cast<double>(CLOCKS_PER_SEC);
                automation.frameTimes.Push(static_cast<float>(milliseconds));
            }
            profiler.EndFrame();
            EndDrawing();
            if (automationDone) {
                break;
            }
        }

        EnableCursor();
    }

    int exitCode = 0;
    if (automation.active) {
        if (automation.updateBaseline) {
            automation.performance.Save("recordings/baseline.performance");
        }
        const int scenarioCount = static_cast<int>(AutomationScenarioCount(automation));
        std::printf("auto-validate: exported %d/%d scenarios, %d with failures\n",
                    automation.exportedScenarios,
                    scenarioCount,
                    automation.failedScenarios);
        std::printf("auto-gates: regressions=%d visual=%d performance=%d\n",
                    automation.regressionFailures,
                    automation.visualFailures,
                    automation.performanceFailures);
        if (automation.exportedScenarios != scenarioCount) {
            exitCode = 2;
        } else if (automation.failedScenarios > 0) {
            exitCode = 1;
        }
    }

    CloseWindow();
    return exitCode;
}
