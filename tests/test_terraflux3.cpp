// The rules of Terraflux 3 (docs/terraflux.md, "Mission 3"). The human is player 1, the computer player 0.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kComputer = 0, kHuman = 1;
constexpr int kThink = 15;                          // the ticks from one think of the computer to the next
constexpr int kFirstThinks = 11, kNextThinks = 31;  // until a wave goes
constexpr int kStartFrame = 653, kBridgeFrame = 946;

// The waves by the top left cells of the hangars they leave.
const std::vector<std::vector<rr::Tile>> kWaves = {{{20, 0}}, {{20, 40}},         {{40, 20}},
                                                   {{0, 20}}, {{40, 0}, {0, 40}}, {{0, 0}, {40, 40}}};

int wave_of(const rr::Robot& r) {
    for (size_t wave = 0; wave < kWaves.size(); ++wave)
        for (const rr::Tile hangar : kWaves[wave])
            if (r.start.x >= hangar.x && r.start.x < hangar.x + 10 && r.start.y >= hangar.y &&
                r.start.y < hangar.y + 10)
                return static_cast<int>(wave);
    return -1;
}

int count(const rr::World& world, bool (*which)(const rr::Robot&)) {
    return static_cast<int>(std::count_if(world.robots().begin(), world.robots().end(), which));
}
bool sent(const rr::Robot& r) {
    return !r.dead && r.player == kComputer && r.siege == kHuman;
}

}  // namespace

RE_TEST_DATA(terraflux_3_starts_with_44_robots_in_hangars_and_the_first_wave_comes_at_once) {
    rr::World world(rr::test::paks_of(game_dir), 1, 3);
    check(world.robots().size() == 44 && !world.base(kComputer).standing && world.base(kHuman).standing,
          "44 robots, no base but that of the human");
    int in_wave[6] = {};
    for (const rr::Robot& r : world.robots()) {
        const int wave = wave_of(r);
        check(r.player == kComputer && wave >= 0, "a robot of the computer in a hangar");
        if (wave >= 0) ++in_wave[wave];
        check(r.has(rr::kWeaponBonus) == (wave == 5), "the weapon bonus for those of the last wave only");
    }
    check(
        in_wave[0] == 6 && in_wave[1] == 6 && in_wave[2] == 6 && in_wave[3] == 6 && in_wave[4] == 12 && in_wave[5] == 8,
        "how many are in each wave");
    rr::test::ticks(world, kFirstThinks * kThink - 1);
    check(count(world, sent) == 0, "nobody has left yet");
    rr::test::ticks(world, 1);
    check(count(world, sent) == 6, "the six of the first wave go for the base: " + std::to_string(count(world, sent)));
    for (const rr::Robot& r : world.robots()) check(sent(r) == (wave_of(r) == 0), "and nobody else");
}

// Enough guards about the base and, once the hangar there is empty, on the south shore meet one wave after the other.
RE_TEST_DATA(terraflux_3_waves_come_one_by_one_and_the_last_robot_wins) {
    rr::World world(rr::test::paks_of(game_dir), 1, 3);
    size_t wave = 0;
    int few = 1;  // the first tick after which at most one robot of the waves was left
    std::vector<bool> gone(world.robots().size(), false);
    for (int t = 1; t < 60000 && world.outcome() == rr::Outcome::kRunning; ++t) {
        const int guards = count(world, [](const rr::Robot& r) { return !r.dead && r.player == kHuman; });
        if (guards < 12) rr::test::gather(world, kHuman, rr::kPulse, world.base(kHuman).at, 4);
        for (int x = 19; x < 25 && wave >= 2; ++x)
            if (world.grid().free({x, 38}, rr::legs_mask(rr::kTwoLegsBrainpower) | rr::kTaken))
                world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {x, 38});
        const int before = count(world, sent);
        world.tick();
        if (count(world, sent) > 1 && before > 1) few = t + 1;
        bool left = false;
        for (size_t i = 0; i < gone.size(); ++i) {
            const rr::Robot& r = world.robots()[i];
            if (gone[i] || !sent(r)) continue;
            gone[i] = left = true;
            check(wave_of(r) == static_cast<int>(wave), "from wave " + std::to_string(wave_of(r)));
        }
        if (!left) continue;
        check(before <= 1, "at most one of the others is left");
        const int thinks = t / kThink - (few - 1) / kThink;
        check(thinks == (wave == 0 ? kFirstThinks : kNextThinks),
              "wave " + std::to_string(wave) + " after " + std::to_string(thinks) + " thinks");
        ++wave;
    }
    check(wave == kWaves.size(), std::to_string(wave) + " waves");
    check(world.outcome() == rr::Outcome::kWon, "won with the last robot of the computer");
}

RE_TEST_DATA(terraflux_3_is_lost_with_the_base_of_the_human) {
    rr::World world(rr::test::paks_of(game_dir), 1, 3);
    const rr::Tile base = world.base(kHuman).at;
    const size_t left = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {10, 6});
    for (int t = 0; t < 30000 && world.base(kHuman).standing; ++t) {
        if (count(world, sent) < 10)
            for (const size_t i : rr::test::gather(world, kComputer, rr::kLaser, base, 12)) world.move(i, base);
        world.tick();
    }
    check(!world.base(kHuman).standing && !world.robots()[left].dead, "the base is gone, a robot is left");
    check(world.outcome() == rr::Outcome::kLost, "lost all the same");
}

// The code that opens a hangar asks for no player.
RE_TEST_DATA(terraflux_3_turns_who_of_the_human_stands_in_a_hangar_against_the_own_base) {
    rr::World world(rr::test::paks_of(game_dir), 1, 3);
    const size_t guest = world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {29, 5});
    rr::test::ticks(world, kFirstThinks * kThink - 1);
    check(!world.robots()[guest].dead && world.robots()[guest].next < 0, "it stands there");
    rr::test::ticks(world, 1);
    check(world.robots()[guest].siege == kHuman && world.robots()[guest].next >= 0, "on its way against the own base");
}

// The start and the first wave on the north bridge, as tools/oracle/scenarios/terraflux3.txt takes them in the
// original.
RE_TEST_DATA(terraflux_3_draws_its_views) {
    rr::test::compare_views(rr::test::paks_of(game_dir), 1, 3,
                            {{"t3-start", kStartFrame}, {"t3-bridge", kBridgeFrame, rr::test::Click{579, 90}}});
}
