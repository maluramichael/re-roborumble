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

class GateSquad {
public:
    explicit GateSquad(Player& player)
        : player_(player), pilot_{player}, human_(pilot_.world().human()), foe_(1 - human_) {}

    void play() {
        for (int round = 0; round < 6000 && pilot_.world().outcome() == rr::Outcome::kRunning; ++round) {
            muster();
            build();
            take_places();
            if (!pilot_.world().base(human_).standing) all_out();
            strike();
            player_.frames(20);
        }
    }

private:
    const std::vector<rr::Robot>& robots() { return pilot_.world().robots(); }
    rr::Tile at(int robot) { return rr::tile_of(robots()[robot].x, robots()[robot].y); }

    void send(int robot, rr::Tile to) {
        if (robot < 0 || robots()[robot].next >= 0 || at(robot) == to) return;
        pilot_.select({static_cast<size_t>(robot)});
        if (!pilot_.mission().selected().empty()) pilot_.click_cell(to);
    }

    // Forgets who is dead and gives who is new the first place that is free.
    void muster() {
        const auto gone = [&](int robot) { return robot >= 0 && robots()[robot].dead; };
        if (gone(keeper_)) keeper_ = -1;
        std::replace_if(guards_.begin(), guards_.end(), gone, -1);
        std::replace_if(posts_.begin(), posts_.end(), gone, -1);
        for (auto i = storming_.begin(); i != storming_.end();) i = gone(*i) ? storming_.erase(i) : std::next(i);
        for (const size_t own : pilot_.own()) {
            const int i = static_cast<int>(own);
            if (i == keeper_ || placed(guards_, i) || placed(posts_, i) || storming_.count(i) != 0) continue;
            if (robots()[i].weapon == rr::kLaser)
                keeper_ = i;
            else if (!take(guards_, i))
                take(posts_, i);
        }
    }

    void build() {
        const auto& orders = pilot_.world().orders(human_);
        if (!pilot_.world().base(human_).standing || orders.size() >= 2) return;
        const bool laser = keeper_ >= 0 || std::any_of(orders.begin(), orders.end(),
                                                       [](const rr::Order& o) { return o.weapon == rr::kLaser; });
        laser || std::count(posts_.begin(), posts_.end(), -1) > 2 ? order(160, rr::kPulse) : order(64, rr::kLaser);
    }

    void order(int slot_y, int weapon) {
        const int cost = pilot_.world().cost(weapon, rr::kTwoLegsBrainpower, rr::kRateBooster);
        if (pilot_.world().funds(human_) < cost) return;
        player_.press(kSpaceKey);
        if (!boosted_) player_.click(kRateBooster.x, kRateBooster.y);  // stays on for all that follow
        boosted_ = true;
        player_.click(80, slot_y);
        player_.press(kEnterKey);
        player_.press(kSpaceKey);
    }

    // Everybody to its place, and the four before the gate against the base once it is open and hardly anybody left.
    void take_places() {
        const bool lies = (pilot_.world().grid().at(kBonus) & rr::kBonusMask) != 0;
        size_t posted = 0;
        for (size_t k = 0; k < posts_.size(); ++k) {
            if (posts_[k] < 0) continue;
            posted += at(posts_[k]) == kPosts[k];
            send(posts_[k], lies && k == 0 ? kBonus : kPosts[k]);
        }
        for (size_t k = 0; k < guards_.size(); ++k) send(guards_[k], kHome[k]);
        const bool ready = posted == posts_.size();
        send(keeper_, ready || !storming_.empty() ? kSwitch : kAside);
        const auto waiting = std::count_if(robots().begin(), robots().end(), [&](const rr::Robot& r) {
            return !r.dead && r.player == foe_ && r.legs != rr::kKangaroo;
        });
        if (!ready || waiting > 1 || keeper_ < 0 || at(keeper_) != kSwitch) return;
        storming_.insert(posts_.begin(), posts_.end());
        std::fill(posts_.begin(), posts_.end(), -1);
    }

    void all_out() {
        storming_.insert(posts_.begin(), posts_.end());
        storming_.insert(guards_.begin(), guards_.end());
        storming_.erase(-1);
    }

    // The nearest enemy, only one close by as long as there is a base to attack.
    int prey(const rr::Robot& r) {
        int enemy = -1;
        float best = pilot_.world().base(foe_).standing ? kReach * kReach : 1e12f;
        for (size_t e = 0; e < robots().size(); ++e) {
            const rr::Robot& other = robots()[e];
            if (other.dead || other.player == human_) continue;
            const float dx = other.x - r.x, dy = other.y - r.y;
            if (dx * dx + dy * dy < best) best = dx * dx + dy * dy, enemy = static_cast<int>(e);
        }
        return enemy;
    }

    void strike() {
        std::map<int, std::vector<size_t>> wanted;  // by the enemy to attack, -1 for the base
        const bool base = pilot_.world().base(foe_).standing;
        for (const int i : storming_) {
            const rr::Robot& r = robots()[i];
            const int enemy = prey(r);
            if (enemy >= 0 ? r.order != enemy : base && r.siege != foe_)
                wanted[enemy].push_back(static_cast<size_t>(i));
        }
        for (const auto& [enemy, who] : wanted) {
            pilot_.select(who);
            if (!pilot_.mission().selected().empty()) attack(enemy);
        }
    }

    void attack(int enemy) {
        if (enemy < 0) {
            if (pilot_.world().base(foe_).standing) pilot_.click_base(foe_);
        } else if (!robots()[enemy].dead) {
            pilot_.scroll_to(robots()[enemy]);
            if (const auto on = pilot_.point_on(static_cast<size_t>(enemy))) player_.click(on->first, on->second);
        }
    }

    static constexpr float kReach = 1000;

    Player& player_;
    Autopilot pilot_;
    int human_, foe_;
    bool boosted_ = false;
    int keeper_ = -1;  // of the switch
    std::vector<int> guards_ = std::vector<int>(std::size(kHome), -1);
    std::vector<int> posts_ = std::vector<int>(std::size(kPosts), -1);
    std::set<int> storming_;
};

}  // namespace

// The computer builds behind a gate whose switch lies in the only gap of the wall between the bases. Pulse guns at home
// take the kangaroos that hop out. The others stand before the gate, one of them with the alien weapon bonus, until
// there are four. Then a laser steps on the switch, and they shoot whoever comes out one by one. With one left at most
// they go in for the base. The wave of its stage takes them along, so that is done once per stage. Needs the fire
// frequency booster; a base that recovers makes up for the kangaroos that get a shot at it.
void open_the_gate(Player& player) {
    for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
    GateSquad(player).play();
}

}  // namespace rr::pilot
