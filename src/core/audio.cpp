#include "core/audio.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

#include "core/math.hpp"

namespace re {
namespace {

constexpr int kSampleRate = 44100;

struct Wavegen {
    double phase = 0.0;
    double noiseState = 0.1234567;
    float noise() {
        noiseState = std::fmod(noiseState * 9301.0 + 49297.0, 233280.0);
        return static_cast<float>(noiseState / 233280.0 * 2.0 - 1.0);
    }
};

template <typename Fn>
std::vector<float> synth(float seconds, Fn fn) {
    const int n = static_cast<int>(seconds * kSampleRate);
    std::vector<float> out(static_cast<size_t>(n), 0.0f);
    Wavegen wg;
    const double dt = 1.0 / kSampleRate;
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i * dt);
        const float u = static_cast<float>(i) / static_cast<float>(std::max(1, n - 1));
        out[static_cast<size_t>(i)] = fn(t, u, wg, dt);
    }
    return out;
}

float envelope(float u, float attack, float release) {
    if (u < attack) return u / attack;
    if (u > 1.0f - release) return (1.0f - u) / release;
    return 1.0f;
}

Sound makeSound(const std::vector<float>& samples) {
    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(samples.size());
    wave.sampleRate = kSampleRate;
    wave.sampleSize = 32;
    wave.channels = 1;
    wave.data = const_cast<float*>(samples.data());
    return LoadSoundFromWave(wave);
}

float sine(double phase) { return static_cast<float>(std::sin(phase)); }

}  // namespace

bool SoundBank::init() {
    if (ready_) return true;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        ready_ = false;
        return false;
    }
    SetMasterVolume(0.55f);

    // Slash: filtered noise swept by a falling blade tone.
    sounds_[static_cast<int>(Sfx::Slash)] = makeSound(synth(0.20f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t;
        static double ph = 0.0;
        if (u < 0.001f) ph = 0.0;
        const float f = lerpf(1050.0f, 280.0f, u * u);
        ph += TAU * f * dt;
        static float smoothNoise = 0.0f;
        smoothNoise += (wg.noise() - smoothNoise) * 0.35f;
        return (sine(ph) * 0.34f + smoothNoise * 0.35f) * envelope(u, 0.02f, 0.55f) * std::exp(-2.0f * u);
    }));

    // Hit: low body + a short noisy crack.
    sounds_[static_cast<int>(Sfx::Hit)] = makeSound(synth(0.18f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t;
        static double ph = 0.0;
        if (u < 0.001f) ph = 0.0;
        const float f = lerpf(185.0f, 62.0f, u);
        ph += TAU * f * dt;
        const float crack = wg.noise() * std::exp(-24.0f * u);
        return (sine(ph) * 0.8f + crack * 0.35f) * std::exp(-5.5f * u);
    }));

    // Cast: airy rising spell whoosh with a bell at the end.
    sounds_[static_cast<int>(Sfx::Cast)] = makeSound(synth(0.36f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)wg;
        static double ph = 0.0;
        static double ph2 = 0.0;
        if (u < 0.001f) { ph = 0.0; ph2 = 0.0; }
        const float f = lerpf(420.0f, 1180.0f, easeOutCubic(u));
        ph += TAU * f * dt;
        ph2 += TAU * (f * 1.502f) * dt;
        const float bell = sine(ph2) * 0.22f * smoothstep(0.45f, 0.8f, u);
        return (sine(ph) * 0.35f + bell) * envelope(u, 0.08f, 0.45f);
    }));

    // Pickup: two soft bell partials.
    sounds_[static_cast<int>(Sfx::Pickup)] = makeSound(synth(0.34f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)wg;
        static double ph = 0.0, ph2 = 0.0, ph3 = 0.0;
        if (u < 0.001f) { ph = ph2 = ph3 = 0.0; }
        ph += TAU * 880.0f * dt;
        ph2 += TAU * 1318.5f * dt;
        ph3 += TAU * 1760.0f * dt;
        const float env = std::exp(-6.0f * u);
        return (sine(ph) * 0.38f + sine(ph2) * 0.22f * smoothstep(0.04f, 0.15f, u) +
                sine(ph3) * 0.10f * smoothstep(0.1f, 0.25f, u)) * env * 0.9f;
    }));

    // Dodge: quick cloth/air whoosh.
    sounds_[static_cast<int>(Sfx::Dodge)] = makeSound(synth(0.24f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)dt;
        static float a = 0.0f, b = 0.0f;
        if (u < 0.001f) { a = b = 0.0f; }
        const float n = wg.noise();
        const float cutoff = lerpf(0.08f, 0.35f, std::sin(PI * u));
        a += (n - a) * cutoff;
        b += (a - b) * cutoff;
        return (a * 0.75f + b * 0.5f) * std::sin(PI * u) * 1.3f;
    }));

    // Hurt: short dissonant thud.
    sounds_[static_cast<int>(Sfx::Hurt)] = makeSound(synth(0.28f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t;
        static double ph = 0.0, ph2 = 0.0;
        if (u < 0.001f) { ph = ph2 = 0.0; }
        const float f = lerpf(220.0f, 88.0f, u);
        ph += TAU * f * dt;
        ph2 += TAU * f * 1.414f * dt;
        const float growl = (sine(ph) + sine(ph2) * 0.45f) * 0.55f;
        return (growl + wg.noise() * 0.15f) * std::exp(-4.5f * u) * envelope(u, 0.015f, 0.4f);
    }));

    // Altar: warm three-note chime.
    sounds_[static_cast<int>(Sfx::Altar)] = makeSound(synth(0.9f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)wg;
        static double p0 = 0.0, p1 = 0.0, p2 = 0.0;
        if (u < 0.001f) { p0 = p1 = p2 = 0.0; }
        p0 += TAU * 440.0f * dt;
        p1 += TAU * 659.25f * dt;
        p2 += TAU * 880.0f * dt;
        return (sine(p0) * 0.32f + sine(p1) * 0.26f * smoothstep(0.05f, 0.25f, u) +
                sine(p2) * 0.22f * smoothstep(0.15f, 0.4f, u)) * std::exp(-2.6f * u) * 0.9f;
    }));

    // Deny: two soft wooden ticks.
    sounds_[static_cast<int>(Sfx::Deny)] = makeSound(synth(0.20f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)wg;
        static double ph = 0.0;
        if (u < 0.001f) ph = 0.0;
        ph += TAU * 190.0f * dt;
        const float gate = u < 0.42f ? 1.0f : 0.0f;
        const float env = std::exp(-18.0f * std::fmod(u, 0.5f) * 2.0f);
        return sine(ph) * env * gate * 0.55f;
    }));

    // Victory: rising pentatonic phrase.
    sounds_[static_cast<int>(Sfx::Victory)] = makeSound(synth(1.45f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)wg;
        const int note = std::min(4, static_cast<int>(u * 5.0f));
        const float freqs[5] = {440.0f, 554.37f, 659.25f, 880.0f, 1108.73f};
        static double ph = 0.0;
        static int lastNote = -1;
        if (note != lastNote) { ph = 0.0; lastNote = note; }
        ph += TAU * freqs[note] * dt;
        const float local = u * 5.0f - static_cast<float>(note);
        const float env = std::exp(-2.2f * u) * envelope(u, 0.02f, 0.25f) *
                          (0.35f + 0.65f * std::exp(-4.0f * local));
        return (sine(ph) + sine(ph * 2.0) * 0.22f) * env * 0.42f;
    }));

    // Defeat: falling low phrase.
    sounds_[static_cast<int>(Sfx::Defeat)] = makeSound(synth(1.3f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)wg;
        const int note = std::min(3, static_cast<int>(u * 4.0f));
        const float freqs[4] = {329.63f, 293.66f, 246.94f, 164.81f};
        static double ph = 0.0;
        static int lastNote = -1;
        if (note != lastNote) { ph = 0.0; lastNote = note; }
        ph += TAU * freqs[note] * dt;
        const float local = u * 4.0f - static_cast<float>(note);
        const float env = envelope(u, 0.02f, 0.2f) * (0.4f + 0.6f * std::exp(-2.5f * local));
        return (sine(ph) + sine(ph * 0.5) * 0.3f) * env * 0.4f;
    }));

    // Click: tiny UI tick.
    sounds_[static_cast<int>(Sfx::Click)] = makeSound(synth(0.06f, [](float t, float u, Wavegen& wg, double dt) {
        (void)t; (void)wg;
        static double ph = 0.0;
        if (u < 0.001f) ph = 0.0;
        ph += TAU * 760.0f * dt;
        return sine(ph) * std::exp(-40.0f * u) * 0.5f;
    }));

    ready_ = true;
    return true;
}

void SoundBank::shutdown() {
    if (!ready_) return;
    for (Sound& s : sounds_) UnloadSound(s);
    CloseAudioDevice();
    ready_ = false;
}

void SoundBank::play(Sfx id, float volume, float pitch) {
    if (!ready_) return;
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(Sfx::Count)) return;
    SetSoundVolume(sounds_[idx], clamp01(volume));
    SetSoundPitch(sounds_[idx], pitch);
    PlaySound(sounds_[idx]);
}

}  // namespace re
