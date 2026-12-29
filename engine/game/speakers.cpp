#include "game/speakers.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

#include "assets/text.h"
#include "game/grid.h"

namespace rr {
namespace {

constexpr float kLevel = 75;
constexpr float kTogether = 2000;  // adjust.ini: static_sound_identity_dist

// The numbers obstcls.ini uses, as the original loads them (0x51c6f0).
const char* name_of(int number) {
    switch (number) {
        case 43:
            return "air-in";
        case 44:
            return "air-out";
        case 45:
            return "fan";
        case 46:
            return "steam";
        case 100:
            return "fan2";
        default:
            return nullptr;
    }
}

float between(const Place& a, const Place& b) {
    return std::hypot(std::hypot(a.x - b.x, a.y - b.y), a.z - b.z);
}

Place middle_of(const std::vector<Place>& places) {
    Place sum;
    for (const Place& p : places) sum.x += p.x, sum.y += p.y, sum.z += p.z;
    const float count = static_cast<float>(places.size());
    return {sum.x / count, sum.y / count, sum.z / count};
}

}  // namespace

std::vector<Speaker> load_speakers(const PakSet& paks, const Map& map) {
    const std::map<std::string, ObstacleClass> classes = load_obstacle_classes(paks);
    std::map<std::string, std::vector<Place>> places;  // of the objects of each class
    for (const MapObject& object : map.objects)
        places[lower(object.kind)].push_back({static_cast<float>(object.x) * kCell + kCell / 2,
                                              static_cast<float>(object.y) * kCell + kCell / 2,
                                              -static_cast<float>(object.flags) * kLevel});
    std::vector<Speaker> out;
    for (const auto& [kind, all] : places) {
        const auto type = classes.find(kind);
        if (type == classes.end()) continue;
        std::vector<std::vector<Place>> groups;
        for (const Place& place : all) {
            const auto group = std::find_if(groups.begin(), groups.end(), [&](const std::vector<Place>& g) {
                return std::all_of(g.begin(), g.end(), [&](const Place& p) { return between(p, place) <= kTogether; });
            });
            if (group == groups.end())
                groups.push_back({place});
            else
                group->push_back(place);
        }
        for (const ObstacleSound& sound : {type->second.sound, type->second.still_sound}) {
            // Without a number of frames it never starts: the fans are silent, as in the original.
            if (sound.every <= 0 || sound.start < 0 || !name_of(sound.number)) continue;
            for (const std::vector<Place>& group : groups)
                out.push_back(
                    {name_of(sound.number), middle_of(group), std::min(sound.volume, 0), sound.start, sound.every});
        }
    }
    return out;
}

}  // namespace rr
