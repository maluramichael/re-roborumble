#include "game/world.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "assets/map.h"
#include "assets/text.h"

namespace rr {
namespace {

constexpr float kCell = 200;
constexpr double kHalfTurn = 3.14159265358979323846;

// The cells around a base on which a built robot appears, one of them by the random number of the logic.
constexpr Tile kSpawns[16] = {{-2, -2}, {-1, -2}, {0, -2}, {1, -2}, {2, -2}, {2, -1}, {2, 0},  {2, 1},
                              {2, 2},   {1, 2},   {0, 2},  {-1, 2}, {-2, 2}, {-2, 1}, {-2, 0}, {-2, -1}};

// The cells two legs stay off: what is taken, acid and water deeper than the class wades.
// ponytail: the two classes of A1 (Legs0 and Legs8); the other legs have masks of their own in the original.
uint32_t legs_mask(int legs) {
    return legs == 8 ? 0x1920001 : 0x1938001;
}

Tile tile_of(const Robot& robot) {
    return {static_cast<int>(robot.x) / 200, static_cast<int>(robot.y) / 200};
}

// The cells a robot takes: the one it stands on, or the three of its step.
std::array<Tile, 3> cells_of(const Robot& robot) {
    if (robot.stepping) return robot.step;
    const Tile at = tile_of(robot);
    return {at, at, at};
}

// The 1 / pi of the original is a little off, which decides the angles that lie between two steps.
int angle(float dx, float dy) {
    return static_cast<int>(std::lrint(std::atan2(dy, dx) * 128 * 0.31831015504887655)) & 255;
}

int angle_between(int a, int b) {
    const int d = std::abs(a - b);
    return std::min(d, 256 - d);
}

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
    const std::vector<uint8_t> reflux = paks.read("reflux.ini");
    for (int i = 0; i < kParts; ++i) {
        const auto values = ini_values(reflux, "Legs" + std::to_string(i));
        const auto speed = values.find("WalkSpeed"), turn = values.find("TurnSpeed");
        // The defaults of the original.
        walk_speed_[i] = speed == values.end() ? 3.0f : static_cast<float>(std::atof(speed->second.c_str()));
        turn_speed_[i] = turn == values.end() ? 10 : std::atoi(turn->second.c_str());
    }
    const std::vector<Base> bases = parse_lgd(paks.read("maps/a-01/a-01.lgd"));
    for (int i = 0; i < kPlayers; ++i)
        base_[i] = {static_cast<int>(bases[i].x / kCell), static_cast<int>(bases[i].y / kCell)};
    const Map map = load_map(paks, "a-01");
    grid_ = load_grid(paks, map, bases);
    occupant_.assign(grid_.flags.size(), -1);
    load_combat(reflux, paks.read("adjust.ini"));
    for (const StartRobot& r : map.robots)
        add({r[2], r[3], r[4], r[5], (static_cast<float>(r[0]) + 0.5f) * kCell,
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
    constexpr int kFlashTicks = 35;  // adjust.ini: shooting_frames_no
    ++ticks_;
    blasts_.clear();
    for (Robot& r : robots_) {
        r.struck = false;
        if (r.fired < 0) continue;
        ++r.fired;
        if (r.fired >= kFlashTicks) r.fired = -1;
    }
    for (int player = 0; player < kPlayers; ++player) {
        std::deque<Order>& queue = orders_[player];
        if (queue.empty()) continue;
        if (queue.front().ticks_left > 0) --queue.front().ticks_left;
        if (queue.front().ticks_left == 0) spawn(player);
    }
    // The newest robot first, as in the list of the original.
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        if (robots_[i].dead) continue;
        walk(i);
        Robot& r = robots_[i];
        // The timer of an order runs only while the robot is under way.
        if (r.next < 0) r.rethink = 0;
        if (r.rethink > 0) {
            --r.rethink;
            if (r.rethink == 0 && !plan(i, r.target, false, false)) stop(i);
        }
        fight(i);
    }
    fly();
    alarm();
    settle();
}

void World::add(const Robot& robot) {
    robots_.push_back(robot);
    robots_.back().hp = robots_.back().max_hp = energy_.at(robot.legs);
    robots_.back().born = ticks_;
    mark(static_cast<int>(robots_.size()) - 1);
}

size_t World::place(int player, int weapon, int legs, Tile at) {
    add({player, weapon, legs, -1, at.x * kCell + 100, at.y * kCell + 100});
    return robots_.size() - 1;
}

// If the cell drawn is taken, the robot waits for the next tick and another draw.
void World::spawn(int player) {
    const Tile d = kSpawns[draw(16)];
    const Tile at{base_[player].x + d.x, base_[player].y + d.y};
    const Order& order = orders_[player].front();
    if (!grid_.inside(at) || !grid_.free(at, legs_mask(order.legs))) return;
    place(player, order.weapon, order.legs, at);
    orders_[player].pop_front();
}

void World::mark(int robot) {
    for (const Tile t : cells_of(robots_[robot])) {
        grid_.at(t) |= kTaken | kRobot;
        occupant_[t.y * grid_.width + t.x] = robot;
    }
}

void World::unmark(int robot) {
    for (const Tile t : cells_of(robots_[robot])) {
        int& there = occupant_[t.y * grid_.width + t.x];
        if (there != robot) continue;
        there = -1;
        grid_.at(t) &= ~(grid_.at(t) & kStatic ? kRobot : kRobot | kTaken);
    }
}

// Ends the walk where the robot is.
void World::stop(int robot) {
    unmark(robot);
    robots_[robot].stepping = false;
    robots_[robot].next = -1;
    mark(robot);
}

bool World::move(size_t robot, Tile to) {
    if (robot >= robots_.size() || robots_[robot].dead || !grid_.inside(to)) return false;
    robots_[robot].order = -1;
    // The search of the player's order takes no notice of robots; the walk goes round them. A second later the
    // original searches the way once more.
    robots_[robot].rethink = 60;
    if (plan(static_cast<int>(robot), to, false, false)) return true;
    stop(static_cast<int>(robot));
    return false;
}

// Searches the way to `to`, or to the free cell nearest to it. On failure the old way is left as it was.
bool World::plan(int robot, Tile to, bool avoid_robots, bool may_ignore_them) {
    Robot& r = robots_[robot];
    const uint32_t mask = legs_mask(r.legs);
    r.target = to;
    if (r.stepping) stop(robot);
    unmark(robot);
    bool found = grid_.free(to, mask);
    // Rings around the cell up to nine cells wide: the free one with the fewest steps along the axes, rows first.
    for (int ring = 1; !found && ring < 10; ++ring) {  // adjust.ini: seek_if_occupied_range
        const Tile aim = to;
        int best = INT_MAX;
        const auto take = [&](int x, int y, bool equal) {
            const int far = std::abs(x - aim.x) + std::abs(y - aim.y);
            if (!grid_.inside({x, y}) || !grid_.free({x, y}, mask) || far > best || (far == best && !equal)) return;
            best = far;
            to = {x, y};
            found = true;
        };
        for (const int y : {aim.y - ring, aim.y + ring})
            for (int x = aim.x - ring; x <= aim.x + ring; ++x) take(x, y, true);
        for (const int x : {aim.x - ring, aim.x + ring})
            for (int y = aim.y - ring + 1; y < aim.y + ring; ++y) take(x, y, false);
    }
    std::vector<Tile> route;
    const Tile here = tile_of(r);
    if (found) route = find_path(grid_, avoid_robots ? mask | kRobot : mask & ~kTaken, here, to);
    if (route.empty() && found && may_ignore_them) route = find_path(grid_, mask & ~kTaken, here, to);
    mark(robot);
    if (route.empty()) return false;
    r.route = std::move(route);
    r.next = static_cast<int>(r.route.size()) - 2;
    r.steps = 0;
    return true;
}

void World::turn(Robot& robot, float x, float y, int times) const {
    const int target = angle(x - robot.x, y - robot.y), before = robot.heading;
    for (int i = 0; i < times && angle_between(robot.heading, target) > 1; ++i) {
        const bool up = angle_between(robot.heading + 1, target) < angle_between(robot.heading - 1, target);
        robot.heading = (robot.heading + (up ? 1 : 255)) & 255;
    }
    if (robot.heading != before) ++robot.stride;
}

// One tick towards the next cell of the way: 1 there, 0 on the way or waiting, -1 the way is blocked.
int World::step(int robot, Tile to) {
    Robot& r = robots_[robot];
    const uint32_t mask = legs_mask(r.legs);
    const float x = to.x * kCell + 100, y = to.y * kCell + 100;
    const int turns = turn_speed_[r.legs] * (r.booster == 1 || r.booster == 8 ? 3 : 1);
    const auto near = [&] { return std::fabs(x - r.x) < 30 && std::fabs(y - r.y) < 30; };
    const auto on = [&](Tile t) { return occupant_[t.y * grid_.width + t.x]; };

    if (!r.stepping) {
        turn(r, x, y, near() ? 0 : turns);
        const Tile from = tile_of(r);
        bool clear = grid_.free(to, mask);
        if (clear && from.x != to.x && from.y != to.y) {
            clear = grid_.passes({to.x, from.y}, mask) && grid_.passes({from.x, to.y}, mask);
            // Nor across the step of a walking robot: the same one on two cells that meet at a corner of `to`.
            for (const int dx : {-1, 1})
                for (const int dy : {-1, 1}) {
                    const int a = on({to.x, to.y + dy}), b = on({to.x + dx, to.y});
                    if (a >= 0 && a == b && robots_[a].next >= 0) clear = false;
                }
        }
        if (!clear) {
            // It waits up to 200 ticks behind a robot that walks.
            const int there = on(to);
            if (there < 0 || robots_[there].next < 0) return -1;
            return ++r.waited <= 200 ? 0 : -1;
        }
        unmark(robot);
        const Tile corner{to.x, from.y};
        r.step = {from, grid_.at(corner) & kCornerPiece ? to : corner, to};
        r.stepping = true;
        r.waited = 0;
        ++r.steps;
        mark(robot);
    }

    const int times = near() ? 0 : turns;
    turn(r, x, y, times);
    if (times == 0 || angle_between(r.heading, angle(x - r.x, y - r.y)) < 2) {
        const bool wet = (grid_.at(tile_of(r)) & kWater) != 0;
        const float speed = walk_speed_[r.legs] * (wet ? 0.5f : 1);
        const float along = static_cast<float>(std::cos(r.heading * kHalfTurn / 128));
        const float across = static_cast<float>(std::sin(r.heading * kHalfTurn / 128));
        for (int i = r.booster == 0 || r.booster == 8 ? 2 : 1; i > 0; --i) {
            r.x += speed * along;
            r.y += speed * across;
        }
        r.stride += 2;
    }
    if ((x - r.x) * (x - r.x) + (y - r.y) * (y - r.y) >= 50) return 0;
    unmark(robot);
    r.stepping = false;
    mark(robot);
    return 1;
}

void World::walk(int robot) {
    Robot& r = robots_[robot];
    mark(robot);
    if (r.next < 0) return;
    // A robot has come to stand on the goal: search again, which picks a free cell beside it.
    const int there = occupant_[r.route[0].y * grid_.width + r.route[0].x];
    if (there >= 0 && there != robot && robots_[there].next < 0) {
        if (!plan(robot, r.route[0], true, true)) stop(robot);
        if (r.next < 0) return;
    }
    const int result = step(robot, r.route[r.next]);
    if (result == 0) return;
    const std::vector<Tile> route = r.route;
    const int next = r.next;
    // After six steps the way is searched anew, and at once when it is blocked.
    if (result > 0 && r.steps < 6) {
        if (--r.next < 0) stop(robot);
    } else if (!plan(robot, r.target, true, result > 0)) {
        // ponytail: it waits and searches again; the original also asks a standing robot to step aside.
        r.route = route;
        r.next = result > 0 ? next - 1 : next;
        if (r.next < 0) stop(robot);
    }
}

}  // namespace rr
