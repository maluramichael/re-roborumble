// What Red Star 11 and 12 bring: the three computer players with their cubes and the hunt for those that flee.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kHuman = 0, kComputer = 1;
constexpr int kPulse = 9, kBuzzer = 11, kCube = 15, kKangaroo = 2, kJetCar = 12;

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

}  // namespace

RE_TEST_DATA(the_computers_of_red_star_11_send_cubes_by_their_switches_to_the_base) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 11);
    check(world.funds(0) == 2400 && world.funds(1) == 1600 && world.funds(3) == 1600, "funds");
    for (int i = 0; i < 4; ++i) check(world.base(i).standing, "base " + std::to_string(i));
    check(world.robots().empty() && world.gates().size() == 3, "no start robots, three gates");
    // The first think chooses, the next one puts it into the production.
    for (int i = 0; i < 6; ++i) world.tick();
    for (int p = 1; p < 4; ++p) {
        check(world.orders(p).size() == 1, "an order of player " + std::to_string(p));
        if (world.orders(p).empty()) return;
        const rr::Order& order = world.orders(p).front();
        check((order.weapon == kPulse || order.weapon == kBuzzer) && order.legs == kCube &&
                  order.booster == rr::kRangeBooster,
              "a cube with a pulse gun or a buzzer");
    }
    std::array<bool, 3> opened{};
    bool unfolded = false, first = false, second = false, hit = false;
    for (int i = 0; i < 60000 && world.outcome() == rr::Outcome::kRunning; ++i) {
        world.tick();
        for (size_t g = 0; g < world.gates().size(); ++g) opened[g] = opened[g] || world.gates()[g].open;
        for (const rr::Robot& r : world.robots()) {
            if (r.dead) continue;
            unfolded |= r.morph == 0 && (r.patrol == 5 || r.patrol == 8);
            first |= r.player == 1 && r.patrol == 5 && tile_of(r) == rr::Tile{18, 31};
            second |= r.player == 3 && r.patrol == 8 && tile_of(r) == rr::Tile{17, 33};
        }
        hit |= world.base(0).hit >= 0;
    }
    check(std::count(opened.begin(), opened.end(), true) >= 2, "they open the gates");
    check(unfolded && first && second, "the first and the second unfold at their places");
    check(hit && world.outcome() == rr::Outcome::kLost, "a human who does nothing loses the base and the mission");
}

RE_TEST_DATA(the_robots_of_red_star_12_flee_with_the_speed_bonus) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 12);
    check((world.grid().at({6, 29}) & rr::kBonusMask) >> rr::kBonusShift == rr::kWeaponBonus,
          "a weapon bonus lies there");
    for (int i = 0; i < 4; ++i) check(!world.base(i).standing, "no base");
    int own = 0, theirs = 0;
    for (const rr::Robot& r : world.robots()) {
        own += r.player == kHuman && (r.weapon == rr::kForceField || r.legs == kKangaroo);
        theirs += r.player == kComputer && r.legs == kJetCar;
    }
    check(own == 4 && theirs == 6, std::to_string(own) + " of the human, " + std::to_string(theirs) + " jet cars");
    for (int i = 0; i < 3; ++i) world.tick();
    int runner = -1, hunter = -1;
    for (size_t i = 0; i < world.robots().size(); ++i) {
        const rr::Robot& r = world.robots()[i];
        if (r.player == kComputer) {
            check(r.has(rr::kSpeedBonus), "faster");
            runner = static_cast<int>(i);
        } else if (r.weapon != rr::kForceField) {
            hunter = static_cast<int>(i);
        }
    }
    // A robot of the human walks up to one of them: it keeps its distance.
    check(world.attack(hunter, runner), "after it");
    const rr::Tile from = tile_of(world.robots()[runner]);
    bool moved = false;
    for (int i = 0; i < 3000 && !moved; ++i) {
        world.tick();
        const rr::Tile at = tile_of(world.robots()[runner]);
        moved = std::abs(at.x - from.x) + std::abs(at.y - from.y) > 3;
    }
    check(moved, "it runs");
    check(world.outcome() == rr::Outcome::kRunning, "the hunt goes on");
}
