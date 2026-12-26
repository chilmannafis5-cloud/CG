#include "PerceptionMetrics.hpp"

#include <cmath>

namespace {

// The thresholds below are capacity guards, not behavioral rules. Scripted
// scenarios check behavior (exact counts per step); these thresholds only
// catch structural violations such as a sensor list or memory store outgrowing
// its documented bounds.
//
// Capacities at the largest supported configuration:
//   sensed entries   kMaxAgents * kMaxSensedObjects        = 512
//   sound entries    kMaxAgents * kMaxSoundEventsPerStep   = 128
//   memory entries   kMaxAgents * kAgentMemoryCapacity      = 128

using Descriptor = PerceptionMetricDescriptor;

constexpr std::array<Descriptor, kPerceptionMetricCount> kDescriptors{{
    {"Visible Objects",
     "Count of objects reported through the sight channel; detects sensor saturation.",
     "Sum over agents of stored sight entries in one perception step (capacity 512).",
     "World Space",
     "objects",
     0.0f,
     320.0f,
     480.0f,
     false},
    {"Occluded Objects",
     "Count of objects inside range and cone that line-of-sight rejected.",
     "Sum over agents of objects rejected by CollisionWorld::Raycast in one step (capacity 512).",
     "World Space",
     "objects",
     0.0f,
     320.0f,
     480.0f,
     false},
    {"Heard Events",
     "Count of sound-channel entries; detects sound staging saturation.",
     "Sum over agents of stored sound entries in one perception step (capacity 128).",
     "World Space",
     "events",
     0.0f,
     96.0f,
     120.0f,
     false},
    {"Memory Entries",
     "Retained memory size; detects memory-store saturation.",
     "Sum over agents of retained entries after the step (capacity 8 per agent, 128 total).",
     "Agent Memory",
     "entries",
     0.0f,
     96.0f,
     120.0f,
     false},
    {"Mean Confidence",
     "Average confidence of retained memories; low values mean stale memory.",
     "Mean of MemoryEntry::confidence over all retained entries; 0 when empty. Only classified when entries exist.",
     "Agent Memory",
     "ratio (0..1)",
     1.0f,
     0.25f,
     0.05f,
     true},
    {"Evictions",
     "Cumulative entries evicted by the documented weakest-first policy.",
     "Sum over agents of AgentMemory::EvictionCount after the step. No threshold: evictions are expected under memory pressure.",
     "Agent Memory",
     "entries",
     0.0f,
     -1.0f,
     -1.0f,
     false},
}};

} // namespace

const PerceptionMetricDescriptor& PerceptionMetricDescriptorFor(PerceptionMetricId id)
{
    const std::size_t index = static_cast<std::size_t>(id);
    return kDescriptors[index < kDescriptors.size() ? index : 0];
}

const char* PerceptionMetricName(PerceptionMetricId id)
{
    return PerceptionMetricDescriptorFor(id).name;
}

MetricStatus ClassifyPerceptionMetric(PerceptionMetricId id,
                                      float value,
                                      std::size_t memoryEntries)
{
    const PerceptionMetricDescriptor& descriptor = PerceptionMetricDescriptorFor(id);
    if (descriptor.warning < 0.0f || descriptor.failure < 0.0f) {
        return MetricStatus::Ok;
    }
    if (id == PerceptionMetricId::MeanConfidence && memoryEntries == 0) {
        return MetricStatus::Ok;
    }

    if (descriptor.lowerIsWorse) {
        if (value <= descriptor.failure) {
            return MetricStatus::Failure;
        }
        if (value <= descriptor.warning) {
            return MetricStatus::Warning;
        }
        return MetricStatus::Ok;
    }

    if (value > descriptor.failure) {
        return MetricStatus::Failure;
    }
    if (value > descriptor.warning) {
        return MetricStatus::Warning;
    }
    return MetricStatus::Ok;
}

void PerceptionMetricsSampler::Reset()
{
    for (MetricHistory& history : histories_) {
        history.Clear();
    }
    values_ = {};
    statuses_ = {};
    sampleCount_ = 0;
}

void PerceptionMetricsSampler::BeginFrame(const PerceptionFrameInput& input)
{
    const std::array<float, kPerceptionMetricCount> samples{
        static_cast<float>(input.visible),
        static_cast<float>(input.occluded),
        static_cast<float>(input.heard),
        static_cast<float>(input.memoryEntries),
        input.meanConfidence,
        static_cast<float>(input.evictions)};

    for (std::size_t i = 0; i < kPerceptionMetricCount; ++i) {
        const PerceptionMetricId id = static_cast<PerceptionMetricId>(i);
        values_[i] = samples[i];
        statuses_[i] = ClassifyPerceptionMetric(id, samples[i], input.memoryEntries);
        histories_[i].Push(samples[i]);
    }
    ++sampleCount_;
}

float PerceptionMetricsSampler::Value(PerceptionMetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    return values_[index < values_.size() ? index : 0];
}

MetricStatus PerceptionMetricsSampler::Status(PerceptionMetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    return statuses_[index < statuses_.size() ? index : 0];
}

const MetricHistory& PerceptionMetricsSampler::History(PerceptionMetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    return histories_[index < histories_.size() ? index : 0];
}

int PerceptionMetricsSampler::WarningCount() const
{
    int count = 0;
    for (MetricStatus status : statuses_) {
        if (status == MetricStatus::Warning) {
            ++count;
        }
    }
    return count;
}

int PerceptionMetricsSampler::FailureCount() const
{
    int count = 0;
    for (MetricStatus status : statuses_) {
        if (status == MetricStatus::Failure) {
            ++count;
        }
    }
    return count;
}
