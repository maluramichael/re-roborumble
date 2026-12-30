#pragma once

// What the computer opponents of every campaign ask about the robots around one of theirs.
#include <vector>

#include "game/world.h"

namespace rr {

// The nearest living robot among those `from` sees, -1 if there is none.
int nearest_seen(const std::vector<Robot>& robots, const Robot& from);

int seen_alive(const std::vector<Robot>& robots, const Robot& from);

// The nearest robot of another player anywhere, with `weapon` if given.
int nearest_enemy(const std::vector<Robot>& robots, const Robot& from, int weapon = -1);

}  // namespace rr
