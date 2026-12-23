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
        plate.held = held;
        for (int& phase : plate.glows) phase = std::min(phase + glow_speed_, plate.cap);
        plate.glows.erase(std::remove(plate.glows.begin(), plate.glows.end(), 0x80), plate.glows.end());
    }
    for (Gate& gate : gates_) {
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
                if (there >= 0) hurt(there, 10000, robots_.size(), true);  // crushed: nobody's kill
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
        }
    }
}

}  // namespace rr
