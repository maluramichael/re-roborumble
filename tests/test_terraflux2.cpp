// The rules of Terraflux 2 (docs/terraflux.md, "Mission 2"). The human is player 1, the computer player 0.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kComputer = 0, kHuman = 1;
constexpr int kThink = 15;  // the ticks from one think of the computer to the next
constexpr int kStartFrame = 653, kLaneFrame = 4409;

bool in(rr::Tile t, rr::Tile from, rr::Tile to) {
    return t.x >= from.x && t.x <= to.x && t.y >= from.y && t.y <= to.y;
}

size_t place(rr::World& world, int weapon, rr::Tile at) {
    return world.place(kComputer, weapon, rr::kTwoLegsFirepower, at);
}

// Where a robot that walks is going.
rr::Tile goal(const rr::World& world, size_t robot) {
    const rr::Robot& r = world.robots()[robot];
    return r.next >= 0 ? r.route.front() : rr::test::tile_of(r);
}

std::string text(rr::Tile t) {
    return "(" + std::to_string(t.x) + ", " + std::to_string(t.y) + ")";
}

}  // namespace

RE_TEST_DATA(terraflux_2_computer_builds_eight_chain_guns_and_homing_missiles) {
    rr::World world(rr::test::paks_of(game_dir), 1, 2);
    check(world.robots().empty() && world.funds(kComputer) == 5000 && world.funds(kHuman) == 3000,
          "no robots, the funds of the table");
    size_t most = 0;
    int guns = 0, homing = 0;
    std::set<int> boosters;
    for (int t = 0; t < 12000 && world.outcome() == rr::Outcome::kRunning; ++t) {
        world.tick();
        size_t count = world.orders(kComputer).size();
        guns = homing = 0;
        for (const rr::Robot& r : world.robots()) {
            if (r.player != kComputer) continue;
            count += !r.dead;
            guns += r.weapon == rr::kChainGun;
            homing += r.weapon == rr::kHoming;
            check(r.legs == rr::kTwoLegsFirepower, "all on the two legs of Red Star");
            check(r.booster >= rr::kSpeedBooster && r.booster <= rr::kRangeBooster, "one of the first four boosters");
            boosters.insert(r.booster);
        }
        most = std::max(most, count);
    }
    check(most == 8, "at most eight, built and ordered: " + std::to_string(most));
    check(guns > 0 && homing > 0, std::to_string(guns) + " chain guns, " + std::to_string(homing) + " homing missiles");
    check(boosters.size() > 1, "not all with the same booster");
}

// Two chain guns wait in the corner at the top left, the third sets them off down the left edge.
RE_TEST_DATA(terraflux_2_chain_guns_come_down_the_edge_in_a_pack) {
    rr::World world(rr::test::paks_of(game_dir), 1, 2);
    std::vector<size_t> guns{place(world, rr::kChainGun, {8, 2}), place(world, rr::kChainGun, {8, 3})};
    rr::test::ticks(world, kThink);
    for (const size_t i : guns) check(in(goal(world, i), {1, 1}, {4, 4}), "to the corner: " + text(goal(world, i)));
    rr::test::ticks(world, 900);
    // What the base has built meanwhile may stand there as well.
    size_t there = 0;
    for (const size_t i : guns) there += in(rr::test::tile_of(world.robots()[i]), {1, 1}, {4, 4});
    check(there == 2, "both wait in the corner");
    guns.push_back(place(world, rr::kChainGun, {1, 4}));
    rr::test::ticks(world, kThink);
    for (const size_t i : guns) check(in(goal(world, i), {1, 35}, {4, 38}), "down the edge: " + text(goal(world, i)));
    bool gate = false, base = false;
    for (int t = 0; t < 8000 && !base; ++t) {
        world.tick();
        for (const size_t i : guns) {
            gate |= in(goal(world, i), {11, 35}, {13, 38});
            base |= world.robots()[i].siege == kHuman;
        }
    }
    check(gate, "from there to the gate");
    check(base, "and against the base of the human");
}

// The first homing missile waits on the first post until the second stands on the other, on either side.
RE_TEST_DATA(terraflux_2_homing_missiles_take_the_lanes_one_by_one) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    struct Side {
        rr::Tile start, first, second, end;
    };
    for (const Side& side :
         {Side{{12, 8}, {11, 16}, {11, 25}, {10, 32}}, Side{{26, 8}, {27, 16}, {27, 25}, {28, 32}}}) {
        rr::World world(paks, 1, 2);
        const size_t one = place(world, rr::kHoming, side.start);
        rr::test::ticks(world, kThink);
        check(goal(world, one) == side.first, "to the first post: " + text(goal(world, one)));
        rr::test::ticks(world, 600);
        check(rr::test::tile_of(world.robots()[one]) == side.first, "it stands there");
        check(world.robots()[one].next < 0, "and waits");
        const size_t two = place(world, rr::kHoming, {side.start.x, side.start.y + 1});
        rr::test::ticks(world, kThink);
        check(goal(world, two) == side.second, "the next one to the second: " + text(goal(world, two)));
        bool on = false, out = false, base = false;
        for (int t = 0; t < 6000 && !base; ++t) {
            world.tick();
            on |= rr::test::tile_of(world.robots()[two]) == side.second;
            out |= on && goal(world, one) == side.end;
            base |= world.robots()[one].siege == kHuman;
        }
        check(on && out, "once it is there the first goes to the end of its lane");
        check(base, "and against the base of the human");
    }
}

RE_TEST_DATA(terraflux_2_is_won_with_the_base_of_the_computer) {
    rr::World world(rr::test::paks_of(game_dir), 1, 2);
    const rr::Tile base = world.base(kComputer).at;
    const size_t guard = place(world, rr::kChainGun, {1, 1});
    // Each of its three stages takes the attackers with it.
    for (int stage = world.base(kComputer).stages; stage > 0; --stage) {
        for (const size_t i : rr::test::gather(world, kHuman, rr::kLaser, base, 12)) world.move(i, base);
        for (int t = 0; t < 4000 && world.base(kComputer).stages == stage; ++t) world.tick();
        if (stage > 1) rr::test::ticks(world, 250);
    }
    rr::test::ticks(world, 1);
    check(!world.base(kComputer).standing, "the base is gone");
    check(!world.robots()[guard].dead, "a robot of the computer is left");
    check(world.outcome() == rr::Outcome::kWon, "won all the same");
}

// The start and later the first post of the left lane with a homing missile on it, as
// tools/oracle/scenarios/terraflux2.txt takes them in the original (t2-lane6). There the first one takes the right
// lane, so it stands here 28 rounds of the waves (128 pictures) later.
RE_TEST_DATA(terraflux_2_draws_its_views) {
    rr::test::compare_views(rr::test::paks_of(game_dir), 1, 2,
                            {{"t2-start", kStartFrame}, {"t2-lane", kLaneFrame, rr::test::Click{594, 76}}});
}
