// rr_dx5.exe 0x4f2b10 (a tick of every drop and the timer of the storms), 0x4f46c0 (the first ones), 0x4f5550 (those
// out of the picture), 0x4f2fe0 and 0x4f38a0 (their pictures), 0x4f90b4 and 0x4f91c0 (a storm).
#include "game/rain.h"

#include <algorithm>
#include <map>
#include <string>

#include "assets/text.h"

namespace rr {
namespace {

constexpr float kFocal = 637;     // of the picture across: a splash is rain_splash_scale / depth pixels to each side
constexpr float kCellSize = 200;  // world units
constexpr float kWaterDrop = 60;  // a splash on water lies this far below one on the ground (0xe3c334)
constexpr float kUp = 0.4f;       // the draught of a fan (the table of 0x4f6260)
constexpr int kSplashTicks = 8;

}  // namespace

Rain::Rain(const std::vector<uint8_t>& adjust_ini, const View& view, const std::vector<Tile>& fans)
    : view_(view), fans_(fans) {
    const std::map<std::string, std::string> values = ini_values(adjust_ini);
    const auto number = [&](const char* key) { return ini_number(values, key); };
    const auto whole = [&](const char* key) { return whole_part(number(key), std::string("adjust.ini: ") + key); };
    count_ = std::clamp(whole("num_drops"), 1, 4096);
    speed_ = number("rain_speed");
    speed_spread_ = number("rain_speed_difference");
    gravity_ = number("rain_gravity");
    pull_ = number("rain_env_infl");
    level_ = -number("rain_splash_level");  // the original counts heights downwards
    outside_ = snow_sky(values);
    sky_ = {number("rain_z_min"),   number("rain_z_scale"), number("rain_z_start"),
            -number("rain_init_z"), whole("rain_angle"),    outside_.margin};
    storms_ = whole("disable_storm") == 0;
    storm_pause_ = whole("storm_recharge");
    storm_ticks_ = whole("storm_timeout");
    storm_every_ = std::max(1, whole("storm_freq"));
    look_ = {ini_colour(values, "rain_color"),
             ini_colour(values, "rain_drop_color"),
             number("rain_scale"),
             number("rain_splash_scale") / kFocal,
             number("rain_water_splash_scale") / kFocal,
             number("rain_splash_perspective")};
    ground_colour_ = ini_colour(values, "storm_flash_color");
    lamp_colour_ = ini_colour(values, "storm_light_color");
    lamp_x_ = number("storm_light_x"), lamp_y_ = number("storm_light_y"), lamp_z_ = -number("storm_light_z");
    lamp_range2_ = number("storm_light_range");
}

// 0x4f91c0: the blue of storm_flash_color and half the brightness of the flash in red and green (added to the light map
// by 0x4ab660), and a lamp of its brightness in red and green with the blue of storm_light_color.
uint32_t Rain::ground_flash() const {
    const uint32_t half = static_cast<uint32_t>(flash_ / 2);
    return half << 16 | half << 8 | (ground_colour_ & 255);
}

Lamp Rain::lamp() const {
    const float bright = static_cast<float>(flash_);
    return {lamp_x_,      lamp_y_,
            lamp_z_,      bright,
            bright,       static_cast<float>(lamp_colour_ & 255),
            lamp_range2_, 0.5625f * lamp_range2_};
}

// New high up, falling a little to the side.
void Rain::fall(Drop& drop, const Camera& camera) {
    const std::array<float, 3> at = sky_.place(camera, view_, seed_);
    drop.x = at[0], drop.y = at[1], drop.z = at[2];
    const float speed = static_cast<float>(random()) * speed_spread_ + speed_;
    drop.vx = -0.3f * speed, drop.vy = -0.2f * speed, drop.vz = -speed;
    drop.fresh = true;
}

// The map's marks of 0x45e2e0 for a fan turned a quarter (those of Red Star 5 all are): its two columns, two rows to
// the north and two to the south.
std::array<float, 3> Rain::wind(Tile at) const {
    for (const Tile fan : fans_) {
        if (at.x < fan.x || at.x > fan.x + 1) continue;
        if (at.y == fan.y - 1 || at.y == fan.y - 2) return {0, -1, kUp};
        if (at.y == fan.y + 3 || at.y == fan.y + 4) return {0, 1, kUp};
    }
    return {0, 0, 0};
}

// Every storm_recharge ticks or so a storm of storm_timeout ticks: thunder at its start and lightning in one tick of
// storm_freq. No wind: only the tick of the snow starts a gust (0x4f56d0).
void Rain::storm() {
    thunder_ = 0, flash_ = -1;
    if (!storms_) return;
    if (wait_ < 1) {
        left_ = storm_ticks_;
        thunder_ = random() & 1 ? 1 : 2;
        wait_ = storm_pause_ * (random() + 32768) >> 16;
    } else {
        --wait_;
    }
    if (left_ <= 0) return;
    --left_;
    if (random() % storm_every_ == 0) flash_ = random() % 30;
}

void Rain::tick(const Camera& camera, const Grid& grid) {
    if (drops_.empty()) {
        drops_.resize(static_cast<size_t>(count_));
        for (Drop& drop : drops_) fall(drop, camera);
    }
    storm();
    for (Splash& splash : splashes_) ++splash.age;
    splashes_.erase(
        std::remove_if(splashes_.begin(), splashes_.end(), [](const Splash& s) { return s.age >= kSplashTicks; }),
        splashes_.end());
    for (Drop& d : drops_) {
        d.fresh = false;
        const Tile under{static_cast<int>(d.x) / static_cast<int>(kCellSize),
                         static_cast<int>(d.y) / static_cast<int>(kCellSize)};
        if (grid.inside(under)) {
            const std::array<float, 3> blow = wind(under);
            d.vx += pull_ * blow[0], d.vy += pull_ * blow[1], d.vz += pull_ * blow[2];
        }
        d.vz -= gravity_;
        d.x += d.vx, d.y += d.vy, d.z += d.vz;
        if (d.z >= 0) continue;
        if (d.x > 0 && d.y > 0 && d.x < (grid.width - 1) * kCellSize && d.y < (grid.height - 1) * kCellSize) {
            const Tile at{static_cast<int>(d.x / kCellSize), static_cast<int>(d.y / kCellSize)};
            const bool water = (grid.at(at) & kWater) != 0;
            splashes_.push_back({d.x, d.y, water ? level_ - kWaterDrop : level_, water, 0});
        }
        fall(d, camera);
    }
    // What left the picture comes in again, keeping its speed.
    for (Drop& d : drops_)
        if (outside_.gone(camera, view_, d.x, d.y, d.z)) {
            const std::array<float, 3> at = outside_.place(camera, view_, seed_);
            d.x = at[0], d.y = at[1], d.z = at[2];
        }
}

}  // namespace rr
