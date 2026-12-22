// The computer of mission 2 and the two heads that come with it.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

// Whether a way of at most five steps over free cells leads from one side of the cell to the other.
bool way_round(const rr::Grid& grid, rr::Tile wall) {
    std::vector<rr::Tile> front{{wall.x - 1, wall.y}};
    for (int step = 0; step < 5; ++step) {
        std::vector<rr::Tile> next;
        for (const rr::Tile t : front)
            for (int dx = -1; dx <= 1; ++dx)
                for (int dy = -1; dy <= 1; ++dy) {
                    const rr::Tile n{t.x + dx, t.y + dy};
                    if (n == rr::Tile{wall.x + 1, wall.y}) return true;
                    if (grid.inside(n) && grid.free(n, rr::kTaken) &&
                        std::find(next.begin(), next.end(), n) == next.end())
                        next.push_back(n);
                }
        front = next;
    }
    return false;
}

// A cell something stands on between two free ones, with a way round it, far from the robots and bases of A1.
rr::Tile behind_a_wall(const rr::World& world) {
    const rr::Grid& grid = world.grid();
    const auto far = [&](rr::Tile t) {
        for (const rr::Robot& r : world.robots())
            if (std::abs(tile_of(r).x - t.x) + std::abs(tile_of(r).y - t.y) < 12) return false;
        for (int p = 0; p < 2; ++p)
            if (std::abs(world.base(p).at.x - t.x) + std::abs(world.base(p).at.y - t.y) < 8) return false;
        return true;
    };
    for (int y = 1; y < grid.height - 1; ++y)
        for (int x = 1; x < grid.width - 1; ++x)
            if (grid.free({x - 1, y}, rr::kTaken) && !grid.free({x, y}, rr::kTaken) &&
                grid.free({x + 1, y}, rr::kTaken) && way_round(grid, {x, y}) && far({x, y}))
                return {x, y};
    return {-1, -1};
}

int lost(const rr::World& world, size_t robot) {
    return world.robots()[robot].max_hp - world.robots()[robot].hp;
}

}  // namespace

RE_TEST_DATA(a_homing_missile_flies_round_a_wall) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const int weapon : {2, 1}) {
        rr::World world(paks, 0, 1);
        const rr::Tile wall = behind_a_wall(world);
        check(wall.x >= 0, "A1 has such a place");
        const size_t mine = world.place(0, weapon, 0, {wall.x - 1, wall.y});
        const size_t other = world.place(1, 0, 0, {wall.x + 1, wall.y});
        int t = 0;
        while (lost(world, other) == 0 && ++t < 300) world.tick();
        if (weapon == 1) {
            check(lost(world, other) == 0 && world.shots_fired(0) == 0, "the rocket launcher sees nothing there");
            continue;
        }
        check(lost(world, other) == 42, "70 percent of the 60 of a trailed rocket");
        check(lost(world, mine) == 0, "the chain gun of the other one sees nothing");
        const int first = t;
        while (lost(world, other) == 42 && ++t < 600) world.tick();
        check(lost(world, other) == 84 && t - first == 108, "again after the 108 ticks of its reload");
    }
}

RE_TEST_DATA(a_pulse_goes_through_the_robots) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t gun = world.place(1, 9, 8, {17, 12});
    const size_t near = world.place(0, 0, 0, {19, 12}), far = world.place(0, 0, 0, {21, 12});
    int t = 0;
    while (lost(world, far) == 0 && ++t < 300) world.tick();
    check(lost(world, near) == 42 && lost(world, far) == 42, "one pulse, 42 to each of the two");
    const int shots = world.shots_fired(1);
    while (world.shots_fired(1) == shots && ++t < 600) world.tick();
    check(!world.robots()[gun].dead && world.reload_time(9) == 96, "a pulse gun takes 96 ticks between two shots");
}

// 2300 buy two robots with a pulse gun on two legs and six with a laser, jet car legs and the speed booster.
RE_TEST_DATA(the_computer_of_mission_2_builds_guards_and_hunters) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 2);
    check(world.robots().empty() && world.funds(1) == 2300, "it starts without robots");
    for (int t = 0; t < 30; ++t) world.tick();
    check(world.orders(1).size() == 8 && world.funds(1) == 100, "all it can pay for is ordered at once");

    std::vector<size_t> built;
    bool posted = false, attacked = false;
    for (int t = 0; t < 12000 && !(posted && attacked && built.size() >= 8); ++t) {
        world.tick();
        built.clear();
        for (size_t i = 0; i < world.robots().size(); ++i)
            if (world.robots()[i].player == 1) built.push_back(i);
        if (built.size() < 2) continue;
        posted = true;
        for (int g = 0; g < 2; ++g) {
            const rr::Robot& r = world.robots()[built[g]];
            const rr::Tile at = tile_of(r);
            posted &= r.next < 0 && at.y == 22 && (at.x == 21 || at.x == 22);
        }
        attacked |= world.base(0).energy < world.full_energy() || world.base(0).stages < 3;
    }
    check(built.size() >= 8, "eight robots");
    for (size_t n = 0; n < 8 && n < built.size(); ++n) {
        const rr::Robot& r = world.robots()[built[n]];
        check(n < 2 ? r.weapon == 9 && r.legs == 8 && r.booster == -1 : r.weapon == 8 && r.legs == 12 && r.booster == 0,
              "robot " + std::to_string(n + 1));
    }
    // The jet car walks 6 a move and the speed booster gives it two moves a tick, the guards on two legs have one.
    float hunter = 0, guard = 0;
    for (int t = 0; t < 200 && built.size() >= 3; ++t) {
        std::vector<rr::Robot> before = world.robots();
        world.tick();
        for (size_t i = 0; i < before.size(); ++i) {
            const rr::Robot &a = before[i], &b = world.robots()[i];
            if (a.player != 1 || !a.stepping || !b.stepping) continue;
            float& most = a.legs == 12 ? hunter : guard;
            most = std::max(most, std::hypot(b.x - a.x, b.y - a.y));
        }
    }
    check(std::abs(hunter - 12) < 0.1f, "a hunter goes " + std::to_string(hunter) + " a tick");
    check(rr::legs_mask(12) == rr::legs_mask(8), "and wades like two legs");
    check(posted, "the two guards stand in the middle of the map");
    check(attacked, "the others find the base of the player");
    check(world.outcome() == rr::Outcome::kRunning, "which alone does not lose the mission yet");
}

// rr_soft.exe 0x4f4380: the funds of a destroyed robot go back to its owner, the computer too. The computer spends
// them at once.
RE_TEST_DATA(the_computer_gets_the_funds_of_its_robots_back) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 2);
    for (int t = 0; t < 30; ++t) world.tick();
    check(world.funds(1) == 100, "the computer has 100 left");
    const size_t other = world.place(1, 0, 0, {20, 36});
    std::vector<size_t> squad;
    for (int x = 17; x < 24; ++x)
        if (world.grid().free({x, 38}, rr::kTaken)) squad.push_back(world.place(0, 1, 0, {x, 38}));
    for (const size_t i : squad) world.attack(i, other);
    for (int t = 0; t < 2000 && !world.robots()[other].dead; ++t) world.tick();
    check(world.robots()[other].dead, "the robot falls");
    for (int t = 0; t < 600 && !world.souls().empty(); ++t) world.tick();
    for (int t = 0; t < 3; ++t) world.tick();
    check(world.funds(1) == 100 + 200 - 250, "its 200 are back and go into the next robot");
}

// What the player has to see of an attack: the head of the enemy fires (its animation and sound hang on that), its
// bolt takes hit points and bursts on the robot.
RE_TEST_DATA(an_enemy_in_range_attacks_and_its_hit_bursts) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    const rr::Robot enemy = world.robots().front();
    check(enemy.player == 1 && enemy.weapon == 8, "the computer of A1 has lasers");
    const rr::Tile at = tile_of(enemy);
    rr::Tile spot{-1, -1};
    for (int dx = 3; dx < 8 && spot.x < 0; ++dx)
        if (world.grid().free({at.x - dx, at.y}, rr::kTaken)) spot = {at.x - dx, at.y};
    const size_t mine = world.place(0, 0, 0, spot);
    bool fired = false, burst = false;
    while (!burst && world.ticks() < 1500 && !world.robots()[mine].dead) {
        world.tick();
        for (const rr::Robot& r : world.robots()) fired |= r.player == 1 && r.shot_at == world.ticks();
        for (const rr::Blast& b : world.blasts()) burst |= b.hit && b.robot == mine;
    }
    check(fired, "a head of the computer fires");
    check(lost(world, mine) > 0, "and hurts");
    check(burst, "the hit bursts on the robot");
}
