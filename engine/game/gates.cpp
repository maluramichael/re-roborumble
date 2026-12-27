// The floor switches of a map (.trg) and the gates they open. Read from rr_soft.exe (docs/exploration.md, "Tore und
// Bodenschalter"): 0x4eacf0 links them, 0x4ea9a0 presses, 0x4a9550 and 0x4a9340 run the gate.
// ponytail: only switches of type 0, held down; type 1 latches and is in no mission built so far.
#include <algorithm>

#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/text.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr uint32_t kClosed = 0x8800021;  // the flags of the door cell of a shut gate, 'H' of the mask
constexpr int kHold = 100;               // ticks a gate stays open after the last robot left its switches
constexpr Tile kDoors[4] = {{2, 0}, {0, 2}, {-2, 0}, {0, -2}};  // from the cell of the gate, by its turn

// Mission A16 (rr_soft.exe 0x5166b0, 0x513ce0): two groups of five switch cells in a plus, the parts of its glow in
// this order, the middle one third. Its gates shut three cells with 0x800001 while less than half open.
constexpr Tile kPlus[5] = {{0, -1}, {-1, 0}, {0, 0}, {1, 0}, {0, 1}};
constexpr Tile kGroups[2] = {{49, 56}, {40, 74}};
constexpr int kGlowTop = 0x40, kOpenWide = 30, kPassable = 15;
constexpr uint32_t kShutDoor = 0x800001;

}  // namespace

void World::load_gates(const PakSet& paks, const Map& map) {
    const std::map<std::string, ObstacleClass> classes = load_obstacle_classes(paks);
    for (const Trigger& trigger : map.triggers) {
        const Tile at{trigger.obstacle_x, trigger.obstacle_y};
        const auto object = std::find_if(map.objects.begin(), map.objects.end(), [&](const MapObject& o) {
            return o.x == at.x && o.y == at.y && lower(o.kind) == lower(trigger.name);
        });
        if (object == map.objects.end()) continue;
        // Every switch cell that is linked to something glows, gate or not (0x4eacf0).
        const Tile plate{trigger.x, trigger.y};
        if (std::none_of(plates_.begin(), plates_.end(), [&](const Plate& p) { return p.at == plate; }))
            plates_.push_back({plate});
        const auto type = classes.find(lower(trigger.name));
        if (type == classes.end() || !type->second.switched) continue;
        auto gate = std::find_if(gates_.begin(), gates_.end(), [&](const Gate& g) { return g.at == at; });
        if (gate == gates_.end()) {
            const ObstacleClass& c = type->second;
            Gate added;
            added.at = at;
            added.door = {at.x + kDoors[object->rotation & 3].x, at.y + kDoors[object->rotation & 3].y};
            added.open_frame = c.open_frame;
            added.shut_frame = c.shut_frame;
            added.frames = static_cast<int>(parse_animation(paks.read("elements/" + c.model + ".msa")).frames.size());
            if (!grid_.inside(added.door) || added.frames == 0) continue;
            gate = gates_.insert(gates_.end(), added);
        }
        gate->switches.push_back({trigger.x, trigger.y});
    }
}

std::vector<Glow> World::glows() const {
    std::vector<Glow> out;
    for (const Plate& plate : plates_)
        for (const int phase : plate.glows) out.push_back({plate.at, phase});
    if (fan_glow_ > 0) out.push_back({kFanSwitch, fan_glow_});
    for (int i = 0; i < 10; ++i) {
        const Tile middle = kGroups[i / 5], by = kPlus[i % 5];
        if (alien_glow_[i] > 0) out.push_back({{middle.x + by.x, middle.y + by.y}, alien_glow_[i], i % 5});
    }
    return out;
}

void World::move_gates() {
    // rr_soft.exe 0x4ea9a0: each press lights a new glow and lets the old ones of the switch come back to the top,
    // each release sends them all on to their end.
    for (Plate& plate : plates_) {
        const bool held = std::any_of(robots_.begin(), robots_.end(), [&](const Robot& r) {
            return !r.dead && Tile{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200} == plate.at;
        });
        if (held != plate.held) plate.cap = held ? 0x40 : 0x80;
        if (held && !plate.held) plate.glows.push_back(0);
        if (held != plate.held)  // 0x4eab60, 0x4eabbd
            hear(plate.at.x * 200.0f + 100, plate.at.y * 200.0f + 100, held ? "but-on" : "but-stop", 100);
        plate.held = held;
        for (int& phase : plate.glows) phase = std::min(phase + glow_speed_, plate.cap);
        plate.glows.erase(std::remove(plate.glows.begin(), plate.glows.end(), 0x80), plate.glows.end());
    }
    for (Gate& gate : gates_) {
        if (gate.alien >= 0) {  // 0x5176f0: a picture a tick, and what is under it while it shuts is crushed
            const int was = gate.frame;
            if (alien_open_[gate.alien] && gate.frame < kOpenWide) ++gate.frame;
            if (gate.frame >= kPassable) {
                if (was < kPassable)
                    for (int x = -1; x <= 1; ++x) grid_.at({gate.door.x + x, gate.door.y}) &= ~kShutDoor;
            } else {
                const int there = occupant_[gate.door.y * grid_.width + gate.door.x];
                if (there >= 0) hurt(there, 10000000, robots_.size());
            }
            continue;
        }
        int on = 0;
        for (const Robot& r : robots_)
            if (!r.dead)
                on += std::count(gate.switches.begin(), gate.switches.end(),
                                 Tile{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200}) != 0;
        if (on == 0 && gate.on > 0 && gate.hold == 0) gate.hold = kHold;
        if (gate.hold > 0) --gate.hold;
        gate.on = on;

        const bool open = on > 0 || gate.hold > 0;
        if (open != gate.open) {
            // The way is free or shut at once, the doors follow.
            gate.open = open;
            if (open) {
                grid_.at(gate.door) &= ~kClosed;
            } else {
                const int there = occupant_[gate.door.y * grid_.width + gate.door.x];
                if (there >= 0) hurt(there, 10000, robots_.size());  // crushed: nobody's kill
                grid_.at(gate.door) |= kClosed;
            }
        }
        const Gate::State goal = gate.open ? Gate::kOpen : Gate::kShut;
        if (gate.state == Gate::kClosing || gate.state == Gate::kOpening) {
            gate.frame = (gate.frame + 1) % gate.frames;
            if (gate.frame == (gate.state == Gate::kClosing ? gate.shut_frame : gate.open_frame))
                gate.state = gate.state == Gate::kClosing ? Gate::kShut : Gate::kOpen;
        } else if (gate.state != goal) {
            gate.state = gate.state == Gate::kShut ? Gate::kOpening : Gate::kClosing;
            hear(gate.at.x * 200.0f + 100, gate.at.y * 200.0f + 100, "gate", 100);  // 0x4a94a8
        }
    }
}

void World::set_alien_stage() {
    // The eastern strip of the map is shut off, the goal beyond the last gate is free.
    for (int y = 0; y < grid_.height; ++y) grid_.at({78, y}) |= 0x2800001;
    for (int y = 85; y <= 88; ++y)
        for (int x = 39; x <= 41; ++x) grid_.at({x, y}) &= ~kShutDoor;
    const auto gate = [&](Tile at, Tile door, int group) {
        Gate added;
        added.at = at;
        added.door = door;
        added.frames = kOpenWide + 1;
        added.alien = group;
        gates_.push_back(added);
        for (int x = -1; x <= 1; ++x) grid_.at({door.x + x, door.y}) |= kShutDoor;
    };
    for (int y = 59; y <= 62; ++y) gate({37, y}, {40, y}, 0);
    gate({37, 84}, {37, 84}, 1);
    shield_ = true;
    // Three robots of the computer that nothing destroys, each with the speed booster.
    constexpr Tile kStarts[3] = {{66, 3}, {68, 12}, {76, 12}};
    for (int i = 0; i < 3; ++i)
        robots_[place(3, kAlienHead, kAlienLegs, kStarts[i], kSpeedBooster)].patrol = i == 0 ? 1000 : 2000;
}

// rr_soft.exe 0x513ce0, 0x515ec0, 0x513c50: a glow rises while a robot stands on its cell and falls when it leaves,
// ten steps a tick. All five of a group up at once open its gates for good; an alien on the middle one holds all five.
// The shield burns every robot inside it every tick, a folded cube and the aliens excepted.
void World::work_alien_switches() {
    std::array<const Robot*, 10> on{};
    for (size_t i = 0; i < robots_.size(); ++i) {
        const Robot& r = robots_[i];
        if (r.dead) continue;
        const Tile at{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
        for (int k = 0; k < 10; ++k)
            if (at == Tile{kGroups[k / 5].x + kPlus[k % 5].x, kGroups[k / 5].y + kPlus[k % 5].y}) on[k] = &r;
        if (shield_ && at.x >= 47 && at.x <= 51 && at.y >= 54 && at.y <= 58)
            hurt(static_cast<int>(i), 0x181cd, robots_.size());
    }
    for (int group = 0; group < 2; ++group) {
        const Robot* middle = on[group * 5 + 2];
        if (middle && !middle->dead && middle->weapon == kAlienHead) alien_held_[group] = true;
        bool all = true;
        for (int k = group * 5; k < group * 5 + 5; ++k) {
            const int goal = alien_held_[group] || (on[k] && !on[k]->dead) ? kGlowTop : 0;
            alien_glow_[k] += std::clamp(goal - alien_glow_[k], -glow_speed_, glow_speed_);
            all &= alien_glow_[k] > 0;
        }
        alien_open_[group] = alien_open_[group] || all;
    }
}

}  // namespace rr
