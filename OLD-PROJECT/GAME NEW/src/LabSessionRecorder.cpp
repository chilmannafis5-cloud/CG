#include "LabSessionRecorder.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace {

constexpr char kMagic[8] = {'L', 'A', 'B', 'R', 'E', 'C', '0', '1'};
constexpr float kMaxDurationSeconds = 600.0f;

struct RecordingHeader {
    char magic[8]{};
    std::uint32_t poseCount = 0;
    float duration = 0.0f;
};

} // namespace

void LabSessionRecorder::StartRecording()
{
    poses_.clear();
    deltas_.clear();
    recording_ = true;
    playing_ = false;
    playbackIndex_ = 0;
    duration_ = 0.0f;
    SetStatus("Recording");
}

void LabSessionRecorder::StopRecording()
{
    if (!recording_) {
        return;
    }
    recording_ = false;
    std::snprintf(status_,
                  sizeof(status_),
                  "Recorded %d frames (%.2f s)",
                  static_cast<int>(poses_.size()),
                  duration_);
}

bool LabSessionRecorder::IsRecording() const
{
    return recording_;
}

void LabSessionRecorder::Record(const LabPose& pose, float delta)
{
    if (!recording_) {
        return;
    }
    if (duration_ >= kMaxDurationSeconds) {
        recording_ = false;
        SetStatus("Recording limit reached");
        return;
    }
    poses_.push_back(pose);
    deltas_.push_back(delta);
    duration_ += delta;
}

bool LabSessionRecorder::BeginPlayback()
{
    if (poses_.empty()) {
        SetStatus("Nothing recorded");
        return false;
    }
    recording_ = false;
    playing_ = true;
    playbackIndex_ = 0;
    SetStatus("Playing");
    return true;
}

void LabSessionRecorder::StopPlayback()
{
    playing_ = false;
    SetStatus("Playback stopped");
}

bool LabSessionRecorder::IsPlaying() const
{
    return playing_;
}

bool LabSessionRecorder::AdvancePlayback(LabPose& outPose, float& outDelta)
{
    if (!playing_) {
        return false;
    }
    if (playbackIndex_ >= poses_.size()) {
        playing_ = false;
        SetStatus("Playback complete");
        return false;
    }
    outPose = poses_[playbackIndex_];
    outDelta = deltas_[playbackIndex_];
    ++playbackIndex_;
    return true;
}

bool LabSessionRecorder::Save(const char* path) const
{
    if (poses_.empty()) {
        return false;
    }

    std::ofstream stream(path, std::ios::binary);
    if (!stream) {
        return false;
    }

    RecordingHeader header{};
    std::memcpy(header.magic, kMagic, sizeof(kMagic));
    header.poseCount = static_cast<std::uint32_t>(poses_.size());
    header.duration = duration_;
    stream.write(reinterpret_cast<const char*>(&header), sizeof(header));
    stream.write(reinterpret_cast<const char*>(poses_.data()),
                 static_cast<std::streamsize>(poses_.size() * sizeof(LabPose)));
    stream.write(reinterpret_cast<const char*>(deltas_.data()),
                 static_cast<std::streamsize>(deltas_.size() * sizeof(float)));
    return stream.good();
}

bool LabSessionRecorder::Load(const char* path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        SetStatus("Recording file not found");
        return false;
    }

    RecordingHeader header{};
    stream.read(reinterpret_cast<char*>(&header), sizeof(header));
    if (!stream || std::memcmp(header.magic, kMagic, sizeof(kMagic)) != 0) {
        SetStatus("Invalid recording file");
        return false;
    }
    if (header.poseCount == 0 || header.poseCount > 2000000) {
        SetStatus("Recording frame count out of range");
        return false;
    }

    std::vector<LabPose> poses(header.poseCount);
    std::vector<float> deltas(header.poseCount);
    stream.read(reinterpret_cast<char*>(poses.data()),
                static_cast<std::streamsize>(poses.size() * sizeof(LabPose)));
    stream.read(reinterpret_cast<char*>(deltas.data()),
                static_cast<std::streamsize>(deltas.size() * sizeof(float)));
    if (!stream) {
        SetStatus("Recording file is truncated");
        return false;
    }

    poses_ = std::move(poses);
    deltas_ = std::move(deltas);
    duration_ = header.duration;
    recording_ = false;
    playing_ = false;
    playbackIndex_ = 0;
    std::snprintf(status_,
                  sizeof(status_),
                  "Loaded %d frames (%.2f s)",
                  static_cast<int>(poses_.size()),
                  duration_);
    return true;
}

std::size_t LabSessionRecorder::FrameCount() const
{
    return poses_.size();
}

float LabSessionRecorder::DurationSeconds() const
{
    return duration_;
}

float LabSessionRecorder::PlaybackProgress() const
{
    return poses_.empty()
        ? 0.0f
        : static_cast<float>(playbackIndex_) / static_cast<float>(poses_.size());
}

const char* LabSessionRecorder::StatusMessage() const
{
    return status_;
}

void LabSessionRecorder::SetStatus(const char* message)
{
    std::snprintf(status_, sizeof(status_), "%s", message);
}
