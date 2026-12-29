#pragma once
// Headless forensic trace ledger, rank-gated countermeasures, and epistemic
// rumor network (pure C++17). Adapted from Ve-eng's forensics.hpp into
// Reverend Engine's simulation layer:
//   - Multi-channel traces (Physical, Scent, Metaphysical, Corpse, Tamper).
//   - No omnipotent eraser: active concealment is channel-specific, rank-gated,
//     and ALWAYS leaves a forensic Tamper scar.
//   - Epistemic RumorNetwork: no global omniscient hive mind; beliefs form from
//     local witness observation and spread hop-by-hop with confidence decay.
// Zero raylib, window, camera, or UI dependencies (BOUNDARY_AUDIT_HITS = 0).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/math.hpp"
#include "core/simhash.hpp"

namespace re {

constexpr uint32_t kPlayerActorId = 1u;

enum class TraceChannel : uint32_t {
    None         = 0u,
    Physical     = 1u << 0,
    Scent        = 1u << 1,
    Metaphysical = 1u << 2,
    Corpse       = 1u << 3,
    Tamper       = 1u << 4,
};

constexpr uint32_t operator|(TraceChannel a, TraceChannel b) {
    return static_cast<uint32_t>(a) | static_cast<uint32_t>(b);
}
constexpr uint32_t operator|(uint32_t a, TraceChannel b) {
    return a | static_cast<uint32_t>(b);
}

struct WorldTrace {
    uint32_t id = 0;
    uint32_t actorId = 0;
    D2 pos{};
    double createdDay = 0.0;
    float strength = 1.0f;
    float decayPerDay = 0.15f;
    int rank = 1;
    uint32_t channels = 0u;
    uint32_t pathTagId = 0u;
    bool suppressed = false;
};

struct TraceHit {
    uint32_t traceId = 0;
    uint32_t actorId = 0;
    D2 pos{};
    float signal = 0.0f;
    uint32_t matchedChannels = 0u;
    int rank = 1;
};

class TraceLedger {
public:
    explicit TraceLedger(size_t maxTraces = 1024u)
        : maxTraces_(std::max<size_t>(16u, maxTraces)) {}

    void clear() {
        traces_.clear();
        nextId_ = 1u;
    }

    uint32_t emit(uint32_t actorId, D2 pos, double currentDay, uint32_t channels,
                  int rank = 1, uint32_t pathTagId = 0u, float strength = 1.0f,
                  float decayPerDay = 0.15f) {
        if (traces_.size() >= maxTraces_) {
            // Evict weakest/oldest trace deterministically.
            auto worst = std::min_element(traces_.begin(), traces_.end(),
                                          [](const WorldTrace& a, const WorldTrace& b) {
                                              if (a.suppressed != b.suppressed) return a.suppressed;
                                              if (a.strength != b.strength) return a.strength < b.strength;
                                              return a.id < b.id;
                                          });
            if (worst != traces_.end()) traces_.erase(worst);
        }
        WorldTrace t;
        t.id = nextId_++;
        t.actorId = actorId;
        t.pos = pos;
        t.createdDay = currentDay;
        t.strength = clampf(strength, 0.05f, 5.0f);
        t.decayPerDay = std::max(0.005f, decayPerDay);
        t.rank = std::clamp(rank, 1, 5);
        t.channels = channels;
        t.pathTagId = pathTagId;
        t.suppressed = false;
        traces_.push_back(t);
        return t.id;
    }

    void decayAll(double dtDays) {
        if (dtDays <= 0.0) return;
        for (WorldTrace& t : traces_) {
            t.strength = std::max(0.0f, t.strength - static_cast<float>(dtDays) * t.decayPerDay);
        }
        traces_.erase(std::remove_if(traces_.begin(), traces_.end(),
                                     [](const WorldTrace& t) { return t.strength <= 0.01f; }),
                      traces_.end());
    }

    // Suppresses ONLY matching channels where trace.rank <= countermeasureRank,
    // and ALWAYS leaves a forensic Tamper scar at center (no omnipotent eraser).
    int applyCountermeasure(uint32_t actorId, D2 center, double radius, uint32_t targetChannels,
                            int countermeasureRank, double currentDay, uint32_t methodTag = 0u) {
        int suppressedCount = 0;
        const double rSq = radius * radius;
        const int cmRank = std::clamp(countermeasureRank, 1, 5);
        for (WorldTrace& t : traces_) {
            if (t.suppressed) continue;
            if ((t.channels & targetChannels) == 0u) continue;
            if (t.rank > cmRank) continue;
            const double dx = t.pos.x - center.x;
            const double dz = t.pos.z - center.z;
            if (dx * dx + dz * dz <= rSq) {
                t.channels &= ~targetChannels;
                if (t.channels == 0u) t.suppressed = true;
                ++suppressedCount;
            }
        }
        emit(actorId, center, currentDay, static_cast<uint32_t>(TraceChannel::Tamper),
             cmRank, methodTag, 0.75f, 0.12f);
        return suppressedCount;
    }

    std::vector<TraceHit> queryTracker(D2 origin, double range, uint32_t sensedChannels,
                                       int trackerRank, float minSignal = 0.05f) const {
        std::vector<TraceHit> hits;
        const double safeRange = std::max(0.5, range);
        for (const WorldTrace& t : traces_) {
            if (t.suppressed) continue;
            const uint32_t matched = t.channels & sensedChannels;
            if (matched == 0u) continue;
            const double dist = ddist(origin, t.pos);
            if (dist > safeRange) continue;
            const float distFactor = static_cast<float>(1.0 - dist / safeRange);
            const float rankFactor = (trackerRank >= t.rank) ? 1.0f : 0.45f;
            const float sig = t.strength * distFactor * rankFactor;
            if (sig >= minSignal) {
                hits.push_back({t.id, t.actorId, t.pos, sig, matched, t.rank});
            }
        }
        std::sort(hits.begin(), hits.end(), [](const TraceHit& a, const TraceHit& b) {
            if (a.signal != b.signal) return a.signal > b.signal;
            return a.traceId < b.traceId;
        });
        return hits;
    }

    size_t count() const { return traces_.size(); }
    const std::vector<WorldTrace>& traces() const { return traces_; }

    void hashInto(SimHasher& h) const {
        h.val(nextId_);
        h.val(static_cast<uint32_t>(traces_.size()));
        for (const WorldTrace& t : traces_) {
            h.val(t.id);
            h.val(t.actorId);
            h.val(t.pos.x);
            h.val(t.pos.z);
            h.val(t.strength);
            h.val(t.rank);
            h.val(t.channels);
            h.val(t.suppressed ? 1 : 0);
        }
    }

private:
    size_t maxTraces_ = 1024u;
    uint32_t nextId_ = 1u;
    std::vector<WorldTrace> traces_;
};

// --- Epistemic Rumor & Witness Belief Network -------------------------------

struct AgentBelief {
    uint32_t holderAgentId = 0;
    uint32_t subjectId = 0;
    uint32_t claimTag = 0;
    D2 location{};
    float confidence = 0.0f;
    double timestampDay = 0.0;
    uint32_t sourceAgentId = 0;
    uint32_t hops = 0;
};

class RumorNetwork {
public:
    void clear() { beliefs_.clear(); }

    void recordObservation(uint32_t observerId, uint32_t subjectId, uint32_t claimTag,
                           D2 location, float confidence, double currentDay) {
        upsertBelief({observerId, subjectId, claimTag, location,
                      clamp01(confidence), currentDay, observerId, 0u});
    }

    // Propagates beliefs speaker -> listener with hop attenuation (no hive mind).
    int shareBetween(uint32_t speakerId, uint32_t listenerId, double currentDay,
                     float trustFactor = 0.72f, uint32_t maxHops = 3u) {
        if (speakerId == listenerId) return 0;
        std::vector<AgentBelief> incoming;
        for (const AgentBelief& b : beliefs_) {
            if (b.holderAgentId != speakerId) continue;
            if (b.hops >= maxHops) continue;
            const float transferredConf = b.confidence * clamp01(trustFactor);
            if (transferredConf < 0.08f) continue;
            AgentBelief copy = b;
            copy.holderAgentId = listenerId;
            copy.confidence = transferredConf;
            copy.timestampDay = currentDay;
            copy.sourceAgentId = speakerId;
            copy.hops = b.hops + 1u;
            incoming.push_back(copy);
        }
        int shared = 0;
        for (const AgentBelief& nb : incoming) {
            if (upsertBelief(nb)) ++shared;
        }
        return shared;
    }

    void decayBeliefs(double dtDays, float decayPerDay = 0.08f) {
        if (dtDays <= 0.0) return;
        for (AgentBelief& b : beliefs_) {
            b.confidence = std::max(0.0f, b.confidence - static_cast<float>(dtDays) * decayPerDay);
        }
        beliefs_.erase(std::remove_if(beliefs_.begin(), beliefs_.end(),
                                      [](const AgentBelief& b) { return b.confidence < 0.05f; }),
                       beliefs_.end());
    }

    bool strongestBelief(uint32_t holderAgentId, uint32_t subjectId, AgentBelief& out) const {
        bool found = false;
        for (const AgentBelief& b : beliefs_) {
            if (b.holderAgentId != holderAgentId || b.subjectId != subjectId) continue;
            if (!found || b.confidence > out.confidence) {
                out = b;
                found = true;
            }
        }
        return found;
    }

    size_t beliefCount() const { return beliefs_.size(); }
    const std::vector<AgentBelief>& beliefs() const { return beliefs_; }

    void hashInto(SimHasher& h) const {
        h.val(static_cast<uint32_t>(beliefs_.size()));
        for (const AgentBelief& b : beliefs_) {
            h.val(b.holderAgentId);
            h.val(b.subjectId);
            h.val(b.claimTag);
            h.val(b.location.x);
            h.val(b.location.z);
            h.val(b.confidence);
            h.val(b.hops);
        }
    }

private:
    bool upsertBelief(const AgentBelief& incoming) {
        for (AgentBelief& b : beliefs_) {
            if (b.holderAgentId == incoming.holderAgentId &&
                b.subjectId == incoming.subjectId &&
                b.claimTag == incoming.claimTag) {
                if (incoming.confidence > b.confidence + 1e-4f ||
                    incoming.timestampDay > b.timestampDay + 1e-4) {
                    b = incoming;
                    return true;
                }
                return false;
            }
        }
        beliefs_.push_back(incoming);
        return true;
    }

    std::vector<AgentBelief> beliefs_;
};

// --- Evidence-Based Investigator Summary ------------------------------------

struct InvestigatorReport {
    bool dispatched = false;
    int investigatorRank = 2;
    uint32_t suspectedActorId = 0;
    D2 lastTrackedPos{};
    int traceHits = 0;
    int tamperHits = 0;
    float suspicion = 0.0f;
};

}  // namespace re
