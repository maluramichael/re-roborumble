// The rules of Terraflux 5 (docs/terraflux.md, "Mission 5"). The human is player 1, the computer has the bases of the
// players 0 and 2.
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;
using rr::test::tile_of;

namespace {

constexpr int kComputer = 0, kHuman = 1, kSecondBase = 2, kNobody = 3;
constexpr int kThink = 15;  // the ticks from one think of the computer to the next

rr::World mission_5(const std::string& game_dir) {
    return rr::World(rr::test::paks_of(game_dir), 1, 5);
}

// Until the condition holds; false after so many ticks without.
template <class Condition>
bool until(rr::World& world, int limit, Condition holds) {
    for (int t = 0; t < limit; ++t) {
        if (holds()) return true;
        world.tick();
    }
    return holds();
}

// Where a robot that walks is going.
rr::Tile goal(const rr::World& world, size_t robot) {
    const rr::Robot& r = world.robots()[robot];
    return r.next >= 0 ? r.route.front() : tile_of(r);
}

// Lets robots without a base attack that of a player until it falls.
void raze(rr::World& world, int player) {
    const rr::Tile base = world.base(player).at;
    for (int t = 0; t < 40000 && world.base(player).standing; ++t) {
        const auto attackers = std::count_if(world.robots().begin(), world.robots().end(),
                                             [](const rr::Robot& r) { return !r.dead && r.player == kNobody; });
        if (attackers < 6)
            for (const size_t i : rr::test::gather(world, kNobody, rr::kLaser, base, 12)) world.move(i, base);
        world.tick();
    }
}

}  // namespace

RE_TEST_DATA(terraflux_5_starts_with_three_bases_and_no_robots) {
    const rr::World world = mission_5(game_dir);
    check(world.robots().empty(), "no robots");
    check(world.funds(0) == 10000 && world.funds(1) == 2500 && world.funds(2) == 10000, "the funds of the table");
    check(world.base(0).at == rr::Tile{3, 3} && world.base(1).at == rr::Tile{8, 37} &&
              world.base(2).at == rr::Tile{34, 19},
          "the bases of the map");
    int windy = 0;
    for (const uint32_t flags : world.grid().flags) windy += (flags & rr::kWind) != 0;
    check(windy == 12 + 12 + 12 - 1, "three areas of wind that share a cell: " + std::to_string(windy));
}

RE_TEST_DATA(terraflux_5_wind_moves_who_stands_in_it) {
    struct Case {
        rr::Tile from;
        int dx, dy;
    };
    for (const auto& [from, dx, dy] : {Case{{17, 24}, 0, -1}, Case{{13, 20}, 1, 0}, Case{{9, 20}, -1, 0}}) {
        rr::World world = mission_5(game_dir);
        const size_t robot = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, from);
        const float x = world.robots()[robot].x, y = world.robots()[robot].y;
        world.tick();
        const rr::Robot& r = world.robots()[robot];
        check(std::abs(r.x - x - 3.04f * dx) < 0.01f && std::abs(r.y - y - 3.04f * dy) < 0.01f, "3.04 a tick");
        rr::test::ticks(world, 79);
        const rr::Tile at = tile_of(r);
        check(at != from && (dx == 0 ? at.x == from.x : at.y == from.y), "straight on to the next cell");
        check((world.grid().at(at) & rr::kRobot) != 0, "it takes the cell it is on");
        check((world.grid().at(from) & rr::kRobot) == 0, "and leaves the one it was on");
        check(until(world, 200, [&] { return (world.grid().at(tile_of(r)) & rr::kAcid) != 0; }),
              "at the end lies acid");
        check(until(world, 200, [&] { return r.dead; }), "which destroys it");
    }
}

// The lane from (13, 23) to (13, 18) has acid beside it, and only who is fast gets through.
RE_TEST_DATA(terraflux_5_wind_lets_only_the_fast_through) {
    for (const int booster : {-1, static_cast<int>(rr::kSpeedBooster)}) {
        rr::World world = mission_5(game_dir);
        const size_t walker = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {13, 26}, booster);
        world.move(walker, {13, 16});
        const rr::Robot& r = world.robots()[walker];
        check(until(world, 1000, [&] { return r.next < 0; }), "its way ends");
        check(r.dead == (booster < 0), booster < 0 ? "in the acid without a booster" : "on the other side with speed");
    }
}

RE_TEST_DATA(terraflux_5_builds_eight_rounds_and_three_from_the_second_base) {
    rr::World world = mission_5(game_dir);
    std::map<std::pair<int, int>, size_t> most;  // by base and weapon
    std::set<int> boosters;
    for (int t = 0; t < 12000; ++t) {
        world.tick();
        std::map<std::pair<int, int>, size_t> now;
        for (const rr::Robot& r : world.robots()) {
            if (r.dead) continue;
            check(r.player == kComputer && r.legs == rr::kFourLegs, "all of them on 4-Legs and of player 0");
            check(r.weapon == rr::kMagneton ? r.booster == rr::kRangeBooster : r.weapon == rr::kRockets,
                  "Magnetons with the range booster, Rocket Launchers");
            if (r.weapon == rr::kRockets) boosters.insert(r.booster);
            ++now[{r.maker, r.weapon}];
        }
        for (const auto& [kind, count] : now) most[kind] = std::max(most[kind], count);
    }
    check(boosters == std::set<int>{-1, rr::kSpeedBooster}, "Rocket Launchers with the speed booster or none");
    check(most.count({kSecondBase, rr::kMagneton}) == 0, "the second base builds no Magneton");
    check(most[{kSecondBase, rr::kRockets}] == 3, "but three Rocket Launchers");
    check(most[{kComputer, rr::kMagneton}] == 3, "the first one three Magnetons");
    check(most[{kComputer, rr::kRockets}] >= 5, "and at least five Rocket Launchers");
}

RE_TEST_DATA(terraflux_5_robots_go_their_rounds) {
    rr::World world = mission_5(game_dir);
    // Each Magneton has a round of its own beside the first base.
    std::map<size_t, std::set<std::pair<int, int>>> goals;
    std::set<std::pair<int, int>> second;
    for (int t = 0; t < 9000; ++t) {
        world.tick();
        for (size_t i = 0; i < world.robots().size(); ++i) {
            const rr::Robot& r = world.robots()[i];
            if (r.dead || r.next < 0) continue;
            const rr::Tile to = goal(world, i);
            if (r.weapon == rr::kMagneton) goals[i].insert({to.x, to.y});
            if (r.maker == kSecondBase) second.insert({to.x, to.y});
        }
    }
    const std::set<std::set<std::pair<int, int>>> wanted{
        {{1, 6}, {3, 6}, {1, 1}}, {{4, 6}, {6, 6}}, {{10, 6}, {12, 6}}};
    std::set<std::set<std::pair<int, int>>> found;
    for (const auto& [robot, cells] : goals) found.insert(cells);
    check(found == wanted, "the three Magnetons go up and down beside their base");
    for (const auto& to : {std::pair{34, 22}, {33, 34}, {31, 18}, {22, 18}, {6, 17}, {20, 17}})
        check(second.count(to) == 1,
              "the second base sends one to (" + std::to_string(to.first) + ", " + std::to_string(to.second) + ")");
}

RE_TEST_DATA(terraflux_5_robots_leave_their_round_and_storm) {
    rr::World world = mission_5(game_dir);
    check(until(world, 30000,
                [&] {
                    return std::any_of(world.robots().begin(), world.robots().end(),
                                       [](const rr::Robot& r) { return !r.dead && r.siege == kHuman; });
                }),
          "one of them goes for the base of the human");
    const auto found = std::find_if(world.robots().begin(), world.robots().end(),
                                    [](const rr::Robot& r) { return !r.dead && r.siege == kHuman; });
    const size_t raider = static_cast<size_t>(found - world.robots().begin());
    const rr::Tile at = tile_of(world.robots()[raider]);
    const std::vector<size_t> baits = rr::test::gather(world, kHuman, rr::kLaser, at, 1);
    check(!baits.empty() && until(world, 6 * kThink,
                                  [&] {
                                      return world.robots()[raider].order == static_cast<int>(baits[0]) ||
                                             world.robots()[baits[0]].dead;
                                  }),
          "and turns to whom it sees");
}

RE_TEST_DATA(terraflux_5_guards_stay_while_the_human_is_in_the_north) {
    rr::World world = mission_5(game_dir);
    // Far from everybody's round, but in the north. It is replaced when somebody finds it.
    const auto visit = [&] {
        const rr::Tile corner{38, 1};
        const bool there = std::any_of(world.robots().begin(), world.robots().end(), [&](const rr::Robot& r) {
            return !r.dead && r.player == kHuman && tile_of(r) == corner;
        });
        if (!there) world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, corner);
    };
    const auto on_guard = [&] {
        return std::count_if(world.robots().begin(), world.robots().end(), [](const rr::Robot& r) {
            const rr::Tile at = tile_of(r);
            return !r.dead && r.player == kComputer && r.next < 0 && at.x == 5 && at.y >= 1 && at.y <= 3;
        });
    };
    int longest = 0, still = 0;
    for (int t = 0; t < 20000; ++t) {
        visit();
        world.tick();
        still = on_guard() == 3 ? still + 1 : 0;
        longest = std::max(longest, still);
    }
    check(longest > 5000, "three guards stand beside the first base: " + std::to_string(longest) + " ticks");
}

RE_TEST_DATA(terraflux_5_computer_hunts_once_the_base_of_the_human_is_gone) {
    rr::World world = mission_5(game_dir);
    raze(world, kHuman);
    check(!world.base(kHuman).standing, "the base is gone");
    const size_t left = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {33, 30});
    const size_t hunter = world.place(kComputer, rr::kRockets, rr::kFourLegs, {2, 6});
    const rr::Robot& r = world.robots()[hunter];
    check(until(world, 6 * kThink, [&] { return r.order == static_cast<int>(left); }), "it goes for the last robot");
    check(std::count(r.seen.begin(), r.seen.end(), r.order) == 0, "which it does not see");
    const size_t orders = world.orders(kComputer).size() + world.orders(kSecondBase).size();
    rr::test::ticks(world, 40 * kThink);
    check(world.orders(kComputer).size() + world.orders(kSecondBase).size() <= orders, "and nothing more is ordered");
}

// 0x47bd20: the wave of the second base counts as one of player 0, so it spares his robots.
RE_TEST_DATA(terraflux_5_wave_of_the_second_base_spares_the_computer) {
    rr::World world = mission_5(game_dir);
    raze(world, kSecondBase);
    check(!world.base(kSecondBase).standing, "the second base is gone");
    check(!world.waves().empty(), "its wave runs");
    for (const auto& wave : world.waves()) check(wave.owner == kComputer, "as one of player 0");
    check(world.outcome() == rr::Outcome::kRunning, "the mission goes on");
}

// The start and the wind before the second base, as tools/oracle/scenarios/terraflux5.txt takes them in the original.
RE_TEST_DATA(terraflux_5_draws_its_views) {
    rr::test::compare_views(rr::test::paks_of(game_dir), 1, 5,
                            {{"t5-start", 653}, {"t5-second", 2610, rr::test::Click{564, 72}}});
}
