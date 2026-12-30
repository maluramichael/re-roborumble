// The rules of Terraflux 1 (docs/terraflux.md, "Mission 1"). The human is player 1, the computer player 0.
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "game/mission.h"
#include "game/world.h"
#include "gfx/image.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kComputer = 0, kHuman = 1;

// Where the way out of the pen begins. Their missiles have a way to it, their eyes too.
constexpr rr::Tile kMouth{19, 17};

constexpr int kStartFrame = 653, kPenFrame = 723;

// Whether a robot of the computer saw the one put into the mouth of the pen, and whether one was ordered at it, until it died.
struct Reaction {
    bool seen = false, hunted = false;
};
Reaction reaction_to(const rr::PakSet& paks, int weapon) {
    rr::World world(paks, 1, 1);
    const size_t bait = world.place(kHuman, weapon, rr::kTwoLegsBrainpower, kMouth);
    Reaction out;
    for (int t = 0; t < 200 && !world.robots()[bait].dead; ++t) {
        world.tick();
        for (const rr::Robot& r : world.robots()) {
            if (r.player != kComputer) continue;
            for (const int v : r.seen) out.seen |= v == static_cast<int>(bait);
            out.hunted |= r.order == static_cast<int>(bait);
        }
    }
    return out;
}

}  // namespace

RE_TEST_DATA(terraflux_1_starts_with_eight_homing_robots_and_a_defense_bonus) {
    rr::World world(rr::test::paks_of(game_dir), 1, 1);
    check(world.robots().size() == 8, std::to_string(world.robots().size()) + " robots");
    for (const rr::Robot& r : world.robots())
        check(r.player == kComputer && r.weapon == rr::kHoming, "a homing missile of the computer");
    check((world.grid().at({9, 2}) & rr::kBonusMask) >> rr::kBonusShift == rr::kDefenseBonus, "the bonus on (9, 2)");
    const std::vector<rr::Robot> before = world.robots();
    rr::test::ticks(world, 600);
    for (size_t i = 0; i < before.size(); ++i)
        check(rr::test::tile_of(world.robots()[i]) == rr::test::tile_of(before[i]), "they wait where they stand");
}

RE_TEST_DATA(terraflux_1_computer_goes_for_lasers_not_for_erasers) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    const Reaction eraser = reaction_to(paks, rr::kEraser);
    check(eraser.seen, "one of them sees the eraser");
    check(!eraser.hunted, "and none goes for it");
    check(reaction_to(paks, rr::kLaser).hunted, "they go for the laser");
}

RE_TEST_DATA(terraflux_1_computer_walks_back_to_where_it_stood) {
    rr::World world(rr::test::paks_of(game_dir), 1, 1);
    const rr::Tile home = rr::test::tile_of(world.robots().front()), away{home.x, home.y + 2};
    check(world.move(0, away), "sent two cells south");
    bool left = false;
    for (int t = 0; t < 900; ++t) world.tick(), left |= rr::test::tile_of(world.robots().front()) == away;
    check(left && rr::test::tile_of(world.robots().front()) == home, "it was there and is back");
}

RE_TEST_DATA(terraflux_1_is_lost_with_the_second_robot) {
    rr::World world(rr::test::paks_of(game_dir), 1, 1);
    for (int i = 0; i < 2; ++i)
        world.place(kHuman, rr::kLaser, rr::kTwoLegsBrainpower, {kMouth.x, kMouth.y + i});
    bool one_is_not_enough = false;
    for (int t = 0; t < 20000 && world.outcome() == rr::Outcome::kRunning; ++t) {
        world.tick();
        one_is_not_enough |= world.losses() == 1 && world.outcome() == rr::Outcome::kRunning;
    }
    check(world.outcome() == rr::Outcome::kLost && world.losses() == 2, "lost with two robots");
    check(one_is_not_enough && world.base(kHuman).standing, "not with the first, and the base still stands");
}

// The start and the pen, as tools/oracle/scenarios/terraflux1.txt takes them in the original: a right click on the map
// display jumps there. The frames are its picture counter (0x535b30).
RE_TEST_DATA(terraflux_1_draws_its_views) {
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
        int count = 0;
        const auto picture_at = [&](int frame) {
            for (; count < frame; ++count) mission.frame({});
            rr::Image image;
            check(renderer->begin_frame(640, 480, 0xFF000000u), "a frame");
            mission.draw();
            renderer->end_frame(&image);
            for (uint32_t& pixel : image.pixels) pixel = rr::rgb565(pixel);
            pictures.push_back(image);
        };
        mission.input({rr::Event::Type::kMove, 600, 300, 0}, {});
        picture_at(kStartFrame);
        mission.input({rr::Event::Type::kRightClick, 584, 67, 0}, {});
        mission.input({rr::Event::Type::kRightRelease, 584, 67, 0}, {});
        mission.input({rr::Event::Type::kMove, 600, 300, 0}, {});
        picture_at(kPenFrame);
        int shown = 0;
        for (const rr::Robot& r : mission.world()->robots()) shown += mission.box_of(r).has_value();
        check(shown == 8, "all eight robots are in the picture: " + std::to_string(shown));
    }
    if (pictures.size() != 4) return check(false, "pictures");
    // The tip "Robos bauen mit Space-Taste" of the start goes with the click.
    const auto tip = [](const rr::Image& picture) {
        int bright = 0;
        for (size_t y = 456; y < 474; ++y)
            for (size_t x = 60; x < 300; ++x) bright += (picture.pixels[y * 640 + x] >> 8 & 255) > 160;
        return bright;
    };
    check(tip(pictures[0]) > 100 && tip(pictures[1]) == 0,
          "tip: " + std::to_string(tip(pictures[0])) + ", then " + std::to_string(tip(pictures[1])) + " bright pixels");
    const std::vector<std::string> names{"t1-start", "t1-pen"};
    for (size_t i = 0; i < names.size(); ++i) {
        const std::vector<uint32_t>&left = pictures[i].pixels, &right = pictures[i + 2].pixels;
        size_t differ = 0;
        for (size_t k = 0; k < left.size(); ++k) differ += left[k] != right[k];
        check(differ <= rr::test::renderer_slack(left.size()),
              names[i] + ": both renderers, " + std::to_string(differ) + " pixels differ");
        check(rr::write_png(folder + "/" + names[i] + ".png", pictures[i]), "picture written");
    }
}
