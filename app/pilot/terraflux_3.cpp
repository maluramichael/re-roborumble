// How Terraflux 3 is won: without a robot lost.
#include <algorithm>
#include <vector>

#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {

// Six waves come to the base, those on two legs over the north bridge, most of those on four through the water in the
// south, from where they shoot over the wall. Three pulse guns hold the way in from the north, the others go round the
// map to the south shore once the hangar in the east is empty. The last wave comes as well, so nobody has to attack.
void hold_the_island(Player& player) {
    constexpr rr::Tile kNorth[] = {{21, 20}, {22, 20}, {20, 21}, {23, 21}, {21, 21}, {22, 21}};
    constexpr rr::Tile kSouth[] = {{23, 38}, {22, 38}, {21, 38}};  // of the last three
    constexpr size_t kPosts = std::size(kNorth), kKeepers = kPosts - std::size(kSouth);
    bool way_free = false;
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    const int human = pilot.world().human();
    const int cost = pilot.world().cost(rr::kPulse, rr::kTwoLegsBrainpower, -1);
    std::vector<int> holder(kPosts, -1);  // the robot sent to a post
    for (int round = 0; round < 6000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        if (pilot.world().funds(human) >= cost) {
            player.press(kSpaceKey);
            player.click(80, 160);  // the pulse gun
            while (pilot.world().funds(human) >= cost) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        const std::vector<rr::Robot>& robots = pilot.world().robots();
        // What stands where it stood at the start waits in its hangar.
        bool walkers = false, east = false;
        for (const rr::Robot& r : robots) {
            if (r.dead || r.player == human) continue;
            const rr::Tile at = rr::tile_of(r.x, r.y);
            walkers |= r.legs == rr::kTwoLegsFirepower && at != r.start;
            east |= at == r.start && at.x > 40 && at.y > 20 && at.y < 25;
        }
        way_free |= !east && !walkers;
        for (size_t post = 0; post < kPosts; ++post) {
            const rr::Tile to = way_free && post >= kKeepers ? kSouth[post - kKeepers] : kNorth[post];
            if (holder[post] >= 0 && robots[holder[post]].dead) holder[post] = -1;
            for (const size_t i : pilot.own())
                if (holder[post] < 0 && std::count(holder.begin(), holder.end(), static_cast<int>(i)) == 0)
                    holder[post] = static_cast<int>(i);
            if (holder[post] < 0) continue;
            const rr::Robot& r = robots[holder[post]];
            if (r.next >= 0 || rr::tile_of(r.x, r.y) == to) continue;
            pilot.select({static_cast<size_t>(holder[post])});
            if (!pilot.mission().selected().empty()) pilot.click_cell(to);
        }
        player.frames(20);
    }
}

}  // namespace rr::pilot
