#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "re/png.h"

namespace rr {

// Pixels as 0xAARRGGBB, row by row from the top.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels;
    std::vector<uint32_t> palette;  // the colours a smaller version of the picture may take; empty: any
};

inline bool write_png(const std::string& utf8_path, const Image& image) {
    return re::write_png(utf8_path, image.pixels.data(), image.width, image.height);
}

}  // namespace rr
