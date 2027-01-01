#include "gfx/half_texture.h"

#include <algorithm>
#include <climits>
#include <numeric>

namespace rr {
namespace {

int channel(uint32_t colour, int shift) {
    return static_cast<int>(colour >> shift & 255);
}

int distance(uint32_t a, uint32_t b) {
    int apart = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const int d = channel(a, shift) - channel(b, shift);
        apart += d * d;
    }
    return apart;
}

// The colour of the palette nearest to a mean, the first of equally near ones. A texture of 256 colours took a third
// of the time of loading a mission when every mean went through all of them: the search starts at the colours of the
// nearest green and stops on either side where green alone is farther than the best so far.
class Palette {
public:
    explicit Palette(const std::vector<uint32_t>& colours) : colours_(colours), by_green_(colours.size()) {
        std::iota(by_green_.begin(), by_green_.end(), size_t{0});
        std::stable_sort(by_green_.begin(), by_green_.end(),
                         [&](size_t a, size_t b) { return green(colours_[a]) < green(colours_[b]); });
    }

    uint32_t nearest(uint32_t mean) const {
        const int g = green(mean);
        const auto up = std::lower_bound(by_green_.begin(), by_green_.end(), g,
                                         [&](size_t i, int value) { return green(colours_[i]) < value; });
        int least = INT_MAX;
        size_t best = colours_.size();
        const auto consider = [&](size_t i) {
            const int apart = distance(colours_[i], mean);
            if (apart < least || (apart == least && i < best)) least = apart, best = i;
        };
        const auto too_far = [&](size_t i) {
            const int d = green(colours_[i]) - g;
            return d * d > least;
        };
        for (auto i = up; i != by_green_.end() && !too_far(*i); ++i) consider(*i);
        for (auto i = up; i != by_green_.begin() && !too_far(*(i - 1)); --i) consider(*(i - 1));
        return best < colours_.size() ? colours_[best] : mean;
    }

private:
    static int green(uint32_t colour) { return channel(colour, 8); }

    const std::vector<uint32_t>& colours_;
    std::vector<size_t> by_green_;
};

}  // namespace

Image halved(const Image& image) {
    Image half{image.width / 2, image.height / 2, {}};
    half.pixels.reserve(static_cast<size_t>(half.width) * half.height);
    const Palette palette(image.palette);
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
            half.pixels.push_back(palette.nearest(texel));
        }
    return half;
}

}  // namespace rr
