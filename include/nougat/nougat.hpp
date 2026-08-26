#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace nougat {

using Sample = float;
using VoiceId = std::uint32_t;

struct StereoFrame {
    Sample left = 0.0f;
    Sample right = 0.0f;
};

struct EngineConfig {
    std::uint32_t sample_rate = 48'000;
    std::size_t max_voices = 32;
    Sample master_gain = 0.8f;
};

struct VoiceParams {
    Sample gain = 1.0f;
    Sample pan = 0.0f;
    bool loop = false;
    float fade_in_seconds = 0.0f;
    float fade_out_seconds = 0.0f;
};

class Voice {
public:
    VoiceId id() const noexcept;
    bool playing() const noexcept;
    void stop() noexcept; // Uses VoiceParams::fade_out_seconds when configured.
    void set_gain(Sample gain) noexcept;
    void set_pan(Sample pan) noexcept;

private:
    friend class Engine;
    struct State;
    explicit Voice(std::shared_ptr<State> state) noexcept;
    std::shared_ptr<State> state_;
};

class Engine {
public:
    explicit Engine(EngineConfig config = {});
    ~Engine();

    Engine(Engine&&) noexcept;
    Engine& operator=(Engine&&) noexcept;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    const EngineConfig& config() const noexcept;
    void set_master_gain(Sample gain) noexcept;

    std::shared_ptr<Voice> play(std::span<const Sample> mono_samples,
                                VoiceParams params = {});
    std::shared_ptr<Voice> play_sine(float frequency_hz, float duration_seconds,
                                     VoiceParams params = {});

    void stop_all() noexcept;
    std::size_t active_voice_count() const noexcept;

    // Interleaved stereo output. The buffer is cleared before mixing.
    void render(std::span<StereoFrame> output) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nougat
