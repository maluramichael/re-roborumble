#include "gfx/half_texture.h"

#include <climits>

namespace rr {
namespace {

// The colour of the palette nearest to a mean, the first of equally near ones. Any colour without a palette.
uint32_t nearest(const std::vector<uint32_t>& palette, uint32_t mean) {
    uint32_t best = mean;
    int least = INT_MAX;
    for (const uint32_t colour : palette) {
        int far = 0;
        for (int shift = 0; shift < 24; shift += 8) {
            const int d = static_cast<int>(colour >> shift & 255) - static_cast<int>(mean >> shift & 255);
            far += d * d;
        }
        if (far < least) least = far, best = colour;
    }
    return best;
}

}  // namespace

Image halved(const Image& image) {
    Image half{image.width / 2, image.height / 2, {}};
    for (int y = 0; y < half.height; ++y)
        for (int x = 0; x < half.width; ++x) {
            const size_t at = static_cast<size_t>(2 * y) * image.width + 2 * x;
            uint32_t texel = 0xFF000000u;
            for (int shift = 0; shift < 24; shift += 8) {
                uint32_t sum = 0;
                for (const size_t i : {at, at + 1, at + image.width, at + image.width + 1})
                    sum += image.pixels[i] >> shift & 255;
                texel |= sum / 4 << shift;
            }
            half.pixels.push_back(nearest(image.palette, texel));
        }
    return half;
}

}  // namespace rr
