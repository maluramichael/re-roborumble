// The rules of a mission: costs, funds and production, without graphics.
#include <algorithm>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/text.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

std::vector<uint8_t> bytes(const std::string& s) {
    return {s.begin(), s.end()};
}

void ticks(rr::World& world, int count) {
    for (int i = 0; i < count; ++i) world.tick();
}

}  // namespace

RE_TEST(ini_sections_are_kept_apart) {
    const auto data = bytes("[Head1]\r\nMetalCost=150\r\nMetalCost=1\r\n[Head10]   # eraser\r\nMetalCost=200  # x\r\n");
    check(rr::ini_values(data).at("MetalCost") == "150", "without a section the first one counts");
    check(rr::ini_values(data, "Head1").at("MetalCost") == "150", "Head1 is not Head10");
    check(rr::ini_values(data, "Head10").at("MetalCost") == "200  # x", "a header with a comment");
    check(rr::ini_values(data, "Head2").empty(), "a section that is not there");
}

RE_TEST_DATA(world_builds_robots_in_a1) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t enemies = world.robots().size();
    check(enemies == 9, "the nine robots of the .ir");
    check(std::all_of(world.robots().begin(), world.robots().end(),
                      [](const rr::Robot& r) { return r.player == 1 && r.weapon == 8 && r.legs == 8; }),
          "they are the computer's lasers on two legs");

    // The prices of the build screen of the original: 200 for the chain gun, 250 for the rockets, on two legs.
    check(world.funds(0) == 1600, "Red Star 1 gives 1600");
    check(world.rules().cost(0, 0) == 200 && world.rules().cost(1, 0) == 250, "costs");
    // Measured on the original: 384 pictures at 60 a second for the first, 528 for the second, 5 ticks in 8.
    check(world.rules().ticks(200) == 384 * 5 / 8 && world.rules().ticks(250) == 528 * 5 / 8, "build times");

    check(!world.order(0, 2, 0) && !world.order(0, 0, 1) && !world.order(0, -1, 0), "parts A1 does not offer");
    check(world.funds(0) == 1600, "cost nothing");

    check(world.order(0, 0, 0) && world.order(0, 1, 0), "two orders");
    check(world.funds(0) == 1150, "are paid at once");
    ticks(world, 239);
    check(world.robots().size() == enemies, "not yet");
    check(world.orders(0).back().ticks_left == 330, "the second one waits");
    world.tick();
    check(world.robots().size() == enemies + 1, "the first one is built");
    const rr::Robot built = world.robots().back();
    check(built.player == 0 && built.weapon == 0 && built.legs == 0 && built.x == 7100 && built.y == 900,
          "at the own base");
    ticks(world, 329);
    check(world.robots().size() == enemies + 1, "not yet");
    world.tick();
    check(world.robots().size() == enemies + 2 && world.orders(0).empty(), "the second one is built");

    while (world.order(0, 0, 0)) {
    }
    check(world.funds(0) == 150 && world.orders(0).size() == 5, "as far as the funds reach");
}
