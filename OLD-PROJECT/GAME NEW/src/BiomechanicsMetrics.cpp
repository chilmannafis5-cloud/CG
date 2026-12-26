#include "BiomechanicsMetrics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

#include "CharacterBuilder.hpp"
#include "MathSmoothing.hpp"
#include "RotationMath.hpp"
#include "raymath.h"

namespace {

constexpr float kRadiansToDegrees = 57.29577951308232f;

Quaternion JointRotation(const Matrix& m)
{
    return QuaternionFromMatrix(m);
}

Vector3 JointOrigin(const Matrix& m)
{
    return {m.m12, m.m13, m.m14};
}

float HorizontalDistance(Vector3 a, Vector3 b)
{
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

// Chain used for trunk metrics, in hierarchy order.
constexpr PartId kTrunkChain[5] = {
    PartId::Pelvis, PartId::Spine, PartId::Chest, PartId::Neck, PartId::Head};

} // namespace

const MetricDescriptor& MetricDescriptorFor(MetricId id)
{
    static const MetricDescriptor descriptors[kMetricCount] = {
        {"Pelvis Pitch",
         "Detect forward/back pelvis collapse or oscillation.",
         "|x| of the pelvis world orientation expressed in Character Space as "
         "Euler XYZ, in degrees.",
         "Character Space", "deg", 6.0f, 10.0f, 18.0f},

        {"Pelvis Yaw",
         "Detect pelvis over-rotation relative to the facing direction.",
         "|y| of the pelvis world orientation expressed in Character Space as "
         "Euler XYZ, in degrees.",
         "Character Space", "deg", 18.0f, 30.0f, 45.0f},

        {"Pelvis Roll",
         "Detect lateral pelvis tilt / hip drop instability.",
         "|z| of the pelvis world orientation expressed in Character Space as "
         "Euler XYZ, in degrees.",
         "Character Space", "deg", 6.0f, 10.0f, 18.0f},

        {"Max Trunk Joint Angle",
         "Detect shear between adjacent trunk segments (the disconnected-body "
         "signature).",
         "max over the pairs pelvis-spine, spine-chest, chest-neck, neck-head "
         "of 2*acos(|w|) of q_relative = inverse(q_parent) * q_child, in "
         "degrees.",
         "Local Joint Space", "deg", 25.0f, 35.0f, 50.0f},

        {"Max Joint Angular Speed",
         "Detect snappy or jittery joints.",
         "max over all joints of angle(inverse(q_prev) * q_now) / dt, in "
         "degrees per second. Calibrated: sprint cadence legitimately reaches "
         "about 1000 deg/s at the hip.",
         "Local Joint Space", "deg/s", 360.0f, 720.0f, 1440.0f},

        {"Max Frame Transform Delta",
         "Detect single-frame translation discontinuities at posed joints (a "
         "snap, not smooth motion). The root is excluded: its translation is "
         "locomotion/root motion, validated separately by Root Vertical "
         "Error. Thresholds are calibrated: rhythmic pelvis bob at sprint "
         "cadence has a small second difference, while a step input shows its "
         "full magnitude.",
         "max over non-root joints of |delta_now - delta_prev| where delta is "
         "the per-frame change of the joint's local translation.",
         "Local Joint Space", "m", 0.004f, 0.010f, 0.030f},

        {"Max Bone Length Error",
         "Detect unintended stretching or shrinking between joints.",
         "max over joints with a parent of |posed - rest| / rest * 100 where "
         "posed = |worldChild.origin - worldParent.origin| and rest is the "
         "layout offset length. The root-pelvis pair is excluded because the "
         "pelvis translation is an intentional animated weight shift; every "
         "other joint offset is rigid.",
         "World Space (length), compared against Model Space rest",
         "%", 0.1f, 0.5f, 2.0f},

        {"COM Lateral Offset",
         "Detect center of mass leaving the support base horizontally.",
         "horizontal distance sqrt(dx^2 + dz^2) between the skeleton centroid "
         "and the root joint origin.",
         "World Space", "m", 0.10f, 0.22f, 0.35f},

        {"COM Acceleration",
         "Detect impulsive center-of-mass motion and jitter.",
         "|d/dt (d COM / dt)| from finite differences of the skeleton "
         "centroid over consecutive frames, then exponentially smoothed "
         "(rate 12/s) to suppress 1-frame discretization noise. COM is the "
         "unweighted mean of all joint origins in World Space. Calibrated: "
         "normal sprint and landing peaks are 60-70 m/s^2; pathological "
         "spikes from transform discontinuities were 300+.",
         "World Space", "m/s^2", 8.0f, 60.0f, 120.0f},

        {"Foot Slip Speed",
         "Detect a stance foot sliding or snapping.",
         "max horizontal speed of a grounded foot whose support share is "
         "above 0.55, from finite differences of the boot joint origin.",
         "World Space", "m/s", 1.2f, 2.5f, 5.0f},
        {"Foot Penetration",
         "Detect the foot going below the ground plane. Conservative: the boot "
         "joint origin is above the sole, so a positive value proves at least "
         "that depth of penetration.",
         "max(0, -min(bootLeft.y, bootRight.y)) with ground at y = 0.",
         "World Space", "m", 0.0f, 0.02f, 0.06f},

        {"Symmetry Error",
         "Detect asymmetric posing in stance. Only evaluated while grounded at "
         "low speed: alternating gait is not a mirrored movement, and neither "
         "is an active combat action.",
         "mean of |left - right| flexion (X) in degrees for hip, knee and "
         "shoulder pairs; reported as 0 outside stance.",
         "Local Joint Space", "deg", 8.0f, 20.0f, 40.0f},

        {"Root Vertical Error",
         "Detect mismatch between the root transform and the reported "
         "vertical velocity.",
         "|(rootY_now - rootY_prev)/dt - snapshot.velocity.y|.",
         "World Space", "m/s", 0.25f, 0.75f, 2.0f},

        {"Weapon Tip Speed",
         "Detect slow or explosive weapon arcs.",
         "|d tip / dt| of the practice weapon tip from consecutive frames.",
         "World Space", "m/s", 6.0f, 12.0f, 24.0f},

        {"Impact Impulse",
         "Measure the impulse delivered into the presentation stack by a "
         "weapon hit.",
         "impact magnitude passed to CombatPresentationInput when the weapon "
         "segment intersects the training dummy.",
         "World Space (event scalar)", "1", 0.8f, 1.2f, 2.0f},

        {"Impact Response Angle",
         "Detect whether an impact is absorbed with a plausible posture "
         "response.",
         "max trunk joint angle in degrees within 250 ms after an impact "
         "event.",
         "Local Joint Space", "deg", 15.0f, 30.0f, 45.0f},
    };
    static const MetricDescriptor fallback{"Unknown", "", "", "", "", 0.0f, 0.0f, 0.0f};
    const std::size_t index = static_cast<std::size_t>(id);
    return index < kMetricCount ? descriptors[index] : fallback;
}

const char* MetricName(MetricId id) { return MetricDescriptorFor(id).name; }
const char* MetricFrame(MetricId id) { return MetricDescriptorFor(id).frame; }
const char* MetricUnits(MetricId id) { return MetricDescriptorFor(id).units; }

const char* MetricStatusName(MetricStatus status)
{
    switch (status) {
    case MetricStatus::Ok: return "ok";
    case MetricStatus::Warning: return "WARN";
    case MetricStatus::Failure: return "FAIL";
    case MetricStatus::Unavailable: break;
    }
    return "n/a";
}

MetricStatus ClassifyMetric(MetricId id, float value)
{
    const MetricDescriptor& descriptor = MetricDescriptorFor(id);
    if (value > descriptor.failure) {
        return MetricStatus::Failure;
    }
    if (value > descriptor.warning) {
        return MetricStatus::Warning;
    }
    return MetricStatus::Ok;
}

void MetricHistory::Push(float value)
{
    values[head] = value;
    head = (head + 1) % kCapacity;
    if (count < kCapacity) {
        ++count;
    }
}

void MetricHistory::Clear()
{
    values.fill(0.0f);
    count = 0;
    head = 0;
}

float MetricHistory::At(std::size_t age) const
{
    if (age >= count) {
        return 0.0f;
    }
    const std::size_t index = (head + kCapacity - 1 - age) % kCapacity;
    return values[index];
}

float MetricHistory::Maximum() const
{
    float maximum = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
        maximum = std::max(maximum, At(i));
    }
    return maximum;
}

float MetricHistory::Average() const
{
    if (count == 0) {
        return 0.0f;
    }
    float total = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
        total += At(i);
    }
    return total / static_cast<float>(count);
}

void BiomechanicsMetricsSampler::Reset()
{
    for (MetricHistory& history : histories_) {
        history.Clear();
    }
    values_.fill(0.0f);
    statuses_.fill(MetricStatus::Unavailable);
    previousLocal_.fill(Quaternion{});
    previousLocalTranslation_.fill(Vector3{});
    previousLocalDelta_.fill(Vector3{});
    previousCom_ = {};
    previousComVelocity_ = {};
    smoothedComAcceleration_ = 0.0f;
    previousRoot_ = {};
    previousFootLeft_ = {};
    previousFootRight_ = {};
    hasPrevious_ = false;
    deltaTime_ = 0.0f;
    sampleCount_ = 0;
    trunkJointAngles_.fill(0.0f);
}

void BiomechanicsMetricsSampler::PushSample(MetricId id, float value)
{
    const std::size_t index = static_cast<std::size_t>(id);
    values_[index] = value;
    statuses_[index] = ClassifyMetric(id, value);
    histories_[index].Push(value);
}

void BiomechanicsMetricsSampler::BeginFrame(const CharacterDebugFrame& frame,
                                            const PlayerRenderSnapshot& snapshot,
                                            float deltaTime,
                                            const CombatMetricInput& combat)
{
    const float dt = math::Clamp(deltaTime, 0.0001f, 0.05f);
    deltaTime_ = dt;
    ++sampleCount_;

    if (frame.animation.time > 55.20f && frame.animation.time < 55.36f) {
        const AttackPhaseWeights& ap = frame.animation.attackPhases;
        const Vector3 shoulder = math::EulerXYZFromQuat(JointRotation(
            frame.joints[static_cast<std::size_t>(PartId::ShoulderRight)].local));
        std::printf("TRACE t %.3f Sx %.3f | O %.2f S %.2f X %.2f N %.2f RT %.2f\n",
                    static_cast<double>(frame.animation.time),
                    static_cast<double>(shoulder.x),
                    static_cast<double>(ap.opening),
                    static_cast<double>(ap.signal),
                    static_cast<double>(ap.active),
                    static_cast<double>(ap.endPose),
                    static_cast<double>(ap.recovery));
    }

    const std::size_t rootIndex = static_cast<std::size_t>(PartId::Root);
    const Matrix& rootWorld = frame.joints[rootIndex].world;
    const Quaternion rootRotation = JointRotation(rootWorld);
    const Vector3 rootOrigin = JointOrigin(rootWorld);

    // --- Pelvis orientation, Character Space -------------------------------
    {
        const Quaternion pelvisWorld =
            JointRotation(frame.joints[static_cast<std::size_t>(PartId::Pelvis)].world);
        const Vector3 pelvisEuler =
            math::EulerXYZFromQuat(math::QuatRelative(rootRotation, pelvisWorld));
        PushSample(MetricId::PelvisPitch, std::fabs(pelvisEuler.x) * kRadiansToDegrees);
        PushSample(MetricId::PelvisYaw, std::fabs(pelvisEuler.y) * kRadiansToDegrees);
        PushSample(MetricId::PelvisRoll, std::fabs(pelvisEuler.z) * kRadiansToDegrees);
    }

    // --- Trunk relative angles, Local Joint Space --------------------------
    float maxTrunkAngle = 0.0f;
    for (std::size_t i = 1; i < 5; ++i) {
        const Quaternion parent = JointRotation(frame.joints[static_cast<std::size_t>(kTrunkChain[i - 1])].world);
        const Quaternion child = JointRotation(frame.joints[static_cast<std::size_t>(kTrunkChain[i])].world);
        const float degrees = math::QuatAngle(math::QuatRelative(parent, child)) * kRadiansToDegrees;
        trunkJointAngles_[i - 1] = degrees;
        maxTrunkAngle = std::max(maxTrunkAngle, degrees);
    }
    PushSample(MetricId::MaxTrunkJointAngle, maxTrunkAngle);

    // --- Per-joint deltas, Local Joint Space -------------------------------
    float maxAngularSpeed = 0.0f;
    float maxTransformDelta = 0.0f;
    float maxBoneLengthError = 0.0f;
    Vector3 centroid{};
    for (std::size_t i = 0; i < frame.jointCount; ++i) {
        const CharacterDebugJoint& joint = frame.joints[i];
        const Quaternion local = JointRotation(joint.local);
        centroid = Vector3Add(centroid, JointOrigin(joint.world));

        const Vector3 translation{joint.local.m12, joint.local.m13, joint.local.m14};
        const Vector3 translationDelta = Vector3Subtract(translation, previousLocalTranslation_[i]);
        if (hasPrevious_ && i != rootIndex) {
            const float angle = math::QuatAngle(
                QuaternionMultiply(QuaternionInvert(previousLocal_[i]), local));
            const float angularSpeed = angle * kRadiansToDegrees / dt;
            if (angularSpeed > 1400.0f) {                const Vector3 previousEuler = math::EulerXYZFromQuat(previousLocal_[i]);
                const Vector3 currentEuler = math::EulerXYZFromQuat(local);
                const auto& w = frame.animation.combatIntentWeights;
                const AttackPhaseWeights& ap = frame.animation.attackPhases;
                std::printf("SPIKE t %.2f joint %d (%s) %.1f deg/s prev %.2f %.2f %.2f now %.2f %.2f %.2f | R %.2f G %.2f A %.2f E %.2f S %.2f P %.2f | O %.2f S %.2f X %.2f N %.2f RT %.2f\n",
                            static_cast<double>(frame.animation.time),
                            static_cast<int>(i),
                            PartIdName(static_cast<PartId>(i)),
                            static_cast<double>(angularSpeed),
                            static_cast<double>(previousEuler.x),
                            static_cast<double>(previousEuler.y),
                            static_cast<double>(previousEuler.z),
                            static_cast<double>(currentEuler.x),
                            static_cast<double>(currentEuler.y),
                            static_cast<double>(currentEuler.z),
                            static_cast<double>(w[0]),
                            static_cast<double>(w[1]),
                            static_cast<double>(w[2]),
                            static_cast<double>(w[3]),
                            static_cast<double>(w[5]),
                            static_cast<double>(w[6]),
                            static_cast<double>(ap.opening),
                            static_cast<double>(ap.signal),
                            static_cast<double>(ap.active),
                            static_cast<double>(ap.endPose),
                            static_cast<double>(ap.recovery));
            }
            maxAngularSpeed = std::max(maxAngularSpeed, angle * kRadiansToDegrees / dt);
            const float transformDelta = Vector3Distance(translationDelta, previousLocalDelta_[i]);
            if (transformDelta > 0.02f) {
                std::printf("SNAP t %.2f joint %d (%s) %.4f m translation %.3f %.3f %.3f\n",
                            static_cast<double>(frame.animation.time),
                            static_cast<int>(i),
                            PartIdName(static_cast<PartId>(i)),
                            static_cast<double>(transformDelta),
                            static_cast<double>(translation.x),
                            static_cast<double>(translation.y),
                            static_cast<double>(translation.z));
            }
            maxTransformDelta = std::max(maxTransformDelta, transformDelta);
        }
        previousLocal_[i] = local;
        previousLocalTranslation_[i] = translation;
        previousLocalDelta_[i] = translationDelta;

        if (joint.parent >= 0 && joint.restLength > math::kEpsilon
            && i != static_cast<std::size_t>(PartId::Pelvis)) {
            const float posed = Vector3Distance(
                JointOrigin(joint.world),
                JointOrigin(frame.joints[static_cast<std::size_t>(joint.parent)].world));
            const float error = std::fabs(posed - joint.restLength) / joint.restLength * 100.0f;
            maxBoneLengthError = std::max(maxBoneLengthError, error);
        }
    }
    PushSample(MetricId::MaxJointAngularSpeed, maxAngularSpeed);
    PushSample(MetricId::MaxFrameTransformDelta, maxTransformDelta);
    PushSample(MetricId::MaxBoneLengthError, maxBoneLengthError);

    // --- Center of mass, World Space --------------------------------------
    // Skeleton centroid: deterministic and independent of the presentation
    // proxy, so it reflects the posed body rather than the mechanics input.
    if (frame.jointCount > 0) {
        centroid = Vector3Scale(centroid, 1.0f / static_cast<float>(frame.jointCount));
    }
    PushSample(MetricId::ComLateralOffset, HorizontalDistance(centroid, rootOrigin));
    {
        Vector3 comVelocity{};
        if (hasPrevious_) {
            comVelocity = Vector3Scale(Vector3Subtract(centroid, previousCom_), 1.0f / dt);
            const Vector3 acceleration = Vector3Scale(
                Vector3Subtract(comVelocity, previousComVelocity_), 1.0f / dt);
            smoothedComAcceleration_ = math::ExponentialDecay(
                smoothedComAcceleration_, Vector3Length(acceleration), 12.0f, dt);
            PushSample(MetricId::ComAcceleration, smoothedComAcceleration_);
        } else {
            smoothedComAcceleration_ = 0.0f;
            PushSample(MetricId::ComAcceleration, 0.0f);
        }
        previousComVelocity_ = comVelocity;
        previousCom_ = centroid;
    }

    // --- Feet, World Space ------------------------------------------------
    {
        const float supportLeft = frame.mechanics.supportLeft;
        const float supportRight = frame.mechanics.supportRight;
        float slip = 0.0f;
        if (snapshot.grounded && hasPrevious_) {
            if (supportLeft > 0.55f) {
                slip = std::max(slip, HorizontalDistance(frame.leftFoot, previousFootLeft_) / dt);
            }
            if (supportRight > 0.55f) {
                slip = std::max(slip, HorizontalDistance(frame.rightFoot, previousFootRight_) / dt);
            }
        }
        PushSample(MetricId::FootSlipSpeed, slip);
        PushSample(MetricId::FootPenetration,
                   std::max(0.0f, -std::min(frame.leftFoot.y, frame.rightFoot.y)));
        previousFootLeft_ = frame.leftFoot;
        previousFootRight_ = frame.rightFoot;
    }

    // --- Symmetry, Local Joint Space --------------------------------------
    // Only stance poses are mirrored movements; alternating gait (or airborne
    // tuck) is intentionally asymmetric, and so is an active combat action -
    // a strike, guard, evade or stagger is asymmetric by design. Ready-stance
    // breathing still counts as stance.
    float combatActivity = 0.0f;
    for (std::size_t i = 1; i < frame.animation.combatIntentWeights.size(); ++i) {
        combatActivity += frame.animation.combatIntentWeights[i];
    }
    if (snapshot.grounded && snapshot.speedNormalized < 0.2f && combatActivity < 0.35f) {
        auto flex = [&frame](PartId id) {
            return math::EulerXYZFromQuat(JointRotation(
                frame.joints[static_cast<std::size_t>(id)].local)).x * kRadiansToDegrees;
        };
        const float hip = std::fabs(flex(PartId::HipLeft) - flex(PartId::HipRight));
        const float knee = std::fabs(flex(PartId::KneeLeft) - flex(PartId::KneeRight));
        const float shoulder = std::fabs(flex(PartId::ShoulderLeft) - flex(PartId::ShoulderRight));
        PushSample(MetricId::SymmetryError, (hip + knee + shoulder) / 3.0f);
    } else {
        PushSample(MetricId::SymmetryError, 0.0f);
    }

    // --- Root motion consistency, World Space -----------------------------
    {
        if (hasPrevious_) {
            const float measuredVerticalSpeed = (rootOrigin.y - previousRoot_.y) / dt;
            PushSample(MetricId::RootVerticalError,
                       std::fabs(measuredVerticalSpeed - snapshot.velocity.y));
        } else {
            PushSample(MetricId::RootVerticalError, 0.0f);
        }
        previousRoot_ = rootOrigin;
    }

    // --- Combat sandbox diagnostics ---------------------------------------
    PushSample(MetricId::WeaponTipSpeed, combat.weaponTipSpeed);
    PushSample(MetricId::ImpactImpulse, combat.impactImpulse);
    PushSample(MetricId::ImpactResponseAngle, combat.impactResponseAngle);

    hasPrevious_ = true;
}

float BiomechanicsMetricsSampler::Value(MetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    return index < kMetricCount ? values_[index] : 0.0f;
}

MetricStatus BiomechanicsMetricsSampler::Status(MetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    return index < kMetricCount ? statuses_[index] : MetricStatus::Unavailable;
}

const MetricHistory& BiomechanicsMetricsSampler::History(MetricId id) const
{
    return histories_[static_cast<std::size_t>(id)];
}

int BiomechanicsMetricsSampler::WarningCount() const
{
    int count = 0;
    for (MetricStatus status : statuses_) {
        if (status == MetricStatus::Warning) {
            ++count;
        }
    }
    return count;
}

int BiomechanicsMetricsSampler::FailureCount() const
{
    int count = 0;
    for (MetricStatus status : statuses_) {
        if (status == MetricStatus::Failure) {
            ++count;
        }
    }
    return count;
}

bool BiomechanicsMetricsSampler::SaveBaseline(const char* path, const char* scenario) const
{
    if (path == nullptr || scenario == nullptr || scenario[0] == '\0') {
        return false;
    }

    // Keep other scenarios, replace this one.
    std::string kept;
    {
        std::ifstream input(path);
        std::string line;
        while (std::getline(input, line)) {
            if (line.empty() || line.compare(0, std::string(scenario).size() + 1, std::string(scenario) + "|") == 0) {
                continue;
            }
            kept += line;
            kept += '\n';
        }
    }

    std::ofstream output(path, std::ios::trunc);
    if (!output) {
        return false;
    }
    output << kept;
    for (std::size_t i = 0; i < kMetricCount; ++i) {
        output << scenario << '|' << i << '|' << values_[i] << '\n';
    }
    return static_cast<bool>(output);
}

bool BiomechanicsMetricsSampler::LoadBaseline(const char* path, const char* scenario)
{
    baseline_.fill(0.0f);
    baselinePresent_.fill(false);
    baselineActive_ = false;
    baselineScenario_[0] = '\0';
    if (path == nullptr || scenario == nullptr) {
        return false;
    }

    std::ifstream input(path);
    if (!input) {
        return false;
    }

    const std::string prefix = std::string(scenario) + "|";
    std::string line;
    bool found = false;
    while (std::getline(input, line)) {
        if (line.compare(0, prefix.size(), prefix) != 0) {
            continue;
        }
        const std::size_t first = line.find('|');
        const std::size_t second = line.find('|', first + 1);
        if (second == std::string::npos) {
            continue;
        }
        const int index = std::atoi(line.substr(first + 1, second - first - 1).c_str());
        const float value = static_cast<float>(std::atof(line.substr(second + 1).c_str()));
        if (index >= 0 && static_cast<std::size_t>(index) < kMetricCount) {
            baseline_[static_cast<std::size_t>(index)] = value;
            baselinePresent_[static_cast<std::size_t>(index)] = true;
            found = true;
        }
    }

    if (found) {
        baselineActive_ = true;
        std::snprintf(baselineScenario_, sizeof(baselineScenario_), "%s", scenario);
    }
    return found;
}

float BiomechanicsMetricsSampler::BaselineValue(MetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    if (!baselineActive_ || !baselinePresent_[index]) {
        return 0.0f;
    }
    return baseline_[index];
}

float BiomechanicsMetricsSampler::BaselineDelta(MetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    if (!baselineActive_ || !baselinePresent_[index]) {
        return 0.0f;
    }
    return Value(id) - baseline_[index];
}

bool BiomechanicsMetricsSampler::Regressed(MetricId id) const
{
    const std::size_t index = static_cast<std::size_t>(id);
    if (!baselineActive_ || !baselinePresent_[index]) {
        return false;
    }
    // A regression is an increase over the baseline larger than a quarter of
    // the metric's warning tolerance.
    const float regressionMargin = std::max(MetricDescriptorFor(id).warning * 0.25f, 0.02f);
    return BaselineDelta(id) > regressionMargin;
}
