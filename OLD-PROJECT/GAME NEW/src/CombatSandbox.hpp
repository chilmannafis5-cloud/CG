#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "BiomechanicsMetrics.hpp"
#include "CharacterPresentation.hpp"
#include "CollisionWorld.hpp"
#include "raylib.h"

// Combat Sandbox: engineering fixtures that stress-test the procedural
// character under combat-style motion. It is not a gameplay mode: there are no
// opponents, rules, damage, or progression. The training dummy is a collision
// volume, the practice weapon is a transform attached to the right hand, and
// the scenario scripts are deterministic input sequences.
enum class CombatScenario : int {
    Passive = 0,   // no combat input; the preview driver owns the pose
    AttackSweep,   // swing the practice weapon into the dummy
    GuardBlock,    // absorb an incoming impact with a sustained guard
    Parry,         // deflect a lighter impact on a timed guard
    EvadeOut,      // evade while an impact arrives
    ImpactRecover, // take a heavy impact, then settle back to ready
    Count
};

const char* CombatScenarioName(CombatScenario scenario);

struct CombatSandboxConfig {
    // Training dummy in world space. It sits front-right, where a right-handed
    // staff strike actually lands, within swing reach.
    Vector3 dummyPosition{0.30f, 0.0f, -1.05f};
    Vector3 dummyHalfExtents{0.18f, 0.38f, 0.18f};
    float dummyCenterHeight = 0.92f;

    // Practice staff, expressed in right-hand local space. The shaft angles
    // forward from the grip so strikes sweep at torso height.
    Vector3 weaponLocalBase{0.0f, -0.06f, 0.06f};
    Vector3 weaponLocalTip{0.10f, -0.60f, -0.75f};
    float weaponRadius = 0.018f;

    // Reactive dummy: a damped angular spring at its base. An impact injects
    // angular velocity and the dummy tilts, wobbles, and settles. The collision
    // volume follows the tilt (still an AABB approximation, documented).
    float dummyTiltImpulseScale = 0.45f;
    float dummyTiltStiffness = 34.0f;
    float dummyTiltDamping = 5.2f;
    float dummyMaxTilt = 0.50f; // radians per axis

    // Two-hand grip: while guarding, the shaft is solved through the left hand
    // when the hands are close enough to plausibly hold one staff. The right
    // hand stays the primary grip; the hands themselves are not moved.
    float twoHandMaxSpan = 1.0f;
    float twoHandSpanFalloff = 0.30f;
    float twoHandBlendGain = 1.2f;
    // The blend is smoothed: switching between one- and two-handed in one frame
    // rotated the shaft ~90 degrees and produced an 89 m/s tip spike.
    float twoHandResponse = 6.0f;

    // Attack timing: a light attack reads over ~0.9 s. Signal + strike span
    // more than a third of a second so the arc is readable, the end pose is
    // held long enough to confirm the attack is over, and the return animates
    // back toward idle so it can be cancelled at any frame.
    float attackDuration = 0.90f;
    float attackRecover = 0.55f;
    // The strike's hit window is the presentation's five-phase active window,
    // so the fixture and the animation cannot disagree about when the arc is
    // live (the signal phase has no hitbox).
    AttackPhaseProfile attackPhases{};
    float impactResponseWindow = 0.25f;
    float impactMarkerDuration = 0.18f;
};

// Per-frame combat diagnostics consumed by the metrics framework and the UI.
struct CombatFrameDiagnostics {
    Vector3 weaponBase{};
    Vector3 weaponTip{};
    float tipSpeed = 0.0f;
    bool impactActive = false;
    float impactImpulse = 0.0f;
    Vector3 impactPoint{};
    int impactCount = 0;
    float responseAngle = 0.0f;    // peak trunk angle inside the response window
    float recoverySeconds = -1.0f; // last measured settle time after an impact
    float tipMinZ = 1.0e9f;        // forward-most tip reach (world, -Z forward)
    float tipMaxY = -1.0e9f;       // highest tip reach
    Vector3 tipAtMinZ{};          // tip position when it was furthest forward
    Vector3 dummyTilt{};          // current tilt (radians, x pitch / z roll)
    float dummyTiltDegrees = 0.0f; // current tilt magnitude
    float twoHandBlend = 0.0f;     // 0 = one-handed, 1 = shaft passes the left hand
    float handSpan = 0.0f;         // distance between the hands, m
    float gripError = 0.0f;        // left-hand distance to the shaft, m
    float gripFraction = 0.0f;     // left-hand projection along the shaft, 0..1
};

class CombatSandbox {
public:
    explicit CombatSandbox(const CombatSandboxConfig& config = CombatSandboxConfig{});

    void SetScenario(CombatScenario scenario);
    CombatScenario Scenario() const;
    bool DrivesCombat() const;

    // Advances the fixture script and weapon tracking. The debug frame must
    // come from the frame that was just drawn.
    void Update(float deltaTime, const CharacterDebugFrame& frame);

    // Presentation input produced by the active fixture. Only meaningful when
    // DrivesCombat() is true.
    const CombatPresentationInput& Combat() const;

    const CombatFrameDiagnostics& Diagnostics() const;
    const CombatMetricInput& MetricInput() const;
    const char* PhaseName() const;

    // Interactive attack inspection. A phase in [0,1] holds the Attack Sweep
    // intent at that phase; a negative value restores the running cycle.
    void SetAttackPhaseOverride(float phase);
    float AttackPhaseOverride() const;

    // Recent weapon tip positions in world space; age 0 is the newest.
    Vector3 TrailAt(std::size_t age) const;
    std::size_t TrailCount() const;

    // Draws the dummy, practice weapon, tip trail, and impact marker. Must be
    // called inside BeginMode3D.
    void Draw() const;

private:
    void UpdateWeapon(const CharacterDebugFrame& frame, float deltaTime);
    void UpdateDummy(float deltaTime);
    void UpdateScript(float deltaTime);
    void ResolveWeaponHits();
    void RegisterImpact(float impulse, Vector3 point, Vector3 direction);
    float TrunkAngle(const CharacterDebugFrame& frame) const;

    CombatSandboxConfig config_{};
    CombatScenario scenario_ = CombatScenario::Passive;
    CombatPresentationInput combat_{};
    CombatFrameDiagnostics diagnostics_{};
    CombatMetricInput metricInput_{};

    CollisionWorld dummy_{};

    float scenarioTime_ = 0.0f;
    float responseTimer_ = 0.0f;
    float responsePeak_ = 0.0f;
    float impactMarkerAge_ = 10.0f;
    float impactWindowPeak_ = 0.0f;
    bool swingHit_ = false;
    bool recovering_ = false;
    float recoveryClock_ = 0.0f;

    Vector3 previousTip_{};
    Vector3 previousBase_{};
    bool hasPreviousTip_ = false;

    Vector3 dummyTilt_{};
    Vector3 dummyTiltVelocity_{};
    float twoHandBlend_ = 0.0f;

    float attackPhaseOverride_ = -1.0f;

    std::array<Vector3, 24> trail_{};
    std::size_t trailHead_ = 0;
    std::size_t trailCount_ = 0;

    const char* phaseName_ = "Ready";
};
