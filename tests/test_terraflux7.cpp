// The rules of Terraflux 7 (docs/terraflux.md, "Mission 7"). The human is player 1.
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

constexpr int kComputer = 0, kHuman = 1, kNobody = 3;
constexpr int kThink = 15;  // the ticks from one think of the computer to the next
constexpr rr::Area kGathering{{30, 38}, {38, 41}};
constexpr rr::Area kWays[] = {{{6, 34}, {7, 37}}, {{41, 1}, {42, 2}}, {{2, 40}, {3, 41}}, {{36, 6}, {37, 7}}};

rr::World mission_7(const std::string& game_dir) {
    return rr::World(rr::test::paks_of(game_dir), 1, 7);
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

std::vector<size_t> of_the_computer(const rr::World& world) {
    std::vector<size_t> out;
    for (size_t i = 0; i < world.robots().size(); ++i)
        if (!world.robots()[i].dead && world.robots()[i].player == kComputer) out.push_back(i);
    return out;
}

bool walks_into(const rr::Robot& r, const rr::Area& area) {
    return r.next >= 0 && area.holds(r.route.front());
}

// Which of the four ways a robot has been sent on, -1 while on none.
int way_of(const rr::Robot& r) {
    for (int i = 0; i < 4; ++i)
        if (walks_into(r, kWays[i])) return i;
    return -1;
}

}  // namespace

RE_TEST_DATA(terraflux_7_starts_with_four_weapon_bonuses_and_no_robot) {
    const rr::World world = mission_7(game_dir);
    check(world.funds(kComputer) == 5000 && world.funds(kHuman) == 3000, "the funds of the table");
    check(world.robots().empty(), "nobody has robots");
    for (const rr::Tile at : {rr::Tile{2, 2}, rr::Tile{42, 1}, rr::Tile{16, 27}, rr::Tile{24, 27}})
        check((world.grid().at(at) & rr::kBonusMask) >> rr::kBonusShift == rr::kWeaponBonus, "an alien weapon bonus");
    for (const rr::Tile at : {rr::Tile{21, 21}, rr::Tile{22, 23}})
        for (int legs = 0; legs < rr::kParts; ++legs)
            check(!world.grid().free(at, rr::legs_mask(legs) | rr::kTaken), "a cell nobody stands on");
}

RE_TEST_DATA(terraflux_7_builds_three_heads_on_four_legs) {
    rr::World world = mission_7(game_dir);
    std::set<int> heads, legs, boosters;
    // Its robots fall with the base they storm, which pays for the next ones.
    const auto seen_all = [&] {
        for (const size_t i : of_the_computer(world)) {
            const rr::Robot& r = world.robots()[i];
            heads.insert(r.weapon), legs.insert(r.legs), boosters.insert(r.booster);
        }
        return boosters.size() == 7 && legs.size() == 4 && heads.size() == 3;
    };
    until(world, 60000, seen_all);
    check(heads == std::set<int>{rr::kRockets, rr::kHoming, rr::kMines}, "three heads");
    check(legs == std::set<int>{rr::kTwoLegsFirepower, rr::kFourLegs, rr::kKangaroo, rr::kCaterpillar}, "four legs");
    check(boosters == std::set<int>{rr::kSpeedBooster, rr::kTurnBooster, rr::kPowerBooster, rr::kRangeBooster,
                                    rr::kRateBooster, rr::kShieldBooster, rr::kAttackBooster},
          "every booster but camouflage and defense");
}

RE_TEST_DATA(terraflux_7_waits_for_three_and_sends_them_one_way) {
    rr::World world = mission_7(game_dir);
    const auto soldier = [&](rr::Tile at) { return world.place(kComputer, rr::kRockets, rr::kTwoLegsFirepower, at); };
    const size_t first = soldier({30, 39}), second = soldier({38, 40});
    rr::test::ticks(world, 20 * kThink);
    for (const size_t i : {first, second})
        check(kGathering.holds(tile_of(world.robots()[i])) && way_of(world.robots()[i]) < 0, "two of them wait");
    const size_t third = soldier({34, 37});
    check(until(world, 60 * kThink, [&] { return way_of(world.robots()[third]) >= 0; }), "with the third they go");
    for (const size_t i : {first, second})
        check(way_of(world.robots()[i]) == way_of(world.robots()[third]), "all to the same place");
}

RE_TEST_DATA(terraflux_7_takes_all_four_ways_to_the_base) {
    std::set<int> ways, stormed;
    // The draw hangs on what has been drawn before, so each pack starts at another time.
    for (int start = 0; start < 12000 && stormed.size() < 4; start += 250) {
        rr::World world = mission_7(game_dir);
        rr::test::ticks(world, start);
        size_t robot = 0;
        for (const rr::Tile at : {rr::Tile{30, 39}, rr::Tile{34, 39}, rr::Tile{38, 40}})
            robot = world.place(kComputer, rr::kRockets, rr::kTwoLegsFirepower, at);
        const auto it = [&]() -> const rr::Robot& { return world.robots()[robot]; };
        if (!until(world, 60 * kThink, [&] { return way_of(it()) >= 0; })) continue;
        const int way = way_of(it());
        ways.insert(way);
        if (until(world, 6000, [&] { return it().siege == kHuman; }) && kWays[way].holds(tile_of(it())))
            stormed.insert(way);
    }
    check(ways.size() == 4 && stormed == ways, "from the end of each they go for the base: " +
                                                   std::to_string(ways.size()) + ", " + std::to_string(stormed.size()));
}

RE_TEST_DATA(terraflux_7_looks_after_nobody_until_it_is_on_its_way) {
    rr::World world = mission_7(game_dir);
    const auto bait = [&] { world.place(kHuman, rr::kNitro, rr::kTwoLegsBrainpower, {34, 36}); };
    std::vector<size_t> pack;
    const auto join = [&](rr::Tile at) {
        pack.push_back(world.place(kComputer, rr::kRockets, rr::kTwoLegsFirepower, at));
    };
    const auto hunting = [&] {
        return std::count_if(pack.begin(), pack.end(), [&](size_t i) { return world.robots()[i].order >= 0; });
    };
    join({31, 41}), join({34, 41});
    rr::test::ticks(world, 4 * kThink);
    bait();
    check(!until(world, 4 * kThink, [&] { return hunting() > 0; }), "who waits stays");
    join({37, 41});
    rr::test::ticks(world, 2 * kThink);
    bait();
    check(until(world, 4 * kThink, [&] { return hunting() == 3; }), "on their way they go for whom they see");
}

RE_TEST_DATA(terraflux_7_hunts_and_builds_once_the_base_of_the_human_is_gone) {
    rr::World world = mission_7(game_dir);
    const rr::Tile base = world.base(kHuman).at, corner{2, 41};
    for (int t = 0; t < 12000 && world.base(kHuman).standing; ++t) {
        const bool attacked = std::any_of(world.robots().begin(), world.robots().end(),
                                          [](const rr::Robot& r) { return !r.dead && r.player == kNobody; });
        if (!attacked)
            for (const size_t i : rr::test::gather(world, kNobody, rr::kLaser, base, 8)) world.move(i, base);
        world.tick();
    }
    check(!world.base(kHuman).standing, "the base falls");
    world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, corner);
    const size_t hunter = world.place(kComputer, rr::kRockets, rr::kFourLegs, {40, 3});
    check(until(world, 6 * kThink, [&] { return world.robots()[hunter].order >= 0; }), "they go for the nearest robot");
    const rr::Robot& r = world.robots()[hunter];
    check(std::count(r.seen.begin(), r.seen.end(), r.order) == 0, "which they do not see");
    const size_t robots = world.robots().size();
    check(until(world, 6000, [&] { return world.robots().size() > robots; }), "and more are built");
}

// The start and the gathering place, as tools/oracle/scenarios/terraflux7.txt takes them in the original.
RE_TEST_DATA(terraflux_7_draws_its_views) {
    rr::test::compare_views(rr::test::paks_of(game_dir), 1, 7,
                            {{"t7-start", 653}, {"t7-gathering", 7343, rr::test::Click{563, 51}}});
}
