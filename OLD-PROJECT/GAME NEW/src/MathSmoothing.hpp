#pragma once

#include <cmath>
#include <limits>

#include "raymath.h"

// Reusable, frame-rate-independent math helpers. This header deliberately has
// no gameplay knowledge: future systems (camera, animation, AI, UI) can share
// these functions without creating dependencies on one another.
namespace math {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 2.0f * kPi;
inline constexpr float kEpsilon = 1.0e-6f;

template <typename T>
constexpr T Clamp(T value, T low, T high)
{
    return value < low ? low : (value > high ? high : value);
}

template <typename T>
constexpr T Min(T a, T b)
{
    return a < b ? a : b;
}

template <typename T>
constexpr T Max(T a, T b)
{
    return a > b ? a : b;
}

constexpr float Saturate(float value)
{
    return Clamp(value, 0.0f, 1.0f);
}

constexpr float Lerp(float from, float to, float t)
{
    return from + (to - from) * t;
}

constexpr float InverseLerp(float from, float to, float value)
{
    return std::fabs(to - from) > kEpsilon ? (value - from) / (to - from) : 0.0f;
}

constexpr float SmoothStep(float t)
{
    t = Saturate(t);
    return t * t * (3.0f - 2.0f * t);
}

// Exponential decay is frame-rate independent: the result after two half
// updates is the same as the result after one full update.
inline float ExponentialDecay(float current, float target, float rate, float deltaTime)
{
    if (rate <= 0.0f || deltaTime <= 0.0f) {
        return current;
    }
    return target + (current - target) * std::exp(-rate * deltaTime);
}

inline float ExponentialDecayAlpha(float rate, float deltaTime)
{
    if (rate <= 0.0f || deltaTime <= 0.0f) {
        return 0.0f;
    }
    return 1.0f - std::exp(-rate * deltaTime);
}

inline Vector3 ExponentialDecay(Vector3 current, Vector3 target, float rate, float deltaTime)
{
    const float alpha = ExponentialDecayAlpha(rate, deltaTime);
    return Vector3Lerp(current, target, alpha);
}

// Wraps an angle into (-pi, pi].
inline float WrapAngle(float angle)
{
    return std::remainder(angle, kTwoPi);
}

inline float AngleDelta(float from, float to)
{
    return WrapAngle(to - from);
}

inline float LerpAngle(float from, float to, float t)
{
    return WrapAngle(from + AngleDelta(from, to) * t);
}

inline float DampAngle(float current, float target, float rate, float deltaTime)
{
    return WrapAngle(current + AngleDelta(current, target) * ExponentialDecayAlpha(rate, deltaTime));
}

inline float MoveTowards(float current, float target, float maxDelta)
{
    const float difference = target - current;
    if (std::fabs(difference) <= maxDelta) {
        return target;
    }
    return current + (difference > 0.0f ? maxDelta : -maxDelta);
}

inline Vector3 MoveTowards(Vector3 current, Vector3 target, float maxDelta)
{
    const Vector3 difference = Vector3Subtract(target, current);
    const float distance = Vector3Length(difference);
    if (distance <= maxDelta || distance < kEpsilon) {
        return target;
    }
    return Vector3Add(current, Vector3Scale(difference, maxDelta / distance));
}

// Normalizes only when the input has a finite, non-zero length. Prevents NaN
// from propagating through direction-dependent gameplay or presentation.
inline Vector3 SafeNormalize(Vector3 value, Vector3 fallback = {0.0f, 0.0f, -1.0f})
{
    const float lengthSq = Vector3LengthSqr(value);
    if (!std::isfinite(lengthSq) || lengthSq < kEpsilon) {
        return fallback;
    }
    return Vector3Scale(value, 1.0f / std::sqrt(lengthSq));
}

struct ScalarSpringState {
    float velocity = 0.0f;
};

// Critically damped spring with an explicit state object. Use this when a
// second-order response is desired; use ExponentialDecay for cheap first-order
// smoothing.
inline float SmoothDamp(float current,
                        float target,
                        ScalarSpringState& state,
                        float smoothTime,
                        float deltaTime,
                        float maxSpeed = std::numeric_limits<float>::infinity())
{
    if (deltaTime <= 0.0f) {
        return current;
    }

    const float safeTime = Max(smoothTime, 0.0001f);
    const float omega = 2.0f / safeTime;
    const float x = omega * deltaTime;
    const float expTerm = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);

    float change = current - target;
    const float originalTarget = target;
    const float maxChange = maxSpeed * safeTime;
    change = Clamp(change, -maxChange, maxChange);
    target = current - change;

    const float temp = (state.velocity + omega * change) * deltaTime;
    state.velocity = (state.velocity - omega * temp) * expTerm;
    const float output = target + (change + temp) * expTerm;

    if ((originalTarget - current > 0.0f) == (output > originalTarget)) {
        return originalTarget;
    }
    return output;
}

inline float Interpolate(float previous, float current, float alpha)
{
    return Lerp(previous, current, alpha);
}

inline Vector3 Interpolate(Vector3 previous, Vector3 current, float alpha)
{
    return Vector3Lerp(previous, current, alpha);
}

inline float InterpolateAngle(float previous, float current, float alpha)
{
    return LerpAngle(previous, current, alpha);
}

// Fixed-rate accumulator with a bounded catch-up policy. The renderer may run
// at any rate while simulation always advances by exactly fixedDelta.
class FixedTimestep {
public:
    explicit FixedTimestep(float fixedDelta, int maxStepsPerFrame = 8, float maxFrameDelta = 0.05f)
        : fixedDelta_(Clamp(fixedDelta, 1.0f / 1000.0f, 1.0f))
        , maxFrameDelta_(Clamp(maxFrameDelta, fixedDelta_, 1.0f))
        , maxSteps_(maxStepsPerFrame > 0 ? maxStepsPerFrame : 1)
    {
    }

    void Advance(float frameDelta)
    {
        stepsThisFrame_ = 0;
        if (!std::isfinite(frameDelta) || frameDelta <= 0.0f) {
            return;
        }

        const float boundedDelta = Clamp(frameDelta, 0.0f, maxFrameDelta_);
        accumulator_ = Clamp(accumulator_ + boundedDelta,
                             0.0f,
                             fixedDelta_ * static_cast<float>(maxSteps_));
    }

    bool HasStep() const
    {
        return accumulator_ + kEpsilon >= fixedDelta_ && stepsThisFrame_ < maxSteps_;
    }

    float ConsumeStep()
    {
        accumulator_ = Max(0.0f, accumulator_ - fixedDelta_);
        ++stepsThisFrame_;
        return fixedDelta_;
    }

    float Alpha() const
    {
        return Saturate(accumulator_ / fixedDelta_);
    }

    float FixedDelta() const
    {
        return fixedDelta_;
    }

    int StepsThisFrame() const
    {
        return stepsThisFrame_;
    }

    void Reset()
    {
        accumulator_ = 0.0f;
        stepsThisFrame_ = 0;
    }

private:
    float fixedDelta_;
    float maxFrameDelta_;
    int maxSteps_;
    float accumulator_ = 0.0f;
    int stepsThisFrame_ = 0;
};

} // namespace math
