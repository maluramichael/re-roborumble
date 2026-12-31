// What hurts or moves a robot besides a shot: acid and water, the fans of mission A5, the throw of the magnetic head
// and the discharge of the buzzer. Read from rr_soft.exe (docs/exploration.md, "Wasser, Säure und Gebläse").
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "assets/text.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr float kLevel = 75;
constexpr float kRobotZ = 10;    // how high over the ground a robot stands (0x4498f0)
constexpr float kAcidDepth = 5;  // further below the level ground than this the acid bites (0x439f80)
constexpr Tile kFans[4] = {{5, 29}, {13, 29}, {22, 27}, {36, 27}};  // its "19ani" (0x4f8910)
constexpr int kKill = 10000000;                                     // of a throw with the weapon bonus
// The grenade of the oiler (0x4949d4, 0x494c30): its first flight takes kLobTicks a unit, at least kLobShortest ticks,
// at kLobSpeed a tick and kLobShare of that along the ground.
constexpr float kLobTicks = 0.05f, kLobShortest = 15, kLobSpeed = 20, kLobShare = 0.8f, kFall = 3;
constexpr float kBounce = 0.25f, kLies = 10, kPassed = 100;
constexpr int kOilHit = 50, kStrongOilHit = 250;  // of a grenade on a robot it passes
// The nitrogrenade (0x446020, 0x493454, 0x4936d0): from two barrels in turn, ahead of the robot and to the side, at
// the target and as far to that side of it; its speed is off by up to a tenth.
constexpr float kNitroAhead = 100, kNitroSide = 80, kNitroAim = 40, kNitroBounce = 0.35f;
constexpr int kNitroHit = 50;  // on a robot it passes or a base
// What a burst changes of a frozen cell and the thaw gives back: taken, the water of every depth, pit, static
// (0x495030).
constexpr uint32_t kMelts = 0x1a38001;
// A beam of a force field has its full power below kFieldFull and then less, by the distance (0x4a39a0).
constexpr float kFieldFull = 400;
constexpr double kFieldFade = 320;

// The quarters of the cells on the line from a to b, both ends with them.
template <class F>
void quarters(float ax, float ay, float bx, float by, F visit) {
    int x = static_cast<int>(ax) / 50, y = static_cast<int>(ay) / 50;
    const int goal_x = static_cast<int>(bx) / 50, goal_y = static_cast<int>(by) / 50;
    const int dx = std::abs(goal_x - x), dy = std::abs(goal_y - y);
    const int sx = goal_x < x ? -1 : 1, sy = goal_y < y ? -1 : 1;
    const int major = std::max(dx, dy), minor = std::min(dx, dy);
    int error = 2 * minor - major;
    for (int i = 0; i <= major; ++i) {
        visit(x, y);
        if (error >= 0) {
            x += sx;
            y += sy;
            error += 2 * (minor - major);
        } else {
            (dx >= dy ? x : y) += dx >= dy ? sx : sy;
            error += 2 * minor;
        }
    }
}

}  // namespace

void World::load_hazards(const std::vector<uint8_t>& reflux_ini, const std::vector<uint8_t>& adjust_ini) {
    const std::map<std::string, std::string> adjust = ini_values(adjust_ini);
    const auto value = [&](const char* key) {
        const auto found = adjust.find(key);
        if (found == adjust.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
        return real_number(found->second, std::string("adjust.ini: ") + key);
    };
    const auto whole = [&](const char* key) { return whole_part(value(key), std::string("adjust.ini: ") + key); };
    acid_damage_ = whole("acid_damage");
    muzzle_.fill(100);  // about what the legs make, until the mission says (set_muzzle)
    oil_ticks_ = whole("oil_timeout");
    oil_range_ = whole("oil_range");
    oil_fuse_ = whole("oil_grenade_timeout");
    freeze_ticks_ = whole("freeze_timeout");
    ice_ticks_ = whole("nitro_timeout");
    nitro_range_ = whole("grenade_range");
    nitro_fuse_ = whole("grenade_timeout");
    wind_max_ = whole("blower_max_speed");
    glow_speed_ = whole("switch_glow_update_speed");
    fan_glow_speed_ = whole("switch_glow_add_speed");
    wind_north_ = value("blower_y");
    wind_south_ = value("blower_y2");
    wind_speed_ = value("b5_wind_speed");
    robot_radius_ = value("robot_radius");
    throw_damage_ = whole("magneton_damage");
    crash_damage_ = whole("magneton_jebut_damage");
    magnet_base_ = whole("magnetic_damage");
    throw_speed_ = value("small_magnet_hspeed");
    throw_slows_ = value("small_magnet_hdecel");
    throw_radius_ = value("illegal_pos_radius");
    throw_climb_ = value("small_magnet_vspeed");
    throw_falls_ = value("small_magnet_vdecel");
    throw_bounce_ = value("small_magnet_bounce");
    throw_stops_ = value("small_magnet_stop_level");
    throw_spin_ = whole("small_magnet_rot_speed");
    throw_spin_decay_ = whole("small_magnet_rot_decel");
    zap_damage_ = whole("buzzer_damage");
    zap_water_ = whole("buzzer_water_damage");
    zap_ticks_ = whole("buzzer_shoot_timeout");
    zap_delay_ = whole("buzzer_const_frame");
    zap_range_ = whole("boostered_buzzer_range");
    field_wait_max_ = whole("forcefield_timeout");
    field_power_ = whole("force_field_initial_power");
    field_base_damage_ = whole("force_field_base_damage");
    field_low_ = value("force_field_tollerance1");
    field_high_ = value("force_field_tollerance2");
    for (int i = 0; i < kParts; ++i) {
        const auto legs = ini_values(reflux_ini, "Legs" + std::to_string(i));
        const auto found = legs.find("MaxWaterLevel");
        wade_[i] = found == legs.end() ? 0 : whole_number(found->second, "reflux.ini: MaxWaterLevel");  // 0x442e00
    }
}

// The same ground the picture is drawn with: the height steps of the corners, 75 each (0x4494f0).
bool World::iced(float x, float y) const {
    const Tile at = tile_of(x, y);
    return grid_.inside(at) && (grid_.at(at) & kIced) != 0;
}

float World::depth(float x, float y) const {
    // On ice the ground is level 0 (0x4494f4), though its surface is drawn where that of the water was.
    if (iced(x, y)) return 0;
    const float cx = std::min(std::max(x / kCell, 0.0f), grid_.width - 1.001f);
    const float cy = std::min(std::max(y / kCell, 0.0f), grid_.height - 1.001f);
    const int column = static_cast<int>(cx), row = static_cast<int>(cy);
    const float fx = cx - column, fy = cy - row;
    const uint8_t* upper = &levels_[static_cast<size_t>(row) * grid_.width + column];
    const uint8_t* lower = upper + grid_.width;
    return kLevel * ((upper[0] * (1 - fx) + upper[1] * fx) * (1 - fy) + (lower[0] * (1 - fx) + lower[1] * fx) * fy);
}

// ponytail: an amphibian that swims rises and falls in the picture only.
float World::sunk(const Robot& robot) const {
    if (flies(robot.legs)) return -robot.hover;
    const float below = depth(robot.x, robot.y);
    if (robot.legs == kHovercraft && below > 0 && (grid_.at(tile_of(robot.x, robot.y)) & kWater) != 0) return -30;
    return below - kRobotZ - robot.lift;
}

// rr_soft.exe 0x439f80: acid bites a robot that is down in it, water one whose legs do not wade that deep. Such a robot
// does nothing else in the tick.
bool World::soaks(const Robot& robot) const {
    const uint32_t flags = grid_.at(tile_of(robot.x, robot.y));
    const float below = depth(robot.x, robot.y) - kRobotZ;
    const bool hovers = robot.legs == kPropellerLegs || robot.legs == kAntigravLegs;
    if ((flags & kAcid) != 0 && below > kAcidDepth && !hovers) return true;
    // The hovercraft rides 30 above the water and never gets wet (0x44dde0).
    // Propeller and antigrav hover over whatever lies there (0x44daa0).
    if ((flags & kWater) == 0 || below < 0 || robot.legs == kHovercraft || hovers) return false;
    const int deep = 1 + ((flags & 0x10000) != 0) + ((flags & 0x20000) != 0) + ((flags & 0x1000000) != 0);
    return deep > wade_[robot.legs];
}

// rr_soft.exe 0x4f90e0: while a robot stands on the switch the wind grows by one a tick, else it drops by one. A fan
// pushes what is north of it further north and what is south of it further south, into water and acid as well, but not
// onto a taken cell or another robot.
// ponytail: the order among the fans and the robots' own ticks is not read; they blow first here.
void World::blow_fans() {
    if (fans_.empty()) return;
    const bool pressed = std::any_of(robots_.begin(), robots_.end(),
                                     [](const Robot& r) { return !r.dead && tile_of(r.x, r.y) == kFanSwitch; });
    // 0x4eb3f0: only the release is heard, unlike on the switch of a gate.
    if (fan_pressed_ && !pressed) hear(kFanSwitch.x * kCell + 100, kFanSwitch.y * kCell + 100, "but-stop", 100);
    fan_pressed_ = pressed;
    wind_ += pressed ? wind_ < wind_max_ : -(wind_ > 0);
    // Its switch has the same glow as one of a gate, up to the top and straight back down (0x4f90e0).
    fan_glow_ = std::clamp(fan_glow_ + (pressed ? fan_glow_speed_ : -fan_glow_speed_), 0, 0x40);
    if (wind_ == 0) return;
    ++fan_frame_;
    for (size_t i = 0; i < robots_.size(); ++i) {
        for (const Tile fan : fans_) {
            Robot& r = robots_[i];
            const Tile at = tile_of(r.x, r.y);
            if (r.dead || at.x < fan.x || at.x > fan.x + 1) continue;
            const bool north = at.y >= fan.y - 20 && at.y < fan.y, south = at.y >= fan.y + 3 && at.y <= fan.y + 11;
            if (!north && !south) continue;
            const float y = r.y + (north ? wind_north_ : wind_south_) * wind_ / wind_max_;
            unmark(static_cast<int>(i));
            if (room(r.x, y, i, robot_radius_)) {
                r.y = y;
                // North of a fan the walk ends too (the call of the legs there, not in the south).
                if (north) r.stepping = false, r.next = -1;
            }
            mark(static_cast<int>(i));
        }
    }
}

// Whether robots()[robot], taken off the grid, can be at (x, y): a free cell and no other robot within the radius.
bool World::room(float x, float y, size_t robot, float radius) const {
    const Tile at = tile_of(x, y);
    if (x < 0 || y < 0 || !grid_.inside(at) || (grid_.at(at) & kTaken) != 0) return false;
    return std::none_of(robots_.begin(), robots_.end(), [&](const Robot& o) {
        return !o.dead && &o != &robots_[robot] && (o.x - x) * (o.x - x) + (o.y - y) * (o.y - y) < radius * radius;
    });
}

// rr_soft.exe 0x497080: a robot the magnetic head has hit flies away from it, spinning, slower each tick, until it lies
// still or runs into something, which hurts it once more (with the weapon bonus of the thrower that destroys it). Its
// walk ends each tick. Its own tick has just put it back on its stance (0x4498f0), so the climb of the throw does not
// add up: it starts 20 high, sinks in a line and hops where it meets the ground.
void World::fling() {
    for (size_t i = 0; i < throws_.size(); ++i) {
        Throw& t = throws_[i];
        Robot& r = robots_[t.victim];
        bool over = r.dead;
        if (!over) {
            stop(static_cast<int>(t.victim));
            const float x = r.x + t.dx * t.speed, y = r.y + t.dy * t.speed;
            float z = depth(r.x, r.y) - kRobotZ + t.climb;  // downwards, as in the original
            const bool thrower = !robots_[t.from].dead;
            if (thrower) unmark(static_cast<int>(t.from));
            unmark(static_cast<int>(t.victim));
            // The first column and row of cells count as a wall, the last ones do not exist.
            bool clear = x >= kCell && y >= kCell && x <= (grid_.width - 1) * kCell && y < (grid_.height - 1) * kCell;
            for (const Tile o : {Tile{0, 0}, Tile{-1, 0}, Tile{1, 0}, Tile{0, -1}, Tile{0, 1}}) {
                const Tile at = tile_of(x + o.x * throw_radius_, y + o.y * throw_radius_);
                clear = clear && grid_.inside(at) && (grid_.at(at) & kTaken) == 0;
            }
            if (clear) r.x = x, r.y = y, r.heading = (r.heading + t.spin) & 255;
            mark(static_cast<int>(t.victim));
            if (thrower) mark(static_cast<int>(t.from));
            if (!clear) {
                hurt(static_cast<int>(t.victim), t.kill ? kKill : crash_damage_, t.from);
                blasts_.push_back({r.x, r.y, t.victim, false});
                blasts_.back().thrown = true;
                if (grid_.inside(tile_of(x, y)) && x >= 0 && y >= 0) hear(x, y, "colision");  // 0x497221
            }
            const float ground = depth(r.x, r.y);
            if (z > 0 && ground < z) {
                z = ground;
                t.climb = -t.climb * throw_bounce_;
                if (std::fabs(t.climb) <= throw_stops_) t.climb = 0, t.landed = true;
                ++t.bounces;
            }
            r.lift = ground - kRobotZ - z;
            t.speed += throw_slows_;
            t.climb += throw_falls_;
            t.spin = t.spin * throw_spin_decay_ >> 8;
            // Lying still it goes on hopping until the hop has died or it has made five.
            if (t.speed <= 0) t.speed = 0, over = t.landed || t.bounces > 4;
            over = over || !clear;
        }
        if (over) {
            r.lift = 0;
            throws_.erase(throws_.begin() + i--);
        }
    }
}

// rr_soft.exe 0x49fe70: a tick of a discharge. Every enemy on the line from the buzzer to where it aimed is hit, and a
// base there; one that stands in water passes it on.
void World::zap(const Shot& shot) {
    const Robot& from = robots_[shot.from];
    int last = -1;
    quarters(from.x, from.y, shot.x, shot.y, [&](int x, int y) {
        const int there = occupant_[(y / 4) * grid_.width + x / 4];
        if (there >= 0 && there != last && robots_[there].player != shot.player) {
            hurt(there, zap_damage_, shot.from);
            discharge(tile_of(robots_[there].x, robots_[there].y), shot.from);
        }
        last = there;
    });
    hit_base(shot.x, shot.y, shot.player, zap_damage_);
}

// rr_soft.exe 0x49f638: through the connected water, diagonally too, to every robot that stands in it.
void World::discharge(Tile start, size_t by) {
    if ((grid_.at(start) & kWater) == 0) return;
    std::vector<bool> seen(grid_.flags.size());
    std::vector<Tile> queue{start};
    seen[start.y * grid_.width + start.x] = true;
    for (size_t i = 0; i < queue.size(); ++i) {
        const Tile t = queue[i];
        const int there = occupant_[t.y * grid_.width + t.x];
        if (there >= 0 && tile_of(robots_[there].x, robots_[there].y) == t) hurt(there, zap_water_, by);
        for (const int dy : {-1, 0, 1})
            for (const int dx : {-1, 0, 1}) {
                const Tile n{t.x + dx, t.y + dy};
                if (!grid_.inside(n) || seen[n.y * grid_.width + n.x] || (grid_.at(n) & kWater) == 0) continue;
                seen[n.y * grid_.width + n.x] = true;
                queue.push_back(n);
            }
    }
}

// rr_soft.exe 0x4455f0: every forcefield_timeout ticks a head with a force field puts up a beam to every other such
// head of its player nearest to it, and takes down those that no longer hold. A head holds one while it stands, or
// while it walks with the weapon bonus on either end, and sees the other.
void World::link(int robot) {
    Robot& r = robots_[robot];
    if (--r.field_wait > 0) return;
    r.field_wait = field_wait_max_;
    const size_t self = static_cast<size_t>(robot);
    const auto linked = [&](size_t owner, size_t partner) {
        return std::any_of(fields_.begin(), fields_.end(),
                           [&](const Field& f) { return f.owner == owner && f.partner == partner; });
    };
    std::vector<std::pair<float, size_t>> others;  // the squared distance of every head it can reach
    if (!oiled(r, true) && (r.next < 0 || r.has(kWeaponBonus)))
        for (size_t i = 0; i < robots_.size(); ++i) {
            const Robot& o = robots_[i];
            if (i == self || o.dead || o.player != r.player || o.weapon != kForceField) continue;
            if ((o.next >= 0 && !o.has(kWeaponBonus) && !r.has(kWeaponBonus)) || !sees_robot(r, o.x, o.y)) continue;
            others.emplace_back((o.x - r.x) * (o.x - r.x) + (o.y - r.y) * (o.y - r.y), i);
        }
    float nearest = 1e10f;
    for (const auto& other : others) nearest = std::min(nearest, other.first);
    std::vector<size_t> wanted;  // those as near as the nearest, which hold no beam to this one
    for (const auto& [far, i] : others)
        if (far >= nearest * field_low_ && far <= nearest * field_high_ && !linked(i, self)) wanted.push_back(i);
    fields_.erase(std::remove_if(fields_.begin(), fields_.end(),
                                 [&](const Field& f) {
                                     return f.owner == self &&
                                            std::find(wanted.begin(), wanted.end(), f.partner) == wanted.end();
                                 }),
                  fields_.end());
    for (const size_t i : wanted)
        if (!linked(self, i)) {
            fields_.push_back({self, i});
            hear(r.x, r.y, "forcest");
            hear(robots_[i].x, robots_[i].y, "forcest");
        }
}

// rr_soft.exe 0x4a39a0, 0x4a315c: every tick a beam hurts each robot of another player that stands on its way, once a
// cell, and the first base of another one it comes near. The longer it is, the weaker.
void World::burn_fields() {
    fields_.erase(std::remove_if(fields_.begin(), fields_.end(),
                                 [&](const Field& f) { return robots_[f.owner].dead || robots_[f.partner].dead; }),
                  fields_.end());
    for (const Field f : fields_) {
        const Robot &a = robots_[f.owner], &b = robots_[f.partner];
        const float far = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
        const int power =
            far < kFieldFull ? field_power_ : static_cast<int>(std::lrint(field_power_ * kFieldFade / far));
        int last = -1;
        bool based = false;
        quarters(a.x, a.y, b.x, b.y, [&](int x, int y) {
            int there = occupant_[(y / 4) * grid_.width + x / 4];
            if (there >= 0 && there != last && robots_[there].player != a.player) {
                if (tile_of(robots_[there].x, robots_[there].y) == Tile{x / 4, y / 4})
                    hurt(there, power, static_cast<size_t>(-1));
                else
                    there = -1;  // only its step reaches here
            }
            last = there;
            if (!based)
                based = hit_base(x * 50.0f + 25, y * 50.0f + 25, a.player, field_base_damage_, Blast::kNobody, true);
        });
    }
}

// What the code of missions A5 and A6 puts on their maps.
// rr_soft.exe 0x4949d4: it is thrown over everything, at the height the robots stand.
Shot World::lob(int robot, float from_x, float from_y, float to_x, float to_y) {
    const Robot& r = robots_[robot];
    const float z = depth(r.x, r.y) - kRobotZ;
    const float dx = to_x - from_x, dy = to_y - from_y, dz = depth(to_x, to_y) - kRobotZ - z;
    const float far = std::max(1.0f, std::sqrt(dx * dx + dy * dy + dz * dz));
    float ticks = kLobTicks * far, speed = kLobSpeed;
    if (ticks < kLobShortest) ticks = kLobShortest, speed = far / kLobShortest;
    Shot shot{};
    shot.player = r.player;
    shot.power = r.has(kWeaponBonus) ? kStrongOilHit : kOilHit;
    shot.x = from_x, shot.y = from_y;
    shot.dx = kLobShare * speed * dx / far, shot.dy = kLobShare * speed * dy / far;
    shot.from = static_cast<size_t>(robot);
    shot.weapon = r.weapon;
    shot.z = z;
    shot.vz = (z - kFall * ticks * ticks / 2) / ticks;
    return shot;
}

void World::fire_nitro(int robot, float to_x, float to_y) {
    Robot& r = robots_[robot];
    const double angle = ((r.heading + r.turret) & 255) * 3.14159265358979323846 / 128;
    const float ahead = static_cast<float>(std::cos(angle)), across = static_cast<float>(std::sin(angle));
    const float side = r.other_barrel ? -1.0f : 1.0f;
    r.other_barrel = !r.other_barrel;
    const float sx = side * across, sy = -side * ahead;
    Shot shot = lob(robot, r.x + kNitroAhead * ahead + kNitroSide * sx, r.y + kNitroAhead * across + kNitroSide * sy,
                    to_x + kNitroAim * sx, to_y + kNitroAim * sy);
    const float off = 1 + static_cast<float>(draw(20) - 10) / 100;
    shot.dx *= off, shot.dy *= off, shot.vz *= off;
    shot.power = kNitroHit;
    shots_.push_back(std::move(shot));
}

void World::hear(float x, float y, const char* sound, float up) {
    Blast blast{x, y, Blast::kNobody, false};
    blast.sound = sound;
    blast.up = up;
    blasts_.push_back(blast);
}

// rr_soft.exe 0x4936d0 and 0x493ed0: the grenade goes off. Water freezes from the cell it lies on, ice there is held
// anew, and every robot of another player in range is frozen unless its legs keep it off the ground.
void World::burst_nitro(const Shot& shot) {
    if (!shot.sunk) {
        Blast cloud{shot.x, shot.y, Blast::kNobody, false};
        cloud.cloud = true;
        cloud.z = shot.z;
        cloud.sound = "nitrobum";
        blasts_.push_back(cloud);
    }
    const Tile at = tile_of(shot.x, shot.y);
    if ((grid_.at(at) & kIced) != 0) {
        // assumption: a sheet that thaws goes on thawing; the original puts a broken one in its place.
        for (Ice& ice : ice_)
            if (ice.left > 0) ice.left = ice_ticks_;
    } else if ((grid_.at(at) & kWater) != 0) {
        ice_.push_back({{{at}}, ice_ticks_});
    }
    const float range = static_cast<float>(nitro_range_);
    for (Robot& r : robots_) {
        const float dx = r.x - shot.x, dy = r.y - shot.y;
        if (r.dead || r.player == shot.player || off_the_ground(r.legs) || dx * dx + dy * dy >= range * range) continue;
        r.frozen = freeze_ticks_;
        hear(r.x, r.y, "freeze");
    }
}

// rr_soft.exe 0x495030: a sheet freezes every robot on a cell it reaches, its own ones and those in the air too.
void World::tick_ice() {
    under_.resize(grid_.flags.size());
    for (Ice& ice : ice_) {
        if (!ice.grown) {
            const std::vector<Tile> ring = ice.rings.back();
            for (const Tile t : ring) {
                const int there = occupant_[t.y * grid_.width + t.x];
                if (there >= 0 && tile_of(robots_[there].x, robots_[there].y) == t) robots_[there].frozen = ice_ticks_;
                uint32_t& flags = grid_.at(t);
                if ((flags & kIced) != 0) continue;
                under_[t.y * grid_.width + t.x] = flags;
                flags = (flags & ~kMelts) | kIced;
                // Under a robot the cell stays taken, and under anything that rises more than 10 above the ice.
                if ((flags & kRobot) != 0 || grid_.top(t.x * kCell + 100, t.y * kCell + 100) > 10) flags |= kTaken;
            }
            std::vector<Tile> next;
            for (const Tile t : ring)
                for (const int dy : {-1, 0, 1})
                    for (const int dx : {-1, 0, 1}) {
                        const Tile n{t.x + dx, t.y + dy};
                        if (grid_.inside(n) && (grid_.at(n) & (kWater | kAcid)) != 0 && (grid_.at(n) & kIced) == 0 &&
                            std::find(next.begin(), next.end(), n) == next.end())
                            next.push_back(n);
                    }
            if (next.empty())
                ice.grown = true;
            else
                ice.rings.push_back(std::move(next));
        } else if (ice.left > 0) {
            --ice.left;
        } else {
            for (const Tile t : ice.rings[ice.thawed++]) {
                uint32_t& flags = grid_.at(t);
                if ((flags & kIced) == 0) continue;
                flags = (flags & ~(kMelts | kIced)) | (under_[t.y * grid_.width + t.x] & kMelts);
                if ((flags & kRobot) != 0) flags |= kTaken;
            }
        }
    }
    ice_.erase(std::remove_if(ice_.begin(), ice_.end(), [](const Ice& i) { return i.thawed == i.rings.size(); }),
               ice_.end());
}

// rr_soft.exe 0x494c30: a tick of a grenade. It hurts what it flies by, is lost in water, acid and pits, hops and lies
// still for a moment before it spills (0x494114).
void World::roll(Shot& shot) {
    const bool nitro = shot.weapon == kNitro;
    if (nitro) ++shot.age;  // the picture of its model
    if (shot.rest >= 0) {
        if (++shot.rest < (nitro ? nitro_fuse_ : oil_fuse_)) return;
        if (nitro) {
            burst_nitro(shot);
            shot.left = -1;
            return;
        }
        puddles_.push_back({shot.x, shot.y, shot.player, shot.power == kStrongOilHit, oil_ticks_});
        shot.left = -1;
        return;
    }
    shot.x += shot.dx;
    shot.y += shot.dy;
    shot.z += shot.vz;
    shot.vz += kFall;
    const Tile at = tile_of(shot.x, shot.y);
    if (shot.x < 0 || shot.y < 0 || !grid_.inside(at)) {
        shot.left = -1;
        return;
    }
    int passed = -1;
    for (size_t i = 0; i < robots_.size(); ++i) {
        const Robot& r = robots_[i];
        const float dx = r.x - shot.x, dy = r.y - shot.y;
        if (!r.dead && r.player != shot.player && dx * dx + dy * dy < kPassed * kPassed) passed = static_cast<int>(i);
    }
    if (passed >= 0 && passed != shot.through) hurt(passed, shot.power, shot.from);
    shot.through = passed;
    // A nitrogrenade that hits a base is gone without bursting.
    if (nitro && hit_base(shot.x, shot.y, shot.player, shot.power, shot.from)) {
        shot.left = -1;
        return;
    }
    if (shot.z <= 0) return;
    const bool liquid = (grid_.at(at) & (kWater | kAcid)) != 0;
    if (!nitro && (liquid || (grid_.at(at) & kPit) != 0)) {
        shot.left = -1;
        return;
    }
    const float ground = depth(shot.x, shot.y);
    if (ground < shot.z) {
        shot.z = ground;
        if (nitro && liquid) {  // it bursts in the next tick
            shot.sunk = true;
            shot.rest = nitro_fuse_;
            return;
        }
        shot.vz = -std::fabs(shot.vz) * (nitro ? kNitroBounce : kBounce);
        shot.dx *= kBounce, shot.dy *= kBounce;
        if (nitro) {
            shot.vz += static_cast<float>(draw(0x10000)) * 1e-5f;
            hear(shot.x, shot.y, "nitrob");
        }
    }
    if (std::fabs(shot.z - ground) < kLies && std::fabs(shot.vz) < kFall) shot.rest = 0;
}

// rr_soft.exe 0x43f8d0: whether a robot stands in oil of others, of the one kind or the other. Its own oil on the same
// cell takes the effect away.
bool World::oiled(const Robot& robot, bool strong) const {
    const Tile at = tile_of(robot.x, robot.y);
    bool in = false;
    for (const Puddle& p : puddles_) {
        const Tile middle = tile_of(p.x, p.y);
        if (std::abs(at.x - middle.x) > oil_range_ || std::abs(at.y - middle.y) > oil_range_) continue;
        if (p.player == robot.player) return false;
        in |= p.strong == strong;
    }
    return in;
}

void World::set_the_stage() {
    if (side_ == 1) return set_terraflux_stage();
    if (red_star(16)) set_alien_stage();
    if (red_star(5)) {
        fans_.assign(std::begin(kFans), std::end(kFans));
        // 0x4f8910, 0x4f8740: six spider buzzers with the range booster and the weapon bonus. They never move.
        for (const Tile at : {Tile{7, 10}, Tile{13, 11}, Tile{18, 11}, Tile{25, 11}, Tile{34, 11}, Tile{42, 11}}) {
            place(1, 11, 11, at, kRangeBooster);
            robots_.back().bonuses |= 1 << kWeaponBonus;
        }
    }
    if (red_star(6)) {  // 0x4f9d20
        drop_bonus(kDefenseBonus, {9, 3});
        drop_bonus(kWeaponBonus, {42, 30});
    }
    if (red_star(7)) {  // 0x4fa790
        for (const Tile at : {Tile{25, 5}, Tile{24, 9}, Tile{33, 5}, Tile{32, 9}}) drop_bonus(kSpeedBonus, at);
        // The robots of the computer before the gate have the weapon and the defense bonus.
        for (Robot& r : robots_) {
            const Tile at = tile_of(r.x, r.y);
            if (at.x >= 30 && at.x < 70 && at.y >= 37 && at.y <= 80)
                r.bonuses |= 1 << kWeaponBonus | 1 << kDefenseBonus;
        }
    }
    if (red_star(8)) {  // 0x4faa80: eight squads of the computer around the map, on the cells that are free
        struct Block {
            int left, right, top, bottom;
        };
        constexpr Block kSquads[8] = {{1, 2, 5, 8},     {37, 38, 5, 9}, {31, 34, 1, 2}, {36, 37, 30, 33},
                                      {29, 32, 37, 38}, {6, 9, 37, 38}, {1, 2, 31, 34}, {6, 9, 1, 2}};
        constexpr int kLegsOfSquads[3] = {8, 11, 12};
        for (int squad = 0; squad < 8; ++squad) {
            const Block& block = kSquads[squad];
            // Buzzers and erasers in turn, and at most one pulse gun, the last of thirteen to draw from.
            // ponytail: drawn with the game's random number, the original takes the one of the C library.
            int choices = 13;
            for (int y = block.top; y <= block.bottom; ++y)
                for (int x = block.left; x <= block.right; ++x) {
                    const int pick = draw(choices), legs = kLegsOfSquads[draw(3)];
                    const int weapon = pick == 12 ? 9 : pick % 2 != 0 ? 10 : 11;
                    if (pick == 12) --choices;
                    if ((grid_.at({x, y}) & kTaken) != 0) continue;
                    robots_[place(1, weapon, legs, {x, y})].patrol = squad;
                }
        }
        drop_bonus(kWeaponBonus, {20, 14});
        drop_bonus(kWeaponBonus, {19, 25});
        waits_ = 80;
        for (int i = 0; i < 8; ++i) {
            const int a = draw(8), b = draw(8);
            std::swap(squads_[a], squads_[b]);
        }
    }
    if (red_star(9)) {  // 0x4fbc20
        drop_bonus(kWeaponBonus, {37, 31});
        drop_bonus(kWeaponBonus, {21, 1});
        drop_bonus(kDefenseBonus, {22, 10});
        drop_bonus(kSpeedBonus, {6, 23});
        waits_ = 80;
    }
    if (red_star(10)) {  // 0x4fc840
        drop_bonus(kWeaponBonus, {2, 12});
        drop_bonus(kWeaponBonus, {36, 37});
    }
    if (red_star(12)) drop_bonus(kWeaponBonus, {6, 29});  // 0x4fd560
    if (red_star(14))                                     // 0x4ffef0
        for (const Tile at : {Tile{15, 10}, Tile{34, 10}, Tile{15, 13}, Tile{34, 13}}) drop_bonus(kSpeedBonus, at);
    if (red_star(15))  // 0x5013a0
        for (const Tile at :
             {Tile{10, 37}, Tile{46, 6}, Tile{47, 6}, Tile{46, 7}, Tile{47, 7}, Tile{46, 8}, Tile{47, 8}})
            drop_bonus(kWeaponBonus, at);
}

}  // namespace rr
