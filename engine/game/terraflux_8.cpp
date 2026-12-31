// Terraflux 8: the computer builds Oiler guards and Homing Missiles on 4-Tires, gathers them in the tunnels, then
// advances its convoys through two switch-controlled gates.
#include "game/world.h"

namespace rr {
// rr_soft.exe 0x508cc0 offers Eraser, Buzzer and Disrupter, Spider and Jet-Car, and enables rain.
void World::terraflux_stage_8() {
    for (int y = 11; y <= 13; ++y) {
        const Tile at{28, y};
        add({0, kOiler, kFourTires, kSpeedBooster, (static_cast<float>(at.x) + 0.5f) * kCell,
             (static_cast<float>(at.y) + 0.5f) * kCell});
        robots_.back().patrol = 7;
    }
}
}  // namespace rr
