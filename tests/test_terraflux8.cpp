// Facts read from rr_soft.exe 0x508cc0. The computer routine at 0x507ea0 and its map-specific patrols need an
// original run for verification.

#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;
using rr::test::tile_of;

RE_TEST_DATA(terraflux_8_sets_up_its_parts_and_funds) {
    const rr::World world(rr::test::paks_of(game_dir), 1, 8);
    check(world.funds(0) == 9999 && world.funds(1) == 2000 && world.funds(2) == 3000 && world.funds(3) == 3000,
          "the four funds values");
    check(
        world.offers_weapon(rr::kEraser) && world.offers_weapon(rr::kBuzzer) && world.offers_weapon(rr::kDisturberHead),
        "Eraser, Buzzer and Disrupter are offered");
    check(world.offers_legs(rr::kSpider) && world.offers_legs(rr::kJetCar), "Spider and Jet-Car are offered");
    check(world.robots().size() == 3, "the empty map has only the three robots from setup");
    for (size_t i = 0; i < world.robots().size(); ++i) {
        const rr::Robot& robot = world.robots()[i];
        check(robot.player == 0 && robot.weapon == rr::kOiler && robot.legs == rr::kFourTires &&
                  robot.booster == rr::kSpeedBooster && robot.patrol == 7,
              "an Oiler with the setup patrol state");
        check(tile_of(robot) == rr::Tile{28, static_cast<int>(i) + 11}, "the setup row in the tunnel");
    }
}
