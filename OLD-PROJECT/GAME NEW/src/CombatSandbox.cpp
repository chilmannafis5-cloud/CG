#include "CombatSandbox.hpp"

#include <cmath>

#include "CharacterBuilder.hpp"
#include "MathSmoothing.hpp"
#include "RotationMath.hpp"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

namespace {

constexpr float kRadiansToDegrees = 57.29577951308232f;

constexpr PartId kTrunkChain[5] = {
    PartId::Pelvis, PartId::Spine, PartId::Chest, PartId::Neck, PartId::Head};

} // namespace

const char* CombatScenarioName(CombatScenario scenario)
{
    switch (scenario) {
    case CombatScenario::Passive: return "Passive";
    case CombatScenario::AttackSweep: return "Attack Sweep";
    case CombatScenario::GuardBlock: return "Guard Block";
    case CombatScenario::Parry: return "Parry";
    case CombatScenario::EvadeOut: return "Evade Out";
    case CombatScenario::ImpactRecover: return "Impact Recover";
    case CombatScenario::Count: break;
    }
    return "Unknown";
}

CombatSandbox::CombatSandbox(const CombatSandboxConfig& config)
    : config_(config)
{
    const Vector3 center{
        config_.dummyPosition.x,
        config_.dummyPosition.y + config_.dummyCenterHeight,
        config_.dummyPosition.z};
    dummy_.AddBox(center, Vector3Scale(config_.dummyHalfExtents, 2.0f));
}

void CombatSandbox::SetScenario(CombatScenario scenario)
{
    scenario_ = scenario;
    scenarioTime_ = 0.0f;
    combat_ = CombatPresentationInput{};
    swingHit_ = false;
    recovering_ = false;
    recoveryClock_ = 0.0f;
    responseTimer_ = 0.0f;
    responsePeak_ = 0.0f;
    diagnostics_.tipMinZ = 1.0e9f;
    diagnostics_.tipMaxY = -1.0e9f;
    dummyTilt_ = {};
    dummyTiltVelocity_ = {};
    twoHandBlend_ = 0.0f;
    phaseName_ = "Ready";
}

CombatScenario CombatSandbox::Scenario() const
{
    return scenario_;
}

bool CombatSandbox::DrivesCombat() const
{
    return scenario_ != CombatScenario::Passive;
}

const CombatPresentationInput& CombatSandbox::Combat() const
{
    return combat_;
}

const CombatFrameDiagnostics& CombatSandbox::Diagnostics() const
{
    return diagnostics_;
}

const CombatMetricInput& CombatSandbox::MetricInput() const
{
    return metricInput_;
}

const char* CombatSandbox::PhaseName() const
{
    return phaseName_;
}

void CombatSandbox::SetAttackPhaseOverride(float phase)
{
    attackPhaseOverride_ = phase < 0.0f ? -1.0f : math::Saturate(phase);
}

float CombatSandbox::AttackPhaseOverride() const
{
    return attackPhaseOverride_;
}

Vector3 CombatSandbox::TrailAt(std::size_t age) const
{
    if (age >= trailCount_) {
        return {};
    }
    return trail_[(trailHead_ + trail_.size() - 1 - age) % trail_.size()];
}

std::size_t CombatSandbox::TrailCount() const
{
    return trailCount_;
}

float CombatSandbox::TrunkAngle(const CharacterDebugFrame& frame) const
{
    float maximum = 0.0f;
    for (std::size_t i = 1; i < 5; ++i) {
        const Quaternion parent = QuaternionFromMatrix(
            frame.joints[static_cast<std::size_t>(kTrunkChain[i - 1])].world);
        const Quaternion child = QuaternionFromMatrix(
            frame.joints[static_cast<std::size_t>(kTrunkChain[i])].world);
        maximum = math::Max(maximum, math::QuatAngle(math::QuatRelative(parent, child)));
    }
    return maximum * kRadiansToDegrees;
}

void CombatSandbox::UpdateWeapon(const CharacterDebugFrame& frame, float deltaTime)
{
    const Matrix handWorld = frame.joints[static_cast<std::size_t>(PartId::HandRight)].world;
    const Matrix leftHandWorld = frame.joints[static_cast<std::size_t>(PartId::HandLeft)].world;

    Vector3 base = Vector3Transform(config_.weaponLocalBase, handWorld);
    Vector3 tip = Vector3Transform(config_.weaponLocalTip, handWorld);
    const float length = Vector3Distance(base, tip);
    Vector3 direction = length > 1.0e-4f
        ? Vector3Scale(Vector3Subtract(tip, base), 1.0f / length)
        : Vector3{0.0f, 0.0f, -1.0f};

    // Two-hand grip: while guarding, the shaft is solved through the left hand
    // when the hands are close enough to plausibly hold one staff. The right
    // hand stays the primary grip (base is untouched); the hands themselves
    // are not moved. In one-handed states the authored weapon direction wins.
    const Vector3 rightHand{handWorld.m12, handWorld.m13, handWorld.m14};
    const Vector3 leftHand{leftHandWorld.m12, leftHandWorld.m13, leftHandWorld.m14};
    const float handSpan = Vector3Distance(rightHand, leftHand);
    const float span = Vector3Distance(base, leftHand);
    float targetBlend = 0.0f;
    if (combat_.guardStrength > 0.01f && span > 1.0e-3f && span < length
        && handSpan < config_.twoHandMaxSpan) {
        const float proximity = math::Saturate(
            (config_.twoHandMaxSpan - handSpan) / config_.twoHandSpanFalloff);
        targetBlend = math::Saturate(
            combat_.guardStrength * proximity * config_.twoHandBlendGain);
    }
    twoHandBlend_ = math::ExponentialDecay(twoHandBlend_,
                                          targetBlend,
                                          config_.twoHandResponse,
                                          deltaTime);
    if (twoHandBlend_ > 1.0e-4f) {
        const Vector3 toHand = Vector3Scale(Vector3Subtract(leftHand, base), 1.0f / span);
        direction = math::SafeNormalize(Vector3Lerp(direction, toHand, twoHandBlend_), direction);
    }
    tip = Vector3Add(base, Vector3Scale(direction, length));

    // Grip diagnostics measure the constraint, not an IK correction.
    diagnostics_.handSpan = handSpan;
    const float along = Vector3DotProduct(Vector3Subtract(leftHand, base), direction);
    const Vector3 closest = Vector3Add(base, Vector3Scale(direction, math::Clamp(along, 0.0f, length)));
    diagnostics_.gripError = Vector3Distance(leftHand, closest);
    diagnostics_.gripFraction = length > 1.0e-4f
        ? math::Clamp(along / length, 0.0f, 1.0f)
        : 0.0f;
    diagnostics_.twoHandBlend = twoHandBlend_;

    diagnostics_.weaponBase = base;
    diagnostics_.weaponTip = tip;
    diagnostics_.tipMinZ = math::Min(diagnostics_.tipMinZ, diagnostics_.weaponTip.z);
    diagnostics_.tipMaxY = math::Max(diagnostics_.tipMaxY, diagnostics_.weaponTip.y);
    if (diagnostics_.weaponTip.z <= diagnostics_.tipMinZ) {
        diagnostics_.tipAtMinZ = diagnostics_.weaponTip;
    }

    if (hasPreviousTip_) {
        diagnostics_.tipSpeed = Vector3Distance(diagnostics_.weaponTip, previousTip_);
        // The caller divides by dt: store the per-frame distance scaled here.
    } else {
        diagnostics_.tipSpeed = 0.0f;
    }

    if (trailCount_ == 0
        || Vector3Distance(diagnostics_.weaponTip, TrailAt(0)) > 0.02f) {
        trail_[trailHead_] = diagnostics_.weaponTip;
        trailHead_ = (trailHead_ + 1) % trail_.size();
        if (trailCount_ < trail_.size()) {
            ++trailCount_;
        }
    }
}

void CombatSandbox::RegisterImpact(float impulse, Vector3 point, Vector3 direction)
{
    combat_.impact.active = true;
    combat_.impact.direction = direction;
    combat_.impact.magnitude = impulse;
    combat_.impact.guardPressure = combat_.guardStrength > 0.5f ? 1.0f : 0.0f;

    diagnostics_.impactImpulse = impulse;
    diagnostics_.impactPoint = point;
    ++diagnostics_.impactCount;
    impactMarkerAge_ = 0.0f;
    metricInput_.impactImpulse = impulse;

    // The dummy absorbs the hit as angular momentum about its base: it leans
    // away from the impact direction, then the spring settles it.
    const Vector3 horizontal = math::SafeNormalize({direction.x, 0.0f, direction.z}, {0.0f, 0.0f, 1.0f});
    dummyTiltVelocity_.x += horizontal.z * impulse * config_.dummyTiltImpulseScale;
    dummyTiltVelocity_.z -= horizontal.x * impulse * config_.dummyTiltImpulseScale;

    responseTimer_ = config_.impactResponseWindow;
    responsePeak_ = 0.0f;
    recovering_ = true;
    recoveryClock_ = 0.0f;
}

void CombatSandbox::UpdateDummy(float deltaTime)
{
    const Vector3 acceleration = Vector3Subtract(
        Vector3Scale(dummyTilt_, -config_.dummyTiltStiffness),
        Vector3Scale(dummyTiltVelocity_, config_.dummyTiltDamping));
    dummyTiltVelocity_ = Vector3Add(dummyTiltVelocity_, Vector3Scale(acceleration, deltaTime));
    dummyTilt_ = Vector3Add(dummyTilt_, Vector3Scale(dummyTiltVelocity_, deltaTime));
    dummyTilt_.x = math::Clamp(dummyTilt_.x, -config_.dummyMaxTilt, config_.dummyMaxTilt);
    dummyTilt_.z = math::Clamp(dummyTilt_.z, -config_.dummyMaxTilt, config_.dummyMaxTilt);

    // Keep the collision envelope on the tilted body (AABB approximation of
    // the rotated volume; the yaw axis is unaffected).
    const Matrix tilt = MatrixRotateXYZ({dummyTilt_.x, 0.0f, dummyTilt_.z});
    const Vector3 centerOffset = Vector3Transform({0.0f, config_.dummyCenterHeight, 0.0f}, tilt);
    dummy_.Clear();
    dummy_.AddBox({config_.dummyPosition.x + centerOffset.x,
                   config_.dummyPosition.y + centerOffset.y,
                   config_.dummyPosition.z + centerOffset.z},
                  Vector3Scale(config_.dummyHalfExtents, 2.0f));

    diagnostics_.dummyTilt = dummyTilt_;
    diagnostics_.dummyTiltDegrees = Vector3Length(dummyTilt_) * kRadiansToDegrees;
}

void CombatSandbox::UpdateScript(float deltaTime)
{
    const Vector3 dummyCenter{
        config_.dummyPosition.x,
        config_.dummyPosition.y + config_.dummyCenterHeight,
        config_.dummyPosition.z};

    switch (scenario_) {
    case CombatScenario::Passive:
        phaseName_ = "Passive";
        break;

    case CombatScenario::AttackSweep: {
        if (attackPhaseOverride_ >= 0.0f) {
            // Interactive inspection: hold one phase of the strike so the
            // pose can be examined without a running cycle.
            combat_.intent = CombatIntent::Attack;
            combat_.actionPhase = attackPhaseOverride_;
            combat_.actionIntensity = 1.0f;
            phaseName_ = "Preview";
            break;
        }
        const float cycle = config_.attackDuration + config_.attackRecover;
        const float t = std::fmod(scenarioTime_, cycle);
        if (t < config_.attackDuration) {
            const float phase = t / config_.attackDuration;
            combat_.intent = CombatIntent::Attack;
            combat_.actionPhase = phase;
            combat_.actionIntensity = 1.0f;
            phaseName_ = AttackPhaseName(SampleAttackPhases(phase, config_.attackPhases));
        } else {
            combat_.intent = CombatIntent::Ready;
            phaseName_ = "Recover";
            swingHit_ = false;
        }
        break;
    }

    case CombatScenario::GuardBlock: {
        const float cycle = 1.5f;
        const float t = std::fmod(scenarioTime_, cycle);
        combat_.intent = CombatIntent::Guard;
        combat_.guardStrength = 1.0f;
        phaseName_ = "Guard";
        if (t >= 0.75f && !swingHit_) {
            RegisterImpact(1.0f, dummyCenter, {0.0f, 0.0f, 1.0f});
            swingHit_ = true;
        }
        if (t < 0.05f) {
            swingHit_ = false;
        }
        break;
    }

    case CombatScenario::Parry: {
        const float cycle = 1.6f;
        const float t = std::fmod(scenarioTime_, cycle);
        const bool guarding = t > 0.5f && t < 1.05f;
        // The deflect window overlaps the rising guard: the parry is the
        // timed answer, not a second stance.
        const bool parrying = t >= 0.55f && t < 0.95f;
        combat_.intent = parrying ? CombatIntent::Parry
                       : guarding ? CombatIntent::Guard
                       : CombatIntent::Ready;
        combat_.guardStrength = guarding ? 1.0f : 0.0f;
        combat_.actionPhase = parrying ? math::Saturate((t - 0.55f) / 0.40f) : 0.0f;
        combat_.actionIntensity = parrying ? 1.0f : 0.0f;
        phaseName_ = parrying ? "Deflect" : guarding ? "Timed Guard" : "Reset";
        // Impact lands on the rising edge of the guard: the timing is the parry.
        if (t >= 0.60f && !swingHit_) {
            RegisterImpact(0.55f, dummyCenter, {0.0f, 0.0f, 1.0f});
            swingHit_ = true;
        }
        if (t < 0.05f) {
            swingHit_ = false;
        }
        break;
    }

    case CombatScenario::EvadeOut: {
        const float cycle = 1.2f;
        const float t = std::fmod(scenarioTime_, cycle);
        combat_.intent = CombatIntent::Evade;
        combat_.actionPhase = math::Saturate(t / 0.55f);
        combat_.actionIntensity = 1.0f;
        phaseName_ = combat_.actionPhase < 1.0f ? "Evade" : "Reset";
        if (t >= 0.30f && !swingHit_) {
            RegisterImpact(1.1f, dummyCenter, {1.0f, 0.0f, 0.35f});
            swingHit_ = true;
        }
        if (t < 0.05f) {
            swingHit_ = false;
        }
        break;
    }

    case CombatScenario::ImpactRecover: {
        const float cycle = 2.4f;
        const float t = std::fmod(scenarioTime_, cycle);
        if (t < 0.2f) {
            combat_.intent = CombatIntent::Ready;
            phaseName_ = "Ready";
        } else if (t < 1.1f) {
            combat_.intent = CombatIntent::Stagger;
            combat_.actionPhase = math::Saturate((t - 0.2f) / 0.9f);
            combat_.actionIntensity = 1.0f;
            phaseName_ = "Stagger";
        } else {
            combat_.intent = CombatIntent::Ready;
            phaseName_ = "Settle";
        }
        if (t >= 0.25f && !swingHit_) {
            RegisterImpact(1.4f, dummyCenter, {0.6f, 0.0f, 0.8f});
            combat_.impact.guardBroken = true;
            swingHit_ = true;
        }
        if (t < 0.05f) {
            swingHit_ = false;
        }
        break;
    }

    case CombatScenario::Count:
        break;
    }

    (void)deltaTime;
}

void CombatSandbox::ResolveWeaponHits()
{
    if (scenario_ != CombatScenario::AttackSweep || attackPhaseOverride_ >= 0.0f
        || !hasPreviousTip_ || swingHit_) {
        return;
    }
    const float phase = combat_.actionPhase;
    const float hitStart = math::Clamp(config_.attackPhases.signalEnd, 0.0f, 1.0f);
    const float hitEnd = math::Clamp(config_.attackPhases.activeEnd, hitStart, 1.0f);
    if (phase < hitStart || phase > hitEnd) {
        return;
    }

    // Full weapon shape: the whole shaft is swept as a capsule, not just the
    // tip as a sphere.
    const CapsuleSweepHit hit = dummy_.SweepCapsule(previousBase_,
                                                   previousTip_,
                                                   diagnostics_.weaponBase,
                                                   diagnostics_.weaponTip,
                                                   config_.weaponRadius);
    if (!hit.hit) {
        return;
    }
    const Vector3 delta = Vector3Subtract(diagnostics_.weaponTip, previousTip_);
    const Vector3 direction = math::SafeNormalize(delta, {0.0f, 0.0f, -1.0f});
    const float impulse = math::Clamp(diagnostics_.tipSpeed / 10.0f, 0.25f, 1.6f);
    RegisterImpact(impulse, hit.point, Vector3Negate(direction));
    swingHit_ = true;
}

void CombatSandbox::Update(float deltaTime, const CharacterDebugFrame& frame)
{
    const float dt = math::Clamp(deltaTime, 0.0001f, 0.05f);
    scenarioTime_ += dt;
    combat_ = CombatPresentationInput{};
    metricInput_ = CombatMetricInput{};

    // Script first: it produces this frame's combat intent (guard strength
    // feeds the two-hand grip). The weapon is then solved, and only afterwards
    // is the swept weapon shape tested against the dummy.
    UpdateDummy(dt);
    UpdateScript(dt);
    UpdateWeapon(frame, dt);
    diagnostics_.tipSpeed = dt > math::kEpsilon ? diagnostics_.tipSpeed / dt : 0.0f;
    ResolveWeaponHits();
    previousTip_ = diagnostics_.weaponTip;
    previousBase_ = diagnostics_.weaponBase;
    hasPreviousTip_ = true;

    // Post-impact response: peak trunk angle inside the window, then settle.
    if (responseTimer_ > 0.0f) {
        responseTimer_ = math::Max(0.0f, responseTimer_ - dt);
        responsePeak_ = math::Max(responsePeak_, TrunkAngle(frame));
        diagnostics_.responseAngle = responsePeak_;
    } else {
        diagnostics_.responseAngle = 0.0f;
    }
    if (recovering_) {
        recoveryClock_ += dt;
        const float angle = TrunkAngle(frame);
        if ((responseTimer_ <= 0.0f && angle < responsePeak_ * 0.3f) || recoveryClock_ > 3.0f) {
            diagnostics_.recoverySeconds = recoveryClock_;
            recovering_ = false;
        }
    }

    impactMarkerAge_ += dt;
    diagnostics_.impactActive = impactMarkerAge_ < config_.impactMarkerDuration;
    metricInput_.weaponTipSpeed = diagnostics_.tipSpeed;
    metricInput_.impactResponseAngle = responseTimer_ > 0.0f ? responsePeak_ : 0.0f;
}

void CombatSandbox::Draw() const
{
    // Training dummy: physical volumes tilted by the reactive spring about its
    // base, plus the axis-aligned collision envelope that hit detection uses.
    const Vector3 base = config_.dummyPosition;
    const Vector3 center{
        base.x, base.y + config_.dummyCenterHeight, base.z};
    const Vector3 size = Vector3Scale(config_.dummyHalfExtents, 2.0f);

    rlPushMatrix();
    rlTranslatef(base.x, base.y, base.z);
    rlRotatef(dummyTilt_.x * kRadiansToDegrees, 1.0f, 0.0f, 0.0f);
    rlRotatef(dummyTilt_.z * kRadiansToDegrees, 0.0f, 0.0f, 1.0f);
    rlTranslatef(-base.x, -base.y, -base.z);

    DrawCylinderEx({base.x, base.y, base.z},
                   {base.x, center.y - config_.dummyHalfExtents.y, base.z},
                   0.055f, 0.045f, 8, {92, 82, 68, 255});
    DrawCubeV(center, size, {84, 72, 58, 255});
    DrawSphere({center.x, center.y + config_.dummyHalfExtents.y + 0.13f, center.z},
               0.13f, {92, 82, 68, 255});
    DrawCylinderEx({center.x - 0.30f, center.y + 0.10f, center.z},
                   {center.x + 0.30f, center.y + 0.10f, center.z},
                   0.035f, 0.035f, 6, {92, 82, 68, 255});
    rlPopMatrix();

    const Matrix tilt = MatrixRotateXYZ({dummyTilt_.x, 0.0f, dummyTilt_.z});
    const Vector3 envelopeCenter = Vector3Add(base, Vector3Transform({0.0f,
                                                                     config_.dummyCenterHeight,
                                                                     0.0f},
                                                                    tilt));
    DrawCubeWiresV(envelopeCenter, size, {198, 162, 96, 140});

    // Practice weapon.
    DrawCylinderEx(diagnostics_.weaponBase,
                   diagnostics_.weaponTip,
                   config_.weaponRadius,
                   config_.weaponRadius * 0.7f,
                   8,
                   {122, 96, 64, 255});
    DrawSphereEx(diagnostics_.weaponTip, 0.030f, 5, 7, {198, 162, 96, 255});

    // Tip trajectory.
    for (std::size_t i = 0; i + 1 < trailCount_; ++i) {
        const float fade = 1.0f - static_cast<float>(i) / static_cast<float>(trailCount_);
        DrawLine3D(TrailAt(i + 1), TrailAt(i), Fade({198, 162, 96, 255}, 0.55f * fade));
    }

    // Impact marker.
    const float markerT = math::Saturate(impactMarkerAge_ / config_.impactMarkerDuration);
    if (impactMarkerAge_ < config_.impactMarkerDuration) {
        DrawSphereWires(diagnostics_.impactPoint,
                        0.05f + 0.28f * markerT,
                        6,
                        8,
                        Fade({220, 116, 96, 255}, 1.0f - markerT));
    }
}
