// The fighting of a mission: who sees whom, what the heads aim and fire, the shots, the damage, what the computer does
// about it and how the mission ends. Read from rr_soft.exe (docs/exploration.md, "Kämpfen").
// ponytail: the three heads of A1 (0 chain gun, 1 rocket launcher, 8 laser) and no boosters, which A1 does not offer;
// the other heads do not fire yet.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "assets/text.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr float kCell = 200;
constexpr double kHalfTurn = 3.14159265358979323846;
constexpr int kChainGun = 0, kRockets = 1, kLaser = 8;
constexpr int kHuman = 0, kComputer = 1;
constexpr int kAimed = 3;                // adjust.ini: targetting_tollerancy, the head fires within this angle
constexpr int kSettle = 10;              // after_shot_return_time
constexpr float kHit = 150;              // a shot hits a robot of another player this close
constexpr float kRocketSide = 70;        // guided_rocket_spread
constexpr float kLaserAhead = 200;       // laser_displacement
constexpr float kLaserSide = 60;         // laser_spread
constexpr int kLaserDelay[2] = {2, 15};  // laser_delay1, laser_delay2
constexpr int kLaserSteps = 3;
constexpr int kWallAge = 4;     // timeout_to_ignore_building
constexpr int kThinkEvery = 3;  // computer_ai_every
// The soul of a destroyed robot: soul_delay, the ticks it grows to soul_max_scale and its soul_speed to the base.
constexpr int kSoulDelay = 60, kSoulGrow = 14, kSoulSpeed = 60;

int direction(float dx, float dy) {
    return static_cast<int>(std::lrint(std::atan2(dy, dx) * 128 * 0.31831015504887655)) & 255;
}

int apart(int a, int b) {
    const int d = std::abs(a - b);
    return std::min(d, 256 - d);
}

float square(float x0, float y0, float x1, float y1) {
    return (x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0);
}

float square(const Robot& a, const Robot& b) {
    return square(a.x, a.y, b.x, b.y);
}

Tile cell(float x, float y) {
    return {static_cast<int>(x) / 200, static_cast<int>(y) / 200};
}

// The head turns one step of 256 at a time, the shorter way round.
int turned(int from, int to, int steps) {
    for (; steps > 0 && from != to; --steps)
        from = (from + (apart(to, (from - 1) & 255) < apart(to, (from + 1) & 255) ? 255 : 1)) & 255;
    return from;
}

}  // namespace

void World::load_combat(const std::vector<uint8_t>& reflux_ini, const std::vector<uint8_t>& adjust_ini) {
    const std::map<std::string, std::string> adjust = ini_values(adjust_ini);
    const auto value = [&](const char* key) {
        const auto found = adjust.find(key);
        if (found == adjust.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
        return found->second;
    };
    // "fp:4 hs:20 bhs:6 ts:0": firepower and speed.
    const auto ammo = [&](const char* key) {
        const std::string text = value(key);
        const size_t power = text.find("fp:"), speed = text.find("hs:");
        if (power == std::string::npos || speed == std::string::npos)
            throw std::runtime_error(std::string("adjust.ini: bad ") + key);
        return Ammo{std::atoi(text.c_str() + power + 3), std::atoi(text.c_str() + speed + 3)};
    };
    chain_ = ammo("chain_gun_params");
    rocket_ = ammo("guided_rocket");
    laser_ = ammo("laser_rocket");
    damage_ = std::atoi(value("base_damage").c_str());
    const int reload = std::atoi(value("base_reload_time").c_str());
    const double energy = std::atof(value("initial_energy_base").c_str());
    for (int i = 0; i < kParts; ++i) {
        const auto head = ini_values(reflux_ini, "Head" + std::to_string(i));
        const auto legs = ini_values(reflux_ini, "Legs" + std::to_string(i));
        const auto number = [](const std::map<std::string, std::string>& values, const char* key, int otherwise) {
            const auto found = values.find(key);
            return found == values.end() ? otherwise : std::atoi(found->second.c_str());
        };
        heads_[i] = {number(head, "ShootRange", 0), reload * number(head, "ReloadTime", 0) * 2 / 100,
                     number(head, "TurnSpeed", 10)};
        energy_[i] = static_cast<int>(std::lround(number(legs, "InitialEnergy", 100) * energy));
    }
}

int World::draw(int limit) {
    random_ = (random_ * 0x33161 + 0x427) & 0xffff;
    return static_cast<int>(random_ % limit);
}

// Taken by something that is not a robot.
bool World::wall(Tile t) const {
    return (grid_.at(t) & kTaken) != 0 && occupant_[t.y * grid_.width + t.x] < 0;
}

// The line over the quarters of the cells; the cells at its two ends do not block it.
bool World::in_sight(const Robot& from, const Robot& to) const {
    int x = static_cast<int>(from.x) / 50, y = static_cast<int>(from.y) / 50;
    const int goal_x = static_cast<int>(to.x) / 50, goal_y = static_cast<int>(to.y) / 50;
    const Tile first{x / 4, y / 4}, last{goal_x / 4, goal_y / 4};
    const int dx = std::abs(goal_x - x), dy = std::abs(goal_y - y);
    const int sx = goal_x < x ? -1 : 1, sy = goal_y < y ? -1 : 1;
    const int major = std::max(dx, dy), minor = std::min(dx, dy);
    int error = 2 * minor - major;
    for (int i = 0; i <= major; ++i) {
        const Tile t{x / 4, y / 4};
        if (t != first && t != last && wall(t)) return false;
        if (error >= 0) {
            x += sx;
            y += sy;
            error += 2 * (minor - major);
        } else {
            (dx >= dy ? x : y) += dx >= dy ? sx : sy;
            error += 2 * minor;
        }
    }
    return true;
}

bool World::attack(size_t robot, size_t victim) {
    if (robot >= robots_.size() || victim >= robots_.size()) return false;
    Robot& r = robots_[robot];
    const Robot& v = robots_[victim];
    if (r.dead || v.dead || r.player == v.player) return false;
    r.order = static_cast<int>(victim);
    r.search = 30;
    r.rethink = 0;
    return true;
}

// The head of one robot for one tick.
void World::fight(int robot) {
    Robot& r = robots_[robot];
    const Head& head = heads_[r.weapon];
    const float range = static_cast<float>(head.range) * head.range;
    if (r.reload > 0)
        --r.reload;
    else if (r.settle > 0)
        --r.settle;

    // It looks around every 20 to 39 ticks.
    if (r.look > 0) {
        --r.look;
    } else {
        r.seen.clear();
        for (size_t i = 0; i < robots_.size(); ++i) {
            const Robot& other = robots_[i];
            if (!other.dead && other.player != r.player && square(r, other) < range && in_sight(r, other))
                r.seen.push_back(static_cast<int>(i));
        }
        r.look = 20 + draw(20);
    }
    int nearest = -1;
    bool ordered = false;
    float best = range;
    for (const int i : r.seen) {
        if (robots_[i].dead) continue;
        const float far = square(r, robots_[i]);
        if (far >= range) continue;
        ordered |= i == r.order;
        if (far < best) best = far, nearest = i;
    }

    if (r.order < 0) {
        if (++r.search > 29) {
            r.search = draw(30);
            r.aim = nearest;
        }
    } else {
        // While the enemy of the order is not the nearest one in sight, the choice is made every other tick.
        if (nearest != r.order) r.search = std::max(r.search, 30);
        if (++r.search > 30) {
            r.search = draw(30);
            r.aim = ordered ? r.order : nearest;
        }
        // The robot of the computer walks up to its enemy, one of the player only until it aims at it.
        const Robot& v = robots_[r.order];
        const Tile at = cell(r.x, r.y), goal = cell(v.x, v.y);
        const bool beside = std::abs(at.x - goal.x) <= 1 && std::abs(at.y - goal.y) <= 1;
        const bool aside = r.next >= 0 && r.back >= 0;  // it is making room
        if (!aside && (r.player != kHuman || r.aim != r.order) && (r.next < 0 ? !beside : r.target != goal))
            plan(robot, goal, false);
    }

    const int turns = head.turn;
    const int facing = (r.heading + r.turret) & 255;
    if (r.aim >= 0) {
        const Robot& v = robots_[r.aim];
        const int want = direction(v.x - r.x, v.y - r.y);
        if (apart(facing, want) >= kAimed)
            r.turret = (turned(facing, want, turns) - r.heading) & 255;
        else if (r.reload == 0 && square(r, v) < range && in_sight(r, v))
            shoot(robot, r.aim);
    } else if (r.settle == 0) {
        r.turret = turned(r.turret, 0, turns);
    }
}

void World::shoot(int robot, int victim) {
    Robot& r = robots_[robot];
    if (r.weapon != kChainGun && r.weapon != kRockets && r.weapon != kLaser) return;
    r.reload = heads_[r.weapon].reload;
    r.settle = kSettle;
    ++fired_[r.player];
    const Robot& v = robots_[victim];
    // The chain gun hits at once, with three times its firepower.
    if (r.weapon == kChainGun) {
        r.fired = 0;
        robots_[victim].struck = true;
        return hurt(victim, chain_.power * 3, static_cast<size_t>(robot));
    }
    // Rockets and bolts fly straight on where the head faces, two of them side by side, past the enemy by a tenth.
    const double angle = ((r.heading + r.turret) & 255) * kHalfTurn / 128;
    const float ahead = static_cast<float>(std::cos(angle)), across = static_cast<float>(std::sin(angle));
    const bool laser = r.weapon == kLaser;
    const Ammo& ammo = laser ? laser_ : rocket_;
    for (int i = 0; i < 2; ++i) {
        const float side = (i ? -1 : 1) * (laser ? kLaserSide : kRocketSide), lead = laser ? kLaserAhead : 0;
        const float x = r.x + lead * ahead - side * across, y = r.y + lead * across + side * ahead;
        shots_.push_back({r.player, ammo.power, x, y, ammo.speed * ahead, ammo.speed * across,
                          1.1f * std::sqrt(square(x, y, v.x, v.y)), laser ? kLaserSteps : 1, laser ? kLaserDelay[i] : 0,
                          laser, 0, static_cast<size_t>(robot)});
    }
}

void World::fly() {
    for (size_t s = 0; s < shots_.size(); ++s) {
        Shot& shot = shots_[s];
        if (shot.delay > 0) {
            --shot.delay;
            continue;
        }
        const float step = std::sqrt(shot.dx * shot.dx + shot.dy * shot.dy);
        for (int i = 0; i < shot.steps && shot.left >= 0; ++i) {
            shot.x += shot.dx;
            shot.y += shot.dy;
            shot.left -= step;
            const Tile at = cell(shot.x, shot.y);
            if (shot.x < 0 || shot.y < 0 || !grid_.inside(at)) shot.left = -1;
            if (shot.left < 0) break;
            int hit = -1;
            float best = kHit * kHit;
            for (size_t j = 0; j < robots_.size(); ++j) {
                const Robot& r = robots_[j];
                if (r.dead || r.player == shot.player) continue;
                const float far = square(shot.x, shot.y, r.x, r.y);
                if (far < best) best = far, hit = static_cast<int>(j);
            }
            if (hit >= 0) hurt(hit, shot.power, shot.from);
            if (hit >= 0 || (shot.walls && shot.age >= kWallAge && wall(at))) shot.left = -1;
        }
        // A rocket bursts where it ends, on a robot or on the ground; a bolt just goes out.
        if (shot.left < 0 && !shot.walls && grid_.inside(cell(shot.x, shot.y)))
            blasts_.push_back({shot.x, shot.y, shot.from, false});
        ++shot.age;
    }
    shots_.erase(std::remove_if(shots_.begin(), shots_.end(), [](const Shot& s) { return s.left < 0; }), shots_.end());
}

void World::hurt(int robot, int power, size_t by) {
    Robot& r = robots_[robot];
    if (r.dead) return;
    // The factor 0.01 is a float in the exe: a half comes out just below it, so a rocket of 25 takes 17, not 18.
    r.hp -= std::max(1, static_cast<int>(std::lrint(damage_ * power * static_cast<double>(0.01f))));
    if (r.hp >= 0) return;
    unmark(robot);
    r.dead = true;
    r.died = ticks_;
    ++robots_.at(by).kills;
    r.stepping = false;
    r.next = -1;
    blasts_.push_back({r.x, r.y, static_cast<size_t>(robot), true});
    for (size_t i = 0; i < robots_.size(); ++i) {
        Robot& other = robots_[i];
        if (other.aim == robot) other.aim = -1;
        if (other.order != robot) continue;
        other.order = -1;
        // It stops if it has had the enemy in its sights, else it walks on to where it was going.
        if (!other.dead && std::find(other.seen.begin(), other.seen.end(), robot) != other.seen.end())
            stop(static_cast<int>(i));
    }
    if (r.player != kHuman) return;
    ++losses_;
    const Tile base = base_[kHuman];
    const float x = base.x * kCell, y = base.y * kCell;
    const int ticks = kSoulDelay + kSoulGrow + static_cast<int>(std::sqrt(square(r.x, r.y, x, y))) / kSoulSpeed;
    souls_.push_back({static_cast<size_t>(robot), x, y, rules_.cost(r.weapon, r.legs), ticks});
}

// Mission A1: the robots of the computer wait until one of them sees an enemy, then all of them go for it.
void World::alarm() {
    if (++thought_ < kThinkEvery) return;
    thought_ = 0;
    const int count = static_cast<int>(robots_.size());
    for (int i = count - 1; i >= 0; --i) {
        const Robot& scout = robots_[i];
        if (scout.dead || scout.player != kComputer) continue;
        int nearest = -1;
        for (const int v : scout.seen)
            if (!robots_[v].dead && (nearest < 0 || square(scout, robots_[v]) < square(scout, robots_[nearest])))
                nearest = v;
        if (nearest < 0) continue;
        for (int j = count - 1; j >= 0; --j)
            if (!robots_[j].dead && robots_[j].player == kComputer && robots_[j].order < 0) attack(j, nearest);
        return;
    }
}

// The funds that come back and the end of the mission.
void World::settle() {
    for (Soul& soul : souls_)
        if (++soul.age >= soul.ticks) funds_[kHuman] += soul.refund;
    souls_.erase(std::remove_if(souls_.begin(), souls_.end(), [](const Soul& s) { return s.age >= s.ticks; }),
                 souls_.end());
    if (outcome_ != Outcome::kRunning) return;
    const auto computer = [](const Robot& r) { return !r.dead && r.player == kComputer; };
    if (losses_ > 2)
        outcome_ = Outcome::kLost;
    else if (orders_[kComputer].empty() && std::none_of(robots_.begin(), robots_.end(), computer))
        outcome_ = Outcome::kWon;
}

}  // namespace rr
