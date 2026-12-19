#include "game/world.h"

#include <cstdlib>
#include <stdexcept>
#include <string>

#include "assets/map.h"
#include "assets/text.h"

namespace rr {
namespace {

constexpr float kCell = 200;

int number(const std::map<std::string, std::string>& values, const std::string& key, const std::string& where) {
    const auto found = values.find(key);
    if (found == values.end()) throw std::runtime_error(where + ": no " + key);
    return std::atoi(found->second.c_str());
}

}  // namespace

ProductionRules parse_production_rules(const std::vector<uint8_t>& reflux_ini, const std::vector<uint8_t>& adjust_ini) {
    ProductionRules rules;
    for (int i = 0; i < kParts; ++i) {
        const std::string head = "Head" + std::to_string(i), legs = "Legs" + std::to_string(i);
        rules.weapon_cost[i] = number(ini_values(reflux_ini, head), "MetalCost", "reflux.ini [" + head + "]");
        rules.legs_cost[i] = number(ini_values(reflux_ini, legs), "MetalCost", "reflux.ini [" + legs + "]");
    }
    const std::map<std::string, std::string> adjust = ini_values(adjust_ini);
    rules.cost_1 = number(adjust, "prod_cost_1", "adjust.ini");
    rules.time_1 = number(adjust, "prod_time_1", "adjust.ini");
    rules.cost_2 = number(adjust, "prod_cost_2", "adjust.ini");
    rules.time_2 = number(adjust, "prod_time_2", "adjust.ini");
    if (rules.cost_1 == rules.cost_2) throw std::runtime_error("adjust.ini: prod_cost_1 and prod_cost_2 are equal");
    return rules;
}

World::World(const PakSet& paks, int side, int level) {
    // What a mission gives is set by code in the original, not by its data.
    // ponytail: Red Star 1 only; a table by side and level once the next mission is built.
    if (side != 0 || level != 1) throw std::runtime_error("no rules for this mission yet");
    funds_ = {1600, 1600};
    weapons_ = 1u << 0 | 1u << 1;  // chain gun, rocket launcher
    legs_ = 1u << 0;               // two legs

    rules_ = parse_production_rules(paks.read("reflux.ini"), paks.read("adjust.ini"));
    const std::vector<Base> bases = parse_lgd(paks.read("maps/a-01/a-01.lgd"));
    for (int i = 0; i < kPlayers; ++i) base_[i] = {bases[i].x, bases[i].y};
    for (const StartRobot& r : load_map(paks, "a-01").robots)
        robots_.push_back({r[2], r[3], r[4], r[5], (static_cast<float>(r[0]) + 0.5f) * kCell,
                           (static_cast<float>(r[1]) + 0.5f) * kCell});
}

bool World::offers_weapon(int weapon) const {
    return weapon >= 0 && weapon < kParts && (weapons_ >> weapon & 1) != 0;
}

bool World::offers_legs(int legs) const {
    return legs >= 0 && legs < kParts && (legs_ >> legs & 1) != 0;
}

bool World::order(int player, int weapon, int legs) {
    if (!offers_weapon(weapon) || !offers_legs(legs)) return false;
    const int cost = rules_.cost(weapon, legs);
    if (cost > funds_.at(player)) return false;
    funds_[player] -= cost;
    orders_[player].push_back({weapon, legs, rules_.ticks(cost)});
    return true;
}

void World::tick() {
    for (int player = 0; player < kPlayers; ++player) {
        std::deque<Order>& queue = orders_[player];
        if (queue.empty() || --queue.front().ticks_left > 0) continue;
        // ponytail: it stands on the base; step 6 part 2 lets it walk off.
        robots_.push_back({player, queue.front().weapon, queue.front().legs, -1, base_[player][0], base_[player][1]});
        queue.pop_front();
    }
}

}  // namespace rr
