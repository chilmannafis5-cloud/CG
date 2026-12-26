#pragma once

#include <cstddef>
#include <cstdint>

// Stable domain identifiers. Zero is reserved for "none".
using CharacterId = std::uint32_t;
using FactionId = std::uint32_t;
using ItemId = std::uint32_t;
using TalentId = std::uint32_t;
using TechniqueId = std::uint32_t;
using StatusEffectId = std::uint32_t;

inline constexpr std::uint32_t kInvalidGameplayId = 0;

// Shared elemental vocabulary used by talents, techniques, weapons, and
// cultivation methods. Keeping it in one place prevents parallel element
// enums from drifting apart as new systems are added.
enum class ElementId : std::uint8_t {
    Neutral = 0,
    Metal,
    Wood,
    Water,
    Fire,
    Earth,
    Wind,
    Thunder,
    Ice,
    Light,
    Dark,
    Count
};

inline constexpr std::size_t kElementCount = static_cast<std::size_t>(ElementId::Count);

const char* ElementName(ElementId element);
