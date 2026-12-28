// The key D of a mission (rr_soft.exe 0x4048a2): the picture on screen goes into ref%05d.tga.
#pragma once
#include <string>

#include "gfx/image.h"

namespace rr {

// Writes picture as an uncompressed 24 bit TGA under the first ref%05d.tga the folder does not have yet. Returns that
// name, empty if it could not be written.
std::string save_screenshot(const std::wstring& folder, const Image& picture);

}  // namespace rr
