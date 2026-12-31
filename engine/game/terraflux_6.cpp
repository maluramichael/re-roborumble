// Terraflux 6: three Rocket Launchers take the base of the human at once, so its first robot has to win alone. The
// others of the computer go rounds or lie in ambush, and nobody of them turns to an enemy it sees.
#include <algorithm>
#include <array>
#include <iterator>

#include "game/world.h"

namespace rr {
namespace {

constexpr int kComputer = 0;

// What a robot does once it has been on the cells of its errand.
enum class Then { kGuard, kAgain, kStorm, kAmbush };
struct Errand {
    Then then = Then::kGuard;
    int length = 0;
    std::array<Tile, 6> cells{};
};
// The first four are the posts beside the base for what it builds, each for one robot at a time.
constexpr int kPosts = 4;
constexpr Errand kErrands[] = {
    {Then::kGuard, 1, {{{5, 1}}}},
    {Then::kGuard, 1, {{{5, 3}}}},
    {Then::kGuard, 1, {{{5, 5}}}},
    {Then::kGuard, 1, {{{3, 4}}}},
    {Then::kStorm, 1, {{{40, 39}}}},
    {Then::kStorm, 1, {{{38, 42}}}},
    {Then::kStorm, 1, {{{43, 38}}}},
    {Then::kAgain, 6, {{{16, 39}, {16, 30}, {20, 30}, {20, 39}, {20, 30}, {16, 30}}}},
    {Then::kAgain, 4, {{{36, 23}, {40, 23}, {40, 26}, {36, 26}}}},
    {Then::kAgain, 4, {{{1, 27}, {7, 27}, {7, 43}, {1, 43}}}},
    {Then::kAmbush},
};
// patrol of a robot: ten times its errand and the cells of it reached, -1 while it has none.
constexpr int kSteps = 10;

// The robots of the setup, all on the 2-Legs of Red Star.
struct Placed {
    int weapon = 0, booster = -1;
    Tile at{};
    int errand = 0, reached = 0;
};
constexpr Placed kPlaced[] = {
    {kRockets, kSpeedBooster, {34, 39}, 4},    {kRockets, kSpeedBooster, {34, 42}, 5},
    {kRockets, kSpeedBooster, {34, 38}, 6},    {kRockets, kSpeedBooster, {16, 39}, 7},
    {kRockets, kSpeedBooster, {36, 23}, 8},    {kMagneton, kRangeBooster, {1, 27}, 9},
    {kMagneton, kRangeBooster, {7, 43}, 9, 2}, {kChainGun, kSpeedBooster, {8, 19}, 10},
    {kChainGun, kSpeedBooster, {5, 19}, 10},   {kChainGun, kSpeedBooster, {5, 24}, 10},
    {kChainGun, kSpeedBooster, {8, 24}, 10},
};
// Whoever leads the robots of the human springs the ambush here.
constexpr Tile kTrap{20, 10};

}  // namespace

// rr_soft.exe 0x507230. The rail cars: load_track.
void World::terraflux_stage_6() {
    drop_bonus(kSpeedBonus, {26, 34});
    drop_bonus(kWeaponBonus, {11, 15});
    drop_bonus(kDefenseBonus, {42, 2});
    for (const Placed& p : kPlaced) {
        add({kComputer, p.weapon, kTwoLegsFirepower, p.booster, (static_cast<float>(p.at.x) + 0.5f) * kCell,
             (static_cast<float>(p.at.y) + 0.5f) * kCell});
        robots_.back().patrol = p.errand * kSteps + p.reached;
    }
}

// 0x5064f0
void World::terraflux_6() {
    std::array<bool, kPosts> taken{};
    int built = static_cast<int>(orders_[kComputer].size());
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer || r.patrol >= kPosts * kSteps) continue;
        ++built;
        if (r.patrol >= 0) taken[r.patrol / kSteps] = true;
    }
    if (next_.weapon < 0 && built < kPosts) next_ = {kRockets, kTwoLegsFirepower, 0, kSpeedBooster};
    const auto oldest =
        std::find_if(robots_.begin(), robots_.end(), [&](const Robot& r) { return !r.dead && r.player == human_; });
    const int leader = oldest == robots_.end() ? -1 : static_cast<int>(oldest - robots_.begin());
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol >= 0) {
            run_errand(i, leader);
        } else if (const auto post = std::find(taken.begin(), taken.end(), false); post != taken.end()) {
            *post = true;
            r.patrol = static_cast<int>(post - taken.begin()) * kSteps;
        }
    }
}

void World::run_errand(int robot, int leader) {
    Robot& r = robots_[robot];
    const Errand& errand = kErrands[r.patrol / kSteps];
    const int reached = r.patrol % kSteps, past = reached - errand.length;
    const Tile at = tile_of(r.x, r.y);
    if (past < 0) {
        const Tile to = errand.cells[reached];
        if (r.next < 0) send(robot, {to, to});
        if (at == to) ++r.patrol;
    } else if (errand.then == Then::kAgain) {
        r.patrol -= reached;
    } else if (errand.then == Then::kStorm) {
        if (r.siege < 0) besiege(robot, human_);  // the wave of the falling base takes it along
    } else if (past == 0) {
        r.guarded = at;  // it ends its way (0x4401d0)
        ++r.patrol;
    } else if (past == 2) {
        if (leader >= 0 && r.order < 0) attack(robot, leader);
    } else {
        keep_guard(robot);
        if (errand.then == Then::kAmbush && leader >= 0 && tile_of(robots_[leader].x, robots_[leader].y) == kTrap)
            ++r.patrol;
    }
}

}  // namespace rr
