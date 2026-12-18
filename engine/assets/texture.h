// 3dfx .3df textures: four text lines (version, format, "lod range: small large", "aspect ratio: w h"), for "yiq" a
// table of 16 luma values and 4 I and 4 Q colour triples (int16, big endian), then the mip levels from large to small.
#pragma once
#include <cstdint>
#include <vector>

#include "gfx/image.h"

namespace rr {

// Largest mip level. Formats used by the game: yiq, i8, rgb565. Throws std::runtime_error on anything else or on a
// file shorter than the header says.
Image decode_3df(const std::vector<uint8_t>& data);

}  // namespace rr
