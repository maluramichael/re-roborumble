// How Terraflux 8 is won.
#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {
namespace {

constexpr int kComputer = 0;
constexpr rr::Tile kEraser{90, 250}, kJetCar{580, 64}, kSpeed{41, 454};
constexpr rr::Tile kWeaponBonus{17, 15};

class TunnelRaid {
public:
    explicit TunnelRaid(Player& player) : player_(player), pilot_{player}, human_(pilot_.world().human()) {
        pilot_.by_map = true;
        pilot_.stop_at_edge = true;
    }

    void play() {
        player_.watch.now("Terraflux 8: wait for mission flight");
        for (int frame = 0; frame < 1200 && player_.game.mission()->flying(); ++frame) player_.frames(1);
        player_.watch.claim(true, "mission flight completed");
        player_.watch.now("Terraflux 8: build Erasers");
        build();
        player_.watch.claim(true, "Eraser cars ordered");
        player_.watch.now("Terraflux 8: drive through the tunnels");
        for (int round = 0; round < 6000 && pilot_.world().outcome() == rr::Outcome::kRunning; ++round) {
            build();
            drive();
            player_.frames(20);
        }
        std::string status = "t8 base " + std::to_string(world().base(kComputer).stages);
        for (const size_t car : pilot_.own()) {
            const rr::Robot& robot = robots()[car];
            const rr::Tile at = rr::tile_of(robot.x, robot.y);
            status += " car " + std::to_string(car) + " " + std::to_string(at.x) + "," + std::to_string(at.y) +
                      " hp " + std::to_string(robot.hp) + " order " + std::to_string(robot.order) + " siege " +
                      std::to_string(robot.siege);
        }
        player_.watch.say(status);
    }

private:
    const rr::World& world() { return pilot_.world(); }
    const std::vector<rr::Robot>& robots() { return world().robots(); }

    void build() {
        const int cost = world().cost(rr::kEraser, rr::kJetCar, rr::kSpeedBooster);
        if (world().funds(human_) < cost) return;
        player_.press(kSpaceKey);
        player_.click(kEraser.x, kEraser.y);
        player_.click(kJetCar.x, kJetCar.y);
        if (!speed_selected_) player_.click(kSpeed.x, kSpeed.y);
        speed_selected_ = true;
        while (world().funds(human_) >= cost) player_.press(kEnterKey);
        player_.press(kSpaceKey);
    }

    bool has_bonus(size_t car) { return robots()[car].has(rr::kWeaponBonus); }

    void drive() {
        if (!world().base(kComputer).standing) return;
        if (bonus_taker_ >= 0 &&
            (robots()[static_cast<size_t>(bonus_taker_)].dead || has_bonus(static_cast<size_t>(bonus_taker_))))
            bonus_taker_ = -1;
        for (const size_t car : pilot_.own()) {
            const rr::Robot& robot = robots()[car];
            if (robot.next >= 0 || robot.siege == kComputer) continue;
            player_.watch.claim(true, "selecting own robot " + std::to_string(car));
            pilot_.select({car});
            player_.watch.claim(true, "own robot selected " + std::to_string(car));
            if (pilot_.mission().selected().empty()) continue;
            if (bonus_taker_ < 0 && !has_bonus(car) && (world().grid().at(kWeaponBonus) & rr::kBonusMask) != 0)
                bonus_taker_ = static_cast<int>(car);
            if (static_cast<int>(car) == bonus_taker_) {
                pilot_.click_cell(kWeaponBonus);
                continue;
            }
        player_.watch.claim(true, "selected Eraser car");
            pilot_.click_base(kComputer);
        player_.watch.claim(true, "ordered Eraser car to computer base");
        }
    }

    Player& player_;
    Autopilot pilot_;
    int human_;
    int bonus_taker_ = -1;
    bool speed_selected_ = false;
};

}  // namespace

// Erasers on Jet-Cars with speed. One car takes the weapon bonus, then the cars drive through the tunnels at the base.
void rush_the_computer_base(Player& player) {
    TunnelRaid(player).play();
}

}  // namespace rr::pilot
