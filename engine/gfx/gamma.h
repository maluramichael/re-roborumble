// The gamma of the display options (0x401000 in both programs of the original): a table every texel goes through
// before it is drawn, not the finished frame.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "gfx/image.h"

namespace rr {

class Gamma {
public:
    explicit Gamma(float value = 1) : value_(value) {
        const double power = 1.0 / std::max(value, 0.1f);
        for (size_t i = 0; i < table_.size(); ++i)
            table_[i] = static_cast<uint8_t>(std::lrint(255 * std::pow(static_cast<double>(i) / 255, power)));
    }
    float value() const { return value_; }
    bool changes() const { return value_ != 1; }
    uint32_t operator()(uint32_t texel) const {
        return (texel & 0xFF000000u) | static_cast<uint32_t>(table_[texel >> 16 & 255]) << 16 |
               static_cast<uint32_t>(table_[texel >> 8 & 255]) << 8 | table_[texel & 255];
    }

private:
    float value_;
    std::array<uint8_t, 256> table_{};
};

}  // namespace rr
