#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

// Lightweight frame profiler for engineering tools. It tracks a fixed set of
// CPU sections plus frame/FPS data and smooths them for stable readouts.
enum class ProfileSection : std::uint8_t {
    Update = 0,
    Presentation,
    Scene3D,
    Ui,
    Count
};

inline constexpr std::size_t kProfileSectionCount = static_cast<std::size_t>(ProfileSection::Count);

const char* ProfileSectionName(ProfileSection section);

struct FrameProfile {
    float frameMilliseconds = 0.0f;
    float fps = 0.0f;
    std::array<float, kProfileSectionCount> sectionMilliseconds{};
    float meshBuildMilliseconds = 0.0f;
    int drawCalls = -1; // -1 means not exposed by the current backend
};

class FrameProfiler {
public:
    void BeginFrame();
    void AddSection(ProfileSection section, double milliseconds);
    void SetMeshBuildMilliseconds(float milliseconds);
    void EndFrame();

    const FrameProfile& Profile() const;

private:
    FrameProfile current_{};
    FrameProfile smoothed_{};
    bool hasSample_ = false;
};

// Measures one scope and reports it to the profiler on destruction.
class ScopedProfileTimer {
public:
    ScopedProfileTimer(FrameProfiler& profiler, ProfileSection section);
    ~ScopedProfileTimer();

    ScopedProfileTimer(const ScopedProfileTimer&) = delete;
    ScopedProfileTimer& operator=(const ScopedProfileTimer&) = delete;

private:
    FrameProfiler& profiler_;
    ProfileSection section_;
    std::chrono::steady_clock::time_point start_;
};
