// The snow of Red Star 14. rr_soft.exe loads its settings and never draws a flake; rr_dx5.exe and rr_glide.exe do, and
// this is read from snow.cpp of rr_dx5.exe (docs/exploration.md, "Schnee").
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/preview.h"

namespace rr {

// What snow and rain share (rr_dx5.exe keeps both in the same array and respawns both with the snow's values).
struct Sky {
    float start, reach, back, height;  // *_z_min, *_z_scale, *_z_start and -*_init_z of adjust.ini
    int angle;                         // *_angle
    float margin;                      // snow_remove_dist
    // A place high up about the ground seen at the top of the picture.
    std::array<float, 3> place(const Camera& camera, const View& view, uint32_t& seed) const;
    // Whether a point left the picture by more than margin.
    bool gone(const Camera& camera, const View& view, float x, float y, float z) const;
};
// The rand() of the original's C library, 0 to 32767.
int sky_random(uint32_t& seed);
// The snow_* lines.
Sky snow_sky(const std::map<std::string, std::string>& values);
float ini_number(const std::map<std::string, std::string>& values, const char* key);
uint32_t ini_colour(const std::map<std::string, std::string>& values, const char* key);  // "r,g,b" as 0xRRGGBB

struct Flake {
    float x, y, z, vx, vy, vz;  // z above level 0, vz upwards
    uint8_t turn, spin;         // of the picture and of the circle it sways on, in 256th
    uint8_t timer;              // ticks until it drifts another way
    uint8_t side, lift;         // which way it drifts: across and up or down
    uint8_t sway;               // how wide it sways
    uint8_t picture;            // one of the four of effect/snow
};

class Snow {
public:
    // adjust_ini holds the snow_* and wind_* lines. view is the picture of the game in its own pixels, which decides
    // where flakes come in and when they are gone.
    Snow(const std::vector<uint8_t>& adjust_ini, const View& view);
    // The picture has another size.
    void set_view(const View& view) { view_ = view; }
    // Once after every tick of the world. The first call fills the air.
    void tick(const Camera& camera);
    const std::vector<Flake>& flakes() const { return flakes_; }
    // True in the tick a gust starts: its wind (0x4f56d0 plays it once and lets it run out).
    bool gusted() const { return gusted_; }
    uint32_t colour() const { return colour_; }
    float half() const { return half_; }  // of the square a flake is drawn on

private:
    int random() { return sky_random(seed_); }
    void place(Flake& flake, const Camera& camera);
    void fall(Flake& flake, const Camera& camera);

    View view_;
    std::vector<Flake> flakes_;
    uint32_t seed_ = 1, colour_ = 0;
    Sky sky_{};
    float half_ = 0, speed_ = 0, speed_spread_ = 0, gravity_ = 0, drift_ = 0, wind_ = 0, wind_push_ = 0;
    int count_ = 0, spin_ = 0, spin_spread_ = 0, change_ = 0, wind_pace_ = 1, wind_pause_ = 0;
    int gust_ = 0, gust_to_ = 0, gust_wait_ = 1500, ticks_ = 0;  // the gust: 1 to 63 while it blows
    float blow_x_ = 0, blow_y_ = 0;
    bool gusted_ = false;
};

}  // namespace rr
