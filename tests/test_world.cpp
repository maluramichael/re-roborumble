// The rules of a mission: costs, funds and production, without graphics.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/text.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

std::vector<uint8_t> bytes(const std::string& s) {
    return {s.begin(), s.end()};
}

void ticks(rr::World& world, int count) {
    for (int i = 0; i < count; ++i) world.tick();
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    int ticks = 0;
    // 70 percent of the firepower: chain gun 3 x 4, two rockets of 25 (17.5 rounds to 18), a bolt of 10.
    Duel chain(paks, 0);
    check(chain.next_hit(ticks) == 8, "chain gun");
    check(chain.next_hit(ticks) == 8 && ticks == 36, "again after 36 ticks");
    Duel rockets(paks, 1);
    check(rockets.next_hit(ticks) == 36, "both rockets");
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

RE_TEST_DATA(nothing_fires_through_a_wall) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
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
