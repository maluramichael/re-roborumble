// Sounds that overlap, as the original mixes them: PlaySound knows only one at a time.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace rr {

// The two chunks of a .wav file in memory. Both are empty if it is not a wave file of plain samples.
struct Sample {
    const uint8_t* format = nullptr;
    size_t format_size = 0;
    const uint8_t* data = nullptr;
    size_t size = 0;
};
Sample parse_wav(const std::vector<uint8_t>& file);

class Voices {
public:
    Voices();
    ~Voices();
    // Starts the .wav beside what still plays; with all voices taken the oldest gives way. `wav` has to stay as long
    // as the Voices do. False if it is no wave file or there is nothing to play it on.
    bool play(const std::vector<uint8_t>& wav);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// The sound of a film, in place of the one before; an empty one stops it.
void play_film_sound(std::vector<uint8_t> wav);

}  // namespace rr
