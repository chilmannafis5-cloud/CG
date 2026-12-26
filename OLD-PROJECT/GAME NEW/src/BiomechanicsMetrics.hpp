#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "CharacterPresentation.hpp"
#include "Player.hpp"

// ---------------------------------------------------------------------------
// Biomechanics Measurement Framework
// ---------------------------------------------------------------------------
//
// Every metric in this framework is defined by the same contract:
//
//   name         - stable display name.
//   purpose      - why the metric exists.
//   definition   - the mathematical definition (see each descriptor below).
//   frame        - the coordinate frame it is measured in. One metric never
//                  mixes frames; conversions are stated explicitly.
//   units        - physical unit.
//   sampling     - once per rendered frame, from CharacterDebugFrame (the
//                  exact transforms that produced the frame) plus the
//                  PlayerRenderSnapshot and frame delta. Rates divide by the
//                  measured frame delta.
//   expected     - upper bound of normal operation.
//   warning      - tolerance breach: the diagnostic report records a warning.
//   failure      - the pose is outside plausible human behavior.
//
// Coordinate frame conventions used by the whole laboratory:
//
//   World Space        - global scene coordinates (y up, ground at y = 0).
//   Character Space    - relative to the character root joint (root world
//                        transform removed; facing yaw therefore excluded).
//   Local Joint Space  - relative to each joint's parent (the joint's own
//                        local rotation/translation).
//   Model Space        - procedural mesh space before any part transform.
//
// Transformations between frames are explicit:
//   world -> character: p_char = inverse(rootWorld) * p_world
//   local -> world:     q_world = q_parentWorld * q_local
// (raylib row-vector convention; see CharacterPresentation.cpp quaternion
// helpers, verified numerically.)
//
// All metrics are deterministic functions of the frame data and frame delta:
// they do not depend on camera orientation, viewport size, or wall-clock time.
// Histories are fixed-capacity ring buffers; sampling performs no allocation.
// ---------------------------------------------------------------------------

enum class MetricId : std::uint8_t {
    PelvisPitch = 0,
    PelvisYaw,
    PelvisRoll,
    MaxTrunkJointAngle,
    MaxJointAngularSpeed,
    MaxFrameTransformDelta,
    MaxBoneLengthError,
    ComLateralOffset,
    ComAcceleration,
    FootSlipSpeed,
    FootPenetration,
    SymmetryError,
    RootVerticalError,
    WeaponTipSpeed,
    ImpactImpulse,
    ImpactResponseAngle,
    Count
};

inline constexpr std::size_t kMetricCount = static_cast<std::size_t>(MetricId::Count);

struct MetricDescriptor {
    const char* name;
    const char* purpose;
    const char* definition;
    const char* frame;
    const char* units;
    float expected;
    float warning;
    float failure;
};

const MetricDescriptor& MetricDescriptorFor(MetricId id);
const char* MetricName(MetricId id);
const char* MetricFrame(MetricId id);
const char* MetricUnits(MetricId id);

enum class MetricStatus : std::uint8_t {
    Ok = 0,
    Warning,
    Failure,
    Unavailable
};

const char* MetricStatusName(MetricStatus status);
MetricStatus ClassifyMetric(MetricId id, float value);

// Combat diagnostics supplied by the laboratory's combat sandbox. All values
// are World Space and already reduced to a single scalar per frame.
struct CombatMetricInput {
    float weaponTipSpeed = 0.0f;      // m/s, speed of the weapon tip
    float impactImpulse = 0.0f;       // presentation impulse magnitude (0..~1)
    float impactResponseAngle = 0.0f; // deg, max trunk joint angle in the
                                     // response window after the last impact
};

// Fixed-capacity history: index 0 is the newest sample.
struct MetricHistory {
    static constexpr std::size_t kCapacity = 240;

    std::array<float, kCapacity> values{};
    std::size_t count = 0;
    std::size_t head = 0; // next write slot

    void Push(float value);
    void Clear();
    float At(std::size_t age) const; // 0 = newest
    float Maximum() const;
    float Average() const;
};

// Samples biomechanics metrics from the presentation debug frame.
//
// It owns only measurement state (histories, previous-frame transforms,
// baseline values). It never mutates the character, camera, or gameplay.
class BiomechanicsMetricsSampler {
public:
    void Reset();

    // Consumes one rendered frame. Must be called after CharacterPresentation
    // has produced the debug frame for this frame.
    void BeginFrame(const CharacterDebugFrame& frame,
                    const PlayerRenderSnapshot& snapshot,
                    float deltaTime,
                    const CombatMetricInput& combat = CombatMetricInput{});

    float Value(MetricId id) const;
    MetricStatus Status(MetricId id) const;
    const MetricHistory& History(MetricId id) const;
    std::size_t SampleCount() const { return sampleCount_; }

    int WarningCount() const;
    int FailureCount() const;

    // Per-joint trunk detail for the validation page (degrees, chain order
    // pelvis-spine, spine-chest, chest-neck, neck-head).
    const std::array<float, 4>& TrunkJointAngles() const { return trunkJointAngles_; }

    // --- Baseline regression ------------------------------------------------
    // Baselines are stored per scenario (preview state name) as
    // "scenario|metricIndex|value" text lines. Loading keeps every scenario in
    // memory and activates the requested one.
    bool SaveBaseline(const char* path, const char* scenario) const;
    bool LoadBaseline(const char* path, const char* scenario);
    bool HasBaseline() const { return baselineActive_; }
    const char* BaselineScenario() const { return baselineScenario_; }
    float BaselineValue(MetricId id) const;
    float BaselineDelta(MetricId id) const; // current - baseline
    bool Regressed(MetricId id) const;       // delta beyond the warning tolerance

private:
    void PushSample(MetricId id, float value);

    std::array<MetricHistory, kMetricCount> histories_{};
    std::array<float, kMetricCount> values_{};
    std::array<MetricStatus, kMetricCount> statuses_{};
    std::array<Quaternion, kCharacterDebugJointCapacity> previousLocal_{};
    std::array<Vector3, kCharacterDebugJointCapacity> previousLocalTranslation_{};
    std::array<Vector3, kCharacterDebugJointCapacity> previousLocalDelta_{};
    Vector3 previousCom_{};
    Vector3 previousComVelocity_{};
    float smoothedComAcceleration_ = 0.0f;
    Vector3 previousRoot_{};
    Vector3 previousFootLeft_{};
    Vector3 previousFootRight_{};
    bool hasPrevious_ = false;
    float deltaTime_ = 0.0f;
    std::size_t sampleCount_ = 0;
    std::array<float, 4> trunkJointAngles_{};

    std::array<float, kMetricCount> baseline_{};
    std::array<bool, kMetricCount> baselinePresent_{};
    bool baselineActive_ = false;
    char baselineScenario_[32] = "";
};
