// What Red Star 9 and 10 bring: the force field, the amphibian, the hovercraft and the computer of both missions.
#include <cmath>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kHuman = 0, kComputer = 1, kOther = 2;  // no code of a mission moves the robots of the third player
constexpr int kChainGun = 0, kLaser = 8, kPulse = 9, kEraser = 10, kBuzzer = 11, kSilent = 14;
constexpr int kTwoLegsB = 0, kCaterpillar = 3, kAmphibian = 5, kTwoLegsA = 8, kSpider = 11, kJetCar = 12,
              kHovercraft = 13;

void ticks(rr::World& world, int count) {
    for (int i = 0; i < count; ++i) world.tick();
}

int lost(const rr::World& world, size_t robot) {
    return world.robots()[robot].max_hp - world.robots()[robot].hp;
}

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

// The first run of `length` free cells in a row with a free row above and below, from row `top` on.
rr::Tile open_ground(const rr::World& world, int length, int top) {
    const rr::Grid& grid = world.grid();
    const uint32_t mask = rr::legs_mask(kTwoLegsB);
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

}  // namespace

RE_TEST_DATA(two_standing_force_fields_hold_a_beam_that_burns_what_stands_in_it) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    const rr::Tile at = open_ground(world, 6, 36);
    const size_t left = world.place(kHuman, rr::kForceField, kTwoLegsB, at);
    ticks(world, 20);
    check(world.fields().empty(), "one head alone holds nothing");
    world.place(kHuman, rr::kForceField, kTwoLegsB, {at.x + 4, at.y});
    ticks(world, 20);
    check(world.fields().size() == 1, std::to_string(world.fields().size()) + " beams between the two");
    const size_t friendly = world.place(kHuman, kSilent, kCaterpillar, {at.x + 1, at.y});
    const size_t enemy = world.place(kOther, kSilent, kCaterpillar, {at.x + 2, at.y});
    const int before = lost(world, enemy);
    ticks(world, 1);
    check(lost(world, enemy) > before, "the enemy in the beam is hurt every tick");
    check(lost(world, friendly) == 0, "a robot of the same player is not");
    check(world.move(left, {at.x, at.y + 1}), "one walks away");
    ticks(world, 20);
    check(world.fields().empty(), "a walking head holds no beam");
}

RE_TEST_DATA(a_longer_force_field_is_weaker) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    std::vector<int> took;
    for (const int apart : {2, 5}) {
        rr::World world(paks, 0, 5);
        const rr::Tile at = open_ground(world, 6, 36);
        world.place(kHuman, rr::kForceField, kTwoLegsB, at);
        world.place(kHuman, rr::kForceField, kTwoLegsB, {at.x + apart, at.y});
        ticks(world, 20);
        const size_t enemy = world.place(kOther, kSilent, kCaterpillar, {at.x + 1, at.y});
        ticks(world, 1);
        took.push_back(lost(world, enemy));
    }
    check(took[0] > took[1] && took[1] > 0,
          std::to_string(took[0]) + " at two cells, " + std::to_string(took[1]) + " at five");
}

RE_TEST_DATA(hovercraft_and_amphibian_cross_deep_water_unharmed) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    const rr::Tile deep{3, 15};  // four steps of water
    const size_t tracks = world.place(kOther, kChainGun, kCaterpillar, {2, 15});
    const size_t floats = world.place(kOther, kChainGun, kHovercraft, deep);
    ticks(world, 10);
    check(lost(world, tracks) > 0, "a caterpillar is hurt in water");
    check(lost(world, floats) == 0, "a hovercraft rides above it");
    rr::World other(paks, 0, 5);
    check(other.grid().free(deep, rr::legs_mask(kAmphibian)), "an amphibian may walk there");
    const size_t swims = other.place(kOther, kChainGun, kAmphibian, deep);
    ticks(other, 10);
    check(lost(other, swims) == 0, "and swims in it");
}

RE_TEST_DATA(a_force_field_with_the_weapon_bonus_holds_on_the_walk) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    const rr::Tile at = open_ground(world, 6, 36);
    world.drop_bonus(rr::kWeaponBonus, at);
    const size_t left = world.place(kHuman, rr::kForceField, kTwoLegsB, at);
    world.place(kHuman, rr::kForceField, kTwoLegsB, {at.x + 4, at.y});
    ticks(world, 20);
    check(world.robots()[left].has(rr::kWeaponBonus) && world.fields().size() == 1, "a beam from a stronger head");
    check(world.move(left, {at.x, at.y + 1}), "it walks away");
    ticks(world, 20);
    check(world.fields().size() == 1, "and keeps its beam");
}

RE_TEST_DATA(the_computer_of_red_star_9_builds_robots_with_alien_bonuses) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 9);
    check(!world.offers_weapon(rr::kForceField), "no force field yet");
    check((world.grid().at({37, 31}) & rr::kBonusMask) >> rr::kBonusShift == rr::kWeaponBonus &&
              (world.grid().at({22, 10}) & rr::kBonusMask) >> rr::kBonusShift == rr::kDefenseBonus &&
              (world.grid().at({6, 23}) & rr::kBonusMask) >> rr::kBonusShift == rr::kSpeedBonus,
          "its bonuses on the map");
    const size_t before = world.robots().size();
    ticks(world, 200);
    check(world.robots().size() == before && world.orders(kComputer).empty(), "it waits at first");
    int collectors = 0, attackers = 0;
    bool parts = true, bonuses = true;
    for (int i = 0; i < 40000 && world.outcome() == rr::Outcome::kRunning && (collectors == 0 || attackers < 2); ++i) {
        world.tick();
        collectors = attackers = 0;
        for (const rr::Robot& r : world.robots()) {
            if (r.dead || r.player != kComputer || r.patrol < 0) continue;
            parts &= r.weapon == kLaser || r.weapon == kPulse || r.weapon == kEraser || r.weapon == kBuzzer;
            parts &= r.legs == kTwoLegsA || r.legs == kSpider || r.legs == kJetCar || r.legs == kHovercraft;
            bonuses &= r.has(rr::kSpeedBonus) && r.has(rr::kDefenseBonus);
            if (r.patrol >= 100) {
                ++collectors;
                bonuses &= r.has(rr::kWeaponBonus);
            } else {
                ++attackers;
            }
        }
    }
    check(parts, "of four heads and four chassis");
    check(bonuses, "faster and tougher, the one that stays also with the stronger weapon");
    check(collectors == 1 && attackers >= 2,
          std::to_string(collectors) + " stay and " + std::to_string(attackers) + " go");
    for (int i = 0; i < 40000 && world.outcome() == rr::Outcome::kRunning; ++i) world.tick();
    check(world.outcome() == rr::Outcome::kLost, "a human who does nothing loses");
}

RE_TEST_DATA(a_robot_of_red_star_9_runs_from_more_than_three) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 9);
    int runner = -1;
    for (int i = 0; i < 20000 && runner < 0; ++i) {
        world.tick();
        for (size_t k = 0; k < world.robots().size(); ++k)
            if (world.robots()[k].player == kComputer && world.robots()[k].patrol == 0) runner = static_cast<int>(k);
    }
    check(runner >= 0, "one on its way");
    const rr::Tile at = tile_of(world.robots()[runner]);
    std::vector<size_t> threat;
    for (int y = -3; y <= 3 && threat.size() < 4; ++y)
        for (int x = 2; x <= 3 && threat.size() < 4; ++x)
            if (world.grid().free({at.x + x, at.y + y}, rr::legs_mask(kCaterpillar)))
                threat.push_back(world.place(kHuman, kSilent, kCaterpillar, {at.x + x, at.y + y}));
    check(threat.size() == 4, "four of the human beside it");
    const auto apart = [&] {
        float sum = 0;
        for (const size_t t : threat)
            sum += std::hypot(world.robots()[runner].x - world.robots()[t].x,
                              world.robots()[runner].y - world.robots()[t].y);
        return sum / 4;
    };
    const float before = apart();
    ticks(world, 10);
    check(world.robots()[runner].patrol == 2, "it runs: state " + std::to_string(world.robots()[runner].patrol));
    ticks(world, 120);
    check(apart() > before + 100,
          std::to_string(static_cast<int>(before)) + " apart, then " + std::to_string(static_cast<int>(apart())));
}

RE_TEST_DATA(the_computer_of_red_star_10_takes_its_posts_and_opens_the_gate) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 10);
    check(world.offers_weapon(rr::kForceField) && world.offers_legs(kAmphibian), "force field and amphibian");
    bool posted = false, floating = false, opened = false, boosted = true;
    for (int i = 0; i < 60000 && world.outcome() == rr::Outcome::kRunning && !(posted && floating && opened); ++i) {
        world.tick();
        for (const rr::Gate& g : world.gates()) opened |= g.open;
        for (const rr::Robot& r : world.robots()) {
            if (r.dead || r.player != kComputer || r.patrol < 0) continue;
            boosted &= r.booster == rr::kAttackBooster;
            posted |= r.legs == kSpider && r.weapon == kPulse && tile_of(r) == rr::Tile{23, 28};
            floating |= r.legs == kHovercraft;
        }
    }
    check(boosted, "with the attack booster");
    check(posted, "a spider with a pulse gun at its post");
    check(floating, "hovercraft follow");
    check(opened, "a gate opens");
    for (int i = 0; i < 60000 && world.outcome() == rr::Outcome::kRunning; ++i) world.tick();
    check(world.outcome() == rr::Outcome::kLost, "a human who does nothing loses");
}
