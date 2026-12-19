// The rules of a mission without graphics: the parts of reflux.ini, the funds of the players, the production at the
// base and the walking of the robots, as read from rr_soft.exe and measured on the original (docs/exploration.md).
// No fighting yet.
#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <vector>

#include "assets/pak.h"
#include "game/grid.h"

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
    int heading = 0;                    // 256 to a turn: 0 along x, 64 along y
    int stride = 0;                     // of the legs' animation, in half frames: two a step, one a turn

    // The way it walks: the goal first. `next` is the cell of it walked to, -1 while the robot stands.
    std::vector<Tile> route{};
    int next = -1;
    // The step to route[next] once begun: it takes the cell left, the one it turns by and the one it enters.
    bool stepping = false;
    std::array<Tile, 3> step{};
    int waited = 0, steps = 0;  // ticks behind a walking robot, steps since the way was searched
    Tile target{};              // the cell asked for, which may be taken
    int rethink = 0;            // ticks until the way of a player's order is searched once more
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
    // Only the first order of each player is being built. A built robot appears on a cell around the base.
    void tick();
    // Puts a robot of the player on the middle of a free cell, without an order or funds. Returns its index.
    size_t place(int player, int weapon, int legs, Tile at);
    // The move order of the player: robots()[robot] walks to the cell, or to a free one near it. False if it has no
    // way.
    bool move(size_t robot, Tile to);

    const ProductionRules& rules() const { return rules_; }
    bool offers_weapon(int weapon) const;
    bool offers_legs(int legs) const;
    int funds(int player) const { return funds_.at(player); }
    const std::deque<Order>& orders(int player) const { return orders_.at(player); }
    // The robots of the .ir of the map, then the built ones.
    const std::vector<Robot>& robots() const { return robots_; }
    // The cells of the map with the robots on them.
    const Grid& grid() const { return grid_; }

private:
    void add(const Robot& robot);
    void spawn(int player);
    void mark(int robot);
    void unmark(int robot);
    void stop(int robot);
    bool plan(int robot, Tile to, bool avoid_robots, bool may_ignore_them);
    void walk(int robot);
    int step(int robot, Tile to);
    void turn(Robot& robot, float x, float y, int times) const;

    ProductionRules rules_;
    std::array<int, kPlayers> funds_{};
    std::array<std::deque<Order>, kPlayers> orders_;
    std::array<Tile, kPlayers> base_{};
    std::array<float, kParts> walk_speed_{};
    std::array<int, kParts> turn_speed_{};
    Grid grid_;
    std::vector<int> occupant_;  // per cell the robot on it, -1 without
    std::vector<Robot> robots_;
    uint32_t weapons_ = 0, legs_ = 0;  // a bit per part the mission offers
    uint32_t random_ = 0;              // the random number of the game logic
};

}  // namespace rr
