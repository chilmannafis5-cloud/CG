#include "FrameProfiler.hpp"

#include "raylib.h"

#include "MathSmoothing.hpp"

const char* ProfileSectionName(ProfileSection section)
{
    switch (section) {
    case ProfileSection::Update:
        return "Update";
    case ProfileSection::Presentation:
        return "Presentation";
    case ProfileSection::Scene3D:
        return "Scene 3D";
    case ProfileSection::Ui:
        return "UI";
    case ProfileSection::Count:
        break;
    }
    return "Unknown";
}

void FrameProfiler::BeginFrame()
{
    current_ = FrameProfile{};
}

void FrameProfiler::AddSection(ProfileSection section, double milliseconds)
{
    const std::size_t index = static_cast<std::size_t>(section);
    if (index < current_.sectionMilliseconds.size()) {
        current_.sectionMilliseconds[index] += static_cast<float>(milliseconds);
    }
}

void FrameProfiler::SetMeshBuildMilliseconds(float milliseconds)
{
    current_.meshBuildMilliseconds = milliseconds;
}

void FrameProfiler::EndFrame()
{
    current_.frameMilliseconds = GetFrameTime() * 1000.0f;
    current_.fps = static_cast<float>(GetFPS());

    if (!hasSample_) {
        smoothed_ = current_;
        hasSample_ = true;
        return;
    }

    constexpr float response = 0.12f;
    smoothed_.frameMilliseconds = math::Lerp(smoothed_.frameMilliseconds, current_.frameMilliseconds, response);
    smoothed_.fps = math::Lerp(smoothed_.fps, current_.fps, response);
    smoothed_.meshBuildMilliseconds = current_.meshBuildMilliseconds;
    smoothed_.drawCalls = current_.drawCalls;
    for (std::size_t i = 0; i < smoothed_.sectionMilliseconds.size(); ++i) {
        smoothed_.sectionMilliseconds[i] =
            math::Lerp(smoothed_.sectionMilliseconds[i], current_.sectionMilliseconds[i], response);
    }
}

const FrameProfile& FrameProfiler::Profile() const
{
    return smoothed_;
}

ScopedProfileTimer::ScopedProfileTimer(FrameProfiler& profiler, ProfileSection section)
    : profiler_(profiler),
      section_(section),
      start_(std::chrono::steady_clock::now())
{
}

ScopedProfileTimer::~ScopedProfileTimer()
{
    const auto end = std::chrono::steady_clock::now();
    const double milliseconds =
        std::chrono::duration<double, std::milli>(end - start_).count();
    profiler_.AddSection(section_, milliseconds);
}
