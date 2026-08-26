# nougat

A small, low-level game audio engine in C++20.

`nougat` is a dependency-free, pull-based stereo mixer. It owns voice state and produces PCM frames; your platform layer can send those frames to ALSA, SDL, WASAPI, CoreAudio, or another audio device.

## Build the demo

```sh
g++ -std=c++20 -O2 -Wall -Wextra -pedantic -Iinclude src/nougat.cpp examples/demo.cpp -o nougat-demo
./nougat-demo
```

The demo writes `nougat-demo.wav`, mixing two sine-wave voices with independent gain, pan, and click-free fade-in settings.

## Embed it

```cpp
nougat::Engine audio({48000, 32, 0.8f});
auto voice = audio.play_sine(440.0f, 0.25f, {.gain = 0.5f, .pan = -0.2f,
											 .fade_in_seconds = 0.01f,
											 .fade_out_seconds = 0.05f});
voice->stop(); // Fades out instead of cutting abruptly.

std::vector<nougat::StereoFrame> output(512);
audio.render(output); // send output to your device callback
```

For a production backend, call `render` from the device callback and keep game-thread calls such as `play` outside that callback. The current reference mixer is intentionally simple and uses a mutex at the engine boundary.
