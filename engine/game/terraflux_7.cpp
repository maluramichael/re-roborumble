// Terraflux 7: the computer builds as long as its funds reach. Its robots gather in the north of the human until three
// wait there, then all of them take one of four ways and storm the base from its end.
#include <algorithm>
#include <iterator>

#include "game/world.h"

namespace rr {
namespace {

constexpr int kComputer = 0;

constexpr Area kGathering{{30, 38}, {38, 41}};
constexpr int kPack = 3;
constexpr Area kWays[] = {{{6, 34}, {7, 37}}, {{41, 1}, {42, 2}}, {{2, 40}, {3, 41}}, {{36, 6}, {37, 7}}};
constexpr int kWayCount = static_cast<int>(std::size(kWays));

// patrol of a robot, -1 while it is new. From kOnItsWay on it is the number of the way.
constexpr int kComing = 0, kWaiting = 1, kOnItsWay = 2, kStorming = kOnItsWay + kWayCount;

}  // namespace

// rr_soft.exe 0x507d60
void World::terraflux_stage_7() {
    for (const Tile at : {Tile{2, 2}, Tile{42, 1}, Tile{16, 27}, Tile{24, 27}}) drop_bonus(kWeaponBonus, at);
    for (const Tile at : {Tile{21, 21}, Tile{22, 23}}) grid_.at(at) |= kStatic | kTaken;
}

// 0x5075a0 (ai_b7.cpp)
void World::terraflux_7() {
    if (next_.weapon < 0) {
        const int weapon = kRockets + draw(3);  // or a Homing Missile or a Mine Spreader
        const int legs = draw(4);               // 2-Legs, 4-Legs, Kangaroo or Caterpillar
        const int booster = draw(8);
        next_ = {weapon, legs, 0, booster == kCloakBooster ? kSpeedBooster : booster};
    }
    if (!bases_[human_].standing) return hunt_everywhere();
    const auto waiting = std::count_if(robots_.begin(), robots_.end(), [](const Robot& r) {
        return !r.dead && r.player == kComputer && r.patrol == kWaiting;
    });
    const int way = kOnItsWay + draw(kWayCount);
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i)
        if (!robots_[i].dead && robots_[i].player == kComputer) gather_and_storm(i, waiting >= kPack, way);
}

void World::gather_and_storm(int robot, bool together, int way) {
    Robot& r = robots_[robot];
    if (r.patrol < 0) {
        r.patrol = kComing;
    } else if (r.patrol == kComing) {
        if (r.next < 0) send(robot, kGathering);  // it looks after nobody
        if (kGathering.holds(tile_of(r.x, r.y))) r.patrol = kWaiting;
    } else if (r.patrol == kWaiting) {
        if (together) r.patrol = way;
    } else if (r.patrol < kStorming) {
        if (advance(robot, kWays[r.patrol - kOnItsWay])) r.patrol = kStorming;
    } else {
        storm_the_human(robot);
    }
}

}  // namespace rr
