// The nine boosters of the professor: what each does to a robot, on the map of mission 1.
#include <string>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kOther = 1, kPulse = 9, kHover = 8;
constexpr rr::Tile kHere{17, 12};  // open ground to the east

rr::Tile east(int cells) {
    return {kHere.x + cells, kHere.y};
}

rr::PakSet game_paks(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(rr::test::widen(game_dir)));
}

// What the first pulse takes from a chain gun robot two cells away: 42 without boosters.
int pulse_damage(const rr::PakSet& paks, int shooter, int target) {
    rr::World world(paks, 0, 1);
    world.place(kOther, kPulse, kHover, kHere, shooter);
    const size_t struck = world.place(0, 0, 0, east(2), target);
    for (int t = 0; t < 300 && world.robots()[struck].hp == world.robots()[struck].max_hp; ++t) world.tick();
    return world.robots()[struck].max_hp - world.robots()[struck].hp;
}

// The ticks between the first two shots of a pulse gun.
int pulse_interval(const rr::PakSet& paks, int booster) {
    rr::World world(paks, 0, 1);
    world.place(kOther, kPulse, kHover, kHere, booster);
    world.place(0, 0, 0, east(2), rr::kShieldBooster);
    int first = 0;
    for (int t = 1; t < 600; ++t) {
        world.tick();
        if (!first && world.shots_fired(kOther) == 1) first = t;
        if (world.shots_fired(kOther) == 2) return t - first;
    }
    return 0;
}

// Whether a chain gun fires at an enemy six cells away, one more than it reaches.
bool gun_reaches_six_cells(const rr::PakSet& paks, int booster) {
    rr::World world(paks, 0, 1);
    world.place(0, 0, 0, kHere, booster);
    world.place(kOther, 0, 0, east(6), rr::kCloakBooster);  // so that it does not come closer
    world.place(kOther, 0, 0, east(6 + 1));
    for (int t = 0; t < 100; ++t) world.tick();
    return world.shots_fired(0) > 0;
}

// How far a robot walks in one tick.
float step_of(const rr::PakSet& paks, int booster) {
    rr::World world(paks, 0, 1);
    const size_t robot = world.place(0, 0, 0, kHere, booster);
    world.move(robot, east(3));
    world.tick();
    const float from = world.robots()[robot].x;
    world.tick();
    return world.robots()[robot].x - from;
}

// How far the legs turn in the first tick of a way back.
int turn_of(const rr::PakSet& paks, int booster) {
    rr::World world(paks, 0, 1);
    const size_t robot = world.place(0, 0, 0, east(3), booster);
    world.move(robot, kHere);
    world.tick();
    const int heading = world.robots()[robot].heading;
    return heading > 128 ? 256 - heading : heading;
}

}  // namespace

RE_TEST_DATA(the_speed_booster_walks_twice_as_far) {
    const rr::PakSet paks = game_paks(game_dir);
    const float plain = step_of(paks, -1), quick = step_of(paks, rr::kSpeedBooster);
    check(plain > 0 && quick > 1.99f * plain && quick < 2.01f * plain,
          std::to_string(quick) + " and " + std::to_string(plain));
}

RE_TEST_DATA(the_turning_booster_turns_three_times_as_fast) {
    const rr::PakSet paks = game_paks(game_dir);
    const int plain = turn_of(paks, -1), quick = turn_of(paks, rr::kTurnBooster);
    check(plain > 0 && quick == 3 * plain, std::to_string(quick) + " and " + std::to_string(plain));
}

RE_TEST_DATA(the_power_booster_adds_three_tenths_of_damage) {
    const rr::PakSet paks = game_paks(game_dir);
    check(pulse_damage(paks, -1, -1) == 42, "42 without");
    check(pulse_damage(paks, rr::kPowerBooster, -1) == 55, "55 with");
}

RE_TEST_DATA(the_range_booster_reaches_two_cells_further) {
    const rr::PakSet paks = game_paks(game_dir);
    check(!gun_reaches_six_cells(paks, -1), "a chain gun does not reach six cells");
    check(gun_reaches_six_cells(paks, rr::kRangeBooster), "with the booster it does");
}

RE_TEST_DATA(the_fire_rate_booster_reloads_in_seven_tenths) {
    const rr::PakSet paks = game_paks(game_dir);
    check(pulse_interval(paks, -1) == 96, "96 ticks without");
    const int quick = pulse_interval(paks, rr::kRateBooster);
    check(quick == 67, "67 with, took " + std::to_string(quick));
}

RE_TEST_DATA(the_shield_booster_takes_three_tenths_of_the_damage) {
    const rr::PakSet paks = game_paks(game_dir);
    check(pulse_damage(paks, -1, rr::kShieldBooster) == 29, "29 of 42");
}

RE_TEST_DATA(a_camouflaged_robot_is_not_seen_until_it_fires) {
    const rr::PakSet paks = game_paks(game_dir);
    rr::World world(paks, 0, 1);
    const size_t hidden = world.place(0, 0, 0, kHere, rr::kCloakBooster);
    const size_t enemy = world.place(kOther, 0, 0, east(3));
    for (int t = 0; t < 200; ++t) world.tick();
    check(world.shots_fired(0) == 0 && world.shots_fired(kOther) == 0, "neither fires: unseen, and it holds its fire");
    check(world.attack(hidden, enemy), "told to attack");
    for (int t = 0; t < 200 && world.shots_fired(kOther) == 0; ++t) world.tick();
    check(world.shots_fired(0) > 0 && !world.robots()[hidden].cloaked, "its first shot shows it");
    check(world.shots_fired(kOther) > 0, "and the other one answers");
}

RE_TEST_DATA(the_maximum_weapon_booster_is_power_range_and_fire_rate) {
    const rr::PakSet paks = game_paks(game_dir);
    check(pulse_damage(paks, rr::kAttackBooster, -1) == 55, "power");
    check(gun_reaches_six_cells(paks, rr::kAttackBooster), "range");
    check(pulse_interval(paks, rr::kAttackBooster) == 67, "fire rate");
    check(pulse_damage(paks, -1, rr::kAttackBooster) == 42, "no shield");
}

RE_TEST_DATA(the_maximum_defense_booster_is_speed_turning_and_shield) {
    const rr::PakSet paks = game_paks(game_dir);
    check(step_of(paks, rr::kDefenseBooster) > 1.99f * step_of(paks, -1), "speed");
    check(turn_of(paks, rr::kDefenseBooster) == 3 * turn_of(paks, -1), "turning");
    check(pulse_damage(paks, -1, rr::kDefenseBooster) == 29, "shield");
    check(pulse_damage(paks, rr::kDefenseBooster, -1) == 42, "no power");
}

RE_TEST_DATA(every_booster_has_its_price_on_the_build_screen) {
    const rr::PakSet paks = game_paks(game_dir);
    rr::World world(paks, 0, 1);
    const int plain = world.cost(0, 0, -1);
    for (int b = 0; b < rr::kBoosters; ++b) {
        const int extra = b == rr::kCloakBooster ? 300 : b >= rr::kAttackBooster ? 150 : 50;
        check(world.cost(0, 0, b) == plain + extra, "booster " + std::to_string(b));
    }
    check(world.order(0, 0, 0, rr::kCloakBooster) && world.funds(0) == 1600 - plain - 300, "paid with the order");
}
