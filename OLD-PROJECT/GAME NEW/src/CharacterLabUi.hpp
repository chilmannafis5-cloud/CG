#pragma once

#include <cstdint>

#include "CharacterDefinition.hpp"
#include "BiomechanicsMetrics.hpp"
#include "CharacterLabPreview.hpp"
#include "CharacterPresentation.hpp"
#include "CombatSandbox.hpp"
#include "DebugLayers.hpp"
#include "FrameProfiler.hpp"
#include "LabSessionRecorder.hpp"
#include "OrbitCamera.hpp"
#include "PerceptionMetrics.hpp"
#include "PerceptionSandbox.hpp"
#include "PropertyInspector.hpp"
#include "UiFramework.hpp"
#include "WorldSandbox.hpp"

// Pages of the developer inspector. The page is part of tool state, not
// character state.
enum class LabInspectorPage : std::uint8_t {
    Body = 0,
    Motion,
    Skeleton,
    Animation,
    Performance,
    Properties,
    Session,
    Validation,
    Combat,
    World,
    Perception,
    Count
};

const char* LabInspectorPageName(LabInspectorPage page);

// Everything the laboratory UI needs to present. It is assembled by the
// front-end composition root from read-only tool state; the UI owns nothing.
struct LabUiModel {
    LabState state = LabState::Idle;
    const char* phaseName = "";
    const LabPose* pose = nullptr;
    bool autoOrbit = false;
    bool paused = false;

    bool showChannels = true;
    bool showInspector = true;
    bool showHelp = true;
    bool showUi = true;

    LabInspectorPage page = LabInspectorPage::Body;
    int selectedJoint = 0;

    OrbitPreset cameraPreset = OrbitPreset::ThreeQuarter;
    float cameraYaw = 0.0f;
    float cameraPitch = 0.0f;
    float cameraDistance = 0.0f;

    const CharacterDebugFrame* debugFrame = nullptr;
    const CharacterDefinition* definition = nullptr;
    const DebugLayerRegistry* layers = nullptr;
    const PropertyInspector* properties = nullptr;
    const FrameProfile* profile = nullptr;
    const LabSessionRecorder* recorder = nullptr;
    const BiomechanicsMetricsSampler* metrics = nullptr;
    const CombatSandbox* sandbox = nullptr;
    const WorldSandbox* world = nullptr;
    const PerceptionSandbox* perception = nullptr;
    const PerceptionMetricsSampler* perceptionMetrics = nullptr;

    // Transient status line (recording saved, report path, baseline loaded).
    const char* notice = nullptr;

    // Inspector content scroll offset owned by the front end; PageUp/PageDown,
    // Home, or the mouse wheel over the inspector move it.
    float inspectorScroll = 0.0f;
};

void DrawCharacterLaboratoryUi(const LabUiModel& model, const UiFonts& fonts);

// Writes a markdown diagnostic report to reports/. Returns the path through
// the out buffer, or false when the file could not be written.
bool ExportLaboratoryReport(const LabUiModel& model, const OrbitCamera& camera, char* outPath, int outPathCapacity);
