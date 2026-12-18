#pragma once
#include <cstdint>
#include <vector>

namespace rr {

// Pixels as 0xAARRGGBB, row by row from the top.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels;
};

}  // namespace rr
