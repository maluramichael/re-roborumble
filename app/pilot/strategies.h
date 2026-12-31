// One strategy a mission, for campaign.cpp.
#pragma once
#include "pilot.h"

namespace rr::pilot {

// The end of a mission as a line of the report.
void tell(const Watch& watch, int level, const rr::World& world);

// A new Terraflux campaign up to its running mission 1.
bool start_terraflux(Player& player);
// ... played, won and saved in `folder` (slot 3), pictures of it into `shots` unless empty: mission 2 is next.
bool save_after_terraflux_1(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots);
void lure_through_the_passage(Player& player);
void hold_the_island(Player& player);
void open_the_gate(Player& player);
// ... and mission 2, saved: mission 3 is next.
bool save_after_terraflux_2(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots);
// ... and mission 3, saved: mission 4 is next.
bool save_after_terraflux_3(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots);
// ... and mission 4, saved: mission 5 is next.
bool save_after_terraflux_4(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots);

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
