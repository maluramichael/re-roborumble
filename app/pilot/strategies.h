// One strategy a mission, for campaign.cpp.
#pragma once
#include "pilot.h"

namespace rr::pilot {

// The end of a mission as a line of the report.
void tell(const Watch& watch, int level, const rr::World& world);

// A new Terraflux campaign up to its running mission 1.
bool start_terraflux(Player& player);
// Where a campaign is played: saved in `folder` (slot 3), pictures of it into `shots` unless empty.
struct Campaign {
    const rr::PakSet& paks;
    rr::Renderer& renderer;
    const Watch& watch;
    std::string folder, shots;
};
// A new Terraflux campaign, won and saved up to and with this mission: the next one is up.
bool save_after_terraflux_1(const Campaign& campaign);
bool save_after_terraflux_2(const Campaign& campaign);
bool save_after_terraflux_3(const Campaign& campaign);
bool save_after_terraflux_4(const Campaign& campaign);
bool save_after_terraflux_5(const Campaign& campaign);
bool save_after_terraflux_6(const Campaign& campaign);
bool save_after_terraflux_7(const Campaign& campaign);
bool save_after_terraflux_8(const Campaign& campaign);
void lure_through_the_passage(Player& player);
void hold_the_island(Player& player);
void open_the_gate(Player& player);
void raid_two_bases(Player& player);
void outrange_the_guards(Player& player);
void drive_past_them(Player& player);
void rush_the_computer_base(Player& player);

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
