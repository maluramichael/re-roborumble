#include "assets/texture.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace rr {
namespace {

constexpr size_t kYiqTable = 40 * 2;

uint32_t rgb(int r, int g, int b) {
    const auto clamp = [](int v) { return static_cast<uint32_t>(std::min(std::max(v, 0), 255)); };
    return 0xFF000000u | clamp(r) << 16 | clamp(g) << 8 | clamp(b);
}

int s16be(const uint8_t* p) {
    return static_cast<int16_t>(p[0] << 8 | p[1]);
}

}  // namespace

Image decode_3df(const std::vector<uint8_t>& data) {
    size_t pos = 0;
    const auto line = [&] {
        const auto from = data.begin() + static_cast<std::ptrdiff_t>(pos);
        const auto end = std::find(from, data.end(), static_cast<uint8_t>('\n'));
        if (end == data.end()) throw std::runtime_error(".3df: header ends early");
        pos = static_cast<size_t>(end - data.begin()) + 1;
        return std::string(from, end);
    };
    if (line().rfind("3df v", 0) != 0) throw std::runtime_error(".3df: no header");
    const std::string format = line();
    int small = 0, large = 0, aspect_w = 0, aspect_h = 0;
    if (std::sscanf(line().c_str(), "lod range: %d %d", &small, &large) != 2 ||
        std::sscanf(line().c_str(), "aspect ratio: %d %d", &aspect_w, &aspect_h) != 2 || small < 1 || large < small ||
        large > 1024 || aspect_w < 1 || aspect_h < 1 || aspect_w > 8 || aspect_h > 8)
        throw std::runtime_error(".3df: bad size lines");

    const bool yiq = format == "yiq";
    const size_t texel = format == "rgb565" ? 2 : 1;
    if (!yiq && format != "i8" && format != "rgb565") throw std::runtime_error(".3df: unknown format " + format);
    const auto width_of = [&](int lod) { return aspect_w >= aspect_h ? lod : std::max(1, lod * aspect_w / aspect_h); };
    const auto height_of = [&](int lod) { return aspect_h >= aspect_w ? lod : std::max(1, lod * aspect_h / aspect_w); };
    size_t expected = pos + (yiq ? kYiqTable : 0);
    for (int lod = large; lod >= small; lod /= 2) expected += texel * width_of(lod) * height_of(lod);
    // effect/smoke1.3df carries one byte more than its levels need, so longer files pass.
    if (data.size() < expected) throw std::runtime_error(".3df: shorter than its header says");

    Image image{width_of(large), height_of(large), {}};
    image.pixels.resize(static_cast<size_t>(image.width) * image.height);
    const uint8_t* table = data.data() + pos;
    const uint8_t* in = table + (yiq ? kYiqTable : 0);
    // A yiq texel is an index: 4 bits of brightness, 2 of I, 2 of Q.
    for (int n = 0; yiq && n < 256; ++n) {
        const int luma = s16be(table + (n >> 4) * 2);
        const uint8_t* ci = table + 32 + ((n >> 2) & 3) * 6;
        const uint8_t* cq = table + 56 + (n & 3) * 6;
        image.palette.push_back(rgb(luma + s16be(ci) + s16be(cq), luma + s16be(ci + 2) + s16be(cq + 2),
                                    luma + s16be(ci + 4) + s16be(cq + 4)));
    }
    for (size_t i = 0; i < image.pixels.size(); ++i) {
        if (yiq) {
            image.pixels[i] = image.palette[in[i]];
        } else if (texel == 1) {
            image.pixels[i] = rgb(in[i], in[i], in[i]);
        } else {
            const int v = in[i * 2] << 8 | in[i * 2 + 1];
            const int r = v >> 11, g = (v >> 5) & 63, b = v & 31;
            image.pixels[i] = rgb(r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2);
        }
    }
    return image;
}

}  // namespace rr
