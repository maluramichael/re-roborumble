// Terraflux 1: eight robots of the computer with homing missiles in a pen.
#include "game/ai_helpers.h"
#include "game/world.h"

namespace rr {

// rr_soft.exe 0x5015b0
void World::terraflux_stage_1() {
    drop_bonus(kDefenseBonus, {9, 2});
}

// 0x5014a0: a robot of the computer goes for the nearest enemy it sees that carries no eraser (0x440720). Without one
// it walks back to the cell it appeared on. None of them calls the others.
void World::terraflux_1() {
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        const Robot& r = robots_[i];
        if (r.dead || r.player == human_ || r.order >= 0) continue;
        const int enemy =
            nearest_seen(robots_, r, [&](const Robot& other) { return other.weapon != kEraser && targets(r, other); });
        if (enemy >= 0)
            attack(i, enemy);
        else if (r.next < 0 && tile_of(r.x, r.y) != r.start)
            move(i, r.start);
    }
}

}  // namespace rr
