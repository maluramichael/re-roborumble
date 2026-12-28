// rr_dx5.exe 0x4f4920 (a tick of every flake), 0x4f6090 (the first ones), 0x4f5550 (those out of the picture) and
// 0x4f5740 (the gusts).
#include "game/snow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <stdexcept>

#include "assets/text.h"

namespace rr {
namespace {

constexpr float kTurn = 6.2831853f / 256;
// Where a flake drifts while its timer runs (tables of the exe at 0x533ff4, 0x53401c) and how wide it sways (0x53402c).
constexpr float kSide[5][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
constexpr float kLift[4] = {0, 0.2f, -0.2f, -0.1f};
constexpr float kSway[9] = {0.4f, 0.7f, 1, 1.2f, 1.5f, 2, 2.4f, 3, 3.5f};
constexpr float kFocal = 637;  // of the picture across: a flake is snow_scale / depth pixels to each side

}  // namespace

float ini_number(const std::map<std::string, std::string>& values, const char* key) {
    const auto found = values.find(key);
    if (found == values.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
    return real_number(found->second, std::string("adjust.ini: ") + key);
}

uint32_t ini_colour(const std::map<std::string, std::string>& values, const char* key) {
    const auto found = values.find(key);
    int red = 0, green = 0, blue = 0;
    if (found == values.end() || std::sscanf(found->second.c_str(), "%d,%d,%d", &red, &green, &blue) != 3)
        throw std::runtime_error(std::string("adjust.ini: bad ") + key);
    const auto part = [](int value) { return static_cast<uint32_t>(std::clamp(value, 0, 255)); };
    return part(red) << 16 | part(green) << 8 | part(blue);
}

// Its own seed per weather: nothing else in the game draws from it.
int sky_random(uint32_t& seed) {
    seed = seed * 214013u + 2531011u;
    return static_cast<int>(seed >> 16 & 0x7fff);
}

Sky snow_sky(const std::map<std::string, std::string>& values) {
    const auto number = [&](const char* key) { return ini_number(values, key); };
    // The original counts heights downwards.
    return {number("snow_z_min"),
            number("snow_z_scale"),
            number("snow_z_start"),
            -number("snow_init_z"),
            whole_part(number("snow_angle"), "adjust.ini: snow_angle"),
            number("snow_remove_dist")};
}

// About the ground seen at the top of the picture: up to 2448 towards the eye and 500 beyond, within 28 degrees of the
// line to it.
std::array<float, 3> Sky::place(const Camera& camera, const View& view, uint32_t& seed) const {
    const Ray top = ray_through(camera, view, view.x + view.width * view.scale / 2, view.y);
    // The camera never looks up so far that the top of the picture misses the ground; a level ray would.
    const float along = top.step[2] < -0.01f ? -top.from[2] / top.step[2] : 3000;
    const float x = top.from[0] + top.step[0] * along, y = top.from[1] + top.step[1] * along;
    const float way = std::max(1.0f, std::hypot(top.from[0] - x, top.from[1] - y));
    const float dx = (top.from[0] - x) / way, dy = (top.from[1] - y) / way;
    const float turn = static_cast<float>((((sky_random(seed) - 16384) >> 6) * angle) >> 8) * kTurn;
    const float length = (start + static_cast<float>(sky_random(seed))) * reach;
    const float c = std::cos(turn), s = std::sin(turn);
    return {x + (dx * c - dy * s) * length + dx * back, y + (dx * s + dy * c) * length + dy * back,
            height - static_cast<float>(sky_random(seed) >> 6)};
}

bool Sky::gone(const Camera& camera, const View& view, float x, float y, float z) const {
    const std::array<float, 3> at = project(camera, view, x, y, z);
    const float width = view.width * view.scale, tall = view.height * view.scale;
    const float edge = margin * view.lens() / std::max(1.0f, at[2]);
    return at[2] <= 0 || at[0] < view.x - edge || at[0] > view.x + width + edge || at[1] < view.y - edge ||
           at[1] > view.y + tall + edge;
}

Snow::Snow(const std::vector<uint8_t>& adjust_ini, const View& view) : view_(view) {
    const std::map<std::string, std::string> values = ini_values(adjust_ini);
    const auto number = [&](const char* key) { return ini_number(values, key); };
    const auto whole = [&](const char* key) { return whole_part(number(key), std::string("adjust.ini: ") + key); };
    count_ = std::clamp(whole("num_snow_drops"), 0, 4096);
    speed_ = number("snow_speed");
    speed_spread_ = number("snow_speed_difference");
    gravity_ = number("snow_gravity");
    drift_ = number("snow_dist");
    sky_ = snow_sky(values);
    spin_ = whole("snow_rot_speed");
    spin_spread_ = whole("snow_rot_speed_diff");
    change_ = whole("snow_change_timeout");
    half_ = number("snow_scale") / kFocal;
    wind_ = number("wind_speed");
    wind_push_ = number("wind_speed_diff");
    wind_pace_ = std::max(1, whole("wind_update_speed"));
    wind_pause_ = whole("wind_recharge");
    colour_ = ini_colour(values, "snow_color");
}

void Snow::place(Flake& flake, const Camera& camera) {
    const std::array<float, 3> at = sky_.place(camera, view_, seed_);
    flake.x = at[0], flake.y = at[1], flake.z = at[2];
}

// A new flake high up: its speed, spin and picture.
void Snow::fall(Flake& flake, const Camera& camera) {
    place(flake, camera);
    const float speed = static_cast<float>(random()) * speed_spread_ + speed_;
    flake.vx = -0.3f * speed, flake.vy = -0.2f * speed, flake.vz = -speed;
    flake.timer = flake.side = flake.lift = flake.turn = 0;
    const int spin = spin_ + (spin_spread_ * random() >> 18);
    flake.spin = static_cast<uint8_t>(random() & 1 ? -spin : spin);
    flake.sway = static_cast<uint8_t>(random() % 9);
    flake.picture = static_cast<uint8_t>(random() & 3);
}

void Snow::tick(const Camera& camera) {
    if (flakes_.empty()) {
        flakes_.resize(static_cast<size_t>(count_));
        for (Flake& flake : flakes_) fall(flake, camera);
    }
    gusted_ = false;
    if (gust_wait_ <= 0) {
        if (!gust_) gust_ = 1, gust_to_ = random() & 255, gusted_ = true;
        gust_wait_ = wind_pause_ * (random() + 32768) >> 16;
    } else {
        --gust_wait_;
    }
    for (Flake& f : flakes_) {
        if (gust_) {
            const float push = static_cast<float>(random()) * wind_push_;
            f.x += blow_x_ * push, f.y += blow_y_ * push;
        }
        f.x += f.vx, f.y += f.vy, f.z += f.vz;
        f.vz -= gravity_;
        // ponytail: not the pull of the fans of the map on flakes below 120 (snow_env_infl); Red Star 14 has none.
        if (f.z < 0) fall(f, camera);
        if (!f.timer) {
            f.timer = static_cast<uint8_t>(change_ * random() >> 15);
            f.side = static_cast<uint8_t>(random() % 5);
            f.lift = static_cast<uint8_t>(random() & 3);
            const int spin = spin_ + (spin_spread_ * random() >> 18);
            f.spin = static_cast<uint8_t>(random() & 1 ? -spin : spin);
            f.sway = static_cast<uint8_t>(random() % 9);
        } else {
            f.vx += drift_ * kSide[f.side][0], f.vy += drift_ * kSide[f.side][1];
            f.vz += drift_ * kLift[f.lift];
            --f.timer;
        }
        const float angle = f.turn * kTurn;
        f.x -= kSway[f.sway] * std::sin(angle), f.y += kSway[f.sway] * std::cos(angle);
        f.turn = static_cast<uint8_t>(f.turn + f.spin);
    }
    // The gust fades as its phase runs through a quarter turn.
    if (gust_) {
        const float calm = 1 - std::sin(static_cast<float>(gust_) * kTurn);
        const float strength = calm * calm * calm * wind_;
        if (strength < 0.05f) {
            gust_ = 0, blow_x_ = blow_y_ = 0;
        } else {
            blow_x_ = strength * std::cos(static_cast<float>(gust_to_) * kTurn);
            blow_y_ = strength * std::sin(static_cast<float>(gust_to_) * kTurn);
            if (ticks_ % wind_pace_ == 0 && ++gust_ >= 64) gust_ = 0, blow_x_ = blow_y_ = 0;
        }
        ++ticks_;
    }
    // What left the picture by more than snow_remove_dist comes in again, keeping its speed.
    for (Flake& f : flakes_)
        if (sky_.gone(camera, view_, f.x, f.y, f.z)) place(f, camera);
}

}  // namespace rr
