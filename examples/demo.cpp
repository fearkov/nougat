#include "nougat/nougat.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

int main() {
    constexpr std::uint32_t sample_rate = 48'000;
    nougat::Engine engine({sample_rate, 8, 0.35f});
    auto bass = engine.play_sine(220.0f, 2.0f, {.gain = 0.35f, .pan = -0.4f,
                                                .fade_in_seconds = 0.02f,
                                                .fade_out_seconds = 0.08f});
    engine.play_sine(440.0f, 2.0f, {.gain = 0.18f, .pan = 0.4f,
                                    .fade_in_seconds = 0.02f,
                                    .fade_out_seconds = 0.08f});

    std::vector<nougat::StereoFrame> frames(sample_rate * 2);
    engine.render(std::span(frames).subspan(0, sample_rate));
    if (bass) bass->stop();
    engine.render(std::span(frames).subspan(sample_rate));

    std::ofstream file("nougat-demo.wav", std::ios::binary);
    const std::uint32_t data_size = static_cast<std::uint32_t>(frames.size() * 2 * sizeof(std::int16_t));
    const std::uint32_t riff_size = 36 + data_size;
    const std::uint16_t channels = 2;
    const std::uint16_t bits = 16;
    const std::uint32_t byte_rate = sample_rate * channels * bits / 8;
    const std::uint16_t block_align = channels * bits / 8;
    file.write("RIFF", 4); file.write(reinterpret_cast<const char*>(&riff_size), 4);
    file.write("WAVEfmt ", 8); const std::uint32_t fmt_size = 16;
    const std::uint16_t pcm = 1;
    file.write(reinterpret_cast<const char*>(&fmt_size), 4); file.write(reinterpret_cast<const char*>(&pcm), 2);
    file.write(reinterpret_cast<const char*>(&channels), 2); file.write(reinterpret_cast<const char*>(&sample_rate), 4);
    file.write(reinterpret_cast<const char*>(&byte_rate), 4); file.write(reinterpret_cast<const char*>(&block_align), 2);
    file.write(reinterpret_cast<const char*>(&bits), 2); file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&data_size), 4);
    for (const auto& frame : frames) {
        const auto to_pcm = [](float sample) { return static_cast<std::int16_t>(sample * 32767.0f); };
        const auto left = to_pcm(frame.left);
        const auto right = to_pcm(frame.right);
        file.write(reinterpret_cast<const char*>(&left), 2);
        file.write(reinterpret_cast<const char*>(&right), 2);
    }
    std::cout << "Rendered " << frames.size() << " frames to nougat-demo.wav\n";
}
