#pragma once
#include <cstdint>
#include <vector>

namespace rr {

// Pixels as 0xAARRGGBB, row by row from the top.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels;
    std::vector<uint32_t> palette;  // the colours a smaller version of the picture may take; empty: any
};

}  // namespace rr
