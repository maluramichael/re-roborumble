// The debriefing after a won mission: what the report of the advisor says and what the victory pays, as read from
// rr_soft.exe (docs/exploration.md, "Missionsende").
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/world.h"

namespace rr {

// The records of hiscores.dat for one mission. The original never writes them.
struct Records {
    int seconds = 0, efficiency = 0, energy = 0;  // energy: the stage of the base, 0 to 3
};

// Lines "side a 1: 195 100 3". Throws std::runtime_error if the mission is missing.
Records parse_records(const std::vector<uint8_t>& hiscores_dat, int side, int level);

struct Report {
    int level = 1;  // of the mission won
    int seconds = 0;
    Records record;
    int time_bonus = 0, energy = 0, energy_bonus = 0;
    int produced = 0, destroyed = 0, efficiency = 0, efficiency_bonus = 0;
    // Per player: shots fired, the longest and the shortest life of a robot in seconds, the most kills of one robot.
    std::array<int, 2> shots{}, most{}, least{}, best{};  // own and enemy
    int bonus() const { return time_bonus + energy_bonus + efficiency_bonus; }
};

Report make_report(const World& world, const Records& record, int level, int seconds);

// "$6 500 000"
std::string money_text(int amount);

// Puts the values into a line of the advisor: "|NAME" is replaced where it stands, "\name" keeps the backslash before
// the value, which the report sets in a column of its own. lang is lang.ini, starting with a line break.
std::string fill_report(std::string line, const Report& report, const std::string& lang);

}  // namespace rr
