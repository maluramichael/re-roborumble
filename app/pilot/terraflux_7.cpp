// How Terraflux 7 is won.
#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <vector>

#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {
namespace {

constexpr int kComputer = 0;
constexpr rr::Tile kPulseGun{80, 160}, kJetCarPart{580, 64}, kSpeed{41, 454};  // on the build screen
constexpr rr::Tile kBonuses[] = {{16, 27}, {24, 27}, {2, 2}, {42, 1}};
constexpr rr::Area kFort{{13, 25}, {29, 32}};  // the own one, and where the cars wait in it
constexpr rr::Tile kYard[] = {{19, 31}, {20, 31}, {21, 31}, {18, 31}, {17, 31},
                              {21, 30}, {22, 31}, {16, 31}, {15, 31}, {21, 29}};
// Beside the base of the computer: there all shots of a boosted pulse gun hit it.
constexpr rr::Tile kPosts[] = {{21, 18}, {22, 17}, {23, 18}, {21, 16}, {20, 18}, {22, 18}, {20, 15}, {21, 14}};
constexpr size_t kTogether = 5, kWithBonus = 3;  // this many set out, fewer with the weapon bonus among them
constexpr float kNearHome = 1800;                // how near an enemy is taken on by those at home
constexpr float kInReach = 7 * rr::kCell;        // of the base, for a car that finds its post taken

float square(float dx, float dy) {
    return dx * dx + dy * dy;
}

template <size_t Count>
bool among(const rr::Tile (&cells)[Count], const rr::Tile& cell) {
    return std::find(std::begin(cells), std::end(cells), cell) != std::end(cells);
}

class Rush {
public:
    explicit Rush(Player& player) : player_(player), pilot_{player}, human_(pilot_.world().human()) {
        pilot_.by_map = true;
        pilot_.stop_at_edge = true;
    }

    void play() {
        for (int round = 0; round < 6000 && pilot_.world().outcome() == rr::Outcome::kRunning; ++round) {
            build();
            muster();
            for (const size_t car : pilot_.own()) drive(car);
            player_.frames(20);
        }
    }

private:
    const std::vector<rr::Robot>& robots() { return pilot_.world().robots(); }
    rr::Tile at(size_t car) { return rr::tile_of(robots()[car].x, robots()[car].y); }
    bool standing(int player) { return pilot_.world().base(player).standing; }
    bool armed(size_t car) { return robots()[car].has(rr::kWeaponBonus); }
    bool walking(size_t car) { return robots()[car].next >= 0; }
    bool lies(const rr::Tile& bonus) { return (pilot_.world().grid().at(bonus) & rr::kBonusMask) != 0; }

    // As many as the funds allow.
    void build() {
        const int cost = pilot_.world().cost(rr::kPulse, rr::kJetCar, rr::kSpeedBooster);
        const auto can = [&] { return standing(human_) && pilot_.world().funds(human_) >= cost; };
        if (!can()) return;
        player_.press(kSpaceKey);
        player_.click(kPulseGun.x, kPulseGun.y);
        player_.click(kJetCarPart.x, kJetCarPart.y);
        if (!boosted_) player_.click(kSpeed.x, kSpeed.y);  // stays on for all that follow
        boosted_ = true;
        while (can()) player_.press(kEnterKey);
        player_.press(kSpaceKey);
    }

    // Those in the fort set out once there are enough of them.
    void muster() {
        for (auto i = goals_.begin(); i != goals_.end();) i = robots()[i->first].dead ? goals_.erase(i) : std::next(i);
        for (auto i = away_.begin(); i != away_.end();) i = robots()[*i].dead ? away_.erase(i) : std::next(i);
        std::vector<size_t> home;
        bool bonus = false;
        for (const size_t car : pilot_.own()) {
            if (away_.count(car) != 0 || !kFort.holds(at(car)) || fetches(car)) continue;
            home.push_back(car);
            bonus = bonus || armed(car);
        }
        if (home.size() >= (bonus ? kWithBonus : kTogether)) away_.insert(home.begin(), home.end());
    }

    void drive(size_t car) {
        const bool away = away_.count(car) != 0;
        if (!away || !standing(kComputer))
            if (const int enemy = prey(car); enemy >= 0) return attack(car, enemy);
        if (!standing(kComputer)) return;
        if (goals_.count(car) == 0 && !armed(car)) pick_a_bonus(car);
        if (fetches(car)) {
            if (!walking(car)) go(car, goals_[car]);
        } else if (away) {
            storm(car);
        } else if (const rr::Tile place = claim(car, kYard); !walking(car) && !(at(car) == place)) {
            go(car, place);
        }
    }

    bool taken(const rr::Tile& cell) {
        return std::any_of(goals_.begin(), goals_.end(), [&](const auto& goal) { return goal.second == cell; });
    }

    void pick_a_bonus(size_t car) {
        const auto left = [&](const rr::Tile& bonus) { return lies(bonus) && !taken(bonus); };
        const auto* const bonus = std::find_if(std::begin(kBonuses), std::end(kBonuses), left);
        if (bonus != std::end(kBonuses)) goals_[car] = *bonus;
    }

    bool fetches(size_t car) {
        const auto goal = goals_.find(car);
        return goal != goals_.end() && !armed(car) && among(kBonuses, goal->second) && lies(goal->second);
    }

    // The one of these cells the car has for itself.
    template <size_t Count>
    rr::Tile claim(size_t car, const rr::Tile (&cells)[Count]) {
        const auto held = goals_.find(car);
        if (held != goals_.end() && among(cells, held->second)) return held->second;
        goals_.erase(car);
        const auto* const left =
            std::find_if(std::begin(cells), std::end(cells), [&](const auto& c) { return !taken(c); });
        return goals_[car] = left != std::end(cells) ? *left : cells[0];
    }

    // Past everybody to its post beside the base.
    void storm(size_t car) {
        const bool sets_out = goals_.count(car) == 0 || !among(kPosts, goals_[car]);
        const rr::Tile post = claim(car, kPosts);
        if (sets_out) return go(car, post);
        if (walking(car) || robots()[car].siege == kComputer) return;
        const rr::Tile base = pilot_.world().base(kComputer).at;
        const float x = base.x * rr::kCell + 100.0f, y = base.y * rr::kCell + 100.0f;
        if (square(robots()[car].x - x, robots()[car].y - y) >= kInReach * kInReach) return go(car, post);
        pilot_.select({car});
        if (!pilot_.mission().selected().empty()) pilot_.click_base(kComputer);
    }

    // The nearest enemy, only one near home while the base of the computer stands; -1 for none.
    int prey(size_t car) {
        const rr::Robot& r = robots()[car];
        int enemy = -1;
        float best = standing(kComputer) ? kNearHome * kNearHome : 1e12f;
        for (size_t e = 0; e < robots().size(); ++e) {
            const rr::Robot& other = robots()[e];
            const float apart = square(other.x - r.x, other.y - r.y);
            if (!other.dead && other.player != human_ && apart < best) best = apart, enemy = static_cast<int>(e);
        }
        return enemy;
    }

    void go(size_t car, const rr::Tile& to) {
        pilot_.select({car});
        if (!pilot_.mission().selected().empty()) pilot_.click_cell(to);
    }

    void attack(size_t car, int enemy) {
        if (robots()[car].order == enemy) return;
        pilot_.select({car});
        if (!pilot_.mission().selected().empty()) pilot_.click_robot(static_cast<size_t>(enemy));
    }

    Player& player_;
    Autopilot pilot_;
    int human_;
    bool boosted_ = false;
    std::set<size_t> away_;             // on their way to the base of the computer
    std::map<size_t, rr::Tile> goals_;  // by car: a bonus, a place in the yard or a post
};

}  // namespace

// Pulse guns on the fastest legs, the jet car with the speed booster. The computer builds without end and its robots
// come down the only way to its base one by one, so whoever stops to fight there never arrives. The cars wait in the
// own fort until five are together, or three with the weapon bonus among them, then they drive past everybody to the
// base. The wave of a stage takes them along, a lost robot gives its price back, and the next ones set out.
void drive_past_them(Player& player) {
    for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
    Rush(player).play();
}

}  // namespace rr::pilot
