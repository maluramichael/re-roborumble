// What Red Star 4 brings: floor switches and gates, the convoy and the mine spreader.

#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

const rr::Gate* gate_at(const rr::World& world, rr::Tile door) {
    for (const rr::Gate& gate : world.gates())
        if (gate.door == door) return &gate;
    return nullptr;
}

template <typename Done>
int ticks_until(rr::World& world, int limit, const Done& done) {
    int t = 0;
    while (!done() && t < limit) world.tick(), ++t;
    return t;
}

}  // namespace

// The cells of the original in mission A1, read from the running rr_soft.exe with the oracle's peek.
RE_TEST_DATA(a_turned_obstacle_lies_left_of_or_above_its_cell) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const rr::World world(paks, 0, 1);
    const auto row = [&](int y) {
        std::string out;
        for (int x = 0; x < world.grid().width; ++x) out += world.grid().at({x, y}) & rr::kTaken ? '#' : '.';
        return out;
    };
    check(row(3) == "#...############.............#.....#...##", "row 3: " + row(3));
    check(row(5) == "####............#..................#...##", "row 5: " + row(5));
    check(row(8) == "#...############............######.....##", "row 8: " + row(8));
}

RE_TEST_DATA(a_floor_switch_holds_its_gate_open_and_a_closing_gate_crushes) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 4);
    check(world.gates().size() == 4, "four gates");
    for (const rr::Tile door : {rr::Tile{7, 14}, {7, 20}, {7, 26}, {7, 32}}) {
        const rr::Gate* gate = gate_at(world, door);
        check(gate && !world.grid().free(door, rr::kTaken), "shut at " + std::to_string(door.y));
    }
    const rr::Gate& gate = *gate_at(world, {7, 26});
    check(gate.switches == std::vector<rr::Tile>{{7, 25}} && gate.state == rr::Gate::kShut && gate.frames > 30,
          "one switch in front of it");

    const size_t holder = world.place(0, 0, 0, {7, 25});
    world.tick();
    check(gate.open && world.grid().free({7, 26}, rr::kTaken), "the way is free at once");
    const int opening = ticks_until(world, 100, [&] { return gate.state == rr::Gate::kOpen; });
    check(gate.state == rr::Gate::kOpen && gate.frame == 30, "the doors are open after " + std::to_string(opening));

    const size_t victim = world.place(0, 0, 0, {7, 26});
    check(world.move(holder, {7, 23}), "the holder walks off");
    // The base lies north of it: the way off leads round, so the column changes first.
    const auto off = [&] {
        const rr::Robot& r = world.robots()[holder];
        return static_cast<int>(r.x) / 200 != 7 || static_cast<int>(r.y) / 200 != 25;
    };
    ticks_until(world, 300, off);
    check(off() && gate.open, "still open");
    const int held = ticks_until(world, 300, [&] { return !gate.open; });
    check(held == 99, "for 100 ticks: " + std::to_string(held));
    check(world.robots()[victim].dead && world.losses() == 1, "the robot under the gate is crushed");
    check(!world.grid().free({7, 26}, rr::kTaken), "the way is shut");
    ticks_until(world, 100, [&] { return gate.state == rr::Gate::kShut; });
    check(gate.state == rr::Gate::kShut && gate.frame == 0, "the doors are shut again");
}

// rr_soft.exe 0x4ea9a0 and 0x4eb660: a glow rises 4 of 256 a tick to the top of its sine while the switch is held and
// runs on to the end once it is let go; a new press lights another one.
RE_TEST_DATA(a_pressed_floor_switch_glows) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 4);
    check(world.glows().empty(), "dark without a robot");
    const size_t holder = world.place(0, 0, 0, {7, 25});
    world.tick();
    check(world.glows().size() == 1 && world.glows()[0].at == rr::Tile{7, 25} && world.glows()[0].phase == 4,
          "lit at once");
    for (int t = 0; t < 40; ++t) world.tick();
    check(world.glows().size() == 1 && world.glows()[0].phase == 64, "stays at the top");
    check(world.move(holder, {7, 23}), "it walks off");
    ticks_until(world, 300, [&] { return world.glows()[0].phase > 64; });
    check(world.glows()[0].phase == 68, "on to the end");
    const int fading = ticks_until(world, 100, [&] { return world.glows().empty(); });
    check(fading == 15, "gone after " + std::to_string(fading) + " more ticks");
}

// The same with the fan switch of mission A5, 20 a tick up and down (0x4f90e0).
RE_TEST_DATA(the_fan_switch_glows) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 5);
    const size_t holder = world.place(0, 0, 0, {22, 33});
    for (int t = 0; t < 10; ++t) world.tick();
    check(world.glows().size() == 1 && world.glows()[0].phase == 64, "full");
    check(world.move(holder, {22, 31}), "it walks off");
    const int fading = ticks_until(world, 300, [&] { return world.glows().empty(); });
    check(fading > 3 && fading < 100, "gone after " + std::to_string(fading) + " ticks");
}

// rr_soft.exe 0x4443d0: the mine spreader needs no look at a robot. A chain gun in the same place does not fire.
// Its head reaches 399, so only the range booster takes it past a wall with a cell on each side.
RE_TEST_DATA(a_mine_spreader_mines_a_robot_behind_a_wall) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    for (const int weapon : {3, 0}) {
        rr::World world(paks, 0, 2);
        const rr::Tile base = world.base(1).at;  // open ground, four cells to each side
        const auto cell = [&](int away) { return rr::Tile{base.x + away, base.y - away}; };
        // World hands its map out to be read only, but this one is not const.
        const_cast<rr::Grid&>(world.grid()).at(cell(2)) |= rr::kTaken;
        const size_t robot = world.place(0, weapon, 0, cell(3), rr::kRangeBooster);
        const size_t victim = world.place(1, 0, 0, cell(1));
        ticks_until(world, 100, [&] { return world.robots()[victim].mine > 0; });
        check((world.robots()[victim].mine > 0) == (weapon == 3), "weapon " + std::to_string(weapon));
        check(weapon == 3 || world.shots_fired(0) == 0, "the chain gun has no line");
        check(!world.robots()[robot].dead, "the shooter lives");
    }
}

// rr_soft.exe 0x4a96b1: the gate hurts as a shot does (0x43faf0), which a folded cube and the alien chassis ignore.
RE_TEST_DATA(a_closing_gate_spares_a_folded_cube_and_the_alien_chassis) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    for (const int legs : {rr::kCubeLegs, rr::kAlienLegs}) {
        rr::World world(paks, 0, 4);
        const rr::Gate& gate = *gate_at(world, {7, 26});
        const size_t holder = world.place(0, 0, 0, {7, 25});
        ticks_until(world, 100, [&] { return gate.state == rr::Gate::kOpen; });
        const size_t victim = world.place(0, 0, legs, {7, 26});
        check(world.move(holder, {7, 23}), "the holder walks off");
        ticks_until(world, 600, [&] { return !gate.open; });
        const rr::Robot& r = world.robots()[victim];
        check(!gate.open && r.morph == rr::kFolded, "shut, the cube still folded");
        check(!r.dead && r.hp == r.max_hp, legs == rr::kCubeLegs ? "the cube is unharmed" : "so is the alien");
    }
}

// Nobody of the player fights: the lasers of the escort lie in wait south of the walls, and the convoy drives from the
// start to the tunnel.
RE_TEST_DATA(the_convoy_of_red_star_4_reaches_the_tunnel) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 4);
    size_t carrier = world.robots().size();
    for (size_t i = 0; i < world.robots().size(); ++i)
        if (world.robots()[i].weapon == 5) carrier = i;
    check(world.robots().size() == 8 && carrier < 8, "eight robots, one of them with the prototype");
    const auto cell = [&](size_t i) {
        return rr::Tile{static_cast<int>(world.robots()[i].x) / 200, static_cast<int>(world.robots()[i].y) / 200};
    };
    for (int t = 0; t < 4000; ++t) world.tick();
    int waiting = 0;
    for (size_t i = 0; i < world.robots().size(); ++i)
        for (const rr::Tile at : {rr::Tile{2, 34}, rr::Tile{10, 34}, rr::Tile{10, 38}})
            waiting += world.robots()[i].weapon == 8 && cell(i).x == at.x && cell(i).y == at.y;
    check(waiting == 3, "three lasers in wait");
    const int left = ticks_until(world, 30000, [&] { return world.outcome() != rr::Outcome::kRunning; });
    check(left > 0 && world.outcome() == rr::Outcome::kLost, "lost");
    check(cell(carrier).y == 1, "the prototype is in the tunnel");
}

// Legs11 of reflux.ini, 210 energy: the escort of the computer walks on spider legs.
RE_TEST_DATA(the_escort_of_red_star_4_walks_on_spider_legs) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 4);
    size_t spider = world.robots().size();
    for (size_t i = 0; i < world.robots().size(); ++i)
        if (world.robots()[i].legs == 11 && world.robots()[i].weapon == 9) spider = i;
    if (spider == world.robots().size()) return check(false, "a pulse gun on spider legs");
    check(world.robots()[spider].hp == 210 * 5, "energy " + std::to_string(world.robots()[spider].hp));
    const float x = world.robots()[spider].x, y = world.robots()[spider].y;
    for (int t = 0; t < 300; ++t) world.tick();
    check(world.robots()[spider].x != x || world.robots()[spider].y != y, "it walks with the convoy");
}

// The mine spreader of the player: a mine on a robot goes off after 900 ticks, or with the first other hit.
RE_TEST_DATA(a_mine_destroys_a_robot_in_time_or_with_the_next_hit) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    for (const bool shot_at : {false, true}) {
        rr::World world(paks, 0, 4);
        for (int t = 0; t < 4000; ++t) world.tick();    // until a laser lies in wait at (10,38)
        world.drop_bonus(rr::kDefenseBonus, {11, 38});  // so that it outlives the laser
        const size_t spreader = world.place(0, 3, 3, {11, 38});
        size_t victim = 0;
        const auto mined = [&] {
            for (size_t i = 0; i < world.robots().size(); ++i)
                if (world.robots()[i].mine > 0) return victim = i, true;
            return false;
        };
        ticks_until(world, 600, mined);
        // by index: placing another robot moves them all
        check(world.robots()[victim].mine >= 899 && world.robots()[victim].player == 1,
              "a mine on a robot of the computer");
        if (shot_at) {
            world.drop_bonus(rr::kDefenseBonus, {11, 37});
            const size_t gunner = world.place(0, 0, 3, {11, 37});
            check(world.attack(gunner, victim), "the order to attack it");
        }
        const int fuse = world.robots()[victim].mine,
                  t = ticks_until(world, 1000, [&] { return world.robots()[victim].dead; });
        const rr::Robot& after = world.robots()[victim];
        std::printf("fuse %d, dead after %d, hp %d, mine %d, spreader dead %d, shots %d, reload %d\n", fuse, t,
                    after.hp, after.mine, world.robots()[spreader].dead, world.shots_fired(0), world.reload_time(3));
        if (shot_at)
            check(after.dead && after.mine > 0 && after.hp >= 0, "destroyed by one hit that alone would not");
        else
            check(after.dead && t == fuse, "destroyed by the mine");
    }
}

// On a base the mine takes mine_base_damage off it once its time is up.
RE_TEST_DATA(a_mine_on_a_base_goes_off_in_time) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 4);
    const rr::Tile base = world.base(1).at;
    world.drop_bonus(rr::kDefenseBonus, {base.x - 2, base.y});
    const size_t spreader = world.place(0, 3, 3, {base.x - 2, base.y});
    check(world.move(spreader, base), "the order to attack the base");
    ticks_until(world, 600, [&] { return world.base(1).mine > 0; });
    const int fuse = world.base(1).mine, before = world.base(1).energy;
    ticks_until(world, fuse, [&] { return false; });
    check(fuse >= 899 && world.base(1).mine == 0, "the mine has gone off");
    check(before - world.base(1).energy >= 100, "and has taken its damage");
}
