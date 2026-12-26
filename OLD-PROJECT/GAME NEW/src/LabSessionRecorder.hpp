#pragma once

#include <cstddef>
#include <vector>

#include "CharacterLabPreview.hpp"

// Records synthesized laboratory poses and replays them frame-by-frame for
// regression comparison. Recordings are presentation inputs, not gameplay
// state, and can be saved for later inspection.
class LabSessionRecorder {
public:
    void StartRecording();
    void StopRecording();
    bool IsRecording() const;

    void Record(const LabPose& pose, float delta);

    bool BeginPlayback();
    void StopPlayback();
    bool IsPlaying() const;

    // Advances one recorded frame. Returns false when playback has finished.
    bool AdvancePlayback(LabPose& outPose, float& outDelta);

    bool Save(const char* path) const;
    bool Load(const char* path);

    std::size_t FrameCount() const;
    float DurationSeconds() const;
    float PlaybackProgress() const;
    const char* StatusMessage() const;

private:
    void SetStatus(const char* message);

    std::vector<LabPose> poses_;
    std::vector<float> deltas_;
    bool recording_ = false;
    bool playing_ = false;
    std::size_t playbackIndex_ = 0;
    float duration_ = 0.0f;
    char status_[128] = "Idle";
};
