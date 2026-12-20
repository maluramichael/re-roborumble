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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
