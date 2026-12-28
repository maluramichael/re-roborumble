#include "game/light.h"

#include <algorithm>
#include <cmath>

namespace rr {
namespace {

// adjust.ini of the game; the same in every map.
constexpr float kGroundMax = 190;     // battle_field_max_light
constexpr float kSunMinimum = 0.5f;   // obstacle_max_dim
constexpr int kShadowLevel = 20;      // shadow_level, if a map has none
constexpr float kMovingLight = 0.8f;  // animated_obstacle_static_light_mult

constexpr int kSide = 256;         // of the shadow mask
constexpr float kShadowPlane = 4;  // the height the shadows are thrown on

uint32_t pack(const std::array<float, 3>& color, float max) {
    uint32_t packed = 0;
    for (const float c : color) packed = packed << 8 | static_cast<uint32_t>(std::lrint(std::min(c, max)));
    return packed;
}

float length(const Position& v) {
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

// The spans [left, right) of a triangle of the mask. This is the rasterizer of the original with its whole numbers:
// edges stepped in 1/256 with truncated slopes, the last column never set.
void fill(std::vector<uint8_t>& mask, std::array<std::array<int, 2>, 3> p) {
    if (p[1][1] < p[0][1]) std::swap(p[0], p[1]);
    if (p[2][1] < p[0][1]) std::swap(p[0], p[2]);
    if (p[2][1] < p[1][1]) std::swap(p[1], p[2]);
    const int x0 = p[0][0], y0 = p[0][1], x1 = p[1][0], y1 = p[1][1], x2 = p[2][0], y2 = p[2][1];
    if (y2 < 1 || y0 >= kSide || y2 == y0) return;

    int left = 0, right = 0, left_step = 0, right_step = 0;
    bool long_edge_left = false;
    const auto row = [&](int y) {
        if (y >= 0) {
            const int from = left < 0 ? 0 : left >> 8;
            const int to = right < 0xFF01 ? right >> 8 : kSide - 1;
            if (to > from) std::fill(mask.begin() + y * kSide + from, mask.begin() + y * kSide + to, uint8_t{1});
        }
        left += left_step;
        right += right_step;
    };
    if (y1 == y0) {
        long_edge_left = x0 < x1;
        left = std::min(x0, x1) * 256;
        right = std::max(x0, x1) * 256;
        if (long_edge_left)
            left_step = (x2 - x0) * 256 / (y2 - y0);
        else
            right_step = (x2 - x0) * 256 / (y2 - y0);
    } else {
        const int first = (x1 - x0) * 256 / (y1 - y0), whole = (x2 - x0) * 256 / (y2 - y0);
        long_edge_left = whole < first;
        left = right = x0 * 256;
        left_step = std::min(first, whole);
        right_step = std::max(first, whole);
        for (int y = y0; y < std::min(y1, kSide); ++y) row(y);
    }
    if (y1 >= kSide || y2 == y1) return;
    (long_edge_left ? right_step : left_step) = (x2 - x1) * 256 / (y2 - y1);
    for (int y = y1; y <= std::min(y2, kSide - 1); ++y) row(y);
}

}  // namespace

uint32_t ground_light(const std::vector<Light>& lights, float ambient, float x, float y) {
    std::array<float, 3> color{ambient, ambient, ambient};
    for (const Light& l : lights) {
        const float dx = l.x - x, dy = l.y - y, reach = l.range - l.z * l.z, d2 = dx * dx + dy * dy;
        if (d2 >= reach) continue;
        const float v = std::max(0.0f, 1 - d2 / reach) * 255 * l.intensity;
        color = {color[0] + l.r * v, color[1] + l.g * v, color[2] + l.b * v};
    }
    return pack(color, kGroundMax);
}

uint32_t object_light(const std::vector<Light>& lights, const MapSettings& settings, const Position& at,
                      const Position& normal, float mult) {
    // The cosine between the normal and the way to a point; the z of the lights and the sun is negative upwards.
    const auto facing = [&](const Position& way) {
        const float d = length(way);
        return d > 0 ? (way[0] * normal[0] + way[1] * normal[1] + way[2] * normal[2]) / d : 0.0f;
    };
    std::array<float, 3> color{settings.object_ambient, settings.object_ambient, settings.object_ambient};
    for (const Light& l : lights) {
        const Position way{l.x - at[0], l.y - at[1], -l.z - at[2]};
        const float d2 = way[0] * way[0] + way[1] * way[1] + way[2] * way[2];
        if (d2 >= l.range) continue;
        const float cosine = facing(way);
        if (cosine <= 0) continue;
        float v = d2 < 0.09f * l.range ? 255 : 255 * cosine * std::max(0.0f, 1 - d2 / l.range);
        v = std::min(255.0f, v * l.intensity * mult);
        color = {color[0] + l.r * v, color[1] + l.g * v, color[2] + l.b * v};
    }
    for (float& c : color) c = std::min(c, 255.0f);
    // A face turned away from the sun is dimmed, the more the less it is turned away.
    const float sun = facing({settings.light_x - at[0], settings.light_y - at[1], -settings.light_z - at[2]});
    if (sun < 0) {
        const float dim = std::min(1.0f, std::max(kSunMinimum, -sun));
        for (float& c : color) c *= dim;
    }
    return pack(color, 255);
}

SideLight side_light(const std::vector<Light>& lights, float ambient, const Position& at, float mult, bool all_sides) {
    SideLight sides;
    for (auto& side : sides) side.fill(kMovingLight * ambient);
    for (const Light& l : lights) {
        const Position way{l.x - at[0], l.y - at[1], -l.z - at[2]};
        const float d2 = way[0] * way[0] + way[1] * way[1] + way[2] * way[2];
        if (d2 >= l.range) continue;
        const float v =
            std::min(255.0f, (d2 < 0.09f * l.range ? 255 : kMovingLight * 255 * std::max(0.0f, 1 - d2 / l.range)) *
                                 l.intensity * mult);
        const std::array<float, 3> colour{l.r * v, l.g * v, l.b * v};
        if (all_sides) {
            for (auto& side : sides)
                for (int c = 0; c < 3; ++c) side[c] += colour[c];
            continue;
        }
        const float d = length(way);
        if (d <= 0) continue;
        for (int axis = 0; axis < 3; ++axis) {
            // The sides of an axis lie in the order +x -x, +y -y, below above.
            const float part = way[axis] / d;
            const int side = 2 * axis + ((part > 0) == (axis == 2) ? 1 : 0);
            for (int c = 0; c < 3; ++c) sides[side][c] += colour[c] * std::abs(part);
        }
    }
    for (auto& side : sides)
        for (float& c : side) c = std::min(c, 255.0f);
    return sides;
}

uint32_t shine_of(const SideLight& light, const Position& normal) {
    // In the whole numbers of the original (0x4224f0): 16 steps of light per side, a normal of 4 bits per axis.
    std::array<int, 3> steps{};
    for (int axis = 0; axis < 3; ++axis) {
        const auto& side = light[2 * axis + ((normal[axis] > 0) == (axis == 2) ? 1 : 0)];
        const int part = static_cast<int>(std::lrint(std::abs(normal[axis]) * 15));
        for (int c = 0; c < 3; ++c) steps[c] += (static_cast<int>(side[c]) >> 4) * part >> 4;
    }
    uint32_t packed = 0;
    for (const int step : steps) packed = packed << 8 | static_cast<uint32_t>(std::min(step, 15) * 17);
    return packed;
}

uint32_t Welds::add(const Position& at) {
    constexpr float kNear = 5;
    for (auto i = by_x_.lower_bound(at[0] - kNear); i != by_x_.end() && i->first < at[0] + kNear; ++i) {
        const Weld& weld = welds_[i->second];
        if (std::abs(weld.at[0] - at[0]) >= kNear || std::abs(weld.at[1] - at[1]) >= kNear ||
            std::abs(weld.at[2] - at[2]) >= kNear)
            continue;
        return i->second;
    }
    const auto place = static_cast<uint32_t>(welds_.size());
    welds_.push_back({at, {}, 0, nullptr});
    by_x_.emplace(at[0], place);
    return place;
}

void Welds::turn(uint32_t place, const Position& normal) {
    for (int k = 0; k < 3; ++k) welds_[place].sum[k] += normal[k];
}

Position Welds::normal(uint32_t place) const {
    Position n = welds_[place].sum;
    const float size = length(n);
    if (size > 0) n = {n[0] / size, n[1] / size, n[2] / size};
    return n;
}

void Welds::face(uint32_t place, uint8_t side, const void* owner) {
    Weld& weld = welds_[place];
    if (weld.faced == owner) return;
    weld.faced = owner;
    weld.side = side;
}

void Welds::shine(uint32_t place, uint32_t light, const void* owner) {
    Weld& weld = welds_[place];
    if (weld.owner && weld.owner != owner) return;
    weld.owner = owner;
    weld.light = light;
}

ShadowMask::ShadowMask(const MapSettings& settings, int width, int height)
    : sun_{settings.light_x, settings.light_y, -settings.light_z},
      // The original spreads two texels per cell over one cell less than the map has.
      scale_x_(2.0f * width / (200.0f * std::max(width - 1, 1))),
      scale_y_(2.0f * height / (200.0f * std::max(height - 1, 1))),
      level_(settings.shadow_level ? settings.shadow_level : kShadowLevel),
      mask_(size_t{kSide} * kSide, 0) {}

void ShadowMask::cast(const std::array<Position, 3>& triangle) {
    std::array<std::array<float, 2>, 3> thrown{};
    for (int i = 0; i < 3; ++i) {
        const Position& v = triangle[i];
        if (v[2] == sun_[2]) return;
        const float t = (kShadowPlane - sun_[2]) / (v[2] - sun_[2]);
        if (t < 0) return;
        thrown[i] = {(sun_[0] + (v[0] - sun_[0]) * t) * scale_x_, (sun_[1] + (v[1] - sun_[1]) * t) * scale_y_};
    }
    std::array<std::array<int, 2>, 3> corners{};
    for (int axis = 0; axis < 2; ++axis) {
        if (std::max({thrown[0][axis], thrown[1][axis], thrown[2][axis]}) < 0 ||
            std::min({thrown[0][axis], thrown[1][axis], thrown[2][axis]}) > 255)
            return;
        for (int i = 0; i < 3; ++i) corners[i][axis] = static_cast<int>(std::lrint(thrown[i][axis] + 0.5));
    }
    fill(mask_, corners);
}

uint32_t ShadowMask::shade(uint32_t light, int x, int y) const {
    int sum = 0;
    // Two texels beside each other in row 2y and two in row 2y + 2: the original skips the row between them.
    for (int i = 0; i < 4; ++i) {
        const size_t at = static_cast<size_t>(2 * y + i / 2 * 2) * kSide + 2 * x + i % 2;
        sum += at < mask_.size() && mask_[at] ? level_ : 255;
    }
    const uint32_t s = static_cast<uint32_t>(sum / 4);
    return ((light >> 16 & 255) * s >> 8) << 16 | ((light >> 8 & 255) * s >> 8) << 8 | ((light & 255) * s >> 8);
}

Image robot_shadow(const std::vector<Position>& triangles, float scale, float down) {
    constexpr int kSize = 32;
    std::vector<uint8_t> mask(size_t{kSide} * kSide, 0);
    for (size_t t = 0; t + 2 < triangles.size(); t += 3) {
        std::array<std::array<int, 2>, 3> corners{};
        for (size_t i = 0; i < 3; ++i) {
            const Position& at = triangles[t + i];
            corners[i] = {static_cast<int>(std::lrint((0.5f - at[0] * scale) * kSize + 0.5)),
                          static_cast<int>(std::lrint((0.5f + at[1] * scale) * kSize + down + 0.5))};
        }
        fill(mask, corners);
    }
    const auto shade = [&](int x, int y) { return mask[static_cast<size_t>(y) * kSide + x] ? 0x80 : 0xFF; };
    Image out{kSize, kSize, {}};
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) {
            // Each texel is the mean of itself and its neighbours above and to the left; the first ones have none.
            const int left = shade(x, y);
            const int seen =
                x && y ? (shade(x - 1, y - 1) + shade(x, y - 1) + shade(x - 1, y) + shade(x, y)) / 4 : left;
            out.pixels.push_back(0xFF000000u | static_cast<uint32_t>(255 - seen) * 0x010101u);
        }
    return out;
}

}  // namespace rr
