// The fighting of a mission: who sees whom, what the heads aim and fire, the shots, the damage and how the mission
// ends. Read from rr_soft.exe (docs/exploration.md, "Kämpfen").
// ponytail: only five heads fire (0 chain gun, 1 rocket launcher, 2 homing missile, 8 laser, 9 pulse gun) and no
// booster works in a fight; the other parts come with the missions that need them.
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
constexpr int kChainGun = 0, kRockets = 1, kHoming = 2, kLaser = 8, kPulse = 9;
constexpr int kHuman = 0;
constexpr int kAimed = 3;                // adjust.ini: targetting_tollerancy, the head fires within this angle
constexpr int kSettle = 10;              // after_shot_return_time
constexpr float kHit = 150;              // a shot hits a robot of another player this close
constexpr float kRocketSide = 70;        // guided_rocket_spread
constexpr float kLaserAhead = 200;       // laser_displacement
constexpr float kLaserSide = 60;         // laser_spread
constexpr int kLaserDelay[2] = {2, 15};  // laser_delay1, laser_delay2
constexpr int kLaserSteps = 3;
constexpr int kWallAge = 4;  // timeout_to_ignore_building
// The homing missile (rr_soft.exe 0x47d540): three moves a tick, each turning up to the ts of its ammo; a cell of its
// way counts as reached within 100.
constexpr int kHomingMoves = 3, kHomingTurn = 5;
constexpr float kHomingAhead = 100, kHomingSide = 40, kHomingReached = 100;
constexpr int kHomingPast = 15;  // trailed_rocket_final_timeout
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
    homing_ = ammo("trailed_rocket");
    pulse_ = ammo("pulsar_rocket");
    damage_ = std::atoi(value("base_damage").c_str());
    const auto number_of = [&](const char* key) { return std::atoi(value(key).c_str()); };
    full_energy_ = number_of("initial_base_energy");
    base_radius_ = number_of("main_base_radius");
    blow_power_ = number_of("blow_up_power");
    wave_power_ = number_of("mega_disturber_damage");
    wave_width_ = number_of("mega_disturber_kill_range");
    wave_start_ = static_cast<float>(number_of("disturber_start_scale"));
    wave_end_ = static_cast<float>(number_of("mega_disturber_end_scale"));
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

// The plus of five cells of a base that stands.
bool World::base_cell(Tile t) const {
    return std::any_of(bases_.begin(), bases_.end(), [&](const MainBase& b) {
        return b.standing && std::abs(t.x - b.at.x) + std::abs(t.y - b.at.y) <= 1;
    });
}

// How the homing missile sees (rr_soft.exe 0x419910): from cell to cell, all eight ways, round whatever stands on
// one, at most range / 200 - 2 steps.
bool World::reaches(const Robot& from, Tile to, const Tile* base) const {
    const Tile start = cell(from.x, from.y);
    const int limit = heads_[from.weapon].range / 200 - 2;
    std::vector<int> steps(grid_.flags.size(), -1);
    std::vector<Tile> queue{start};
    steps[start.y * grid_.width + start.x] = 0;
    for (size_t i = 0; i < queue.size(); ++i) {
        const Tile t = queue[i];
        if (t == to) return true;
        const int walked = steps[t.y * grid_.width + t.x];
        if (walked >= limit) continue;
        for (const int dx : {-1, 0, 1})
            for (const int dy : {-1, 0, 1}) {
                const Tile n{t.x + dx, t.y + dy};
                if (!grid_.inside(n) || steps[n.y * grid_.width + n.x] >= 0) continue;
                if (wall(n) && !(base && std::abs(n.x - base->x) + std::abs(n.y - base->y) <= 1)) continue;
                steps[n.y * grid_.width + n.x] = walked + 1;
                queue.push_back(n);
            }
    }
    return false;
}

// The line over the quarters of the cells; the cells at its two ends do not block it, nor those of the base aimed at.
bool World::in_sight(const Robot& from, float to_x, float to_y, const Tile* base) const {
    if (from.weapon == kHoming) return reaches(from, cell(to_x, to_y), base);
    int x = static_cast<int>(from.x) / 50, y = static_cast<int>(from.y) / 50;
    const int goal_x = static_cast<int>(to_x) / 50, goal_y = static_cast<int>(to_y) / 50;
    const Tile first{x / 4, y / 4}, last{goal_x / 4, goal_y / 4};
    const int dx = std::abs(goal_x - x), dy = std::abs(goal_y - y);
    const int sx = goal_x < x ? -1 : 1, sy = goal_y < y ? -1 : 1;
    const int major = std::max(dx, dy), minor = std::min(dx, dy);
    int error = 2 * minor - major;
    for (int i = 0; i <= major; ++i) {
        const Tile t{x / 4, y / 4};
        const bool target = base && std::abs(t.x - base->x) + std::abs(t.y - base->y) <= 1;
        if (t != first && t != last && !target && wall(t)) return false;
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
    r.siege = -1;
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

    // Attacking a base it walks up until the base is in range and in sight, and aims at nothing else.
    if (r.siege >= 0 && !bases_[r.siege].standing) r.siege = -1;
    if (r.siege >= 0) {
        const Tile at = bases_[r.siege].at;
        const float x = at.x * kCell + 100, y = at.y * kCell + 100;
        r.aim = -1;
        if (square(r.x, r.y, x, y) < range && in_sight(r, x, y, &at)) {
            if (r.next >= 0) stop(robot);
            const int facing = (r.heading + r.turret) & 255, want = direction(x - r.x, y - r.y);
            if (apart(facing, want) >= kAimed)
                r.turret = (turned(facing, want, head.turn) - r.heading) & 255;
            else if (r.reload == 0)
                shoot(robot, x, y, -1);
        } else if (r.next < 0 && ++r.search > 29) {
            r.search = 0;
            plan(robot, at, false);
        }
        return;
    }

    // It looks around every 20 to 39 ticks.
    if (r.look > 0) {
        --r.look;
    } else {
        r.seen.clear();
        for (size_t i = 0; i < robots_.size(); ++i) {
            const Robot& other = robots_[i];
            if (!other.dead && other.player != r.player && square(r, other) < range && in_sight(r, other.x, other.y))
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
        else if (r.reload == 0 && square(r, v) < range && in_sight(r, v.x, v.y))
            shoot(robot, v.x, v.y, r.aim);
    } else if (r.settle == 0) {
        r.turret = turned(r.turret, 0, turns);
    }
}

void World::shoot(int robot, float to_x, float to_y, int victim) {
    Robot& r = robots_[robot];
    if (r.weapon != kChainGun && r.weapon != kRockets && r.weapon != kHoming && r.weapon != kLaser &&
        r.weapon != kPulse)
        return;
    const double angle = ((r.heading + r.turret) & 255) * kHalfTurn / 128;
    const float ahead = static_cast<float>(std::cos(angle)), across = static_cast<float>(std::sin(angle));
    Shot homing{r.player,
                homing_.power,
                r.x + kHomingAhead * ahead + kHomingSide * across,
                r.y + kHomingAhead * across - kHomingSide * ahead,
                homing_.speed * ahead,
                homing_.speed * across,
                0,
                kHomingMoves,
                0,
                false,
                0,
                static_cast<size_t>(robot),
                kHoming};
    if (r.weapon == kHoming) {
        // The way over the map as it is now (0x47ce44): only what stands on a cell is in it. Without one no shot.
        const Tile from = cell(r.x, r.y), to = cell(to_x, to_y);
        Grid air = grid_;
        for (int y = 0; y < air.height; ++y)
            for (int x = 0; x < air.width; ++x) air.at({x, y}) = wall({x, y}) ? kTaken : 0;
        for (const Tile d : {Tile{0, 0}, Tile{-1, 0}, Tile{1, 0}, Tile{0, -1}, Tile{0, 1}}) {
            const Tile n{to.x + d.x, to.y + d.y};
            if (victim < 0 && air.inside(n)) air.at(n) = 0;
        }
        homing.way = from == to ? std::vector<Tile>{to} : find_path(air, kTaken, from, to);
        if (homing.way.empty()) return;
        homing.next = static_cast<int>(homing.way.size()) - 2;
        homing.heading = (r.heading + r.turret) & 255;
        if (homing.next >= 0) {
            const Tile first = homing.way[homing.next];
            homing.heading = direction(first.x * kCell + 100 - homing.x, first.y * kCell + 100 - homing.y);
        }
    }
    r.reload = heads_[r.weapon].reload;
    r.settle = kSettle;
    ++fired_[r.player];
    // The chain gun hits at once: a robot with three times its firepower, a base with its firepower.
    if (r.weapon == kChainGun) {
        r.fired = 0;
        if (victim < 0) {
            hit_base(to_x, to_y, r.player, chain_.power);
            return;
        }
        robots_[victim].struck = true;
        return hurt(victim, chain_.power * 3, static_cast<size_t>(robot));
    }
    if (r.weapon == kHoming) return shots_.push_back(std::move(homing));
    // The pulse starts in the middle of the robot and flies until something stops it (0x492570).
    if (r.weapon == kPulse) {
        shots_.push_back({r.player, pulse_.power, r.x, r.y, pulse_.speed * ahead, pulse_.speed * across, 1e9f, 1, 0,
                          true, 0, static_cast<size_t>(robot), kPulse});
        return;
    }
    // Rockets and bolts fly straight on where the head faces, two of them side by side, past the enemy by a tenth.
    const bool laser = r.weapon == kLaser;
    const Ammo& ammo = laser ? laser_ : rocket_;
    for (int i = 0; i < 2; ++i) {
        const float side = (i ? -1 : 1) * (laser ? kLaserSide : kRocketSide), lead = laser ? kLaserAhead : 0;
        const float x = r.x + lead * ahead - side * across, y = r.y + lead * across + side * ahead;
        shots_.push_back({r.player, ammo.power, x, y, ammo.speed * ahead, ammo.speed * across,
                          1.1f * std::sqrt(square(x, y, to_x, to_y)), laser ? kLaserSteps : 1,
                          laser ? kLaserDelay[i] : 0, laser, 0, static_cast<size_t>(robot), r.weapon});
    }
}

// A tick of a homing missile (rr_soft.exe 0x47d540): along its way, then straight on for a moment. It hits a base on
// the way with four fifths of its power and a robot where the tick ends.
void World::home_in(Shot& shot) {
    for (int i = 0; i < shot.steps; ++i) {
        const float x = shot.next < 0 ? 0 : shot.way[shot.next].x * kCell + 100;
        const float y = shot.next < 0 ? 0 : shot.way[shot.next].y * kCell + 100;
        if (shot.next >= 0) shot.heading = turned(shot.heading, direction(x - shot.x, y - shot.y), kHomingTurn);
        const double angle = shot.heading * kHalfTurn / 128;
        shot.dx = homing_.speed * static_cast<float>(std::cos(angle));
        shot.dy = homing_.speed * static_cast<float>(std::sin(angle));
        shot.x += shot.dx;
        shot.y += shot.dy;
        if (shot.x < 0 || shot.y < 0 || !grid_.inside(cell(shot.x, shot.y)) ||
            hit_base(shot.x, shot.y, shot.player, shot.power * 8 / 10)) {
            shot.left = -1;
            return;
        }
        if (shot.next >= 0 && square(shot.x, shot.y, x, y) < kHomingReached * kHomingReached) --shot.next;
    }
    if (shot.next < 0 && ++shot.past > kHomingPast) shot.left = -1;
}

void World::fly() {
    for (size_t s = 0; s < shots_.size(); ++s) {
        Shot& shot = shots_[s];
        if (shot.delay > 0) {
            --shot.delay;
            continue;
        }
        const auto nearest = [&] {
            int hit = -1;
            float best = kHit * kHit;
            for (size_t j = 0; j < robots_.size(); ++j) {
                const Robot& r = robots_[j];
                if (r.dead || r.player == shot.player) continue;
                const float far = square(shot.x, shot.y, r.x, r.y);
                if (far < best) best = far, hit = static_cast<int>(j);
            }
            return hit;
        };
        if (shot.weapon == kHoming) {
            home_in(shot);
            const int hit = shot.left < 0 ? -1 : nearest();
            if (hit >= 0) {
                hurt(hit, shot.power, shot.from);
                shot.left = -1;
            }
            if (shot.left < 0 && grid_.inside(cell(shot.x, shot.y)))
                blasts_.push_back({shot.x, shot.y, shot.from, false});
            ++shot.age;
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
            // A shot that comes near a base of another player hits it (rr_soft.exe 0x488e70).
            if (hit_base(shot.x, shot.y, shot.player, shot.power)) {
                shot.left = -1;
                break;
            }
            // A pulse goes through the robots, hitting each once.
            const int hit = nearest();
            const bool pulse = shot.weapon == kPulse;
            if (hit >= 0 && !(pulse && hit == shot.through)) hurt(hit, shot.power, shot.from);
            shot.through = hit;
            if ((hit >= 0 && !pulse) || (shot.walls && shot.age >= kWallAge && wall(at) && !base_cell(at)))
                shot.left = -1;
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
    if (by < robots_.size()) ++robots_[by].kills;  // a wave of a base has no shooter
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
    if (r.player == kHuman) ++losses_;
    // Every player with a base gets the funds of its robots back (0x4f4380).
    if (!bases_[r.player].standing) return;
    const Tile base = bases_[r.player].at;
    const float x = base.x * kCell, y = base.y * kCell;
    const int ticks = kSoulDelay + kSoulGrow + static_cast<int>(std::sqrt(square(r.x, r.y, x, y))) / kSoulSpeed;
    souls_.push_back({static_cast<size_t>(robot), x, y, cost(r.weapon, r.legs, r.booster), ticks});
}

// rr_soft.exe 0x41e23c: the base of another player within main_base_radius loses base_damage percent of the power. A
// stage that has less left than that blows up.
bool World::hit_base(float x, float y, int by, int power) {
    for (int i = 0; i < kPlayers; ++i) {
        MainBase& b = bases_[i];
        const float radius = static_cast<float>(base_radius_);
        if (i == by || !b.standing || square(x, y, b.at.x * kCell + 100, b.at.y * kCell + 100) >= radius * radius)
            continue;
        b.energy -= damage_ * power / 100;
        if (b.energy < 0) blow(i);
        return true;
    }
    return false;
}

// Three waves leave a stage that blows up, four the base that falls; one of them hits the other bases.
void World::blow(int player) {
    MainBase& b = bases_[player];
    const bool falls = --b.stages < 1;
    b.energy = falls ? 0 : full_energy_;
    if (falls) {
        b.standing = false;
        const Tile t = b.at;
        for (const Tile d : {Tile{0, 0}, Tile{-1, 0}, Tile{1, 0}, Tile{0, -1}, Tile{0, 1}}) {
            const Tile n{t.x + d.x, t.y + d.y};
            if (grid_.inside(n)) grid_.at(n) &= ~(occupant_[n.y * grid_.width + n.x] < 0 ? kStatic | kTaken : kStatic);
        }
    }
    // Whose wave it is (0x47bd20): in mission 15 nobody's, so it spares none, in 7 the third base counts as player 1.
    const int owner = level_ == 15 ? kPlayers : level_ == 7 && player == 2 ? 1 : player;
    const float x = b.at.x * kCell + 100, y = b.at.y * kCell + 100;
    const int waves = falls ? 4 : 3, hitting = falls ? 3 : 0;
    // ponytail: the rings are not drawn; the upgrades of the campaign that shrink or widen them come with the shop.
    for (int i = 0; i < waves; ++i) waves_.push_back({owner, x, y, 2.0f - 0.2f * i, i == hitting, wave_start_});
}

// rr_soft.exe 0x49e870: a tick of every wave. What lies in its ring is hit once a tick.
void World::surge() {
    for (size_t w = 0; w < waves_.size(); ++w) {
        Wave wave = waves_[w];  // a hit may add waves
        wave.scale += wave.speed;
        const float radius = wave.scale * wave_unit_, inner = radius - wave_width_;
        const auto reaches = [&](float x, float y) {
            const float far = square(wave.x, wave.y, x, y);
            return far >= inner * inner && far <= radius * radius;
        };
        for (int i = 0; wave.bases && i < kPlayers; ++i) {
            const float x = bases_[i].at.x * kCell + 100, y = bases_[i].at.y * kCell + 100;
            if ((wave.struck >> i & 1) == 0 && bases_[i].standing && reaches(x, y) &&
                hit_base(x, y, wave.owner, blow_power_))
                wave.struck |= 1u << i;
        }
        for (size_t i = 0; i < robots_.size(); ++i)
            if (!robots_[i].dead && robots_[i].player != wave.owner && reaches(robots_[i].x, robots_[i].y))
                hurt(static_cast<int>(i), wave_power_, static_cast<size_t>(-1));
        waves_[w] = wave;
    }
    waves_.erase(std::remove_if(waves_.begin(), waves_.end(), [&](const Wave& w) { return w.scale > wave_end_; }),
                 waves_.end());
}

// The funds that come back and the end of the mission.
void World::settle() {
    for (Soul& soul : souls_)
        if (++soul.age >= soul.ticks) funds_[robots_[soul.robot].player] += soul.refund;
    souls_.erase(std::remove_if(souls_.begin(), souls_.end(), [](const Soul& s) { return s.age >= s.ticks; }),
                 souls_.end());
    if (outcome_ != Outcome::kRunning) return;
    // rr_soft.exe 0x479a20: a player is out with neither a base nor a robot left.
    bool own = bases_[kHuman].standing, others = false;
    for (int i = 0; i < kPlayers; ++i) others |= i != kHuman && bases_[i].standing;
    for (const Robot& r : robots_)
        if (!r.dead) (r.player == kHuman ? own : others) = true;
    // Mission 1 is lost with the third robot of the player (0x47b980).
    if (!own || (level_ == 1 && losses_ > 2))
        outcome_ = Outcome::kLost;
    else if (!others)
        outcome_ = Outcome::kWon;
}

}  // namespace rr
