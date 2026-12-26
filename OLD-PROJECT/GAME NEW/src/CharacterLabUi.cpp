#include "CharacterLabUi.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>

#include "CharacterBuilder.hpp"
#include "MathSmoothing.hpp"
#include "raymath.h"

namespace {

const Color kPanelFill{13, 17, 24, 216};
const Color kPanelBorder{62, 74, 90, 255};
const Color kText{210, 213, 209, 255};
const Color kMuted{136, 146, 158, 255};
const Color kHeader{228, 218, 198, 255};
const Color kAccent{198, 162, 96, 255};
const Color kPositive{116, 186, 130, 255};
const Color kWarning{214, 172, 92, 255};

constexpr float kRadToDegrees = 57.29578f;

void DrawTextLine(const UiFonts& fonts, const char* text, float x, float y, int size, Color color)
{
    DrawTextEx(fonts.ForSize(size), text, {x, y}, static_cast<float>(size), 0.0f, color);
}

float TextWidth(const UiFonts& fonts, const char* text, int size)
{
    return MeasureTextEx(fonts.ForSize(size), text, static_cast<float>(size), 0.0f).x;
}

struct ScopedScissor {
    explicit ScopedScissor(Rectangle bounds)
    {
        if (bounds.width > 0.0f && bounds.height > 0.0f) {
            BeginScissorMode(static_cast<int>(bounds.x),
                             static_cast<int>(bounds.y),
                             static_cast<int>(bounds.width),
                             static_cast<int>(bounds.height));
            active_ = true;
        }
    }

    ~ScopedScissor()
    {
        if (active_) {
            EndScissorMode();
        }
    }

    ScopedScissor(const ScopedScissor&) = delete;
    ScopedScissor& operator=(const ScopedScissor&) = delete;

private:
    bool active_ = false;
};

void DrawPanel(Rectangle bounds)
{
    DrawRectangleRec(bounds, kPanelFill);
    DrawRectangleLinesEx(bounds, 1.0f, kPanelBorder);
}

void DrawKeyBadge(const UiFonts& fonts, const char* key, Rectangle bounds, bool active)
{
    DrawRectangleRounded(bounds,
                         0.25f,
                         4,
                         active ? Fade(kAccent, 0.28f) : Fade(Color{70, 80, 95, 255}, 0.35f));
    DrawRectangleLinesEx(bounds,
                         1.0f,
                         active ? Fade(kAccent, 0.80f) : Fade(kPanelBorder, 0.80f));
    const float width = TextWidth(fonts, key, 12);
    DrawTextLine(fonts, key, bounds.x + (bounds.width - width) * 0.5f, bounds.y + 3.0f, 12,
                 active ? kHeader : kMuted);
}

const char* IntentName(CombatIntent intent)
{
    switch (intent) {
    case CombatIntent::Ready:
        return "Ready";
    case CombatIntent::Guard:
        return "Guard";
    case CombatIntent::Attack:
        return "Attack";
    case CombatIntent::Evade:
        return "Evade";
    case CombatIntent::Recovery:
        return "Recovery";
    case CombatIntent::Stagger:
        return "Stagger";
    case CombatIntent::Parry:
        return "Parry";
    case CombatIntent::Count:
        break;
    }
    return "Unknown";
}

const char* FormatPropertyValue(const Property& property)
{
    switch (property.type) {
    case PropertyType::Float:
        return TextFormat("%.2f", *static_cast<const float*>(property.target));
    case PropertyType::Int:
        return TextFormat("%d", *static_cast<const int*>(property.target));
    case PropertyType::Bool:
        return *static_cast<const bool*>(property.target) ? "ON" : "OFF";
    case PropertyType::Count:
        break;
    }
    return "-";
}

void DrawHeader(const LabUiModel& model, const UiFonts& fonts, int screenWidth)
{
    DrawRectangle(0, 0, screenWidth, 64, {10, 13, 19, 235});
    DrawRectangle(0, 63, screenWidth, 1, kPanelBorder);

    DrawTextLine(fonts, "CHARACTER LABORATORY", 18.0f, 10.0f, 22, kHeader);
    DrawTextLine(fonts, "PROCEDURAL HUMANOID ENGINEERING WORKSPACE", 20.0f, 38.0f, 12, kMuted);

    const char* stateText = model.paused
        ? TextFormat("PAUSED  |  %s  |  %s", LabStateName(model.state), model.phaseName)
        : TextFormat("%s  |  %s", LabStateName(model.state), model.phaseName);
    const float stateWidth = TextWidth(fonts, stateText, 16);
    DrawTextLine(fonts,
                 stateText,
                 static_cast<float>(screenWidth) - 18.0f - stateWidth,
                 14.0f,
                 16,
                 kAccent);

    const char* modeText = model.recorder != nullptr && model.recorder->IsRecording()
        ? "REC"
        : (model.recorder != nullptr && model.recorder->IsPlaying() ? "PLAY" : "");
    const char* secondLine = TextFormat("%s   %d FPS   %s",
                                        model.autoOrbit ? "TURNTABLE ON" : "TURNTABLE OFF",
                                        GetFPS(),
                                        modeText);
    const float secondWidth = TextWidth(fonts, secondLine, 12);
    DrawTextLine(fonts,
                 secondLine,
                 static_cast<float>(screenWidth) - 18.0f - secondWidth,
                 40.0f,
                 12,
                 modeText[0] != '\0' ? kPositive : kMuted);
}

void DrawPreviewPanel(const LabUiModel& model, const UiFonts& fonts, Rectangle bounds)
{
    DrawPanel(bounds);
    const ScopedScissor clip(
        Rectangle{bounds.x + 1.0f, bounds.y + 1.0f, bounds.width - 2.0f, bounds.height - 2.0f});

    const bool compact = bounds.height < 540.0f;
    const int stateCount = static_cast<int>(LabState::Count);
    // The rail must stay inside its panel at the minimum window size: the
    // state rows compress before anything below them is pushed out.
    const float stateArea = compact ? 204.0f : 262.0f;
    const float previewRowHeight = math::Clamp(
        stateArea / static_cast<float>(math::Max(stateCount, 1)),
        17.0f,
        compact ? 23.0f : 25.0f);
    const float toggleRowHeight = compact ? 20.0f : 22.0f;
    const int stateFontSize = previewRowHeight < 20.0f ? 14 : 16;
    const float badgeSize = math::Min(18.0f, previewRowHeight - 1.0f);
    const float x = bounds.x + 14.0f;
    float y = bounds.y + 12.0f;

    DrawTextLine(fonts, "PREVIEW", x, y, 12, kAccent);
    y += 20.0f;

    for (int i = 0; i < stateCount; ++i) {
        const LabState state = static_cast<LabState>(i);
        const Rectangle row{x, y, bounds.width - 28.0f, previewRowHeight - 1.0f};
        const bool active = model.state == state;
        if (active) {
            DrawRectangleRec(row, Fade(kAccent, 0.14f));
            DrawRectangle(static_cast<int>(row.x),
                          static_cast<int>(row.y),
                          3,
                          static_cast<int>(row.height),
                          kAccent);
        }
        DrawKeyBadge(fonts, LabStateShortcut(state),
                     {row.x + 8.0f, row.y + 2.0f, badgeSize, badgeSize}, active);
        DrawTextLine(fonts, LabStateName(state), row.x + 34.0f, row.y + 2.0f, stateFontSize,
                     active ? kHeader : kText);
        y += previewRowHeight;
    }

    y += 6.0f;
    DrawTextLine(fonts, "INSPECTION", x, y, 12, kAccent);
    y += 20.0f;

    if (model.layers != nullptr) {
        for (std::size_t i = 0; i < model.layers->Count(); ++i) {
            const DebugLayerDefinition& layer = model.layers->At(i);
            const Rectangle row{x, y, bounds.width - 28.0f, 18.0f};
            DrawKeyBadge(fonts, layer.shortcutLabel, {row.x + 8.0f, row.y + 1.0f, 18.0f, 18.0f}, layer.enabled);
            DrawTextLine(fonts, layer.name, row.x + 34.0f, row.y + 2.0f, 14,
                         layer.enabled ? kText : kMuted);
            const char* value = layer.enabled ? "ON" : "OFF";
            DrawTextLine(fonts,
                         value,
                         row.x + row.width - TextWidth(fonts, value, 12) - 6.0f,
                         row.y + 3.0f,
                         12,
                         layer.enabled ? kPositive : kMuted);
            y += toggleRowHeight;
        }
    }

    struct UiToggle {
        const char* key;
        const char* label;
        bool enabled;
    };
    const UiToggle uiToggles[] = {
        {"M", "Channels", model.showChannels},
        {"I", "Inspector", model.showInspector},
        {"H", "Help", model.showHelp},
    };
    for (const UiToggle& toggle : uiToggles) {
        const Rectangle row{x, y, bounds.width - 28.0f, 18.0f};
        DrawKeyBadge(fonts, toggle.key, {row.x + 8.0f, row.y + 1.0f, 18.0f, 18.0f}, toggle.enabled);
        DrawTextLine(fonts, toggle.label, row.x + 34.0f, row.y + 2.0f, 14,
                     toggle.enabled ? kText : kMuted);
        const char* value = toggle.enabled ? "ON" : "OFF";
        DrawTextLine(fonts,
                     value,
                     row.x + row.width - TextWidth(fonts, value, 12) - 6.0f,
                     row.y + 3.0f,
                     12,
                     toggle.enabled ? kPositive : kMuted);
        y += toggleRowHeight;
    }

    y += 6.0f;
    DrawTextLine(fonts, "CAMERA", x, y, 12, kAccent);
    y += 20.0f;
    DrawTextLine(fonts, TextFormat("VIEW  %s", OrbitPresetName(model.cameraPreset)), x, y, 14, kText);
    y += 18.0f;
    DrawTextLine(fonts, "V Cycle     R Reset", x, y, 12, kMuted);
    if (!compact) {
        y += 18.0f;
        DrawTextLine(fonts, "LMB Orbit   RMB Pan   Wheel Zoom", x, y, 12, kMuted);
    }
}

void DrawBodyPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.debugFrame != nullptr) {
        const CharacterDebugFrame& frame = *model.debugFrame;
        Vector3 minimum{1.0e9f, 1.0e9f, 1.0e9f};
        Vector3 maximum{-1.0e9f, -1.0e9f, -1.0e9f};
        for (std::size_t i = 0; i < frame.jointCount; ++i) {
            const Matrix& world = frame.joints[i].world;
            const Vector3 position{world.m12, world.m13, world.m14};
            minimum.x = position.x < minimum.x ? position.x : minimum.x;
            minimum.y = position.y < minimum.y ? position.y : minimum.y;
            minimum.z = position.z < minimum.z ? position.z : minimum.z;
            maximum.x = position.x > maximum.x ? position.x : maximum.x;
            maximum.y = position.y > maximum.y ? position.y : maximum.y;
            maximum.z = position.z > maximum.z ? position.z : maximum.z;
        }

        canvas.Section("Character");
        canvas.Row("Joints", TextFormat("%d", static_cast<int>(frame.jointCount)));
        canvas.Row("Joint Span",
                   TextFormat("%.2f m H   %.2f m W", maximum.y - minimum.y, maximum.x - minimum.x));
        canvas.Row("Mesh",
                   TextFormat("%d meshes | %d v | %d t",
                              frame.mesh.meshCount,
                              frame.mesh.vertexCount,
                              frame.mesh.triangleCount));
        canvas.Row("Indices", TextFormat("%d", frame.mesh.indexCount));
        canvas.Row("Degenerate", TextFormat("%d tris", frame.mesh.degenerateTriangles),
                   frame.mesh.degenerateTriangles == 0 ? canvas.Theme().positive : canvas.Theme().negative);
        canvas.Row("Invalid Indices", TextFormat("%d", frame.mesh.invalidIndices),
                   frame.mesh.invalidIndices == 0 ? canvas.Theme().positive : canvas.Theme().negative);
        canvas.Row("Zero Normals", TextFormat("%d", frame.mesh.zeroLengthNormals),
                   frame.mesh.zeroLengthNormals == 0 ? canvas.Theme().positive : canvas.Theme().negative);
        canvas.Row("Mesh Bounds",
                   TextFormat("%.2f x %.2f x %.2f m",
                              frame.mesh.bounds.max.x - frame.mesh.bounds.min.x,
                              frame.mesh.bounds.max.y - frame.mesh.bounds.min.y,
                              frame.mesh.bounds.max.z - frame.mesh.bounds.min.z));
        canvas.Row("Build Time", TextFormat("%.2f ms", frame.mesh.buildMilliseconds));
    } else {
        canvas.MutedText("No character debug frame.");
    }

    canvas.Section("Body Proportions");
    if (model.definition != nullptr) {
        const BodyProportions& proportions = model.definition->proportions;
        char line[256];
        std::snprintf(line, sizeof(line), "Head %.2f   Neck %.2f   Shoulder %.2f",
                      proportions.headScale, proportions.neckLength, proportions.shoulderWidth);
        canvas.Text(line);
        std::snprintf(line, sizeof(line), "Chest %.2f   Waist %.2f   Pelvis %.2f",
                      proportions.chestWidth, proportions.waistWidth, proportions.pelvisWidth);
        canvas.Text(line);
        std::snprintf(line, sizeof(line), "Arm %.2f   Leg %.2f   Hand %.2f   Foot %.2f",
                      proportions.armLength, proportions.legLength, proportions.handScale,
                      proportions.footScale);
        canvas.Text(line);

        const MeshQuality& quality = model.definition->quality;
        std::snprintf(line, sizeof(line), "Mesh %d/%d/%d   Sphere %d/%d",
                      quality.limbSegments, quality.torsoSegments, quality.clothSegments,
                      quality.sphereRings, quality.sphereSlices);
        canvas.Text(line);
    }

    canvas.Section("Proportion Audit (rest)");
    if (model.debugFrame != nullptr) {
        const CharacterProportionAudit& audit = model.debugFrame->mesh.proportions;
        canvas.Row("Height", TextFormat("%.2f m", static_cast<double>(audit.standingHeight)));
        canvas.Row("Heads Tall", TextFormat("%.2f", static_cast<double>(audit.headsTall)));
        canvas.Row("Shoulder / Hip", TextFormat("%.2f  (%.2f / %.2f m)",
                                               static_cast<double>(audit.shoulderHipRatio),
                                               static_cast<double>(audit.shoulderSpan),
                                               static_cast<double>(audit.hipSpan)));
        canvas.Row("Leg / Height", TextFormat("%.2f", static_cast<double>(audit.legHeightRatio)));
        canvas.Row("Arm Span / Height", TextFormat("%.2f  (%.2f m)",
                                                  static_cast<double>(audit.armHeightRatio),
                                                  static_cast<double>(audit.armSpan)));
        canvas.MutedText("Rest translations only; mesh extents from part scale.");
    } else {
        canvas.MutedText("No character debug frame.");
    }
}

void DrawMotionPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.pose == nullptr) {
        canvas.MutedText("No preview pose.");
        return;
    }
    const PlayerRenderSnapshot& snapshot = model.pose->snapshot;

    canvas.Section("Motion");
    canvas.Row("State", LabStateName(model.state));
    canvas.Row("Phase", model.phaseName);
    canvas.Row("Speed", TextFormat("%.2f m/s", snapshot.horizontalSpeed));
    canvas.Row("Facing", TextFormat("%+.0f deg", snapshot.facingYaw * kRadToDegrees));
    canvas.Row("Grounded", snapshot.grounded ? "Yes" : "No");
    canvas.Row("Dodging", snapshot.dodging ? "Yes" : "No");
    canvas.Row("Dodge Phase", TextFormat("%.2f", snapshot.dodgePhase));

    if (model.debugFrame != nullptr) {
        const CharacterDebugFrame& frame = *model.debugFrame;
        canvas.Row("Support L/R",
                   TextFormat("%.2f / %.2f", frame.mechanics.supportLeft, frame.mechanics.supportRight));
        canvas.Row("Center of Mass",
                   TextFormat("%+.2f  %+.2f  %+.2f",
                              frame.mechanics.centerOfMass.x,
                              frame.mechanics.centerOfMass.y,
                              frame.mechanics.centerOfMass.z));
        canvas.Row("Locomotion Phase", TextFormat("%.2f", frame.mechanics.locomotionPhase));

        if (model.showChannels) {
            canvas.Section("Motion Channels");
            const MotionChannels& channels = frame.mechanics.channels;
            char line[256];
            std::snprintf(line, sizeof(line), "Loco %+.2f   Bal %+.2f   Mom %+.2f",
                          channels[MotionChannel::Locomotion],
                          channels[MotionChannel::Balance],
                          channels[MotionChannel::Momentum]);
            canvas.Text(line);
            std::snprintf(line, sizeof(line), "Rec  %+.2f   Breath %+.2f   Look %+.2f",
                          channels[MotionChannel::Recovery],
                          channels[MotionChannel::Breathing],
                          channels[MotionChannel::Look]);
            canvas.Text(line);
        }
    }

    canvas.Section("Camera");
    canvas.Row("Distance", TextFormat("%.2f m", model.cameraDistance));
    canvas.Row("Pitch", TextFormat("%+.0f deg", model.cameraPitch * kRadToDegrees));
}

void DrawSkeletonPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.debugFrame == nullptr || model.debugFrame->jointCount == 0) {
        canvas.MutedText("No skeleton data.");
        return;
    }

    const CharacterDebugFrame& frame = *model.debugFrame;
    const int jointCount = static_cast<int>(frame.jointCount);
    int index = model.selectedJoint % jointCount;
    if (index < 0) {
        index += jointCount;
    }

    const CharacterDebugJoint& joint = frame.joints[static_cast<std::size_t>(index)];
    const Quaternion rotation = QuaternionFromMatrix(joint.local);
    const Vector3 euler = QuaternionToEuler(rotation);

    canvas.Section("Selected Joint");
    canvas.Row("Name", PartIdName(static_cast<PartId>(index)));
    canvas.Row("Index", TextFormat("%d / %d", index, jointCount - 1));
    canvas.Row("Parent", joint.parent >= 0 ? PartIdName(static_cast<PartId>(joint.parent)) : "None");
    canvas.Row("Local Position",
               TextFormat("%+.3f  %+.3f  %+.3f",
                          joint.local.m12, joint.local.m13, joint.local.m14));
    canvas.Row("Local Rotation",
               TextFormat("%+.1f  %+.1f  %+.1f deg",
                          euler.x * kRadToDegrees,
                          euler.y * kRadToDegrees,
                          euler.z * kRadToDegrees));
    canvas.Row("World Position",
               TextFormat("%+.3f  %+.3f  %+.3f",
                          joint.world.m12, joint.world.m13, joint.world.m14));
    canvas.MutedText("[ / ]  Select Joint");
}

void DrawAnimationPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.debugFrame == nullptr) {
        canvas.MutedText("No animation diagnostics.");
        return;
    }
    const CharacterAnimationDiagnostics& animation = model.debugFrame->animation;

    canvas.Section("Primary Blends");
    canvas.ProgressBar("Locomotion", animation.locomotionBlend * 100.0f, 100.0f, canvas.Theme().qi);
    canvas.ProgressBar("Sprint", animation.sprintBlend * 100.0f, 100.0f, canvas.Theme().accent);
    canvas.ProgressBar("Air", animation.airBlend * 100.0f, 100.0f, canvas.Theme().warning);
    canvas.ProgressBar("Dodge", animation.dodgeBlend * 100.0f, 100.0f, canvas.Theme().positive);

    char line[256];
    std::snprintf(line, sizeof(line), "Slow %.2f   Landing %.2f   Turn %+.2f",
                  animation.slowMovementBlend, animation.landingBlend, animation.turnBlend);
    canvas.Text(line);
    std::snprintf(line, sizeof(line), "Guard Pressure %.2f   Guard Broken %.2f   Impact %.2f",
                  animation.guardPressureBlend, animation.guardBrokenBlend, animation.impactEnergy);
    canvas.Text(line);
    std::snprintf(line, sizeof(line), "Gait Phase %.2f   Time %.2f", animation.gaitPhase, animation.time);
    canvas.Text(line);

    canvas.Section("Combat Intent Weights");
    for (std::size_t i = 0; i < animation.combatIntentWeights.size(); ++i) {
        const CombatIntent intent = static_cast<CombatIntent>(i);
        canvas.Row(IntentName(intent), TextFormat("%.2f", animation.combatIntentWeights[i]));
    }

    canvas.Section("Combat Phases");
    canvas.Row("Attack Phase", AttackPhaseName(animation.attackPhases));
    canvas.ProgressBar("Opening", animation.attackPhases.opening * 100.0f, 100.0f, canvas.Theme().warning);
    canvas.ProgressBar("Signal", animation.attackPhases.signal * 100.0f, 100.0f, canvas.Theme().negative);
    canvas.ProgressBar("Strike", animation.attackPhases.active * 100.0f, 100.0f, canvas.Theme().accent);
    canvas.ProgressBar("End Pose", animation.attackPhases.endPose * 100.0f, 100.0f, canvas.Theme().qi);
    canvas.ProgressBar("Return", animation.attackPhases.recovery * 100.0f, 100.0f, canvas.Theme().positive);
    std::snprintf(line, sizeof(line), "Hit Reaction %.2f   Stop Settle %.2f",
                  animation.hitReaction, animation.stopSettle);
    canvas.Text(line);

    canvas.Section("Root Motion");
    if (model.pose != nullptr) {
        const PlayerRenderSnapshot& snapshot = model.pose->snapshot;
        canvas.Row("Position", TextFormat("%.2f  %.2f  %.2f",
                                           snapshot.position.x, snapshot.position.y, snapshot.position.z));
        canvas.Row("Velocity", TextFormat("%.2f  %.2f  %.2f",
                                           snapshot.velocity.x, snapshot.velocity.y, snapshot.velocity.z));
        canvas.Row("Facing", TextFormat("%+.0f deg", snapshot.facingYaw * kRadToDegrees));
    }
}

void DrawPerformancePage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.profile == nullptr) {
        canvas.MutedText("No frame profile.");
        return;
    }
    const FrameProfile& profile = *model.profile;

    canvas.Section("Frame");
    canvas.Row("Frame Time", TextFormat("%.2f ms", profile.frameMilliseconds));
    canvas.Row("FPS", TextFormat("%.0f", profile.fps));
    canvas.Row("Draw Calls",
               profile.drawCalls >= 0 ? TextFormat("%d", profile.drawCalls) : "n/a (rlgl)");
    canvas.Row("Mesh Build", TextFormat("%.2f ms", profile.meshBuildMilliseconds));

    canvas.Section("CPU Sections");
    for (std::size_t i = 0; i < static_cast<std::size_t>(ProfileSection::Count); ++i) {
        const ProfileSection section = static_cast<ProfileSection>(i);
        canvas.Row(ProfileSectionName(section),
                   TextFormat("%.3f ms", profile.sectionMilliseconds[i]));
    }

    canvas.MutedText("GPU timing requires a renderer timer-query hook; tracked in ENGINE_TASKS.md.");
}

void DrawPropertiesPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.properties == nullptr || model.properties->Count() == 0) {
        canvas.MutedText("No properties registered.");
        return;
    }

    const PropertyInspector& properties = *model.properties;
    const char* lastGroup = nullptr;
    for (std::size_t i = 0; i < properties.Count(); ++i) {
        const Property& property = properties.At(i);
        if (lastGroup == nullptr || std::strcmp(lastGroup, property.group) != 0) {
            canvas.Section(property.group);
            lastGroup = property.group;
        }
        const bool selected = i == properties.SelectedIndex();
        char label[96];
        if (selected) {
            std::snprintf(label, sizeof(label), "> %s", property.name);
        } else {
            std::snprintf(label, sizeof(label), "%s", property.name);
        }
        canvas.Row(label,
                   FormatPropertyValue(property),
                   selected ? canvas.Theme().accent : canvas.Theme().bodyText);
    }

    canvas.MutedText("Up/Down Select   Left/Right Adjust   Shift Fine   Backspace Reset");
}

void DrawSessionPage(const LabUiModel& model, UiCanvas& canvas)
{
    canvas.Section("Session Recorder");
    if (model.recorder != nullptr) {
        const LabSessionRecorder& recorder = *model.recorder;
        canvas.Row("Status", recorder.StatusMessage(),
                   recorder.IsRecording() ? canvas.Theme().negative
                   : recorder.IsPlaying() ? canvas.Theme().positive
                   : canvas.Theme().bodyText);
        canvas.Row("Frames", TextFormat("%d", static_cast<int>(recorder.FrameCount())));
        canvas.Row("Duration", TextFormat("%.2f s", recorder.DurationSeconds()));
        canvas.Row("Playback", TextFormat("%.0f%%", recorder.PlaybackProgress() * 100.0f));
    } else {
        canvas.MutedText("Recorder unavailable.");
    }

    canvas.Section("Controls");
    canvas.Row("F5", "Export Diagnostic Report");
    canvas.Row("F6", "Record Start / Stop");
    canvas.Row("F7", "Play / Stop");
    canvas.Row("F8", "Save Recording");
    canvas.Row("F9", "Load Recording");
    canvas.MutedText("Recordings replay presentation inputs only; the camera stays live.");
}

Color MetricStatusColor(MetricStatus status, const UiTheme& theme)
{
    switch (status) {
    case MetricStatus::Ok:
        return theme.positive;
    case MetricStatus::Warning:
        return theme.warning;
    case MetricStatus::Failure:
        return theme.negative;
    case MetricStatus::Unavailable:
        break;
    }
    return theme.mutedText;
}

// Minimal trend line: newest sample at the right edge, warning tolerance as a
// guide line. Drawn directly inside the inspector bounds.
void DrawSparkline(const UiCanvas& canvas,
                   const MetricHistory& history,
                   float warning,
                   Rectangle area,
                   Color lineColor)
{
    if (history.count < 2) {
        return;
    }
    const UiTheme& theme = canvas.Theme();
    DrawRectangleRec(area, Fade(Color{10, 13, 19, 255}, 0.75f));
    DrawRectangleLinesEx(area, 1.0f, Fade(theme.panelBorder, 0.60f));

    float maximum = warning * 1.5f;
    for (std::size_t i = 0; i < history.count; ++i) {
        maximum = std::max(maximum, history.At(i));
    }
    maximum = std::max(maximum, 1.0e-3f);

    const float warningY = area.y + area.height - (warning / maximum) * area.height;
    DrawLineEx({area.x, warningY}, {area.x + area.width, warningY}, 1.0f,
               Fade(theme.warning, 0.55f));

    const std::size_t displayed = std::min<std::size_t>(history.count, 120);
    for (std::size_t i = 0; i + 1 < displayed; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(displayed - 1);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(displayed - 1);
        const float v0 = history.At(displayed - 1 - i);
        const float v1 = history.At(displayed - 2 - i);
        DrawLineEx({area.x + t0 * area.width, area.y + area.height - (v0 / maximum) * area.height},
                   {area.x + t1 * area.width, area.y + area.height - (v1 / maximum) * area.height},
                   1.0f, lineColor);
    }
}

void DrawValidationPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.metrics == nullptr) {
        canvas.MutedText("Validation sampler unavailable.");
        return;
    }
    const BiomechanicsMetricsSampler& metrics = *model.metrics;
    const UiTheme& theme = canvas.Theme();

    const int warnings = metrics.WarningCount();
    const int failures = metrics.FailureCount();
    canvas.Section("Summary");
    canvas.Row("Samples", TextFormat("%d", static_cast<int>(metrics.SampleCount())));
    canvas.Row("Warnings", TextFormat("%d", warnings),
               warnings > 0 ? theme.warning : theme.bodyText);
    canvas.Row("Failures", TextFormat("%d", failures),
               failures > 0 ? theme.negative : theme.bodyText);
    canvas.Row("Baseline",
               metrics.HasBaseline() ? metrics.BaselineScenario() : "none (F10 saves)",
               metrics.HasBaseline() ? theme.positive : theme.mutedText);

    canvas.Section("Metrics");
    for (std::size_t i = 0; i < kMetricCount; ++i) {
        const MetricId id = static_cast<MetricId>(i);
        const MetricDescriptor& descriptor = MetricDescriptorFor(id);
        char valueText[72];
        if (metrics.HasBaseline()) {
            std::snprintf(valueText, sizeof(valueText), "%.2f %s (%+.2f)",
                          static_cast<double>(metrics.Value(id)),
                          descriptor.units,
                          static_cast<double>(metrics.BaselineDelta(id)));
        } else {
            std::snprintf(valueText, sizeof(valueText), "%.2f %s",
                          static_cast<double>(metrics.Value(id)),
                          descriptor.units);
        }
        canvas.Row(descriptor.name, valueText,
                   MetricStatusColor(metrics.Status(id), theme));
    }
    canvas.MutedText("Values are frame-instantaneous; trend lines below show history.");

    canvas.Section("Trunk Chain (Local Joint Space)");
    const char* trunkNames[4] = {"Pelvis-Spine", "Spine-Chest", "Chest-Neck", "Neck-Head"};
    for (std::size_t i = 0; i < 4; ++i) {
        canvas.Row(trunkNames[i], TextFormat("%.1f deg", static_cast<double>(metrics.TrunkJointAngles()[i])));
    }

    canvas.Section("Trends");
    const MetricId trendMetrics[4] = {MetricId::MaxTrunkJointAngle,
                                      MetricId::MaxJointAngularSpeed,
                                      MetricId::ComAcceleration,
                                      MetricId::FootSlipSpeed};
    for (MetricId id : trendMetrics) {
        const float y = canvas.ContentHeight();
        canvas.Text(MetricName(id));
        const Rectangle bounds = canvas.Bounds();
        if (y + 20.0f > bounds.height) {
            break;
        }
        const Rectangle area{bounds.x + 150.0f,
                             bounds.y + y + 3.0f,
                             bounds.width - 160.0f,
                             14.0f};
        DrawSparkline(canvas, metrics.History(id), MetricDescriptorFor(id).warning, area,
                      MetricStatusColor(metrics.Status(id), theme));
    }

    canvas.Spacer(6.0f);
    canvas.MutedText("F10 saves a baseline for this scenario; F11 reloads it.");
}

void DrawCombatPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.sandbox == nullptr) {
        canvas.MutedText("Combat sandbox unavailable.");
        return;
    }
    const CombatSandbox& sandbox = *model.sandbox;
    const CombatFrameDiagnostics& diagnostics = sandbox.Diagnostics();

    canvas.Section("Fixture");
    canvas.Row("Scenario", CombatScenarioName(sandbox.Scenario()));
    canvas.Row("Phase", sandbox.PhaseName());
    canvas.Row("Combat Input", sandbox.DrivesCombat() ? "sandbox" : "preview");
    canvas.MutedText("O cycles the scenario. Fixtures are engineering props, not gameplay.");

    canvas.Section("Weapon");
    canvas.Row("Tip Speed", TextFormat("%.2f m/s", static_cast<double>(diagnostics.tipSpeed)));
    canvas.Row("Trail Samples", TextFormat("%d", static_cast<int>(sandbox.TrailCount())));
    canvas.Row("Two-Hand Blend", TextFormat("%.2f", static_cast<double>(diagnostics.twoHandBlend)));
    canvas.Row("Grip Error", TextFormat("%.3f m", static_cast<double>(diagnostics.gripError)));
    canvas.Row("Grip Fraction", TextFormat("%.2f", static_cast<double>(diagnostics.gripFraction)));
    canvas.Row("Attack Preview", sandbox.AttackPhaseOverride() >= 0.0f
        ? TextFormat("phase %.2f", static_cast<double>(sandbox.AttackPhaseOverride()))
        : "off");

    canvas.Section("Impact");
    canvas.Row("Impacts", TextFormat("%d", diagnostics.impactCount));
    canvas.Row("Last Impulse", TextFormat("%.2f", static_cast<double>(diagnostics.impactImpulse)));
    canvas.Row("Response Angle", TextFormat("%.1f deg", static_cast<double>(diagnostics.responseAngle)));
    canvas.Row("Recovery", diagnostics.recoverySeconds >= 0.0f
        ? TextFormat("%.2f s", static_cast<double>(diagnostics.recoverySeconds))
        : "pending");

    canvas.Section("Dummy Collision");
    canvas.Row("Box", "0.36 x 0.90 x 0.36 m");
    canvas.Row("Center Height", "1.05 m");
    canvas.Row("Tilt", TextFormat("%.1f deg", static_cast<double>(diagnostics.dummyTiltDegrees)));
    canvas.MutedText("The dummy absorbs impacts with a tilting spring; its AABB follows the tilt.");
}

void DrawWorldPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.world == nullptr) {
        canvas.MutedText("World sandbox unavailable.");
        return;
    }
    const WorldSandbox& world = *model.world;
    const WorldSandboxReport& report = world.Report();
    const WorldRegistry& registry = world.World();
    const UiTheme& theme = canvas.Theme();

    canvas.Section("Scenario");
    canvas.Row("Script", WorldScriptScenarioName(world.Scenario()));

    canvas.Section("Actors");
    for (std::uint8_t i = 0; i < world.ActorCount(); ++i) {
        const Interactor& actor = world.Actor(i);
        canvas.Row(TextFormat("Actor %d", static_cast<int>(i) + 1),
                   TextFormat("%.2f %.2f %.2f %s",
                              static_cast<double>(actor.position.x),
                              static_cast<double>(actor.position.y),
                              static_cast<double>(actor.position.z),
                              actor.HasCarried() ? "carrying" : ""));
    }

    canvas.Section("Targeting");
    const InteractionTarget& selection = world.Selection();
    if (selection.Valid()) {
        const WorldObject* object = registry.Find(selection.id);
        canvas.Row("Target", object != nullptr ? WorldObjectKindName(object->kind) : "-");
        canvas.Row("Distance", TextFormat("%.2f m", static_cast<double>(selection.distance)));
        canvas.Row("Angle", TextFormat("%.1f deg",
                                       static_cast<double>(selection.angle) * 57.29578));
        canvas.Row("Prompt", world.Prompt().text);
    } else {
        canvas.MutedText("No target in the aim cone.");
    }

    canvas.Section("Script");
    canvas.Row("Progress", TextFormat("%d / %d",
                                      static_cast<int>(world.StepIndex()),
                                      static_cast<int>(world.StepCount())));
    canvas.Row("Passed", TextFormat("%d", static_cast<int>(report.passed)), theme.positive);
    canvas.Row("Failed", TextFormat("%d", static_cast<int>(report.failed)),
               report.failed > 0 ? theme.negative : theme.bodyText);
    canvas.MutedText("N advances one step; Shift+N restarts; Shift+O cycles.");

    canvas.Section("Recent Steps");
    const std::size_t first = report.steps > 6 ? report.steps - 6 : 0;
    for (std::size_t i = first; i < report.steps; ++i) {
        const WorldScriptStepResult& result = report.results[i];
        const char* label = result.kind == WorldStepKind::Interaction
            ? InteractionTypeName(result.type)
            : WorldStepKindName(result.kind);
        char detail[64];
        if (result.kind == WorldStepKind::Interaction) {
            std::snprintf(detail, sizeof(detail), "%s%s %s",
                          result.success ? "ok" : InteractionFailureName(result.failure),
                          result.blocked ? " blocked" : "",
                          result.passed ? "" : "(FAIL)");
        } else {
            std::snprintf(detail, sizeof(detail), "%d %s %s",
                          result.value,
                          result.kind == WorldStepKind::SpatialQuery ? "hits" : "resolved",
                          result.passed ? "" : "(FAIL)");
        }
        canvas.Row(label, detail, result.passed ? theme.bodyText : theme.negative);
    }

    canvas.Section("Objects");
    for (std::size_t i = 0; i < registry.Count(); ++i) {
        const WorldObject& object = registry.At(i);
        char metadata[48] = "";
        if (object.metadata.count > 0) {
            FormatMetadataValue(object.metadata.entries[0], metadata, sizeof(metadata));
        }
        canvas.Row(WorldObjectKindName(object.kind),
                   TextFormat("%s %s %s",
                              ObjectInteractionStateName(object.interactionState),
                              ObjectActivationStateName(object.activationState),
                              metadata));
    }

    canvas.Section("Broad Phase");
    canvas.Row("Indexed Entries", TextFormat("%d", static_cast<int>(report.spatialEntries)));
}

void DrawPerceptionPage(const LabUiModel& model, UiCanvas& canvas)
{
    if (model.perception == nullptr) {
        canvas.MutedText("Perception sandbox unavailable.");
        return;
    }
    const PerceptionSandbox& perception = *model.perception;
    const PerceptionSandboxReport& report = perception.Report();
    const AgentRegistry& agents = perception.Agents();
    const WorldRegistry& world = perception.World();
    const UiTheme& theme = canvas.Theme();

    canvas.Section("Scenario");
    canvas.Row("Script", PerceptionScenarioName(perception.Scenario()));
    canvas.Row("Progress", TextFormat("%d / %d",
                                      static_cast<int>(perception.StepIndex()),
                                      static_cast<int>(perception.StepCount())));
    canvas.Row("Passed", TextFormat("%d", static_cast<int>(report.passed)), theme.positive);
    canvas.Row("Failed", TextFormat("%d", static_cast<int>(report.failed)),
               report.failed > 0 ? theme.negative : theme.bodyText);
    canvas.MutedText("Q advances one step; Shift+Q cycles the scenario.");

    canvas.Section("Agents");
    for (std::size_t i = 0; i < agents.Count(); ++i) {
        const Agent& agent = agents.At(i);
        canvas.Row(TextFormat("Agent %d", static_cast<int>(i) + 1),
                   TextFormat("team %u  %.1f %.1f %.1f  yaw %.0f",
                              agent.team,
                              static_cast<double>(agent.transform.position.x),
                              static_cast<double>(agent.transform.position.y),
                              static_cast<double>(agent.transform.position.z),
                              static_cast<double>(agent.transform.yaw) * kRadToDegrees));
    }

    if (agents.Count() > 0) {
        const Agent& primary = agents.At(0);
        canvas.Section("Senses (Agent 1)");
        canvas.Row("Sight", TextFormat("%.1f m  cone %.0f deg",
                                       static_cast<double>(primary.senses.sightRange),
                                       static_cast<double>(primary.senses.fieldOfView) * kRadToDegrees));
        canvas.Row("Hearing", TextFormat("%.1f m", static_cast<double>(primary.senses.hearingRadius)));
        canvas.Row("Eye Height", TextFormat("%.2f m", static_cast<double>(primary.senses.eyeHeight)));
    }

    const PerceptionStepOutput& step = perception.LastStep();
    const PerceptionResult& result = step.results[0];
    canvas.Section("Last Step");
    canvas.Row("Visible", TextFormat("%d", static_cast<int>(result.sightCount)));
    canvas.Row("Heard", TextFormat("%d", static_cast<int>(result.soundCount)));
    canvas.Row("Occluded", TextFormat("%d", static_cast<int>(result.occludedCount)));
    canvas.Row("Rejected", TextFormat("%d range  %d cone",
                                      static_cast<int>(result.rangeRejected),
                                      static_cast<int>(result.fovRejected)));
    if (step.stats.dropped > 0) {
        canvas.Row("Dropped", TextFormat("%d", static_cast<int>(step.stats.dropped)),
                   theme.warning);
    }

    canvas.Section("Sensed Objects");
    if (result.sensedCount == 0) {
        canvas.MutedText("Nothing sensed in the last step.");
    }
    for (std::size_t i = 0; i < result.sensedCount && i < 8; ++i) {
        const SensedObject& sensed = result.sensed[i];
        const WorldObject* object = world.Find(sensed.objectId);
        canvas.Row(object != nullptr ? WorldObjectKindName(object->kind) : "-",
                   TextFormat("%s  %.2f m  %.0f deg",
                              SenseChannelName(sensed.channel),
                              static_cast<double>(sensed.distance),
                              static_cast<double>(sensed.angle) * kRadToDegrees));
    }

    if (agents.Count() > 0) {
        const AgentMemory& memory = agents.At(0).memory;
        canvas.Section("Memory (Agent 1)");
        canvas.Row("Entries", TextFormat("%d / %d",
                                          static_cast<int>(memory.Count()),
                                          static_cast<int>(kAgentMemoryCapacity)));
        canvas.Row("Mean Confidence",
                   TextFormat("%.2f", static_cast<double>(memory.MeanConfidence())));
        canvas.Row("Evictions", TextFormat("%d", static_cast<int>(memory.EvictionCount())));
        canvas.Row("Forgotten", TextFormat("%d", static_cast<int>(memory.ForgottenCount())));
        for (std::size_t i = 0; i < memory.Count(); ++i) {
            const MemoryEntry& entry = memory.At(i);
            const WorldObject* object = world.Find(entry.objectId);
            const Color fill = entry.channel == SenseChannel::Sight
                ? theme.accent
                : theme.qi;
            canvas.ProgressBar(TextFormat("%s %u  age %.1f s",
                                           object != nullptr ? WorldObjectKindName(object->kind) : "-",
                                           entry.objectId,
                                           static_cast<double>(entry.age)),
                               entry.confidence,
                               1.0f,
                               fill);
        }
    }

    if (model.perceptionMetrics != nullptr) {
        const PerceptionMetricsSampler& metrics = *model.perceptionMetrics;
        canvas.Section("Metrics");
        for (std::size_t i = 0; i < kPerceptionMetricCount; ++i) {
            const PerceptionMetricId id = static_cast<PerceptionMetricId>(i);
            const MetricStatus status = metrics.Status(id);
            canvas.Row(PerceptionMetricName(id),
                       TextFormat("%.2f  max %.2f  %s",
                                  static_cast<double>(metrics.Value(id)),
                                  static_cast<double>(metrics.History(id).Maximum()),
                                  MetricStatusName(status)),
                       status == MetricStatus::Failure ? theme.negative
                           : (status == MetricStatus::Warning ? theme.warning : theme.bodyText));
        }
    }
}

void DrawInspectorPanel(const LabUiModel& model, const UiFonts& fonts, Rectangle bounds)
{
    DrawPanel(bounds);
    DrawRectangle(static_cast<int>(bounds.x + 1.0f),
                  static_cast<int>(bounds.y + 1.0f),
                  static_cast<int>(bounds.width - 2.0f),
                  36,
                  Fade(Color{18, 23, 31, 255}, 0.90f));
    DrawTextLine(fonts, "DEVELOPER INSPECTOR", bounds.x + 14.0f, bounds.y + 10.0f, 16, kHeader);

    const char* pageName = LabInspectorPageName(model.page);
    DrawTextLine(fonts,
                 pageName,
                 bounds.x + bounds.width - 14.0f - TextWidth(fonts, pageName, 12),
                 bounds.y + 12.0f,
                 12,
                 kPositive);

    UiTheme theme;
    theme.rowHeight = 22.0f;
    const Rectangle canvasBounds{
        bounds.x, bounds.y + 38.0f, bounds.width - 10.0f, bounds.height - 38.0f - 8.0f};
    if (canvasBounds.height < 540.0f) {
        theme.bodyFontSize = 14;
        theme.smallFontSize = 12;
        theme.sectionFontSize = 16;
    }
    UiCanvas canvas(canvasBounds, theme, fonts, model.inspectorScroll);

    switch (model.page) {
    case LabInspectorPage::Body:
        DrawBodyPage(model, canvas);
        break;
    case LabInspectorPage::Motion:
        DrawMotionPage(model, canvas);
        break;
    case LabInspectorPage::Skeleton:
        DrawSkeletonPage(model, canvas);
        break;
    case LabInspectorPage::Animation:
        DrawAnimationPage(model, canvas);
        break;
    case LabInspectorPage::Performance:
        DrawPerformancePage(model, canvas);
        break;
    case LabInspectorPage::Properties:
        DrawPropertiesPage(model, canvas);
        break;
    case LabInspectorPage::Session:
        DrawSessionPage(model, canvas);
        break;
    case LabInspectorPage::Validation:
        DrawValidationPage(model, canvas);
        break;
    case LabInspectorPage::Combat:
        DrawCombatPage(model, canvas);
        break;
    case LabInspectorPage::World:
        DrawWorldPage(model, canvas);
        break;
    case LabInspectorPage::Perception:
        DrawPerceptionPage(model, canvas);
        break;
    case LabInspectorPage::Count:
        break;
    }
}

void DrawHelpBar(const LabUiModel& model, const UiFonts& fonts, Rectangle bounds)
{
    if (!model.showHelp) {
        return;
    }
    DrawRectangleRec(bounds, Fade(Color{12, 16, 23, 255}, 0.82f));
    DrawRectangleLinesEx(bounds, 1.0f, Fade(kPanelBorder, 0.80f));
    const ScopedScissor clip(
        Rectangle{bounds.x + 1.0f, bounds.y + 1.0f, bounds.width - 2.0f, bounds.height - 2.0f});

    // Narrow layouts get a shorter hint set instead of clipped, unreadable
    // text. The available width depends on both window size and the inspector.
    const char* lines[3] = {
        "1-8 Preview  T Turntable  Space Pause  P Shot  U Hide UI  Tab Panel",
        "V Camera  R Reset  N World  Shift+O Script  O Combat  , Attack  . Phase",
        "F5 Report  F6 Rec  F7 Play  F8 Save  F9 Load  F10 Base  F11 Reload  Alt Cursor  Esc Quit",
    };
    if (bounds.width < 560.0f) {
        lines[0] = "1-8 Preview  Space Pause  P Shot  U Hide UI";
        lines[1] = "Tab Panel  V Camera  N World  O Combat";
        lines[2] = "F5 Report  Alt Cursor  Esc Quit";
    }
    if (bounds.width < 380.0f) {
        lines[0] = "Tab Panel   V Camera   Esc Quit";
        lines[1] = "Space Pause   H Help";
        lines[2] = "N World   O Combat";
    }
    if (model.page == LabInspectorPage::Perception) {
        lines[1] = "Q Perceive Step   Shift+Q Scenario   Top view shows the layout";
    }

    for (int i = 0; i < 3; ++i) {
        DrawTextLine(fonts,
                     lines[i],
                     bounds.x + 12.0f,
                     bounds.y + 9.0f + static_cast<float>(i) * 18.0f,
                     12,
                     kMuted);
    }
}

void DrawOrientationGizmo(const UiFonts& fonts, float cameraYaw, Vector2 center, float radius)
{
    DrawCircleV(center, radius + 6.0f, Fade(Color{10, 13, 19, 255}, 0.70f));
    DrawCircleLines(static_cast<int>(center.x),
                    static_cast<int>(center.y),
                    radius + 6.0f,
                    Fade(kPanelBorder, 0.80f));

    const Vector2 xDirection{std::cos(cameraYaw), std::sin(cameraYaw)};
    const Vector2 zDirection{-std::sin(cameraYaw), std::cos(cameraYaw)};
    const Color xColor{200, 105, 95, 255};
    const Color zColor{95, 145, 205, 255};

    DrawLineEx(center,
               {center.x + xDirection.x * radius, center.y + xDirection.y * radius},
               2.0f,
               xColor);
    DrawLineEx(center,
               {center.x + zDirection.x * radius, center.y + zDirection.y * radius},
               2.0f,
               zColor);

    DrawTextLine(fonts, "X",
                 center.x + xDirection.x * radius - 4.0f,
                 center.y + xDirection.y * radius - 6.0f,
                 12,
                 xColor);
    DrawTextLine(fonts, "Z",
                 center.x + zDirection.x * radius - 4.0f,
                 center.y + zDirection.y * radius - 6.0f,
                 12,
                 zColor);
    DrawCircleV(center, 3.0f, kMuted);
}

} // namespace

const char* LabInspectorPageName(LabInspectorPage page)
{
    switch (page) {
    case LabInspectorPage::Body:
        return "BODY";
    case LabInspectorPage::Motion:
        return "MOTION";
    case LabInspectorPage::Skeleton:
        return "SKELETON";
    case LabInspectorPage::Animation:
        return "ANIMATION";
    case LabInspectorPage::Performance:
        return "PERFORMANCE";
    case LabInspectorPage::Properties:
        return "PROPERTIES";
    case LabInspectorPage::Session:
        return "SESSION";
    case LabInspectorPage::Validation:
        return "VALIDATION";
    case LabInspectorPage::Combat:
        return "COMBAT";
    case LabInspectorPage::World:
        return "WORLD";
    case LabInspectorPage::Perception:
        return "PERCEPTION";
    case LabInspectorPage::Count:
        break;
    }
    return "UNKNOWN";
}

void DrawCharacterLaboratoryUi(const LabUiModel& model, const UiFonts& fonts)
{
    if (!model.showUi) {
        return;
    }

    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    DrawHeader(model, fonts, screenWidth);

    if (model.notice != nullptr && model.notice[0] != '\0') {
        DrawTextLine(fonts, model.notice, 22.0f, 58.0f, 12, kPositive);
    }

    const Rectangle leftBounds{18.0f, 78.0f, 282.0f, static_cast<float>(screenHeight) - 96.0f};
    DrawPreviewPanel(model, fonts, leftBounds);

    const bool inspectorVisible = model.showInspector && screenWidth >= 980;
    if (inspectorVisible) {
        const Rectangle rightBounds{
            static_cast<float>(screenWidth) - 358.0f, 78.0f, 340.0f,
            static_cast<float>(screenHeight) - 96.0f};
        DrawInspectorPanel(model, fonts, rightBounds);
    }

    const float centerLeft = leftBounds.x + leftBounds.width + 18.0f;
    const float centerRight = static_cast<float>(screenWidth) - 18.0f - (inspectorVisible ? 358.0f : 0.0f);
    if (centerRight > centerLeft + 100.0f) {
        DrawHelpBar(model,
                    fonts,
                    {centerLeft, static_cast<float>(screenHeight) - 82.0f,
                     centerRight - centerLeft, 64.0f});
        DrawOrientationGizmo(fonts, model.cameraYaw, {centerRight - 48.0f, 106.0f}, 30.0f);
    }
}

bool ExportLaboratoryReport(const LabUiModel& model,
                            const OrbitCamera& camera,
                            char* outPath,
                            int outPathCapacity)
{
    if (!DirectoryExists("reports")) {
        MakeDirectory("reports");
    }

    const std::time_t now = std::time(nullptr);
    const std::tm* localTime = std::localtime(&now);
    char path[192] = "reports/lab_report.md";
    if (localTime != nullptr) {
        std::strftime(path, sizeof(path), "reports/lab_report_%Y-%m-%d_%H-%M-%S.md", localTime);
    }

    std::ofstream out(path);
    if (!out) {
        return false;
    }
    out << std::fixed << std::setprecision(2);

    out << "# Character Laboratory Diagnostic Report\n\n";
    out << "## Environment\n\n";
    out << "- Window: " << GetScreenWidth() << " x " << GetScreenHeight() << "\n";
    out << "- State: " << LabStateName(model.state) << " | " << model.phaseName << "\n";
    out << "- Paused: " << (model.paused ? "yes" : "no") << "\n";
    out << "- Turntable: " << (model.autoOrbit ? "on" : "off") << "\n";
    if (model.sandbox != nullptr && model.sandbox->DrivesCombat()) {
        out << "- Sandbox: " << CombatScenarioName(model.sandbox->Scenario())
            << " | " << model.sandbox->PhaseName() << "\n";
    }
    out << "\n";

    if (model.pose != nullptr) {
        const PlayerRenderSnapshot& snapshot = model.pose->snapshot;
        out << "## Preview Pose\n\n";
        out << "- Speed: " << snapshot.horizontalSpeed << " m/s\n";
        out << "- Facing: " << snapshot.facingYaw * kRadToDegrees << " deg\n";
        out << "- Grounded: " << (snapshot.grounded ? "yes" : "no") << "\n";
        out << "- Dodging: " << (snapshot.dodging ? "yes" : "no") << "\n";
        out << "- Position: " << snapshot.position.x << ", " << snapshot.position.y << ", "
            << snapshot.position.z << "\n";
        out << "- Velocity: " << snapshot.velocity.x << ", " << snapshot.velocity.y << ", "
            << snapshot.velocity.z << "\n\n";
    }

    out << "## Camera\n\n";
    out << "- Preset: " << OrbitPresetName(camera.Preset()) << "\n";
    out << "- Distance: " << camera.Distance() << " m\n";
    out << "- Pitch: " << camera.Pitch() * kRadToDegrees << " deg\n";
    out << "- Yaw: " << camera.Yaw() * kRadToDegrees << " deg\n\n";

    if (model.debugFrame != nullptr) {
        const CharacterDebugFrame& frame = *model.debugFrame;
        out << "## Mesh Diagnostics\n\n";
        out << "- Meshes: " << frame.mesh.meshCount << "\n";
        out << "- Vertices: " << frame.mesh.vertexCount << "\n";
        out << "- Triangles: " << frame.mesh.triangleCount << "\n";
        out << "- Indices: " << frame.mesh.indexCount << "\n";
        out << "- Degenerate triangles: " << frame.mesh.degenerateTriangles << "\n";
        out << "- Invalid indices: " << frame.mesh.invalidIndices << "\n";
        out << "- Zero-length normals: " << frame.mesh.zeroLengthNormals << "\n";
        out << "- Bounds min: " << frame.mesh.bounds.min.x << ", " << frame.mesh.bounds.min.y
            << ", " << frame.mesh.bounds.min.z << "\n";
        out << "- Bounds max: " << frame.mesh.bounds.max.x << ", " << frame.mesh.bounds.max.y
            << ", " << frame.mesh.bounds.max.z << "\n";
        out << "- Build time: " << frame.mesh.buildMilliseconds << " ms\n\n";

        out << "## Skeleton\n\n";
        out << "- Joints: " << frame.jointCount << "\n";
        if (frame.jointCount > 0) {
            const int jointCount = static_cast<int>(frame.jointCount);
            int index = model.selectedJoint % jointCount;
            if (index < 0) {
                index += jointCount;
            }
            const CharacterDebugJoint& joint = frame.joints[static_cast<std::size_t>(index)];
            const Quaternion rotation = QuaternionFromMatrix(joint.local);
            const Vector3 euler = QuaternionToEuler(rotation);
            out << "- Selected joint: " << PartIdName(static_cast<PartId>(index)) << "\n";
            out << "- Parent: "
                << (joint.parent >= 0 ? PartIdName(static_cast<PartId>(joint.parent)) : "none")
                << "\n";
            out << "- Local position: " << joint.local.m12 << ", " << joint.local.m13
                << ", " << joint.local.m14 << "\n";
            out << "- Local rotation: " << euler.x * kRadToDegrees << ", "
                << euler.y * kRadToDegrees << ", " << euler.z * kRadToDegrees << " deg\n";
            out << "- World position: " << joint.world.m12 << ", " << joint.world.m13
                << ", " << joint.world.m14 << "\n";
        }
        out << "\n";

        const CharacterAnimationDiagnostics& animation = frame.animation;
        out << "## Animation\n\n";
        out << "- Time: " << animation.time << "\n";
        out << "- Gait phase: " << animation.gaitPhase << "\n";
        out << "- Locomotion: " << animation.locomotionBlend << "\n";
        out << "- Sprint: " << animation.sprintBlend << "\n";
        out << "- Slow: " << animation.slowMovementBlend << "\n";
        out << "- Air: " << animation.airBlend << "\n";
        out << "- Dodge: " << animation.dodgeBlend << "\n";
        out << "- Landing: " << animation.landingBlend << "\n";
        out << "- Turn: " << animation.turnBlend << "\n";
        out << "- Guard pressure: " << animation.guardPressureBlend << "\n";
        out << "- Guard broken: " << animation.guardBrokenBlend << "\n";
        out << "- Impact energy: " << animation.impactEnergy << "\n";
        out << "- Hit reaction: " << animation.hitReaction << "\n";
        out << "- Stop settle: " << animation.stopSettle << "\n";
        out << "- Attack phase: " << AttackPhaseName(animation.attackPhases)
            << " (opening " << animation.attackPhases.opening
            << ", signal " << animation.attackPhases.signal
            << ", active " << animation.attackPhases.active
            << ", end pose " << animation.attackPhases.endPose
            << ", return " << animation.attackPhases.recovery << ")\n";
        out << "- Combat intent weights:";
        for (std::size_t i = 0; i < animation.combatIntentWeights.size(); ++i) {
            out << " " << IntentName(static_cast<CombatIntent>(i)) << "="
                << animation.combatIntentWeights[i];
        }
        out << "\n\n";
    }

    if (model.profile != nullptr) {
        const FrameProfile& profile = *model.profile;
        out << "## Performance\n\n";
        out << "- Frame: " << profile.frameMilliseconds << " ms\n";
        out << "- FPS: " << profile.fps << "\n";
        out << "- Draw calls: "
            << (profile.drawCalls >= 0 ? TextFormat("%d", profile.drawCalls) : "n/a (rlgl)")
            << "\n";
        out << "- Mesh build: " << profile.meshBuildMilliseconds << " ms\n";
        for (std::size_t i = 0; i < static_cast<std::size_t>(ProfileSection::Count); ++i) {
            out << "- " << ProfileSectionName(static_cast<ProfileSection>(i)) << ": "
                << profile.sectionMilliseconds[i] << " ms\n";
        }
        out << "- GPU timing: not exposed by raylib/rlgl\n\n";
    }

    if (model.metrics != nullptr) {
        const BiomechanicsMetricsSampler& metrics = *model.metrics;
        out << "## Biomechanics Validation\n\n";
        out << "- Samples: " << metrics.SampleCount() << "\n";
        out << "- Warnings: " << metrics.WarningCount() << "\n";
        out << "- Failures: " << metrics.FailureCount() << "\n";
        if (metrics.HasBaseline()) {
            out << "- Baseline scenario: " << metrics.BaselineScenario() << "\n";
        } else {
            out << "- Baseline scenario: none\n";
        }
        out << "- Trunk joint angles (deg):";
        for (std::size_t i = 0; i < metrics.TrunkJointAngles().size(); ++i) {
            out << (i == 0 ? " " : ", ") << metrics.TrunkJointAngles()[i];
        }
        out << "\n\n";

        out << "| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status | Baseline delta |\n";
        out << "| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (std::size_t i = 0; i < kMetricCount; ++i) {
            const MetricId id = static_cast<MetricId>(i);
            const MetricDescriptor& descriptor = MetricDescriptorFor(id);
            out << "| " << descriptor.name
                << " | " << descriptor.frame
                << " | " << descriptor.units
                << " | " << metrics.Value(id)
                << " | " << metrics.History(id).Maximum()
                << " | " << descriptor.warning
                << " | " << descriptor.failure
                << " | " << MetricStatusName(ClassifyMetric(id, metrics.History(id).Maximum()))
                << " | " << (metrics.HasBaseline() ? TextFormat("%+.2f", metrics.BaselineDelta(id)) : "n/a")
                << " |\n";
        }
        out << "\nStatus is worst-case over the retained window; Value is instantaneous.\n\n";

        out << "\n### Validation Warnings\n\n";
        bool anyWarning = false;
        for (std::size_t i = 0; i < kMetricCount; ++i) {
            const MetricId id = static_cast<MetricId>(i);
            const MetricStatus status = ClassifyMetric(id, metrics.History(id).Maximum());
            if (status != MetricStatus::Warning && status != MetricStatus::Failure) {
                continue;
            }
            const MetricDescriptor& descriptor = MetricDescriptorFor(id);
            anyWarning = true;
            out << "- " << descriptor.name << " = " << metrics.History(id).Maximum() << " "
                << descriptor.units << " window max (" << MetricStatusName(status)
                << "; warn " << descriptor.warning << ", fail " << descriptor.failure << ")\n";
        }
        if (!anyWarning) {
            out << "- none\n";
        }
        out << "\n";
    }

    if (model.sandbox != nullptr && model.sandbox->DrivesCombat()) {
        const CombatSandbox& sandbox = *model.sandbox;
        const CombatFrameDiagnostics& diagnostics = sandbox.Diagnostics();
        out << "## Combat Sandbox\n\n";
        out << "- Scenario: " << CombatScenarioName(sandbox.Scenario()) << "\n";
        out << "- Phase: " << sandbox.PhaseName() << "\n";
        out << "- Weapon tip speed: " << diagnostics.tipSpeed << " m/s\n";
        out << "- Impacts: " << diagnostics.impactCount << "\n";
        out << "- Last impulse: " << diagnostics.impactImpulse << "\n";
        out << "- Response angle: " << diagnostics.responseAngle << " deg\n";
        out << "- Recovery: "
            << (diagnostics.recoverySeconds >= 0.0f ? TextFormat("%.2f s", diagnostics.recoverySeconds) : "pending")
            << "\n";
        out << "- Tip sweep: z min " << diagnostics.tipMinZ
            << ", y max " << diagnostics.tipMaxY
            << ", tip@" << diagnostics.tipAtMinZ.x << ","
            << diagnostics.tipAtMinZ.y << ","
            << diagnostics.tipAtMinZ.z << "\n";
        out << "- Two-hand blend: " << diagnostics.twoHandBlend
            << ", hand span " << diagnostics.handSpan << " m"
            << ", grip error " << diagnostics.gripError << " m"
            << ", grip fraction " << diagnostics.gripFraction << "\n";
        out << "- Dummy tilt: " << diagnostics.dummyTiltDegrees << " deg\n";
        if (sandbox.AttackPhaseOverride() >= 0.0f) {
            out << "- Attack preview phase: " << sandbox.AttackPhaseOverride() << "\n";
        }
        out << "\n";
    }

    if (model.world != nullptr) {
        const WorldSandbox& world = *model.world;
        const WorldSandboxReport& report = world.Report();
        const WorldRegistry& registry = world.World();

        auto targetName = [&registry](WorldObjectId id) {
            const WorldObject* object = registry.Find(id);
            return object != nullptr ? WorldObjectKindName(object->kind) : "-";
        };

        out << "## World & Interaction\n\n";
        out << "- Scenario: " << WorldScriptScenarioName(world.Scenario()) << "\n";
        out << "- Objects: " << registry.Count() << "\n";
        out << "- Script: " << report.steps << " steps, " << report.passed << " passed, "
            << report.failed << " failed\n";
        out << "- Broad phase: " << report.spatialEntries << " indexed entries\n";
        for (std::uint8_t actor = 0; actor < world.ActorCount(); ++actor) {
            const Interactor& interactor = world.Actor(actor);
            out << "- Actor " << static_cast<int>(actor) + 1 << ": "
                << interactor.position.x << ", " << interactor.position.y << ", "
                << interactor.position.z
                << " | carrying: "
                << (interactor.HasCarried() ? targetName(interactor.carried) : "none") << "\n";
        }
        if (report.selection.Valid()) {
            out << "- Target: " << targetName(report.selection.id)
                << " at " << report.selection.distance << " m"
                << " | prompt: " << report.prompt.text << "\n";
        } else {
            out << "- Target: none in the aim cone\n";
        }
        out << "\n";

        out << "| Step | Kind | Interaction | Actor | Target | Result | Expected | Status |\n";
        out << "| --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (std::size_t i = 0; i < report.steps; ++i) {
            const WorldScriptStepResult& result = report.results[i];
            const WorldScriptStep& step = world.StepAt(i);
            out << "| " << i + 1
                << " | " << WorldStepKindName(result.kind)
                << " | " << (result.kind == WorldStepKind::Interaction
                                 ? InteractionTypeName(result.type)
                                 : "-")
                << " | " << static_cast<int>(result.actorIndex) + 1
                << " | " << targetName(result.target);
            if (result.kind == WorldStepKind::Interaction) {
                out << " | " << (result.success ? "ok" : InteractionFailureName(result.failure))
                    << (result.blocked ? " (blocked)" : "")
                    << " | " << (step.expectSuccess
                                    ? "ok"
                                    : InteractionFailureName(step.expectedFailure))
                    << (step.expectBlocked ? " (blocked)" : "");
            } else {
                out << " | " << result.value
                    << " | " << step.expectedValue;
            }
            out << " | " << (result.passed ? "PASS" : "FAIL")
                << " |\n";
        }

        out << "\n### Object States\n\n";
        out << "| Id | Kind | Position | State | Activation | Owner | Durability | Tags | Contents | Metadata |\n";
        out << "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (std::size_t i = 0; i < registry.Count(); ++i) {
            const WorldObject& object = registry.At(i);
            out << "| " << object.id
                << " | " << WorldObjectKindName(object.kind)
                << " | " << object.transform.position.x << ", "
                << object.transform.position.y << ", " << object.transform.position.z
                << " | " << ObjectInteractionStateName(object.interactionState)
                << " | " << ObjectActivationStateName(object.activationState)
                << " | " << object.ownerId
                << " | " << object.durability << "/" << object.maxDurability
                << " | " << DescribeTags(object.tags)
                << " | ";
            for (std::uint8_t c = 0; c < object.contentCount; ++c) {
                out << (c == 0 ? "" : ", ") << targetName(object.contents[c]);
            }
            out << " | ";
            for (std::uint8_t m = 0; m < object.metadata.count; ++m) {
                char value[64] = "";
                FormatMetadataValue(object.metadata.entries[m], value, sizeof(value));
                out << (m == 0 ? "" : ", ") << object.metadata.entries[m].key << "=" << value;
            }
            out << " |\n";
        }
        out << "\n";
    }

    if (model.perception != nullptr) {
        const PerceptionSandbox& perception = *model.perception;
        const PerceptionSandboxReport& report = perception.Report();
        const AgentRegistry& agents = perception.Agents();
        const WorldRegistry& world = perception.World();

        auto objectName = [&world](WorldObjectId id) {
            const WorldObject* object = world.Find(id);
            return object != nullptr ? WorldObjectKindName(object->kind) : "-";
        };

        out << "## Perception & Memory\n\n";
        out << "- Scenario: " << PerceptionScenarioName(perception.Scenario()) << "\n";
        out << "- Script: " << report.steps << " steps, " << report.passed << " passed, "
            << report.failed << " failed\n";
        out << "- Primary agent: visible " << report.visible
            << ", heard " << report.heard
            << ", occluded " << report.occluded
            << ", memory " << report.memoryEntries
            << ", mean confidence " << report.meanConfidence
            << ", evictions " << report.evictions
            << ", forgotten " << report.forgotten << "\n";
        out << "- Objects: " << world.Count() << " | agents: " << agents.Count() << "\n\n";

        out << "| Agent | Team | Position | Yaw (deg) | Sight (m) | Cone (deg) | Hearing (m) | Memory | Confidence |\n";
        out << "| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (std::size_t a = 0; a < agents.Count(); ++a) {
            const Agent& agent = agents.At(a);
            out << "| " << a + 1
                << " | " << agent.team
                << " | " << agent.transform.position.x << ", "
                << agent.transform.position.y << ", " << agent.transform.position.z
                << " | " << agent.transform.yaw * kRadToDegrees
                << " | " << agent.senses.sightRange
                << " | " << agent.senses.fieldOfView * kRadToDegrees
                << " | " << agent.senses.hearingRadius
                << " | " << agent.memory.Count()
                << " | " << agent.memory.MeanConfidence()
                << " |\n";
        }

        out << "\n| Step | Command | Sight | Sound | Occluded | Memory | Evictions | Forgotten | Confidence | Status |\n";
        out << "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (std::size_t i = 0; i < report.steps; ++i) {
            const PerceptionScriptStepResult& result = report.results[i];
            const PerceptionScriptStep& step = perception.StepAt(i);
            auto cell = [](int value, int expected) {
                return expected < 0 ? TextFormat("%d", value)
                                    : TextFormat("%d (exp %d)", value, expected);
            };
            out << "| " << i + 1
                << " | " << PerceptionCommandName(result.command)
                << " | " << cell(result.visible, step.expectedVisible)
                << " | " << cell(result.heard, step.expectedHeard)
                << " | " << cell(result.occluded, step.expectedOccluded)
                << " | " << cell(result.memoryEntries, step.expectedMemoryEntries)
                << " | " << cell(result.evictions, step.expectedEvictions)
                << " | " << cell(result.forgotten, step.expectedForgotten);
            if (step.expectedMeanConfidence >= 0.0f) {
                out << " | " << result.meanConfidence << " (exp " << step.expectedMeanConfidence << ")";
            } else {
                out << " | " << result.meanConfidence;
            }
            out << " | " << (result.passed ? "PASS" : "FAIL") << " |\n";
        }

        out << "\n### Memory Entries\n\n";
        out << "| Agent | Object | Channel | Confidence | Age (s) | Observations | Position |\n";
        out << "| --- | --- | --- | --- | --- | --- | --- |\n";
        bool anyEntry = false;
        for (std::size_t a = 0; a < agents.Count(); ++a) {
            const AgentMemory& memory = agents.At(a).memory;
            for (std::size_t e = 0; e < memory.Count(); ++e) {
                const MemoryEntry& entry = memory.At(e);
                anyEntry = true;
                out << "| " << a + 1
                    << " | " << objectName(entry.objectId) << " (" << entry.objectId << ")"
                    << " | " << SenseChannelName(entry.channel)
                    << " | " << entry.confidence
                    << " | " << entry.age
                    << " | " << entry.observations
                    << " | " << entry.position.x << ", " << entry.position.y
                    << ", " << entry.position.z
                    << " |\n";
            }
        }
        if (!anyEntry) {
            out << "| - | none | - | - | - | - | - |\n";
        }
        out << "\n";

        if (model.perceptionMetrics != nullptr) {
            const PerceptionMetricsSampler& metrics = *model.perceptionMetrics;
            out << "### Perception Metrics\n\n";
            out << "- Samples: " << metrics.SampleCount()
                << " | warnings: " << metrics.WarningCount()
                << " | failures: " << metrics.FailureCount() << "\n\n";
            out << "| Metric | Frame | Unit | Value | Window max | Warn | Fail | Status |\n";
            out << "| --- | --- | --- | --- | --- | --- | --- | --- |\n";
            for (std::size_t i = 0; i < kPerceptionMetricCount; ++i) {
                const PerceptionMetricId id = static_cast<PerceptionMetricId>(i);
                const PerceptionMetricDescriptor& descriptor = PerceptionMetricDescriptorFor(id);
                out << "| " << descriptor.name
                    << " | " << descriptor.frame
                    << " | " << descriptor.units
                    << " | " << metrics.Value(id)
                    << " | " << metrics.History(id).Maximum()
                    << " | " << (descriptor.warning >= 0.0f ? TextFormat("%.2f", descriptor.warning) : "none")
                    << " | " << (descriptor.failure >= 0.0f ? TextFormat("%.2f", descriptor.failure) : "none")
                    << " | " << MetricStatusName(metrics.Status(id))
                    << " |\n";
            }
            out << "\nThresholds are capacity guards; behavior is checked by the script.\n\n";
        }
    }

    if (model.layers != nullptr) {
        out << "## Debug Layers\n\n";
        for (std::size_t i = 0; i < model.layers->Count(); ++i) {
            const DebugLayerDefinition& layer = model.layers->At(i);
            out << "- " << layer.name << ": " << (layer.enabled ? "on" : "off") << "\n";
        }
        out << "\n";
    }

    if (model.definition != nullptr) {
        const BodyProportions& proportions = model.definition->proportions;
        const MeshQuality& quality = model.definition->quality;
        out << "## Body Definition\n\n";
        out << "- Head " << proportions.headScale << ", neck " << proportions.neckLength
            << ", shoulder " << proportions.shoulderWidth << "\n";
        out << "- Chest " << proportions.chestWidth << "/" << proportions.chestDepth
            << ", waist " << proportions.waistWidth << ", pelvis " << proportions.pelvisWidth
            << "\n";
        out << "- Arm " << proportions.armLength << "/" << proportions.armThickness
            << ", leg " << proportions.legLength << "/" << proportions.legThickness << "\n";
        out << "- Hand " << proportions.handScale << ", foot " << proportions.footScale
            << ", joint " << proportions.jointScale << "\n";
        out << "- Mesh quality: limb " << quality.limbSegments << ", torso "
            << quality.torsoSegments << ", cloth " << quality.clothSegments << ", sphere "
            << quality.sphereRings << "/" << quality.sphereSlices << ", boot "
            << quality.bootSegments << ", shadow " << quality.shadowSegments << "\n";
        if (model.debugFrame != nullptr) {
            const CharacterProportionAudit& audit = model.debugFrame->mesh.proportions;
            out << "- Proportion audit (rest): height " << audit.standingHeight
                << " m, heads tall " << audit.headsTall
                << ", shoulder/hip " << audit.shoulderHipRatio
                << " (" << audit.shoulderSpan << " / " << audit.hipSpan << " m)"
                << ", leg/height " << audit.legHeightRatio
                << ", arm span/height " << audit.armHeightRatio
                << " (" << audit.armSpan << " m)\n";
        }
    }

    out.flush();
    if (!out.good()) {
        return false;
    }
    if (outPath != nullptr && outPathCapacity > 0) {
        std::snprintf(outPath, static_cast<std::size_t>(outPathCapacity), "%s", path);
    }
    return true;
}
