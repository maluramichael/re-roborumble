#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/image.h"

namespace rr {

// RGB PNG without compression (stored deflate blocks): for -shot and test pictures, no zlib needed.
std::vector<uint8_t> encode_png(const Image& image);
bool write_png(const std::wstring& path, const Image& image);

}  // namespace rr
