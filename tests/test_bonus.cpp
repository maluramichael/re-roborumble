// Red Star 3: the alien bonuses, the eraser, the caterpillar and what its computer does.
#include <cmath>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

int lost(const rr::World& world, size_t robot) {
    return world.robots()[robot].max_hp - world.robots()[robot].hp;
}

uint32_t lying(const rr::World& world, rr::Tile at) {
    return (world.grid().at(at) & rr::kBonusMask) >> rr::kBonusShift;
}

// The open ground of A1 where the other fighting tests stand.
constexpr rr::Tile kHere{17, 12};
// The shooter of these tests: the robots of player 1 would follow the code of the mission.
constexpr int kOther = 2;

rr::Tile east(int cells) {
    return {kHere.x + cells, kHere.y};
}

void ticks(rr::World& world, int count) {
    for (int i = 0; i < count; ++i) world.tick();
}

}  // namespace

RE_TEST_DATA(the_bonuses_of_red_star_3_lie_where_its_code_puts_them) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const rr::World world(paks, 0, 3);
    for (const rr::Tile at : {rr::Tile{7, 7}, rr::Tile{20, 6}, rr::Tile{17, 6}, rr::Tile{7, 14}})
        check(lying(world, at) == rr::kDefenseBonus, "defense at " + std::to_string(at.x));
    for (const rr::Tile at : {rr::Tile{35, 2}, rr::Tile{33, 28}, rr::Tile{27, 28}, rr::Tile{33, 22}, rr::Tile{27, 22}})
        check(lying(world, at) == rr::kWeaponBonus, "weapon at " + std::to_string(at.x));
    int all = 0;
    for (const uint32_t flags : world.grid().flags) all += (flags & rr::kBonusMask) != 0;
    check(all == 9, "nine bonuses");
    check(world.robots().empty() && world.funds(0) == 1600 && world.funds(1) == 3000, "two bases, no robots");
    check(world.offers_legs(3) && world.offers_weapon(2) && !world.offers_weapon(3), "the caterpillar is offered");
}

RE_TEST_DATA(a_robot_takes_the_bonus_of_its_cell) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    world.drop_bonus(rr::kSpeedBonus, kHere);
    world.drop_bonus(rr::kIntelligenceBonus, east(5));
    const size_t fast = world.place(0, 0, 0, kHere), slow = world.place(0, 0, 0, {kHere.x, kHere.y + 2});
    const size_t clever = world.place(0, 0, 0, east(5));
    world.tick();
    check(world.robots()[fast].has(rr::kSpeedBonus) && lying(world, kHere) == 0, "it is gone from the ground");
    check(world.robots()[clever].has(rr::kIntelligenceBonus) && lying(world, east(5)) == rr::kIntelligenceBonus,
          "the intelligence bonus stays lying and does nothing");
    check(!world.robots()[slow].has(rr::kSpeedBonus), "the other one has none");
    world.move(fast, east(3));
    world.move(slow, {kHere.x + 3, kHere.y + 2});
    world.tick();
    const float from_fast = world.robots()[fast].x, from_slow = world.robots()[slow].x;
    world.tick();
    const float quick = world.robots()[fast].x - from_fast, plain = world.robots()[slow].x - from_slow;
    check(plain > 0 && std::fabs(quick - 4 * plain) < 0.01f,
          "four times as far a tick: " + std::to_string(quick) + " and " + std::to_string(plain));
}

RE_TEST_DATA(the_defense_bonus_takes_a_fifth_of_the_damage) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    world.drop_bonus(rr::kDefenseBonus, east(2));
    world.place(kOther, 9, 8, kHere);
    const size_t target = world.place(0, 0, 0, east(2));
    for (int t = 0; t < 300 && lost(world, target) == 0; ++t) world.tick();
    check(lost(world, target) == 8, "a fifth of the 42 of a pulse, lost " + std::to_string(lost(world, target)));
}

RE_TEST_DATA(the_weapon_bonus_changes_what_a_head_fires) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const auto first_shot = [&](int weapon, bool armed) {
        rr::World world(paks, 0, 1);
        if (armed) world.drop_bonus(rr::kWeaponBonus, kHere);
        world.place(kOther, weapon, 8, kHere);
        world.place(0, 0, 0, east(3));
        world.place(0, 0, 0, {kHere.x + 3, kHere.y + 1});
        for (int t = 0; t < 300 && world.shots_fired(kOther) == 0; ++t) world.tick();
        return world;
    };
    check(first_shot(9, false).shots().size() == 1, "one pulse");
    check(first_shot(9, true).shots().size() == 17, "a fan of 17 pulses");
    check(first_shot(2, false).shots().size() == 1, "one homing missile");
    check(first_shot(2, true).shots().size() == 2, "one to each of the two enemies");

    rr::World burning = first_shot(8, true);
    check(burning.shots().size() == 2 && burning.shots()[0].beam, "two beams of the laser");
    const float x = burning.shots()[0].x, y = burning.shots()[0].y;
    // The robot under the beams.
    size_t victim = 0;
    for (size_t i = 0; i < burning.robots().size(); ++i)
        if (std::hypot(burning.robots()[i].x - x, burning.robots()[i].y - y) < 100) victim = i;
    ticks(burning, 40);
    // 10 of the laser rocket give 7, three times from each beam.
    check(lost(burning, victim) == 42 && x > kHere.x * 200.0f, "lost " + std::to_string(lost(burning, victim)));

    // And it reloads sooner: BoosteredReloadTime 90 against ReloadTime 120 for the laser.
    for (const bool armed : {false, true}) {
        rr::World world = first_shot(8, armed);
        int t = 0;
        while (world.shots_fired(kOther) == 1 && ++t < 600) world.tick();
        check(t == (armed ? 108 : 144), "the laser again after " + std::to_string(t));
    }
}

// rr_soft.exe GOG 1.08 (0x47c080, 0x47cac4), measured on the oracle with tools/oracle/scenarios/split.txt.
RE_TEST_DATA(rockets_split_with_the_weapon_bonus) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const auto turned = [](const rr::Shot& shot) {
        return std::lround(std::atan2(shot.dy, shot.dx) * 128 / 3.14159265);
    };
    for (const bool armed : {false, true}) {
        rr::World world(paks, 0, 1);
        // Along the open column of rockets_swing_as_in_the_original, towards +y; a lone force field head never fires.
        if (armed) world.drop_bonus(rr::kWeaponBonus, {12, 8});
        const size_t mine = world.place(0, 1, 0, {12, 8}, rr::kRangeBooster);
        world.place(1, rr::kForceField, 0, {12, 15});
        for (int t = 0; world.shots().empty() && t < 600; ++t) world.tick();
        ticks(world, 8);  // the tick that fired them has flown them once already
        check(world.shots().size() == 2, "two rockets for nine ticks");
        world.tick();
        if (!armed) {
            check(world.shots().size() == 2, "without the bonus they stay two");
            continue;
        }
        check(world.shots().size() == 6, "four more with the tenth, " + std::to_string(world.shots().size()));
        const std::vector<rr::Shot> then = world.shots();
        // As measured on the original: ten ticks after the launch the first two are 700 ahead and 36.955 outside the
        // lines they started on, 70 to either side of the robot.
        const rr::Robot& shooter = world.robots()[mine];
        for (size_t i = 0; i < 2; ++i) {
            const float aside = then[i].x - shooter.x - static_cast<float>(then[i].side) * 106.955f;
            check(std::fabs(aside) < 0.01f && std::fabs(then[i].y - shooter.y - 700) < 0.01f,
                  "where the original splits them, off by " + std::to_string(aside));
        }
        for (size_t i = 2; i < then.size(); ++i) {
            const rr::Shot& parent = then[(i - 2) / 2];
            check(then[i].x == parent.x && then[i].y == parent.y, "from where the first one is");
            const long off = (turned(then[i]) - turned(parent)) * (i % 2 == 0 ? 1 : -1);
            check(off >= 15 && off <= 46, "turned by " + std::to_string(off));
            check(then[i].side == 0 && then[i].split == 0 && then[i].power == parent.power, "no swing, no split");
        }
        world.tick();
        check(world.shots().size() >= 6, "no more of them");
        for (size_t i = 0; i < world.shots().size(); ++i) {
            const rr::Shot& shot = world.shots()[i];
            if (shot.side != 0) continue;
            bool straight = false;
            for (size_t k = 2; k < then.size(); ++k)
                straight |= std::hypot(shot.x - then[k].x - then[k].dx, shot.y - then[k].y - then[k].dy) < 0.01f;
            check(straight && std::fabs(std::hypot(shot.dx, shot.dy) - 70) < 0.01f, "straight on, 70 a tick");
        }
    }
}

RE_TEST_DATA(a_rocket_splits_on_the_robot_it_hits) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    world.drop_bonus(rr::kWeaponBonus, {12, 8});
    world.place(0, 1, 0, {12, 8});
    const size_t target = world.place(1, rr::kForceField, 0, {12, 10});
    for (int t = 0; world.shots().empty() && t < 600; ++t) world.tick();
    for (int t = 0; lost(world, target) == 0 && t < 9; ++t) world.tick();
    check(lost(world, target) > 0, "hit before the tenth tick");
    size_t parts = 0;
    for (const rr::Shot& shot : world.shots()) parts += shot.side == 0;
    check(parts == 2 || parts == 4, "two for each that hit, " + std::to_string(parts));
}

RE_TEST_DATA(an_eraser_hits_what_walks_or_stands_beside_it) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    {
        rr::World world(paks, 0, 1);
        world.place(kOther, 10, 8, kHere);
        const size_t target = world.place(0, 1, 0, east(2));
        ticks(world, 200);
        check(lost(world, target) == 0 && world.shots_fired(kOther) == 0, "not one that stands two cells away");
        world.move(target, {kHere.x + 2, kHere.y + 3});
        for (int t = 0; t < 100 && lost(world, target) == 0; ++t) world.tick();
        check(lost(world, target) > 0, "but once it walks");
    }
    {
        rr::World world(paks, 0, 1);
        world.place(kOther, 10, 8, kHere);
        const size_t target = world.place(0, 1, 0, east(1));
        for (int t = 0; t < 300 && lost(world, target) == 0; ++t) world.tick();
        ticks(world, 5);
        check(lost(world, target) == 57, "three projectiles of 19 each, lost " + std::to_string(lost(world, target)));
    }
}

// The places of the three ribbons of one shot of rr_soft.exe (scenarios/eraser.txt), read from its memory: from
// (3750.5, 4768.2) to (3900.7, 5788.6), 30 a step, from 143.68 down to 10. Heights are up here, down there.
RE_TEST(the_ribbons_of_the_eraser_lie_as_in_the_original) {
    rr::Shot shot{0, 27, 3750.5f, 4768.2f, 30 * 0.14563f, 30 * 0.98934f, 0, 4, 0, false, 0, 0, 10};
    shot.from_x = 3750.5f, shot.from_y = 4768.2f, shot.length = 1031.4f, shot.wide = 500, shot.narrow = 10;
    const struct {
        int side, step;
        float x, y, up;
    } places[] = {{1, 29, 3940.9f, 5609.4f, 17.32f}, {1, 28, 3951.6f, 5577.5f, 17.28f},
                  {1, 2, 3862.3f, 4802.2f, 136.82f}, {-1, 29, 3860.1f, 5621.4f, 17.32f},
                  {0, 29, 3900.5f, 5615.4f, 88.11f}, {0, 12, 3826.2f, 5110.8f, 195.98f}};
    for (const auto& p : places) {
        shot.side = p.side;
        const std::array<float, 3> at = rr::eraser_place(shot, 30.0f * p.step, 143.68f, 10).ribbon;
        check(std::fabs(at[0] - p.x) < 1 && std::fabs(at[1] - p.y) < 1 && std::fabs(at[2] - p.up) < 0.5f,
              "side " + std::to_string(p.side) + " step " + std::to_string(p.step) + ": " + std::to_string(at[0]) +
                  " " + std::to_string(at[1]) + " " + std::to_string(at[2]));
    }
}

// Three projectiles fly 30 a step, four steps a tick (hs of "eraser"), and burst where they come down.
RE_TEST_DATA(an_eraser_flies_120_a_tick_and_bursts_where_it_comes_down) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    const size_t shooter = world.place(kOther, 10, 8, kHere);
    world.salute(shooter, world.robots()[shooter].x + 1000, world.robots()[shooter].y);
    for (int t = 0; t < 300 && world.shots().empty(); ++t) world.tick();
    check(world.shots().size() == 3, "three projectiles, " + std::to_string(world.shots().size()));
    if (world.shots().size() != 3) return;
    const float before = world.shots()[0].flown;
    world.tick();
    check(std::fabs(world.shots()[0].flown - before - 120) < 0.1f,
          "a tick takes it " + std::to_string(world.shots()[0].flown - before));
    for (int t = 0; t < 30 && !world.shots().empty(); ++t) world.tick();
    check(world.spent().size() == 3, "all three end together, " + std::to_string(world.spent().size()));
    size_t bursts = 0;
    for (const rr::Blast& blast : world.blasts()) bursts += blast.ground;
    check(bursts == 3, "and burst on the ground, " + std::to_string(bursts));
}

// The eraser asks for no line of sight to a robot (0x445d70), the others stop at any wall on it.
RE_TEST_DATA(an_eraser_shoots_through_a_wall_near_its_target) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const int weapon : {10, 1}) {
        rr::World world(paks, 0, 1);
        // A cell something stands on between two free ones.
        const rr::Grid& grid = world.grid();
        rr::Tile wall{-1, -1};
        for (int y = 1; wall.x < 0 && y < grid.height - 1; ++y)
            for (int x = 3; wall.x < 0 && x < grid.width - 3; ++x) {
                bool clear = !grid.free({x, y}, rr::kTaken) && grid.free({x - 1, y}, rr::legs_mask(0)) &&
                             grid.free({x + 1, y}, rr::legs_mask(0));
                for (const rr::Robot& r : world.robots())
                    clear &= std::abs(tile_of(r).x - x) + std::abs(tile_of(r).y - y) >= 12;
                for (int p = 0; p < 2; ++p)
                    clear &= std::abs(world.base(p).at.x - x) + std::abs(world.base(p).at.y - y) >= 8;
                if (clear) wall = {x, y};
            }
        check(wall.x >= 0, "A1 has such a place");
        world.drop_bonus(rr::kWeaponBonus, {wall.x - 1, wall.y});  // it may aim at a robot that stands
        world.place(0, weapon, 0, {wall.x - 1, wall.y});
        const size_t other = world.place(kOther, 0, 0, {wall.x + 1, wall.y});
        ticks(world, 300);
        check((lost(world, other) > 0) == (weapon == 10), "weapon " + std::to_string(weapon));
    }
}

RE_TEST_DATA(an_eraser_shoots_through_a_wall_far_from_its_target) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const int weapon : {10, 1}) {
        rr::World world(paks, 0, 1);
        const_cast<rr::Grid&>(world.grid()).at(east(1)) |= rr::kTaken;
        world.drop_bonus(rr::kWeaponBonus, kHere);
        world.place(kOther, weapon, 8, kHere);
        world.place(0, 14, 0, east(4));
        ticks(world, 60);
        check((world.shots_fired(kOther) > 0) == (weapon == 10), "wall far away, weapon " + std::to_string(weapon));
    }
}

RE_TEST_DATA(the_caterpillar_walks_slowly_and_takes_more) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 3);
    const rr::Tile base = world.base(0).at;
    const size_t cat = world.place(0, 0, 3, {base.x - 3, base.y - 3}), two = world.place(0, 0, 0, {base.x - 3, base.y});
    check(world.robots()[cat].max_hp > world.robots()[two].max_hp, "190 against 100 energy");
    check(rr::legs_mask(3) == rr::legs_mask(0), "it keeps off what two legs keep off");
    check(world.rules().cost(0, 3) - world.rules().cost(0, 0) == 200 - world.rules().legs_cost[0], "and costs 200");
}

RE_TEST_DATA(mission_3_holds_the_player_to_one_kind_of_robot) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 3);
    check(world.fixed_choice().first < 0, "free at the start");
    check(world.order(0, 2, 3) && world.order(0, 2, 3), "the same again");
    check(!world.order(0, 0, 3) && !world.order(0, 2, 0), "but no other weapon or legs");
    check(world.fixed_choice() == std::pair<int, int>{2, 3}, "the first order fixed it");
    rr::World second(paks, 0, 2);
    check(second.order(0, 0, 0) && second.order(0, 1, 0), "mission 2 has no such rule");
}

RE_TEST_DATA(the_computer_of_mission_3_guards_the_defense_bonuses) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 3);
    const std::vector<rr::Tile> posts{{7, 7}, {17, 6}, {20, 6}, {7, 14}};
    int posted = 0;
    bool attacked = false;
    for (int t = 0; t < 20000 && !(posted == 4 && attacked); ++t) {
        world.tick();
        posted = 0;
        for (const rr::Robot& r : world.robots())
            for (const rr::Tile post : posts) posted += !r.dead && r.weapon == 10 && r.next < 0 && tile_of(r) == post;
        attacked |= world.base(0).energy < world.full_energy() || world.base(0).stages < 3;
    }
    check(posted == 4, "four erasers on the posts, " + std::to_string(posted));
    check(attacked, "and the others find the base of the player");
    int erasers = 0, others = 0;
    for (const rr::Robot& r : world.robots()) {
        check(r.legs == 8 && (r.weapon == 10 || r.weapon == 8 || r.weapon == 9), "two legs, eraser, laser or pulse");
        if (r.weapon == 10) {
            ++erasers;
            check(r.booster == -1 && r.has(rr::kDefenseBonus), "an eraser without booster takes its defense bonus");
        } else {
            ++others;
        }
    }
    check(erasers == 4 && others >= 3, std::to_string(erasers) + " and " + std::to_string(others));
}

// Every rocket gives one fire ball: on the robot it hits, or where its range ends, a little to the side (0x489e00). A
// laser bolt bursts on the obstacle in its way (0x489f50). The picture lifts each by these marks (ROB-6138).
RE_TEST_DATA(a_rocket_gives_one_fire_ball_and_a_bolt_bursts_on_a_wall) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const bool target : {false, true}) {
        rr::World world(paks, 0, 1);
        const size_t shooter = world.place(kOther, 1, 0, kHere);
        const size_t victim = target ? world.place(0, 0, 0, east(3)) : shooter;
        const rr::Robot r = world.robots()[shooter];
        world.salute(shooter, r.x + 600, r.y);
        int down = 0, hits = 0, plain = 0;
        for (int t = 0; t < 60; ++t) {
            world.tick();
            for (const rr::Blast& b : world.blasts()) {
                down += b.ground && b.robot == shooter;
                hits += target && b.hit && b.robot == victim;
                plain += !b.ground && !b.hit && !b.death;
            }
        }
        check(down + hits == 2 && plain == 0 && (hits > 0) == target, "two rockets: " + std::to_string(down) +
                                                                          " down, " + std::to_string(hits) + " hits, " +
                                                                          std::to_string(plain) + " others");
    }
    rr::World world(paks, 0, 1);
    const rr::Grid& grid = world.grid();
    // A bolt ignores walls in its first four ticks, so it gets a long way to fly.
    constexpr int kWay = 8;
    rr::Tile from{-1, -1};
    for (int y = 1; y < grid.height - 1 && from.x < 0; ++y)
        for (int x = kWay + 1, open = 0; x < grid.width - 1 && from.x < 0; ++x) {
            open = grid.free({x - 1, y}, rr::kTaken) ? open + 1 : 0;
            if ((grid.at({x, y}) & rr::kTaken) && open >= kWay) from = {x - kWay, y};
        }
    check(from.x >= 0, "A1 has a wall with open ground west of it");
    const size_t shooter = world.place(kOther, 8, 0, from);
    const rr::Robot r = world.robots()[shooter];
    world.salute(shooter, r.x + kWay * 200, r.y);
    int walls = 0;
    for (int t = 0; t < 60; ++t) {
        world.tick();
        for (const rr::Blast& b : world.blasts()) walls += b.robot == shooter && b.weapon == 8 && !b.hit;
    }
    check(walls > 0, "the bolt bursts on the wall");
}
