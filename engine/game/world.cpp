#include "game/world.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/text.h"
#include "game/storm_drain.h"

namespace rr {
namespace {

constexpr double kHalfTurn = 3.14159265358979323846;
// The cube (rr_soft.exe 0x44c5e0) takes 30 ticks to roll into the next cell.
constexpr int kRollTicks = 30;
constexpr int kLiquidBall = 14;  // frames between the fire balls of a robot in acid or water (0x439f80)
constexpr float kClimb = 5;      // of a jet pack in a tick, and how close to its height it walks
// What lies beside a cell, the cells the arms of an unfolded cube take.
constexpr Tile kSides[4] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
// The teleporter (rr_soft.exe 0x44df00): it is gone for 90 ticks, stands on the new cell for 90 more.
constexpr int kTeleportJump = 90, kTeleportEnd = 180;

// The bonuses of Red Star 3, set by its code (0x4f76d0).
struct Lying {
    int bonus;
    Tile at;
};
constexpr Lying kBonuses3[9] = {{kDefenseBonus, {7, 7}},  {kDefenseBonus, {20, 6}}, {kDefenseBonus, {17, 6}},
                                {kDefenseBonus, {7, 14}}, {kWeaponBonus, {35, 2}},  {kWeaponBonus, {33, 28}},
                                {kWeaponBonus, {27, 28}}, {kWeaponBonus, {33, 22}}, {kWeaponBonus, {27, 22}}};

constexpr int kSnailFrames = 87, kSnailStart = 32, kSnailEnd = 54;

// The cells around a base on which a built robot appears, one of them by the random number of the logic.
constexpr Tile kSpawns[16] = {{-2, -2}, {-1, -2}, {0, -2}, {1, -2}, {2, -2}, {2, -1}, {2, 0},  {2, 1},
                              {2, 2},   {1, 2},   {0, 2},  {-1, 2}, {-2, 2}, {-2, 1}, {-2, 0}, {-2, -1}};

// What the missions give, set by code in rr_soft.exe (table 0x52f4f0, docs/exploration.md): the funds of the players
// and the heads and legs offered, a '+' for each of the eight parts of the side.
struct Setup {
    const char *weapons, *legs;
    int funds[kPlayers];
};
constexpr Setup kRedStar[16] = {
    {"++------", "+-------", {1600, 1600}},
    {"+++-----", "+-------", {1500, 2300}},
    {"+++-----", "+--+----", {1600, 3000}},
    {"++++----", "+--+----", {1600, 1600}},
    {"++++-+--", "++-+----", {2400, 3000}},
    {"++++-+--", "++-+----", {550, 3000}},
    {"++++-+--", "++-++---", {1600, 1600, 2000}},
    {"++++++--", "++-++---", {1600, 1600}},
    {"++++++--", "++-+----", {5000, 1600}},
    {"+++++++-", "++-+++--", {2400, 5000, 1600, 1600}},
    {"+++++++-", "++-+++--", {2400, 1600, 1600, 1600}},
    {"+++++++-", "++-+++--", {5000, 2000, 2000, 2000}},
    {"++++++++", "++++++-+", {3900, 5000, 3000, 3000}},
    {"++++++++", "++++++++", {3000, 15000, 3000, 3000}},
    {"++++++++", "++++++++", {3500, 15000, 3000, 3000}},
    {"++++++++", "++++++++", {5000, 5000}},
};
// The second row of that table, from entry 20 on (docs/terraflux.md). The human is player 1.
constexpr Setup kTerraflux[16] = {
    {"+-+-----", "+-------", {1600, 2350}},
    {"++------", "+-------", {5000, 3000}},
    {"+++-----", "+--+----", {1600, 2200}},
    {"++-+----", "+--+----", {5000, 2700}},
    {"++-++---", "++-+----", {10000, 2500, 10000}},
    {"++-+----", "++-++---", {5000, 550}},
    {"++-+++--", "++-++---", {5000, 3000, 3000, 3000}},
    {"--++-+--", "---++---", {9999, 2000, 3000, 3000}},
    {"++++++--", "++-+----", {5000, 2800, 3000, 3000}},
    {"++++++--", "++-+----", {9000, 5000, 3000, 3000}},
    {"++++++--", "++-+----", {5000, 5000, 3000, 3000}},
    {"++++++--", "++-+----", {5000, 1600}},
    {"++++++-+", "+----++-", {5000, 2500, 3000, 3000}},
    {"++++++-+", "+-++++--", {5000, 1550, 3000, 3000}},
    {"++++++++", "++++++++", {15000, 4200, 3000, 3000}},
    {"++++++++", "++++++++", {5000, 5000}},
};

// Mark n stands for part n of Red Star and part 8 + n of Terraflux (level1.ini, [HeadsLegs]).
uint32_t offered(const char* marks, int side) {
    uint32_t bits = 0;
    for (int i = 0; marks[i]; ++i) bits |= (marks[i] == '+' ? 1u : 0u) << (i + 8 * side);
    return bits;
}

// The cells a robot takes: the one it stands on, or the three of its step.
std::array<Tile, 3> cells_of(const Robot& robot) {
    if (robot.stepping) return robot.step;
    const Tile at = tile_of(robot.x, robot.y);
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
    return whole_number(found->second, where + ": " + key);
}

}  // namespace

// The masks the constructors of the leg classes set, in the order of the Class entries of reflux.ini.
uint32_t legs_mask(int legs) {
    static constexpr uint32_t kMasks[kParts] = {
        0x1938001,  // 2 legs B
        0x1920001,  // 4 legs: wades up to depth 2
        0x1930021,  // kangaroo
        0x1938001,  // caterpillar
        0x1938001,  // 4 tires
        0x0900001,  // amphibian: any water
        0x2400000,  // propeller: over everything but robots
        0x1938001,  // snail
        0x1938001,  // 2 legs A
        0x1938001,  // teleport
        0xb538000,  // jet pack: over all but high obstacles
        0x1938001,  // spider
        0x1938001,  // jet car
        0x0900001,  // hovercraft
        0x2400000,  // antigrav
        0x1938001,  // cube
        0x1938001,  // alien
    };
    return kMasks[legs];
}

Reach reach_of(int legs) {
    return legs == kKangaroo ? Reach::kHop : legs == kTeleporter ? Reach::kTeleport : Reach::kWalk;
}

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

World::World(const PakSet& paks, int side, int level, const Purchases& bought)
    : bought_(bought), side_(side), level_(level), human_(side) {
    // What a mission gives is set by code in the original, not by its data.
    // Level 0 of Red Star is the stage of the credits, maps/credits: no base and no rules.
    const bool storm_drain = side == kStormDrainSide && level == kStormDrainLevel;
    if (!storm_drain && (side < 0 || side > 1 || level < side || level > 16))
        throw std::runtime_error("no such mission");
    constexpr Setup kStage{"--------", "--------", {}};
    constexpr Setup kStormDrain{"++------", "+---+---", {0, 3200}};
    const Setup& setup = storm_drain  ? kStormDrain
                         : level == 0 ? kStage
                                      : (side == 0 ? kRedStar : kTerraflux)[level - 1];
    std::copy(std::begin(setup.funds), std::end(setup.funds), funds_.begin());
    weapons_ = offered(setup.weapons, side);
    legs_ = offered(setup.legs, side);

    rules_ = parse_production_rules(paks.read("reflux.ini"), paks.read("adjust.ini"));
    const std::map<std::string, std::string> adjust_ini = ini_values(paks.read("adjust.ini"));
    hop_.frames = number(adjust_ini, "kangaroo_frame_count", "adjust.ini");
    hop_.start = number(adjust_ini, "kangaroo_start", "adjust.ini");
    hop_.end = number(adjust_ini, "kangaroo_end", "adjust.ini");
    hop_.dust = number(adjust_ini, "kangaroo_dust_start_frame", "adjust.ini");
    cube_pause_ = number(adjust_ini, "initial_cubek_timeout", "adjust.ini");
    release_timeout_ = number(adjust_ini, "a11_release_timeout", "adjust.ini");
    jet_height_ = number(adjust_ini, "jetpack_height", "adjust.ini");
    propeller_height_ = static_cast<float>(number(adjust_ini, "propeller_height", "adjust.ini"));
    propeller_flight_ = static_cast<float>(-number(adjust_ini, "propeller_fly_height", "adjust.ini"));
    const std::vector<uint8_t> reflux = paks.read("reflux.ini");
    for (int i = 0; i < kParts; ++i) {
        const auto values = ini_values(reflux, "Legs" + std::to_string(i));
        const auto speed = values.find("WalkSpeed"), turn = values.find("TurnSpeed");
        // The defaults of the original.
        walk_speed_[i] = speed == values.end() ? 3.0f : real_number(speed->second, "reflux.ini: WalkSpeed");
        turn_speed_[i] = turn == values.end() ? 10 : whole_number(turn->second, "reflux.ini: TurnSpeed");
    }
    const std::string letter = side == 0 ? "a-" : "b-";
    const std::string name = storm_drain  ? "storm-drain"
                             : level == 0 ? "credits"
                                          : letter + (level < 10 ? "0" : "") + std::to_string(level);
    const std::vector<Base> bases =
        storm_drain ? storm_drain_bases() : parse_lgd(paks.read("maps/" + name + "/" + name + ".lgd"));
    const Map map = storm_drain ? storm_drain_map() : load_map(paks, name);
    grid_ = load_grid(paks, map, bases);
    occupant_.assign(grid_.flags.size(), -1);
    load_gates(paks, map);
    if (red_star(3))
        for (const Lying& b : kBonuses3) drop_bonus(b.bonus, b.at);
    load_combat(reflux, paks.read("adjust.ini"));
    load_hazards(reflux, paks.read("adjust.ini"));
    load_track(map, paks.read("adjust.ini"));
    levels_.reserve(map.field.cells.size());
    for (const Cell& cell : map.field.cells) levels_.push_back(cell.level);
    // The energy and stages of the .lgd are overwritten as the original does (0x410d34): every base starts full.
    for (int i = 0; i < kPlayers && i < static_cast<int>(bases.size()); ++i) {
        // ponytail: no code of rr_soft.exe reads the base energy upgrade, the professor sells nothing with it. It does
        // here what he says.
        const int full = i == human_ && owns(kBaseEnergy) ? full_energy_ * 11 / 10 : full_energy_;
        bases_[i] = {
            {static_cast<int>(bases[i].x / kCell), static_cast<int>(bases[i].y / kCell)}, bases[i].state != 0, 3, full};
        bases_[i].full = full;
        if (bases_[i].standing && !grid_.inside(bases_[i].at))
            throw std::runtime_error(name + ".lgd: base off the map");
        if (level == 0) bases_[i].standing = false;
        // The code of the last mission takes the computer's base away (0x5166b0), which lies where the own one does.
        if (level == 16 && i == 1 - human_) bases_[i].standing = false;
    }
    // The code of some missions takes two stages: of the computer's base in Red Star 5 and Terraflux 11 (0x50b370) and
    // 12 (0x50d3c0), of both in mission 6 of either side (0x4f9d20, 0x507230).
    if (red_star(5) || level == 6) bases_[1].stages = 1;
    if (storm_drain) bases_[0].stages = 1;
    if (level == 6 || terraflux(11) || terraflux(12)) bases_[0].stages = 1;
    // The ring of the wave is as wide as its model, which the original loads at a tenth.
    for (const MeshObject& part : load_model(paks, "effect/disturb.msh").objects)
        for (const MeshVertex& v : part.vertices) wave_unit_ = std::max(wave_unit_, v.x * 0.1f);
    for (const StartRobot& r : map.robots) {
        const auto below = [](int value, int count) { return value >= 0 && value < count; };
        if (!below(r[2], kPlayers) || !below(r[3], kParts) || !below(r[4], kParts) || !below(r[5] + 1, kBoosters + 1))
            throw std::runtime_error(name + ".ir: a robot of unknown parts");
        add({r[2], r[3], r[4], r[5], (static_cast<float>(r[0]) + 0.5f) * kCell,
             (static_cast<float>(r[1]) + 0.5f) * kCell});
    }
    set_the_stage();
    // Only what a base builds has a price (0x4b1e90).
    for (Robot& r : robots_) r.unpaid = true;
    // 0x4f9d20: the computer of mission A6 lets its first 80 thinks pass.
    if (red_star(6)) waits_ = 80;
}

bool World::offers_weapon(int weapon) const {
    return weapon >= 0 && weapon < kParts && (weapons_ >> weapon & 1) != 0;
}

bool World::offers_legs(int legs) const {
    return legs >= 0 && legs < kParts && (legs_ >> legs & 1) != 0;
}

bool World::order(int player, int weapon, int legs, int booster) {
    if (!offers_weapon(weapon) || !offers_legs(legs)) return false;
    // Mission 3 allows one kind of robot: the first order fixes it, paid or not.
    if (player == human_ && red_star(3)) {
        const std::pair<int, int> kind{weapon, legs};
        if (choice_.first >= 0 && choice_ != kind) return false;
        choice_ = kind;
    }
    return enqueue(player, weapon, legs, booster);
}

// rr_soft.exe 0x4b1c64. The computer is not held to what the mission offers.
int World::cost(int weapon, int legs, int booster) const {
    constexpr std::array<int, kBoosters> kExtra{50, 50, 50, 50, 50, 50, 300, 150, 150};
    const int price = rules_.cost(weapon, legs) + (booster < 0 ? 0 : kExtra.at(booster));
    // 0x4b1c64 asks for no player here.
    return owns(kCheaperProduction) ? price * 9 / 10 : price;
}

// rr_soft.exe 0x4b1d5c. It compares its mission variable (0xbccc24) with 9, 13 and 14, but that one counts from 0.
int World::build_time(int player, int price) const {
    const int ticks = rules_.ticks(price);
    if (player == human_) return owns(kFasterProduction) ? ticks * 9 / 10 : ticks;
    if (red_star(10)) return ticks / 3;
    return red_star(14) || red_star(15) ? ticks * 6 / 10 : ticks;
}

bool World::enqueue(int player, int weapon, int legs, int booster) {
    const int price = cost(weapon, legs, booster);
    if (!bases_.at(player).standing || price > funds_.at(player)) return false;
    funds_[player] -= price;
    orders_[player].push_back({weapon, legs, build_time(player, price), booster});
    return true;
}

void World::tick() {
    constexpr int kFlashTicks = 35;  // adjust.ini: shooting_frames_no
    ++ticks_;
    blasts_.clear();
    spent_.clear();
    pickups_.clear();
    for (Robot& r : robots_) {
        r.struck = false;
        if (r.fired < 0) continue;
        ++r.fired;
        if (r.fired >= kFlashTicks) r.fired = -1;
    }
    for (int player = 0; player < kPlayers; ++player) {
        std::deque<Order>& queue = orders_[player];
        if (!bases_[player].standing) queue.clear();
        if (queue.empty()) continue;
        if (queue.front().ticks_left > 0) --queue.front().ticks_left;
        if (queue.front().ticks_left == 0) spawn(player);
    }
    for (Puddle& p : puddles_) --p.left, ++p.age;
    puddles_.erase(std::remove_if(puddles_.begin(), puddles_.end(), [](const Puddle& p) { return p.left <= 0; }),
                   puddles_.end());
    blow_fans();
    // The newest robot first, as in the list of the original.
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i)
        // With the speed bonus its whole tick runs four times (0x439f80).
        for (int n = robots_[i].has(kSpeedBonus) ? 4 : 1; n > 0 && !robots_[i].dead; --n) update(i);
    drive_cars();
    if (red_star(16)) work_alien_switches();
    move_gates();
    fling();
    fly();
    tick_ice();
    drop_bombs();
    burn_fields();
    blow_winds();
    tick_bases();
    surge();
    // The original thinks once in a turn of five ticks and draws a number after it (0x479a20, 0x478d94).
    // ponytail: only from Terraflux 2 on. The missions built before think in every tick and draw nothing, which their
    // tests hold on to.
    constexpr int kTurn = 5;
    if (side_ == 0 || level_ < 2) {
        think();
    } else if (ticks_ % kTurn == 0) {
        think();
        draw(1);
    }
    settle();
}

void World::drop_bonus(int bonus, Tile at) {
    uint32_t& flags = grid_.at(at);
    flags = (flags & ~kBonusMask) | (static_cast<uint32_t>(bonus) << kBonusShift);
}

void World::update(int robot) {
    if (robots_[robot].carried) return;  // a whirlwind has it (0x439f80)
    // 0x439fc5: in ice it does nothing at all, the water and its mine wait as well.
    if (robots_[robot].frozen > 0) {
        --robots_[robot].frozen;
        return;
    }
    if (burn_mine(robot)) return;
    Robot& self = robots_[robot];
    if (self.shield > 0) --self.shield;
    // 0x439f80: the self repair of the player's robots, 1800 ticks after the last hit.
    if (self.player == human_ && invented(kSelfRepair) && ticks_ > self.hurt_at + 1800)
        self.hp = std::min(self.hp + 20, self.max_hp);
    pick_up(robot);
    // A kangaroo in the air is over the water and acid it jumps across.
    const bool flying =
        self.stepping && reach_of(self.legs) == Reach::kHop && self.hop >= hop_.start && self.hop < hop_.end;
    if (!flying && soaks(self)) {
        // With it goes a fire ball over the ground under it, every 14th frame (0x439f80).
        if (ticks_ % kLiquidBall == 0) {
            Blast blast{self.x, self.y, static_cast<size_t>(robot), false};
            blast.placed = true;
            blast.z = depth(self.x, self.y);
            blasts_.push_back(blast);
        }
        return hurt(robot, acid_damage_, static_cast<size_t>(-1));
    }
    if (self.weapon == kForceField) link(robot);
    // 0x439f80: strong oil holds a robot altogether, its head spins and it takes a little damage.
    if (oiled(self, true)) {
        self.turret = draw(256);
        if ((ticks_ & 31) == 0) hurt(robot, 5, static_cast<size_t>(-1));
        return;
    }
    // Held by a disturber it does nothing else, nor does a nuke whose fuse burns.
    if (self.dazed > 0) {
        --self.dazed;
        self.turret = draw(256);
        return;
    }
    if (self.fuse > 0) {
        if (--self.fuse == 0) detonate(robot);
        return;
    }
    if (self.infected > 0) {
        infect(robot);
        if (robots_[robot].dead) return;
    }
    walk(robot);
    Robot& r = robots_[robot];
    if (flies(r.legs)) soar(r);
    // The timer of an order runs only while the robot is under way.
    if (r.next < 0) r.rethink = 0;
    // A hop, a teleport or a roll is not broken off by it.
    if (r.rethink > 0 && !(r.stepping && (reach_of(r.legs) != Reach::kWalk || r.legs == kCubeLegs))) {
        --r.rethink;
        if (r.rethink == 0 && !plan(robot, r.target)) stop(robot);
    }
    // adjust.ini: initial_return_timeout 150, try_return_below 30
    if (r.next < 0 && r.back >= 0) {
        --r.back;
        if (r.back < 30) go_back(robot);
    }
    transform(robot);
    fight(robot);
}

// rr_soft.exe 0x44c790: a cube that has a way folds up, one that stands unfolds, a step of the counter a tick. It
// begins to unfold only with the four cells beside it free.
void World::transform(int robot) {
    Robot& r = robots_[robot];
    const int to = r.next < 0 ? 0 : kFolded;
    if (r.legs != kCubeLegs || r.morph == to) return;
    if (r.morph == kFolded && !r.stepping) {
        const Tile at = tile_of(r.x, r.y);
        for (const Tile d : kSides) {
            const Tile n{at.x + d.x, at.y + d.y};
            if (!grid_.inside(n) || !grid_.free(n, legs_mask(r.legs))) return;
        }
    }
    unmark(robot);
    r.morph += to > r.morph ? 1 : -1;
    mark(robot);
}

// rr_soft.exe 0x492160: a robot takes the bonus of the cell it is on, unless it has that one already. It does not
// ask that of the intelligence bonus.
void World::pick_up(int robot) {
    Robot& r = robots_[robot];
    uint32_t& flags = grid_.at(tile_of(r.x, r.y));
    const int bonus = static_cast<int>((flags & kBonusMask) >> kBonusShift);
    if (bonus == 0 || (bonus != kIntelligenceBonus && r.has(bonus))) return;
    pickups_.push_back({static_cast<size_t>(robot), bonus});
    r.bonuses |= 1 << bonus;
    if (bonus != kIntelligenceBonus) flags &= ~kBonusMask;  // the original leaves that one lying
}

void World::add(const Robot& robot) {
    robots_.push_back(robot);
    robots_.back().hp = robots_.back().max_hp = energy_.at(robot.legs);
    robots_.back().born = ticks_;
    robots_.back().start = tile_of(robot.x, robot.y);
    robots_.back().hover = 10 - depth(robot.x, robot.y);
    // 0x439b6a: what the player gets built is invulnerable at first.
    if (robot.player == human_ && invented(kShieldedStart)) robots_.back().shield = 300;
    mark(static_cast<int>(robots_.size()) - 1);
}

size_t World::place(int player, int weapon, int legs, Tile at, int booster) {
    add({player, weapon, legs, booster, at.x * kCell + 100, at.y * kCell + 100});
    robots_.back().cloaked = booster == kCloakBooster;
    return robots_.size() - 1;
}

// rr_soft.exe 0x44e530 and 0x44e320: a jet pack flies jetpack_height above the ground or the obstacle below it. With a
// step it makes for the higher of the two cells, never lower than over level 0.
float World::below(float x, float y) const {
    const auto middle = [](float v) {
        const long quarter = std::lrint(v) / 50;
        return static_cast<float>(quarter * 50 + 25);
    };
    const float ground = -depth(middle(x), middle(y));
    const Tile cell{static_cast<int>(x / kCell), static_cast<int>(y / kCell)};
    return (grid_.at(cell) & kStatic) != 0 ? std::max(ground, grid_.top(x, y)) : ground;
}

// It climbs or sinks 5 a tick and no closer than that; only standing does it follow what is below it. Propeller and
// antigrav stand propeller_height over the higher of ground and obstacle (0x44daa0).
void World::soar(Robot& r) {
    if (r.next < 0 && !r.stepping)
        r.hover_to = r.legs == kJetPack ? below(r.x, r.y) + static_cast<float>(jet_height_)
                                        : std::max(below(r.x, r.y), grid_.top(r.x, r.y)) + propeller_height_;
    if (r.hover < r.hover_to - kClimb)
        r.hover += kClimb;
    else if (r.hover > r.hover_to + kClimb)
        r.hover -= kClimb;
}

// If the cell drawn is taken, the robot waits for the next tick and another draw.
void World::spawn(int player) {
    const Tile d = kSpawns[draw(16)];
    const Tile at{bases_[player].at.x + d.x, bases_[player].at.y + d.y};
    const Order& order = orders_[player].front();
    if (!grid_.inside(at) || !grid_.free(at, legs_mask(order.legs))) return;
    const size_t built = place(player, order.weapon, order.legs, at, order.booster);
    robots_[built].player = joins(player);
    robots_[built].maker = player;
    orders_[player].pop_front();
}

// The cells of the robot, and those beside it while a cube is not folded (rr_soft.exe 0x44cce0).
void World::mark(int robot) {
    for (const Tile t : cells_of(robots_[robot])) {
        grid_.at(t) |= kTaken | kRobot;
        occupant_[t.y * grid_.width + t.x] = robot;
    }
    if (robots_[robot].morph == kFolded) return;
    for (const Tile d : kSides) {
        const Tile at = tile_of(robots_[robot].x, robots_[robot].y), n{at.x + d.x, at.y + d.y};
        if (!grid_.inside(n)) continue;
        grid_.at(n) |= kTaken | kRobot;
        int& there = occupant_[n.y * grid_.width + n.x];
        if (there < 0) there = robot;
    }
}

void World::unmark(int robot) {
    const auto leave = [&](Tile t) {
        int& there = occupant_[t.y * grid_.width + t.x];
        if (there != robot) return;
        there = -1;
        grid_.at(t) &= ~(grid_.at(t) & kStatic ? kRobot : kRobot | kTaken);
    };
    for (const Tile t : cells_of(robots_[robot])) leave(t);
    if (robots_[robot].morph == kFolded) return;
    for (const Tile d : kSides) {
        const Tile at = tile_of(robots_[robot].x, robots_[robot].y), n{at.x + d.x, at.y + d.y};
        if (grid_.inside(n)) leave(n);
    }
}

// Ends the walk where the robot is.
void World::stop(int robot) {
    Robot& r = robots_[robot];
    unmark(robot);
    // ponytail: the original finishes a hop, a teleport or a roll first; here it ends at once on the cell it goes to.
    const Reach reach = reach_of(r.legs);
    if (r.stepping && r.hop > 0 &&
        (reach == Reach::kHop || r.legs == kCubeLegs || (reach == Reach::kTeleport && r.hop >= kTeleportJump))) {
        r.x = r.step[2].x * kCell + 100;
        r.y = r.step[2].y * kCell + 100;
    }
    r.hop = 0;
    robots_[robot].stepping = false;
    robots_[robot].next = -1;
    mark(robot);
}

bool World::move(size_t robot, Tile to) {
    if (robot >= robots_.size() || robots_[robot].dead || !grid_.inside(to)) return false;
    robots_[robot].order = -1;
    robots_[robot].siege = -1;
    // rr_soft.exe 0x478d94: a move order on or beside the base of another player attacks that base.
    Tile goal = to;
    for (int i = 0; i < kPlayers; ++i) {
        const MainBase& b = bases_[i];
        if (i == robots_[robot].player || !b.standing || std::abs(to.x - b.at.x) > 1 || std::abs(to.y - b.at.y) > 1)
            continue;
        robots_[robot].siege = i;
        goal = b.at;
    }
    // The search of the player's order takes no notice of robots; the walk goes round them. A second later the
    // original searches the way once more.
    robots_[robot].rethink = 60;
    if (robots_[robot].siege >= 0 && fires_in_passing()) robots_[robot].search = kAskForBase, robots_[robot].aim = -1;
    if (plan(static_cast<int>(robot), goal)) return true;
    stop(static_cast<int>(robot));
    return robots_[robot].siege >= 0;  // it may be in range already
}

// The attack order the code of a mission gives, for the base of the robot's own player as well (0x440260). Unlike an
// order of the player it does not look for the way once more after a second.
void World::besiege(int robot, int player) {
    Robot& r = robots_[robot];
    r.order = -1;
    r.siege = player;
    r.rethink = 0;
    if (fires_in_passing()) r.search = kAskForBase, r.aim = -1;
    if (!plan(robot, bases_[player].at)) stop(robot);
}

// Searches the way to `to`, or to the free cell nearest to it. Only the search for a way round the robot that blocks
// takes notice of robots. On failure the old way is left as it was.
bool World::plan(int robot, Tile to, bool avoid_robots) {
    Robot& r = robots_[robot];
    const uint32_t mask = legs_mask(r.legs);
    r.target = to;
    r.back = -1;
    if (r.stepping) stop(robot);
    unmark(robot);
    const Tile here = tile_of(r.x, r.y);
    // Of the free cells on a ring the original takes the one with the fewest steps along the axes to the robot
    // (0x449940 hands its cell to 0x4490fc), not to the goal. ponytail: only from Terraflux 3 on. The missions built
    // before were compared and are won with the other choice.
    const Tile near_to = side_ == 1 && level_ >= 3 ? here : to;
    std::vector<Tile> route;
    // Without a way to the free cell found, the original looks again on wider rings only.
    for (int first = 1; first < 10 && route.empty(); ++first) {
        Tile goal = to;
        bool found = grid_.free(to, mask);
        // Rings around the cell up to nine cells wide: the free one with the fewest steps, rows first.
        for (int ring = first; !found && ring < 10; ++ring) {  // adjust.ini: seek_if_occupied_range
            int best = INT_MAX;
            const auto take = [&](int x, int y, bool equal) {
                const int far = std::abs(x - near_to.x) + std::abs(y - near_to.y);
                if (!grid_.inside({x, y}) || !grid_.free({x, y}, mask) || far > best || (far == best && !equal)) return;
                best = far;
                goal = {x, y};
                found = true;
            };
            for (const int y : {to.y - ring, to.y + ring})
                for (int x = to.x - ring; x <= to.x + ring; ++x) take(x, y, true);
            for (const int x : {to.x - ring, to.x + ring})
                for (int y = to.y - ring + 1; y < to.y + ring; ++y) take(x, y, false);
        }
        if (found)
            route = find_path(grid_, avoid_robots ? mask | kRobot : mask & ~kTaken, here, goal, reach_of(r.legs));
        if (grid_.free(to, mask)) break;  // the same search again
    }
    mark(robot);
    if (route.empty()) return false;
    r.route = std::move(route);
    r.next = static_cast<int>(r.route.size()) - 2;
    r.steps = 0;
    return true;
}

// Free for the mask once the robot standing there is gone.
bool World::free_but_for_robots(Tile t, uint32_t mask) const {
    if (!grid_.inside(t)) return false;
    const uint32_t flags = grid_.at(t);
    const uint32_t robots = flags & kStatic ? kRobot : kRobot | kTaken;
    return (flags & mask & ~robots) == 0;
}

// The robot on `cell` is in the way: if it stands and is one of the own, it is asked to step aside. True if it
// does. `asked` are the cells it must not go to: the asker's, and those a diagonal step of the asker passes.
bool World::ask_aside(int asker, Tile cell) {
    const int there = occupant_[cell.y * grid_.width + cell.x];
    const Robot& r = robots_[asker];
    if (there < 0 || there == asker || robots_[there].next >= 0 || robots_[there].player != r.player) return false;
    const Tile at = tile_of(r.x, r.y);
    std::vector<Tile> asked{at};
    if (std::abs(cell.x - at.x) == 1 && std::abs(cell.y - at.y) == 1)
        asked.insert(asked.end(), {{at.x, cell.y}, {cell.x, at.y}});
    return step_aside(there, asked);
}

// One cell up, down, left or right: a free one, else the cell of an own robot that makes room in turn.
// ponytail: tries every chain of neighbours, as the original does; dozens of walled-in robots would make it slow.
bool World::step_aside(int robot, std::vector<Tile>& asked) {
    Robot& r = robots_[robot];
    const Tile at = tile_of(r.x, r.y);
    const uint32_t mask = legs_mask(r.legs);
    asked.push_back(at);
    const auto open = [&](Tile n) {
        return free_but_for_robots(n, mask) && std::find(asked.begin(), asked.end(), n) == asked.end();
    };
    Tile to = at;
    for (const Tile d : kSides) {
        const Tile n{at.x + d.x, at.y + d.y};
        // The arms of an unfolded cube are in nobody's way: it folds before it rolls.
        if (open(n) && ((grid_.at(n) & kTaken) == 0 || occupant_[n.y * grid_.width + n.x] == robot)) {
            to = n;
            break;
        }
    }
    for (int i = 0; to == at && i < 4; ++i) {
        const Tile n{at.x + kSides[i].x, at.y + kSides[i].y};
        if (!open(n)) continue;
        const int there = occupant_[n.y * grid_.width + n.x];
        if (there < 0 || there == robot || robots_[there].player != r.player) continue;
        if (robots_[there].next < 0) step_aside(there, asked);
        if (robots_[there].next >= 0) to = n;
    }
    asked.pop_back();
    if (to == at) return false;
    r.route = {to};
    r.next = 0;
    r.target = to;
    r.stepping = false;
    r.waited = r.steps = r.rethink = 0;
    r.home = at;
    r.back = 150;
    return true;
}

// A robot that stepped aside goes back once its old cell is free and still next to it.
void World::go_back(int robot) {
    Robot& r = robots_[robot];
    const Tile at = tile_of(r.x, r.y), home = r.home;
    const uint32_t mask = legs_mask(r.legs);
    if (std::abs(at.x - home.x) > 1 || std::abs(at.y - home.y) > 1 || !free_but_for_robots(home, mask)) return;
    if (at.x != home.x && at.y != home.y && !(grid_.passes({at.x, home.y}, mask) && grid_.passes({home.x, at.y}, mask)))
        return;
    r.route = {home};
    r.next = 0;
    r.back = -1;
}

// The computer's robot walks back to the cell it guards if it was pushed off it.
void World::keep_guard(int robot) {
    const Robot& r = robots_[robot];
    if (r.next < 0 && r.order < 0 && tile_of(r.x, r.y) != r.guarded) move(robot, r.guarded);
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
    const Reach reach = reach_of(r.legs);
    const float x = to.x * kCell + 100, y = to.y * kCell + 100;
    const bool rolls = r.legs == kCubeLegs;
    // A cube is not under way before it is folded up.
    if (rolls && r.morph < kFolded) return 0;
    if (!r.stepping) {
        const int started = set_out(robot, to);
        if (started < 1) return started;
    }
    if (rolls) return roll_on(robot, x, y);
    const int times = close_by(r, x, y) ? 0 : turns_of(r);
    turn(r, x, y, times);
    if (reach == Reach::kTeleport) return teleport_on(robot, x, y);
    if (times == 0 || angle_between(r.heading, angle(x - r.x, y - r.y)) < 2 || (reach == Reach::kHop && r.hop > 0)) {
        if (reach == Reach::kHop) return hop_on(robot);
        stride_on(r);
    }
    // In wind it need not reach the middle of a cell, but for the last one of its way (0x44b45d).
    const Tile here = tile_of(r.x, r.y);
    const bool blown = (grid_.at(here) & kWind) != 0 && here == to && to != r.route[0];
    if (!blown && (x - r.x) * (x - r.x) + (y - r.y) * (y - r.y) >= 50) return 0;
    unmark(robot);
    r.stepping = false;
    mark(robot);
    return 1;
}

bool World::close_by(const Robot& r, float x, float y) {
    return std::fabs(x - r.x) < 30 && std::fabs(y - r.y) < 30;
}

int World::turns_of(const Robot& r) const {
    return turn_speed_[r.legs] * (r.boosted(kTurnBooster) ? 3 : 1);
}

// Turns to the next cell and takes it if it can: 1 under way, 0 waiting behind a robot that walks, -1 blocked.
int World::set_out(int robot, Tile to) {
    Robot& r = robots_[robot];
    const Reach reach = reach_of(r.legs);
    const float x = to.x * kCell + 100, y = to.y * kCell + 100;
    const bool rolls = r.legs == kCubeLegs;
    if (!rolls) turn(r, x, y, close_by(r, x, y) ? 0 : turns_of(r));
    const Tile from = tile_of(r.x, r.y);
    const bool jump = std::abs(to.x - from.x) > 1 || std::abs(to.y - from.y) > 1;
    if (!way_clear(r, from, to, jump)) {
        // It waits up to 200 ticks behind a robot that walks.
        const int there = occupant_[to.y * grid_.width + to.x];
        if (there < 0 || robots_[there].next < 0) return -1;
        return ++r.waited <= 200 ? 0 : -1;
    }
    unmark(robot);
    const Tile corner{to.x, from.y};
    r.step = {from, grid_.at(corner) & kCornerPiece ? to : corner, to};
    // A hop or a teleport holds the cell left and the one it goes to, nothing in between.
    if (jump || reach == Reach::kTeleport) r.step = {from, to, to};
    r.stepping = true;
    r.waited = 0;
    r.hop = 0;
    r.hop_speed = std::hypot(x - r.x, y - r.y) / static_cast<float>(hop_.end - hop_.start);
    ++r.steps;
    mark(robot);
    if (r.legs == kJetPack)
        r.hover_to = std::max({below(x, y), grid_.top(r.x, r.y), 0.0f}) + static_cast<float>(jet_height_);
    else if (flies(r.legs))  // 0x44d8b0: high over everything for as long as it is under way
        r.hover_to =
            std::max({below(x, y), grid_.top(x, y), grid_.top(r.x, r.y), propeller_flight_}) + propeller_height_;
    // 0x44c990 sets the heading at once, counted from -y where walkers count from +x: the head of a cube looks a
    // quarter turn beside the way it rolled. Every diagonal is one and the same for it.
    if (rolls)
        r.heading = from.x != to.x && from.y != to.y
                        ? 0x21
                        : (angle(static_cast<float>(to.x - from.x), static_cast<float>(to.y - from.y)) + 64) & 255;
    return 1;
}

bool World::way_clear(const Robot& r, Tile from, Tile to, bool jump) const {
    const uint32_t mask = legs_mask(r.legs);
    const auto on = [&](Tile t) { return occupant_[t.y * grid_.width + t.x]; };
    bool clear = grid_.free(to, mask);
    // The kangaroo is stopped by a tall wall on the way (0x44d4b0), not by what else lies there.
    if (clear && jump && reach_of(r.legs) == Reach::kHop) clear = !wall_between(grid_, from, to);
    if (clear && from.x != to.x && from.y != to.y) {
        clear = grid_.passes({to.x, from.y}, mask) && grid_.passes({from.x, to.y}, mask);
        // Nor across the step of a walking robot: the same one on two cells that meet at a corner of `to`.
        for (const int dx : {-1, 1})
            for (const int dy : {-1, 1}) {
                const int a = on({to.x, to.y + dy}), b = on({to.x + dx, to.y});
                if (a >= 0 && a == b && robots_[a].next >= 0) clear = false;
            }
    }
    return clear;
}

// The step is done: off the old cell.
int World::land(int robot) {
    Robot& r = robots_[robot];
    unmark(robot);
    r.stepping = false;
    r.hop = 0;
    mark(robot);
    return 1;
}

// 0x44c5e0: a cube rolls from the middle of one cell to that of the next, neither speed nor turning counts, and it lies
// for a while before the next roll.
int World::roll_on(int robot, float x, float y) {
    Robot& r = robots_[robot];
    if (r.pause > 0) {
        --r.pause;
        return 0;
    }
    const float from_x = r.step[0].x * kCell + 100, from_y = r.step[0].y * kCell + 100;
    const float part = static_cast<float>(++r.hop) / kRollTicks;
    r.x = from_x + (x - from_x) * part;
    r.y = from_y + (y - from_y) * part;
    if (r.hop < kRollTicks) return 0;
    r.pause = cube_pause_;
    r.dust_at = ticks_;
    return land(robot);
}

int World::teleport_on(int robot, float x, float y) {
    Robot& r = robots_[robot];
    for (int i = r.boosted(kSpeedBooster) ? 2 : 1; i > 0; --i) {
        if (++r.hop == kTeleportJump) r.x = x, r.y = y;
        if (r.hop >= kTeleportEnd) return land(robot);
    }
    return 0;
}

// The legs are off the ground from tick `start` to `end` of the hop (0x44ce70).
int World::hop_on(int robot) {
    Robot& r = robots_[robot];
    for (int i = r.boosted(kSpeedBooster) ? 2 : 1; i > 0; --i) {
        if (++r.hop >= hop_.frames) return land(robot);
        if (r.hop == hop_.dust) r.dust_at = ticks_;
        if (r.hop == hop_.start && r.step[0] != r.step[2]) {
            unmark(robot);
            r.step = {r.step[2], r.step[2], r.step[2]};
            mark(robot);
        }
        if (r.hop >= hop_.start && r.hop < hop_.end) {
            r.x += r.hop_speed * static_cast<float>(std::cos(r.heading * kHalfTurn / 128));
            r.y += r.hop_speed * static_cast<float>(std::sin(r.heading * kHalfTurn / 128));
        }
    }
    r.stride += 2;
    return 0;
}

// The walkers, the jet packs and what flies get on along their heading.
void World::stride_on(Robot& r) {
    const bool wet = (grid_.at(tile_of(r.x, r.y)) & kWater) != 0;
    // In oil of others it creeps (0x449820).
    const float speed = walk_speed_[r.legs] * (oiled(r, false) ? 0.01f : wet ? 0.5f : 1);
    const float along = static_cast<float>(std::cos(r.heading * kHalfTurn / 128));
    const float across = static_cast<float>(std::sin(r.heading * kHalfTurn / 128));
    int strides = r.boosted(kSpeedBooster) ? 2 : 1;
    // rr_soft.exe 0x44e470: a jet pack gets on only within 5 of the height it makes for, after the climb of the
    // tick. soar() runs after the walk here, hence a climb more.
    // Propeller and antigrav the same (0x44d9e0): they get on only once they are up there.
    if (flies(r.legs) && std::fabs(r.hover - r.hover_to) > 2 * kClimb) strides = 0;
    for (int i = strides; i > 0; --i) {
        // The snail lurches: it gets on only in the pictures snail_walk_start to snail_walk_end of its
        // snail_frame_count (rr_soft.exe 0x44c4a0, adjust.ini).
        if (r.legs == kSnailLegs) {
            r.stride = (r.stride + 2) % (2 * kSnailFrames);
            if (r.stride / 2 < kSnailStart || r.stride / 2 > kSnailEnd) continue;
        }
        r.x += speed * along;
        r.y += speed * across;
    }
    if (r.legs != kSnailLegs) r.stride += 2;
}

void World::walk(int robot) {
    Robot& r = robots_[robot];
    mark(robot);
    if (r.next < 0) return;
    // A robot has come to stand on the goal: search again, which picks a free cell beside it.
    const int there = occupant_[r.route[0].y * grid_.width + r.route[0].x];
    if (there >= 0 && there != robot && robots_[there].next < 0) {
        if (!plan(robot, r.route[0])) stop(robot);
        if (r.next < 0) return;
    }
    const int result = step(robot, r.route[r.next]);
    if (result == 0) return;
    const std::vector<Tile> route = r.route;
    const int next = r.next;
    if (result > 0) {
        // After six steps the way is searched anew.
        if (r.steps < 6) {
            if (--r.next < 0) stop(robot);
        } else if (!plan(robot, r.target)) {
            r.route = route;
            r.next = next - 1;
            if (r.next < 0) stop(robot);
        }
        return;
    }
    // Blocked: a way round the robots, unless it is much longer than the rest of the old one
    // (adjust.ini: assume_better_route_param).
    const bool found = plan(robot, r.target, true);
    if (found && r.next <= next + 3) return;
    // Then the robot in the way is asked to make room, and the old way is kept.
    if (ask_aside(robot, route[next])) {
        r.route = route;
        r.next = next;
        r.waited = 0;
    } else if (!found) {
        stop(robot);
    }
}

}  // namespace rr
