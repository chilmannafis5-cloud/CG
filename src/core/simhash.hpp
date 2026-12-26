#pragma once
// Deterministic state hashing (FNV-1a 64-bit).
//
// Extracted from REVEREND INSANITY GAME's sim/world.cpp Hasher/stateHash(),
// adapted as a reusable engine system. Any simulation class can feed its
// fields into SimHasher to produce a bit-stable fingerprint of its state.
//
// Use cases:
//   * Smoke tests: same seed + same actions -> identical stateHash.
//   * Replay / save verification: compare hash before and after.
//   * Determinism regression: hash must not change when only rendering changes.

#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>

namespace re {

// FNV-1a 64-bit hasher over raw bytes. No heap allocation, no dependencies.
struct SimHasher {
    uint64_t h = 1469598103934665603ULL;

    void bytes(const void* p, size_t n) {
        const auto* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) {
            h ^= b[i];
            h *= 1099511628211ULL;
        }
    }

    // Hash a trivially-copyable value (int, float, enum, struct of scalars).
    template <typename T>
    void val(const T& v) {
        static_assert(std::is_trivially_copyable_v<T>,
                      "SimHasher::val requires a trivially copyable type");
        bytes(&v, sizeof(v));
    }

    // Hash a null-terminated string (length-prefixed so "ab" != "a" + "b").
    void str(const std::string& s) {
        val(static_cast<uint32_t>(s.size()));
        bytes(s.data(), s.size());
    }

    // Hash a vector of trivially-copyable elements (length-prefixed).
    template <typename T>
    void vec(const std::vector<T>& v) {
        static_assert(std::is_trivially_copyable_v<T>,
                      "SimHasher::vec requires trivially copyable elements");
        val(static_cast<uint32_t>(v.size()));
        for (const T& e : v) val(e);
    }

    uint64_t finish() const { return h; }
};

}  // namespace re