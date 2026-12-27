// The .wav files of the game and the way of what is mixed (mixer.h) to the ear.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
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

// The sound device: it pulls 16 bit stereo pairs at `rate` from `render`, which runs on a thread of its own. In
// background mode or without a device nothing is heard, but the samples are pulled all the same, at the pace of the
// clock.
class SoundOutput {
public:
    using Render = std::function<void(int16_t* out, size_t pairs)>;
    SoundOutput(int rate, Render render);
    ~SoundOutput();  // render does not run any more
    SoundOutput(const SoundOutput&) = delete;
    SoundOutput& operator=(const SoundOutput&) = delete;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rr
