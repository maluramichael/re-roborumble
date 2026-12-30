// How Terraflux 1 is won: without a robot lost.
#include <vector>

#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {

// The eight homing missiles stand in a pen whose only way out is a passage one cell wide. Erasers beside it shoot
// through its wall and hit what walks, and the computer sends nobody after an eraser. So a laser fetches the alien
// defense bonus, shows itself where the passage leaves the pen and runs: whoever follows walks past the erasers.
void lure_through_the_passage(Player& player) {
    constexpr rr::Tile kBonus{9, 2}, kLure{19, 17}, kAway{12, 27};
    constexpr rr::Tile kPosts[] = {{17, 18}, {17, 19}, {17, 20}, {17, 21}, {17, 22}, {17, 23}, {16, 20}};
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    const int human = pilot.world().human();
    player.press(kSpaceKey);
    player.press(kEnterKey);  // the laser, which is chosen at first
    player.click(90, 250);    // the eraser
    const int cost = pilot.world().cost(rr::kEraser, rr::kTwoLegsBrainpower, -1);
    while (pilot.world().funds(human) >= cost) player.press(kEnterKey);
    player.press(kSpaceKey);
    const size_t army = pilot.world().orders(human).size();
    player.watch.claim(army == 1 + std::size(kPosts), "a laser and an eraser for every post are ordered");
    if (army != 1 + std::size(kPosts)) return;

    const auto send = [&](size_t robot, rr::Tile to) {
        pilot.select({robot});
        if (!pilot.mission().selected().empty()) pilot.click_cell(to);
    };
    bool running = false;
    for (int round = 0; round < 3000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const std::vector<rr::Robot>& robots = pilot.world().robots();
        // The own robots in the order they were built, the laser first.
        std::vector<size_t> built;
        for (size_t i = 0; i < robots.size(); ++i)
            if (robots[i].player == human) built.push_back(i);
        bool posted = built.size() == army;
        for (size_t i = 1; i < built.size(); ++i) {
            const rr::Robot& r = robots[built[i]];
            if (r.dead || rr::tile_of(r.x, r.y) == kPosts[i - 1]) continue;
            posted = false;
            if (r.next < 0) send(built[i], kPosts[i - 1]);
        }
        if (!built.empty() && !robots[built[0]].dead) {
            const size_t bait = built[0];
            bool hunted = false;
            for (const rr::Robot& r : robots) hunted |= !r.dead && r.order == static_cast<int>(bait);
            const bool stands = robots[bait].next < 0;
            if (!robots[bait].has(rr::kDefenseBonus)) {
                if (stands) send(bait, kBonus);
            } else if (hunted) {
                if (!running) send(bait, kAway);
            } else if (posted && (running || stands)) {
                send(bait, kLure);
            }
            running = hunted;
        }
        player.frames(20);
    }
}

}  // namespace rr::pilot
