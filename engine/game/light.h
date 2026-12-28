// Light and shadow of the mission view, computed per vertex as the original does it (docs/exploration.md). Positions
// are world units with z upwards, colours are 0x00RRGGBB.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "assets/map.h"
#include "gfx/image.h"

namespace rr {

using Position = std::array<float, 3>;

// A corner of the ground: the lights of the map over the ambient light, without height and slope.
uint32_t ground_light(const std::vector<Light>& lights, float ambient, float x, float y);

// A corner of an obstacle with its normal; mult is the lightMult of its class.
uint32_t object_light(const std::vector<Light>& lights, const MapSettings& settings, const Position& at,
                      const Position& normal, float mult);

// The light of what moves on an animated obstacle: the colour that reaches it from +x, -x, +y, -y, below and above.
using SideLight = std::array<std::array<float, 3>, 6>;

// at is where the class wants its light measured; all_sides (ambient of obstcls.ini) gives every side the same.
SideLight side_light(const std::vector<Light>& lights, float ambient, const Position& at, float mult, bool all_sides);

// A corner with this normal of length 1 in that light, 0x00RRGGBB.
uint32_t shine_of(const SideLight& light, const Position& normal);

// The corners of all obstacles that are less than 5 units apart on every axis share one place, as in the original
// (0x402470): the faces of all of them make up one normal there (0x45e120), and they take one light.
class Welds {
public:
    // The place the corner shares. Corners are added in the order of the .map.
    uint32_t add(const Position& at);
    // Adds the unit normal of a face that has a corner at this place.
    void turn(uint32_t place, const Position& normal);
    // The normal of the place, of length 1 (or 0 where the faces cancel out).
    Position normal(uint32_t place) const;
    // The original lights the objects the last of the .map first, and the last corner written counts: the last one
    // of the first object that has a corner there. So corners shine in the order of the .map; owner names the object.
    void shine(uint32_t place, uint32_t light, const void* owner);
    uint32_t light(uint32_t place) const { return welds_[place].light; }
    // The one side of the lamps that lights the corners of this place: that of the first corner of the last object
    // of the .map that has one there (0x4041b0). owner names the object.
    void face(uint32_t place, uint8_t side, const void* owner);
    uint8_t side(uint32_t place) const { return welds_[place].side; }

private:
    struct Weld {
        Position at;
        Position sum;
        uint32_t light;
        const void* owner;
        const void* faced = nullptr;
        uint8_t side = 0;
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

// The shadow of a robot (rr_dx5.exe 0x418630): the triangles of a model seen from above, 32x32 texels, `scale` of the
// width of the picture a unit, moved `down` texels. Its texels are what is taken off the ground: half where the model
// covers it, softer at the edges.
Image robot_shadow(const std::vector<Position>& triangles, float scale, float down);

}  // namespace rr
