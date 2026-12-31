// The second campaign, Terraflux: what its 16 missions load with (docs/terraflux.md). The human is player 1.
#include <array>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "assets/map.h"
#include "game/mission.h"
#include "game/parts.h"
#include "game/report.h"
#include "game/world.h"
#include "gfx/image.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

unsigned bits(std::initializer_list<int> numbers) {
    unsigned out = 0;
    for (const int n : numbers) out |= 1u << n;
    return out;
}

unsigned offered(const rr::World& world, bool (rr::World::*offers)(int) const) {
    unsigned out = 0;
    for (int part = 0; part < rr::kParts; ++part) out |= ((world.*offers)(part) ? 1u : 0u) << part;
    return out;
}

}  // namespace

// The values of docs/terraflux.md, as rr_soft.exe sets them: the funds of the four players and the parts offered.
RE_TEST_DATA(terraflux_gives_the_funds_and_parts_of_the_original) {
    using namespace rr;
    const PakSet paks = test::paks_of(game_dir);
    const int funds[16][4] = {{1600, 2350},
                              {5000, 3000},
                              {1600, 2200},
                              {5000, 2700},
                              {10000, 2500, 10000},
                              {5000, 550},
                              {5000, 3000, 3000, 3000},
                              {9999, 2000, 3000, 3000},
                              {5000, 2800, 3000, 3000},
                              {9000, 5000, 3000, 3000},
                              {5000, 5000, 3000, 3000},
                              {5000, 1600},
                              {5000, 2500, 3000, 3000},
                              {5000, 1550, 3000, 3000},
                              {15000, 4200, 3000, 3000},
                              {5000, 5000}};
    const unsigned all = 0xff00;  // the parts 8 to 15
    const unsigned six = bits({kLaser, kPulse, kEraser, kBuzzer, kNitro, kDisturberHead});
    const unsigned heads[16] = {bits({kLaser, kEraser}),
                                bits({kLaser, kPulse}),
                                bits({kLaser, kPulse, kEraser}),
                                bits({kLaser, kPulse, kBuzzer}),
                                bits({kLaser, kPulse, kBuzzer, kNitro}),
                                bits({kLaser, kPulse, kBuzzer}),
                                bits({kLaser, kPulse, kBuzzer, kNitro, kDisturberHead}),
                                bits({kEraser, kBuzzer, kDisturberHead}),
                                six,
                                six,
                                six,
                                six,
                                six | bits({kInfector}),
                                six | bits({kInfector}),
                                all,
                                all};
    const unsigned two = bits({kTwoLegsBrainpower}), three = two | bits({kTeleporter, kSpider});
    const unsigned legs[16] = {two,
                               two,
                               two | bits({kSpider}),
                               two | bits({kSpider}),
                               three,
                               three | bits({kJetCar}),
                               three | bits({kJetCar}),
                               bits({kSpider, kJetCar}),
                               three,
                               three,
                               three,
                               three,
                               two | bits({kHovercraft, kAntigravLegs}),
                               two | bits({kJetPack, kSpider, kJetCar, kHovercraft}),
                               all,
                               all};
    for (int level = 1; level <= 16; ++level) {
        const World world(paks, 1, level);
        const std::string mission = " of mission " + std::to_string(level);
        for (int p = 0; p < kPlayers; ++p)
            check(world.funds(p) == funds[level - 1][p], "funds of player " + std::to_string(p) + mission);
        check(offered(world, &World::offers_weapon) == heads[level - 1], "heads" + mission);
        check(offered(world, &World::offers_legs) == legs[level - 1], "legs" + mission);
    }
}

RE_TEST_DATA(terraflux_missions_load) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    // The players whose base stands. In 11 and 12 the human has only robots.
    const unsigned bases[16] = {bits({1}),    bits({0, 1}), bits({1}),    bits({0, 1}), bits({0, 1, 2}), bits({0, 1}),
                                bits({0, 1}), bits({0, 1}), bits({0, 1}), bits({0, 1}), bits({0}),       bits({0}),
                                bits({1}),    bits({0, 1}), bits({0, 1}), bits({1})};
    for (int level = 1; level <= 16; ++level) {
        const std::string number = std::to_string(level), mission = "mission " + number + ": ";
        try {
            rr::World world(paks, 1, level);
            check(world.human() == 1, mission + "the human is player 1");
            unsigned standing = 0;
            for (int p = 0; p < rr::kPlayers; ++p) standing |= (world.base(p).standing ? 1u : 0u) << p;
            check(standing == bases[level - 1], mission + "bases " + std::to_string(standing));
            check(world.base(0).stages == (level == 6 || level == 11 || level == 12 ? 1 : 3) &&
                      world.base(1).stages == (level == 6 ? 1 : 3),
                  mission + "stages of the bases");

            const std::vector<rr::StartRobot> start = rr::load_map(paks, (level < 10 ? "b-0" : "b-") + number).robots;
            const size_t placed = level == 6 ? 11 : 0;  // by the setup (0x507230), after those of the .ir
            bool same = world.robots().size() == start.size() + placed;
            for (size_t i = 0; same && i < start.size(); ++i) {
                const rr::Robot& r = world.robots()[i];
                same = rr::test::tile_of(r) == rr::Tile{start[i][0], start[i][1]} && r.player == start[i][2] &&
                       r.weapon == start[i][3] && r.legs == start[i][4];
            }
            check(same, mission + "the robots of the .ir");
            rr::test::ticks(world, 500);
            check(world.ticks() == 500, mission + "runs");
        } catch (const std::exception& error) {
            check(false, mission + error.what());
        }
    }
}

// Mission 1 as the player sees it, in both renderers. The picture b1-start is that of
// tools/oracle/scenarios/terraflux-start.txt.
RE_TEST_DATA(terraflux_view_shows_the_own_side) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    rr::Window window("test", 640, 480);
    const auto soft = rr::make_soft_renderer(nullptr);
    const auto card = rr::test::other_renderer(&window);
    if (!card) return check(false, "a graphics card");
    const std::string folder = rr::test::exe_folder() + "/mission-shots";
    rr::test::make_folder(folder);
    std::vector<rr::Image> pictures;
    for (rr::Renderer* renderer : {soft.get(), card.get()}) {
        rr::Mission mission(paks, 1, 1, *renderer);
        rr::World& world = *mission.world();
        const auto picture = [&] {
            rr::Image image;
            check(renderer->begin_frame(640, 480, 0xFF000000u), "a frame");
            mission.draw();
            renderer->end_frame(&image);
            for (uint32_t& pixel : image.pixels) pixel = rr::rgb565(pixel);
            pictures.push_back(image);
        };
        mission.input({rr::Event::Type::kMove, 600, 300, 0}, {});
        for (int i = 0; i < 653; ++i) mission.frame({});  // the picture counter of the original in its shot
        const rr::Tile looked{static_cast<int>(mission.camera().x) / 200, static_cast<int>(mission.camera().y) / 200};
        check(!mission.flying() && looked == world.base(1).at, "the camera arrives at the base of player 1");
        picture();

        // A robot out of the own base, one of the computer beside it: a frame about both takes the own one alone.
        check(world.order(1, rr::kLaser, rr::kTwoLegsBrainpower, -1), "an order");
        check(world.funds(1) < 2350 && world.funds(0) == 1600, "player 1 pays");
        const size_t own = world.robots().size();
        for (int i = 0; i < 1200 && world.robots().size() == own; ++i) mission.frame({});
        if (world.robots().size() == own) return check(false, "it is built");
        for (int i = 0; i < 60; ++i) mission.frame({});  // the glow of a new robot fades
        const rr::Tile at = rr::test::tile_of(world.robots()[own]);
        const size_t foe = world.place(0, rr::kLaser, rr::kTwoLegsBrainpower, {at.x, at.y + 2});
        check(mission.box_of(world.robots()[own]) && mission.box_of(world.robots()[foe]), "both are in the picture");
        mission.input({rr::Event::Type::kClick, 20, 60, 0}, {});
        mission.input({rr::Event::Type::kMove, 560, 420, 0}, {});
        mission.frame({});
        mission.input({rr::Event::Type::kRelease, 560, 420, 0}, {});
        check(mission.selected() == std::set<size_t>{own} && world.robots()[own].player == 1, "the own robot alone");
        picture();
    }
    if (pictures.size() != 4) return check(false, "pictures");
    const std::array<const char*, 2> names{"b1-start", "b1-robot"};
    for (size_t i = 0; i < 2; ++i) {
        const std::vector<uint32_t>&left = pictures[i].pixels, &right = pictures[i + 2].pixels;
        size_t lit = 0, differ = 0;
        for (size_t k = 0; k < left.size(); ++k) lit += (left[k] & 0xFFFFFF) != 0, differ += left[k] != right[k];
        check(lit > left.size() / 2, std::string(names[i]) + " is not black");
        check(differ <= rr::test::renderer_slack(left.size()),
              std::string(names[i]) + ": both renderers, " + std::to_string(differ) + " pixels differ");
        check(rr::write_png(folder + "/" + names[i] + ".png", pictures[i]), "picture written");
    }
}

// The debriefing counts for the number of the human (rr_soft.exe 0x47820a, 0x4400a4, 0x4d3ac5) and reads the records of
// side b (0x4d39fa).
RE_TEST_DATA(terraflux_report_is_that_of_player_1) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    const std::vector<uint8_t> hiscores = paks.read("hiscores.dat");
    rr::World world(paks, 1, 1);
    const size_t others = world.robots().size();  // all of player 0
    const rr::Tile base = world.base(1).at;
    const size_t victim = rr::test::gather(world, 1, 0, base, 3).front();
    const rr::Tile there = rr::test::tile_of(world.robots()[victim]);
    for (const size_t enemy : rr::test::gather(world, 0, 1, there, 6)) world.attack(enemy, victim);
    for (int t = 0; t < 4000 && world.losses() == 0; ++t) world.tick();
    world.decide(rr::Outcome::kWon);
    check(world.outcome() == rr::Outcome::kWon && world.losses() == 1, "won with one robot lost");

    const rr::Records record = rr::parse_records(hiscores, 1, 1);
    check(record.seconds == 210 && record.efficiency == 100 && record.energy == 3, "the records of b 1");
    const rr::Report report = rr::make_report(world, record, 1, 209);
    check(report.produced == 3 && report.destroyed == 1 && report.efficiency == 66,
          std::to_string(report.produced) + " built, " + std::to_string(report.destroyed) + " lost, not the " +
              std::to_string(others) + " of player 0");
    check(report.energy == 3 && report.energy_bonus == 1000000 && report.efficiency_bonus == 0, "the own base");
    check(report.time_bonus == 3000000 && rr::make_report(world, record, 1, 210).time_bonus == 0,
          "only a shorter time than the record pays");
    check(report.shots[1] == world.shots_fired(0) && report.shots[1] > 0, "the shots of player 0 are the enemy's");

    // No base, no energy, which is the record of these missions.
    for (const auto& [side, level] : {std::pair{0, 12}, {1, 11}, {1, 12}}) {
        const rr::Report baseless =
            rr::make_report(rr::World(paks, side, level), rr::parse_records(hiscores, side, level), level, 1);
        check(baseless.energy == 0 && baseless.energy_bonus == 1000000,
              (side == 0 ? "Red Star " : "Terraflux ") + std::to_string(level));
    }
}

// The rain of mission 8, the snow of 10 and the cut map of 16 (docs/terraflux.md), not those of Red Star 5 and 14.
RE_TEST_DATA(terraflux_has_the_weather_and_the_cut_of_its_own_missions) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    for (int level = 1; level <= 16; ++level) {
        const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
        rr::Mission mission(paks, 1, level, *renderer);
        const std::string where = "mission " + std::to_string(level);
        rr::Camera camera = mission.camera();
        camera.x = 9100, camera.y = 17000;
        mission.look(camera);
        mission.frame({});
        mission.frame({});
        check((mission.rain() != nullptr) == (level == 8), where + ": rain");
        check((mission.snow() != nullptr) == (level == 10), where + ": snow");
        if (level == 16) check(mission.camera().y == 59 * 200, "short of the last rows: the map is cut");
    }
}
