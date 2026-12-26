#include "AutomationSupport.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "MathSmoothing.hpp"

namespace {

bool SameScenario(const char* a, const char* b)
{
    return a != nullptr && b != nullptr && std::strncmp(a, b, PerformanceGate::kScenarioLength - 1) == 0;
}

} // namespace

ImageComparison CompareImageToReference(Image current,
                                        const char* referencePath,
                                        int channelTolerance,
                                        float maxDifferingRatio)
{
    ImageComparison result;
    result.width = current.width;
    result.height = current.height;

    if (referencePath == nullptr || !FileExists(referencePath)) {
        return result;
    }
    Image reference = LoadImage(referencePath);
    if (reference.data == nullptr) {
        return result;
    }
    result.referenceAvailable = true;

    if (reference.width != current.width || reference.height != current.height
        || current.format != reference.format) {
        // Mismatched captures are a failure; the ratio is maximally different.
        result.passed = false;
        result.differingRatio = 1.0f;
        UnloadImage(reference);
        return result;
    }

    const unsigned char* currentPixels = static_cast<const unsigned char*>(current.data);
    const unsigned char* referencePixels = static_cast<const unsigned char*>(reference.data);
    const int channels = 4; // LoadImageFromScreen is RGBA
    const long long pixelCount = static_cast<long long>(current.width) * current.height;
    long long differing = 0;
    int maxDelta = 0;

    for (long long pixel = 0; pixel < pixelCount; ++pixel) {
        const long long offset = pixel * channels;
        int pixelDelta = 0;
        for (int channel = 0; channel < channels; ++channel) {
            const int delta = std::abs(static_cast<int>(currentPixels[offset + channel])
                                      - static_cast<int>(referencePixels[offset + channel]));
            pixelDelta = delta > pixelDelta ? delta : pixelDelta;
        }
        if (pixelDelta > channelTolerance) {
            ++differing;
        }
        maxDelta = pixelDelta > maxDelta ? pixelDelta : maxDelta;
    }

    result.maxChannelDelta = maxDelta;
    result.differingRatio = pixelCount > 0
        ? static_cast<float>(differing) / static_cast<float>(pixelCount)
        : 0.0f;
    result.passed = result.differingRatio <= maxDifferingRatio;
    UnloadImage(reference);
    return result;
}

bool SaveImageReference(Image current, const char* referencePath)
{
    if (current.data == nullptr || referencePath == nullptr) {
        return false;
    }
    return ExportImage(current, referencePath);
}

bool PerformanceGate::Load(const char* path)
{
    count_ = 0;
    if (path == nullptr) {
        return false;
    }
    FILE* file = std::fopen(path, "r");
    if (file == nullptr) {
        return false;
    }

    char line[128];
    while (count_ < entries_.size() && std::fgets(line, sizeof(line), file) != nullptr) {
        char scenario[kScenarioLength] = "";
        float average = 0.0f;
        float maximum = 0.0f;
        if (std::sscanf(line, "%31[^|]|%f|%f", scenario, &average, &maximum) != 3) {
            continue;
        }
        Entry& entry = entries_[count_];
        std::snprintf(entry.scenario, sizeof(entry.scenario), "%s", scenario);
        entry.typicalMs = average;
        entry.maximumMs = maximum;
        ++count_;
    }
    std::fclose(file);
    return count_ > 0;
}

bool PerformanceGate::Save(const char* path) const
{
    if (path == nullptr) {
        return false;
    }
    FILE* file = std::fopen(path, "w");
    if (file == nullptr) {
        return false;
    }
    for (std::size_t i = 0; i < count_; ++i) {
        std::fprintf(file, "%s|%.3f|%.3f\n",
                     entries_[i].scenario,
                     static_cast<double>(entries_[i].typicalMs),
                     static_cast<double>(entries_[i].maximumMs));
    }
    std::fclose(file);
    return true;
}

void PerformanceGate::Set(const char* scenario, float typicalMs, float maximumMs)
{
    if (scenario == nullptr || scenario[0] == '\0') {
        return;
    }
    for (std::size_t i = 0; i < count_; ++i) {
        if (SameScenario(entries_[i].scenario, scenario)) {
            entries_[i].typicalMs = typicalMs;
            entries_[i].maximumMs = maximumMs;
            return;
        }
    }
    if (count_ >= entries_.size()) {
        return;
    }
    Entry& entry = entries_[count_];
    std::snprintf(entry.scenario, sizeof(entry.scenario), "%s", scenario);
    entry.typicalMs = typicalMs;
    entry.maximumMs = maximumMs;
    ++count_;
}

const PerformanceGate::Entry* PerformanceGate::Find(const char* scenario) const
{
    for (std::size_t i = 0; i < count_; ++i) {
        if (SameScenario(entries_[i].scenario, scenario)) {
            return &entries_[i];
        }
    }
    return nullptr;
}

std::size_t PerformanceGate::Count() const
{
    return count_;
}

bool PerformanceGate::Evaluate(const char* scenario,
                               float typicalMs,
                               float maximumMs,
                               float budgetMs,
                               float regressionRatio,
                               float& outBaselineMs) const
{
    (void)maximumMs;
    outBaselineMs = -1.0f;
    if (typicalMs > budgetMs) {
        return false;
    }
    const Entry* baseline = Find(scenario);
    if (baseline == nullptr) {
        // First measured run: no comparison, but the budget still applies.
        return true;
    }
    outBaselineMs = baseline->typicalMs;
    const float allowed = baseline->typicalMs * (1.0f + math::Max(regressionRatio, 0.0f)) + 0.5f;
    return typicalMs <= allowed;
}
