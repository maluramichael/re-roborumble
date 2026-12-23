// What Red Star 15 brings: the whirlwind (holo) and the infector, the alien weapon bonuses, the computer of the mission
// and the waves of a base that belong to nobody.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kHuman = 0, kComputer = 1;
constexpr int kChainGun = 0, kRockets = 1, kPulse = 9, kEraser = 10, kLegs2B = 0, kLegs2A = 8;
// Open ground of mission 1, to the east of it too.
constexpr rr::Tile kHere{17, 12};

rr::Tile east(int cells) {
    return {kHere.x + cells, kHere.y};
}

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

void run(rr::World& world, int ticks) {
    for (int i = 0; i < ticks; ++i) world.tick();
}

rr::PakSet paks_of(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(rr::test::widen(game_dir)));
}

}  // namespace

RE_TEST_DATA(red_star_15_starts_with_two_bases_two_doors_and_seven_alien_weapons) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 15);
    check(world.funds(kHuman) == 3500 && world.funds(kComputer) == 15000, "funds");
    check(world.offers_weapon(rr::kNukeHead) && !world.offers_weapon(rr::kHolo), "the heads of Red Star only");
    check(world.robots().empty(), "no robots yet");
    check(world.gates().size() == 2, "two gates");
    check(world.base(kHuman).standing && world.base(kHuman).at.x == 44 && world.base(kHuman).at.y == 28, "own base");
    check(world.base(kComputer).standing && world.base(kComputer).at.x == 4 && world.base(kComputer).at.y == 4,
          "the other");
    for (const rr::Tile at : {rr::Tile{10, 37}, {46, 6}, {47, 6}, {46, 7}, {47, 7}, {46, 8}, {47, 8}})
        check((world.grid().at(at) & rr::kBonusMask) >> rr::kBonusShift == rr::kWeaponBonus,
              "a weapon bonus at " + std::to_string(at.x) + " " + std::to_string(at.y));
}

// rr_soft.exe has no rule that would lose the mission with nobody on a switch: it runs on.
RE_TEST_DATA(red_star_15_is_not_lost_with_nobody_on_a_switch) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 15);
    world.place(kHuman, kChainGun, kLegs2B, {44, 31});
    run(world, 2000);
    check(world.outcome() == rr::Outcome::kRunning, "still running");
}

RE_TEST_DATA(a_whirlwind_takes_a_robot_along_and_drops_it) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 1);
    world.place(kComputer, rr::kHolo, rr::kSnailLegs, kHere);
    const size_t prey = world.place(kHuman, rr::kForceField, kLegs2B, east(3));
    const float x = world.robots()[prey].x, y = world.robots()[prey].y;
    int held = 0;
    for (int i = 0; i < 600 && !(held > 0 && !world.robots()[prey].carried); ++i) {
        world.tick();
        held += world.robots()[prey].carried;
    }
    const rr::Robot& r = world.robots()[prey];
    check(held > 5, "carried for " + std::to_string(held) + " ticks");
    check(!r.carried, "and let go");
    check(std::hypot(r.x - x, r.y - y) > 200, "somewhere else");
    // 24 of the hit and 50 of the fall, base_damage 70 percent of each.
    check(r.dead || r.max_hp - r.hp >= 52, std::to_string(r.max_hp - r.hp));
}

RE_TEST_DATA(a_carried_robot_does_not_fire) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 1);
    world.place(kComputer, rr::kHolo, rr::kSnailLegs, kHere);
    const size_t prey = world.place(kHuman, kRockets, rr::kSnailLegs, east(3));
    for (int i = 0; i < 600 && !world.robots()[prey].carried; ++i) world.tick();
    check(world.robots()[prey].carried, "caught");
    const int shot = world.robots()[prey].shot_at;
    int fired = 0;
    while (world.robots()[prey].carried) {
        world.tick();
        fired += world.robots()[prey].shot_at != shot;
    }
    check(fired == 0, "silent in the air");
}

RE_TEST_DATA(an_infected_robot_loses_energy_until_it_is_gone) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 1);
    world.place(kComputer, rr::kInfector, rr::kSnailLegs, kHere);
    const size_t prey = world.place(kHuman, rr::kForceField, kLegs2B, east(1));
    const size_t beside = world.place(kHuman, rr::kForceField, kLegs2B, east(8));
    for (int i = 0; i < 600 && world.robots()[prey].infected == 0; ++i) world.tick();
    check(world.robots()[prey].infected == 1, "ill, without the bonus not catching");
    const int hp = world.robots()[prey].hp;
    run(world, 40);
    check(world.robots()[prey].dead || world.robots()[prey].hp < hp, "it wastes");
    run(world, 3000);
    check(world.robots()[prey].dead, "to the end");
    check(world.robots()[beside].infected == 0, "the one far off stays well");
}

RE_TEST_DATA(an_infector_with_the_weapon_bonus_makes_the_neighbours_ill_too) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 15);
    // On one of the alien weapon bonuses of the map.
    const size_t head = world.place(kComputer, rr::kInfector, rr::kSnailLegs, {46, 7});
    const size_t first = world.place(kHuman, rr::kForceField, kLegs2B, {45, 7});
    const size_t second = world.place(kHuman, rr::kForceField, kLegs2B, {44, 8});
    for (int i = 0; i < 600 && world.robots()[first].infected == 0 && world.robots()[second].infected == 0; ++i)
        world.tick();
    run(world, 3);
    check(world.robots()[head].has(rr::kWeaponBonus), "it has the bonus");
    const int a = world.robots()[first].infected, b = world.robots()[second].infected;
    check((a == 2 && b == 1) || (a == 1 && b == 2) || (a == 2 && b == 2), std::to_string(a) + " " + std::to_string(b));
}

// 0x47bd20: the waves of a stage that blows up in mission 15 spare nobody, not even the owner of the base.
RE_TEST_DATA(the_waves_of_a_base_of_red_star_15_belong_to_nobody) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 15);
    const rr::Tile base = world.base(kComputer).at;
    std::vector<size_t> guns;
    for (const int dx : {-3, -2, -1, 1, 2, 3})
        for (const int dy : {3, 4})
            if ((world.grid().at({base.x + dx, base.y + dy}) & rr::kTaken) == 0)
                guns.push_back(world.place(kHuman, kRockets, rr::kSnailLegs, {base.x + dx, base.y + dy}));
    for (const size_t i : guns) world.move(i, base);
    for (int i = 0; i < 6000 && world.base(kComputer).stages == 3; ++i) world.tick();
    check(world.base(kComputer).stages < 3, "a stage blown");
    check(!world.waves().empty(), "waves");
    for (const rr::Wave& wave : world.waves()) check(wave.owner == rr::kPlayers, "of nobody");
}

RE_TEST_DATA(the_computer_of_red_star_15_builds_alien_weapons_and_holds_the_switch) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 15);
    run(world, 6);
    check(world.orders(kComputer).size() == 1, "an order");
    if (world.orders(kComputer).empty()) return;
    const rr::Order first = world.orders(kComputer).front();
    check(first.weapon == kPulse && first.legs == kLegs2A, "a pulse gun first");
    bool switched = false;
    int holos = 0, infectors = 0, erasers = 0, most = 0;
    for (int i = 0; i < 60000 && world.outcome() == rr::Outcome::kRunning; ++i) {
        world.tick();
        int now = 0, h = 0, n = 0, e = 0;
        for (const rr::Robot& r : world.robots()) {
            if (r.dead || r.player != kComputer) continue;
            ++now;
            h += r.weapon == rr::kHolo;
            n += r.weapon == rr::kInfector && r.has(rr::kWeaponBonus);
            e += r.weapon == kEraser;
            switched |= tile_of(r).x == 28 && tile_of(r).y == 34;
        }
        holos = std::max(holos, h), infectors = std::max(infectors, n), erasers = std::max(erasers, e);
        most = std::max(most, now);
    }
    check(holos >= 2 && infectors >= 1 && erasers >= 1,
          std::to_string(holos) + " " + std::to_string(infectors) + " " + std::to_string(erasers));
    check(most >= 12, "an army of " + std::to_string(most));
    check(switched, "one of them on the switch");
}
