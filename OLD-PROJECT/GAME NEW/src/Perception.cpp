#include "Perception.hpp"

#include <cmath>

#include "CollisionWorld.hpp"
#include "MathSmoothing.hpp"
#include "raymath.h"

namespace {

Vector3 BoundsCenter(const BoundingBox& bounds)
{
    return {(bounds.min.x + bounds.max.x) * 0.5f,
            (bounds.min.y + bounds.max.y) * 0.5f,
            (bounds.min.z + bounds.max.z) * 0.5f};
}

Vector3 EyePosition(const Agent& agent)
{
    return {agent.transform.position.x,
            agent.transform.position.y + agent.senses.eyeHeight,
            agent.transform.position.z};
}

bool AlreadySensed(const PerceptionResult& result, WorldObjectId id)
{
    if (id == kInvalidWorldObjectId) {
        return false;
    }
    for (std::size_t i = 0; i < result.sensedCount; ++i) {
        if (result.sensed[i].objectId == id) {
            return true;
        }
    }
    return false;
}

void AppendSensed(PerceptionResult& result, const SensedObject& entry)
{
    if (result.sensedCount < result.sensed.size()) {
        result.sensed[result.sensedCount++] = entry;
        if (entry.channel == SenseChannel::Sight) {
            ++result.sightCount;
        } else {
            ++result.soundCount;
        }
    } else {
        ++result.droppedCount;
    }
}

} // namespace

void PerceiveAgent(const Agent& agent,
                   const WorldRegistry& world,
                   const CollisionWorld* occluders,
                   const SoundEvent* sounds,
                   std::size_t soundCount,
                   PerceptionResult& out)
{
    out = PerceptionResult{};

    const Vector3 eye = EyePosition(agent);
    const Vector3 forward = agent.transform.Forward();
    const float halfFov = agent.senses.fieldOfView * 0.5f;

    for (std::size_t i = 0; i < world.Count(); ++i) {
        const WorldObject& object = world.At(i);
        if (object.IsStored()) {
            continue;
        }

        const Vector3 center = BoundsCenter(object.WorldBounds());
        const Vector3 toObject = Vector3Subtract(center, eye);
        const float distance = Vector3Length(toObject);
        if (distance > agent.senses.sightRange) {
            ++out.rangeRejected;
            continue;
        }

        // Horizontal angle from forward; a degenerate projection (object
        // directly above/below the eye) counts as dead ahead.
        const Vector3 flat{toObject.x, 0.0f, toObject.z};
        float angle = 0.0f;
        const float flatLength = Vector3Length(flat);
        if (flatLength > math::kEpsilon) {
            const float cosine = Vector3DotProduct(Vector3Scale(flat, 1.0f / flatLength), forward);
            angle = std::acos(math::Clamp(cosine, -1.0f, 1.0f));
        }
        if (angle > halfFov) {
            ++out.fovRejected;
            continue;
        }

        if (occluders != nullptr
            && occluders->Raycast(eye, toObject, distance, 0.0f) < distance - kLineOfSightMargin) {
            ++out.occludedCount;
            if (out.occludedIdCount < out.occludedIds.size()) {
                out.occludedIds[out.occludedIdCount++] = object.id;
            }
            continue;
        }

        SensedObject entry;
        entry.objectId = object.id;
        entry.position = center;
        entry.distance = distance;
        entry.angle = angle;
        entry.channel = SenseChannel::Sight;
        entry.strength = 1.0f;
        AppendSensed(out, entry);
    }

    for (std::size_t i = 0; i < soundCount && sounds != nullptr; ++i) {
        const SoundEvent& sound = sounds[i];
        if (AlreadySensed(out, sound.sourceId)) {
            continue;
        }
        const float loudness = math::Saturate(sound.loudness);
        const float effectiveRadius = agent.senses.hearingRadius * loudness;
        if (effectiveRadius <= 0.0f) {
            continue;
        }
        const Vector3 toSound = Vector3Subtract(sound.position, eye);
        const float distance = Vector3Length(toSound);
        if (distance > effectiveRadius) {
            continue;
        }

        SensedObject entry;
        entry.objectId = sound.sourceId;
        entry.position = sound.position;
        entry.distance = distance;
        entry.angle = 0.0f;
        entry.channel = SenseChannel::Sound;
        entry.strength = loudness;
        AppendSensed(out, entry);
    }
}

float InteractionLoudness(InteractionType type)
{
    switch (type) {
    case InteractionType::Inspect: return 0.10f;
    case InteractionType::Approach: return 0.05f;
    case InteractionType::PickUp: return 0.30f;
    case InteractionType::Carry: return 0.10f;
    case InteractionType::Drop: return 0.35f;
    case InteractionType::Push: return 0.80f;
    case InteractionType::Use: return 0.50f;
    case InteractionType::Activate: return 0.70f;
    case InteractionType::Store: return 0.40f;
    case InteractionType::Retrieve: return 0.40f;
    case InteractionType::Transfer: return 0.20f;
    case InteractionType::Count: break;
    }
    return 0.0f;
}

std::size_t CollectInteractionSounds(const InteractionSystem& interactions,
                                     const WorldRegistry& world,
                                     std::size_t firstEventIndex,
                                     SoundEvent* outSounds,
                                     std::size_t capacity)
{
    if (outSounds == nullptr || capacity == 0) {
        return 0;
    }

    std::size_t written = 0;
    const std::size_t count = interactions.LogCount();
    for (std::size_t i = firstEventIndex; i < count && written < capacity; ++i) {
        const InteractionEvent& event = interactions.LogAt(i);
        if (!event.success) {
            continue;
        }
        const WorldObject* object = world.Find(event.target);
        if (object == nullptr) {
            continue;
        }
        const float loudness = InteractionLoudness(event.type);
        if (loudness <= 0.0f) {
            continue;
        }
        SoundEvent& sound = outSounds[written++];
        sound.sourceId = object->id;
        sound.position = BoundsCenter(object->WorldBounds());
        sound.loudness = loudness;
    }
    return written;
}

void StepAgentPerception(AgentRegistry& agents,
                         const WorldRegistry& world,
                         const CollisionWorld* occluders,
                         const SoundEvent* sounds,
                         std::size_t soundCount,
                         float deltaTime,
                         PerceptionStepOutput& out)
{
    out = PerceptionStepOutput{};
    out.agentCount = agents.Count();

    // Age and forget first, then refresh with this step's observations.
    for (std::size_t i = 0; i < agents.Count(); ++i) {
        agents.At(i).memory.Advance(deltaTime);
    }

    float confidenceSum = 0.0f;
    std::size_t entryCount = 0;

    for (std::size_t i = 0; i < agents.Count(); ++i) {
        Agent& agent = agents.At(i);
        PerceptionResult& result = out.results[i];
        PerceiveAgent(agent, world, occluders, sounds, soundCount, result);

        for (std::size_t s = 0; s < result.sensedCount; ++s) {
            const SensedObject& sensed = result.sensed[s];
            const float confidence = sensed.channel == SenseChannel::Sight
                ? 1.0f
                : sensed.strength;
            agent.memory.Observe(sensed.objectId, sensed.position, sensed.channel, confidence);
        }

        out.stats.sensed += result.sensedCount;
        out.stats.visible += result.sightCount;
        out.stats.heard += result.soundCount;
        out.stats.occluded += result.occludedCount;
        out.stats.rangeRejected += result.rangeRejected;
        out.stats.fovRejected += result.fovRejected;
        out.stats.dropped += result.droppedCount;
        out.stats.evictions += agent.memory.EvictionCount();
        out.stats.forgotten += agent.memory.ForgottenCount();

        for (std::size_t e = 0; e < agent.memory.Count(); ++e) {
            confidenceSum += agent.memory.At(e).confidence;
            ++entryCount;
        }
    }

    out.stats.memoryEntries = entryCount;
    out.stats.meanConfidence = entryCount > 0
        ? confidenceSum / static_cast<float>(entryCount)
        : 0.0f;
}
