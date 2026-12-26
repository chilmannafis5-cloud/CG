#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "BiomechanicsMetrics.hpp" // MetricHistory, MetricStatus, MetricStatusName
#include "Perception.hpp"

// ---------------------------------------------------------------------------
// Perception & Memory Measurement Framework (ENGGINE Tools)
// ---------------------------------------------------------------------------
//
// Complements BiomechanicsMetrics with the same measurement contract:
//
//   name       - stable display name.
//   purpose    - why the metric exists.
//   definition - the mathematical definition.
//   frame      - the coordinate frame it is measured in.
//   units      - physical unit.
//   sampling   - once per perception step (fixed 1/60 s in automation), from
//                the step statistics. Never from wall-clock time.
//   thresholds - warning/failure tolerance. A negative threshold means the
//                metric is diagnostic: it is recorded but never classified.
//                Thresholds are inclusive for the lower-is-worse metrics and
//                exclusive for the upper-is-worse ones, matching
//                BiomechanicsMetrics::ClassifyMetric.
//
// All values are deterministic functions of the fixed-step scenario. The
// histories are the same fixed-capacity ring buffers used by the
// biomechanics framework, so sampling performs no allocation.

enum class PerceptionMetricId : std::uint8_t {
    VisibleObjects = 0,
    OccludedObjects,
    HeardEvents,
    MemoryEntries,
    MeanConfidence,
    Evictions,
    Count
};

inline constexpr std::size_t kPerceptionMetricCount =
    static_cast<std::size_t>(PerceptionMetricId::Count);

struct PerceptionMetricDescriptor {
    const char* name;
    const char* purpose;
    const char* definition;
    const char* frame;
    const char* units;
    float expected;
    float warning;
    float failure;
    bool lowerIsWorse;
};

const PerceptionMetricDescriptor& PerceptionMetricDescriptorFor(PerceptionMetricId id);
const char* PerceptionMetricName(PerceptionMetricId id);

// One sampled step. The fields mirror PerceptionStepStats so the sampler can
// be fed directly from StepAgentPerception.
struct PerceptionFrameInput {
    std::size_t visible = 0;
    std::size_t occluded = 0;
    std::size_t heard = 0;
    std::size_t memoryEntries = 0;
    float meanConfidence = 0.0f;
    std::size_t evictions = 0;
};

// Classifies one value. MeanConfidence is only classified when
// `memoryEntries` is non-zero (an empty memory has no confidence to judge);
// every other metric ignores the entry count.
MetricStatus ClassifyPerceptionMetric(PerceptionMetricId id,
                                      float value,
                                      std::size_t memoryEntries);

class PerceptionMetricsSampler {
public:
    void Reset();

    // Consumes one perception step. Must be called after the sandbox stepped.
    void BeginFrame(const PerceptionFrameInput& input);

    float Value(PerceptionMetricId id) const;
    MetricStatus Status(PerceptionMetricId id) const;
    const MetricHistory& History(PerceptionMetricId id) const;
    std::size_t SampleCount() const { return sampleCount_; }

    int WarningCount() const;
    int FailureCount() const;

private:
    std::array<MetricHistory, kPerceptionMetricCount> histories_{};
    std::array<float, kPerceptionMetricCount> values_{};
    std::array<MetricStatus, kPerceptionMetricCount> statuses_{};
    std::size_t sampleCount_ = 0;
};
