#pragma once
// Q24 signed fixed-point. Raw = value * 2^24.
//
// Purpose: the simulation core never uses floating point (GrandPlan pillar 2).
// Phase 1 uses integer per-mille math directly; this type exists for future
// rate math (Gu power scaling, Phase F3) and is covered by `insanity selftest`.
//
// Determinism note: fromDouble() is for parsing/config only, never for
// simulation arithmetic.

#include <cstdint>
#include <string>

namespace ins {

struct Fixed {
    static constexpr int kShift = 24;
    static constexpr int32_t kOne = 1 << kShift;

    int32_t raw = 0;

    constexpr Fixed() = default;
    constexpr explicit Fixed(int32_t r) : raw(r) {}

    static constexpr Fixed fromInt(int v) { return Fixed{static_cast<int32_t>(v) << kShift}; }
    static constexpr Fixed fromRaw(int32_t r) { return Fixed{r}; }

    static Fixed fromDouble(double d) {
        return Fixed{static_cast<int32_t>(d * static_cast<double>(kOne) + (d >= 0.0 ? 0.5 : -0.5))};
    }

    // Round to nearest integer (halves away from zero).
    int toInt() const {
        const int32_t half = 1 << (kShift - 1);
        if (raw >= 0) return (raw + half) >> kShift;
        return static_cast<int>(((-static_cast<int64_t>(raw)) + half) >> kShift) * -1;
    }

    // Floor toward -inf.
    int floorInt() const { return raw >> kShift; }

    constexpr Fixed operator-() const { return Fixed{-raw}; }
    constexpr Fixed operator+(Fixed o) const { return Fixed{raw + o.raw}; }
    constexpr Fixed operator-(Fixed o) const { return Fixed{raw - o.raw}; }
    constexpr Fixed operator*(Fixed o) const {
        return Fixed{static_cast<int32_t>((static_cast<int64_t>(raw) * o.raw) >> kShift)};
    }
    Fixed operator/(Fixed o) const {
        return Fixed{static_cast<int32_t>((static_cast<int64_t>(raw) << kShift) / o.raw)};
    }

    constexpr bool operator<(Fixed o) const { return raw < o.raw; }
    constexpr bool operator>(Fixed o) const { return raw > o.raw; }
    constexpr bool operator==(Fixed o) const { return raw == o.raw; }
    constexpr bool operator!=(Fixed o) const { return raw != o.raw; }
    constexpr bool operator<=(Fixed o) const { return raw <= o.raw; }
    constexpr bool operator>=(Fixed o) const { return raw >= o.raw; }

    static constexpr Fixed clamp(Fixed v, Fixed lo, Fixed hi) {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    // "-1.250000" style — presentation only, never fed back into the sim.
    std::string toString() const {
        const bool neg = raw < 0;
        const int64_t a = neg ? -static_cast<int64_t>(raw) : static_cast<int64_t>(raw);
        const int64_t whole = a >> kShift;
        const int64_t fracRaw = a - (whole << kShift);
        const int64_t micro = (fracRaw * 1000000 + (int64_t{1} << (kShift - 1))) >> kShift;
        std::string s = neg ? "-" : "";
        s += std::to_string(whole) + ".";
        std::string d = std::to_string(micro);
        while (d.size() < 6) d.insert(d.begin(), '0');
        s += d;
        return s;
    }
};

} // namespace ins
