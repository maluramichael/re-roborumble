// The second campaign, Terraflux: what its 16 missions load with (docs/terraflux.md). The human is player 1.
#include <exception>
#include <initializer_list>
#include <string>
#include <vector>

#include "assets/map.h"
#include "game/parts.h"
#include "game/world.h"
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
            bool same = world.robots().size() == start.size();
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
