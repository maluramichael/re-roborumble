// The 2D pictures: .tga (true colour, uncompressed) and .pcx (256 colours, run length packed). The result is opaque;
// whoever draws it picks the colour that is see-through.
#pragma once
#include <cstdint>
#include <vector>

#include "gfx/image.h"

namespace rr {

// Both throw std::runtime_error on a file they cannot read.
Image decode_tga(const std::vector<uint8_t>& data);
Image decode_pcx(const std::vector<uint8_t>& data);

// Alpha 0 for every pixel of this colour (0xRRGGBB).
void make_transparent(Image& image, uint32_t colour);

}  // namespace rr
