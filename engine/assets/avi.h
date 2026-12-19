// The game's films: AVI files with one video stream (Indeo 5) and one stream of PCM sound.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace rr {

struct Avi {
    struct Chunk {
        size_t offset, size;  // in data
    };
    std::vector<uint8_t> data;  // the whole file
    int width = 0, height = 0;
    int rate = 0, scale = 1;    // rate / scale pictures a second
    std::vector<Chunk> frames;  // in the order shown
    int sample_rate = 0, channels = 0, bits = 0;
    std::vector<uint8_t> sound;  // PCM, the chunks joined
};

// Throws std::runtime_error on a file that is not such an AVI.
Avi read_avi(std::vector<uint8_t> data);

}  // namespace rr
