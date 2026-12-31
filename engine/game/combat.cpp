// The fighting of a mission: who sees whom, what the heads aim and fire, the shots, the damage and how the mission
// ends. Read from rr_soft.exe (docs/exploration.md, "Kämpfen").
// ponytail: only fifteen heads fire (0 chain gun, 1 rocket launcher, 2 homing missile, 3 mine spreader, 4 oiler,
// 5 magnet, 7 nuke, 8 laser, 9 pulse gun, 10 eraser, 11 buzzer, 12 nitrogrenade, 13 disturber, 14 holo,
// 15 infector); 6 puts up its force field (hazards.cpp).
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <stdexcept>
#include <string>

#include "assets/text.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr double kHalfTurn = 3.14159265358979323846;
// The nuke (rr_soft.exe 0x4467e0, 0x49c3c0; adjust.ini): the ticks from the shot to the blast, nuke_range,
// nuke_base_damage and its ring of nuke_start_scale to nuke_end_scale.
constexpr int kFuse = 90;
constexpr float kNukeRange = 1000, kNukeEnd = 80, kNukeGrows = 3.3f, kNukeLevel = 150;
constexpr int kNukeBaseDamage = 300, kNukeDamage = 10000;
// The disturber (0x446d10, 0x49dbf0, 0x49f330): disturb_ring_no rings disturb_ring_delay apart, each slower by
// disturb_ring_scale, grown to disturber_end_scale; disturber_kill_range, disturber_main_base_power and
// initial_malfunction_timeout. A head without the weapon bonus reaches that far (0x446e90).
constexpr int kRings = 4, kRingDelay = 10, kRingBaseDamage = 5, kDazed = 60;
constexpr float kRingSlower = 0.9f, kRingEnd = 40, kRingRange = 600, kRingLevel = 50;
constexpr int kMineBaseHit = 3;       // what a shot at a base with a mine takes off it (0x41e23c)
constexpr int kMineBlast = 10000000;  // of the mine on a robot (0x439f80)
// The bombs of a nuke with the weapon bonus: nuke_rain_horizontal_speed, -nuke_rain_vertical_speed_start, which
// nuke_vertical_acceleration takes from 1 a tick, and nuke_rain_delay.
constexpr float kBombSpeed = 15, kBombRise = 40;
constexpr int kBombWait = 40;
constexpr int kPropellerHit = 1000000;  // of any hit on a propeller under way (0x43faf0)
constexpr int kFan = 40, kFanStep = 5;  // the pulses with the weapon bonus, in 256th of a turn
constexpr int kEraserSteps = 4;         // at a near target twice as many of half the length
constexpr float kEraserSide = 50;       // eraser_spread
constexpr float kEraserArch = 100;      // eraser_vert_amplitude
constexpr float kRibbonSide = 25, kRibbonBehind = 10, kRibbonRise = 10;  // eraser_trail_spread, _displacement, _level
constexpr int kSeeSkip = 8;              // can_see_ground_skip: quarter cells before the target that do not block
constexpr int kAimed = 3;                // adjust.ini: targetting_tollerancy, the head fires within this angle
constexpr int kSettle = 10;              // after_shot_return_time
constexpr float kHit = 150;              // a shot hits a robot of another player this close
constexpr float kRocketSide = 70;        // guided_rocket_spread
constexpr int kSwingTicks = 16;          // a turn of the swing of a rocket
constexpr int kSplitTicks = 10;          // with the weapon bonus, until a rocket splits (0x47c080)
constexpr float kSplitRange = 1000;      // how far ahead the target of a rocket split off lies (0xe51224)
constexpr float kPastTarget = 1.1f;      // rockets and bolts fly past their target by a tenth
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
// The whirlwind (rr_soft.exe 0x447610, 0x4a4d00): tornado_displacement and tornado_spread of adjust.ini, whirl_radius,
// whirl_speed; what letting go takes, and how many times the way to its target it flies.
constexpr float kWhirlAhead = 100, kWhirlSide = 10, kWhirlRadius = 30;
constexpr int kWhirlSpeed = 15, kDropPower = 50, kWhirlWays = 3, kCarrySpin = 30;
// The infector (0x446ec0, 0x4a1780): how far ahead and beside the head its two projectiles start and how far beside the
// target they aim; infector_radius (the level with the weapon bonus), infector_infect_range, infector_main_base_damage.
constexpr float kInfectAhead = 100, kInfectSide = 80, kInfectAim = 40, kInfectHit = 100;
constexpr int kInfectLevel = 2, kInfectRange = 2, kInfectBaseDamage = 50, kInfectPower = 2;
constexpr float kInfectFall = 0.97f;  // of its speed toward the target in what it sinks a tick (0xe55e98)
constexpr float kCellAim = 50;        // a shot at a cell aims so far over level 0 (0x440260, 0xc2480000)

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

// The head turns one step of 256 at a time, the shorter way round.
int turned(int from, int to, int steps) {
    for (; steps > 0 && from != to; --steps)
        from = (from + (apart(to, (from - 1) & 255) < apart(to, (from + 1) & 255) ? 255 : 1)) & 255;
    return from;
}

// Where the head of a robot faces, in 256ths of a turn, and that way as a step of length 1.
struct Aim {
    int facing;
    float ahead, across;
};

Aim aim_of(const Robot& r) {
    const int facing = (r.heading + r.turret) & 255;
    const double angle = facing * kHalfTurn / 128;
    return {facing, static_cast<float>(std::cos(angle)), static_cast<float>(std::sin(angle))};
}

// The heads that fire at all.
constexpr int kFiring[] = {kChainGun, kRockets, kHoming,   kMines,         kOiler, kMagneton, kLaser,     kPulse,
                           kEraser,   kBuzzer,  kNukeHead, kDisturberHead, kHolo,  kInfector, kAlienHead, kNitro};

bool fires(int weapon) {
    return std::find(std::begin(kFiring), std::end(kFiring), weapon) != std::end(kFiring);
}

}  // namespace

// rr_soft.exe 0x4a21a0: the two outer projectiles bulge to the sides by half a sine, the more the nearer the start.
std::array<float, 2> eraser_at(const Shot& shot, float flown) {
    const float t = flown / std::max(shot.length, 1.0f), step = std::max(std::hypot(shot.dx, shot.dy), 1.0f);
    const float ux = shot.dx / step, uy = shot.dy / step;
    // The sine to the sides is that of the table of 256 the original turns with, the angle rounded; the height takes
    // the exact one (eraser_place).
    const float off = static_cast<float>(shot.side) * (shot.wide + (shot.narrow - shot.wide) * t) *
                      static_cast<float>(std::sin(std::lrint(t * 128) * kHalfTurn / 128));
    return {shot.from_x + ux * flown + uy * off, shot.from_y + uy * flown - ux * off};
}

// rr_soft.exe 0x4a21a0: the middle projectile arches up by eraser_vert_amplitude, the outer ones dip by half of it, at
// a near target (eight steps a tick) both half as much. 0x4a2420: its ribbon takes up eraser_trail_spread to the side,
// eraser_trail_displacement behind and eraser_trail_level over it.
EraserPlace eraser_place(const Shot& shot, float flown, float from, float to) {
    const float t = flown / std::max(shot.length, 1.0f), step = std::max(std::hypot(shot.dx, shot.dy), 1.0f);
    const float ax = shot.dx / step, ay = shot.dy / step;
    const float arch = (shot.side == 0 ? kEraserArch : -kEraserArch / 2) * (shot.steps > kEraserSteps ? 0.5f : 1);
    const std::array<float, 2> at = eraser_at(shot, flown);
    const float up = from + (to - from) * t + arch * static_cast<float>(std::sin(t * kHalfTurn));
    return {{at[0], at[1], up},
            {at[0] + kRibbonSide * ay - kRibbonBehind * ax, at[1] - kRibbonSide * ax - kRibbonBehind * ay,
             up + kRibbonRise}};
}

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
        const std::string where = std::string("adjust.ini: ") + key;
        return Ammo{whole_number(text.substr(power + 3), where), whole_number(text.substr(speed + 3), where)};
    };
    const auto real = [&](const char* key) { return real_number(value(key), std::string("adjust.ini: ") + key); };
    const auto whole = [&](const char* key) { return whole_number(value(key), std::string("adjust.ini: ") + key); };
    chain_ = ammo("chain_gun_params");
    rocket_ = ammo("guided_rocket");
    alien_rocket_ = ammo("alien_guided_rocket");
    alien_side_ = real("alien_rocket_spread");
    alien_fan_ = whole("alien_laser_spread");
    alien_fan_step_ = std::max(whole("alien_laser_angle_add"), 1);
    alien_delay_ = whole("alien_laser_delay");
    alien_ahead_ = real("alien_laser_disp");
    alien_reach_ = real("alien_laser_range");
    swing_ = real("guided_rocket_amplitude");
    alien_speed_ = real("alien_rocket_speed");
    alien_swing_ = real("alien_rocket_amplitude");
    alien_turn_ = whole("alien_disp_scale");
    alien_from_ = whole("alien_min_timeout");
    alien_till_ = whole("alien_max_timeot");
    shed_every_ = std::max(whole("alien_rocket_shoot_every"), 1);
    shed_spread_ = std::max(whole("alien_rocket_shoot_spread"), 1);
    shed_reach_ = real("small_alien_rocket_range");
    laser_ = ammo("laser_rocket");
    homing_ = ammo("trailed_rocket");
    pulse_ = ammo("pulsar_rocket");
    eraser_ = ammo("eraser");
    holo_ = ammo("tornado_params");
    infector_ = ammo("infector_params");
    const std::string infector = value("infector_params");
    const size_t boosted = infector.find("bhs:");
    infector_boosted_ = boosted == std::string::npos
                            ? infector_.speed
                            : whole_number(infector.substr(boosted + 4), "adjust.ini: infector_params");
    eraser_small_ = real("eraser_small_threshold");
    eraser_wide_ = real("eraser_amplitude");
    eraser_narrow_ = real("eraser_amplitude2");
    eraser_scale_ = real("eraser_small_scale");
    beam_ticks_ = whole("long_laser_duration");
    beam_every_ = std::max(1, whole("long_laser_hurt_every"));
    damage_ = whole("base_damage");
    mine_ticks_ = whole("mine_timeout");
    mine_damage_ = whole("mine_base_damage");
    full_energy_ = whole("initial_base_energy");
    recharge_speed_ = whole("recharge_speed");
    recharge_timeout_ = whole("recharger_timeout");
    base_radius_ = whole("main_base_radius");
    blow_power_ = whole("blow_up_power");
    wave_power_ = whole("mega_disturber_damage");
    wave_width_ = whole("mega_disturber_kill_range");
    wave_start_ = static_cast<float>(whole("disturber_start_scale"));
    wave_end_ = static_cast<float>(whole("mega_disturber_end_scale"));
    base_reload_ = whole("base_reload_time");
    const double energy = std::atof(value("initial_energy_base").c_str());
    for (int i = 0; i < kParts; ++i) {
        const auto head = ini_values(reflux_ini, "Head" + std::to_string(i));
        const auto legs = ini_values(reflux_ini, "Legs" + std::to_string(i));
        const auto number = [](const std::map<std::string, std::string>& values, const char* key, int otherwise) {
            const auto found = values.find(key);
            return found == values.end() ? otherwise : whole_number(found->second, std::string("reflux.ini: ") + key);
        };
        const int time = number(head, "ReloadTime", 0);
        heads_[i] = {number(head, "ShootRange", 0), time, number(head, "BoosteredReloadTime", time),
                     number(head, "TurnSpeed", 10)};
        energy_[i] = static_cast<int>(std::lround(number(legs, "InitialEnergy", 100) * energy));
    }
}

// rr_soft.exe 0x444700: twice the time of reflux.ini, seven tenths of that with the fire frequency booster.
int World::reload_time(int weapon, int booster) const {
    const Head& head = heads_.at(weapon);
    const bool quick = booster == kRateBooster || booster == kAttackBooster;
    const int ticks = head.reload * 2;
    return base_reload_ * (quick ? (ticks * 7 + 4) / 10 : ticks) / 100;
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
bool World::reaches(const Robot& from, Tile to) const {
    const Tile start = tile_of(from.x, from.y);
    // With the range booster the missile looks three steps further (0x445470).
    const int limit = heads_[from.weapon].range / 200 - 2 + (from.boosted(kRangeBooster) ? 3 : 0);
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
                if (wall(n)) continue;
                steps[n.y * grid_.width + n.x] = walked + 1;
                queue.push_back(n);
            }
    }
    return false;
}

// Whether a head sees a robot there (slot 0x3c of the heads, 0x444800). The eraser does not ask at all (0x445d70), and
// the slot of the mine spreader is always true (0x4443d0).
bool World::sees_robot(const Robot& from, float to_x, float to_y) const {
    if (from.weapon == kEraser || from.weapon == kMines) return true;
    if (from.weapon == kHoming) return reaches(from, tile_of(to_x, to_y));
    return line_free(from, to_x, to_y, 0);
}

// Whether a head sees a point of the ground, the middle of a base (slot 0x40, 0x444870). All heads share this look: it
// leaves out what is near the target. A homing missile with the weapon bonus needs none (0x445370).
bool World::sees_ground(const Robot& from, float to_x, float to_y) const {
    return (from.weapon == kHoming && from.has(kWeaponBonus)) || line_free(from, to_x, to_y, kSeeSkip);
}

// The line over the quarters of the cells without its last `skip` (rr_soft.exe 0x4188a0, 0x419350 with the skip); the
// cells at its two ends do not block it.
bool World::line_free(const Robot& from, float to_x, float to_y, int skip) const {
    int x = static_cast<int>(from.x) / 50, y = static_cast<int>(from.y) / 50;
    const int goal_x = static_cast<int>(to_x) / 50, goal_y = static_cast<int>(to_y) / 50;
    const Tile first{x / 4, y / 4}, last{goal_x / 4, goal_y / 4};
    const int dx = std::abs(goal_x - x), dy = std::abs(goal_y - y);
    const int sx = goal_x < x ? -1 : 1, sy = goal_y < y ? -1 : 1;
    const int major = std::max(dx, dy), minor = std::min(dx, dy);
    int error = 2 * minor - major;
    for (int i = 0; i <= major - skip; ++i) {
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
    r.siege = -1;
    r.search = 30;
    r.rethink = 0;
    return true;
}

// The eraser hits only what walks, or what stands on a cell beside it (rr_soft.exe 0x445d70); with the weapon bonus
// anything. The mine spreader passes over what has a mine already (0x447570).
bool World::targets(const Robot& from, const Robot& enemy) const {
    if (enemy.cloaked) return false;  // 0x4453f0
    if (from.weapon == kMines) return enemy.mine == 0;
    if (from.weapon == kInfector) return enemy.infected == 0;  // 0x447380
    if (from.weapon == kOiler) return !oiled(enemy, false);    // 0x4467a0
    if (from.weapon != kEraser || from.has(kWeaponBonus) || enemy.next >= 0) return true;
    const Tile at = tile_of(from.x, from.y), to = tile_of(enemy.x, enemy.y);
    return std::abs(at.x - to.x) <= 1 && std::abs(at.y - to.y) <= 1;
}

float World::range_of(const Robot& r) const {
    // ponytail: with the weapon bonus the original takes the range of reflux.ini and turns the enemy to its side for
    // 3000 ticks (0x49f330). No mission with rules so far gives a disturber that bonus.
    if (r.weapon == kDisturberHead) return kRingRange;
    // The range booster is worth two cells (0x444bd0). The buzzer with the weapon bonus has a range of its own, which
    // the original stretches for the defense booster where one would look for the attack booster (0x446cc0).
    const bool long_buzz = r.weapon == kBuzzer && r.has(kWeaponBonus);
    return static_cast<float>(long_buzz
                                  ? zap_range_ + (r.booster == kRangeBooster || r.booster == kDefenseBooster ? 400 : 0)
                                  : heads_[r.weapon].range + (r.boosted(kRangeBooster) ? 400 : 0));
}

// It looks around every 20 to 39 ticks.
void World::look(Robot& r) {
    if (r.look > 0) {
        --r.look;
        return;
    }
    const float range = range_of(r) * range_of(r);
    r.seen.clear();
    for (size_t i = 0; i < robots_.size(); ++i) {
        const Robot& other = robots_[i];
        if (!other.dead && other.player != r.player && square(r, other) < range && sees_robot(r, other.x, other.y))
            r.seen.push_back(static_cast<int>(i));
    }
    r.look = 20 + draw(20);
}

// The nearest enemy its head can fire at, -1 without one, and whether it could fire at that of its order.
World::Choice World::choose(const Robot& r) const {
    Choice choice;
    float best = range_of(r) * range_of(r);
    const float range = best;
    // ponytail: no code of rr_soft.exe reads this invention either. With it the weakest enemy in range comes first,
    // as the professor says, among equals the nearest.
    const bool weakest = r.player == human_ && invented(kWeakestFirst);
    int lowest = INT_MAX;
    for (const int i : r.seen) {
        if (robots_[i].dead || robots_[i].shut() || !targets(r, robots_[i])) continue;
        const float distance = square(r, robots_[i]);
        if (distance >= range) continue;
        choice.ordered |= i == r.order;
        const int hp = weakest ? robots_[i].hp : 0;
        if (choice.nearest < 0 || hp < lowest || (hp == lowest && distance < best))
            lowest = hp, best = distance, choice.nearest = i;
    }
    return choice;
}

// The head of one robot for one tick.
void World::fight(int robot) {
    Robot& r = robots_[robot];
    const Head& head = heads_[r.weapon];
    const float range = range_of(r) * range_of(r);
    if (r.reload > 0)
        --r.reload;
    else if (r.settle > 0)
        --r.settle;
    if (r.passive) return;

    // Attacking a base it walks up until the base is in range and in sight, and aims at nothing else.
    if (r.siege >= 0 && !bases_[r.siege].standing) r.siege = -1;
    if (r.siege >= 0) {
        // The code of mission A7 calls a robot off the base for one it sees, so it keeps looking there.
        // So does that of A9 and A10.
        if ((red_star(7) || red_star(9) || red_star(10) || red_star(13) || red_star(14) || red_star(15)) &&
            r.player != human_)
            look(r);
        const Tile at = bases_[r.siege].at;
        const float x = at.x * kCell + 100, y = at.y * kCell + 100;
        const bool reached = square(r.x, r.y, x, y) < range && sees_ground(r, x, y);
        // State 9 of 0x439f80: on its way it fires at whom it passes. It asks for the base only every 1 to 60 ticks.
        if (fires_in_passing() && (r.next >= 0 || !reached)) {
            look(r);
            if (++r.search > kAskForBase) {
                r.search = draw(kAskForBase);
                r.aim = reached ? -1 : choose(r).nearest;
                if (reached)
                    stop(robot);
                else if (r.next < 0)
                    plan(robot, at);
            }
            return aim_and_fire(robot);
        }
        r.aim = -1;
        if (reached) {
            if (r.next >= 0) stop(robot);
            const int facing = (r.heading + r.turret) & 255, want = direction(x - r.x, y - r.y);
            if (apart(facing, want) >= kAimed)
                r.turret = (turned(facing, want, head.turn * (r.boosted(kTurnBooster) ? 3 : 1)) - r.heading) & 255;
            else if (r.reload == 0)
                shoot(robot, x, y, -1);
        } else if (r.next < 0 && ++r.search > 29) {
            r.search = 0;
            plan(robot, at);
        }
        return;
    }

    look(r);
    const auto [nearest, ordered] = choose(r);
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
        const Tile at = tile_of(r.x, r.y), goal = tile_of(v.x, v.y);
        const bool beside = std::abs(at.x - goal.x) <= 1 && std::abs(at.y - goal.y) <= 1;
        const bool aside = r.next >= 0 && r.back >= 0;  // it is making room
        if (!aside && (r.player != human_ || r.aim != r.order) && (r.next < 0 ? !beside : r.target != goal))
            plan(robot, goal);
    }

    aim_and_fire(robot);
}

// Turns the head to the robot it aims at and fires, back to the front without one.
void World::aim_and_fire(int robot) {
    Robot& r = robots_[robot];
    // Camouflaged it opens fire only on the enemy it was sent after (0x439f80).
    if (r.cloaked && r.aim != r.order) r.aim = -1;

    const float range = range_of(r) * range_of(r);
    const int turns = heads_[r.weapon].turn * (r.boosted(kTurnBooster) ? 3 : 1);
    const int facing = (r.heading + r.turret) & 255;
    if (r.aim >= 0) {
        const Robot& v = robots_[r.aim];
        const int want = direction(v.x - r.x, v.y - r.y);
        if (apart(facing, want) >= kAimed)
            r.turret = (turned(facing, want, turns) - r.heading) & 255;
        else if (r.reload == 0 && square(r, v) < range && targets(r, v) &&
                 // A homing missile with the weapon bonus needs no look (0x4453b0).
                 ((r.weapon == kHoming && r.has(kWeaponBonus)) || sees_robot(r, v.x, v.y)))
            shoot(robot, v.x, v.y, r.aim);
    } else if (r.settle == 0) {
        r.turret = turned(r.turret, 0, turns);
    }
}

// Puts one homing missile on its way to the target. False if there is no way.
bool World::launch_homing(int robot, float to_x, float to_y, int victim) {
    const Robot& r = robots_[robot];
    const double angle = ((r.heading + r.turret) & 255) * kHalfTurn / 128;
    const float ahead = static_cast<float>(std::cos(angle)), across = static_cast<float>(std::sin(angle));
    Shot shot{r.player,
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
    // The way over the map as it is now (0x47ce44): only what stands on a cell is in it. Without one no shot.
    const Tile from = tile_of(r.x, r.y), to = tile_of(to_x, to_y);
    Grid air = grid_;
    for (int y = 0; y < air.height; ++y)
        for (int x = 0; x < air.width; ++x) air.at({x, y}) = wall({x, y}) ? kTaken : 0;
    for (const Tile d : {Tile{0, 0}, Tile{-1, 0}, Tile{1, 0}, Tile{0, -1}, Tile{0, 1}}) {
        const Tile n{to.x + d.x, to.y + d.y};
        if (victim < 0 && air.inside(n)) air.at(n) = 0;
    }
    shot.way = from == to ? std::vector<Tile>{to} : find_path(air, kTaken, from, to);
    if (shot.way.empty()) return false;
    shot.next = static_cast<int>(shot.way.size()) - 2;
    shot.heading = (r.heading + r.turret) & 255;
    if (shot.next >= 0) {
        const Tile first = shot.way[shot.next];
        shot.heading = direction(first.x * kCell + 100 - shot.x, first.y * kCell + 100 - shot.y);
    }
    shots_.push_back(std::move(shot));
    return true;
}

void World::salute(size_t robot, float x, float y) {
    Robot& r = robots_.at(robot);
    r.turret = (direction(x - r.x, y - r.y) - r.heading) & 255;
    shoot(static_cast<int>(robot), x, y, -1);
}

void World::shoot(int robot, float to_x, float to_y, int victim) {
    Robot& r = robots_[robot];
    if (!fires(r.weapon)) return;
    if (oiled(r, false) || r.shut()) return;  // in oil of others no head fires, nor on a shut cube (0x444690)
    // The nuke only sets its fuse; it goes off in detonate().
    if (r.weapon == kNukeHead) {
        if (r.fuse < 0) r.fuse = kFuse;
        return;
    }
    const bool armed = r.has(kWeaponBonus);
    if (r.weapon == kHoming && !launch_homings(robot, to_x, to_y, victim)) return;
    if (r.weapon == kMines && !lay_mine(robot, to_x, to_y, victim)) return;
    r.reload = armed ? base_reload_ * heads_[r.weapon].boosted * 2 / 100 : reload_time(r.weapon, r.booster);
    r.cloaked = false;
    r.settle = kSettle;
    r.shot_at = ticks_;
    ++fired_[r.player];
    if (r.weapon == kHoming || r.weapon == kMines) return;
    if (r.weapon == kOiler) {
        shots_.push_back(lob(robot, r.x, r.y, to_x, to_y));
        return;
    }
    if (r.weapon == kNitro) return fire_nitro(robot, to_x, to_y);
    if (r.weapon == kDisturberHead) return disturb(robot);
    if (r.weapon == kMagneton) return fire_magneton(robot, to_x, to_y, victim);
    const size_t self = static_cast<size_t>(robot);
    // The buzzer's discharge starts a moment later and lasts; the head loads only once it is over (0x49fca0, 0x444440).
    if (r.weapon == kBuzzer) {
        r.reload += zap_ticks_;
        Shot shot{r.player, zap_damage_, to_x,  to_y, 0,    0,      static_cast<float>(zap_ticks_),
                  0,        zap_delay_,  false, 0,    self, kBuzzer};
        shots_.push_back(std::move(shot));
        return;
    }
    // The chain gun hits at once: a robot with three times its firepower, a base with its firepower.
    if (r.weapon == kChainGun) {
        r.fired = 0;
        if (victim < 0) {
            hit_base(to_x, to_y, r.player, chain_.power);
            return;
        }
        robots_[victim].struck = true;
        return hurt(victim, chain_.power * 3, self);
    }
    if (r.weapon == kAlienHead) return alien_shot(robot, to_x, to_y);
    if (r.weapon == kPulse) return fire_pulse(robot);
    if (r.weapon == kHolo) return fire_holo(robot, to_x, to_y, victim);
    if (r.weapon == kInfector) return fire_infector(robot, to_x, to_y, victim);
    if (r.weapon == kEraser) return fire_eraser(robot, to_x, to_y);
    // With the weapon bonus the laser burns the spot it aimed at with two beams instead of firing (0x4902d8).
    if (r.weapon == kLaser && armed) {
        for (const int side : {-1, 1}) {
            Shot shot{r.player, laser_.power, to_x, to_y, 0, 0, 0, 0, 0, true, 0, self, kLaser};
            shot.side = side;
            shot.beam = true;
            shot.chased = victim;  // for how high the picture ends the beam
            shots_.push_back(std::move(shot));
        }
        return;
    }
    fire_pair(robot, to_x, to_y);
}

// With the weapon bonus one missile to every enemy it has listed (0x445270). False if none left.
bool World::launch_homings(int robot, float to_x, float to_y, int victim) {
    const Robot& r = robots_[robot];
    if (!r.has(kWeaponBonus) || victim < 0) return launch_homing(robot, to_x, to_y, victim);
    bool fired = false;
    for (const int i : r.seen)
        if (!robots_[i].dead && !robots_[i].cloaked) fired |= launch_homing(robot, robots_[i].x, robots_[i].y, i);
    return fired;
}

// A mine sticks to the robot aimed at, or to the base (0x447450, 0x4473e0). False if it found no place.
// ponytail: not the flying mine of the weapon bonus (0x4f3a90), no mission so far has both.
bool World::lay_mine(int robot, float to_x, float to_y, int victim) {
    if (victim < 0) return mine_base(to_x, to_y, robots_[robot].player);
    robots_[victim].mine = mine_ticks_, robots_[victim].miner = static_cast<size_t>(robot);
    return true;
}

// The magnetic head hits at once and throws what is left of the robot away from it (0x446a20); a base only takes
// magnetic_damage (0x446980).
void World::fire_magneton(int robot, float to_x, float to_y, int victim) {
    const Robot& r = robots_[robot];
    if (victim < 0) {
        hit_base(to_x, to_y, r.player, magnet_base_);
        return;
    }
    const size_t self = static_cast<size_t>(robot);
    const bool armed = r.has(kWeaponBonus);
    hear(r.x, r.y, "colision");  // 0x446b5f, beside that of the shot
    const float x = robots_[victim].x - r.x, y = robots_[victim].y - r.y;
    // The direction is that of the line between the two, their heights in it (0x496f64).
    const float down = depth(robots_[victim].x, robots_[victim].y) - depth(r.x, r.y);
    const float far = std::max(std::sqrt(x * x + y * y + down * down), 1.0f);
    hurt(victim, throw_damage_, self);
    if (!robots_[victim].dead)
        throws_.push_back(
            {static_cast<size_t>(victim), self, x / far, y / far, throw_speed_, armed, throw_climb_, throw_spin_});
}

// The pulse starts in the middle of the robot and flies until something stops it (0x492570); with the weapon bonus a
// fan of them.
void World::fire_pulse(int robot) {
    const Robot& r = robots_[robot];
    const int facing = aim_of(r).facing;
    const int fan = r.has(kWeaponBonus) ? kFan : 0;
    for (int k = -fan; k <= fan; k += kFanStep) {
        const double way = ((facing + k) & 255) * kHalfTurn / 128;
        shots_.push_back({r.player, pulse_.power, r.x, r.y, pulse_.speed * static_cast<float>(std::cos(way)),
                          pulse_.speed * static_cast<float>(std::sin(way)), 1e9f, 1, 0, true, 0,
                          static_cast<size_t>(robot), kPulse});
    }
}

// The whirlwind starts before the head; fired at a robot it follows it (0x447720), at the ground not (0x447610).
void World::fire_holo(int robot, float to_x, float to_y, int victim) {
    const Robot& r = robots_[robot];
    const Aim aim = aim_of(r);
    const float ahead = aim.ahead, across = aim.across;
    Shot shot{r.player,
              holo_.power,
              r.x + kWhirlAhead * ahead - kWhirlSide * across,
              r.y + kWhirlAhead * across + kWhirlSide * ahead,
              0,
              0,
              0,
              1,
              0,
              true,
              0,
              static_cast<size_t>(robot),
              kHolo};
    shot.from_x = shot.x;
    shot.from_y = shot.y;
    shot.length = std::max(std::sqrt(square(shot.x, shot.y, to_x, to_y)), 1.0f);
    shot.dx = holo_.speed * (to_x - shot.x) / shot.length;
    shot.dy = holo_.speed * (to_y - shot.y) / shot.length;
    shot.chased = victim;
    shots_.push_back(std::move(shot));
}

// Two projectiles that sink toward the target, no wall stops them; with the weapon bonus one side a shot. They fly on
// past it until they come under the ground or leave the map.
void World::fire_infector(int robot, float to_x, float to_y, int victim) {
    Robot& r = robots_[robot];
    const Aim aim = aim_of(r);
    const float ahead = aim.ahead, across = aim.across;
    const bool armed = r.has(kWeaponBonus);
    for (const int side : {1, -1}) {
        if (armed && side != (r.other_barrel ? 1 : -1)) continue;
        const float x = r.x + kInfectAhead * ahead - side * kInfectSide * across;
        const float y = r.y + kInfectAhead * across + side * kInfectSide * ahead;
        const float aim_x = to_x - side * kInfectAim * across, aim_y = to_y + side * kInfectAim * ahead;
        const float length = std::max(std::sqrt(square(x, y, aim_x, aim_y)), 1.0f);
        const float speed = static_cast<float>(armed ? infector_boosted_ : infector_.speed);
        Shot shot{r.player,
                  infector_.power,
                  x,
                  y,
                  speed * (aim_x - x) / length,
                  speed * (aim_y - y) / length,
                  1e9f,
                  1,
                  0,
                  false,
                  0,
                  static_cast<size_t>(robot),
                  kInfector};
        shot.side = armed ? kInfectLevel : 1;  // how ill it makes
        shot.heading = side;                   // which way its balls circle
        // Down to the robot aimed at, or to 50 over level 0 above a cell (0x440260).
        shot.z = sunk(r) - muzzle_[static_cast<size_t>(r.legs)];
        const float to = victim >= 0 ? sunk(robots_[static_cast<size_t>(victim)]) : -kCellAim;
        shot.vz = (to - shot.z) * speed * kInfectFall / length;
        shots_.push_back(std::move(shot));
    }
    if (armed) r.other_barrel = !r.other_barrel;
}

// Three projectiles from the side of the head to where the enemy is now (0x4a2fa0), no wall stops them.
void World::fire_eraser(int robot, float to_x, float to_y) {
    const Robot& r = robots_[robot];
    const Aim aim = aim_of(r);
    const float ahead = aim.ahead, across = aim.across;
    const float x = r.x + kEraserSide * across, y = r.y - kEraserSide * ahead;
    const float length = std::sqrt(square(x, y, to_x, to_y));
    const bool near = length < eraser_small_;
    // hs of "eraser" in adjust.ini a step; eraser_start_speed is overwritten with it (0x48a260).
    const float speed = static_cast<float>(eraser_.speed);
    const float per_unit = (near ? speed / 2 : speed) / std::max(length, 1.0f);
    const float bulge = near ? eraser_scale_ : 1;
    for (const int side : {1, -1, 0}) {
        Shot shot{r.player,
                  eraser_.power,
                  x,
                  y,
                  per_unit * (to_x - x),
                  per_unit * (to_y - y),
                  length,
                  near ? 2 * kEraserSteps : kEraserSteps,
                  0,
                  false,
                  0,
                  static_cast<size_t>(robot),
                  kEraser};
        shot.from_x = x;
        shot.from_y = y;
        shot.length = length;
        shot.side = side;
        shot.wide = eraser_wide_ * bulge;
        shot.narrow = eraser_narrow_ * bulge;
        shots_.push_back(std::move(shot));
    }
}

// Rockets and bolts fly straight on where the head faces, two of them side by side, past the enemy by a tenth.
void World::fire_pair(int robot, float to_x, float to_y) {
    const Robot& r = robots_[robot];
    const Aim aim = aim_of(r);
    const float ahead = aim.ahead, across = aim.across;
    const bool laser = r.weapon == kLaser;
    const Ammo& ammo = laser ? laser_ : rocket_;
    for (int i = 0; i < 2; ++i) {
        const float side = (i ? -1 : 1) * (laser ? kLaserSide : kRocketSide), lead = laser ? kLaserAhead : 0;
        const float x = r.x + lead * ahead - side * across, y = r.y + lead * across + side * ahead;
        Shot shot{r.player,
                  ammo.power,
                  x,
                  y,
                  ammo.speed * ahead,
                  ammo.speed * across,
                  kPastTarget * std::sqrt(square(x, y, to_x, to_y)),
                  laser ? kLaserSteps : 1,
                  laser ? kLaserDelay[i] : 0,
                  laser,
                  0,
                  static_cast<size_t>(robot),
                  r.weapon};
        if (!laser) {
            shot.side = i ? 1 : -1;
            shot.heading = aim.facing;
            shot.split = r.has(kWeaponBonus) ? kSplitTicks : 0;
        }
        shots_.push_back(std::move(shot));
    }
}

// The alien head (rr_soft.exe 0x4478e0): a slow rocket of its own at each side, which swings and sheds small ones
// (AlienRocket::move), and a fan of laser bolts that sweeps from one side to the other, one every alien_laser_delay
// ticks, each starting alien_laser_disp ahead. The rocket has the power of guided_rocket, the small ones that of
// alien_guided_rocket. ponytail: the bolts fly and look like those of the laser head.
void World::alien_shot(int robot, float to_x, float to_y) {
    const Robot& r = robots_[robot];
    const int facing = (r.heading + r.turret) & 255;
    const size_t self = static_cast<size_t>(robot);
    const double angle = facing * kHalfTurn / 128;
    const float ahead = static_cast<float>(std::cos(angle)), across = static_cast<float>(std::sin(angle));
    for (const int side : {1, -1}) {
        const float x = r.x + side * alien_side_ * across, y = r.y - side * alien_side_ * ahead;
        Shot shot{r.player,
                  rocket_.power,
                  x,
                  y,
                  alien_speed_ * ahead,
                  alien_speed_ * across,
                  kPastTarget * std::sqrt(square(x, y, to_x, to_y)),
                  1,
                  0,
                  false,
                  0,
                  self,
                  kRockets};
        shot.side = side;
        shot.alien = 1;
        shot.heading = facing;
        // It splits like a rocket of the launcher on the robot it hits, but has no time of its own for it (0x47bf50).
        shot.split = r.has(kWeaponBonus) ? kSplitTicks : 0;
        shots_.push_back(std::move(shot));
    }
    for (int off = -alien_fan_, k = 0; off <= alien_fan_; off += alien_fan_step_, ++k) {
        const double way = ((facing + off) & 255) * kHalfTurn / 128;
        const float c = static_cast<float>(std::cos(way)), s = static_cast<float>(std::sin(way));
        shots_.push_back({r.player, laser_.power, r.x + alien_ahead_ * c, r.y + alien_ahead_ * s, laser_.speed * c,
                          laser_.speed * s, 1.1f * alien_reach_, kLaserSteps, k * alien_delay_, true, 0, self, kLaser});
    }
}

// A tick of a homing missile (rr_soft.exe 0x47d540): along its way, then straight on for a moment. It hits a base on
// the way with four fifths of its power and a robot where the tick ends.
bool World::home_in(Shot& shot) {
    for (int i = 0; i < shot.steps; ++i) {
        const float x = shot.next < 0 ? 0 : shot.way[shot.next].x * kCell + 100;
        const float y = shot.next < 0 ? 0 : shot.way[shot.next].y * kCell + 100;
        if (shot.next >= 0) shot.heading = turned(shot.heading, direction(x - shot.x, y - shot.y), kHomingTurn);
        const double angle = shot.heading * kHalfTurn / 128;
        shot.dx = homing_.speed * static_cast<float>(std::cos(angle));
        shot.dy = homing_.speed * static_cast<float>(std::sin(angle));
        shot.x += shot.dx;
        shot.y += shot.dy;
        if (shot.x < 0 || shot.y < 0 || !grid_.inside(tile_of(shot.x, shot.y)) ||
            hit_base(shot.x, shot.y, shot.player, shot.power * 8 / 10, shot.from)) {
            shot.left = -1;
            return false;
        }
        if (shot.next >= 0 && square(shot.x, shot.y, x, y) < kHomingReached * kHomingReached) --shot.next;
    }
    if (shot.next >= 0 || ++shot.past <= kHomingPast) return false;
    shot.left = -1;
    return true;
}

// rr_soft.exe 0x47cac4: two more rockets from (x, y), turned by 15 to 46 of 256 to either side of the first, which
// flies on. They do not swing, nor split again as long as super_booster of adjust.ini is 0. One whose target lies left
// of or above the map is left out, its random number is drawn all the same.
void World::split(Shot& shot, float x, float y, std::vector<Shot>& parts) {
    shot.split = 0;
    for (const int side : {1, -1}) {
        const int heading = (shot.heading + side * (draw(32) + 15)) & 255;
        const double angle = heading * kHalfTurn / 128;
        const float ahead = static_cast<float>(std::cos(angle)), across = static_cast<float>(std::sin(angle));
        if (x + kSplitRange * ahead < 0 || y + kSplitRange * across < 0) continue;
        const float speed = static_cast<float>(rocket_.speed);
        Shot part{shot.player, shot.power, x,     y, speed * ahead, speed * across, kPastTarget * kSplitRange,
                  1,           0,          false, 0, shot.from,     shot.weapon};
        part.heading = heading;
        parts.push_back(std::move(part));
    }
}

void World::fly() {
    std::vector<Shot> parts;  // of the rockets that split: they fly from the next tick on
    for (size_t s = 0; s < shots_.size(); ++s) {
        Shot& shot = shots_[s];
        if (shot.id == 0) shot.id = ++shot_ids_;
        if (shot.delay > 0) {
            --shot.delay;
        } else if (shot.weapon == kOiler || shot.weapon == kNitro) {
            roll(shot);
        } else if (shot.weapon == kBuzzer) {
            zap(shot);
            --shot.left;
        } else if (shot.weapon == kHolo) {
            whirl(shot);
        } else if (shot.weapon == kInfector) {
            fly_infector(shot);
        } else if (shot.beam) {
            burn_beam(shot);
        } else if (shot.weapon == kHoming) {
            fly_homing(shot);
        } else {
            fly_straight(shot, parts);
        }
    }
    for (const Shot& shot : shots_)
        if (shot.left < 0 && shot.weapon == kEraser) spent_.push_back(shot);
    shots_.erase(std::remove_if(shots_.begin(), shots_.end(), [](const Shot& s) { return s.left < 0; }), shots_.end());
    std::move(parts.begin(), parts.end(), std::back_inserter(shots_));
}

// The nearest robot of another player within a hit of the shot, -1 for none.
int World::target_near(const Shot& shot) const {
    int hit = -1;
    float best = kHit * kHit;
    for (size_t j = 0; j < robots_.size(); ++j) {
        const Robot& r = robots_[j];
        if (r.dead || r.player == shot.player) continue;
        const float far = square(shot.x, shot.y, r.x, r.y);
        if (far < best) best = far, hit = static_cast<int>(j);
    }
    return hit;
}

// A base loses with every tick a projectile of the infector is near it; a robot it reaches falls ill and ends it
// (0x4a1780).
void World::fly_infector(Shot& shot) {
    shot.x += shot.dx;
    shot.y += shot.dy;
    shot.z += shot.vz;
    ++shot.age;
    const bool out = shot.x < 0 || shot.y < 0 || !grid_.inside(tile_of(shot.x, shot.y));
    // Under the ground or off the map it bursts, and still hurts in this tick.
    if (out || shot.z > depth(shot.x, shot.y)) {
        Blast blast{shot.x, shot.y, shot.from, false};
        blast.placed = true;
        blast.z = shot.z;
        blasts_.push_back(blast);
        shot.left = -1;
        if (out) return;
    }
    hit_base(shot.x, shot.y, shot.player, kInfectBaseDamage, shot.from);
    const int hit = target_near(shot);
    if (hit >= 0 && square(shot.x, shot.y, robots_[hit].x, robots_[hit].y) < kInfectHit * kInfectHit) {
        robots_[hit].infected = shot.side;
        // The fire ball is where the ball is, and as high as that says (effects.cpp).
        Blast blast{shot.x, shot.y, static_cast<size_t>(hit), false, true, true};
        blast.z = shot.z;
        blasts_.push_back(blast);
        shot.left = -1;
    }
}

// A beam of the boosted laser stands still and hurts what is there every few ticks (0x490c60).
void World::burn_beam(Shot& shot) {
    if (++shot.age % beam_every_ == 0 && !hit_base(shot.x, shot.y, shot.player, shot.power, shot.from)) {
        const int hit = target_near(shot);
        if (hit >= 0) hurt(hit, shot.power, shot.from);
    }
    if (shot.age >= beam_ticks_) shot.left = -1;
}

void World::fly_homing(Shot& shot) {
    const bool out = home_in(shot);
    const int hit = shot.left < 0 ? -1 : target_near(shot);
    if (hit >= 0) {
        hurt(hit, shot.power, shot.from);
        blasts_.push_back({robots_[hit].x, robots_[hit].y, static_cast<size_t>(hit), false, true});
        blasts_.back().weapon = kHoming;
        shot.left = -1;
    }
    if (out) {
        blasts_.push_back({shot.x, shot.y, shot.from, false});
        blasts_.back().weapon = kHoming;
    }
    ++shot.age;
}

// Rockets, bolts, pulses and the projectiles of the eraser: their steps of this tick.
void World::fly_straight(Shot& shot, std::vector<Shot>& parts) {
    const float step = std::sqrt(shot.dx * shot.dx + shot.dy * shot.dy);
    // A small rocket of the alien head has no shooter to speak of (0x47e024).
    const size_t by = shot.alien == 2 ? Blast::kNobody : shot.from;
    for (int i = 0; i < shot.steps && shot.left >= 0; ++i) {
        shot.left -= step;
        if (shot.weapon == kEraser) {
            // Past the target it comes down and bursts there, without another look for a hit (0x4a21a0).
            if (shot.left < 0) {
                blasts_.push_back({shot.x, shot.y, Blast::kNobody, false, false, false, false, false, false, true});
                break;
            }
            shot.flown = shot.length - shot.left;
            const std::array<float, 2> to = eraser_at(shot, shot.length - shot.left);
            shot.x = to[0];
            shot.y = to[1];
        } else {
            weave(shot, step, parts);
        }
        strike(shot, by, parts);
    }
    ++shot.age;
}

// The two rockets swing against each other for one turn, then fly straight (rr_soft.exe 0x47c930); the hits are tested
// where they are. On the last step, past the range, it bursts before the swing, but still splits after it.
void World::weave(Shot& shot, float step, std::vector<Shot>& parts) {
    shot.x += shot.dx;
    shot.y += shot.dy;
    float x = shot.x, y = shot.y;
    // The one of the alien head weaves later and wider, its mesh turned to the way it flies (0x47e340).
    const bool alien = shot.alien == 1;
    const int since = alien ? shot.age - alien_from_ : shot.age;
    const bool swings = alien ? since > 0 && shot.age < alien_till_ : shot.weapon == kRockets && shot.age < kSwingTicks;
    shot.yaw = 0;
    if (swings) {
        const double turn = alien ? (since * alien_turn_ & 255) * kHalfTurn / 128 : since * kHalfTurn * 2 / kSwingTicks;
        const float off = (alien ? alien_swing_ : swing_) * static_cast<float>(shot.side) / step;
        x -= off * shot.dy * static_cast<float>(std::cos(turn));
        y += off * shot.dx * static_cast<float>(std::sin(turn));
        if (alien) {
            const double way = std::atan2(y - (shot.y - shot.dy), x - (shot.x - shot.dx));
            shot.yaw = static_cast<int>(std::lrint(way * 128 / kHalfTurn - shot.heading));
        }
    }
    if (shot.left >= 0) shot.x = x, shot.y = y;
    if (alien && shot.age % shed_every_ == 0) parts.push_back(shed(shot, x, y));
    if (shot.split > 0 && !alien) {
        --shot.split;
        if (shot.split == 0) split(shot, x, y, parts);
    }
}

// Every few ticks the rocket of the alien head sheds a small one, up to half of the spread to either side.
Shot World::shed(const Shot& shot, float x, float y) {
    const int heading = (shot.heading + draw(shed_spread_) - shed_spread_ / 2) & 255;
    const double angle = heading * kHalfTurn / 128;
    const float speed = static_cast<float>(alien_rocket_.speed);
    Shot part{3,
              alien_rocket_.power,
              x,
              y,
              speed * static_cast<float>(std::cos(angle)),
              speed * static_cast<float>(std::sin(angle)),
              kPastTarget * shed_reach_,
              1,
              0,
              false,
              0,
              shot.from,
              kRockets};
    part.alien = 2;
    part.heading = heading;
    return part;
}

// What the shot meets where it is now: the edge of the map, the end of its range, a base, a robot or a wall.
void World::strike(Shot& shot, size_t by, std::vector<Shot>& parts) {
    const Tile at = tile_of(shot.x, shot.y);
    if (shot.x < 0 || shot.y < 0 || !grid_.inside(at)) {
        shot.left = -1;
    } else if (shot.left < 0 && !shot.walls) {
        // Past its range a rocket bursts, a little to the side (0x48a150, 0x489e00); a bolt just goes out.
        blasts_.push_back({shot.x, shot.y, shot.from, false});
        blasts_.back().ground = true;
    }
    if (shot.left < 0) return;
    // A shot that comes near a base of another player hits it (rr_soft.exe 0x488e70).
    if (hit_base(shot.x, shot.y, shot.player, shot.power, shot.from)) {
        shot.left = -1;
        return;
    }
    // A pulse goes through the robots, hitting each once.
    const int hit = target_near(shot);
    const bool pulse = shot.weapon == kPulse;
    if (hit >= 0 && !(pulse && hit == shot.through)) {
        hurt(hit, shot.power, by);
        // A rocket that has not split yet does so on the robot it hits (0x47bf50).
        if (shot.split > 0) split(shot, shot.x, shot.y, parts);
        // What hits a robot bursts on it (0x489fa0).
        blasts_.push_back({robots_[hit].x, robots_[hit].y, static_cast<size_t>(hit), false, true});
    }
    shot.through = hit;
    if (hit >= 0 && !pulse) shot.left = -1;
    // A bolt or pulse bursts on what stands in its way, too (0x48919e).
    if (shot.left >= 0 && shot.walls && shot.age >= kWallAge && wall(at) && !base_cell(at)) {
        shot.left = -1;
        blasts_.push_back({shot.x, shot.y, shot.from, false});
        blasts_.back().weapon = shot.weapon;
    }
}

// The whirlwind (rr_soft.exe 0x4a4d00 moves it, 0x488e70 flies it, 0x4a5080 is its hit): along the line to its target
// and on, circling. The first robot of another player it meets it takes along; it drops that one, hurt, where the robot
// could not stand, at a second robot, on a wall or at the end of its way. A base or the edge of the map only ends it.
void World::whirl(Shot& shot) {
    if (shot.carried >= 0 && robots_[shot.carried].dead) shot.carried = -1;
    if (shot.chased >= 0 && robots_[shot.chased].dead) shot.chased = -1;
    const float flown = static_cast<float>(holo_.speed * shot.age);
    float x = shot.from_x + shot.dx * shot.age, y = shot.from_y + shot.dy * shot.age;
    if (shot.chased >= 0 && shot.carried < 0) {
        x = shot.from_x + (robots_[shot.chased].x - shot.from_x) * flown / shot.length;
        y = shot.from_y + (robots_[shot.chased].y - shot.from_y) * flown / shot.length;
    }
    const double angle = (kWhirlSpeed * shot.age & 255) * kHalfTurn / 128;
    shot.x = x + kWhirlRadius * static_cast<float>(std::cos(angle));
    shot.y = y + kWhirlRadius * static_cast<float>(std::sin(angle));
    ++shot.age;
    const auto let_go = [&] {
        if (shot.carried >= 0) robots_[shot.carried].carried = false;
        shot.carried = -1;
    };
    const auto drop = [&] {
        const int robot = shot.carried;
        let_go();
        if (robot >= 0) hurt(robot, kDropPower, static_cast<size_t>(-1));
    };
    const Tile at = tile_of(shot.x, shot.y);
    if (shot.x < 0 || shot.y < 0 || !grid_.inside(at)) {
        let_go();
        shot.left = -1;
        return;
    }
    const int there = occupant_[at.y * grid_.width + at.x];
    if (shot.carried >= 0 && there >= 0 && there != shot.carried) {
        drop();
        hurt(there, shot.power, shot.from);
        shot.left = -1;
        return;
    }
    if (flown >= kWhirlWays * shot.length) {
        drop();
        shot.left = -1;
        return;
    }
    if (shot.carried >= 0) {
        Robot& r = robots_[shot.carried];
        stop(shot.carried);
        unmark(shot.carried);
        const bool stands = at == tile_of(r.x, r.y) || grid_.free(at, legs_mask(r.legs));
        if (stands) r.x = shot.x, r.y = shot.y, r.heading = (r.heading + kCarrySpin) & 255;
        mark(shot.carried);
        if (!stands) {
            drop();
            shot.left = -1;
            return;
        }
    }
    if (hit_base(shot.x, shot.y, shot.player, shot.power, shot.from)) {
        let_go();
        shot.left = -1;
        return;
    }
    int hit = -1;
    float best = kHit * kHit;
    for (size_t i = 0; i < robots_.size(); ++i) {
        const Robot& r = robots_[i];
        const float far = square(shot.x, shot.y, r.x, r.y);
        if (!r.dead && r.player != shot.player && far < best) best = far, hit = static_cast<int>(i);
    }
    if (hit >= 0 && hit != shot.through && hit != shot.carried) {
        if (shot.carried >= 0) {
            drop();
            shot.left = -1;
        } else if (!robots_[hit].carried) {
            shot.carried = hit;
            robots_[hit].carried = true;
            stop(hit);
        }
        shot.through = hit;
        hurt(hit, shot.power, shot.from);
        blasts_.push_back({robots_[hit].x, robots_[hit].y, static_cast<size_t>(hit), false, true});
        if (shot.left < 0) return;
    }
    if (shot.age >= kWallAge && wall(at) && !base_cell(at)) {
        drop();
        blasts_.push_back({shot.x, shot.y, shot.from, false});
        blasts_.back().weapon = shot.weapon;
        shot.left = -1;
    }
}

// rr_soft.exe 0x439f80: an ill robot takes a little damage every other tick and stays ill; above the first level it
// passes it on to the robots of its side around it (infector_infect_range), one level lower. adjust.ini names an
// infector_timeout which nothing reads.
void World::infect(int robot) {
    const Robot& r = robots_[robot];
    const Tile at = tile_of(r.x, r.y);
    for (int y = at.y - kInfectRange; r.infected > 1 && y <= at.y + kInfectRange; ++y)
        for (int x = at.x - kInfectRange; x <= at.x + kInfectRange; ++x) {
            if (!grid_.inside({x, y})) continue;
            const int there = occupant_[y * grid_.width + x];
            if (there >= 0 && robots_[there].player == r.player && robots_[there].infected == 0)
                robots_[there].infected = r.infected - 1;
        }
    if ((ticks_ & 1) != 0) hurt(robot, kInfectPower, static_cast<size_t>(-1));
}

void World::hurt(int robot, int power, size_t by, bool mined) {
    Robot& r = robots_[robot];
    if (r.dead || r.legs == kAlienLegs) return;  // nothing harms the alien chassis (0x43faf0, 0x43fe20)
    r.hurt_at = ticks_;
    if (r.shield > 0) return;
    // 0x43faf0: nothing but a mine or a nuke (0x43fe20) harms a cube that is folded up, a closing gate does not either.
    if (!mined && r.legs == kCubeLegs && r.morph == kFolded) return;
    // 0x43faf0: any hit brings down a propeller that is under way, through shield booster and defense bonus as well.
    if (r.legs == kPropellerLegs && (r.next >= 0 || r.stepping)) power = kPropellerHit;
    // The boosters of shooter and target, 1.3 and 0.7 as doubles in the exe: a half goes up there, down here.
    if (by < robots_.size() && robots_[by].boosted(kPowerBooster)) power = (power * 13 + 5) / 10;
    if (r.boosted(kShieldBooster)) power = (power * 7 + 4) / 10;
    // The factor 0.01 is a float in the exe: a half comes out just below it, so a rocket of 25 takes 17, not 18.
    int damage = std::max(1, static_cast<int>(std::lrint(damage_ * power * static_cast<double>(0.01f))));
    if (r.has(kDefenseBonus)) damage = std::max(1, damage / 5);  // 0x43faf0, 0x43fe20
    r.hp -= damage;
    // One with a mine or in ice is destroyed by any hit (0x43faf0, 0x43fe20).
    if (r.hp >= 0 && r.mine == 0 && r.frozen == 0) return;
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
    if (r.player == human_) ++losses_;
    // Every player with a base gets the funds of its robots back (0x4f4380).
    if (!bases_[treasury(r.player)].standing) return;
    const Tile base = bases_[treasury(r.player)].at;
    const float x = base.x * kCell, y = base.y * kCell;
    const int ticks = kSoulDelay + kSoulGrow + static_cast<int>(std::sqrt(square(r.x, r.y, x, y))) / kSoulSpeed;
    const int refund = r.unpaid ? 0 : cost(r.weapon, r.legs, r.booster);
    souls_.push_back({static_cast<size_t>(robot), x, y, refund, ticks});
}

// The player whose base the soul of a robot flies to and who gets its funds: in mission A7 those of the computer go
// to the third base (0x47bcf0).
int World::treasury(int player) const {
    return red_star(7) && player == 1 ? 2 : player;
}

// Whose robots a base builds (0x47bdb0): those of the third base join the computer before the gate in mission A7, the
// first base in Terraflux 5.
int World::joins(int builder) const {
    if (builder != 2) return builder;
    return red_star(7) ? 1 : terraflux(5) ? 0 : builder;
}

// rr_soft.exe 0x41e23c: the base of another player within main_base_radius loses base_damage percent of the power. A
// stage that has less left than that blows up. Every hit bursts where it lands, but for the beam of a force field.
bool World::hit_base(float x, float y, int by, int power, size_t from, bool field) {
    for (int i = 0; i < kPlayers; ++i) {
        MainBase& b = bases_[i];
        const float radius = static_cast<float>(base_radius_);
        if (i == by || !b.standing || square(x, y, b.at.x * kCell + 100, b.at.y * kCell + 100) >= radius * radius)
            continue;
        b.hit = ticks_;
        if (field)
            blasts_.push_back(
                {b.at.x * kCell + 100, b.at.y * kCell + 100, Blast::kNobody, false, false, false, true, true});
        else
            blasts_.push_back({x, y, from, false, false, false, true});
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
    b.energy = falls ? 0 : b.full;
    if (falls) {
        b.standing = false;
        const Tile t = b.at;
        for (const Tile d : {Tile{0, 0}, Tile{-1, 0}, Tile{1, 0}, Tile{0, -1}, Tile{0, 1}}) {
            const Tile n{t.x + d.x, t.y + d.y};
            if (grid_.inside(n)) grid_.at(n) &= ~(occupant_[n.y * grid_.width + n.x] < 0 ? kStatic | kTaken : kStatic);
        }
    }
    // Whose wave it is (0x47bd20): in mission 15 nobody's, so it spares none.
    const int owner = red_star(15) ? kPlayers : joins(player);
    const float x = b.at.x * kCell + 100, y = b.at.y * kCell + 100;
    const int waves = falls ? 4 : 3, hitting = falls ? 3 : 0;
    for (int i = 0; i < waves; ++i)
        waves_.push_back({owner, x, y, 2.0f - 0.2f * i, i == hitting, 50.0f + 5 * i, wave_start_, wave_end(owner)});
}

float World::wave_end(int owner) const {
    const float end = owner == human_ && owns(kWiderBlast) ? wave_end_ * 1.3f : wave_end_;
    return terraflux(6) ? end / 2 : end;  // 0x49e654
}

// rr_soft.exe 0x49c3c0: at once every base of another player within nuke_range takes nuke_base_damage and every robot
// of another player within it is destroyed, with the bearer. Own robots are spared. It hurts as a mine does (slot 0x20,
// 0x49c86b): a folded cube is not safe from it.
// With the weapon bonus it throws four bombs besides (nuke_rain_*), a quarter turn apart.
void World::detonate(int robot) {
    Robot& r = robots_[robot];
    const float x = r.x, y = r.y;
    const int owner = r.player;
    r.shot_at = ticks_;
    ++fired_[owner];
    if (r.has(kWeaponBonus)) {
        const int way = draw(256);
        for (int i = 0; i < 4; ++i) {
            const float angle = static_cast<float>((way + 64 * i) & 255) * static_cast<float>(kHalfTurn / 128);
            bombs_.push_back({owner, x, y, std::max(10 - depth(x, y), 10.0f), kBombSpeed * std::cos(angle),
                              kBombSpeed * std::sin(angle), kBombRise, draw(kBombWait)});
        }
    }
    blow_up(owner, x, y, static_cast<size_t>(robot));
    hurt(robot, kNukeDamage, static_cast<size_t>(-1), true);
}

void World::drop_bombs() {
    std::vector<Bomb> down;
    for (Bomb& bomb : bombs_) {
        if (bomb.wait > 0) {
            --bomb.wait;
            continue;
        }
        bomb.x += bomb.vx, bomb.y += bomb.vy, bomb.z += bomb.vz;
        bomb.vz -= 1;
        if (bomb.z <= 0) {
            down.push_back(bomb);
            bomb.wait = -1;  // gone
        }
    }
    bombs_.erase(std::remove_if(bombs_.begin(), bombs_.end(), [](const Bomb& b) { return b.wait < 0; }), bombs_.end());
    for (const Bomb& bomb : down) blow_up(bomb.owner, bomb.x, bomb.y, Blast::kNobody);
}

// Nuke::explode (0x49c3c0).
void World::blow_up(int owner, float x, float y, size_t by) {
    blasts_.push_back({x, y, by, false, false, false, false, false, true});
    waves_.push_back({owner, x, y, kNukeGrows, false, kNukeLevel, wave_start_, kNukeEnd, Wave::kNuke, 0x40FFFF});
    const auto within = [&](float to_x, float to_y) { return square(x, y, to_x, to_y) < kNukeRange * kNukeRange; };
    for (int i = 0; i < kPlayers; ++i) {
        const float base_x = bases_[i].at.x * kCell + 100, base_y = bases_[i].at.y * kCell + 100;
        if (bases_[i].standing && within(base_x, base_y)) hit_base(base_x, base_y, owner, kNukeBaseDamage);
    }
    for (size_t i = 0; i < robots_.size(); ++i)
        if (!robots_[i].dead && robots_[i].player != owner && within(robots_[i].x, robots_[i].y))
            hurt(static_cast<int>(i), kNukeDamage, static_cast<size_t>(-1), true);  // 0x49c858: attacker 0
}

// rr_soft.exe 0x49dbf0: four rings leave the head one after the other. Their light is disturb_color, or
// disturb_base_color with a base of another player within their reach.
void World::disturb(int robot) {
    const Robot& r = robots_[robot];
    uint32_t colour = 0x40FFFF;
    for (int i = 0; i < kPlayers; ++i)
        if (i != r.player && bases_[i].standing &&
            square(r.x, r.y, bases_[i].at.x * kCell + 100, bases_[i].at.y * kCell + 100) < kRingRange * kRingRange)
            colour = 0xFFFF00;
    float speed = 1;
    for (int i = 0; i < kRings; ++i, speed *= kRingSlower)
        waves_.push_back({r.player, r.x, r.y, speed, false, kRingLevel, wave_start_, kRingEnd, Wave::kDisturber, colour,
                          i * kRingDelay});
}

// rr_soft.exe 0x49f330: a ring of a disturber that is full grown. Bases of others within reach take a little damage;
// only without one the robots of others around it are held for a while (it looks at two cells each way).
void World::jam(const Wave& ring) {
    bool base = false;
    const auto within = [&](float x, float y) { return square(ring.x, ring.y, x, y) < kRingRange * kRingRange; };
    for (int i = 0; i < kPlayers; ++i) {
        const float x = bases_[i].at.x * kCell + 100, y = bases_[i].at.y * kCell + 100;
        if (bases_[i].standing && within(x, y)) base |= hit_base(x, y, ring.owner, kRingBaseDamage);
    }
    if (base) return;
    const Tile middle = tile_of(ring.x, ring.y);
    for (Robot& r : robots_) {
        const Tile at = tile_of(r.x, r.y);
        if (!r.dead && r.player != ring.owner && std::abs(at.x - middle.x) <= 2 && std::abs(at.y - middle.y) <= 2 &&
            within(r.x, r.y))
            r.dazed = kDazed;
    }
}

// rr_soft.exe 0x49e870: a tick of every wave. What lies in its ring is hit once a tick.
void World::surge() {
    for (size_t w = 0; w < waves_.size(); ++w) {
        Wave wave = waves_[w];  // a hit may add waves
        if (wave.delay > 0) {
            --waves_[w].delay;
            continue;
        }
        wave.scale += wave.speed;
        if (wave.kind != Wave::kBase) {
            waves_[w] = wave;
            if (wave.kind == Wave::kDisturber && wave.scale >= wave.end) jam(wave);
            continue;
        }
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
        const bool own = wave.owner == human_;
        int power = own && owns(kStrongerBlast) ? wave_power_ * 130 / 100 : wave_power_;
        if (terraflux(6) && !own) power /= 2;
        for (size_t i = 0; i < robots_.size(); ++i) {
            Robot& r = robots_[i];
            if (r.dead || !reaches(r.x, r.y)) continue;
            if (r.player == wave.owner) {
                if (own && owns(kHealingBlast)) r.hp = r.max_hp;
                continue;
            }
            // With the upgrade a wave leaves a robot of the player 10 points and takes those at its next tick: the
            // ring covers a robot for several.
            if (r.player == human_ && owns(kSparingBlast) && r.hp > 10)
                r.hp = 10;
            else
                hurt(static_cast<int>(i), power, static_cast<size_t>(-1));
        }
        waves_[w] = wave;
    }
    waves_.erase(std::remove_if(waves_.begin(), waves_.end(), [](const Wave& w) { return w.scale >= w.end; }),
                 waves_.end());
}

// A base takes a mine like a robot; with one on it already a shot takes a little off it instead. False if nothing was
// fired: the original does not count the laying of the mine as a shot (0x41e23c).
bool World::mine_base(float x, float y, int by) {
    const float radius = static_cast<float>(base_radius_);
    for (int i = 0; i < kPlayers; ++i) {
        MainBase& b = bases_[i];
        if (i == by || !b.standing || square(x, y, b.at.x * kCell + 100, b.at.y * kCell + 100) >= radius * radius)
            continue;
        if (b.mine > 0) return hit_base(x, y, by, kMineBaseHit);
        b.mine = mine_ticks_;
    }
    return false;
}

// Once its time is up the mine takes mine_base_damage off its base (0x41e140). One on a robot destroys it.
bool World::burn_mine(int robot) {
    Robot& r = robots_[robot];
    if (r.mine == 0) return false;
    if (--r.mine > 0) return false;
    hurt(robot, kMineBlast, r.miner, true);
    return true;
}

// The mines on the bases, and the energy a base gains once no hit has come for a while (0x41e140): the player's with
// the upgrade, the computer's in mission 14 of Red Star by its code.
void World::tick_bases() {
    for (int i = 0; i < kPlayers; ++i) {
        MainBase& b = bases_[i];
        if (b.mine > 0) {
            --b.mine;
            if (b.mine == 0 && b.standing) hit_base(b.at.x * kCell + 100, b.at.y * kCell + 100, -1, mine_damage_);
        }
        const bool grows = i == human_ ? owns(kRegeneration) : red_star(14);
        if (grows && b.standing && b.hit + recharge_timeout_ < ticks_)
            b.energy = std::min(b.energy + recharge_speed_, b.full);
    }
}

// The funds that come back and the end of the mission.
void World::settle() {
    for (Soul& soul : souls_)
        if (++soul.age >= soul.ticks) funds_[treasury(robots_[soul.robot].player)] += soul.refund;
    souls_.erase(std::remove_if(souls_.begin(), souls_.end(), [](const Soul& s) { return s.age >= s.ticks; }),
                 souls_.end());
    if (outcome_ != Outcome::kRunning || level_ == 0) return;  // the credits never end by the robots
    // rr_soft.exe 0x479a20: a player is out with neither a base nor a robot left.
    bool own = bases_[human_].standing, others = false;
    for (int i = 0; i < kPlayers; ++i) others |= i != human_ && bases_[i].standing;
    for (const Robot& r : robots_)
        if (!r.dead) (r.player == human_ ? own : others) = true;
    // The first question of the original. The robots left do not count (0x47b980).
    if (terraflux(2) && !bases_[0].standing) return decide(Outcome::kWon);
    // Terraflux 3 is lost with the base, whatever robots the human has left.
    if (terraflux(3) && !bases_[human_].standing) return decide(Outcome::kLost);
    // Mission 1 is lost with the third robot of the player, that of Terraflux with the second (0x47b980).
    if (!own || (red_star(1) && losses_ > 2) || (terraflux(1) && losses_ > 1))
        outcome_ = Outcome::kLost;
    else if (!others && !red_star(16))  // there the way to the super weapon decides (0x479a20)
        outcome_ = Outcome::kWon;
}

}  // namespace rr
