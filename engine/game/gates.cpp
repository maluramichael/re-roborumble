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
        const auto type = classes.find(lower(trigger.name));
        if (type == classes.end() || !type->second.switched) continue;
        const Tile at{trigger.obstacle_x, trigger.obstacle_y};
        auto gate = std::find_if(gates_.begin(), gates_.end(), [&](const Gate& g) { return g.at == at; });
        if (gate == gates_.end()) {
            const auto object = std::find_if(map.objects.begin(), map.objects.end(), [&](const MapObject& o) {
                return o.x == at.x && o.y == at.y && lower(o.kind) == lower(trigger.name);
            });
            if (object == map.objects.end()) continue;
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

void World::move_gates() {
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
