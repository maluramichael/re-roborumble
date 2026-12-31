#include "game/storm_drain.h"

#include "game/world.h"

namespace rr {
namespace {

constexpr int kWidth = 41, kHeight = 29;
constexpr Tile kIntake{6, 19}, kPumpingStation{34, 9};
constexpr Tile kUpperMouth{27, 8}, kLowerMouth{27, 21}, kIntakeMouth{10, 20};

float center(int cell) {
    return cell * kCell + kCell / 2;
}

}  // namespace

Map storm_drain_map() {
    Map map;
    map.field.width = kWidth;
    map.field.height = kHeight;
    map.field.textures = {"metal1", "metal6", "ground3", "water1"};
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const bool inside = x >= 2 && x <= 38 && y >= 3 && y <= 26;
            const bool station = (x <= 11 && y >= 8) || (x >= 30 && y <= 24);
            const bool tunnel = (y >= 5 && y <= 10 && x >= 7) || (y >= 18 && y <= 25);
            const bool catwalk = x >= 19 && x <= 22 && y >= 9 && y <= 19;
            if (inside && (station || tunnel || catwalk)) {
                const uint16_t texture = (x + y) % 4 == 0 ? 1 : 0;
                map.field.cells.push_back({texture, kNoTexture, 0, 0, 0, {0, 0}});
            } else {
                map.field.cells.push_back({2, 3, 0, 0, 4, {0, 0}});
            }
        }
    }

    map.settings = {0, 0, -1800, 0, 132, 130, 0, 0};
    for (const Tile at : {kIntake, kIntakeMouth, kLowerMouth, kPumpingStation})
        map.lights.push_back({center(at.x), center(at.y), -280, 1, 0.66f, 0.34f, 0.35f, 1100000, 0});
    for (const Tile at : {Tile{13, 7}, Tile{20, 14}, kUpperMouth})
        map.lights.push_back({center(at.x), center(at.y), -250, 0.32f, 0.72f, 1, 0.38f, 1100000, 0});

    map.objects = {{"tunel0", 12, 6, 1, 0},  {"tunel1", 14, 6, 1, 0},  {"tunel2", 16, 6, 1, 0},
                   {"tunel0", 14, 20, 1, 0}, {"tunel2", 16, 20, 1, 0}, {"tunel1", 23, 20, 1, 0}};

    map.robots = {{7, 20, 1, kPulse, kTwoLegsBrainpower, -1},
                  {8, 17, 1, kLaser, kTwoLegsBrainpower, -1},
                  {28, 8, 0, kRockets, kCaterpillar, -1},
                  {29, 21, 0, kRockets, kCaterpillar, -1},
                  {32, 18, 0, kChainGun, kFourLegs, -1}};
    return map;
}

std::vector<Base> storm_drain_bases() {
    return {{3, 3, center(kPumpingStation.x), center(kPumpingStation.y), 0},
            {3, 3, center(kIntake.x), center(kIntake.y), 0},
            {},
            {}};
}

bool World::storm_drain() const {
    return level_ == kStormDrainLevel;
}

void World::think_storm_drain() {
    constexpr int kResponse = 450;
    for (size_t i = 0; i < robots_.size(); ++i) {
        const Robot& robot = robots_[i];
        if (robot.dead || robot.player == human_) continue;
        if (const int enemy = foe(robot); enemy >= 0) {
            if (robot.order != enemy) attack(i, enemy);
            continue;
        }
        if (robot.next >= 0 || robot.siege >= 0) continue;
        if (robot.weapon == kChainGun) {
            if (ticks_ >= kResponse && bases_[human_].standing) besiege(static_cast<int>(i), human_);
            continue;
        }
        const Tile mouth = robot.start.y < 15 ? kUpperMouth : kLowerMouth;
        if (tile_of(robot.x, robot.y) != mouth) move(i, mouth);
    }
}

}  // namespace rr
