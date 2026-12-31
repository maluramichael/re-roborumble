// Terraflux 8: the computer fills ten posts and builds a limited reserve.
#include <algorithm>
#include <array>
#include <deque>

#include "game/ai_helpers.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr int kComputer = 0;
constexpr std::array<Tile, 10> kPosts = {{{1, 12}, {7, 12}, {16, 15}, {18, 15}, {16, 16},
                                          {18, 16}, {21, 5}, {20, 8}, {17, 4}, {26, 7}}};
constexpr std::array<Tile, 5> kConvoy = {{{28, 9}, {28, 10}, {28, 11}, {28, 12}, {28, 13}}};

int post_for(int state) {
    switch (state) {
        case 100: return 0;
        case 200: return 1;
        case 300: return 2;
        case 400: return 3;
        case 500: return 4;
        case 600: return 5;
        case 650: return 6;
        case 700: return 7;
        case 800: return 8;
        default: return 9;
    }
}

int role_count(const std::vector<Robot>& robots, int first, int last) {
    return static_cast<int>(std::count_if(robots.begin(), robots.end(), [&](const Robot& robot) {
        return !robot.dead && robot.player == kComputer && robot.patrol >= first && robot.patrol <= last;
    }));
}

int ordered_count(const std::deque<Order>& orders, int weapon, int legs, int booster) {
    return static_cast<int>(std::count_if(orders.begin(), orders.end(), [&](const Order& order) {
        return order.weapon == weapon && order.legs == legs && order.booster == booster;
    }));
}

bool has_role(const std::vector<Robot>& robots, int state) {
    return std::any_of(robots.begin(), robots.end(), [&](const Robot& robot) {
        return !robot.dead && robot.player == kComputer && robot.patrol == state;
    });
}

int switch_waiters(const std::vector<Robot>& robots) {
    return static_cast<int>(std::count_if(robots.begin(), robots.end(), [](const Robot& robot) {
        return !robot.dead && robot.player == kComputer && robot.patrol >= 1101 && robot.patrol <= 1501 &&
               robot.patrol % 100 == 1;
    }));
}

}  // namespace

// rr_soft.exe 0x508cc0 offers Eraser, Buzzer and Disrupter, places its three Oilers, and enables rain.
void World::terraflux_stage_8() {
    drop_bonus(kWeaponBonus, {17, 15});
    for (int y = 11; y <= 13; ++y) {
        const Tile at{28, y};
        add({kComputer, kOiler, kFourTires, kSpeedBooster, (static_cast<float>(at.x) + 0.5f) * kCell,
             (static_cast<float>(at.y) + 0.5f) * kCell});
        robots_.back().patrol = 7;
    }
}

// rr_soft.exe 0x507ea0.
void World::terraflux_8() {
    if (!bases_[human_].standing) {
        for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
            const Robot& robot = robots_[i];
            if (robot.dead || robot.player != kComputer || robot.order >= 0) continue;
            if (const int enemy = nearest_seen(robots_, robot); enemy >= 0) attack(i, enemy);
        }
        return;
    }

    const int homing_roles = role_count(robots_, 100, 299) + role_count(robots_, 700, 799);
    const int gun_roles = role_count(robots_, 300, 699);
    const int mine_roles = role_count(robots_, 800, 999);
    const int switch_waiting = switch_waiters(robots_);
    int total = static_cast<int>(orders_[kComputer].size());
    for (const Robot& robot : robots_) total += robot.player == kComputer;

    if (next_.weapon < 0 && total < 15) {
        const int homing_orders = ordered_count(orders_[kComputer], kHoming, kFourTires, kAttackBooster);
        const int gun_orders = ordered_count(orders_[kComputer], kChainGun, kTwoLegsFirepower, kSpeedBooster);
        const int mine_orders = ordered_count(orders_[kComputer], kMines, kCaterpillar, kRangeBooster);
        if (homing_orders < 3 - homing_roles)
            next_ = {kHoming, kFourTires, 0, kAttackBooster};
        else if (gun_orders < 5 - gun_roles)
            next_ = {kChainGun, kTwoLegsFirepower, 0, kSpeedBooster};
        else if (mine_orders < 2 - mine_roles)
            next_ = {kMines, kCaterpillar, 0, kRangeBooster};
        else
            next_ = {kOiler, kTwoLegsFirepower, 0, kPowerBooster};
    }
    if (next_.weapon >= 0 && enqueue(kComputer, next_.weapon, next_.legs, next_.booster)) next_ = {};

    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& robot = robots_[i];
        if (robot.dead || robot.player != kComputer) continue;
        if (robot.patrol < 0) {
            if (robot.weapon == kHoming && robot.booster == kAttackBooster) {
                for (const int state : {100, 200, 700})
                    if (!has_role(robots_, state)) {
                        robot.patrol = state;
                        break;
                    }
            } else if (robot.weapon == kChainGun && robot.booster == kSpeedBooster) {
                for (const int state : {300, 400, 500, 600, 650})
                    if (!has_role(robots_, state)) {
                        robot.patrol = state;
                        break;
                    }
            } else if (robot.weapon == kMines && robot.booster == kRangeBooster) {
                for (const int state : {800, 900})
                    if (!has_role(robots_, state)) {
                        robot.patrol = state;
                        break;
                    }
            } else if (robot.weapon == kHoming && robot.booster == kSpeedBooster && role_count(robots_, 1100, 1599) < 5) {
                robot.patrol = 1100;
                robot.passive = true;
            }
        }

        if (robot.patrol >= 100 && robot.patrol <= 900 && robot.patrol % 100 == 0) {
            const Tile to = kPosts[post_for(robot.patrol)];
            if (robot.next < 0) send(i, {to, to});
            if (tile_of(robot.x, robot.y) == to) ++robot.patrol;
        } else if (robot.patrol >= 1100 && robot.patrol <= 1500 && robot.patrol % 100 == 0) {
            const Tile to = kConvoy[(robot.patrol - 1100) / 100];
            if (robot.next < 0) send(i, {to, to});
            if (tile_of(robot.x, robot.y) == to) ++robot.patrol;
        } else if (robot.patrol >= 1101 && robot.patrol <= 1401 && robot.patrol % 100 == 1) {
            const size_t gate = static_cast<size_t>((robot.patrol - 1101) / 100);
            // assumption: b-08.trg is empty, so the four mission flags start clear unless a matching gate is loaded.
            if (gate >= gates_.size() || gates_[gate].on == 0) robot.patrol += 99;
        } else if (robot.patrol == 1501) {
            if (switch_waiting == 5) robot.patrol = 2000;
        } else if ((robot.patrol == 101 || robot.patrol == 301 || robot.patrol == 801 || robot.patrol == 901) &&
                   robot.order < 0) {
            if (const int enemy = nearest_seen(robots_, robot); enemy >= 0) attack(i, enemy);
        } else if (robot.patrol == 2000 && robot.siege < 0) {
            besiege(i, human_);
        }
    }
}
}  // namespace rr
