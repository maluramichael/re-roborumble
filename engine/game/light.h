// Light and shadow of the mission view, computed per vertex as the original does it (docs/exploration.md). Positions
// are world units with z upwards, colours are 0x00RRGGBB.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "assets/map.h"

namespace rr {

using Position = std::array<float, 3>;

// A corner of the ground: the lights of the map over the ambient light, without height and slope.
uint32_t ground_light(const std::vector<Light>& lights, float ambient, float x, float y);

// A corner of an obstacle with its normal; mult is the lightMult of its class.
uint32_t object_light(const std::vector<Light>& lights, const MapSettings& settings, const Position& at,
                      const Position& normal, float mult);

// The corners of all obstacles that are less than 5 units apart on every axis take one light, as in the original
// (0x402520). It lights them object by object, the last of the .map first, and the last corner written counts: the
// last one of the first object that has a corner there.
class Welds {
public:
    // The place the corner shares, to be exchanged for its light when all corners are added. Corners are added in
    // the order of the .map; owner names the object.
    uint32_t add(const Position& at, uint32_t light, const void* owner);
    uint32_t light(uint32_t place) const { return welds_[place].light; }

private:
    struct Weld {
        Position at;
        uint32_t light;
        const void* owner;
    };
    std::vector<Weld> welds_;
    std::multimap<float, uint32_t> by_x_;
};

// What the obstacles keep the sun (lightX/Y/Z) off the ground: a mask of 256x256 texels over the map, about two per
// cell, of which each corner of the ground takes the mean of four.
class ShadowMask {
public:
    // width and height of the map in cells.
    ShadowMask(const MapSettings& settings, int width, int height);
    void cast(const std::array<Position, 3>& triangle);
    // The light of the corner of the ground at column x and row y.
    uint32_t shade(uint32_t light, int x, int y) const;

private:
    Position sun_;
    float scale_x_, scale_y_;
    int level_;
    std::vector<uint8_t> mask_;
};

}  // namespace rr
