// The rules of a mission: costs, funds and production, without graphics.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/text.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using rr::test::ticks;
using rr::test::tile_of;

using re::test::check;

namespace {

std::vector<uint8_t> bytes(const std::string& s) {
    return {s.begin(), s.end()};
}

}  // namespace

RE_TEST(ini_sections_are_kept_apart) {
    const auto data = bytes("[Head1]\r\nMetalCost=150\r\nMetalCost=1\r\n[Head10]   # eraser\r\nMetalCost=200  # x\r\n");
    check(rr::ini_values(data).at("MetalCost") == "150", "without a section the first one counts");
    check(rr::ini_values(data, "Head1").at("MetalCost") == "150", "Head1 is not Head10");
    check(rr::ini_values(data, "Head10").at("MetalCost") == "200  # x", "a header with a comment");
    check(rr::ini_values(data, "Head2").empty(), "a section that is not there");
}

RE_TEST_DATA(world_builds_robots_in_a1) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t enemies = world.robots().size();
    check(enemies == 9, "the nine robots of the .ir");
    check(std::all_of(world.robots().begin(), world.robots().end(),
                      [](const rr::Robot& r) { return r.player == 1 && r.weapon == 8 && r.legs == 8; }),
          "they are the computer's lasers on two legs");

    // The prices of the build screen of the original: 200 for the chain gun, 250 for the rockets, on two legs.
    check(world.funds(0) == 1600, "Red Star 1 gives 1600");
    check(world.rules().cost(0, 0) == 200 && world.rules().cost(1, 0) == 250, "costs");
    // Measured on the original: 384 pictures at 60 a second for the first, 528 for the second, 5 ticks in 8.
    check(world.rules().ticks(200) == 384 * 5 / 8 && world.rules().ticks(250) == 528 * 5 / 8, "build times");

    check(!world.order(0, 2, 0) && !world.order(0, 0, 1) && !world.order(0, -1, 0), "parts A1 does not offer");
    check(world.funds(0) == 1600, "cost nothing");

    check(world.order(0, 0, 0) && world.order(0, 1, 0), "two orders");
    check(world.funds(0) == 1150, "are paid at once");
    ticks(world, 239);
    check(world.robots().size() == enemies, "not yet");
    check(world.orders(0).back().ticks_left == 330, "the second one waits");
    world.tick();
    check(world.robots().size() == enemies + 1, "the first one is built");
    const rr::Robot built = world.robots().back();
    // The base of the player is on cell 35,4; which cell around it is drawn by the random number of the logic.
    const int column = static_cast<int>(built.x) / 200 - 35, row = static_cast<int>(built.y) / 200 - 4;
    check(built.player == 0 && built.weapon == 0 && built.legs == 0 && std::max(std::abs(column), std::abs(row)) == 2,
          "two cells from the own base");
    check(built.hp == 500 && built.max_hp == 500, "100 InitialEnergy of the legs, five hit points each");
    ticks(world, 329);
    check(world.robots().size() == enemies + 1, "not yet");
    world.tick();
    check(world.robots().size() == enemies + 2 && world.orders(0).empty(), "the second one is built");

    while (world.order(0, 0, 0)) {
    }
    check(world.funds(0) == 150 && world.orders(0).size() == 5, "as far as the funds reach");
}

namespace {

// Ticks until the robot stands, checking every cell it enters. -1 if it does not stop.
int walk(rr::World& world, size_t robot, uint32_t blocking) {
    for (int t = 1; t <= 4000; ++t) {
        world.tick();
        const rr::Robot& r = world.robots()[robot];
        const uint32_t flags = world.grid().at(tile_of(r));  // a pipe bend may be grazed
        if ((flags & blocking) != 0 && (flags & rr::kCornerPiece) == 0) return -1;
        if (r.next < 0) return t;
    }
    return -1;
}

}  // namespace

RE_TEST(path_goes_round_a_wall) {
    // 7 by 7 with a border and a wall from the top down to y = 4 between the two ends.
    rr::Grid grid{7, 7, std::vector<uint32_t>(49, 0)};
    for (int i = 0; i < 7; ++i)
        for (const rr::Tile t : {rr::Tile{i, 0}, rr::Tile{i, 6}, rr::Tile{0, i}, rr::Tile{6, i}}) grid.at(t) = 1;
    for (int y = 1; y < 5; ++y) grid.at({3, y}) = 1;
    const std::vector<rr::Tile> way = rr::find_path(grid, 1, {1, 1}, {5, 1});
    check(!way.empty() && way.front() == rr::Tile{5, 1} && way.back() == rr::Tile{1, 1}, "goal first, start last");
    bool clean = true, joined = true;
    for (size_t i = 0; i < way.size(); ++i) {
        clean &= grid.free(way[i], 1);
        if (i > 0) joined &= std::abs(way[i].x - way[i - 1].x) <= 1 && std::abs(way[i].y - way[i - 1].y) <= 1;
    }
    check(clean && joined, "neighbouring free cells");
    check(std::any_of(way.begin(), way.end(), [](rr::Tile t) { return t == rr::Tile{3, 5}; }), "under the wall");
    grid.at({3, 5}) = 1;
    check(rr::find_path(grid, 1, {1, 1}, {5, 1}).empty(), "no way through a closed wall");
}

RE_TEST_DATA(world_walks_robots_in_a1) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t robot = world.robots().size();
    check(world.order(0, 0, 0), "one order");
    ticks(world, 240);
    check(world.robots().size() == robot + 1, "built");

    // The pipes and acid around the corner at the top left leave no way in.
    check(!world.move(robot, {2, 2}), "a closed corner");
    // Pipes lie between the base and both goals.
    // (The bottom of the map belongs to the computer's robots, which would shoot the walker.)
    for (const rr::Tile goal : {rr::Tile{20, 20}, rr::Tile{5, 14}}) {
        check(world.move(robot, goal), "has a way");
        const int took = walk(world, robot, rr::kStatic);
        const rr::Tile at = tile_of(world.robots()[robot]);
        std::printf("to %d,%d: %d ticks, stands at %d,%d\n", goal.x, goal.y, took, at.x, at.y);
        check(took > 0 && at == goal, "walks there over free cells");
    }
    // A goal on an obstacle gives a cell beside it.
    check((world.grid().at({5, 23}) & rr::kStatic) != 0, "a pipe");
    check(world.move(robot, {5, 23}) && walk(world, robot, rr::kStatic) > 0, "walks next to it");
    const rr::Tile at = tile_of(world.robots()[robot]);
    check(std::abs(at.x - 5) <= 1 && std::abs(at.y - 23) <= 1, "beside the pipe");
}

// Two orders measured on the original (tools/oracle/scenarios/walk.txt, docs/oracle.md): the robot the player builds
// first, sent by a click on the ground and then by one on the small map. All 1433 logged positions and directions were
// the engine's; kept here are the cells walked over, the ticks and where it ends.
RE_TEST_DATA(world_walks_as_the_original) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t robot = world.place(0, 0, 0, {35, 2});
    struct Order {
        rr::Tile to;
        int ticks;
        float x, y;
        int heading;
        std::vector<rr::Tile> way;
    };
    const Order orders[] = {
        {{38, 6}, 270, 7694.803f, 1296.402f, 32, {{35, 2}, {36, 2}, {37, 2}, {37, 3}, {37, 4}, {37, 5}, {38, 6}}},
        {{20, 21}, 1205, 4099.114f, 4296.088f, 64, {{38, 6},  {37, 6},  {37, 7},  {37, 6},  {36, 6},  {35, 6},
                                                    {34, 6},  {33, 6},  {32, 6},  {31, 6},  {30, 6},  {29, 6},
                                                    {28, 6},  {28, 7},  {27, 8},  {26, 8},  {26, 9},  {26, 10},
                                                    {25, 10}, {24, 10}, {24, 11}, {24, 12}, {23, 12}, {22, 13},
                                                    {22, 14}, {21, 14}, {20, 14}, {20, 15}, {20, 16}, {20, 17},
                                                    {20, 18}, {20, 19}, {20, 20}, {20, 21}}},
    };
    for (const Order& order : orders) {
        std::vector<rr::Tile> way{tile_of(world.robots()[robot])};
        check(world.move(robot, order.to), "has a way");
        int ticks = 0;
        do {
            world.tick();
            ++ticks;
            const rr::Tile at = tile_of(world.robots()[robot]);
            if (at != way.back()) way.push_back(at);
        } while (world.robots()[robot].next >= 0 && ticks < 4000);
        const rr::Robot& r = world.robots()[robot];
        std::printf("to %d,%d: %d ticks, at %.3f %.3f\n", order.to.x, order.to.y, ticks, r.x, r.y);
        check(way == order.way, "the way of the original");
        check(ticks == order.ticks, "its arrival time");
        check(std::fabs(r.x - order.x) < 0.01f && std::fabs(r.y - order.y) < 0.01f && r.heading == order.heading,
              "where and how it stands");
    }
}

// A robot that stands is not walked over: the way goes round it, and an order onto it ends beside it.
RE_TEST_DATA(robots_block_each_other) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t standing = world.place(0, 0, 0, {20, 12});
    const size_t walking = world.place(0, 0, 0, {17, 12});
    const rr::Tile taken{20, 12};
    check(world.move(walking, {23, 12}), "has a way");
    int ticks = 0;
    bool through = false;
    do {
        world.tick();
        through |= tile_of(world.robots()[walking]) == taken;
    } while (world.robots()[walking].next >= 0 && ++ticks < 4000);
    check(tile_of(world.robots()[walking]) == rr::Tile{23, 12} && !through, "goes round the other");
    check(world.move(walking, taken), "onto the other one");
    ticks = 0;
    do world.tick();
    while (world.robots()[walking].next >= 0 && ++ticks < 4000);
    const rr::Tile at = tile_of(world.robots()[walking]);
    check(at != taken && std::abs(at.x - taken.x) <= 1 && std::abs(at.y - taken.y) <= 1, "beside it");
    check(tile_of(world.robots()[standing]) == taken, "which stays");
}

// The masks of the other chassis, on a grid with a strip of one kind of ground between start and goal.
RE_TEST(chassis_have_their_own_cell_masks) {
    const auto crosses = [](uint32_t strip, int legs) {
        rr::Grid grid{7, 5, std::vector<uint32_t>(35, 0)};
        for (int i = 0; i < 7; ++i)
            for (const rr::Tile t : {rr::Tile{i, 0}, rr::Tile{i, 4}}) grid.at(t) = 0x2800011;
        for (int i = 0; i < 5; ++i)
            for (const rr::Tile t : {rr::Tile{0, i}, rr::Tile{6, i}}) grid.at(t) = 0x2800011;
        for (int y = 1; y < 4; ++y) grid.at({3, y}) = strip;
        return !rr::find_path(grid, rr::legs_mask(legs) & ~rr::kTaken, {1, 2}, {5, 2}).empty();
    };
    const uint32_t shallow = rr::kWater | rr::kPit, deep = shallow | 0x10000 | 0x20000 | 0x1000000;
    const uint32_t acid = rr::kAcid, high = 0x8800021, pipe = 0x800001;
    // Which of the 17 legs get over each strip, one bit each.
    const auto who = [&](uint32_t strip) {
        uint32_t bits = 0;
        for (int legs = 0; legs < rr::kParts; ++legs) bits |= crosses(strip, legs) ? 1u << legs : 0u;
        return bits;
    };
    const uint32_t flyers = 1u << 6 | 1u << 14, jet = 1u << 10, swimmers = 1u << 5 | 1u << 13;
    // Without the taken bit of the player's search, as the order of a player searches.
    check(who(shallow) == (flyers | swimmers | 1u << 1 | 1u << 2), "four legs and the kangaroo wade");
    check(who(deep) == (flyers | swimmers), "only they cross deep water");
    check(who(acid) == flyers, "only what flies crosses acid");
    check(who(high) == flyers, "a high obstacle stops the jet pack too");
    check((who(pipe) & (flyers | jet)) == (flyers | jet), "they fly over a pipe");
}

RE_TEST(straight_line_ends_before_the_first_taken_cell) {
    rr::Grid grid{7, 5, std::vector<uint32_t>(35, 0)};
    const std::vector<rr::Tile> open{{5, 3}, {4, 3}, {3, 2}, {2, 2}, {1, 1}};
    check(rr::straight_line(grid, {1, 1}, {5, 3}) == open, "goal first, start last");
    grid.at({3, 2}) = rr::kWater;
    check(rr::straight_line(grid, {1, 1}, {5, 3}) == open, "water is not taken");
    grid.at({4, 3}) = rr::kTaken;
    check(rr::straight_line(grid, {1, 1}, {5, 3}) == std::vector<rr::Tile>{{3, 2}, {2, 2}, {1, 1}}, "up to it");
    const std::vector<rr::Tile> down = rr::straight_line(grid, {2, 4}, {1, 0});
    check(down.front() == rr::Tile{1, 0} && down.back() == rr::Tile{2, 4} && down.size() == 5,
          "a steep one, backwards");
}

namespace {

// Ticks until `done`, at most 4000.
template <class Done>
bool run_until(rr::World& world, Done done) {
    for (int t = 0; t < 4000; ++t) {
        world.tick();
        if (done()) return true;
    }
    return false;
}

}  // namespace

// Columns 8 and 9 of A1 are a corridor two cells wide between pipes, the way round it is far longer.
RE_TEST_DATA(a_standing_robot_steps_aside_and_comes_back) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t first = world.place(0, 0, 0, {8, 18}), second = world.place(0, 0, 0, {9, 18});
    const size_t walker = world.place(0, 0, 0, {8, 16});
    const auto at = [&](size_t i) { return tile_of(world.robots()[i]); };
    check(world.move(walker, {8, 21}), "has a way");
    check(run_until(world, [&] { return world.robots()[first].next >= 0; }), "the one in the way is asked");
    check(at(walker) == rr::Tile{8, 17}, "by the robot in front of it");
    check(world.move(walker, {8, 16}), "which now turns back");
    check(run_until(world, [&] { return world.robots()[first].next < 0; }) && at(first) == rr::Tile{8, 19},
          "one cell on, away from the walker");
    check(run_until(world, [&] { return at(first) == rr::Tile{8, 18} && world.robots()[first].next < 0; }),
          "and back again");
    check(at(second) == rr::Tile{9, 18}, "the other one stays");
}

RE_TEST_DATA(standing_robots_make_room_in_turn) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t first = world.place(0, 0, 0, {8, 18}), second = world.place(0, 0, 0, {9, 18});
    const size_t behind = world.place(0, 0, 0, {8, 19});
    const size_t walker = world.place(0, 0, 0, {8, 16});
    const auto at = [&](size_t i) { return tile_of(world.robots()[i]); };
    check(world.move(walker, {8, 22}), "has a way");
    check(run_until(world, [&] { return world.robots()[behind].next >= 0 && world.robots()[first].next >= 0; }),
          "the one behind goes first, the one in the way follows");
    check(run_until(world, [&] { return world.robots()[walker].next < 0; }), "the walker stops");
    check(at(walker).y >= 21 && at(walker).x >= 8 && at(walker).x <= 9, "through the corridor");
    check(at(second) == rr::Tile{9, 18} && at(first) != rr::Tile{8, 18} && at(behind) != rr::Tile{8, 19},
          "the two in the way have moved");
}

// A robot of another chassis walks into the corner the pipes and acid close for two legs.
RE_TEST_DATA(propeller_legs_cross_the_closed_corner) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t robot = world.place(0, 0, 6, {35, 2});
    check(world.move(robot, {2, 2}), "has a way");
    check(run_until(world, [&] { return world.robots()[robot].next < 0; }) &&
              tile_of(world.robots()[robot]) == rr::Tile{2, 2},
          "and gets there");
}

namespace {

// A robot of the player and one of the computer three cells apart on open ground, far from the robots of the map.
struct Duel {
    rr::World world;
    size_t mine, other;
    Duel(const rr::PakSet& paks, int weapon)
        : world(paks, 0, 1), mine(world.place(0, weapon, 0, {17, 12})), other(world.place(1, 0, 0, {20, 12})) {}
    // Ticks until the computer's robot loses hit points; how many.
    int next_hit(int& ticks) {
        const int before = world.robots()[other].hp;
        ticks = 0;
        do world.tick();
        while (++ticks < 2000 && world.robots()[other].hp == before);
        return before - world.robots()[other].hp;
    }
};

}  // namespace

RE_TEST_DATA(weapons_of_a1_do_the_damage_of_the_original) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    int ticks = 0;
    // 70 percent of the firepower: chain gun 3 x 4, two rockets of 25 (17.5 comes out as 17, as measured on the
    // oracle), a bolt of 10.
    Duel chain(paks, 0);
    check(chain.next_hit(ticks) == 8, "chain gun");
    check(chain.next_hit(ticks) == 8 && ticks == 36, "again after 36 ticks");
    Duel rockets(paks, 1);
    check(rockets.next_hit(ticks) == 34, "both rockets");
    // They fly, and the other robot walks up meanwhile: the reload shows between two shots.
    int first = 0, between = 0;
    size_t before = rockets.world.shots().size();
    for (int t = 1; between == 0 && t < 2000; ++t) {
        rockets.world.tick();
        const size_t now = rockets.world.shots().size();
        if (now == 2 && before == 0) {
            if (first == 0)
                first = t;
            else
                between = t - first;
        }
        before = now;
    }
    check(between == 72, "again after 72 ticks");
    Duel laser(paks, 8);
    check(laser.next_hit(ticks) == 7, "the first bolt");
    check(laser.next_hit(ticks) == 7 && ticks == 13, "the second one 13 ticks later");
}

// Measured on the oracle (rr_soft.exe GOG 1.08, scenarios/fight.txt with trace): two rockets flying towards +y from a
// robot at x 3699.104. These are the x of the one that starts 70 to the side of +x, one turn of 16 ticks; the other one
// mirrors it, both move 70 along y each tick.
RE_TEST_DATA(rockets_swing_as_in_the_original) {
    const float measured[] = {3729.104f, 3692.149f, 3663.865f, 3648.558f, 3648.558f, 3663.865f, 3692.149f, 3729.104f,
                              3769.104f, 3806.060f, 3834.344f, 3849.651f, 3849.651f, 3834.344f, 3806.060f, 3769.104f};
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    // Along an open column, seen seven cells away; head 14 never fires.
    const size_t mine = world.place(0, 1, 0, {12, 8}, rr::kRangeBooster);
    world.place(1, 14, 0, {12, 15});
    for (int t = 0; world.shots().empty() && t < 600; ++t) world.tick();
    check(world.shots().size() == 2, "two rockets");
    const float x = world.robots()[mine].x, y = world.robots()[mine].y;
    for (int i = 0; i < 16; ++i) {
        check(world.shots().size() == 2, "both still fly");
        for (const rr::Shot& shot : world.shots()) {
            const float side = static_cast<float>(shot.side);
            check(std::abs(shot.x - x - side * (measured[i] - 3699.104f)) < 0.01f, "swings as measured");
            check(std::abs(shot.y - y - 70.0f * static_cast<float>(i + 1)) < 0.01f, "70 a tick");
        }
        world.tick();  // the tick that fired them has flown them once already
    }
}

// rr_soft.exe 0x43faf0: a propeller takes what others take while it stands, under way any hit brings it down.
RE_TEST_DATA(any_hit_brings_down_a_propeller_under_way) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    for (const bool flies : {false, true}) {
        rr::World world(paks, 0, 1);
        const size_t target = world.place(0, 0, rr::kPropellerLegs, {17, 12}, rr::kShieldBooster);
        world.place(1, 0, 0, {20, 12});
        const int full = world.robots()[target].hp;
        if (flies) check(world.move(target, {17, 2}), "has a way");
        check(run_until(world, [&] { return world.robots()[target].hp < full; }), "is hit");
        const rr::Robot& r = world.robots()[target];
        check(r.dead == flies, flies ? "destroyed in the air" : "alive on the ground");
        if (!flies) check(full - r.hp == 6, "a chain gun through the shield booster: " + std::to_string(full - r.hp));
    }
}

// rr_soft.exe 0x43faf0 and 0x43fe20
RE_TEST_DATA(nothing_harms_the_alien_chassis) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    for (const int weapon : {1, 3}) {  // rockets, a mine
        rr::World world(paks, 0, 1);
        const size_t target = world.place(1, 0, rr::kAlienLegs, {20, 12});
        world.place(0, weapon, 0, {17, 12});
        const int full = world.robots()[target].hp;
        bool mined = false;
        for (int i = 0; i < 1500; ++i) {
            world.tick();
            mined |= world.robots()[target].mine > 0;
        }
        const rr::Robot& r = world.robots()[target];
        check(world.shots_fired(0) > 0 || mined, "was shot at");
        check(mined == (weapon == 3), "a mine sticks to it");
        check(!r.dead && r.hp == full, "unharmed");
    }
}

RE_TEST_DATA(nothing_fires_through_a_wall) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    // Any obstacle with a free cell on both sides of it.
    const rr::Grid& grid = world.grid();
    rr::Tile wall{0, 0};
    for (int y = 3; y < 20 && wall.x == 0; ++y)
        for (int x = 2; x < grid.width - 2; ++x)
            if ((grid.at({x, y}) & rr::kStatic) != 0 && grid.free({x - 1, y}, rr::kTaken) &&
                grid.free({x + 1, y}, rr::kTaken)) {
                wall = {x, y};
                break;
            }
    check(wall.x != 0, "an obstacle");
    const size_t mine = world.place(0, 0, 0, {wall.x - 1, wall.y});
    const size_t other = world.place(1, 0, 0, {wall.x + 1, wall.y});
    world.tick();
    check(world.robots()[mine].aim < 0 && world.robots()[other].aim < 0, "they do not see each other");
}

// The computer's robots wait; once one of them sees an enemy, all of them go for it.
RE_TEST_DATA(a1_enemies_attack_together) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const auto ordered = [&] {
        return std::count_if(world.robots().begin(), world.robots().end(),
                             [](const rr::Robot& r) { return r.player == 1 && r.order >= 0; });
    };
    ticks(world, 300);
    check(ordered() == 0, "they wait");
    const rr::Tile near = tile_of(world.robots().front());
    const size_t scout = world.place(0, 0, 0, {near.x, near.y - 4});
    ticks(world, 60);  // a look takes up to 39 ticks
    check(ordered() == 9, "all nine");
    check(world.robots()[scout].hp < 500 || world.robots()[scout].seen.size() > 0, "it is seen or hit");
}

// The end of the mission, both ways. Robots are put next to the computer's without paying for them.
RE_TEST_DATA(a1_is_won_and_lost) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    for (const bool strong : {false, true}) {
        rr::World world(paks, 0, 1);
        const std::vector<rr::Robot> enemies = world.robots();
        std::printf("enemies at");
        for (const rr::Robot& r : enemies) std::printf(" %d,%d", tile_of(r).x, tile_of(r).y);
        std::printf("\n");
        std::vector<size_t> mine;
        const rr::Tile first = tile_of(enemies.front());
        for (int ring = 3; ring < 9 && mine.size() < (strong ? 30u : 3u); ++ring)
            for (int x = first.x - ring; x <= first.x + ring && mine.size() < (strong ? 30u : 3u); ++x) {
                const rr::Tile at{x, first.y + ring};
                if (world.grid().inside(at) && world.grid().free(at, rr::kTaken))
                    mine.push_back(world.place(0, strong ? 1 : 0, 0, at));
            }
        const int funds = world.funds(0);
        int t = 0;
        while (world.outcome() == rr::Outcome::kRunning && ++t < 20000) {
            world.tick();
            // The player goes after the enemy that is left.
            for (const size_t i : mine)
                if (strong && t % 100 == 0 && world.robots()[i].order < 0)
                    for (size_t e = 0; e < enemies.size(); ++e)
                        if (world.attack(i, e)) break;
        }
        std::printf("%s after %d ticks, %d lost\n", world.outcome() == rr::Outcome::kWon ? "won" : "lost", t,
                    world.losses());
        if (strong) {
            check(world.outcome() == rr::Outcome::kWon, "thirty rocket robots win");
        } else {
            check(world.outcome() == rr::Outcome::kLost && world.losses() == 3, "the third loss loses");
            for (int i = 0; i < 400; ++i) world.tick();
            check(world.funds(0) == funds + 3 * 200, "the funds of destroyed robots come back");
        }
    }
}

namespace {

// 11 by 5 with a border, a strip of `width` columns of `kind` from x = 4 and nothing else.
rr::Grid strip_grid(uint32_t kind, int width) {
    rr::Grid grid{11, 5, std::vector<uint32_t>(55, 0)};
    for (int i = 0; i < 11; ++i)
        for (const rr::Tile t : {rr::Tile{i, 0}, rr::Tile{i, 4}}) grid.at(t) = 0x2800011;
    for (int i = 0; i < 5; ++i)
        for (const rr::Tile t : {rr::Tile{0, i}, rr::Tile{10, i}}) grid.at(t) = 0x2800011;
    for (int y = 1; y < 4; ++y)
        for (int x = 4; x < 4 + width; ++x) grid.at({x, y}) = kind;
    return grid;
}

// The longest jump of a way, 1 if it only walks.
int longest_move(const std::vector<rr::Tile>& way) {
    int longest = 1;
    for (size_t i = 1; i < way.size(); ++i)
        longest = std::max({longest, std::abs(way[i].x - way[i - 1].x), std::abs(way[i].y - way[i - 1].y)});
    return longest;
}

}  // namespace

// rr_soft.exe 0x4def00 and 0x4d7a90: the kangaroo and the teleporter search with eight more neighbours, the jumps of
// two and three cells along an axis.
RE_TEST(kangaroo_and_teleporter_jump_over_what_walkers_cannot) {
    const uint32_t kangaroo = rr::legs_mask(2) & ~rr::kTaken, teleporter = rr::legs_mask(9) & ~rr::kTaken;
    const auto find = [](const rr::Grid& grid, uint32_t mask, rr::Reach reach) {
        return rr::find_path(grid, mask, {2, 2}, {8, 2}, reach);
    };
    // Acid, two cells wide: a jump of three covers it, from the cell before to the one behind.
    const rr::Grid acid = strip_grid(rr::kAcid, 2);
    check(find(acid, kangaroo, rr::Reach::kWalk).empty(), "the kangaroo walks no way over acid");
    const std::vector<rr::Tile> hop = find(acid, kangaroo, rr::Reach::kHop);
    check(!hop.empty() && hop.front() == rr::Tile{8, 2} && hop.back() == rr::Tile{2, 2}, "it jumps over acid");
    check(longest_move(hop) == 3, "in one jump of three");
    const std::vector<rr::Tile> beam = find(acid, teleporter, rr::Reach::kTeleport);
    check(!beam.empty() && longest_move(beam) == 3, "and the teleporter too");
    // Three wide is too far for both.
    const rr::Grid wide = strip_grid(rr::kAcid, 3);
    check(find(wide, kangaroo, rr::Reach::kHop).empty() && find(wide, teleporter, rr::Reach::kTeleport).empty(),
          "a jump of four is too long");
    // A tall wall stops the kangaroo, which flies over everything else, but not the teleporter.
    const rr::Grid wall = strip_grid(0x8800021, 1);
    check(find(wall, kangaroo, rr::Reach::kHop).empty(), "a tall wall stops the kangaroo");
    const std::vector<rr::Tile> through = find(wall, teleporter, rr::Reach::kTeleport);
    check(!through.empty() && longest_move(through) > 1, "the teleporter goes over it");
    // A wall that is not tall (a pipe: taken and static, without the bit 0x20) does not stop a hop.
    const rr::Grid pipe = strip_grid(0x800001, 1);
    const std::vector<rr::Tile> over = find(pipe, kangaroo, rr::Reach::kHop);
    check(!over.empty() && longest_move(over) > 1, "the kangaroo jumps over a pipe");
    // The kangaroo must stand on a free cell to jump from it (0x4def00), the teleporter need not.
    rr::Grid wet = strip_grid(rr::kAcid, 2);
    for (int y = 1; y < 4; ++y) wet.at({3, y}) = rr::kAcid;
    check(rr::find_path(wet, kangaroo, {3, 2}, {6, 2}, rr::Reach::kHop).empty(), "the kangaroo jumps from a free cell");
    check(!rr::find_path(wet, teleporter, {3, 2}, {6, 2}, rr::Reach::kTeleport).empty(), "the teleporter from any");
    check(rr::wall_between(wall, {3, 2}, {5, 2}) && !rr::wall_between(wall, {3, 2}, {4, 2}), "cells strictly between");
    check(!rr::wall_between(wall, {5, 2}, {7, 2}) && !rr::wall_between(pipe, {3, 2}, {5, 2}), "only tall ones count");
    // A walker never jumps.
    check(longest_move(rr::find_path(strip_grid(0, 3), kangaroo, {2, 2}, {8, 2})) == 1, "walkers take single steps");
}

// rr_soft.exe 0x44e8f0: the jet pack tests the height map once more, against max_jetpack_obstacle_height, but that is
// 0 in adjust.ini and the map never rises above 0, so the test never stops it and the mask decides alone.
RE_TEST_DATA(the_jet_pack_has_no_limit_but_its_mask) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto adjust = rr::ini_values(paks.read("adjust.ini"));
    check(std::atof(adjust.at("max_jetpack_obstacle_height").c_str()) == 0, "the limit of the height map is 0");
    check(rr::reach_of(10) == rr::Reach::kWalk, "the jet pack walks like the others");
    check(rr::legs_mask(10) == 0xb538000, "with its own mask");
}

// rr_soft.exe 0x44e530: it rises 5 a tick until it is within 5 of jetpack_height (100) above what lies below it, over
// an obstacle that high above the obstacle (0x44e320).
RE_TEST_DATA(a_jet_pack_flies_100_above_ground_and_obstacles) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    int crossed = 0;
    for (int level = 1; level <= 16; ++level) {
        rr::World world(paks, 0, level);
        const rr::Grid grid = world.grid();
        // A low obstacle with open, level ground on both sides of it.
        rr::Tile pipe{-1, -1};
        for (int y = 1; y < grid.height - 1; ++y)
            for (int x = 2; x < grid.width - 2 && pipe.x < 0; ++x) {
                const bool low = (grid.at({x, y}) & rr::kStatic) && grid.free({x, y}, rr::legs_mask(rr::kJetPack)) &&
                                 grid.top(x * 200.0f + 100, y * 200.0f + 100) > 20 &&
                                 grid.top(x * 200.0f + 100, y * 200.0f + 100) < 200;
                if (low && grid.at({x - 1, y}) == 0 && grid.at({x + 1, y}) == 0 && grid.at({x - 2, y}) == 0)
                    pipe = {x, y};
            }
        if (pipe.x < 0) continue;
        const size_t robot = world.place(0, 0, rr::kJetPack, {pipe.x - 1, pipe.y});
        const auto hover = [&] { return world.robots()[robot].hover; };
        check(hover() == 10, "it starts on the ground");
        world.tick();
        check(hover() == 15, "5 up in a tick");
        for (int i = 0; i < 40; ++i) world.tick();
        check(hover() == 95, "and hangs there, " + std::to_string(hover()));
        if (!world.move(robot, pipe)) continue;
        // rr_soft.exe 0x44e470: a step goes on only at the height it makes for, before that it rises on the spot.
        int risen = 0;
        for (int i = 0; i < 300 && !world.robots()[robot].dead; ++i) {
            const float x = world.robots()[robot].x, y = world.robots()[robot].y;
            world.tick();
            const rr::Robot& r = world.robots()[robot];
            if (r.x != x || r.y != y)
                check(std::fabs(r.hover - r.hover_to) <= 5,
                      "walks at " + std::to_string(r.hover) + " making for " + std::to_string(r.hover_to));
            else if (r.stepping && r.hover < r.hover_to - 5)
                ++risen;
        }
        check(risen > 0 || grid.top(pipe.x * 200.0f + 100, pipe.y * 200.0f + 100) <= 10, "it rose first");
        if (tile_of(world.robots()[robot]) != pipe) continue;
        // It stops up to a step short of the middle, over another quarter of the cell perhaps.
        const float top = grid.top(world.robots()[robot].x, world.robots()[robot].y);
        check(std::fabs(hover() - (top + 100)) <= 5, "A" + std::to_string(level) + ": above the obstacle, " +
                                                         std::to_string(hover()) + " over " + std::to_string(top));
        ++crossed;
    }
    check(crossed > 0, "an obstacle was crossed in some mission");
}

// Measured on rr_soft.exe in A1: a jet pack whose height is taken away while it walks stands until it is within 5 of
// it again, and goes on in that very tick. The same from the ground, where it climbs from 10 up.
RE_TEST_DATA(a_jet_pack_walks_on_only_at_its_height) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t robot = world.place(0, 0, rr::kJetPack, {35, 2});
    check(world.move(robot, {37, 2}), "has a way");
    const float x0 = world.robots()[robot].x;
    int ticks = 0;
    do world.tick(), ++ticks;
    while (world.robots()[robot].x == x0 && ticks < 100);
    check(ticks == 17 && world.robots()[robot].hover == 95,
          "under way in tick " + std::to_string(ticks) + " at " + std::to_string(world.robots()[robot].hover));
}

// rr_soft.exe 0x45ae20: what reaches above 200 on an inner quarter of a cell stops the jet pack unless its mask says
// 'L'. The heights and the number of cells are read from the running original.
RE_TEST_DATA(obstacles_above_200_stop_the_jet_pack) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto too_high = [](const rr::Grid& grid) {
        return std::count_if(grid.flags.begin(), grid.flags.end(),
                             [](uint32_t flags) { return (flags & rr::kTooHigh) != 0; });
    };
    const rr::Grid a1 = rr::World(paks, 0, 1).grid();
    check(too_high(a1) == 79, "A1: " + std::to_string(too_high(a1)));
    for (const auto& [x, y, height] : {std::array{156, 20, 331}, std::array{160, 20, 295}, std::array{156, 24, 302},
                                       std::array{158, 16, 167}, std::array{157, 16, 110}}) {
        const float top = a1.top(x * 50.0f, y * 50.0f);
        check(std::fabs(top - height) <= 1,
              "quarter " + std::to_string(x) + "," + std::to_string(y) + ": " + std::to_string(top));
    }
    const rr::Grid a2 = rr::World(paks, 0, 2).grid();
    check(too_high(a2) == 92, "A2: " + std::to_string(too_high(a2)));
    const rr::Grid a3 = rr::World(paks, 0, 3).grid();
    check(!a3.free({25, 11}, rr::legs_mask(rr::kJetPack)), "a tall obstacle of A3");
    const rr::Grid a4 = rr::World(paks, 0, 4).grid();
    check(a4.top(40 * 200.0f + 100, 17 * 200.0f + 100) > 200 && (a4.at({40, 17}) & rr::kTooHigh) == 0,
          "what a mask marks 'L' stays open");
}

// rr_soft.exe 0x44ce70: a hop of the kangaroo takes kangaroo_frame_count (129) ticks; it is in the air from tick 67 to
// 92 and flies the 400 units of a jump of two cells then.
RE_TEST_DATA(a_kangaroo_hops_through_the_air_for_26_of_129_ticks) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t robot = world.place(0, 0, 2, {35, 2});
    const float x0 = 35 * 200 + 100;
    check(world.move(robot, {37, 2}), "has a way");
    check(world.robots()[robot].route.size() == 2, "in one jump");
    int ticks = 0;
    float before = x0, after = x0;
    bool held = false, released = false;
    std::vector<int> dust;
    do {
        world.tick();
        ++ticks;
        const rr::Robot& r = world.robots()[robot];
        if (ticks == 66) before = r.x, held = (world.grid().at({35, 2}) & rr::kRobot) != 0;
        if (ticks == 67) released = (world.grid().at({35, 2}) & rr::kRobot) == 0;
        if (ticks == 92) after = r.x;
        if (r.dust_at == world.ticks()) dust.push_back(ticks);
    } while (world.robots()[robot].next >= 0 && ticks < 400);
    const rr::Robot& r = world.robots()[robot];
    check(ticks == 129, "129 ticks");
    check(dust == std::vector<int>{96}, "it throws up its dust in tick 96, once");
    check(before == x0, "on the ground until tick 66");
    check(std::fabs(after - (x0 + 400)) < 1.0f, "in the air ends with tick 92");
    check(held && released, "the cell it left is held until tick 66 and free from tick 67");
    check(tile_of(r) == rr::Tile{37, 2} && std::fabs(r.x - (x0 + 400)) < 1.0f, "stands on the cell it jumped to");
    check(!r.stepping && r.hop == 0, "and ready for the next step");
}

// rr_soft.exe 0x44df00: a teleporter is gone for 90 ticks, then stands on the cell it goes to; 90 ticks later the
// step is over. Both cells are taken all the while.
RE_TEST_DATA(a_teleporter_goes_after_90_ticks_and_is_done_after_180) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t robot = world.place(0, 0, 9, {35, 2});
    const float x0 = 35 * 200 + 100, y0 = 2 * 200 + 100;
    check(world.move(robot, {37, 2}), "has a way");
    int ticks = 0;
    bool still = true, both = true, there = false;
    do {
        world.tick();
        ++ticks;
        const rr::Robot& r = world.robots()[robot];
        if (ticks < 90) still &= r.x == x0 && r.y == y0;
        if (ticks == 90) there = r.x == x0 + 400 && r.y == y0;
        if (ticks == 50 || ticks == 150)
            both &= (world.grid().at({35, 2}) & rr::kRobot) != 0 && (world.grid().at({37, 2}) & rr::kRobot) != 0;
    } while (world.robots()[robot].next >= 0 && ticks < 400);
    check(still, "it does not move for 89 ticks");
    check(there, "tick 90 puts it on the new cell");
    check(both, "both cells are taken");
    check(ticks == 180, "the step takes 180 ticks");
    check((world.grid().at({35, 2}) & rr::kRobot) == 0 && (world.grid().at({37, 2}) & rr::kRobot) != 0,
          "only the new cell stays taken");
}

namespace {

int ticks_until(rr::World& world, const std::function<bool()>& done, int limit = 2000) {
    int count = 0;
    while (!done() && count < limit) world.tick(), ++count;
    return count;
}

}  // namespace

// rr_soft.exe 0x44c790 and 0x44cce0: a cube that stands unfolds, a step of its counter a tick, and takes the four cells
// beside it then. It begins only with all four free.
RE_TEST_DATA(a_cube_unfolds_where_it_has_room) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t cube = world.place(0, 0, rr::kCubeLegs, {32, 5});
    const auto robot = [&]() -> const rr::Robot& { return world.robots()[cube]; };
    check(robot().morph == rr::kFolded && (world.grid().at({31, 5}) & rr::kTaken) == 0, "it is built folded");
    ticks(world, 10);
    check(robot().morph == 20 && robot().shut(), "a step a tick");
    ticks(world, 20);
    check(robot().morph == 0 && !robot().shut(), "unfolded after 30 ticks");
    for (const rr::Tile t : {rr::Tile{31, 5}, rr::Tile{33, 5}, rr::Tile{32, 4}, rr::Tile{32, 6}})
        check((world.grid().at(t) & rr::kTaken) != 0, "its arms take the cells beside it");
    check((world.grid().at({31, 4}) & rr::kTaken) == 0, "not the ones across a corner");
    // One built in the midst of a game acts at once: its glow is a picture only (measured on the original).
    const size_t late = world.place(0, 0, rr::kCubeLegs, {27, 5});
    ticks(world, 1);
    check(world.robots()[late].morph == 29, "it unfolds while it still appears");
    const size_t walker = world.place(0, 0, 0, {24, 5});
    const float from = world.robots()[walker].x;
    check(world.move(walker, {25, 5}), "a way ahead of it, no turn needed");
    check(ticks_until(world, [&] { return world.robots()[walker].x != from; }) <= 2, "and a walker sets off");
    // Traced on the original: at (35, 6) the obstacle above keeps it folded.
    const size_t boxed = world.place(0, 0, rr::kCubeLegs, {35, 6});
    ticks(world, 60);
    check(world.robots()[boxed].morph == rr::kFolded, "without room it stays a cube");
}

// rr_soft.exe 0x44c5e0: ordered off it folds first, rolls a cell in 30 ticks and lies 90 before the next roll.
RE_TEST_DATA(a_cube_folds_up_to_roll) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t cube = world.place(0, 0, rr::kCubeLegs, {32, 5});
    const auto robot = [&]() -> const rr::Robot& { return world.robots()[cube]; };
    ticks(world, 30);
    check(world.move(cube, {30, 5}), "a way");
    check((world.grid().at({32, 4}) & rr::kTaken) != 0, "its arms stay while it is unfolded");
    check(ticks_until(world, [&] { return robot().x < 32 * 200 + 100; }) == 31, "30 ticks to fold, then it moves");
    check(robot().morph == rr::kFolded && (world.grid().at({32, 4}) & rr::kTaken) == 0, "folded it takes no arms");
    check(robot().heading == 192, "rolling to -x it has the heading a walker has to -y");
    check(robot().dust_at == -1, "no dust under way");
    check(ticks_until(world, [&] { return robot().x <= 31 * 200 + 100; }) == 29, "30 ticks a cell");
    check(robot().dust_at == world.ticks(), "dust as it comes down");
    check(ticks_until(world, [&] { return robot().x < 31 * 200 + 100; }) == 91, "90 ticks on the cell between");
    ticks(world, 29);
    check(robot().next < 0 && robot().x == 30 * 200 + 100 && robot().y == 5 * 200 + 100, "there");
    ticks(world, 30);
    check(robot().morph == 0, "and unfolds again");
    // A robot sent where an arm lies makes the cube move, which folds for it.
    const size_t other = world.place(0, 0, 0, {27, 5});
    check(world.move(other, {29, 5}), "a way to an arm");
    ticks(world, 600);
    check(world.robots()[other].next < 0, "the other one stands again");
}

// rr_soft.exe 0x43faf0, 0x444690 and 0x444a00: folded up nothing but its mine harms it, and only unfolded does it fire
// and is it aimed at.
RE_TEST_DATA(a_folded_cube_takes_no_damage_and_does_not_fire) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t cube = world.place(0, 0, rr::kCubeLegs, {32, 5});
    const size_t enemy = world.place(1, 0, 0, {29, 5});
    const auto hp = [&](size_t i) { return world.robots()[i].hp; };
    const int whole = hp(cube), theirs = hp(enemy);
    ticks(world, 25);
    check(world.robots()[cube].shut() && hp(cube) == whole && hp(enemy) == theirs, "neither side fires at it yet");
    check(ticks_until(world, [&] { return hp(cube) < whole; }) < 400, "unfolded it is shot at");
    check(ticks_until(world, [&] { return hp(enemy) < theirs; }) < 400, "and shoots back");
}

// rr_soft.exe 0x47e340, measured on the oracle with tools/oracle/scenarios/alien.txt: the rocket of the alien head
// that started on the side of higher x, fired down the map (heading 64), and the small ones both shed.
RE_TEST_DATA(the_alien_rocket_swings_and_sheds_small_ones) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t mine = world.place(0, rr::kAlienHead, rr::kAlienLegs, {20, 8});
    const size_t other = world.place(1, 0, rr::kAlienLegs, {20, 16});  // neither can be hurt
    const float x0 = world.robots()[mine].x + 130, y0 = world.robots()[mine].y;
    check(world.attack(mine, other), "attacks");
    const auto rocket = [&]() -> const rr::Shot* {
        for (const rr::Shot& s : world.shots())
            if (s.alien == 1 && s.side == 1) return &s;
        return nullptr;
    };
    check(run_until(world, [&] { return rocket() != nullptr; }), "fires");
    // It takes its first step in the tick it is fired.
    const rr::Shot* shot = rocket();
    check(shot != nullptr && shot->age == 1, "flies");
    if (shot == nullptr) return;
    check(shot->power == 25 && std::hypot(shot->dx, shot->dy) > 29.99f && std::hypot(shot->dx, shot->dy) < 30.01f,
          "slow and weak");
    const auto small = [&](float y) {
        int count = 0;
        for (const rr::Shot& s : world.shots()) {
            if (s.alien != 2 || s.age != 0 || std::fabs(s.y - y) > 0.01f) continue;
            check(s.power == 100 && s.player == 3 && std::fabs(std::hypot(s.dx, s.dy) - 70) < 0.01f, "fast and strong");
            check(s.heading >= 32 && s.heading < 96 && s.side == 0, "up to 32 of 256 to either side");
            ++count;
        }
        return count;
    };
    check(small(y0 + 30) == 2, "one from each rocket with the first step");
    // Age, how far it is from the column it started in and how far its mesh is turned, as the original has them.
    struct Seen {
        int age;
        float aside;
        int yaw;
    };
    for (const Seen& seen : {Seen{11, 0, 0}, Seen{12, -19.784f, 24}, Seen{31, -6.640f, -24}, Seen{43, 145.566f, 0}}) {
        while (shot != nullptr && shot->age < seen.age) {
            world.tick();
            shot = rocket();
            if (shot != nullptr && shot->age == 7) check(small(y0 + 210) == 2, "two more six ticks later");
        }
        check(shot != nullptr, "still flies");
        if (shot == nullptr) return;
        check(std::fabs(shot->x - x0 - seen.aside) < 0.02f && std::fabs(shot->y - y0 - 30.0f * seen.age) < 0.02f,
              "where the original has it at " + std::to_string(seen.age) + ": " + std::to_string(shot->x - x0));
        check(shot->yaw == seen.yaw,
              "turned as the original at " + std::to_string(seen.age) + ": " + std::to_string(shot->yaw));
    }
}
