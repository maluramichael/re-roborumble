// The snow of Red Star 14. rr_soft.exe loads its settings and never draws a flake; rr_dx5.exe and rr_glide.exe do, and
// this is read from snow.cpp of rr_dx5.exe (docs/exploration.md, "Schnee").
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/preview.h"

namespace rr {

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
    // Once after every tick of the world. The first call fills the air.
    void tick(const Camera& camera);
    const std::vector<Flake>& flakes() const { return flakes_; }
    uint32_t colour() const { return colour_; }
    float half() const { return half_; }  // of the square a flake is drawn on

private:
    int random();  // 0 to 32767
    void place(Flake& flake, const Camera& camera);
    void fall(Flake& flake, const Camera& camera);

    View view_;
    std::vector<Flake> flakes_;
    uint32_t seed_ = 1, colour_ = 0;
    float half_ = 0, speed_ = 0, speed_spread_ = 0, gravity_ = 0, drift_ = 0, near_ = 0, reach_ = 0, back_ = 0,
          height_ = 0, margin_ = 0, wind_ = 0, wind_push_ = 0;
    int count_ = 0, angle_ = 0, spin_ = 0, spin_spread_ = 0, change_ = 0, wind_pace_ = 1, wind_pause_ = 0;
    int gust_ = 0, gust_to_ = 0, gust_wait_ = 1500, ticks_ = 0;  // the gust: 1 to 63 while it blows
    float blow_x_ = 0, blow_y_ = 0;
};

}  // namespace rr
