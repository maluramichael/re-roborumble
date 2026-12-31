// The rules of Terraflux 4 (docs/terraflux.md, "Mission 4"). The human is player 1, the computer player 0.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;
using rr::test::tile_of;

namespace {

constexpr int kComputer = 0, kHuman = 1, kNobody = 2;
constexpr int kThink = 15;  // the ticks from one think of the computer to the next
constexpr rr::Tile kSwitch{24, 17}, kDoor{18, 8}, kOutside{22, 12};
constexpr rr::Area kYard{{8, 6}, {17, 10}}, kLeftEdge{{0, 13}, {2, 15}}, kLowEdge{{2, 29}, {4, 31}};

// Where a robot that walks is going.
rr::Tile goal(const rr::World& world, size_t robot) {
    const rr::Robot& r = world.robots()[robot];
    return r.next >= 0 ? r.route.front() : tile_of(r);
}

std::string text(rr::Tile t) {
    return "(" + std::to_string(t.x) + ", " + std::to_string(t.y) + ")";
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

}  // namespace

RE_TEST_DATA(terraflux_4_starts_with_two_weapon_bonuses_and_a_shut_gate) {
    const rr::World world(rr::test::paks_of(game_dir), 1, 4);
    check(world.robots().empty() && world.funds(kComputer) == 5000 && world.funds(kHuman) == 2700,
          "no robots, the funds of the table");
    std::vector<rr::Tile> bonuses;
    for (int y = 0; y < world.grid().height; ++y)
        for (int x = 0; x < world.grid().width; ++x) {
            const uint32_t bonus = (world.grid().at({x, y}) & rr::kBonusMask) >> rr::kBonusShift;
            if (bonus != 0) bonuses.push_back({x, y});
            check(bonus == 0 || bonus == rr::kWeaponBonus, "a weapon bonus");
        }
    check(bonuses == std::vector<rr::Tile>{{35, 4}, {9, 17}}, "two of them");
    check(world.gates().size() == 1 && world.gates()[0].door == kDoor && !world.gates()[0].open, "one gate, shut");
    check(world.gates()[0].switches == std::vector<rr::Tile>{kSwitch}, "and its switch");
}

RE_TEST_DATA(terraflux_4_computer_builds_seven_with_rockets_and_homing_missiles) {
    rr::World world(rr::test::paks_of(game_dir), 1, 4);
    size_t most = 0;
    std::set<int> weapons, legs, boosters;
    for (int t = 0; t < 20000 && world.outcome() == rr::Outcome::kRunning; ++t) {
        world.tick();
        size_t count = world.orders(kComputer).size();
        for (const rr::Robot& r : world.robots()) {
            if (r.player != kComputer) continue;
            count += !r.dead;
            weapons.insert(r.weapon), legs.insert(r.legs), boosters.insert(r.booster);
        }
        most = std::max(most, count);
    }
    check(most == 7, "at most seven, built and ordered: " + std::to_string(most));
    check(weapons == std::set<int>{rr::kRockets, rr::kHoming}, "rocket launchers and homing missiles");
    check(legs == std::set<int>{rr::kTwoLegsFirepower, rr::kFourLegs, rr::kKangaroo}, "on three kinds of legs");
    check(boosters == std::set<int>{-1, rr::kSpeedBooster}, "some with the speed booster, most without");
}

RE_TEST_DATA(terraflux_4_walkers_wait_until_the_gate_opens) {
    rr::World world(rr::test::paks_of(game_dir), 1, 4);
    const size_t walker = world.place(kComputer, rr::kRockets, rr::kTwoLegsFirepower, {16, 8});
    rr::test::ticks(world, 40 * kThink);
    check(tile_of(world.robots()[walker]) == rr::Tile{16, 8}, "it stands behind the shut gate");
    world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, kSwitch);
    check(until(world, 2 * kThink, [&] { return goal(world, walker) == kOutside; }),
          "with the switch held it goes out: " + text(goal(world, walker)));
    check(until(world, 3000, [&] { return !kYard.holds(tile_of(world.robots()[walker])); }), "through the gate");
    check(until(world, 3000, [&] { return world.robots()[walker].siege == kHuman; }), "and against the base");
}

// The order for the base takes that for the robot back at once, so it turns to the robot a think later.
RE_TEST_DATA(terraflux_4_walkers_turn_to_the_enemy_they_see_and_back) {
    rr::World world(rr::test::paks_of(game_dir), 1, 4);
    const size_t walker = world.place(kComputer, rr::kRockets, rr::kTwoLegsFirepower, {23, 13});
    check(until(world, 4 * kThink, [&] { return world.robots()[walker].siege == kHuman; }), "on its way to the base");
    const rr::Tile at = tile_of(world.robots()[walker]);
    const size_t bait = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {at.x, at.y + 3});
    const auto seen = [&] {
        const std::vector<int>& all = world.robots()[walker].seen;
        return std::count(all.begin(), all.end(), static_cast<int>(bait)) != 0;
    };
    check(until(world, 60, seen), "it sees the bait");
    check(until(world, 3 * kThink, [&] { return world.robots()[walker].order == static_cast<int>(bait); }),
          "and goes for it");
    check(until(world, 6000, [&] { return world.robots()[bait].dead; }), "the bait is destroyed");
    check(until(world, 600, [&] { return world.robots()[walker].siege == kHuman; }), "then again for the base");
}

RE_TEST_DATA(terraflux_4_kangaroos_hop_out_and_come_down_the_left_edge) {
    rr::World world(rr::test::paks_of(game_dir), 1, 4);
    const size_t roo = world.place(kComputer, rr::kHoming, rr::kKangaroo, {8, 8});
    rr::test::ticks(world, 2 * kThink);
    check(kLeftEdge.holds(goal(world, roo)), "over the pipes to the left edge: " + text(goal(world, roo)));
    check(until(world, 6000, [&] { return kLowEdge.holds(goal(world, roo)); }), "then down: " + text(goal(world, roo)));
    check(until(world, 6000, [&] { return world.robots()[roo].siege == kHuman; }), "and against the base");
    // From here on an enemy does not turn it round, but its head fires in passing.
    const rr::Tile at = tile_of(world.robots()[roo]);
    const size_t bait = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {at.x, at.y + 4});
    bool aimed = false;
    until(world, 400, [&] {
        const rr::Robot& r = world.robots()[roo];
        check(r.siege == kHuman && r.order < 0, "it keeps to the base");
        aimed |= r.next >= 0 && r.aim == static_cast<int>(bait);
        return world.robots()[bait].dead || r.dead;
    });
    check(aimed, "it aims at who stands by its way");
}

// Without the base of the human the kangaroos hunt, the others stay where they are.
RE_TEST_DATA(terraflux_4_without_the_base_kangaroos_hunt_and_the_others_stand_guard) {
    rr::World world(rr::test::paks_of(game_dir), 1, 4);
    const rr::Tile base = world.base(kHuman).at;
    const size_t left = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {38, 20});
    for (int t = 0; t < 30000 && world.base(kHuman).standing; ++t) {
        const auto attackers = std::count_if(world.robots().begin(), world.robots().end(),
                                             [](const rr::Robot& r) { return !r.dead && r.player == kNobody; });
        if (attackers < 6)
            for (const size_t i : rr::test::gather(world, kNobody, rr::kLaser, base, 12)) world.move(i, base);
        world.tick();
    }
    check(!world.base(kHuman).standing && !world.robots()[left].dead, "the base is gone, a robot is left");
    const size_t walker = world.place(kComputer, rr::kRockets, rr::kTwoLegsFirepower, {8, 14});
    const size_t roo = world.place(kComputer, rr::kHoming, rr::kKangaroo, {8, 8});
    rr::test::ticks(world, 2 * kThink);
    const rr::Robot& hunter = world.robots()[roo];
    check(hunter.order >= 0 && std::count(hunter.seen.begin(), hunter.seen.end(), hunter.order) == 0,
          "the kangaroo goes for a robot it does not see");
    rr::test::ticks(world, 20 * kThink);
    check(tile_of(world.robots()[walker]) == rr::Tile{8, 14}, "the other one stands");
}

// The start and the yard behind the gate, as tools/oracle/scenarios/terraflux4.txt takes them in the original.
RE_TEST_DATA(terraflux_4_draws_its_views) {
    rr::test::compare_views(rr::test::paks_of(game_dir), 1, 4,
                            {{"t4-start", 653}, {"t4-yard", 2610, rr::test::Click{591, 87}}});
}
