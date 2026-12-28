// The rain and thunderstorm of Red Star 5. rr_soft.exe draws no weather; rr_dx5.exe and rr_glide.exe do, and this is
// read from rain.cpp and storm.cpp of rr_dx5.exe (docs/exploration.md, "Regen").
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "game/grid.h"
#include "game/preview.h"
#include "game/snow.h"

namespace rr {

struct Drop {
    float x, y, z, vx, vy, vz;  // z above level 0, vz upwards
    bool fresh;                 // just come in: not drawn yet
};

struct Splash {
    float x, y, z;
    bool water;
    int age;  // in ticks, 0 to 7: two ticks a picture of the four
};

struct Raindrops {  // how they are drawn
    uint32_t drop_colour, splash_colour;
    float width;                 // half of a drop at its front, in pixels of the 637 across picture
    float splash, water_splash;  // half of the square of a splash, in world units
    float perspective;           // rain_splash_perspective
};

class Rain {
public:
    // fans are those of the map, which blow the rain about them whether they run or not.
    Rain(const std::vector<uint8_t>& adjust_ini, const View& view, const std::vector<Tile>& fans);
    // The picture has another size.
    void set_view(const View& view) { view_ = view; }
    // Once after every tick of the world. The first call fills the air.
    void tick(const Camera& camera, const Grid& grid);
    const std::vector<Drop>& drops() const { return drops_; }
    const std::vector<Splash>& splashes() const { return splashes_; }
    const Raindrops& look() const { return look_; }
    // 1 or 2 in the tick a storm starts: its thunder. 0 otherwise.
    int thunder() const { return thunder_; }
    // The lightning of this tick, if there is one: what it adds to the light of the ground, and the lamp it is to what
    // stands on it.
    bool flash() const { return flash_ >= 0; }
    uint32_t ground_flash() const;
    Lamp lamp() const;

private:
    int random() { return sky_random(seed_); }
    void fall(Drop& drop, const Camera& camera);
    void storm();
    // What the fan about a cell of the map adds to the speed of a drop each tick.
    std::array<float, 3> wind(Tile at) const;

    View view_;
    Sky sky_{}, outside_{};  // where a new drop comes in, and one that left the picture
    std::vector<Tile> fans_;
    std::vector<Drop> drops_;
    std::vector<Splash> splashes_;
    Raindrops look_{};
    uint32_t seed_ = 1;
    float speed_ = 0, speed_spread_ = 0, gravity_ = 0, pull_ = 0, level_ = 0;
    uint32_t ground_colour_ = 0, lamp_colour_ = 0;  // storm_flash_color, storm_light_color
    float lamp_x_ = 0, lamp_y_ = 0, lamp_z_ = 0, lamp_range2_ = 0;
    int count_ = 0, storm_pause_ = 0, storm_ticks_ = 0, storm_every_ = 1;
    int wait_ = 500;  // ticks to the next storm, 500 to the first one (0x533fe4)
    int left_ = 0;    // ticks the storm has left
    int thunder_ = 0, flash_ = -1;
    bool storms_ = false;
};

}  // namespace rr
