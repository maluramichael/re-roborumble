#pragma once

#include "assets/map.h"

namespace rr {

constexpr int kStormDrainLevel = -1;
constexpr int kStormDrainSide = 1;

Map storm_drain_map();
std::vector<Base> storm_drain_bases();

}  // namespace rr
