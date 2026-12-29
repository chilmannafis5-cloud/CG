#pragma once
// Deterministic versioned binary snapshot writer & reader (pure C++17).
// Adapted from Ve-eng's snapshot.hpp: little-endian payload with 64-bit
// SimHasher integrity checksum. Zero raylib, window, or OS dependencies.

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core/simhash.hpp"

namespace re {

class SnapshotWriter {
public:
    static constexpr uint32_t kMagic = 0x5245534EU;  // 'RESN'

    explicit SnapshotWriter(uint32_t schemaVersion = 1u) {
        writeU32(kMagic);
        writeU32(schemaVersion);
    }

    void writeU32(uint32_t v) {
        bytes_.push_back(static_cast<uint8_t>(v & 0xFFu));
        bytes_.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
        bytes_.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
        bytes_.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
    }

    void writeI32(int32_t v) { writeU32(static_cast<uint32_t>(v)); }

    void writeU64(uint64_t v) {
        writeU32(static_cast<uint32_t>(v & 0xFFFFFFFFULL));
        writeU32(static_cast<uint32_t>((v >> 32) & 0xFFFFFFFFULL));
    }

    void writeF32(float v) {
        if (v == 0.0f) v = 0.0f;
        uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        writeU32(bits);
    }

    void writeF64(double v) {
        if (v == 0.0) v = 0.0;
        uint64_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        writeU64(bits);
    }

    void writeString(const std::string& s) {
        const uint32_t len = static_cast<uint32_t>(s.size() > 256u ? 256u : s.size());
        writeU32(len);
        for (uint32_t i = 0; i < len; ++i) {
            bytes_.push_back(static_cast<uint8_t>(s[i]));
        }
    }

    std::vector<uint8_t> finalize() {
        SimHasher h;
        for (uint8_t b : bytes_) h.val(static_cast<uint32_t>(b));
        writeU64(h.finish());
        return bytes_;
    }

private:
    std::vector<uint8_t> bytes_;
};

class SnapshotReader {
public:
    explicit SnapshotReader(const std::vector<uint8_t>& buffer) : bytes_(buffer) {
        if (bytes_.size() < 16u) {
            ok_ = false;
            return;
        }
        const size_t payloadLen = bytes_.size() - 8u;
        SimHasher h;
        for (size_t i = 0; i < payloadLen; ++i) h.val(static_cast<uint32_t>(bytes_[i]));
        const uint64_t expected = h.finish();

        offset_ = payloadLen;
        const uint64_t stored = readU64();
        offset_ = 0u;
        if (!ok_ || stored != expected) {
            ok_ = false;
            return;
        }
        payloadEnd_ = payloadLen;

        const uint32_t magic = readU32();
        schemaVersion_ = readU32();
        if (magic != SnapshotWriter::kMagic) {
            ok_ = false;
        }
    }

    bool ok() const { return ok_; }
    uint32_t schemaVersion() const { return schemaVersion_; }

    uint32_t readU32() {
        const size_t limit = (payloadEnd_ == 0u) ? bytes_.size() : payloadEnd_;
        if (!ok_ || offset_ + 4u > limit) {
            ok_ = false;
            return 0u;
        }
        const uint32_t v = static_cast<uint32_t>(bytes_[offset_]) |
                           (static_cast<uint32_t>(bytes_[offset_ + 1u]) << 8) |
                           (static_cast<uint32_t>(bytes_[offset_ + 2u]) << 16) |
                           (static_cast<uint32_t>(bytes_[offset_ + 3u]) << 24);
        offset_ += 4u;
        return v;
    }

    int32_t readI32() { return static_cast<int32_t>(readU32()); }

    uint64_t readU64() {
        const size_t limit = (payloadEnd_ == 0u) ? bytes_.size() : payloadEnd_;
        if (!ok_ || offset_ + 8u > limit) {
            ok_ = false;
            return 0ULL;
        }
        const uint64_t lo = static_cast<uint64_t>(bytes_[offset_]) |
                            (static_cast<uint64_t>(bytes_[offset_ + 1u]) << 8) |
                            (static_cast<uint64_t>(bytes_[offset_ + 2u]) << 16) |
                            (static_cast<uint64_t>(bytes_[offset_ + 3u]) << 24);
        const uint64_t hi = static_cast<uint64_t>(bytes_[offset_ + 4u]) |
                            (static_cast<uint64_t>(bytes_[offset_ + 5u]) << 8) |
                            (static_cast<uint64_t>(bytes_[offset_ + 6u]) << 16) |
                            (static_cast<uint64_t>(bytes_[offset_ + 7u]) << 24);
        offset_ += 8u;
        return lo | (hi << 32);
    }

    float readF32() {
        const uint32_t bits = readU32();
        float out = 0.0f;
        std::memcpy(&out, &bits, sizeof(out));
        return out;
    }

    double readF64() {
        const uint64_t bits = readU64();
        double out = 0.0;
        std::memcpy(&out, &bits, sizeof(out));
        return out;
    }

    std::string readString() {
        const uint32_t len = readU32();
        const size_t limit = (payloadEnd_ == 0u) ? bytes_.size() : payloadEnd_;
        if (!ok_ || len > 256u || offset_ + static_cast<size_t>(len) > limit) {
            ok_ = false;
            return {};
        }
        std::string s;
        s.reserve(len);
        for (uint32_t i = 0; i < len; ++i) {
            s.push_back(static_cast<char>(bytes_[offset_ + i]));
        }
        offset_ += static_cast<size_t>(len);
        return s;
    }

private:
    const std::vector<uint8_t>& bytes_;
    size_t offset_ = 0u;
    size_t payloadEnd_ = 0u;
    uint32_t schemaVersion_ = 0u;
    bool ok_ = true;
};

}  // namespace re
