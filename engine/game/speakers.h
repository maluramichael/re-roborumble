// The obstacles of a map that make a noise at regular times: the air pumps and the steam (obstcls.ini).
#pragma once
#include <string>
#include <vector>

#include "assets/map.h"
#include "assets/pak.h"
#include "game/hearing.h"

namespace rr {

struct Speaker {
    std::string name;  // of wav/, without the ending
    Place at;
    int volume = 0;            // in hundredths of a decibel
    int start = 0, every = 1;  // in ticks
    // Whether it starts anew as tick `tick` of the mission runs (rr_soft.exe 0x4a8130, 0x45d900).
    bool due(int tick) const { return tick % every == (every - start % every) % every; }
};

// Those of a class that all lie close together are one, in their middle (rr_soft.exe 0x4a6570).
std::vector<Speaker> load_speakers(const PakSet& paks, const Map& map);

}  // namespace rr
