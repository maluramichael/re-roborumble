#include "game/screenshot.h"

#include <cstdio>
#include <vector>

#include "re/file.h"

namespace rr {

std::string save_screenshot(const std::string& folder, const Image& picture) {
    constexpr int kNames = 100000;  // of five digits
    char name[16];
    std::string path;
    for (int i = 0; i < kNames; ++i) {
        std::snprintf(name, sizeof(name), "ref%05d.tga", i);
        path = folder + "/" + name;
        if (!re::file_exists(re::native_path(path))) break;
        if (i + 1 == kNames) return {};
    }
    // Type 2: true colour, unpacked. 0x20: the first row is the top one.
    std::vector<uint8_t> bytes(18, 0);
    bytes[2] = 2;
    bytes[12] = static_cast<uint8_t>(picture.width & 255), bytes[13] = static_cast<uint8_t>(picture.width >> 8);
    bytes[14] = static_cast<uint8_t>(picture.height & 255), bytes[15] = static_cast<uint8_t>(picture.height >> 8);
    bytes[16] = 24, bytes[17] = 0x20;
    bytes.reserve(bytes.size() + picture.pixels.size() * 3);
    for (const uint32_t pixel : picture.pixels)
        for (int shift = 0; shift < 24; shift += 8) bytes.push_back(static_cast<uint8_t>(pixel >> shift & 255));
    return re::write_file(re::native_path(path), bytes) ? name : std::string();
}

}  // namespace rr
