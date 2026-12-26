#pragma once
// Procedural audio: every sound is synthesized into a small PCM wave at
// startup. Zero audio files, zero third-party audio dependencies.

#include <cstdint>
#include <vector>

#include "raylib.h"

namespace re {

enum class Sfx : uint8_t {
    Slash,
    Hit,
    Cast,
    Pickup,
    Dodge,
    Hurt,
    Altar,
    Deny,
    Victory,
    Defeat,
    Click,
    Count
};

class SoundBank {
public:
    bool init();
    void shutdown();
    void play(Sfx id, float volume = 1.0f, float pitch = 1.0f);
    bool ready() const { return ready_; }

private:
    Sound sounds_[static_cast<int>(Sfx::Count)]{};
    bool ready_ = false;
};

}  // namespace re
