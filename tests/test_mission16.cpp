// What Red Star 16 brings: the three aliens that nothing destroys and their head, the laser shield, the switches in
// groups of five, the last gates and the way to the super weapon.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/mission.h"
#include "game/world.h"
#include "gfx/renderer.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kHuman = 0, kComputer = 1, kAliens = 3;
constexpr int kRockets = 1, kLegs2B = 0;
// The middle of the last group of switch cells.
constexpr rr::Tile kLast{40, 74};
constexpr rr::Tile kPlus[5] = {{0, -1}, {-1, 0}, {0, 0}, {1, 0}, {0, 1}};

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

void run(rr::World& world, int ticks) {
    for (int i = 0; i < ticks; ++i) world.tick();
}

rr::PakSet paks_of(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(rr::test::widen(game_dir)));
}

bool blocked(const rr::World& world, rr::Tile at) {
    return (world.grid().at(at) & 0x800001) != 0;
}

int shielded_glows(const rr::World& world) {
    int n = 0;
    for (const rr::Glow& glow : world.glows()) n += glow.piece >= 0;
    return n;
}

}  // namespace

RE_TEST_DATA(red_star_16_starts_with_three_aliens_a_shield_and_five_shut_gates) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 16);
    check(world.funds(kHuman) == 5000, "funds " + std::to_string(world.funds(kHuman)));
    check(!world.base(kComputer).standing && world.base(kHuman).standing, "only the own base");
    check(world.robots().size() == 3, std::to_string(world.robots().size()));
    constexpr rr::Tile kStarts[3] = {{66, 3}, {68, 12}, {76, 12}};
    for (size_t i = 0; i < 3 && i < world.robots().size(); ++i) {
        const rr::Robot& r = world.robots()[i];
        check(r.player == kAliens && r.weapon == rr::kAlienHead && r.legs == rr::kAlienLegs &&
                  r.booster == rr::kSpeedBooster && tile_of(r) == kStarts[i],
              "alien " + std::to_string(i));
    }
    check(world.shield(), "the shield");
    check(world.gates().size() == 5, "five gates");
    for (int y = 59; y <= 62; ++y)
        for (int x = 39; x <= 41; ++x) check(blocked(world, {x, y}), "shut " + std::to_string(y));
    for (int x = 36; x <= 38; ++x) check(blocked(world, {x, 84}), "the last one shut");
    check(!blocked(world, {40, 87}), "the goal is free");
    check(blocked(world, {78, 20}), "the eastern strip is shut");
}

RE_TEST_DATA(an_alien_takes_no_damage) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 1);
    const size_t alien = world.place(kComputer, rr::kAlienHead, rr::kAlienLegs, {17, 12});
    for (int y = 11; y <= 13; ++y) world.place(kHuman, kRockets, rr::kSnailLegs, {20, y});
    const int hp = world.robots()[alien].hp;
    run(world, 400);
    check(!world.robots()[alien].dead && world.robots()[alien].hp == hp, std::to_string(world.robots()[alien].hp));
}

RE_TEST_DATA(the_alien_head_fires_two_rockets_and_a_fan_of_seventeen_bolts) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 1);
    const size_t alien = world.place(kComputer, rr::kAlienHead, rr::kAlienLegs, {17, 12});
    world.place(kHuman, rr::kForceField, kLegs2B, {21, 12});
    for (int i = 0; i < 300 && world.shots().empty(); ++i) world.tick();
    check(world.robots()[alien].shot_at >= 0, "it fired");
    size_t rockets = 0, bolts = 0;
    int last = 0;
    for (const rr::Shot& shot : world.shots()) {
        rockets += shot.alien == 1;  // the small ones they shed are in the air too
        bolts += shot.weapon == 8;
        last = std::max(last, shot.delay);
    }
    check(rockets == 2 && bolts == 17, std::to_string(rockets) + " " + std::to_string(bolts));
    check(last > 70, "one after the other: " + std::to_string(last));
}

RE_TEST_DATA(the_shield_burns_what_stands_in_its_square) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 16);
    const size_t inside = world.place(kHuman, kRockets, rr::kSnailLegs, {47, 58});
    const size_t outside = world.place(kHuman, kRockets, rr::kSnailLegs, {46, 58});
    run(world, 2);
    check(world.robots()[inside].dead, "inside");
    check(!world.robots()[outside].dead, "outside");
}

RE_TEST_DATA(five_robots_on_the_last_switches_open_the_last_gate_and_the_goal_wins) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 16);
    for (int i = 0; i < 4; ++i)
        world.place(kHuman, kRockets, rr::kSnailLegs, {kLast.x + kPlus[i].x, kLast.y + kPlus[i].y});
    run(world, 40);
    check(shielded_glows(world) == 4, "four glow: " + std::to_string(shielded_glows(world)));
    check(blocked(world, {37, 84}), "four are not enough");
    world.place(kHuman, kRockets, rr::kSnailLegs, {kLast.x + kPlus[4].x, kLast.y + kPlus[4].y});
    run(world, 40);
    for (int x = 36; x <= 38; ++x) check(!blocked(world, {x, 84}), "open");
    const auto gate =
        std::find_if(world.gates().begin(), world.gates().end(), [](const rr::Gate& g) { return g.at.y == 84; });
    check(gate != world.gates().end() && gate->frame == 30, "thirty pictures");
    check(blocked(world, {40, 60}), "the other gates stay");
    check(world.outcome() == rr::Outcome::kRunning, "nobody there yet");
    world.place(kHuman, kRockets, rr::kSnailLegs, {40, 87});
    run(world, 6);
    check(world.outcome() == rr::Outcome::kWon, "won");
}

RE_TEST_DATA(an_alien_on_the_middle_switch_holds_the_group_for_good) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 16);
    world.place(kAliens, rr::kAlienHead, rr::kAlienLegs, kLast);
    run(world, 40);
    check(shielded_glows(world) == 5, "all five: " + std::to_string(shielded_glows(world)));
    check(!blocked(world, {37, 84}), "open");
}

// Nobody stops them: they walk their ways, take the shield down, open both gates and are first at the super weapon.
RE_TEST_DATA(the_aliens_open_the_gates_themselves_and_reach_the_goal) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 16);
    // Far from all their ways, so that the loss of the base alone does not end it.
    world.place(kHuman, kRockets, rr::kSnailLegs, {60, 80});
    int ticks = 0, down = 0, first = 0, last = 0;
    for (; ticks < 100000 && world.outcome() == rr::Outcome::kRunning; ++ticks) {
        world.tick();
        if (!down && !world.shield()) down = ticks;
        if (!first && !blocked(world, {40, 60})) first = ticks;
        if (!last && !blocked(world, {37, 84})) last = ticks;
    }
    std::string where;
    for (const rr::Robot& r : world.robots())
        if (r.player == kAliens)
            where += " " + std::to_string(r.patrol) + " at " + std::to_string(tile_of(r).x) + " " +
                     std::to_string(tile_of(r).y);
    where += " shield " + std::to_string(down) + " gates " + std::to_string(first) + " " + std::to_string(last) +
             " after " + std::to_string(ticks);
    std::printf("     %s\n", where.c_str());
    check(down > 0 && first > 0 && last > first, where);
    check(world.outcome() == rr::Outcome::kLost, where);
}

// rr_soft.exe 0x40cbd0, 0x409d10, 0x4766a0: the map is cut at first, the camera stays short of its last rows, and the
// first group of switches that opens its gates shows them.
RE_TEST_DATA(mission_16_cuts_its_map_until_its_first_gates_open) {
    const rr::PakSet paks = paks_of(game_dir);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    rr::Mission mission(paks, 0, 16, *renderer);
    const auto held = [&mission](float x, float y) {
        rr::Camera camera = mission.camera();
        camera.x = x, camera.y = y;
        mission.look(camera);
        mission.frame({});
        return std::array<float, 2>{mission.camera().x, mission.camera().y};
    };
    check(!mission.world()->map_opened(), "cut");
    check(held(9100, 17000)[1] == 59 * 200, "short of the last rows");
    check(held(17000, 5000)[0] == 79 * 200, "not past the map in its row");
    for (const rr::Tile by : kPlus)
        mission.world()->place(kHuman, kRockets, rr::kSnailLegs, {kLast.x + by.x, kLast.y + by.y});
    for (int i = 0; i < 60; ++i) mission.frame({});
    check(mission.world()->map_opened(), "open");
    check(held(9100, 17000)[1] == 83 * 200, "the last rows between columns 22 and 55");
    check(held(3000, 17000)[1] == 59 * 200, "beside them as before");
}
