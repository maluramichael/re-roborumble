// The nitrogrenade: it freezes robots and water, and whatever hits a frozen robot destroys it.
#include <string>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kHuman = 0, kComputer = 1;
constexpr int kChainGun = 0, kLegs2B = 0;

rr::PakSet paks_of(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(rr::test::widen(game_dir)));
}

// Ticks until the robot is frozen, at most 200.
bool frozen_soon(rr::World& world, size_t robot) {
    for (int i = 0; i < 200 && world.robots()[robot].frozen == 0 && !world.robots()[robot].dead; ++i) world.tick();
    return world.robots()[robot].frozen > 0;
}

}  // namespace

RE_TEST_DATA(a_nitrogrenade_freezes_a_robot_until_it_thaws) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 1);
    const size_t thrower = world.place(kHuman, rr::kNitro, rr::kSnailLegs, {17, 12});
    const size_t prey = world.place(kComputer, rr::kForceField, kLegs2B, {20, 12});
    const size_t flies = world.place(kComputer, rr::kForceField, rr::kAntigravLegs, {20, 13});
    world.salute(thrower, 20 * 200 + 100, 12 * 200 + 100);
    check(frozen_soon(world, prey), "frozen by the burst");
    check(world.robots()[flies].frozen == 0, "what is off the ground is not");
    const rr::Robot before = world.robots()[prey];
    check(before.frozen > 590, std::to_string(before.frozen));
    world.move(prey, {24, 12});
    for (int i = 0; i < 500; ++i) world.tick();
    check(world.robots()[prey].x == before.x && world.robots()[prey].y == before.y, "it stands in the ice");
    for (int i = 0; i < 200; ++i) world.tick();
    check(!world.robots()[prey].dead && world.robots()[prey].frozen == 0, "thawed");
}

RE_TEST_DATA(a_frozen_robot_dies_from_any_hit) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 1);
    const size_t thrower = world.place(kHuman, rr::kNitro, rr::kSnailLegs, {17, 12});
    const size_t prey = world.place(kComputer, rr::kForceField, rr::kSnailLegs, {20, 12});
    world.salute(thrower, 20 * 200 + 100, 12 * 200 + 100);
    check(frozen_soon(world, prey), "frozen");
    const size_t gun = world.place(kHuman, kChainGun, kLegs2B, {20, 14});
    world.attack(gun, prey);
    for (int i = 0; i < 100 && !world.robots()[prey].dead; ++i) world.tick();
    const rr::Robot& r = world.robots()[prey];
    check(r.dead && r.hp > 0, "destroyed with energy left: " + std::to_string(r.hp));
}

RE_TEST_DATA(a_nitrogrenade_freezes_water_and_it_thaws_again) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 5);
    const rr::Tile deep{3, 15};  // four steps of water
    const uint32_t water = world.grid().at(deep);
    check((water & rr::kWater) != 0, "water");
    const size_t thrower = world.place(kHuman, rr::kNitro, rr::kPropellerLegs, {7, 15});
    world.salute(thrower, 3 * 200 + 100, 15 * 200 + 100);
    for (int i = 0; i < 100 && (world.grid().at(deep) & rr::kIced) == 0; ++i) world.tick();
    const uint32_t ice = world.grid().at(deep);
    check((ice & rr::kIced) != 0 && (ice & (rr::kWater | rr::kTaken)) == 0, "ice to walk on");
    check(world.depth(3 * 200 + 100, 15 * 200 + 100) == 0, "level ground");
    // Legs that drown in it stand on it, frozen with the water.
    const size_t tracks = world.place(kHuman, kChainGun, 3, deep);
    for (int i = 0; i < 100; ++i) world.tick();
    check(world.robots()[tracks].hp == world.robots()[tracks].max_hp, "dry");
    for (int i = 0; i < 1200 && (world.grid().at(deep) & rr::kIced) != 0; ++i) world.tick();
    check((world.grid().at(deep) & rr::kWater) != 0, "water again");
    for (int i = 0; i < 100; ++i) world.tick();
    check(world.robots()[tracks].dead || world.robots()[tracks].hp < world.robots()[tracks].max_hp, "and it drowns");
}
