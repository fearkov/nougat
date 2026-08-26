#include "nougat/nougat.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <utility>

namespace nougat {

namespace {
constexpr float pi = 3.14159265358979323846f;

Sample clamp_gain(Sample value) noexcept { return std::max(0.0f, value); }
Sample clamp_pan(Sample value) noexcept { return std::clamp(value, -1.0f, 1.0f); }
} // namespace

struct Voice::State {
    VoiceId id = 0;
    std::vector<Sample> samples;
    VoiceParams params;
    std::atomic<std::size_t> cursor = 0;
    std::atomic<bool> playing = true;
    std::size_t fade_in_frames = 0;
    std::size_t fade_out_frames = 0;
    std::size_t envelope_cursor = 0;
    std::size_t release_remaining = 0;
    bool stopping = false;
};

Voice::Voice(std::shared_ptr<State> state) noexcept : state_(std::move(state)) {}
VoiceId Voice::id() const noexcept { return state_->id; }
bool Voice::playing() const noexcept { return state_->playing.load(); }
void Voice::stop() noexcept {
    if (state_->fade_out_frames == 0) {
        state_->playing.store(false);
        return;
    }
    state_->stopping = true;
    state_->release_remaining = state_->fade_out_frames;
}
void Voice::set_gain(Sample gain) noexcept { state_->params.gain = clamp_gain(gain); }
void Voice::set_pan(Sample pan) noexcept { state_->params.pan = clamp_pan(pan); }

struct Engine::Impl {
    explicit Impl(EngineConfig value) : config(value) {}

    EngineConfig config;
    std::vector<std::shared_ptr<Voice::State>> voices;
    VoiceId next_id = 1;
    mutable std::mutex mutex;
};

Engine::Engine(EngineConfig config) : impl_(std::make_unique<Impl>(config)) {
    impl_->config.sample_rate = std::max<std::uint32_t>(1, config.sample_rate);
    impl_->config.max_voices = std::max<std::size_t>(1, config.max_voices);
    impl_->config.master_gain = clamp_gain(config.master_gain);
}
Engine::~Engine() = default;
Engine::Engine(Engine&&) noexcept = default;
Engine& Engine::operator=(Engine&&) noexcept = default;
const EngineConfig& Engine::config() const noexcept { return impl_->config; }
void Engine::set_master_gain(Sample gain) noexcept { impl_->config.master_gain = clamp_gain(gain); }

std::shared_ptr<Voice> Engine::play(std::span<const Sample> mono_samples, VoiceParams params) {
    if (mono_samples.empty()) return {};
    std::scoped_lock lock(impl_->mutex);
    if (impl_->voices.size() >= impl_->config.max_voices) return {};

    auto state = std::make_shared<Voice::State>();
    state->id = impl_->next_id++;
    state->samples.assign(mono_samples.begin(), mono_samples.end());
    state->params.gain = clamp_gain(params.gain);
    state->params.pan = clamp_pan(params.pan);
    state->params.loop = params.loop;
    state->params.fade_in_seconds = std::max(0.0f, params.fade_in_seconds);
    state->params.fade_out_seconds = std::max(0.0f, params.fade_out_seconds);
    state->fade_in_frames = static_cast<std::size_t>(state->params.fade_in_seconds * impl_->config.sample_rate);
    state->fade_out_frames = static_cast<std::size_t>(state->params.fade_out_seconds * impl_->config.sample_rate);
    impl_->voices.push_back(state);
    return std::shared_ptr<Voice>(new Voice(std::move(state)));
}

std::shared_ptr<Voice> Engine::play_sine(float frequency_hz, float duration_seconds,
                                         VoiceParams params) {
    if (frequency_hz <= 0.0f || duration_seconds <= 0.0f) return {};
    const auto count = static_cast<std::size_t>(duration_seconds * impl_->config.sample_rate);
    std::vector<Sample> samples(std::max<std::size_t>(1, count));
    const auto phase_step = 2.0f * pi * frequency_hz / impl_->config.sample_rate;
    for (std::size_t index = 0; index < samples.size(); ++index)
        samples[index] = std::sin(phase_step * static_cast<float>(index));
    return play(samples, params);
}

void Engine::stop_all() noexcept {
    std::scoped_lock lock(impl_->mutex);
    for (const auto& voice : impl_->voices) voice->playing.store(false);
}

std::size_t Engine::active_voice_count() const noexcept {
    std::scoped_lock lock(impl_->mutex);
    return static_cast<std::size_t>(std::count_if(impl_->voices.begin(), impl_->voices.end(),
        [](const auto& voice) { return voice->playing.load(); }));
}

void Engine::render(std::span<StereoFrame> output) noexcept {
    std::fill(output.begin(), output.end(), StereoFrame{});
    std::scoped_lock lock(impl_->mutex);
    for (auto& voice : impl_->voices) {
        if (!voice->playing.load()) continue;
        const auto gain = clamp_gain(voice->params.gain) * impl_->config.master_gain;
        const auto pan = clamp_pan(voice->params.pan);
        const auto left = gain * (pan <= 0.0f ? 1.0f : 1.0f - pan);
        const auto right = gain * (pan >= 0.0f ? 1.0f : 1.0f + pan);
        auto cursor = voice->cursor.load();
        for (auto& frame : output) {
            if (cursor >= voice->samples.size()) {
                if (!voice->params.loop) { voice->playing.store(false); break; }
                cursor = 0;
            }
            auto envelope = 1.0f;
            if (voice->fade_in_frames > 0 && voice->envelope_cursor < voice->fade_in_frames)
                envelope = static_cast<float>(voice->envelope_cursor + 1) / voice->fade_in_frames;
            if (voice->stopping) {
                envelope *= static_cast<float>(voice->release_remaining - 1) / voice->fade_out_frames;
                if (--voice->release_remaining == 0) voice->playing.store(false);
            }
            const auto sample = voice->samples[cursor++];
            frame.left += sample * left * envelope;
            frame.right += sample * right * envelope;
            ++voice->envelope_cursor;
            if (!voice->playing.load()) break;
        }
        voice->cursor.store(cursor);
    }
    impl_->voices.erase(std::remove_if(impl_->voices.begin(), impl_->voices.end(),
        [](const auto& voice) { return !voice->playing.load(); }), impl_->voices.end());
}

} // namespace nougat
