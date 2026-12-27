// Intel Indeo Video Interactive 5 ("IV50"), the codec of the game's films, decoded without Intel's DLL. Our own code,
// after the description FFmpeg's decoder gives of the bitstream (THIRD_PARTY.md). All nine films consist of key frames
// only, with one band per plane and one tile; that is what this reads, anything else is an error.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace rr {

// Planes row by row from the top; the two colour planes have one value per 4x4 pixels, rounded up.
struct Yuv410 {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> y, u, v;
    int chroma_width() const { return (width + 3) / 4; }
    int chroma_height() const { return (height + 3) / 4; }
};

// Decodes one frame into picture, which an empty frame and a broken one leave as it was. Throws std::runtime_error.
void decode_indeo5(const uint8_t* data, size_t size, Yuv410& picture);

}  // namespace rr
