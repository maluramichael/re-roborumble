// The .wav files of the game. What is mixed (mixer.h) reaches the ear through re::AudioOutput (anvil).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rr {

constexpr uint32_t kMaxSampleRate = 192000;

// The two chunks of a .wav file in memory. Both are empty if it is not a wave file of plain samples.
struct Sample {
    const uint8_t* format = nullptr;
    size_t format_size = 0;
    const uint8_t* data = nullptr;
    size_t size = 0;
};
Sample parse_wav(const std::vector<uint8_t>& file);
// Loudest sample of 16 bit sound, 0 to 32768.
int peak_of(const Sample& sample);

}  // namespace rr
