#pragma once

#include <array>
#include <cstddef>

#include "raylib.h"

// ---------------------------------------------------------------------------
// Automation Support (ENGGINE Tools)
// ---------------------------------------------------------------------------
//
// Reusable unattended-validation helpers for the laboratory automation modes.
// They own no scene state: the front end captures a frame and a frame time,
// these helpers compare them against stored engineering references.
//
//   Visual validation      - framebuffer image against a reference PNG with a
//                            per-channel tolerance and a differing-pixel ratio.
//   Performance validation - per-scenario CPU frame time against a stored
//                            baseline plus an absolute budget.
//
// References are machine-specific engineering data (GPU driver, CPU). They are
// updated explicitly with --update-baseline, never silently.

// --- Visual validation ------------------------------------------------------

struct ImageComparison {
    bool referenceAvailable = false;
    bool passed = false;
    float differingRatio = 0.0f;
    int maxChannelDelta = 0;
    int width = 0;
    int height = 0;
};

// A pixel differs when any RGBA channel differs by more than
// `channelTolerance`. The comparison passes when the differing ratio is at
// most `maxDifferingRatio` (UI text such as the FPS counter changes slightly
// between runs).
ImageComparison CompareImageToReference(Image current,
                                        const char* referencePath,
                                        int channelTolerance = 12,
                                        float maxDifferingRatio = 0.005f);

// Writes the captured image as the new reference (PNG by extension).
bool SaveImageReference(Image current, const char* referencePath);

// --- Performance validation -------------------------------------------------

// Fixed-capacity table of per-scenario CPU frame times, stored as
// "scenario|typicalMs|maximumMs" text lines. The typical value is the median
// of the run's samples: robust against OS preemption spikes on a shared
// machine, unlike a mean.
class PerformanceGate {
public:
    static constexpr std::size_t kCapacity = 32;
    static constexpr std::size_t kScenarioLength = 32;

    struct Entry {
        char scenario[kScenarioLength] = "";
        float typicalMs = 0.0f;
        float maximumMs = 0.0f;
    };

    bool Load(const char* path);
    bool Save(const char* path) const;

    void Set(const char* scenario, float typicalMs, float maximumMs);
    const Entry* Find(const char* scenario) const;
    std::size_t Count() const;

    // Passes when the typical time is within the absolute budget and within
    // (baseline * (1 + regressionRatio) + 0.5 ms). A missing baseline passes
    // (first run establishes it) and reports baselineMs < 0.
    bool Evaluate(const char* scenario,
                  float typicalMs,
                  float maximumMs,
                  float budgetMs,
                  float regressionRatio,
                  float& outBaselineMs) const;

private:
    std::array<Entry, kCapacity> entries_{};
    std::size_t count_ = 0;
};
