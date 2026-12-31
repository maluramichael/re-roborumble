// The rules of a mission without graphics: the parts of reflux.ini, the funds of the players, the production at the
// base, the walking and fighting of the robots and the end of the mission, as read from rr_soft.exe and measured on
// the original (docs/exploration.md).
#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

#include "assets/map.h"
#include "assets/pak.h"
#include "game/grid.h"
#include "game/parts.h"

namespace rr {

// Heads 0 to 16 and legs 0 to 16 of reflux.ini: 0 to 7 are Red Star's, 8 to 15 Terraflux's.
constexpr int kParts = 17;
constexpr int kPlayers = 4;  // of a mission of the campaign: 0 the human, 1 to 3 the computer
// Ticks at most from one look of a robot whether the base it attacks is in reach to the next (0x439f80, state 9).
constexpr int kAskForBase = 60;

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

// The alien bonuses, numbered as in rr_soft.exe. A robot keeps the one it has driven over.
constexpr int kSpeedBonus = 1, kDefenseBonus = 2, kWeaponBonus = 3, kIntelligenceBonus = 4;

// The boosters of the shop, numbered as in rr_soft.exe. The attack booster is 2, 3 and 4 at once, the defense
// booster 0, 1 and 5.
enum Booster {
    kSpeedBooster,
    kTurnBooster,
    kPowerBooster,
    kRangeBooster,
    kRateBooster,
    kShieldBooster,
    kCloakBooster,
    kAttackBooster,
    kDefenseBooster,
    kBoosters
};

// The base upgrades and the secret inventions of the shop, numbered as in rr_soft.exe. All count for the human only,
// except that the cheaper production makes the computer's robots cheaper too.
enum Upgrade {
    kFasterProduction,
    kCheaperProduction,
    kBaseEnergy,
    kRegeneration,
    kStrongerBlast,  // the wave of the own base
    kWiderBlast,
    kHealingBlast,
    kSparingBlast,  // the waves of the other bases
    kUpgrades
};
enum Invention { kWeakestFirst, kShieldedStart, kSelfRepair, kInventions };

// What the professor has sold, a bit per item. It lasts for the campaign.
struct Purchases {
    unsigned boosters = 0, upgrades = 0, inventions = 0;
};

constexpr int kFolded = 30;  // the counter of a cube (rr_soft.exe robot+0x3a5), 0 unfolded
// The chassis that keeps a height of its own.
constexpr bool flies(int legs) {
    return legs == kJetPack || legs == kPropellerLegs || legs == kAntigravLegs;
}
// The chassis the burst of a nitrogrenade does not freeze (slot 0x80 of the legs classes of rr_soft.exe).
constexpr bool off_the_ground(int legs) {
    return flies(legs) || legs == kHovercraft || legs == kCubeLegs;
}

// The cells a class of legs stays off, the walk mask of the original (Legs0 to Legs16 of reflux.ini).
uint32_t legs_mask(int legs);

// How a class of legs gets from cell to cell: the kangaroo hops and the teleporter jumps (rr_soft.exe 0x442560, the
// classes of reflux.ini); all others walk.
Reach reach_of(int legs);

struct Robot {
    int player, weapon, legs, booster;  // booster -1: none
    float x, y;                         // 200 to a cell
    bool boosted(int kind) const {
        if (booster == kAttackBooster) return kind >= kPowerBooster && kind <= kRateBooster;
        if (booster == kDefenseBooster) return kind == kSpeedBooster || kind == kTurnBooster || kind == kShieldBooster;
        return booster == kind;
    }
    int morph = kFolded;  // of a cube: how far it is folded
    int pause = 0;        // of a cube: the ticks it still lies before its next roll
    // A cube that is not fully unfolded: its head does not fire and no head aims at it (0x444690, 0x444a00).
    bool shut() const { return legs == kCubeLegs && morph != 0; }
    int heading = 0;      // 256 to a turn: 0 along x, 64 along y
    int stride = 0;       // of the legs' animation, in half frames: two a step, one a turn
    int hop = 0;          // of a kangaroo, teleporter or cube: the tick of its step, 0 while it stands
    int fuse = -1;        // of a nuke: the ticks until it goes off, -1 not set
    int dazed = 0;        // ticks a disturber holds it: it neither walks nor fires, its head spins
    int frozen = 0;       // ticks ice holds it (robot+0x3a0): it does nothing, and any hit destroys it
    float hop_speed = 0;  // of a kangaroo: what it flies a tick, once the legs are off the ground

    // The way it walks: the goal first. `next` is the cell of it walked to, -1 while the robot stands.
    std::vector<Tile> route{};
    int next = -1;
    // The step to route[next] once begun: it takes the cell left, the one it turns by and the one it enters.
    bool stepping = false;
    std::array<Tile, 3> step{};
    int waited = 0, steps = 0;  // ticks behind a walking robot, steps since the way was searched
    Tile target{};              // the cell asked for, which may be taken
    int rethink = 0;            // ticks until the way of a player's order is searched once more
    Tile start{};               // the cell it appeared on (0x47bbc0)
    Tile home{};                // the cell it was asked to leave
    int back = -1;              // ticks until it walks back there, -1 if it was not asked

    // Fighting (engine/game/combat.cpp).
    int hp = 0, max_hp = 0;   // destroyed below 0
    bool dead = false;        // it stays in the list, so that the indices of the robots hold
    int turret = 0;           // the head against the legs, 256 to a turn
    int reload = 0;           // ticks until the head fires again
    int settle = 0;           // and after that until it turns back
    int look = 0;             // ticks until the head looks around again
    int search = 0;           // counts up to the next choice of a target
    int aim = -1;             // the robot the head aims at
    int order = -1;           // the robot of an attack order
    int siege = -1;           // the player whose base it attacks
    std::vector<int> seen{};  // the enemies in range and in sight at the last look

    int mine = 0;      // ticks until the mine stuck to it goes off, 0 without one
    size_t miner = 0;  // the robot that stuck it there
    int bonuses = 0;   // a bit per alien bonus picked up
    bool has(int bonus) const { return (bonuses >> bonus & 1) != 0; }

    int patrol = -1;       // of a robot of the computer: how far the mission's code has led it (engine/game/ai.cpp)
    Tile offset{};         // from the carrier, in the formation of a convoy
    Tile guarded{};        // the cell it goes back to and stays on
    int maker = -1;        // the player whose base built it
    bool passive = false;  // its head aims at nobody (the carrier of a convoy)
    bool cloaked = false;  // camouflage booster, until its first shot
    int infected = 0;      // above 1 it passes it on to its own side, one less
    bool carried = false;  // held by a whirlwind: it does nothing
    bool other_barrel = false;  // of an infector with the weapon bonus: it fires its two sides in turn
    bool unpaid = false;        // placed by the map or the mission: its soul brings nothing back

    // For the debriefing: the tick it was built and destroyed at, and the enemies it destroyed.
    int born = 0, died = 0, kills = 0;

    int field_wait = 0;  // ticks until a head with a force field looks for its partners again
    int shield = 0;      // ticks it takes no damage, of the secret invention
    int hurt_at = 0;     // the tick of the last hit, for the self repair

    // For the picture only.
    float lift = 0;       // what a throw holds it above its stance, below it if negative
    int fired = -1;       // ticks since the chain gun fired, as long as its flash shows, else -1
    bool struck = false;  // the chain gun hit it in the last tick
    int shot_at = -1000;  // the tick its head last fired: its animation and its sound
    int dust_at = -1;     // the tick a cube or a kangaroo last threw up dust as it landed
    float hover = 0;      // of what flies(): its height above level 0 and the one it makes for
    float hover_to = 0;
};

// A shot under way: a rocket or a bolt of the laser.
struct Shot {
    int player, power;
    float x, y, dx, dy;  // dx and dy of one step
    float left;          // world units it still flies
    int steps;           // a tick, each tested for a hit
    int delay;           // ticks until it leaves the head
    bool walls;          // obstacles stop it
    int age = 0;
    size_t from = 0;  // the robot that fired it
    int weapon = 1;   // the head it came from

    // A homing missile: the cells it flies along, the goal first, the one it makes for (-1 past the last) and how long
    // it has flown on since.
    std::vector<Tile> way{};
    int next = -1, heading = 0, past = 0;
    int through = -1;  // a pulse: the robot it has just gone through

    // A projectile of the eraser: where it started, how far its target was, to which side it bulges (-1, 0, 1) and by
    // how much at the start and at the target.
    float from_x = 0, from_y = 0, length = 0, wide = 0, narrow = 0;
    int side = 0;
    float flown = 0;  // and how far it has come: kept when it ends, unlike left
    // A beam of the laser with the weapon bonus: it stays at (x, y) and burns there.
    bool beam = false;
    // A grenade of the oiler and a projectile of the infector: how far below the level ground it is and what it falls
    // in a tick; of a grenade that lies also the ticks until it spills.
    float z = 0, vz = 0;
    int rest = -1;
    bool sunk = false;  // a nitrogrenade that fell into water or acid: it bursts without a cloud
    // A whirlwind: the robot it holds and the one it was fired at and follows. It starts at (from_x, from_y).
    int carried = -1, chased = -1;
    uint32_t id = 0;  // its own, from its first tick on: for what the picture keeps of a shot
    // A rocket fired with the weapon bonus: the ticks until two more leave it, 0 once they have or without the bonus.
    int split = 0;
    // Of the alien head: 1 its rocket, 2 one of the small ones that rocket sheds, which hurt anybody but player 3. And
    // what the mesh of its rocket is turned off the heading while it swings, in 256ths.
    int alien = 0, yaw = 0;
};

// Where a projectile of the eraser is after flying `flown` world units.
std::array<float, 2> eraser_at(const Shot& shot, float flown);

// The same with its height, for the picture: it starts `from` high, comes down to `to` and arches on the way. And the
// place its ribbon takes up there.
struct EraserPlace {
    std::array<float, 3> projectile, ribbon;
};
EraserPlace eraser_place(const Shot& shot, float flown, float from, float to);

// What a tick has to show and nothing else keeps: a rocket that burst, a shot that hit, a base that was hit or a robot
// that was destroyed.
struct Blast {
    static constexpr size_t kNobody = static_cast<size_t>(-1);
    float x, y;
    size_t robot;  // the destroyed one, the one hit, or the one that fired the shot; kNobody: a base hit without one
    bool death;
    bool hit = false;     // a bolt, pulse or projectile of the eraser on a robot; a rocket bursts where it ends
    bool ill = false;     // a projectile of the infector made it ill
    bool base = false;    // on a main base: at the height of the shot, without one on the ground
    bool field = false;   // the beam of a force field on a base: only now and then a fire ball, about the base
    bool nuke = false;    // the head of a nuke went off: fire balls all around
    bool ground = false;  // where the eraser came down or a rocket's range ended, its fire ball a little to the side
    int weapon = -1;      // of the projectile that burst, where the height of the fire ball depends on it
    bool thrown = false;  // thrown by the magnetic head against something
    // A fire ball over the place z below level 0 at (x, y): a robot in acid or water, or the projectile of an infector
    // that came under the ground (0x439f80, 0x4a1780).
    bool placed = false;
    // Only a sound to be heard at (x, y), of wav/; a cloud is that of a nitrogrenade, z below level 0.
    const char* sound = nullptr;
    bool cloud = false;
    float z = 0;   // below level 0: of a cloud, of a placed fire ball and (ill) of the ball of the infector
    float up = 0;  // of a sound, over the ground
};

// One of the four bombs a nuke with the weapon bonus throws (rr_soft.exe 0x49cd84, 0x49ce90). Where it comes down it
// goes off like the head itself.
struct Bomb {
    int owner;
    float x, y, z, vx, vy, vz;
    int wait;  // ticks until it leaves
};

// A robot on an alien bonus, taking it. The intelligence bonus stays where it lies and is taken again every tick.
struct Pickup {
    size_t robot;
    int bonus;
};

// The soul of a destroyed robot: it rises, flies to the base and brings the funds there.
struct Soul {
    size_t robot;
    float to_x, to_y;
    int refund;
    int ticks;  // until it arrives
    int age = 0;
};

enum class Outcome { kRunning, kWon, kLost };

// The main base of a player: three stages of energy. A hit that takes more than a stage has left blows the stage up,
// the third one the base.
struct MainBase {
    Tile at{};
    bool standing = false;  // false too for a player without a base
    int stages = 3, energy = 0;
    int mine = 0;  // ticks until the mine on it goes off, 0 without one
    int full = 0;  // the energy of a full stage
    int hit = -1;  // the tick of the last hit
};

// A ring that spreads from a point: the wave of a base which has lost a stage, one of the four of a disturber head, or
// that of a nuke (disturb.cpp and nuke.cpp of the original).
struct Wave {
    enum Kind { kBase, kDisturber, kNuke };
    int owner;  // whose robots and base it spares
    float x, y, speed;
    bool bases;    // one wave of a blow hits the other bases
    float height;  // of the ring over the ground of level 0 (mega_disturber_level and 10 to 25 more)
    float scale;
    float end;  // the scale it is gone at
    Kind kind = kBase;
    uint32_t colour = 0xFF0000;  // of its light
    int delay = 0;               // ticks until it starts to spread
    unsigned struck = 0;         // a bit per base it has hit
};

// A piece of the track of the rail cars of mission 13, from the objects tr_tor, tor2 and tr_rite of the map (taran.cpp
// of the original). A car is at t from 0 to 1 on it.
struct Track {
    std::array<float, 2> from, to;  // the ends at t = 0 and t = 1; of a curve `from` is its centre
    int turn = 0;                   // of the object, 0 to 3
    bool curved = false;
    float pace = 1;                // the short straight piece is run four times as fast
    int next = -1, previous = -1;  // beyond t = 1 and t = 0, -1 where the car turns back
};

struct Car {
    int piece = 0, way = 1;  // way: 1 up t, -1 down
    float t = 0.5f;
    float x = 0, y = 0;
    int heading = 0;  // of its model, 256 to a turn
};

// A gate that floor switches open. It starts shut.
struct Gate {
    enum State { kClosing, kShut, kOpening, kOpen };  // of the doors, numbered as in rr_soft.exe
    Tile at{};                                        // of its obstacle on the map
    Tile door{};                                      // the cell it shuts
    std::vector<Tile> switches{};
    int on = 0;         // robots on its switches at the last tick
    int hold = 0;       // ticks it stays open without one
    bool open = false;  // the door cell is free
    State state = kShut;
    int frame = 0, frames = 1, open_frame = 0, shut_frame = 0;  // of the animation of the doors
    int alien = -1;  // of mission A16: the group of switches that opens it for good, frame is how far
};

// A floor switch cell of the .trg and the green glows that presses have lit over it (rr_soft.exe 0x4ea9a0, 0x4eb660).
// A glow is its place on a sine, in 256ths of a turn: it rises to the top while the switch is held and runs on to the
// end once it is let go.
struct Plate {
    Tile at{};
    bool held = false;
    int cap = 0x40;  // where its glows stop
    std::vector<int> glows{};
};

struct Glow {
    Tile at{};
    int phase = 0;
    int piece = -1;  // of a switch of mission A16, 0 to 4: alien_switch_1 to 5
};

// Oil on the 3 x 3 cells around a point. That of the weapon bonus is the strong one.
struct Puddle {
    float x, y;
    int player;
    bool strong;
    int left;  // ticks until it is gone
    int age = 0;
};

// A robot the magnetic head has thrown, on its way.
struct Throw {
    size_t victim, from;
    float dx, dy, speed;  // the direction and what it does of it in a tick
    bool kill;            // the thrower has the weapon bonus
    float climb;          // what the next tick adds to its height, which counts downwards
    int spin;             // and to its heading
    int bounces = 0;
    bool landed = false;  // its hop has grown too small to go on
};

// The beam of a force field, from the head that put it up to another one.
struct Field {
    size_t owner, partner;
};

struct Order {
    int weapon = -1, legs = -1, ticks_left = 0;  // weapon -1: no order
    int booster = -1;
};

class World {
public:
    // Mission level of a side (0 Red Star, 1 Terraflux). 1 to 16; 0 of Red Star is the stage of the credits.
    // kStormDrainLevel and kStormDrainSide start the standalone bonus mission.
    // ponytail: from Terraflux 7 on the missions load, but have no rules of their own and their computers stand still,
    // until each gets its code. Throws std::runtime_error.
    World(const PakSet& paks, int side, int level, const Purchases& bought = {});

    // Pays for a robot and puts it into the production of the player. False if the mission does not offer a part or
    // the funds do not reach.
    bool order(int player, int weapon, int legs, int booster = -1);
    // What such a robot costs: its parts and the extra of its booster.
    int cost(int weapon, int legs, int booster) const;
    // The ticks the player's base takes to build a robot of this price. The computer is faster in missions 10, 14, 15.
    int build_time(int player, int price) const;
    // Weapon and legs the human is held to after the first order of mission 3; -1 while free.
    std::pair<int, int> fixed_choice() const { return choice_; }
    // Lays an alien bonus on a cell: the code of a mission does so, and tests.
    void drop_bonus(int bonus, Tile at);
    // Only the first order of each player is being built. A built robot appears on a cell around the base.
    void tick();
    // Puts a robot of the player on the middle of a free cell, without an order or funds. Returns its index.
    size_t place(int player, int weapon, int legs, Tile at, int booster = -1);
    // The move order of the player: robots()[robot] walks to the cell, or to a free one near it. False if it has no
    // way. On or beside the base of another player it is the order to attack that base.
    bool move(size_t robot, Tile to);
    // The attack order: robots()[robot] goes after the enemy and fires at it. False if one of them is gone or they are
    // of the same player.
    bool attack(size_t robot, size_t victim);
    // The scripted shot of the credits (level 0): the head turns to the point and fires.
    void salute(size_t robot, float x, float y);

    // Lost with neither a base nor a robot of the human left, won with neither left of all the others. Mission 1 is
    // also lost with more than two robots of the human destroyed, that of Terraflux with more than one,
    // and Terraflux 3 with the base of the human.
    Outcome outcome() const { return outcome_; }
    // Ends a mission still running, as the cheats of the original do.
    void decide(Outcome outcome) {
        if (outcome_ == Outcome::kRunning) outcome_ = outcome;
    }
    int ticks() const { return ticks_; }
    // How often the heads of a player's robots fired.
    int shots_fired(int player) const { return fired_.at(player); }
    int losses() const { return losses_; }
    const MainBase& base(int player) const { return bases_.at(player); }
    // The energy of a full stage.
    int full_energy(int player = 0) const { return bases_.at(player).full; }
    const std::vector<Shot>& shots() const { return shots_; }
    const std::vector<Blast>& blasts() const { return blasts_; }     // of the last tick
    const std::vector<Shot>& spent() const { return spent_; }        // the eraser's that ended in the last tick
    const std::vector<Pickup>& pickups() const { return pickups_; }  // of the last tick
    const std::vector<Soul>& souls() const { return souls_; }
    const std::vector<Puddle>& puddles() const { return puddles_; }
    const std::vector<Wave>& waves() const { return waves_; }
    // What is left of a wave, 1 as it starts and 0 at its end (the alpha of rr_soft.exe 0x49e870).
    float left_of(const Wave& wave) const { return std::max(0.0f, (wave.end - wave.scale) / (wave.end - wave_start_)); }
    const std::vector<Bomb>& bombs() const { return bombs_; }
    const std::vector<Car>& cars() const { return cars_; }
    float car_speed() const { return car_speed_; }  // in pieces of track a tick
    const std::vector<Field>& fields() const { return fields_; }
    // Whether a nitrogrenade has frozen anything that has not thawed yet, and the cell of a point.
    bool icy() const { return !ice_.empty(); }
    bool iced(float x, float y) const;
    // The ticks the head of a weapon needs between two shots.
    int reload_time(int weapon, int booster = -1) const;

    const ProductionRules& rules() const { return rules_; }
    int human() const { return human_; }  // the player number of the human
    bool storm_drain() const;
    // The part in the first slot of either side of the build screen, the seven after it follow: level1.ini gives Red
    // Star HeadA0 to HeadA7 and Terraflux HeadB0 to HeadB7 (rr_soft.exe 0x474f70).
    int first_part() const { return side_ == 1 ? 8 : 0; }
    bool offers_weapon(int weapon) const;
    bool offers_legs(int legs) const;
    int funds(int player) const { return funds_.at(player); }
    const std::deque<Order>& orders(int player) const { return orders_.at(player); }
    // The robots of the .ir of the map, then the built ones.
    const std::vector<Robot>& robots() const { return robots_; }
    // The cells of the map with the robots on them.
    const Grid& grid() const { return grid_; }
    const std::vector<Gate>& gates() const { return gates_; }
    // The glows over the pressed floor switches, with that of the fan switch of mission A5.
    std::vector<Glow> glows() const;
    // The fans of mission A5: where they stand, how hard they blow (0 to blower_max_speed) and the ticks they have run.
    const std::vector<Tile>& fans() const { return fans_; }
    // The laser shield about the first switches of mission A16.
    bool shield() const { return shield_; }
    // Its last rows are shown once a group of switches has opened its gates.
    bool map_opened() const { return alien_open_[0] || alien_open_[1]; }
    int wind() const { return wind_; }
    int fan_frame() const { return fan_frame_; }
    // How far the ground under a point lies below the level ground.
    float depth(float x, float y) const;
    // How far below the level ground the place of a robot is.
    float sunk(const Robot& robot) const;
    // How high over its place the projectile of an infector leaves a robot on those legs. It comes from the meshes, so
    // the mission says it.
    void set_muzzle(int legs, float over) { muzzle_.at(static_cast<size_t>(legs)) = over; }

private:
    // A rule of one mission of a side, not of the mission of the other side with the same number.
    bool red_star(int level) const { return side_ == 0 && level_ == level; }
    bool terraflux(int level) const { return side_ == 1 && level_ == level; }
    bool owns(Upgrade upgrade) const { return (bought_.upgrades >> upgrade & 1) != 0; }
    bool invented(Invention invention) const { return (bought_.inventions >> invention & 1) != 0; }
    void add(const Robot& robot);
    bool enqueue(int player, int weapon, int legs, int booster);
    void spawn(int player);
    void mark(int robot);
    void unmark(int robot);
    void stop(int robot);
    bool plan(int robot, Tile to, bool avoid_robots = false);
    void besiege(int robot, int player);
    bool free_but_for_robots(Tile t, uint32_t mask) const;
    bool ask_aside(int asker, Tile cell);
    bool step_aside(int robot, std::vector<Tile>& asked);
    void go_back(int robot);
    void keep_guard(int robot);
    void update(int robot);
    void pick_up(int robot);
    void walk(int robot);
    int step(int robot, Tile to);
    static bool close_by(const Robot& r, float x, float y);  // near enough to the middle of the cell to stop turning
    int turns_of(const Robot& r) const;
    int set_out(int robot, Tile to);
    bool way_clear(const Robot& r, Tile from, Tile to, bool jump) const;
    int land(int robot);
    int roll_on(int robot, float x, float y);
    int teleport_on(int robot, float x, float y);
    int hop_on(int robot);
    void stride_on(Robot& r);
    void turn(Robot& robot, float x, float y, int times) const;

    void load_combat(const std::vector<uint8_t>& reflux_ini, const std::vector<uint8_t>& adjust_ini);
    int draw(int limit);
    bool wall(Tile t) const;
    bool sees_robot(const Robot& from, float x, float y) const;
    bool sees_ground(const Robot& from, float x, float y) const;
    bool line_free(const Robot& from, float x, float y, int skip) const;
    bool reaches(const Robot& from, Tile to) const;
    bool targets(const Robot& from, const Robot& enemy) const;
    bool base_cell(Tile t) const;
    struct Choice {
        int nearest = -1;
        bool ordered = false;
    };
    Choice choose(const Robot& robot) const;
    void fight(int robot);
    void aim_and_fire(int robot);
    // ponytail: every robot of the original does, the missions built before were compared and are won without it.
    bool fires_in_passing() const { return side_ == 1 && level_ >= 4; }
    void shoot(int robot, float x, float y, int victim);
    bool launch_homing(int robot, float x, float y, int victim);
    bool launch_homings(int robot, float x, float y, int victim);  // false: none fired
    bool lay_mine(int robot, float x, float y, int victim);        // false: nowhere to lay it
    void fire_magneton(int robot, float x, float y, int victim);
    void fire_pulse(int robot);
    void fire_holo(int robot, float x, float y, int victim);
    void fire_infector(int robot, float x, float y, int victim);
    void fire_eraser(int robot, float x, float y);
    void fire_pair(int robot, float x, float y);
    bool home_in(Shot& shot);  // true where it ran out past the end of its way
    void alien_shot(int robot, float to_x, float to_y);
    // `from` is the robot whose projectile it is, for the height of the fire ball.
    bool hit_base(float x, float y, int by, int power, size_t from = Blast::kNobody, bool field = false);
    void blow(int player);
    void surge();
    void split(Shot& shot, float x, float y, std::vector<Shot>& parts);
    void fly();
    int target_near(const Shot& shot) const;
    void fly_infector(Shot& shot);
    void burn_beam(Shot& shot);
    void fly_homing(Shot& shot);
    void fly_straight(Shot& shot, std::vector<Shot>& parts);
    void weave(Shot& shot, float step, std::vector<Shot>& parts);
    Shot shed(const Shot& shot, float x, float y);
    void strike(Shot& shot, size_t by, std::vector<Shot>& parts);
    void detonate(int robot);
    void blow_up(int owner, float x, float y, size_t by);
    void drop_bombs();
    std::vector<Bomb> bombs_;
    void disturb(int robot);
    void jam(const Wave& ring);
    // engine/game/taran.cpp
    void load_track(const Map& map, const std::vector<uint8_t>& adjust_ini);
    void place_car(Car& car) const;
    void drive_cars();
    void red_star_13();
    void order_13();
    void send_teleporters_13();
    void send_teleporter_13(int robot, std::array<bool, 4>& walked);
    void man_switches_13();
    void go_rounds_13();
    void red_star_14();
    void order_14();
    static bool in_box_14(const Robot& r, int left);  // one of the two boxes the spiders gather in
    void watch_14(int robot, std::array<bool, 4>& watched);
    void gather_14(int robot, const int (&gathered)[2]);
    void red_star_15();
    void order_15();
    struct Tasks15;
    static void take_task_15(Robot& r, Tasks15& tasks);
    void walk_15(int robot, Tile from, Tile to);
    void fight_on_the_way_15(int robot, Tile to);
    static int waited_15(int patrol, const Tasks15& tasks);
    void keep_switch_15(int robot);
    void do_task_15(int robot, const Tasks15& tasks);
    void hurt(int robot, int power, size_t by, bool mined = false);
    bool mine_base(float x, float y, int by);
    bool burn_mine(int robot);
    void transform(int robot);
    void tick_bases();
    void think();
    void think_storm_drain();
    void alarm(int computer);
    void red_star_2();
    void red_star_3();
    void red_star_4();
    struct Convoy;
    void next_phase_4(Robot& r, Convoy& convoy);
    void hunt(int computer);
    bool post(int robot, Tile from, Tile to, bool send);
    void guard(int robot);
    void patrol(int robot);
    // Sends the robot to the cell unless it is under way, and counts its patrol on once it is there.
    void make_for(int robot, Tile to);
    void settle();
    // engine/game/hazards.cpp
    void load_hazards(const std::vector<uint8_t>& reflux_ini, const std::vector<uint8_t>& adjust_ini);
    void set_the_stage();
    bool soaks(const Robot& robot) const;
    bool room(float x, float y, size_t robot, float radius) const;
    void blow_fans();
    void fling();
    void zap(const Shot& shot);
    void whirl(Shot& shot);
    void infect(int robot);
    void discharge(Tile start, size_t by);
    Shot lob(int robot, float from_x, float from_y, float to_x, float to_y);
    void fire_nitro(int robot, float x, float y);
    void burst_nitro(const Shot& shot);
    void hear(float x, float y, const char* sound, float up = 0);
    void tick_ice();
    void roll(Shot& shot);
    bool oiled(const Robot& robot, bool strong) const;
    void link(int robot);
    void burn_fields();
    void red_star_6();
    void red_star_7();
    void red_star_8();
    void red_star_9();
    void red_star_10();
    void red_star_11();
    void red_star_12();
    void flee(int robot);
    bool march(int robot, Tile to);
    int foe(const Robot& robot) const;
    int strength(int player) const;
    void send(int robot, const Area& area);
    int treasury(int player) const;
    int joins(int builder) const;
    float range_of(const Robot& robot) const;
    void look(Robot& robot);
    void load_gates(const PakSet& paks, const Map& map);
    void soar(Robot& robot);
    float below(float x, float y) const;  // the ground or obstacle a jet pack flies above
    void move_gates();
    void set_alien_stage();
    void work_alien_switches();
    void red_star_16();
    // engine/game/terraflux.cpp, the missions in terraflux_<n>.cpp
    void set_terraflux_stage();
    void think_terraflux();
    void terraflux_stage_1();
    void terraflux_1();
    void terraflux_2();
    void terraflux_stage_3();
    void terraflux_3();
    void terraflux_stage_4();
    void terraflux_4();
    void hunt_or_guard(int robot);
    void come_out_of_the_yard(int robot, bool shut);
    void come_down_the_edge(int robot);
    void terraflux_stage_5();
    void terraflux_5();
    void blow_winds();
    Order robot_for_a_round(int base, const std::vector<bool>& taken);
    void hunt_everywhere();
    void take_a_round(int robot, std::vector<bool>& taken);
    bool advance(int robot, const Area& to);
    void go_round(int robot);
    void stand_beside_the_base(int robot, bool visited);
    void leave_for_the_human(int robot);
    void storm_the_human(int robot);
    void terraflux_stage_6();
    void terraflux_6();
    void run_errand(int robot, int leader);
    void terraflux_stage_7();
    void terraflux_7();
    void gather_and_storm(int robot, bool together, int way);

    ProductionRules rules_;
    Purchases bought_;
    std::array<int, kPlayers> funds_{};
    std::array<std::deque<Order>, kPlayers> orders_;
    std::array<MainBase, kPlayers> bases_{};
    Order next_{};                                       // what the computer builds next
    int waits_ = 0;                                      // thinks the computer of mission A6 or A8 still lets pass
    int wave_ = 0;                                       // of Terraflux 3: the next group to leave its hangar
    std::array<Order, kPlayers> chosen_{};               // the same of missions with several bases that build
    std::array<int, kPlayers> release_{};                // and the thinks until it chooses again
    int release_timeout_ = 0;                            // adjust.ini: a11_release_timeout
    bool all_out_ = false;                               // mission A7: no robot holds the ground before the gate
    std::array<int, 8> squads_{0, 1, 2, 3, 4, 5, 6, 7};  // mission A8: the order its squads attack in
    int side_ = 0;
    int level_;
    int human_ = 0;
    std::vector<Wave> waves_;
    float wave_end(int owner) const;
    std::vector<Track> track_;
    std::vector<Car> cars_;
    float car_speed_ = 0, car_min_ = 0, car_max_ = 0;  // adjust.ini: taran_speed, a13_taran_*
    int eraser_wait_ = 0;                              // thinks until mission 13 builds an eraser again
    int booster_ = kSpeedBooster;                      // of the last robot the computer of mission 14 drew
    int recharge_speed_ = 0, recharge_timeout_ = 0;    // of a base left alone
    int full_energy_ = 0, base_radius_ = 0, blow_power_ = 0, wave_power_ = 0, wave_width_ = 0;
    float wave_start_ = 0, wave_end_ = 0, wave_unit_ = 0;  // unit: world units of the ring per scale
    std::array<float, kParts> walk_speed_{};
    std::array<int, kParts> turn_speed_{};
    // adjust.ini kangaroo_frame_count, kangaroo_start and kangaroo_end: the ticks of a hop, and when it is in the air;
    // kangaroo_dust_start_frame: when it throws up its dust.
    struct {
        int frames = 129, start = 67, end = 93, dust = 96;
    } hop_;
    int cube_pause_ = 0;  // adjust.ini: initial_cubek_timeout
    int jet_height_ = 0;  // adjust.ini: jetpack_height
    // adjust.ini: propeller_height, and propeller_fly_height upwards.
    float propeller_height_ = 0, propeller_flight_ = 0;
    Grid grid_;
    std::vector<int> occupant_;  // per cell the robot on it, -1 without
    std::vector<Robot> robots_;
    std::vector<Gate> gates_;
    // Mission A16: how far the glows of its ten switch cells are up (0 to 0x40), the two groups of five that an alien
    // has pressed for good and those that have opened their gates.
    std::array<int, 10> alien_glow_{};
    std::array<bool, 2> alien_held_{}, alien_open_{};
    bool shield_ = false;
    static constexpr Tile kFanSwitch{22, 33};  // of mission A5 (0x4f86a0)
    std::vector<Plate> plates_;
    bool fan_pressed_ = false;
    int glow_speed_ = 4, fan_glow_speed_ = 20, fan_glow_ = 0;  // adjust.ini: switch_glow_*_speed
    uint32_t weapons_ = 0, legs_ = 0;                          // a bit per part the mission offers
    std::pair<int, int> choice_{-1, -1};
    uint32_t random_ = 0;  // the random number of the game logic

    struct Head {
        // Reload times of reflux.ini; boosted is the one with the weapon bonus.
        int range = 0, reload = 0, boosted = 0, turn = 10;
    };
    struct Ammo {
        int power = 0, speed = 0;
    };
    std::array<Head, kParts> heads_{};
    std::array<int, kParts> energy_{};
    Ammo chain_, rocket_, laser_, homing_, pulse_, eraser_, holo_, infector_, alien_rocket_;
    float alien_side_ = 0, alien_ahead_ = 0, alien_reach_ = 0;  // adjust.ini: alien_rocket_spread, alien_laser_*
    // adjust.ini: alien_rocket_speed, _amplitude, _shoot_every, _shoot_spread, small_alien_rocket_range,
    // alien_disp_scale, alien_min_timeout, alien_max_timeot
    float alien_speed_ = 0, alien_swing_ = 0, shed_reach_ = 0;
    int shed_every_ = 1, shed_spread_ = 1, alien_turn_ = 0, alien_from_ = 0, alien_till_ = 0;
    int alien_fan_ = 0, alien_fan_step_ = 1, alien_delay_ = 0;
    int infector_boosted_ = 0;  // the speed of an infector with the weapon bonus
    float swing_ = 0;           // guided_rocket_amplitude
    float eraser_small_ = 0;    // adjust.ini: eraser_small_threshold
    float eraser_wide_ = 0, eraser_narrow_ = 0, eraser_scale_ = 1;
    int beam_ticks_ = 0, beam_every_ = 1;   // long_laser_duration, long_laser_hurt_every
    int damage_ = 100;                      // percent of the firepower that is taken off
    int base_reload_ = 100;                 // base_reload_time, percent
    int mine_ticks_ = 0, mine_damage_ = 0;  // mine_timeout and mine_base_damage
    // hazards.cpp
    std::vector<uint8_t> levels_;  // the height steps of the corners of the cells
    std::array<int, kParts> wade_{};
    std::array<float, kParts> muzzle_{};  // set_muzzle
    int acid_damage_ = 0;
    // Areas of Terraflux 5 that move who is on them.
    struct Wind {
        Area area;
        int dx, dy;
    };
    std::vector<Wind> winds_;
    float wind_speed_ = 0;  // adjust.ini: b5_wind_speed
    std::vector<Tile> fans_;
    int wind_ = 0, fan_frame_ = 0, wind_max_ = 1;
    float wind_north_ = 0, wind_south_ = 0, robot_radius_ = 0;
    std::vector<Puddle> puddles_;
    int oil_ticks_ = 0, oil_range_ = 0, oil_fuse_ = 0;
    // Nitrogrenade (adjust.ini: freeze_timeout, nitro_timeout, grenade_range, grenade_timeout).
    int freeze_ticks_ = 0, ice_ticks_ = 0, nitro_range_ = 0, nitro_fuse_ = 0;
    // An ice sheet: it grows over the liquid one ring of cells a tick, holds and thaws the same way from where it
    // began.
    struct Ice {
        std::vector<std::vector<Tile>> rings;  // its cells by their distance from where it began
        int left;                              // ticks until it thaws
        bool grown = false;
        size_t thawed = 0;  // rings
    };
    std::vector<Ice> ice_;
    std::vector<uint32_t> under_;  // the flags of the iced cells from before
    std::vector<Throw> throws_;
    int throw_damage_ = 0, crash_damage_ = 0, magnet_base_ = 0;
    float throw_speed_ = 0, throw_slows_ = 0, throw_radius_ = 0;
    float throw_climb_ = 0, throw_falls_ = 0, throw_bounce_ = 0, throw_stops_ = 0;
    int throw_spin_ = 0, throw_spin_decay_ = 0;
    int zap_damage_ = 0, zap_water_ = 0, zap_ticks_ = 0, zap_delay_ = 0, zap_range_ = 0;
    std::vector<Field> fields_;
    int field_wait_max_ = 15, field_power_ = 0, field_base_damage_ = 0;  // adjust.ini
    float field_low_ = 0, field_high_ = 0;                               // the two tolerances of the distance
    std::vector<Shot> shots_;
    uint32_t shot_ids_ = 0;
    std::vector<Blast> blasts_;
    std::vector<Shot> spent_;
    std::vector<Pickup> pickups_;
    std::vector<Soul> souls_;
    int losses_ = 0;
    int ticks_ = 0;
    std::array<int, kPlayers> fired_{};
    int thought_ = 0;  // ticks since the computer last thought
    Outcome outcome_ = Outcome::kRunning;
};

}  // namespace rr
