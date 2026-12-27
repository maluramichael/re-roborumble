// What Red Star 13 and 14 bring: the rail cars and their switches, the nuke, the disturber, the snail and the
// propeller, and the computers of the two missions.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/mission.h"
#include "game/world.h"
#include "gfx/png.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kHuman = 0, kComputer = 1;
constexpr int kChainGun = 0, kPulse = 9, kEraser = 10, kLegs2B = 0, kKangaroo = 2, kLegs2A = 8, kSpider = 11;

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

RE_TEST_DATA(red_star_13_starts_with_erasers_on_the_switches_of_four_rail_cars) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 13);
    check(world.funds(kHuman) == 3900 && world.funds(kComputer) == 5000, "funds");
    check(world.offers_weapon(rr::kNukeHead) && world.offers_legs(kKangaroo) && world.offers_legs(rr::kSnailLegs),
          "nuke, kangaroo and snail");
    check(!world.offers_legs(rr::kPropellerLegs), "no propeller yet");
    check(world.robots().size() == 4, "four robots");
    for (const rr::Robot& r : world.robots())
        check(r.player == kComputer && r.weapon == kEraser && r.legs == kSpider && r.booster == rr::kRangeBooster,
              "erasers on spiders");
    check(world.cars().size() == 4, std::to_string(world.cars().size()) + " cars");
    // The first think finds all four switches held: the cars run at their full speed.
    run(world, 3);
    check(std::fabs(world.car_speed() - 0.12f) < 1e-4f, std::to_string(world.car_speed()));
    for (const rr::Robot& r : world.robots())
        check(r.has(rr::kWeaponBonus) && r.has(rr::kDefenseBonus), "with both bonuses");
    int glows = 0;
    for (const rr::Glow& g : world.glows()) glows += g.phase > 0;
    check(glows == 4, "the switches glow");
    // A switch that is left slows them down.
    check(world.move(0, {world.robots()[0].x > 4000 ? 31 : 21, 21}), "off its switch");
    float slowest = 1;
    for (int i = 0; i < 120; ++i) {
        world.tick();
        slowest = std::min(slowest, world.car_speed());
    }
    check(std::fabs(slowest - 0.09f) < 1e-4f, std::to_string(slowest));
}

// The cars go round a rectangle of the middle of the map and run over whoever stands on the track.
RE_TEST_DATA(the_rail_cars_of_red_star_13_circle_and_run_over_robots) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 13);
    std::vector<std::pair<float, float>> from;
    for (const rr::Car& c : world.cars()) from.push_back({c.x, c.y});
    float left = 1e9f, right = 0, top = 1e9f, bottom = 0;
    int back = 0;
    for (int i = 0; i < 2000; ++i) {
        world.tick();
        const rr::Car& c = world.cars().front();
        left = std::min(left, c.x), right = std::max(right, c.x);
        top = std::min(top, c.y), bottom = std::max(bottom, c.y);
        back += i > 100 && std::hypot(c.x - from[0].first, c.y - from[0].second) < 100;
    }
    check(back > 0, "round and back");
    check(left < 4000 && right > 6500 && top < 2500 && bottom > 5000,
          "the whole circle: " + std::to_string(left) + " " + std::to_string(right) + " " + std::to_string(top) + " " +
              std::to_string(bottom));
    const size_t victim = world.place(kHuman, kChainGun, kLegs2B, {22, 10});
    run(world, 400);
    check(world.robots()[victim].dead, "run over");
}

// Nukes on both sides, which fire at nothing further than 400, so that only the one at the base goes off. The computer
// of mission 13 leaves them where they stand.
RE_TEST_DATA(a_nuke_goes_off_after_its_fuse_and_takes_what_is_near) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 13);
    const rr::Tile base = world.base(1).at;
    const auto nuke = [&](int player, int dx, int dy) {
        return world.place(player, rr::kNukeHead, kLegs2B, {base.x + dx, base.y + dy});
    };
    const size_t bomb = nuke(kHuman, -1, -1), friendly = nuke(kHuman, -2, -1);
    const size_t near = nuke(kComputer, -1, -4), far = nuke(kComputer, -10, 0);
    const int energy = world.base(1).energy;
    check(world.move(bomb, base), "at the base");
    int lit = -1, gone = -1;
    for (int i = 0; i < 600 && gone < 0; ++i) {
        world.tick();
        if (lit < 0 && world.robots()[bomb].fuse > 0) lit = i;
        if (world.robots()[bomb].dead) gone = i;
    }
    check(lit >= 0 && gone - lit == 90, std::to_string(lit) + " to " + std::to_string(gone));
    check(world.robots()[near].dead && !world.robots()[far].dead, "within 1000");
    check(!world.robots()[friendly].dead, "its own are spared");
    // 0x49c858 passes no attacker: what a nuke destroys counts for nobody's kills.
    check(world.robots()[bomb].kills == 0, "no kill for the bearer");
    // nuke_base_damage 300, of which base_damage percent count.
    check(world.base(1).energy == energy - 210, std::to_string(energy - world.base(1).energy));
}

RE_TEST_DATA(a_disturber_holds_the_robots_around_it) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 13);
    const size_t head = world.place(kComputer, rr::kDisturberHead, kLegs2A, {14, 31});
    const size_t held = world.place(kHuman, kChainGun, kLegs2B, {16, 31});
    const size_t out = world.place(kHuman, kChainGun, kLegs2B, {19, 31});
    bool rings = false;
    for (int i = 0; i < 300 && world.robots()[held].dazed == 0; ++i) {
        world.tick();

        rings |= world.waves().size() == 4;
    }
    check(rings, "four rings");
    check(world.robots()[held].dazed > 0 && world.robots()[out].dazed == 0, "within 600");
    check(world.robots()[held].hp == world.robots()[held].max_hp, "unhurt");
    const float x = world.robots()[held].x, y = world.robots()[held].y;
    world.move(held, {16, 35});
    run(world, 30);
    check(world.robots()[held].x == x && world.robots()[held].y == y, "it stands");
    check(!world.robots()[head].dead, "the head stays");
}

// rr_soft.exe 0x49c86b calls 0x43fe20: a cube that is folded up is not safe from a nuke, the alien chassis is.
RE_TEST_DATA(a_nuke_takes_a_folded_cube_but_not_the_alien_chassis) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 13);
    const rr::Tile base = world.base(1).at;
    const size_t bomb = world.place(kHuman, rr::kNukeHead, kLegs2B, {base.x - 1, base.y - 1});
    check(world.move(bomb, base), "at the base");
    for (int i = 0; i < 600 && world.robots()[bomb].fuse != 1; ++i) world.tick();
    const size_t cube = world.place(kComputer, kChainGun, rr::kCubeLegs, {base.x - 1, base.y - 4});
    check(world.move(cube, {base.x - 1, base.y - 5}), "it has a way, so it stays folded");
    const size_t alien = world.place(kComputer, kChainGun, rr::kAlienLegs, {base.x + 1, base.y - 3});
    for (int i = 0; i < 2 && !world.robots()[bomb].dead; ++i) world.tick();
    check(world.robots()[bomb].dead && world.robots()[cube].morph == rr::kFolded, "gone off, the cube folded");
    check(world.robots()[cube].dead, "the cube is gone");
    check(!world.robots()[alien].dead, "the alien is not");
}

// snail_walk_start 32 to snail_walk_end 54 of snail_frame_count 87: it lurches.
RE_TEST_DATA(a_snail_gets_on_only_in_a_part_of_its_step) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 13);
    const size_t snail = world.place(kHuman, kChainGun, rr::kSnailLegs, {10, 31});
    check(world.move(snail, {30, 31}), "a way");
    float x = world.robots()[snail].x, y = world.robots()[snail].y, gone = 0, longest = 0;
    int still = 0;
    for (int i = 0; i < 870; ++i) {
        world.tick();
        const rr::Robot& r = world.robots()[snail];
        const float step = std::hypot(r.x - x, r.y - y);
        x = r.x, y = r.y;
        gone += step;
        longest = std::max(longest, step);
        still += step == 0;
    }
    check(still > 500 && longest > 1.9f, std::to_string(still) + " ticks still, " + std::to_string(longest));
    // 2 a tick in 23 of 87: a quarter of what a walk of speed 2 would be.
    check(gone > 250 && gone < 500, std::to_string(gone));
    check(world.robots()[snail].max_hp > 5 * world.robots()[world.place(kHuman, 0, kLegs2B, {6, 42})].max_hp,
          "hard to destroy");
}

RE_TEST_DATA(a_propeller_hovers_over_water) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 14);
    check(world.offers_legs(rr::kPropellerLegs) && world.offers_weapon(rr::kNukeHead), "all parts");
    std::vector<rr::Tile> water;
    for (int y = 1; y < world.grid().height - 1; ++y)
        for (int x = 1; x < world.grid().width - 1; ++x)
            if ((world.grid().at({x, y}) & rr::kWater) != 0 && world.depth(x * 200 + 100.0f, y * 200 + 100.0f) > 60 &&
                (world.grid().at({x, y}) & rr::kTaken) == 0)
                water.push_back({x, y});
    check(water.size() > 1, "water on the map");
    if (water.size() < 2) return;
    const size_t flier = world.place(kHuman, kChainGun, rr::kPropellerLegs, water.front());
    // The snail wades no water at all.
    const size_t walker = world.place(kHuman, kChainGun, rr::kSnailLegs, water.back());
    run(world, 600);
    const auto hurt = [&](size_t i) { return world.robots()[i].hp < world.robots()[i].max_hp; };
    check(!hurt(flier), "the propeller flies over it");
    check(hurt(walker), "the walker drowns");
}

RE_TEST_DATA(the_computer_of_red_star_13_keeps_disturbers_on_their_rounds) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 13);
    run(world, 6);
    check(world.orders(kComputer).size() == 1, "an order");
    if (world.orders(kComputer).empty()) return;
    const rr::Order first = world.orders(kComputer).front();
    check(first.weapon == rr::kDisturberHead && first.legs == kLegs2A && first.booster == rr::kSpeedBooster,
          "a disturber first");
    bool turned = false;
    for (int i = 0; i < 40000 && !turned; ++i) {
        world.tick();
        for (const rr::Robot& r : world.robots())
            turned |= r.weapon == rr::kDisturberHead && r.patrol % 10 == 3 && r.patrol >= 10 && r.patrol < 50;
    }
    check(turned, "three corners of a round done");
}

RE_TEST_DATA(the_computer_of_red_star_14_guards_its_edge_and_attacks_in_two_waves) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 14);
    check(world.funds(kHuman) == 3000 && world.funds(kComputer) == 15000 && world.robots().empty(), "no robots");
    for (const rr::Tile at : {rr::Tile{15, 10}, rr::Tile{34, 10}, rr::Tile{15, 13}, rr::Tile{34, 13}})
        check((world.grid().at(at) & rr::kBonusMask) >> rr::kBonusShift == rr::kSpeedBonus, "speed bonuses");
    run(world, 6);
    check(world.orders(kComputer).size() == 1 && world.orders(kComputer).front().weapon == kPulse &&
              world.orders(kComputer).front().legs == kLegs2B,
          "a pulse gun first");
    bool attacked = false;
    for (int i = 0; i < 90000 && world.outcome() == rr::Outcome::kRunning; ++i) {
        world.tick();
        attacked |= world.base(kHuman).hit >= 0;
    }
    int pulses = 0, erasers = 0;
    for (const rr::Robot& r : world.robots()) {
        pulses += !r.dead && r.weapon == kPulse && tile_of(r).y >= 41;
        erasers += !r.dead && r.weapon == kEraser && tile_of(r).y >= 41;
    }
    check(pulses >= 3 && erasers >= 1, std::to_string(pulses) + " and " + std::to_string(erasers) + " guards");
    check(attacked && world.outcome() == rr::Outcome::kLost, "a human who does nothing loses");
}

// Only mission 14 sets enable_snow; rr_dx5.exe lets num_snow_drops 500 flakes fall. ROBORUMBLE_SHOTS saves the picture.
RE_TEST_DATA(red_star_14_has_snow_and_red_star_13_none) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::Window window(L"test", 640, 480);
    const auto soft = rr::make_soft_renderer(nullptr);
    const auto d3d9 = rr::test::other_renderer(window.handle());
    if (!d3d9) {
        check(false, "Direct3D 9 device");
        return;
    }
    rr::Mission calm(paks, 0, 13, *soft);
    calm.frame({});
    calm.frame({});
    check(!calm.snow(), "none in mission 13");
    std::vector<rr::Image> pictures;
    for (rr::Renderer* renderer : {soft.get(), d3d9.get()}) {
        rr::Mission mission(paks, 0, 14, *renderer);
        for (int i = 0; i < 600; ++i) mission.frame({});
        check(mission.snow() && mission.snow()->flakes().size() == 500, "500 flakes");
        if (!mission.snow()) return;
        int above = 0;
        for (const rr::Flake& flake : mission.snow()->flakes()) above += flake.z >= 0 && flake.z <= 1400;
        check(above == 500, std::to_string(above) + " between the ground and where they start");
        rr::Image picture;
        check(renderer->begin_frame(1280, 960, 0xFF000000u), "a frame");
        mission.draw(0, 0, 2);
        renderer->end_frame(&picture);
        pictures.push_back(picture);
    }
    // Each gust has its wind (wav/wind.wav): the first after 1500 ticks, frame 2400, the next 500 to 1000 ticks later.
    check(paks.contains("wav/wind.wav"), "the wind is in the data");
    for (const int level : {13, 14}) {
        rr::Mission mission(paks, 0, level, *soft);
        std::vector<int> gusts;  // the frames
        for (int i = 0; i < 3000; ++i) {
            mission.frame({});
            for (const rr::Cue& sound : mission.take_sounds())
                if (sound.name == "wav/wind.wav") gusts.push_back(i);
        }
        if (level == 13)
            check(gusts.empty(), "no wind in mission 13");
        else
            check(gusts.size() == 1 && gusts[0] >= 2395 && gusts[0] <= 2410,
                  std::to_string(gusts.size()) + " gusts, the first at frame " +
                      std::to_string(gusts.empty() ? -1 : gusts[0]));
    }
    size_t differ = 0;
    for (size_t i = 0; i < pictures[0].pixels.size(); ++i) differ += pictures[0].pixels[i] != pictures[1].pixels[i];
    check(differ <= rr::test::renderer_slack(pictures[0].pixels.size()),
          "both renderers: " + std::to_string(differ) + " pixels differ");
    if (const char* folder = std::getenv("ROBORUMBLE_SHOTS"))
        check(rr::write_png(rr::test::widen(folder) + L"/snow14.png", pictures[0]), "picture written");
}

// Measured on rr_soft.exe in A1 (tools/oracle/scenarios/propeller.txt): 45 over the floor when built, 345 before it
// moves off, 55 once it has arrived.
RE_TEST_DATA(a_propeller_climbs_high_before_it_moves_off) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 14);
    // Open floor: nothing on it, nothing beside it.
    const auto open = [&](int x, int y) {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (world.grid().at({x + dx, y + dy}) != 0 ||
                    world.grid().top((x + dx) * 200 + 100.0f, (y + dy) * 200 + 100.0f) > 0)
                    return false;
        return true;
    };
    rr::Tile from{0, 0};
    for (int y = world.grid().height - 3; y > 8 && !from.x; --y)
        for (int x = 3; x < world.grid().width - 3 && !from.x; ++x)
            if (open(x, y) && open(x, y - 4)) from = {x, y};
    check(from.x > 0, "open floor");
    const size_t flier = world.place(kHuman, kChainGun, rr::kPropellerLegs, from);
    // Looked up each time: what the computer builds moves the list.
    const auto r = [&]() -> const rr::Robot& { return world.robots()[flier]; };
    run(world, 40);
    check(r().hover == 45, "stands at " + std::to_string(r().hover));
    const float x = r().x, y = r().y;
    check(world.move(flier, {from.x, from.y - 4}), "sent off");
    int ticks = 0;
    while (ticks < 200 && r().x == x && r().y == y) world.tick(), ++ticks;
    check(r().hover == 345 && ticks > 55, "off at " + std::to_string(r().hover) + " after " + std::to_string(ticks));
    for (int i = 0; i < 900 && (r().next >= 0 || r().stepping); ++i) world.tick();
    run(world, 100);
    check(!r().dead && r().hover == 55, "down at " + std::to_string(r().hover));
}

// The cars take their light from six sides (Taran::draw). ROBORUMBLE_SHOTS saves the picture.
RE_TEST_DATA(the_rail_cars_look_alike_in_both_renderers) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::Window window(L"test", 640, 480);
    const auto soft = rr::make_soft_renderer(nullptr);
    const auto d3d9 = rr::test::other_renderer(window.handle());
    if (!d3d9) {
        check(false, "Direct3D 9 device");
        return;
    }
    std::vector<rr::Image> pictures;
    for (rr::Renderer* renderer : {soft.get(), d3d9.get()}) {
        rr::Mission mission(paks, 0, 13, *renderer);
        for (int i = 0; i < 1500 && mission.flying(); ++i) mission.frame({});
        rr::Camera camera = mission.camera();
        camera.x = mission.world()->cars().front().x;
        camera.y = mission.world()->cars().front().y - 200;
        mission.look(camera);
        rr::Image picture;
        check(renderer->begin_frame(1280, 960, 0xFF000000u), "a frame");
        mission.draw(0, 0, 2);
        renderer->end_frame(&picture);
        pictures.push_back(picture);
    }
    size_t differ = 0;
    for (size_t i = 0; i < pictures[0].pixels.size(); ++i) differ += pictures[0].pixels[i] != pictures[1].pixels[i];
    check(differ <= rr::test::renderer_slack(pictures[0].pixels.size()),
          "both renderers: " + std::to_string(differ) + " pixels differ");
    if (const char* folder = std::getenv("ROBORUMBLE_SHOTS"))
        check(rr::write_png(rr::test::widen(folder) + L"/cars13.png", pictures[0]), "picture written");
}

// Mission 15 offers the nuke and has weapon bonuses lying about: with one it throws four bombs that go off like itself.
RE_TEST_DATA(a_nuke_with_the_weapon_bonus_throws_four_bombs) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::World world(paks, 0, 15);
    rr::Tile bonus{0, 0};
    for (int y = 0; y < world.grid().height; ++y)
        for (int x = 0; x < world.grid().width; ++x)
            if ((world.grid().at({x, y}) & rr::kBonusMask) >> rr::kBonusShift == rr::kWeaponBonus) bonus = {x, y};
    check(bonus.x > 0, "a weapon bonus to take");
    const size_t bomb = world.place(kHuman, rr::kNukeHead, kLegs2B, bonus);
    run(world, 2);  // picked up
    // An enemy that fires nothing beside it sets it off.
    world.place(kComputer, rr::kForceField, kLegs2B, {bonus.x + 1, bonus.y});
    for (int i = 0; i < 600 && world.bombs().empty(); ++i) world.tick();
    check(world.bombs().size() == 4, std::to_string(world.bombs().size()) + " bombs");
    const float x = world.robots()[bomb].x, y = world.robots()[bomb].y;
    float furthest = 0;
    int ticks = 0;
    for (; !world.bombs().empty() && ticks < 200; ++ticks) {
        for (const rr::Bomb& b : world.bombs()) furthest = std::max(furthest, std::hypot(b.x - x, b.y - y));
        world.tick();
    }
    check(world.bombs().empty() && ticks > 80 && ticks <= 121, "all down after " + std::to_string(ticks));
    check(furthest > 1100 && furthest < 1250, std::to_string(furthest) + " out");
}
