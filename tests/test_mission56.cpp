// What Red Star 5 and 6 bring: fans, acid and water, the magnetic head, the buzzer and the code of both missions.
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
constexpr int kMagneton = 5, kBuzzer = 11, kFourLegs = 1, kAmphibian = 5;
// Where mission A5 has its switch.
constexpr rr::Tile kSwitch{22, 33};

int lost(const rr::World& world, size_t robot) {
    return world.robots()[robot].max_hp - world.robots()[robot].hp;
}

void ticks(rr::World& world, int count) {
    for (int i = 0; i < count; ++i) world.tick();
}

rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

}  // namespace

RE_TEST_DATA(the_setup_of_red_star_5_puts_six_buzzers_and_four_fans) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    check(world.fans().size() == 4 && world.wind() == 0, "four fans at rest");
    check(world.robots().size() == 6, "six robots");
    std::vector<float> at;
    for (const rr::Robot& r : world.robots()) at.push_back(r.x + 100000 * r.y);
    ticks(world, 600);
    for (size_t i = 0; i < world.robots().size(); ++i) {
        const rr::Robot& r = world.robots()[i];
        check(r.player == kComputer && r.weapon == kBuzzer && r.legs == 11 && r.has(rr::kWeaponBonus),
              "a buzzer on spider legs with the weapon bonus");
        check(r.x + 100000 * r.y == at[i], "it stands where it was put");
    }
}

RE_TEST_DATA(the_fans_blow_while_a_robot_stands_on_the_switch) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    // One in the north and one in the south of the fan at (13,29).
    const size_t north = world.place(kHuman, 0, 0, {14, 28}), south = world.place(kHuman, 0, 0, {13, 35});
    const float up = world.robots()[north].y, down = world.robots()[south].y;
    ticks(world, 10);
    check(world.wind() == 0 && world.robots()[north].y == up && world.robots()[south].y == down, "calm");

    const size_t keeper = world.place(kHuman, 0, 0, kSwitch);
    ticks(world, 20);
    check(world.wind() == 20 && world.fan_frame() == 20, "one step a tick: " + std::to_string(world.wind()));
    check(world.robots()[north].y < up - 20, "pushed north");
    check(world.robots()[south].y > down + 5, "and south of the fan to the south");
    // The fan at (22,27) pushes the keeper itself off the switch, and the wind dies down.
    ticks(world, 150);
    check(tile_of(world.robots()[keeper]).y > kSwitch.y, "the keeper has been blown off the switch");
    check(world.wind() == 0, "calm again");
}

// The cells as the running original has them in mission A5.
RE_TEST_DATA(obstacles_take_the_cells_their_drawn_parts_cover) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const rr::World world(paks, 0, 5);
    const auto taken = [&world](int x, int y) { return !world.grid().free({x, y}, rr::kTaken); };
    check(!taken(4, 28) && !taken(7, 28) && !taken(21, 26), "the ends of the air ducts take no cell");
    check(taken(21, 28) && taken(24, 28) && !taken(20, 28), "the pipes beside a fan take the cells of their picture");
    check((world.grid().at({22, 27}) & 0x8000000) != 0 && (world.grid().at({23, 29}) & 0x8000000) != 0 &&
              (world.grid().at({21, 28}) & 0x8000000) == 0,
          "the body of a fan is high");
}

// The cells as the running original has them at mission start, Red Star 1 to 16: hashes of the values read from its
// memory (0x89df8c). The first is over every cell inside the border: tall, corner piece, water, acid, pit, static and
// too high for the jet pack. The second is over every cell with the taken bit, where no robot stands otherwise.
RE_TEST_DATA(obstacle_cells_equal_those_of_the_original) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    constexpr uint32_t kObstacle = rr::kTall | rr::kCornerPiece | rr::kStatic | rr::kTooHigh;
    const uint32_t kGround = kObstacle | rr::kWater | 0x1030000 | rr::kAcid | rr::kPit;
    const std::pair<uint32_t, uint32_t> originals[] = {
        {0xa6bd80ffu, 0x792c92d0u}, {0x510abc3fu, 0xceba35e6u}, {0x1cf27f3fu, 0x01419ad5u}, {0x5934f39fu, 0},
        {0x2c9be485u, 0x95d32b27u}, {0xa1e5dd7fu, 0xb25ec7e8u}, {0x0ef58625u, 0},           {0xb12dd3dfu, 0x64cfda43u},
        {0x3a22421fu, 0x166b995du}, {0x0cc3371fu, 0},           {0xe32c77bfu, 0x5d8acacfu}, {0xb967d4dfu, 0},
        {0x39a07effu, 0xe5418c95u}, {0x44f0157fu, 0},           {0xfb90d1dfu, 0},           {0x8ed16fffu, 0}};
    for (int level = 1; level <= 16; ++level) {
        const rr::World world(paks, 0, level);
        const rr::Grid& grid = world.grid();
        uint32_t inside = 2166136261u, whole = 2166136261u;
        for (int y = 0; y < grid.height; ++y)
            for (int x = 0; x < grid.width; ++x) {
                const uint32_t flags = grid.at({x, y});
                whole = (whole ^ (flags & (kObstacle | rr::kTaken))) * 16777619u;
                if (x > 0 && y > 0 && x < grid.width - 1 && y < grid.height - 1)
                    inside = (inside ^ (flags & kGround)) * 16777619u;
            }
        const auto [ground, taken] = originals[level - 1];
        check(inside == ground, "the ground of mission A" + std::to_string(level));
        check(!taken || whole == taken, "what is taken in mission A" + std::to_string(level));
    }
    // A lamp of A7 has the mask of its still picture, a pipe bend (rr_soft.exe 0x4a6900).
    check((rr::World(paks, 0, 7).grid().at({10, 4}) & rr::kCornerPiece) != 0, "the bend under a lamp");
    // Under the ice of A14 the cells count as lowered: a pit, and the water beside it is the deepest.
    const rr::World a14(paks, 0, 14);
    check((a14.grid().at({15, 25}) & (rr::kPit | rr::kWater)) == rr::kPit, "a pit under flat ice");
    check((a14.grid().at({13, 25}) & 0x1000000) != 0, "deep water at the edge of the ice");
    check((a14.grid().at({25, 25}) & (rr::kPit | rr::kWater)) == rr::kPit, "no water where the map lowers nothing");
    // The fans of A3 are turned otherwise than those of A5: only the body in the drawn model is high.
    const rr::World a3(paks, 0, 3);
    for (const rr::Tile open :
         {rr::Tile{20, 20}, rr::Tile{21, 18}, rr::Tile{32, 6}, rr::Tile{34, 15}, rr::Tile{35, 19}})
        check(a3.grid().free(open, rr::kTall | rr::kTooHigh), "low beside a fan");
    constexpr uint32_t kBody = rr::kTaken | rr::kTall | rr::kStatic | rr::kTooHigh;
    check((a3.grid().at({20, 18}) & kBody) == kBody, "the body of a fan is high and tall");
    check((a3.grid().at({25, 2}) & (rr::kTall | rr::kTooHigh)) == rr::kTooHigh, "what hangs above 400 is no wall");
}

RE_TEST_DATA(deep_acid_hurts_and_flat_acid_does_not) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    const rr::Tile deep{17, 34}, flat{21, 33};
    check(!world.grid().free(deep, rr::kAcid) && world.grid().free(flat, rr::kAcid), "only the deep one bars the way");
    check(world.depth(17 * 200.0f + 100, 34 * 200.0f + 100) > 15 && world.depth(21 * 200.0f, 33 * 200.0f) == 0,
          "and only it lies low");
    const size_t in = world.place(kOther, 0, 0, deep), on = world.place(kOther, 0, 0, flat);
    ticks(world, 10);
    // acid_damage 10 of adjust.ini, 7 energy a tick.
    check(lost(world, in) == 70, "ten ticks in the acid: " + std::to_string(lost(world, in)));
    check(lost(world, on) == 0, "none on the flat");
}

// rr_soft.exe 0x44daa0
RE_TEST_DATA(propeller_and_antigrav_stay_above_acid_and_water) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    std::vector<size_t> flyers;
    for (const int legs : {rr::kPropellerLegs, rr::kAntigravLegs})
        for (const rr::Tile pool : {rr::Tile{17, 34}, rr::Tile{3, 15}})
            flyers.push_back(world.place(kOther, 0, legs, {pool.x, pool.y}));
    ticks(world, 10);
    for (const size_t i : flyers) check(lost(world, i) == 0, "unharmed over the pool");
}

RE_TEST_DATA(legs_wade_as_deep_as_their_max_water_level) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    const rr::Tile two{2, 15}, four{3, 15};
    check(!world.grid().free(two, 0x10000) && world.grid().free(two, 0x20000), "water two deep");
    check(!world.grid().free(four, 0x1000000), "and four deep");
    const size_t walker = world.place(kOther, 0, 0, two), wader = world.place(kOther, 0, kFourLegs, two);
    const size_t drowned = world.place(kOther, 0, kFourLegs, four);
    ticks(world, 10);
    check(lost(world, walker) == 70, "two legs wade one step: " + std::to_string(lost(world, walker)));
    check(lost(world, wader) == 0, "four legs wade three");
    check(lost(world, drowned) == 70, "but not four");
}

RE_TEST_DATA(a_magnet_throws_what_it_hits) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const bool armed : {false, true}) {
        rr::World world(paks, 0, 1);
        const rr::Grid& grid = world.grid();
        // Open ground with something in the way two cells to the east of the victim.
        rr::Tile at{-1, -1};
        for (int y = 2; at.x < 0 && y < grid.height - 2; ++y)
            for (int x = 3; at.x < 0 && x < grid.width - 5; ++x) {
                bool fits = !grid.free({x + 3, y}, rr::kTaken);
                for (int i = 0; i < 3; ++i) fits &= grid.free({x + i, y}, rr::legs_mask(0));
                for (const rr::Robot& r : world.robots())
                    fits &= std::abs(tile_of(r).x - x) + std::abs(tile_of(r).y - y) >= 12;
                for (int p = 0; p < 2; ++p)
                    fits &= std::abs(world.base(p).at.x - x) + std::abs(world.base(p).at.y - y) >= 8;
                if (fits) at = {x, y};
            }
        check(at.x >= 0, "A1 has such a place");
        if (armed) world.drop_bonus(rr::kWeaponBonus, at);
        world.place(kHuman, kMagneton, 0, at);
        const size_t victim = world.place(kOther, 0, 3, {at.x + 1, at.y});
        const float before = world.robots()[victim].x;
        for (int t = 0; t < 100 && lost(world, victim) == 0; ++t) world.tick();
        // magneton_damage 120: 84 energy. A victim on flat ground stands still until then.
        check(lost(world, victim) == 84, "hit: " + std::to_string(lost(world, victim)));
        ticks(world, 60);
        check(world.robots()[victim].x > before + 100, "thrown away from the magnet");
        if (armed)
            check(world.robots()[victim].dead, "with the weapon bonus the crash destroys it");
        else
            check(lost(world, victim) == 84 + 35, "the crash takes 35 more: " + std::to_string(lost(world, victim)));
    }
}

// The heights of rr_soft.exe 1.08 on the oracle (scenarios/magneton.txt): the robot's own tick puts it back on its
// stance before every step of the throw, which adds the climb to that, so it sinks in a line and hops three times.
RE_TEST_DATA(a_thrown_robot_hops_and_spins_as_in_the_original) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 1);
    const rr::Grid& grid = world.grid();
    rr::Tile at{-1, -1};  // nine flat and free cells in a row, far from everyone
    for (int y = 2; at.x < 0 && y < grid.height - 2; ++y)
        for (int x = 3; at.x < 0 && x < grid.width - 10; ++x) {
            bool fits = true;
            for (int i = 0; i < 9; ++i)
                fits &= grid.free({x + i, y}, rr::legs_mask(0)) &&
                        world.depth((x + i) * 200 + 100.0f, y * 200 + 100.0f) == 0;
            for (const rr::Robot& r : world.robots()) fits &= std::abs(tile_of(r).y - y) >= 12;
            for (int p = 0; p < 2; ++p) fits &= std::abs(world.base(p).at.y - y) >= 8;
            if (fits) at = {x, y};
        }
    check(at.x >= 0, "A1 has such a place");
    world.place(kHuman, kMagneton, 0, at);
    const size_t victim = world.place(kOther, 0, 3, {at.x + 1, at.y});
    const rr::Robot& r = world.robots()[victim];
    int heading = r.heading;
    for (int t = 0; t < 100 && lost(world, victim) == 0; ++t) heading = r.heading, world.tick();
    // z of the original, down positive: its stance is -10.
    const auto height = [&] { return -10 - r.lift; };
    const auto near = [](float a, float b) { return std::abs(a - b) < 0.002f; };
    std::vector<float> z{height()};
    std::vector<int> turned{(r.heading - heading) & 255};
    while (z.size() < 52) {
        heading = r.heading;
        world.tick();
        z.push_back(height());
        turned.push_back((r.heading - heading) & 255);
    }
    check(near(z[0], -30) && near(z[1], -29) && near(z[30], 0) && near(z[31], 0), "20 up, then down to the ground");
    check(near(z[32], -16.7f) && near(z[48], -0.7f) && near(z[49], 0) && near(z[50], -16.21f), "the hops after it");
    check(turned[0] == 30 && turned[1] == 29 && turned[29] == 1 && turned[30] == 0, "spins, slower each tick");
    // 13 a tick, 0.1 less each: it lies still after 130 ticks, 851.5 further.
    const float started = at.x * 200 + 300.0f;
    ticks(world, 90);
    check(std::abs(r.x - started - 851.5f) < 2, "flown: " + std::to_string(r.x - started));
    check(r.lift == 0 && lost(world, victim) == 84, "down again, hit once");
}

RE_TEST_DATA(a_buzzer_discharges_over_several_ticks_and_through_water) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 5);
    const rr::Tile dry{1, 28}, wet{1, 27}, far{9, 27};
    check(world.grid().free(dry, rr::kWater) && !world.grid().free(wet, rr::kWater) &&
              !world.grid().free(far, rr::kWater),
          "a shore and a lake");
    const size_t target = world.place(kOther, 0, kAmphibian, wet);
    const size_t bystander = world.place(kHuman, 0, kAmphibian, far);
    world.place(kHuman, kBuzzer, 0, dry);
    for (int t = 0; t < 60 && lost(world, target) == 0; ++t) world.tick();
    ticks(world, 20);  // shoot_timeout 20: 21 ticks of it
    // buzzer_damage 4 (3 energy) and buzzer_water_damage 15 (10 energy) a tick.
    check(lost(world, target) == 21 * (3 + 10), "the target: " + std::to_string(lost(world, target)));
    check(lost(world, bystander) == 21 * 10,
          "whoever stands in the same water: " + std::to_string(lost(world, bystander)));
}

RE_TEST_DATA(the_weapon_bonus_lengthens_the_buzzer) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const bool armed : {false, true}) {
        rr::World world(paks, 0, 1);
        if (armed) world.drop_bonus(rr::kWeaponBonus, {17, 12});
        world.place(kHuman, kBuzzer, 0, {17, 12});
        const size_t target = world.place(kOther, 0, 0, {23, 12});  // 1200 away, the buzzer reaches 399
        ticks(world, 100);
        check((lost(world, target) > 0) == armed, armed ? "2000 with the bonus" : "out of reach without");
    }
}

RE_TEST_DATA(the_computer_of_mission_6_waits_and_then_goes_for_the_base) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::World world(paks, 0, 6);
    const auto lying = [&](rr::Tile at) { return (world.grid().at(at) & rr::kBonusMask) >> rr::kBonusShift; };
    check(lying({9, 3}) == rr::kDefenseBonus && lying({42, 30}) == rr::kWeaponBonus, "its two bonuses");
    check(world.base(kHuman).stages == 1 && world.base(kComputer).stages == 1, "one stage each");
    check(world.robots().size() == 10, "ten robots around it");
    const auto places = [&] {
        std::vector<float> out;
        for (const rr::Robot& r : world.robots()) out.push_back(r.x + 100000 * r.y);
        return out;
    };
    const std::vector<float> start = places();
    const int full = world.base(kHuman).energy;
    ticks(world, 240);
    check(places() == start && world.base(kHuman).energy == full, "80 thinks, nothing happens");
    ticks(world, 600);
    check(places() != start && world.base(kHuman).energy < full, "then they go for the base");
}
