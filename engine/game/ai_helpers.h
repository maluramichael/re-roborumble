#pragma once

// What the computer opponents of every campaign ask about the robots around one of theirs.
#include <vector>

#include "game/world.h"

namespace rr {

// The nearest living robot among those `from` sees and `accept` takes, -1 if there is none.
template <class Accept>
int nearest_seen(const std::vector<Robot>& robots, const Robot& from, Accept accept) {
    int nearest = -1;
    float best = 0;
    for (const int v : from.seen) {
        const float dx = robots[v].x - from.x, dy = robots[v].y - from.y, far = dx * dx + dy * dy;
        if (!robots[v].dead && accept(robots[v]) && (nearest < 0 || far < best)) nearest = v, best = far;
    }
    return nearest;
}
int nearest_seen(const std::vector<Robot>& robots, const Robot& from);

int seen_alive(const std::vector<Robot>& robots, const Robot& from);

// The nearest robot of another player anywhere, with `weapon` if given.
int nearest_enemy(const std::vector<Robot>& robots, const Robot& from, int weapon = -1);

}  // namespace rr
