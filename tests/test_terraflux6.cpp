// The rules of Terraflux 6 (docs/terraflux.md, "Mission 6"). The human is player 1.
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

constexpr int kComputer = 0, kHuman = 1, kNobody = 3;
constexpr int kThink = 15;  // the ticks from one think of the computer to the next
constexpr size_t kPlaced = 11;
constexpr rr::Tile kTrap{20, 10};

rr::World mission_6(const std::string& game_dir) {
    return rr::World(rr::test::paks_of(game_dir), 1, 6);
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

// Lasers of nobody beside a base until it falls.
void raze(rr::World& world, int player, size_t attackers, int limit) {
    const rr::Tile base = world.base(player).at;
    for (int t = 0; t < limit && world.base(player).standing; ++t) {
        const auto left =
            static_cast<size_t>(std::count_if(world.robots().begin(), world.robots().end(),
                                              [](const rr::Robot& r) { return !r.dead && r.player == kNobody; }));
        if (left < attackers)
            for (const size_t i : rr::test::gather(world, kNobody, rr::kLaser, base, attackers - left))
                world.move(i, base);
        world.tick();
    }
}

using Cell = std::pair<int, int>;

// Where the robots placed by the mission have been sent, by robot.
std::map<size_t, std::set<Cell>> goals_of(rr::World& world, int limit) {
    std::map<size_t, std::set<Cell>> goals;
    for (int t = 0; t < limit; ++t) {
        world.tick();
        for (size_t i = 0; i < kPlaced; ++i) {
            const rr::Robot& r = world.robots()[i];
            if (!r.dead && r.next >= 0) goals[i].insert({r.route.front().x, r.route.front().y});
        }
    }
    return goals;
}

}  // namespace

RE_TEST_DATA(terraflux_6_starts_with_eleven_robots_and_three_rail_cars) {
    const rr::World world = mission_6(game_dir);
    check(world.funds(kComputer) == 5000 && world.funds(kHuman) == 550, "the funds of the table");
    check(world.base(kComputer).stages == 1 && world.base(kHuman).stages == 1, "one stage each");
    check(world.robots().size() == kPlaced, std::to_string(world.robots().size()) + " robots");
    std::map<int, int> heads;
    for (const rr::Robot& r : world.robots()) {
        ++heads[r.weapon];
        check(r.player == kComputer && r.legs == rr::kTwoLegsFirepower, "of the computer, on 2-Legs");
        check(r.booster == (r.weapon == rr::kMagneton ? rr::kRangeBooster : rr::kSpeedBooster), "with a booster");
    }
    check(heads == std::map<int, int>{{rr::kChainGun, 4}, {rr::kRockets, 5}, {rr::kMagneton, 2}}, "their heads");
    const auto bonus = [&](rr::Tile at) {
        return static_cast<int>((world.grid().at(at) & rr::kBonusMask) >> rr::kBonusShift);
    };
    check(bonus({26, 34}) == rr::kSpeedBonus && bonus({11, 15}) == rr::kWeaponBonus &&
              bonus({42, 2}) == rr::kDefenseBonus,
          "the three alien bonuses");
    check(world.cars().size() == 3 && world.car_speed() == 0.1f, "three rail cars at taran_speed");
}

RE_TEST_DATA(terraflux_6_rail_cars_circle_on_three_tracks) {
    rr::World world = mission_6(game_dir);
    std::vector<rr::Tile> least(3, {99, 99}), most(3, {0, 0});
    for (int t = 0; t < 600; ++t) {
        world.tick();
        for (size_t i = 0; i < 3; ++i) {
            const rr::Car& car = world.cars()[i];
            const rr::Tile at = rr::tile_of(car.x, car.y);
            least[i] = {std::min(least[i].x, at.x), std::min(least[i].y, at.y)};
            most[i] = {std::max(most[i].x, at.x), std::max(most[i].y, at.y)};
        }
    }
    const std::vector<rr::Tile> from{{2, 10}, {23, 32}, {23, 2}}, to{{16, 20}, {33, 42}, {42, 35}};
    for (size_t i = 0; i < 3; ++i)
        check(least[i] == from[i] && most[i] == to[i],
              "car " + std::to_string(i) + ": (" + std::to_string(least[i].x) + ", " + std::to_string(least[i].y) +
                  ") to (" + std::to_string(most[i].x) + ", " + std::to_string(most[i].y) + ")");
    const size_t victim = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {23, 34});
    check(until(world, 200, [&] { return world.robots()[victim].dead; }), "who stands on the track is run over");
}

RE_TEST_DATA(terraflux_6_takes_the_base_and_falls_with_it) {
    rr::World world = mission_6(game_dir);
    check(until(world, 1200, [&] { return !world.base(kHuman).standing; }), "the base falls");
    check(until(world, 300, [&] { return world.robots()[0].dead && world.robots()[1].dead && world.robots()[2].dead; }),
          "its wave takes the three along");
    check(world.outcome() == rr::Outcome::kLost, "lost without a robot");
}

RE_TEST_DATA(terraflux_6_builds_four_rocket_launchers_for_four_posts) {
    rr::World world = mission_6(game_dir);
    const auto built = [&] {
        std::set<Cell> at;
        for (size_t i = kPlaced; i < world.robots().size(); ++i) {
            const rr::Robot& r = world.robots()[i];
            check(r.weapon == rr::kRockets && r.legs == rr::kTwoLegsFirepower && r.booster == rr::kSpeedBooster,
                  "Rocket Launchers with the speed booster");
            if (!r.dead) at.insert({tile_of(r).x, tile_of(r).y});
        }
        return at;
    };
    const std::set<Cell> posts{{5, 1}, {5, 3}, {5, 5}, {3, 4}};
    check(until(world, 12000, [&] { return built() == posts; }), "one on each post");
    rr::test::ticks(world, 2000);
    check(world.robots().size() == kPlaced + 4 && world.orders(kComputer).empty(), "and no fifth");
}

RE_TEST_DATA(terraflux_6_robots_go_their_rounds) {
    rr::World world = mission_6(game_dir);
    const std::map<size_t, std::set<Cell>> goals = goals_of(world, 6000);
    const auto went = [&](size_t robot, const std::set<Cell>& cells) {
        const auto found = goals.find(robot);
        return found != goals.end() &&
               std::includes(found->second.begin(), found->second.end(), cells.begin(), cells.end());
    };
    check(went(0, {{40, 39}}) && went(1, {{38, 42}}) && went(2, {{43, 38}}), "three gather around the base");
    check(went(3, {{16, 39}, {16, 30}, {20, 30}, {20, 39}}), "a Rocket Launcher in the south");
    check(went(4, {{36, 23}, {40, 23}, {40, 26}, {36, 26}}), "one in the east");
    for (const size_t i : {5, 6}) check(went(i, {{1, 27}, {7, 27}, {7, 43}, {1, 43}}), "two Magnetons in the west");
    for (size_t i = 7; i < kPlaced; ++i) check(goals.count(i) == 0, "the Chain Guns stand");
}

RE_TEST_DATA(terraflux_6_ambush_waits_for_the_leader) {
    rr::World world = mission_6(game_dir);
    const auto hunting = [&] {
        return std::count_if(world.robots().begin() + 7, world.robots().begin() + kPlaced,
                             [](const rr::Robot& r) { return r.order >= 0; });
    };
    const size_t leader = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {20, 12});
    const size_t second = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, kTrap);
    rr::test::ticks(world, 6 * kThink);
    check(!world.robots()[second].dead && hunting() == 0, "not for the second robot of the human");
    world.move(second, {20, 3});
    rr::test::ticks(world, 600);
    world.move(leader, kTrap);
    check(until(world, 600, [&] { return hunting() == 4; }), "all four go for the first one");
    for (size_t i = 7; i < kPlaced; ++i) check(world.robots()[i].order == static_cast<int>(leader), "wherever it is");
}

// 0x49e654 and 0x49e870
RE_TEST_DATA(terraflux_6_waves_reach_half_as_far_and_hurt_the_human_half) {
    rr::World world = mission_6(game_dir);
    constexpr float kEnd = 200;  // adjust.ini: mega_disturber_end_scale
    constexpr int kHit = 119;    // mega_disturber_damage less the armor of a stage, as the original takes it
    const rr::Tile base = world.base(kComputer).at;
    raze(world, kComputer, 8, 6000);
    check(!world.base(kComputer).standing, "the base of the computer falls");
    check(!world.waves().empty(), "its waves run");
    for (const rr::Wave& wave : world.waves()) check(wave.end == kEnd / 2, "half as far");
    const size_t robot = world.place(kHuman, rr::kBuzzer, rr::kSpider, {base.x + 2, base.y});
    std::set<int> hits;
    for (int t = 0, before = world.robots()[robot].hp; t < 200 && !world.robots()[robot].dead; ++t) {
        world.tick();
        hits.insert(before - world.robots()[robot].hp);
        before = world.robots()[robot].hp;
    }
    std::string all;
    for (const int hit : hits) all += " " + std::to_string(hit);
    check(hits.count(kHit / 2) == 1 && hits.count(kHit) == 0, "half the damage, hits of" + all);
}

// The start and the ambush, as tools/oracle/scenarios/terraflux6.txt takes them in the original.
RE_TEST_DATA(terraflux_6_draws_its_views) {
    rr::test::compare_views(rr::test::paks_of(game_dir), 1, 6,
                            {{"t6-start", 653}, {"t6-ambush", 1336, rr::test::Click{596, 79}}});
}
