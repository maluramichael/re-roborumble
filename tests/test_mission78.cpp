// What Red Star 7 and 8 bring: the oiler, four tires, the gate and the third base of mission 7, the squads of
// mission 8.
#include <cmath>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using rr::test::ticks;
using rr::test::tile_of;

using re::test::check;

namespace {

constexpr int kHuman = 0, kComputer = 1, kOther = 2;  // no code of a mission moves the robots of the third player
using rr::kChainGun, rr::kOiler, rr::kLaser, rr::kPulse, rr::kEraser, rr::kBuzzer;
using rr::kTwoLegsFirepower, rr::kCaterpillar, rr::kFourTires, rr::kTwoLegsBrainpower, rr::kSpider, rr::kJetCar;

// The first run of `length` free cells in a row with a free row above and below, from row `top` on.
rr::Tile open_ground(const rr::World& world, int length, int top) {
    const rr::Grid& grid = world.grid();
    const uint32_t mask = rr::legs_mask(kTwoLegsFirepower);
    for (int y = top; y < grid.height - 2; ++y)
        for (int x = 2; x < grid.width - length - 2; ++x) {
            bool open = true;
            for (int dx = -1; dx <= length && open; ++dx)
                for (int dy = -1; dy <= 1 && open; ++dy) open = grid.free({x + dx, y + dy}, mask);
            if (open) return {x, y};
        }
    check(false, "no open ground");
    return {};
}

// An oiler of the human and a chain gun of nobody's side three cells east of it, in mission A5, whose buzzers stay far
// from there. Ticks until the oil is down.
struct Spill {
    rr::World world;
    size_t oiler, victim;
    rr::Tile at;
    Spill(const rr::PakSet& paks, bool boosted) : world(paks, 0, 5) {
        at = open_ground(world, 6, 36);
        if (boosted) world.drop_bonus(rr::kWeaponBonus, at);
        oiler = world.place(kHuman, kOiler, kFourTires, at);
        victim = world.place(kOther, kChainGun, kTwoLegsFirepower, {at.x + 3, at.y});
        for (int i = 0; i < 300 && world.puddles().empty(); ++i) world.tick();
        check(world.puddles().size() == 1, "the oiler has spilled its oil");
    }
    const rr::Robot& enemy() const { return world.robots()[victim]; }
};

}  // namespace

RE_TEST_DATA(oil_lands_on_the_enemy_and_stops_its_fire_and_its_walk) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    Spill s(paks, false);
    const rr::Puddle puddle = s.world.puddles().front();
    check(puddle.player == kHuman && !puddle.strong && puddle.left == 750, "30 seconds of oil of the human");
    check(std::abs(static_cast<int>(puddle.x) / 200 - (s.at.x + 3)) <= 1 && static_cast<int>(puddle.y) / 200 == s.at.y,
          "at the enemy");
    const int fired = s.world.shots_fired(kOther), hp = s.enemy().hp;
    const float x = s.enemy().x;
    check(s.world.move(s.victim, {s.at.x + 5, s.at.y}), "it is ordered away");
    ticks(s.world, 200);
    check(std::fabs(s.enemy().x - x) < 30, "and creeps: " + std::to_string(s.enemy().x - x));
    check(s.world.shots_fired(kOther) == fired, "it does not fire in the oil");
    check(s.enemy().hp == hp, "ordinary oil does no harm");
    check(s.world.shots_fired(kHuman) == 1, "one grenade: an oiled enemy is not aimed at again");
    ticks(s.world, 700);
    check(s.world.puddles().empty() || s.world.shots_fired(kHuman) > 1, "the oil is gone after its time");
}

RE_TEST_DATA(own_oil_takes_the_effect_away) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    Spill s(paks, false);
    const rr::Tile middle = tile_of(s.enemy());
    const size_t own = s.world.place(kHuman, kChainGun, kTwoLegsFirepower, {middle.x, middle.y + 1});
    const float x = s.world.robots()[own].x;
    check(s.world.move(own, {middle.x + 2, middle.y + 1}), "it walks on in the oil");
    ticks(s.world, 80);
    check(s.world.robots()[own].x > x + 250, "a robot of the oiler's side walks as ever");
}

RE_TEST_DATA(the_oil_of_the_weapon_bonus_holds_and_burns) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    Spill s(paks, true);
    check(s.world.puddles().front().strong, "strong oil");
    s.world.move(s.victim, {s.at.x + 5, s.at.y});
    const float x = s.enemy().x;
    const int hp = s.enemy().hp;
    ticks(s.world, 320);
    check(s.enemy().x == x, "it cannot move at all");
    check(s.enemy().hp < hp, "and is hurt");
    check(s.world.shots_fired(kOther) == 0 || s.enemy().turret >= 0, "its head spins");
}

RE_TEST_DATA(four_tires_walk_as_fast_as_two_legs_and_faster_than_a_caterpillar) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 5);
    const rr::Tile at = open_ground(world, 6, 36);
    const size_t tires = world.place(kOther, kChainGun, kFourTires, at);
    const size_t tracks = world.place(kOther, kChainGun, kCaterpillar, {at.x, at.y + 1});
    const size_t legs = world.place(kOther, kChainGun, kTwoLegsBrainpower, {at.x, at.y - 1});  // the Brainpower chassis
    const float x = world.robots()[tires].x;
    world.move(legs, {at.x + 5, at.y - 1});
    world.move(tires, {at.x + 5, at.y});
    world.move(tracks, {at.x + 5, at.y + 1});
    ticks(world, 60);
    check(std::fabs(world.robots()[tires].x - x - 300) < 1, "five a tick");
    check(std::fabs(world.robots()[legs].x - x - 300) < 1, "as two legs do");
    check(world.robots()[tracks].x - x < 200, "a caterpillar walks three");
    check(world.robots()[tires].max_hp > 0 && world.cost(kChainGun, kFourTires, -1) > 100, "with armour and a price");
}

RE_TEST_DATA(red_star_7_starts_with_the_bonuses_and_the_third_base) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const rr::World world(paks, 0, 7);
    check(world.offers_legs(kFourTires) && !world.offers_weapon(kOiler), "four tires, no oiler yet");
    check(world.funds(kHuman) == 1600 && world.funds(kOther) == 2000, "the funds");
    check(world.base(0).standing && world.base(kComputer).standing && world.base(kOther).standing, "three bases");
    check(world.gates().size() == 1 && !world.gates()[0].open, "a shut gate");
    check(world.robots().size() == 8, "eight robots before the gate");
    for (const rr::Robot& r : world.robots())
        check(r.player == kComputer && r.has(rr::kWeaponBonus) && r.has(rr::kDefenseBonus) && r.unpaid &&
                  r.booster == rr::kAttackBooster,
              "with both bonuses and the attack booster");
    for (const rr::Tile bonus : {rr::Tile{25, 5}, rr::Tile{24, 9}, rr::Tile{33, 5}, rr::Tile{32, 9}})
        check((world.grid().at(bonus) & rr::kBonusMask) >> rr::kBonusShift == rr::kSpeedBonus, "a speed bonus");
}

RE_TEST_DATA(the_third_base_builds_for_the_computer_and_gets_its_souls) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 7);
    for (int i = 0; i < 3000 && world.robots().size() == 8; ++i) world.tick();
    check(world.robots().size() > 8, "a robot is built");
    const rr::Robot built = world.robots()[8];
    check(built.player == kComputer && built.weapon == kLaser && built.legs == kTwoLegsBrainpower &&
              built.booster == rr::kSpeedBooster && !built.unpaid,
          "a laser with the speed booster, of the computer");
    check(std::abs(tile_of(built).x - 42) <= 3 && std::abs(tile_of(built).y - 7) <= 3, "beside the third base");

    // Pulse guns of the human around it until it falls.
    const rr::Tile at = tile_of(built);
    for (int dx = -2; dx <= 2; ++dx)
        if (dx != 0 && world.grid().free({at.x + dx, at.y}, rr::legs_mask(kTwoLegsBrainpower)))
            world.place(kHuman, kPulse, kTwoLegsBrainpower, {at.x + dx, at.y});
    for (int i = 0; i < 3000 && !world.robots()[8].dead; ++i) world.tick();
    check(world.robots()[8].dead, "it falls");
    bool flies = false;
    for (const rr::Soul& soul : world.souls())
        if (soul.robot == 8)
            flies = soul.to_x == 42 * 200.0f && soul.to_y == 7 * 200.0f && soul.refund == world.cost(kLaser, 8, 0);
    check(flies, "its soul flies to the third base with its price");
}

RE_TEST_DATA(the_computer_of_red_star_7_holds_the_gate_open_and_goes_out) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 7);
    bool opened = false, through = false, at_switch = false;
    for (int i = 0; i < 12000 && !(opened && through); ++i) {
        world.tick();
        opened |= world.gates()[0].open;
        for (const rr::Robot& r : world.robots()) {
            if (r.dead || r.player != kComputer) continue;
            at_switch |= tile_of(r) == rr::Tile{11, 40};
            through |= r.booster == rr::kAttackBooster && tile_of(r).x < 28 && tile_of(r).y > 30;
        }
    }
    check(at_switch, "one of them goes to the switch");
    check(opened, "the gate opens");
    check(through, "the robots before the gate go out");
}

RE_TEST_DATA(red_star_8_is_attacked_squad_by_squad_and_lost_with_the_base) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 8);
    check(world.offers_weapon(kOiler) && world.offers_legs(kFourTires), "the oiler and four tires");
    check((world.grid().at({20, 14}) & rr::kBonusMask) >> rr::kBonusShift == rr::kWeaponBonus &&
              (world.grid().at({19, 25}) & rr::kBonusMask) >> rr::kBonusShift == rr::kWeaponBonus,
          "two weapon bonuses");
    check(world.robots().size() > 40 && world.robots().size() <= 66, std::to_string(world.robots().size()) + " robots");
    std::vector<int> pulses(8, 0);
    for (const rr::Robot& r : world.robots()) {
        check(r.player == kComputer && r.unpaid && r.patrol >= 0 && r.patrol < 8, "of the computer, in a squad");
        check(r.weapon == kEraser || r.weapon == kBuzzer || r.weapon == kPulse, "its head");
        check(r.legs == kTwoLegsBrainpower || r.legs == kSpider || r.legs == kJetCar, "its legs");
        if (r.weapon == kPulse) ++pulses[r.patrol];
    }
    for (const int n : pulses) check(n <= 1, "one pulse gun a squad at most");

    ticks(world, 240);
    for (const rr::Robot& r : world.robots()) check(r.siege < 0 && r.next < 0, "they wait at first");
    ticks(world, 30);
    int squad = -1, sent = 0;
    for (const rr::Robot& r : world.robots()) {
        if (r.siege < 0) continue;
        if (squad < 0) squad = r.patrol;
        check(r.patrol == squad, "one squad first");
        ++sent;
    }
    check(sent >= 2, "one robot a think: " + std::to_string(sent));
    for (int i = 0; i < 20000 && world.outcome() == rr::Outcome::kRunning; ++i) world.tick();
    check(world.outcome() == rr::Outcome::kLost && !world.base(0).standing, "lost with the base");
}

// A tunnel (elements/tunel1.m: xTx) is two walls with a way between them.
RE_TEST_DATA(a_tunnel_of_red_star_8_is_walked_through_between_its_walls) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 8);
    const rr::Grid& grid = world.grid();
    for (int y : {32, 33})
        check(grid.free({20, y}, rr::kTaken) && !grid.free({19, y}, rr::kTaken) && !grid.free({21, y}, rr::kTaken),
              "a way between walls in row " + std::to_string(y));
    const size_t walker = world.place(kOther, kChainGun, kFourTires, {20, 30});
    world.move(walker, {20, 34});
    for (int i = 0; i < 400 && tile_of(world.robots()[walker]).y < 34; ++i) {
        world.tick();
        const rr::Tile at = tile_of(world.robots()[walker]);
        if (at.y == 32 || at.y == 33) check(at.x == 20, "it stays in the tunnel");
    }
    check(tile_of(world.robots()[walker]).y == 34, "and comes out on the other side");
}
