// The sixteen missions of Red Star and the main bases: what a mission gives, and a base shot through its stages.
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "game/mission.h"
#include "game/report.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

using rr::test::gather;

namespace {

// Ticks until the base has other stages than now; false if that takes too long.
bool blows(rr::World& world, int player) {
    const int stages = world.base(player).stages;
    for (int t = 0; t < 5000 && world.base(player).stages == stages; ++t) world.tick();
    return world.base(player).stages < stages;
}

size_t alive(const rr::World& world, const std::vector<size_t>& robots) {
    return std::count_if(robots.begin(), robots.end(), [&](size_t i) { return !world.robots()[i].dead; });
}

}  // namespace

RE_TEST_DATA(red_star_loads_all_missions_and_runs_them) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto renderer = rr::make_soft_renderer(nullptr);
    for (int level = 1; level <= 16; ++level) {
        const std::string name = "mission " + std::to_string(level);
        try {
            rr::Mission mission(paks, 0, level, *renderer);
            rr::World& world = *mission.world();
            // An own robot next to the first enemy, so that the parts without rules take part in a fight.
            for (size_t i = 0; i < world.robots().size(); ++i)
                if (world.robots()[i].player != 0) {
                    const rr::Robot enemy = world.robots()[i];
                    gather(world, 0, 0, {static_cast<int>(enemy.x) / 200, static_cast<int>(enemy.y) / 200}, 3);
                    break;
                }
            for (int frame = 0; frame < 900; ++frame) mission.frame({});
            bool drawn = renderer->begin_frame(640, 480, 0xFF000000u);
            if (drawn) {
                mission.draw();
                rr::Image image;
                renderer->end_frame(&image);
            }
            check(drawn && world.ticks() == 900 * 5 / 8, name + " runs");
        } catch (const std::exception& error) {
            check(false, name + ": " + error.what());
        }
    }
}

// The values of docs/spielwissen.md, as rr_soft.exe sets them: the funds of the four players and the parts offered.
RE_TEST_DATA(red_star_gives_the_funds_and_parts_of_the_original) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const int funds[16][4] = {{1600, 1600},
                              {1500, 2300},
                              {1600, 3000},
                              {1600, 1600},
                              {2400, 3000},
                              {550, 3000},
                              {1600, 1600, 2000},
                              {1600, 1600},
                              {5000, 1600},
                              {2400, 5000, 1600, 1600},
                              {2400, 1600, 1600, 1600},
                              {5000, 2000, 2000, 2000},
                              {3900, 5000, 3000, 3000},
                              {3000, 15000, 3000, 3000},
                              {3500, 15000, 3000, 3000},
                              {5000, 5000}};
    // Heads and legs by their number: the mission that offers one first. Mission 9 leaves out the 4-Tires (legs 4).
    const int heads[8] = {1, 1, 2, 4, 8, 5, 10, 13}, legs[8] = {1, 5, 13, 3, 7, 10, 14, 13};
    for (int level = 1; level <= 16; ++level) {
        const rr::World world(paks, 0, level);
        bool same = true;
        for (int p = 0; p < 4; ++p) same &= world.funds(p) == funds[level - 1][p];
        for (int part = 0; part < rr::kParts; ++part) {
            same &= world.offers_weapon(part) == (part < 8 && level >= heads[part]);
            same &= world.offers_legs(part) == (part < 8 && level >= legs[part] && !(level == 9 && part == 4));
        }
        check(same, "funds and parts of mission " + std::to_string(level));
        check(
            world.base(0).stages == (level == 6 ? 1 : 3) && world.base(1).stages == (level == 5 || level == 6 ? 1 : 3),
            "stages of the bases of mission " + std::to_string(level));
        if (level == 16) check(world.base(0).standing && !world.base(1).standing, "mission 16: no computer base");
    }
}

// Red Star 2: rocket robots are ordered onto the computer's base and shoot it through its three stages. Each stage
// that blows up takes the robots about it that are not the base's own.
RE_TEST_DATA(a_base_is_shot_through_its_stages) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 2);
    const rr::Tile base = world.base(1).at, own = world.base(0).at;
    check(world.base(1).standing && world.base(1).energy == 1200 && world.full_energy() == 1200, "a full base");

    const size_t guard = gather(world, 1, 0, base, 1).at(0);  // the computer's own robot
    const size_t far = gather(world, 0, 0, own, 1).at(0);     // one of the player, 34 cells away
    for (int stage = 3; stage >= 1; --stage) {
        const std::vector<size_t> squad = gather(world, 0, 1, base, 12);
        check(squad.size() == 12, "twelve robots about the base");
        for (const size_t i : squad)
            check(world.move(i, {base.x + 1, base.y}) && world.robots()[i].siege == 1,
                  "a move order beside the base attacks it");
        int before = world.base(1).energy;
        for (int t = 0; t < 2000 && world.base(1).energy == before; ++t) world.tick();
        const int taken = before - world.base(1).energy;
        check(taken > 0 && taken % 17 == 0, "a rocket takes 70 percent of its 25");
        check(blows(world, 1) && world.base(1).stages == stage - 1, "stage " + std::to_string(stage) + " blows up");
        for (int t = 0; t < 250; ++t) world.tick();
        check(alive(world, squad) == 0, "the wave takes the attackers");
        check(!world.robots()[guard].dead && !world.robots()[far].dead, "it spares the owner and what is far away");
        if (stage > 1)
            check(world.base(1).standing && world.base(1).energy > 0 && world.outcome() == rr::Outcome::kRunning,
                  "the base stands");
    }
    check(!world.base(1).standing, "the third stage takes the base");
    check(world.grid().free(base, rr::kStatic), "its cells are free");
    check(world.outcome() == rr::Outcome::kRunning, "its robots are left");
    for (int round = 0; round < 40 && world.outcome() == rr::Outcome::kRunning; ++round)
        for (size_t enemy = 0; enemy < world.robots().size(); ++enemy) {
            const rr::Robot r = world.robots()[enemy];
            if (r.dead || r.player != 1) continue;
            for (const size_t i : gather(world, 0, 1, {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200}, 6))
                world.attack(i, enemy);
            for (int t = 0; t < 250; ++t) world.tick();
        }
    check(world.outcome() == rr::Outcome::kWon, "the last of them ends the mission");
    check(rr::make_report(world, {}, 2, 100).energy == 3, "the report has the stage of the own base");
}

// Every hit on a base bursts where the shot lands (rr_soft.exe 0x41e34d), at the height of the shot; laying a mine on
// it does not.
RE_TEST_DATA(a_hit_on_a_base_bursts) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    using rr::kMines;
    for (const int weapon : {0, 1, 8, kMines}) {
        rr::World world(paks, 0, 2);
        const rr::Tile base = world.base(1).at;
        const std::vector<size_t> squad = gather(world, 0, weapon, base, 4);
        for (const size_t i : squad) world.move(i, {base.x + 1, base.y});
        int bursts = 0, hits = 0;
        for (int t = 0; t < 2000 && hits == 0 && world.base(1).mine == 0; ++t) {
            world.tick();
            hits += world.base(1).hit == world.ticks();
            for (const rr::Blast& b : world.blasts()) {
                if (!b.base) continue;
                ++bursts;
                const float x = b.x - (base.x * 200 + 100), y = b.y - (base.y * 200 + 100);
                check(x * x + y * y < 220 * 220, "the burst is on the base");
                // A rocket or bolt carries its shooter for the height; the chain gun hits the ground.
                check((b.robot != rr::Blast::kNobody) == (weapon != 0),
                      "who it is of, weapon " + std::to_string(weapon));
            }
        }
        if (weapon == kMines)
            check(world.base(1).mine > 0 && bursts == 0, "a mine is laid without a burst");
        else
            check(hits == 1 && bursts > 0, "the hit bursts, weapon " + std::to_string(weapon));
    }
}

// The other way round: the computer's chain guns on the own base, which has one stage in mission 6.
RE_TEST_DATA(the_own_base_is_lost) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::World world(paks, 0, 6);
    const std::vector<size_t> enemies = gather(world, 1, 0, world.base(0).at, 16);
    for (const size_t i : enemies) world.move(i, world.base(0).at);
    const size_t last = gather(world, 0, 0, {world.base(1).at.x, world.base(1).at.y + 3}, 1).at(0);
    int before = world.base(0).energy;
    for (int t = 0; t < 2000 && world.base(0).energy == before; ++t) world.tick();
    check((before - world.base(0).energy) % 2 == 0 && before > world.base(0).energy,
          "a chain gun takes 70 percent of its 4, rounded down");
    for (int t = 0; t < 60000 && world.base(0).standing; ++t) world.tick();
    check(!world.base(0).standing && !world.robots()[last].dead && world.outcome() == rr::Outcome::kRunning,
          "a robot is left, so it goes on");
    const rr::Robot r = world.robots()[last];
    for (const size_t i : gather(world, 1, 1, {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200}, 12))
        world.attack(i, last);
    for (int t = 0; t < 4000 && world.outcome() == rr::Outcome::kRunning; ++t) world.tick();
    check(world.robots()[last].dead && world.outcome() == rr::Outcome::kLost, "the mission is lost");
    check(rr::make_report(world, {}, 6, 100).energy == 0, "the report has no stage left");
    check(!world.order(0, 0, 0), "and nothing is built any more");
}

// can_see_ground_skip: on its way to a base no head looks at the last 8 quarters of a cell. No mission has something in
// that place, so the test puts a wall there: one beside the base does not stop a head, one two cells from it does.
RE_TEST_DATA(every_head_shoots_at_a_base_past_a_wall_beside_it) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    // The other heads reach no further than what they leave out.
    for (const int weapon : {0, 1, 2, 4, 8, 9, 10})
        for (const int wall : {0, 1, 2}) {
            rr::World world(paks, 0, 2);
            const rr::Tile base = world.base(1).at;  // open ground, four cells to each side
            const auto cell = [&](int away) { return rr::Tile{base.x + away, base.y - away}; };
            const int away = weapon == 4 ? 2 : 3;  // the oiler reaches less than four cells
            if (wall == away) continue;
            // World hands its map out to be read only, but this one is not const.
            if (wall > 0) const_cast<rr::Grid&>(world.grid()).at(cell(wall)) |= rr::kTaken;
            const size_t robot = world.place(0, weapon, 0, cell(away));
            world.move(robot, base);
            int stood = 0;  // the first shot, if it falls before a step
            const auto here = [&] {
                const rr::Robot& r = world.robots()[robot];
                return static_cast<int>(r.x) / 200 == cell(away).x && static_cast<int>(r.y) / 200 == cell(away).y;
            };
            while (stood < 100 && world.shots_fired(0) == 0 && here()) world.tick(), ++stood;
            check((world.shots_fired(0) > 0 && here()) == (wall < 2),
                  "weapon " + std::to_string(weapon) + ", wall " + std::to_string(wall) + " cells from the base");
        }
}

// The status lines of the view (rr_soft.exe 0x41e23c, 0x4400a4, 0x492160), in mission 8, whose computer has no robots.
RE_TEST_DATA(the_view_tells_what_happens_to_the_own_side) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto renderer = rr::make_soft_renderer(nullptr);
    const std::string attacked = "Basis wird angegriffen!", overloaded =
                                                                "Basis ist \xFC"
                                                                "berlastet!";
    const std::string gone = "Basis zerst\xF6rt", robot_gone = "Robo zerst\xF6rt";
    const std::string speed = "Alien-Geschwindigkeitsbooster genommen", wits = "Alien Intelligenzbooster genommen";
    std::vector<std::string> sounds;
    rr::Mission mission(paks, 0, 8, *renderer);
    rr::World& world = *mission.world();
    const auto frame = [&] {
        mission.frame({});
        for (rr::Cue& sound : mission.take_sounds()) sounds.push_back(std::move(sound.name));
    };
    const auto lines = [&](const std::string& text) {
        return std::count(mission.messages().begin(), mission.messages().end(), text);
    };
    const auto heard = [&](const char* name) { return std::count(sounds.begin(), sounds.end(), name); };
    frame();

    // A bonus is told once, the one of intelligence again at every tick: it stays where it lies.
    const rr::Tile base = world.base(0).at;
    const size_t own = gather(world, 0, 0, base, 1).at(0);
    const rr::Tile on{static_cast<int>(world.robots()[own].x) / 200, static_cast<int>(world.robots()[own].y) / 200};
    world.drop_bonus(rr::kSpeedBonus, on);
    for (int i = 0; i < 8; ++i) frame();
    check(lines(speed) == 1 && heard("wav/boostspd.wav") == 1, "the speed bonus is told with its sound");
    check(heard("wav/window.wav") == 0, "without the sound of a message");
    world.drop_bonus(rr::kIntelligenceBonus, on);
    for (int i = 0; i < 16; ++i) frame();
    check(lines(wits) == 5, "the intelligence bonus fills the lines");
    world.drop_bonus(0, on);
    for (int i = 0; i < 600; ++i) frame();
    check(mission.messages().empty(), "and they go");

    // Enemies shoot at the base. Before tick 1800 (bua_timeout) that says nothing.
    const std::vector<size_t> enemies = gather(world, 1, 1, base, 6);
    for (const size_t enemy : enemies) world.move(enemy, base);
    const int energy = world.base(0).energy;
    while (world.ticks() < 1700) frame();
    check(world.base(0).energy < energy || world.base(0).stages < 3, "the base is hit");
    check(lines(attacked) == 0 && heard("wav/alarm2.wav") == 0, "too early for a warning");
    check(heard("wav/window.wav") > 0, "what else happens is told");

    bool warned = false, told_overload = false, lost_robot = false;
    for (int i = 0; i < 40000 && world.base(0).standing; ++i) {
        frame();
        warned |= lines(attacked) > 0;
        told_overload |= lines(overloaded) > 0;
    }
    for (int i = 0; i < 100; ++i) frame();
    check(!world.base(0).standing && warned, "the base under attack is told");
    check(told_overload, "a lost stage is told");
    check(lines(gone) == 1, "the lost base is told once");
    check(heard("wav/alarm2.wav") >= 2 && heard("wav/alarm2.wav") % 2 == 0, "every warning sounds the alarm twice");

    // Own robots that are destroyed are told, enemy ones are not.
    for (int i = 0; i < 600; ++i) frame();
    const size_t victim = gather(world, 0, 0, base, 1).at(0);
    // Fresh ones: the waves of the falling base have taken the others.
    for (const size_t enemy : gather(world, 1, 0, base, 6)) world.attack(enemy, victim);
    for (int i = 0; i < 20000 && !world.robots()[victim].dead; ++i) {
        frame();
        lost_robot |= lines(robot_gone) > 0;
    }
    for (int i = 0; i < 2; ++i) frame();
    check(world.robots()[victim].dead && (lost_robot || lines(robot_gone) > 0), "a destroyed robot of the own is told");

    rr::Mission calm(paks, 0, 8, *renderer);
    const rr::Tile home = calm.world()->base(0).at;
    const size_t killed = gather(*calm.world(), 1, 0, home, 1).at(0);
    const std::vector<size_t> hunters = gather(*calm.world(), 0, 1, home, 6);
    for (const size_t hunter : hunters) calm.world()->attack(hunter, killed);
    for (int i = 0; i < 20000 && !calm.world()->robots()[killed].dead; ++i) calm.frame({});
    for (int i = 0; i < 2; ++i) calm.frame({});
    check(calm.world()->robots()[killed].dead && alive(*calm.world(), hunters) == hunters.size(),
          "an enemy is destroyed");
    check(calm.messages().empty(), "and not told");

    // The ticks since the last warning go on from mission to mission, so a later one warns at once.
    int since = 5000;
    rr::Mission later(paks, 0, 8, *renderer, {}, &since);
    for (const size_t enemy : gather(*later.world(), 1, 1, later.world()->base(0).at, 6))
        later.world()->move(enemy, later.world()->base(0).at);
    bool early = false;
    while (later.world()->ticks() < 1000 && !early) {
        later.frame({});
        early = std::count(later.messages().begin(), later.messages().end(), attacked) > 0;
    }
    check(early && since < 10, "warned in the first minute");
}
