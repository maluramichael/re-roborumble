// Which code a mission of Terraflux, the second campaign, runs (docs/terraflux.md). Each mission has a file of its own.
#include "game/world.h"

namespace rr {

// What the code of the mission lays and places besides the table of world.cpp.
void World::set_terraflux_stage() {
    if (terraflux(1)) terraflux_stage_1();
    if (terraflux(3)) terraflux_stage_3();
    if (terraflux(4)) terraflux_stage_4();
    if (terraflux(5)) terraflux_stage_5();
    if (terraflux(6)) terraflux_stage_6();
    if (terraflux(7)) terraflux_stage_7();
    if (terraflux(8)) terraflux_stage_8();
}

// Its computers. The human is player 1.
void World::think_terraflux() {
    if (terraflux(1)) terraflux_1();
    if (terraflux(2)) terraflux_2();
    if (terraflux(3)) terraflux_3();
    if (terraflux(4)) terraflux_4();
    if (terraflux(5)) terraflux_5();
    if (terraflux(6)) terraflux_6();
    if (terraflux(7)) terraflux_7();
    if (terraflux(8)) terraflux_8();
}

}  // namespace rr
