#include "assets/picture.h"

#include <stdexcept>

namespace rr {
namespace {

int u16(const std::vector<uint8_t>& data, size_t at) {
    return data[at] | data[at + 1] << 8;
}

Image empty(int width, int height) {
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) throw std::runtime_error("picture: bad size");
    return {width, height, std::vector<uint32_t>(static_cast<size_t>(width) * height)};
}

}  // namespace

Image decode_tga(const std::vector<uint8_t>& data) {
    if (data.size() < 18 || data[1] != 0 || data[2] != 2) throw std::runtime_error(".tga: not true colour");
    const int bits = data[16];
    if (bits != 16 && bits != 24 && bits != 32) throw std::runtime_error(".tga: unknown depth");
    Image image = empty(u16(data, 12), u16(data, 14));
    const size_t texel = static_cast<size_t>(bits) / 8;
    size_t at = 18 + static_cast<size_t>(data[0]);
    if (data.size() < at + texel * image.pixels.size()) throw std::runtime_error(".tga: ends early");
    const bool top_down = (data[17] & 0x20) != 0;
    for (int row = 0; row < image.height; ++row) {
        const int y = top_down ? row : image.height - 1 - row;
        for (int x = 0; x < image.width; ++x, at += texel) {
            uint32_t r, g, b;
            if (bits == 16) {
                const int v = u16(data, at);
                r = (v >> 10 & 31) * 255 / 31;
                g = (v >> 5 & 31) * 255 / 31;
                b = (v & 31) * 255 / 31;
            } else {
                b = data[at];
                g = data[at + 1];
                r = data[at + 2];
            }
            image.pixels[static_cast<size_t>(y) * image.width + x] = 0xFF000000u | r << 16 | g << 8 | b;
        }
    }
    return image;
}

Image decode_pcx(const std::vector<uint8_t>& data) {
    if (data.size() < 128 + 769 || data[0] != 10 || data[2] != 1 || data[3] != 8 || data[65] != 1 ||
        data[data.size() - 769] != 12)
        throw std::runtime_error(".pcx: not 256 colours");
    Image image = empty(u16(data, 8) - u16(data, 4) + 1, u16(data, 10) - u16(data, 6) + 1);
    const int stride = u16(data, 66);
    if (stride < image.width) throw std::runtime_error(".pcx: bad line length");
    const size_t palette = data.size() - 768, end = data.size() - 769;
    size_t at = 128;
    int run = 0;
    uint8_t value = 0;
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < stride; ++x, --run) {
            if (run == 0) {
                if (at >= end) throw std::runtime_error(".pcx: ends early");
                value = data[at++];
                run = 1;
                if ((value & 0xC0) == 0xC0) {
                    run = value & 0x3F;
                    if (at >= end || run == 0) throw std::runtime_error(".pcx: broken run");
                    value = data[at++];
                }
            }
            if (x >= image.width) continue;
            const uint8_t* rgb = &data[palette + 3 * size_t{value}];
            image.pixels[static_cast<size_t>(y) * image.width + x] =
                0xFF000000u | static_cast<uint32_t>(rgb[0]) << 16 | rgb[1] << 8 | rgb[2];
        }
    }
    return image;
}

void make_transparent(Image& image, uint32_t colour) {
    for (uint32_t& pixel : image.pixels)
        if ((pixel & 0xFFFFFF) == colour) pixel &= 0xFFFFFF;
}

}  // namespace rr
