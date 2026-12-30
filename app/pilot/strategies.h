// One strategy a mission, for campaign.cpp.
#pragma once
#include "pilot.h"

namespace rr::pilot {

// A new Terraflux campaign up to its running mission 1.
bool start_terraflux(Player& player);
void overrun(Player& player, float reach, float guard = 0, int legs = 0, int wave = 1);
void storm(Player& player);
void hold_the_ring(Player& player);
void shut_the_cubes(Player& player);
void corner_the_jets(Player& player);
void slip_past_the_cars(Player& player);
void bomb_the_far_base(Player& player);
void strike_first(Player& player);
void open_the_way(Player& player);

}  // namespace rr::pilot
