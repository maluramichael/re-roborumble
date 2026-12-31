// How Terraflux 5 is won.
#include <iterator>
#include <map>
#include <set>
#include <vector>

#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {
namespace {

constexpr int kFirstBase = 0, kSecondBase = 2;           // of the computer
constexpr rr::Tile kPulseGun{80, 160}, kSpeed{41, 454};  // on the build screen
constexpr size_t kTogether = 5;                          // this many go for a base
constexpr float kOnTheWay = 400, kNearHome = 2000;       // how near an enemy is taken on by a raider and by the others

float square(float dx, float dy) {
    return dx * dx + dy * dy;
}

class Raiders {
public:
    explicit Raiders(Player& player) : player_(player), pilot_{player}, human_(pilot_.world().human()) {
        pilot_.by_map = true;
        pilot_.stop_at_edge = true;
    }

    void play() {
        for (int round = 0; round < 6000 && pilot_.world().outcome() == rr::Outcome::kRunning; ++round) {
            build();
            muster();
            strike();
            player_.frames(20);
        }
    }

private:
    const std::vector<rr::Robot>& robots() { return pilot_.world().robots(); }
    bool standing(int player) { return pilot_.world().base(player).standing; }

    // As many as the funds allow.
    void build() {
        const int cost = pilot_.world().cost(rr::kPulse, rr::kTwoLegsBrainpower, rr::kSpeedBooster);
        const auto can = [&] { return standing(human_) && pilot_.world().funds(human_) >= cost; };
        if (!can()) return;
        player_.press(kSpaceKey);
        player_.click(kPulseGun.x, kPulseGun.y);
        if (!boosted_) player_.click(kSpeed.x, kSpeed.y);  // stays on for all that follow
        boosted_ = true;
        while (can()) player_.press(kEnterKey);
        player_.press(kSpaceKey);
    }

    // Those at home set out once there are enough of them.
    void muster() {
        for (auto i = raiders_.begin(); i != raiders_.end();) i = robots()[*i].dead ? raiders_.erase(i) : std::next(i);
        std::vector<size_t> home;
        for (const size_t i : pilot_.own())
            if (raiders_.count(i) == 0) home.push_back(i);
        if (home.size() >= kTogether || !standing(human_)) raiders_.insert(home.begin(), home.end());
    }

    // The base to attack now, -1 with none left.
    int target() { return standing(kSecondBase) ? kSecondBase : standing(kFirstBase) ? kFirstBase : -1; }

    // The nearest enemy: for a raider one on its way, or any without a base left, for the others one near home.
    int prey(size_t robot) {
        const rr::Robot& r = robots()[robot];
        const bool raids = raiders_.count(robot) != 0;
        const rr::Tile home = pilot_.world().base(human_).at;
        int enemy = -1;
        float best = raids && target() >= 0 ? kOnTheWay * kOnTheWay : 1e12f;
        for (size_t e = 0; e < robots().size(); ++e) {
            const rr::Robot& other = robots()[e];
            if (other.dead || other.player == human_) continue;
            const float to_home = square(other.x - home.x * rr::kCell, other.y - home.y * rr::kCell);
            if (!raids && to_home > kNearHome * kNearHome) continue;
            const float apart = square(other.x - r.x, other.y - r.y);
            if (apart < best) best = apart, enemy = static_cast<int>(e);
        }
        return enemy;
    }

    void strike() {
        std::map<int, std::vector<size_t>> wanted;  // by the enemy to attack, -1 for the base
        const int base = target();
        for (const size_t i : pilot_.own()) {
            const rr::Robot& r = robots()[i];
            const int enemy = prey(i);
            if (enemy >= 0 ? r.order != enemy : raiders_.count(i) != 0 && base >= 0 && r.siege != base)
                wanted[enemy].push_back(i);
        }
        for (const auto& [enemy, who] : wanted) {
            pilot_.select(who);
            if (!pilot_.mission().selected().empty()) attack(enemy, base);
        }
    }

    void attack(int enemy, int base) {
        if (enemy < 0) {
            if (standing(base)) pilot_.click_base(base);
        } else if (!robots()[enemy].dead) {
            pilot_.scroll_to(robots()[enemy]);
            if (const auto on = pilot_.point_on(static_cast<size_t>(enemy))) player_.click(on->first, on->second);
        }
    }

    Player& player_;
    Autopilot pilot_;
    int human_;
    bool boosted_ = false;
    std::set<size_t> raiders_;
};

}  // namespace

// Pulse guns with the speed booster, without which the wind on the short ways blows them into the acid. Five at a time
// go for the second base, whose rocket launchers come first, then for the other one. They let be who is not right
// beside them. The wave of a stage takes them along, so that is done six times. The ones at home meet who comes for the
// base.
void raid_two_bases(Player& player) {
    for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
    Raiders(player).play();
}

}  // namespace rr::pilot
