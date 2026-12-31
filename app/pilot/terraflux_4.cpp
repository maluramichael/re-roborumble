// How Terraflux 4 is won.
#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <vector>

#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {
namespace {

constexpr rr::Tile kSwitch{24, 17}, kBonus{9, 17}, kAside{27, 21};
constexpr rr::Tile kRateBooster{371, 420};  // on the build screen
constexpr rr::Tile kHome[] = {{16, 30}, {17, 32}};
constexpr rr::Tile kPosts[] = {{22, 8}, {22, 9}, {22, 7}, {23, 10}};

// The first place that is free takes a robot.
bool take(std::vector<int>& places, int robot) {
    const auto free = std::find(places.begin(), places.end(), -1);
    if (free == places.end()) return false;
    *free = robot;
    return true;
}

bool placed(const std::vector<int>& places, int robot) {
    return std::find(places.begin(), places.end(), robot) != places.end();
}

}  // namespace

// The computer builds behind a gate whose switch lies in the only gap of the wall between the bases. Pulse guns at home
// take the kangaroos that hop out. The others stand before the gate, one of them with the alien weapon bonus, until
// there are four. Then a laser steps on the switch, and they shoot whoever comes out one by one. With one left at most
// they go in for the base. The wave of its stage takes them along, so that is done once per stage. Needs the fire
// frequency booster; a base that recovers makes up for the kangaroos that get a shot at it.
void open_the_gate(Player& player) {
    constexpr float kReach = 1000;
    constexpr size_t kSquad = std::size(kPosts);
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    const int human = pilot.world().human(), foe = 1 - human;
    bool boosted = false;
    const auto order = [&](int slot_y, int weapon) {
        if (pilot.world().funds(human) < pilot.world().cost(weapon, rr::kTwoLegsBrainpower, rr::kRateBooster)) return;
        player.press(kSpaceKey);
        if (!boosted) player.click(kRateBooster.x, kRateBooster.y);  // stays on for all that follow
        boosted = true;
        player.click(80, slot_y);
        player.press(kEnterKey);
        player.press(kSpaceKey);
    };
    const auto robots = [&]() -> const std::vector<rr::Robot>& { return pilot.world().robots(); };
    const auto at = [&](int i) { return rr::tile_of(robots()[i].x, robots()[i].y); };
    const auto send = [&](int robot, rr::Tile to) {
        if (robot < 0 || robots()[robot].next >= 0 || at(robot) == to) return;
        pilot.select({static_cast<size_t>(robot)});
        if (!pilot.mission().selected().empty()) pilot.click_cell(to);
    };
    int keeper = -1;
    std::vector<int> guards(std::size(kHome), -1), posts(kSquad, -1);
    std::set<int> storming;
    for (int round = 0; round < 6000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const auto gone = [&](int robot) { return robot >= 0 && robots()[robot].dead; };
        if (gone(keeper)) keeper = -1;
        std::replace_if(guards.begin(), guards.end(), gone, -1);
        std::replace_if(posts.begin(), posts.end(), gone, -1);
        for (auto i = storming.begin(); i != storming.end();) i = gone(*i) ? storming.erase(i) : std::next(i);
        for (const size_t own : pilot.own()) {
            const int i = static_cast<int>(own);
            if (i == keeper || placed(guards, i) || placed(posts, i) || storming.count(i) != 0) continue;
            if (robots()[i].weapon == rr::kLaser)
                keeper = i;
            else if (!take(guards, i))
                take(posts, i);
        }
        const bool building = pilot.world().base(human).standing;
        const auto& orders = pilot.world().orders(human);
        const bool laser = keeper >= 0 || std::any_of(orders.begin(), orders.end(),
                                                      [](const rr::Order& o) { return o.weapon == rr::kLaser; });
        const auto free = std::count(posts.begin(), posts.end(), -1);
        if (building && orders.size() < 2) laser || free > 2 ? order(160, rr::kPulse) : order(64, rr::kLaser);

        const bool lies = (pilot.world().grid().at(kBonus) & rr::kBonusMask) != 0;
        size_t posted = 0;
        for (size_t k = 0; k < posts.size(); ++k) {
            if (posts[k] < 0) continue;
            posted += at(posts[k]) == kPosts[k];
            send(posts[k], lies && k == 0 ? kBonus : kPosts[k]);
        }
        for (size_t k = 0; k < guards.size(); ++k) send(guards[k], kHome[k]);
        int waiting = 0;
        for (const rr::Robot& r : robots()) waiting += !r.dead && r.player == foe && r.legs != rr::kKangaroo;
        send(keeper, posted == kSquad || !storming.empty() ? kSwitch : kAside);
        if (posted == kSquad && waiting <= 1 && keeper >= 0 && at(keeper) == kSwitch) {
            storming.insert(posts.begin(), posts.end());
            posts.assign(kSquad, -1);
        }
        if (!building) {
            storming.insert(posts.begin(), posts.end());
            storming.insert(guards.begin(), guards.end());
            storming.erase(-1);
        }
        std::map<int, std::vector<size_t>> wanted;  // by the enemy to attack, -1 for the base
        const bool base = pilot.world().base(foe).standing;
        for (const int i : storming) {
            const rr::Robot& r = robots()[i];
            int enemy = -1;
            float best = base ? kReach * kReach : 1e12f;
            for (size_t e = 0; e < robots().size(); ++e) {
                const rr::Robot& other = robots()[e];
                if (other.dead || other.player == human) continue;
                const float dx = other.x - r.x, dy = other.y - r.y;
                if (dx * dx + dy * dy < best) best = dx * dx + dy * dy, enemy = static_cast<int>(e);
            }
            if (enemy >= 0 ? r.order != enemy : base && r.siege != foe) wanted[enemy].push_back(static_cast<size_t>(i));
        }
        for (const auto& [enemy, who] : wanted) {
            pilot.select(who);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                if (pilot.world().base(foe).standing) pilot.click_base(foe);
            } else if (!robots()[enemy].dead) {
                pilot.scroll_to(robots()[enemy]);
                if (const auto on = pilot.point_on(static_cast<size_t>(enemy))) player.click(on->first, on->second);
            }
        }
        player.frames(20);
    }
}

}  // namespace rr::pilot
