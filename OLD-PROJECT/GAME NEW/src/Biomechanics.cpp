#include "Biomechanics.hpp"

#include <cmath>

#include "MathSmoothing.hpp"

float& MotionChannels::operator[](MotionChannel channel)
{
    return values[static_cast<std::size_t>(channel)];
}

float MotionChannels::operator[](MotionChannel channel) const
{
    return values[static_cast<std::size_t>(channel)];
}

BodyMechanicsState AnalyzeBodyMechanics(const BodyMechanicsInput& input,
                                        const LocomotionBiomechanicsConfig& config)
{
    BodyMechanicsState state{};
    state.velocity = input.localVelocity;
    state.acceleration = input.localAcceleration;
    state.locomotionPhase = input.gaitPhase;

    const float stride = math::Saturate(input.stride);
    const float gaitWave = math::Clamp(input.gaitWave, -1.0f, 1.0f);
    const float velocityReference = math::Max(config.velocityReference, math::kEpsilon);
    const float accelerationReference = math::Max(config.accelerationReference, math::kEpsilon);

    // Support distribution: the rear leg carries weight while the forward leg
    // clears. At idle both feet share the load.
    state.supportLeft = 0.5f - 0.5f * gaitWave * stride;
    state.supportRight = 1.0f - state.supportLeft;
    state.swingLeft = math::Max(0.0f, gaitWave) * stride;
    state.swingRight = math::Max(0.0f, -gaitWave) * stride;
    state.weightShift = state.supportRight - state.supportLeft;
    state.verticalLoad = std::fabs(gaitWave) * stride;

    const float velocityX = input.localVelocity.x / velocityReference;
    const float velocityZ = input.localVelocity.z / velocityReference;
    const float accelerationX = input.localAcceleration.x / accelerationReference;
    const float accelerationZ = input.localAcceleration.z / accelerationReference;

    // Balance solver.
    const float balance = math::Clamp(
        velocityX * config.balanceVelocityWeight + accelerationX * config.balanceAccelerationWeight,
        -1.0f,
        1.0f)
        * config.balanceResponsiveness;
    state.channels[MotionChannel::Balance] = balance;

    // Momentum solver.
    const float momentum = math::Clamp(
        velocityZ * config.momentumVelocityWeight + accelerationZ * config.momentumAccelerationWeight,
        -1.0f,
        1.0f);
    state.channels[MotionChannel::Momentum] = momentum;

    // Locomotion, breathing, and look channels.
    state.channels[MotionChannel::Locomotion] = stride;
    state.channels[MotionChannel::Breathing] = input.breathingWave;
    state.channels[MotionChannel::Look] = math::Clamp(input.turn, -1.0f, 1.0f);

    // Propulsion, braking, anticipation, follow-through, and recovery.
    state.propulsion = math::Saturate(
        math::Max(accelerationZ, 0.0f) + math::Max(velocityZ, 0.0f) * config.propulsionSpeedWeight);
    state.braking = math::Saturate(math::Max(-accelerationZ, 0.0f));
    state.anticipation = math::Saturate(math::Max(accelerationZ, 0.0f))
        * (1.0f - stride * config.anticipationStrideFalloff);
    state.followThrough = math::Saturate(
        math::Max(-accelerationZ, 0.0f) + math::Max(velocityZ, 0.0f) * config.followThroughSpeedWeight);
    state.recovery = math::Saturate(
        state.braking + math::Saturate(input.landing)
        + (1.0f - stride) * math::Max(velocityZ, 0.0f) * config.recoverySpeedWeight);
    state.channels[MotionChannel::Recovery] = state.recovery;

    // Center of mass is a normalized mechanical offset. Presentation scales it
    // into transforms through body-role parameters.
    state.centerOfMass.x = balance;
    state.centerOfMass.y = state.verticalLoad * config.supportCompression;
    state.centerOfMass.z = momentum;
    state.torsoTwist = input.turn;

    return state;
}

void BiomechanicsFilter::Reset()
{
    state = BodyMechanicsState{};
    initialized = false;
}

BodyMechanicsState BiomechanicsFilter::Update(const BodyMechanicsState& target,
                                              float deltaTime,
                                              const LocomotionBiomechanicsConfig& config)
{
    if (!initialized) {
        state = target;
        initialized = true;
        return state;
    }

    const float dt = math::Clamp(deltaTime, 0.0f, 0.05f);
    state.velocity = target.velocity;
    state.acceleration = target.acceleration;
    state.locomotionPhase = target.locomotionPhase;

    state.supportLeft = math::Clamp(
        math::ExponentialDecay(state.supportLeft, target.supportLeft, config.supportResponse, dt),
        0.0f,
        1.0f);
    state.supportRight = 1.0f - state.supportLeft;
    state.swingLeft = math::Saturate(
        math::ExponentialDecay(state.swingLeft, target.swingLeft, config.supportResponse, dt));
    state.swingRight = math::Saturate(
        math::ExponentialDecay(state.swingRight, target.swingRight, config.supportResponse, dt));
    state.weightShift = state.supportRight - state.supportLeft;
    state.verticalLoad = math::Saturate(
        math::ExponentialDecay(state.verticalLoad, target.verticalLoad, config.mechanicsResponse, dt));

    state.centerOfMass = math::ExponentialDecay(state.centerOfMass,
                                                 target.centerOfMass,
                                                 config.mechanicsResponse,
                                                 dt);
    state.propulsion = math::Saturate(
        math::ExponentialDecay(state.propulsion, target.propulsion, config.mechanicsResponse, dt));
    state.braking = math::Saturate(
        math::ExponentialDecay(state.braking, target.braking, config.mechanicsResponse, dt));
    state.anticipation = math::Saturate(
        math::ExponentialDecay(state.anticipation, target.anticipation, config.mechanicsResponse, dt));
    state.followThrough = math::Saturate(
        math::ExponentialDecay(state.followThrough, target.followThrough, config.mechanicsResponse, dt));
    state.recovery = math::Saturate(
        math::ExponentialDecay(state.recovery, target.recovery, config.mechanicsResponse, dt));
    state.torsoTwist = math::Clamp(
        math::ExponentialDecay(state.torsoTwist, target.torsoTwist, config.twistResponse, dt),
        -1.0f,
        1.0f);

    for (std::size_t i = 0; i < kMotionChannelCount; ++i) {
        state.channels.values[i] = math::ExponentialDecay(state.channels.values[i],
                                                          target.channels.values[i],
                                                          config.channelResponse,
                                                          dt);
    }

    return state;
}
