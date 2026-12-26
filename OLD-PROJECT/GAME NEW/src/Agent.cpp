#include "Agent.hpp"

#include <cmath>

#include "MathSmoothing.hpp"

const char* SenseChannelName(SenseChannel channel)
{
    switch (channel) {
    case SenseChannel::Sight: return "Sight";
    case SenseChannel::Sound: return "Sound";
    case SenseChannel::Count: break;
    }
    return "Unknown";
}

Vector3 AgentTransform::Forward() const
{
    return {-std::sin(yaw), 0.0f, -std::cos(yaw)};
}

Vector3 AgentTransform::Right() const
{
    return {std::cos(yaw), 0.0f, -std::sin(yaw)};
}

void AgentMemory::Clear()
{
    entries_ = {};
    count_ = 0;
    evictions_ = 0;
    forgotten_ = 0;
}

void AgentMemory::SetConfig(const MemoryConfig& config)
{
    // Negative decay would grow confidence; an out-of-range threshold would
    // forget fresh observations. Both are clamped to the documented domain.
    config_.decayPerSecond = math::Max(0.0f, config.decayPerSecond);
    config_.forgetThreshold = math::Saturate(config.forgetThreshold);
}

const MemoryConfig& AgentMemory::Config() const
{
    return config_;
}

void AgentMemory::Advance(float deltaTime)
{
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) {
        return;
    }

    const float decay = config_.decayPerSecond * deltaTime;
    for (std::size_t i = 0; i < count_; ++i) {
        entries_[i].age += deltaTime;
        entries_[i].confidence = math::Max(0.0f, entries_[i].confidence - decay);
    }

    // Forget deterministically in storage order, compacting the array.
    std::size_t kept = 0;
    for (std::size_t i = 0; i < count_; ++i) {
        if (entries_[i].confidence <= config_.forgetThreshold) {
            ++forgotten_;
            continue;
        }
        if (kept != i) {
            entries_[kept] = entries_[i];
        }
        ++kept;
    }
    for (std::size_t i = kept; i < count_; ++i) {
        entries_[i] = MemoryEntry{};
    }
    count_ = kept;
}

bool AgentMemory::Observe(WorldObjectId id,
                          Vector3 position,
                          SenseChannel channel,
                          float confidence)
{
    if (id == kInvalidWorldObjectId || !(confidence > 0.0f) || !std::isfinite(confidence)) {
        return false;
    }
    confidence = math::Saturate(confidence);

    for (std::size_t i = 0; i < count_; ++i) {
        MemoryEntry& entry = entries_[i];
        if (entry.objectId != id) {
            continue;
        }
        entry.position = position;
        entry.channel = channel;
        entry.confidence = math::Max(entry.confidence, confidence);
        entry.age = 0.0f;
        ++entry.observations;
        return false;
    }

    MemoryEntry fresh;
    fresh.objectId = id;
    fresh.position = position;
    fresh.channel = channel;
    fresh.confidence = confidence;
    fresh.age = 0.0f;
    fresh.observations = 1;

    if (count_ < entries_.size()) {
        entries_[count_] = fresh;
        ++count_;
        return true;
    }

    // Full: documented eviction policy - weakest confidence, then oldest age,
    // then lowest object id.
    std::size_t victim = 0;
    for (std::size_t i = 1; i < count_; ++i) {
        const MemoryEntry& candidate = entries_[i];
        const MemoryEntry& current = entries_[victim];
        bool better = candidate.confidence < current.confidence;
        if (candidate.confidence == current.confidence) {
            if (candidate.age > current.age) {
                better = true;
            } else if (candidate.age == current.age && candidate.objectId < current.objectId) {
                better = true;
            }
        }
        if (better) {
            victim = i;
        }
    }
    entries_[victim] = fresh;
    ++evictions_;
    return true;
}

const MemoryEntry* AgentMemory::Find(WorldObjectId id) const
{
    for (std::size_t i = 0; i < count_; ++i) {
        if (entries_[i].objectId == id) {
            return &entries_[i];
        }
    }
    return nullptr;
}

std::size_t AgentMemory::Count() const
{
    return count_;
}

const MemoryEntry& AgentMemory::At(std::size_t index) const
{
    return entries_[index < count_ ? index : 0];
}

float AgentMemory::MeanConfidence() const
{
    if (count_ == 0) {
        return 0.0f;
    }
    float total = 0.0f;
    for (std::size_t i = 0; i < count_; ++i) {
        total += entries_[i].confidence;
    }
    return total / static_cast<float>(count_);
}

std::uint32_t AgentMemory::EvictionCount() const
{
    return evictions_;
}

std::uint32_t AgentMemory::ForgottenCount() const
{
    return forgotten_;
}

AgentId AgentRegistry::Add(Vector3 position,
                           float yaw,
                           const SensoryConfig& senses,
                           std::uint32_t team)
{
    if (count_ >= agents_.size()) {
        return kInvalidAgentId;
    }

    Agent& agent = agents_[count_];
    agent = Agent{};
    agent.id = nextId_++;
    agent.transform.position = position;
    agent.transform.yaw = yaw;
    agent.senses = senses;
    agent.team = team;
    ++count_;
    return agent.id;
}

Agent* AgentRegistry::Find(AgentId id)
{
    for (std::size_t i = 0; i < count_; ++i) {
        if (agents_[i].id == id) {
            return &agents_[i];
        }
    }
    return nullptr;
}

const Agent* AgentRegistry::Find(AgentId id) const
{
    for (std::size_t i = 0; i < count_; ++i) {
        if (agents_[i].id == id) {
            return &agents_[i];
        }
    }
    return nullptr;
}

bool AgentRegistry::Remove(AgentId id)
{
    for (std::size_t i = 0; i < count_; ++i) {
        if (agents_[i].id != id) {
            continue;
        }
        if (i + 1 != count_) {
            agents_[i] = agents_[count_ - 1];
        }
        agents_[count_ - 1] = Agent{};
        --count_;
        return true;
    }
    return false;
}

void AgentRegistry::Clear()
{
    agents_ = {};
    count_ = 0;
    // nextId_ is deliberately not reset: ids stay monotonic for the life of
    // the registry, so a stale id can never resolve to a different agent
    // (same contract as WorldRegistry::Clear).
}

std::size_t AgentRegistry::Count() const
{
    return count_;
}

Agent& AgentRegistry::At(std::size_t index)
{
    return agents_[index < count_ ? index : 0];
}

const Agent& AgentRegistry::At(std::size_t index) const
{
    return agents_[index < count_ ? index : 0];
}
