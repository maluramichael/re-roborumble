#include "game/screenshot.h"

#include <cstdio>
#include <fstream>
#include <vector>

#include "platform/files.h"

namespace rr {

std::string save_screenshot(const std::wstring& folder, const Image& picture) {
    constexpr int kNames = 100000;  // of five digits
    char name[16];
    std::wstring path;
    for (int i = 0; i < kNames; ++i) {
        std::snprintf(name, sizeof(name), "ref%05d.tga", i);
        path = folder + L"/" + widen(name);
        if (!file_exists(path)) break;
        if (i + 1 == kNames) return {};
    }
    // Type 2: true colour, unpacked. 0x20: the first row is the top one.
    std::vector<char> bytes(18, 0);
    bytes[2] = 2;
    bytes[12] = static_cast<char>(picture.width & 255), bytes[13] = static_cast<char>(picture.width >> 8);
    bytes[14] = static_cast<char>(picture.height & 255), bytes[15] = static_cast<char>(picture.height >> 8);
    bytes[16] = 24, bytes[17] = 0x20;
    bytes.reserve(bytes.size() + picture.pixels.size() * 3);
    for (const uint32_t pixel : picture.pixels)
        for (int shift = 0; shift < 24; shift += 8) bytes.push_back(static_cast<char>(pixel >> shift & 255));
    std::ofstream out(stream_name(path), std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    return out ? name : std::string();
}

}  // namespace rr
