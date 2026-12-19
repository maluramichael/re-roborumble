// The rules of a mission without graphics: the parts of reflux.ini, the funds of the players and the production at the
// base, as read from rr_soft.exe and measured on the original (docs/exploration.md). No movement and no fighting yet.
#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <vector>

#include "assets/pak.h"

namespace rr {

// Heads 0 to 16 and legs 0 to 16 of reflux.ini: 0 to 7 are Red Star's, 8 to 15 Terraflux's.
constexpr int kParts = 17;
constexpr int kPlayers = 2;  // of a mission of the campaign: 0 the human, 1 the computer

// One step of the game logic is a tick. The original runs 5 ticks in 8 pictures at 60 pictures a second.
struct ProductionRules {
    std::array<int, kParts> weapon_cost{}, legs_cost{};
    int cost_1 = 0, time_1 = 0, cost_2 = 0, time_2 = 0;  // adjust.ini: prod_cost_*, prod_time_*

    int cost(int weapon, int legs) const { return weapon_cost.at(weapon) + legs_cost.at(legs); }
    // Ticks to build a robot: the line through the two points of adjust.ini.
    int ticks(int cost) const { return time_1 + (cost - cost_1) * (time_2 - time_1) / (cost_2 - cost_1); }
};

// Throws std::runtime_error if a value is missing.
ProductionRules parse_production_rules(const std::vector<uint8_t>& reflux_ini, const std::vector<uint8_t>& adjust_ini);

struct Robot {
    int player, weapon, legs, booster;  // booster -1: none
    float x, y;                         // 200 to a cell
};

struct Order {
    int weapon, legs, ticks_left;
};

class World {
public:
    // Mission level of a side (0 Red Star, 1 Terraflux). Only Red Star 1 so far. Throws std::runtime_error.
    World(const PakSet& paks, int side, int level);

    // Pays for a robot and puts it into the production of the player. False if the mission does not offer a part or
    // the funds do not reach.
    bool order(int player, int weapon, int legs);
    // Only the first order of each player is being built.
    void tick();

    const ProductionRules& rules() const { return rules_; }
    bool offers_weapon(int weapon) const;
    bool offers_legs(int legs) const;
    int funds(int player) const { return funds_.at(player); }
    const std::deque<Order>& orders(int player) const { return orders_.at(player); }
    // The robots of the .ir of the map, then the built ones.
    const std::vector<Robot>& robots() const { return robots_; }

private:
    ProductionRules rules_;
    std::array<int, kPlayers> funds_{};
    std::array<std::deque<Order>, kPlayers> orders_;
    std::array<std::array<float, 2>, kPlayers> base_{};
    std::vector<Robot> robots_;
    uint32_t weapons_ = 0, legs_ = 0;  // a bit per part the mission offers
};

}  // namespace rr
