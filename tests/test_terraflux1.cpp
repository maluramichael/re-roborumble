// The rules of Terraflux 1 (docs/terraflux.md, "Mission 1"). The human is player 1, the computer player 0.
#include <string>
#include <vector>

#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kComputer = 0, kHuman = 1;

// The nearest free cell in the same row as the first robot of the computer, `cells` or more east of it: outside the pen.
rr::Tile east_of_the_pen(const rr::World& world, int cells) {
    rr::Tile at = rr::test::tile_of(world.robots().front());
    const uint32_t blocked = rr::legs_mask(rr::kTwoLegsBrainpower) | rr::kTaken;
    for (at.x += cells; world.grid().inside(at) && !world.grid().free(at, blocked); ++at.x) {
    }
    return at;
}

// Whether a robot of the computer saw the one put east of the pen, and whether one was ordered at it, until it died.
struct Reaction {
    bool seen = false, hunted = false;
};
Reaction reaction_to(const rr::PakSet& paks, int weapon) {
    rr::World world(paks, 1, 1);
    const size_t bait = world.place(kHuman, weapon, rr::kTwoLegsBrainpower, east_of_the_pen(world, 3));
    Reaction out;
    for (int t = 0; t < 200 && !world.robots()[bait].dead; ++t) {
        world.tick();
        for (const rr::Robot& r : world.robots()) {
            if (r.player != kComputer) continue;
            for (const int v : r.seen) out.seen |= v == static_cast<int>(bait);
            out.hunted |= r.order == static_cast<int>(bait);
        }
    }
    return out;
}

}  // namespace

RE_TEST_DATA(terraflux_1_starts_with_eight_homing_robots_and_a_defense_bonus) {
    rr::World world(rr::test::paks_of(game_dir), 1, 1);
    check(world.robots().size() == 8, std::to_string(world.robots().size()) + " robots");
    for (const rr::Robot& r : world.robots())
        check(r.player == kComputer && r.weapon == rr::kHoming, "a homing missile of the computer");
    check((world.grid().at({9, 2}) & rr::kBonusMask) >> rr::kBonusShift == rr::kDefenseBonus, "the bonus on (9, 2)");
    const std::vector<rr::Robot> before = world.robots();
    rr::test::ticks(world, 600);
    for (size_t i = 0; i < before.size(); ++i)
        check(rr::test::tile_of(world.robots()[i]) == rr::test::tile_of(before[i]), "they wait where they stand");
}

RE_TEST_DATA(terraflux_1_computer_goes_for_lasers_not_for_erasers) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    const Reaction eraser = reaction_to(paks, rr::kEraser);
    check(eraser.seen, "one of them sees the eraser");
    check(!eraser.hunted, "and none goes for it");
    check(reaction_to(paks, rr::kLaser).hunted, "they go for the laser");
}

RE_TEST_DATA(terraflux_1_computer_walks_back_to_where_it_stood) {
    rr::World world(rr::test::paks_of(game_dir), 1, 1);
    const rr::Tile home = rr::test::tile_of(world.robots().front()), away{home.x, home.y + 2};
    check(world.move(0, away), "sent two cells south");
    bool left = false;
    for (int t = 0; t < 900; ++t) world.tick(), left |= rr::test::tile_of(world.robots().front()) == away;
    check(left && rr::test::tile_of(world.robots().front()) == home, "it was there and is back");
}

RE_TEST_DATA(terraflux_1_is_lost_with_the_second_robot) {
    rr::World world(rr::test::paks_of(game_dir), 1, 1);
    for (int i = 0; i < 2; ++i)
        world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, east_of_the_pen(world, 3 + i));
    bool one_is_not_enough = false;
    for (int t = 0; t < 20000 && world.outcome() == rr::Outcome::kRunning; ++t) {
        world.tick();
        one_is_not_enough |= world.losses() == 1 && world.outcome() == rr::Outcome::kRunning;
    }
    check(world.outcome() == rr::Outcome::kLost && world.losses() == 2, "lost with two robots");
    check(one_is_not_enough && world.base(kHuman).standing, "not with the first, and the base still stands");
}
