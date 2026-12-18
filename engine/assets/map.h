// A map is the folder maps/<name>/ with files of the same name: the ground (.bf with the texture names of .dct), the
// obstacles on it (.map, their classes in obstcls.dat), lights (.lts), shadow, ambient light and fog (.ini), floor
// switches (.trg) and the robots that stand there at the start (.ir). All distances are in units of which a cell has
// 200. In the ground and the models z grows upwards, the z of the lights and of lightZ grows downwards.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets/pak.h"

namespace rr {

struct Cell {
    uint16_t texture;  // index into Battlefield::textures
    std::array<uint8_t, 7>
        rest;  // bytes 2 to 8 of the cell; rest[4] is the height step of the corner (0 to 4, downwards)
};

struct Battlefield {
    int width = 0, height = 0;          // in cells
    std::vector<Cell> cells;            // row by row
    std::vector<std::string> textures;  // names of bkg/<name>.3df; some files of the list do not exist
};

struct MapObject {
    std::string kind;  // a class of obstcls.dat
    int x, y;          // cell
    int rotation;      // quarter turns, one object of the game says 4
    int flags;         // 0 to 4: that many height steps of 75 downwards
};

struct Light {
    float x, y, z;
    float r, g, b;
    float intensity, range;
    int shadow;
};

struct MapSettings {
    float light_x = 0, light_y = 0, light_z = 0;  // where the shadows fall from
    int shadow_level = 0;                         // 0: the file has none
    float ground_ambient = 0, object_ambient = 0;
    float fog_scale = 0;
    int fog_color = 0;
};

struct Trigger {
    int x, y;                    // the switch
    int obstacle_x, obstacle_y;  // what it moves
    int type;
    std::string name;  // gateani or switch
};

// One line of a .ir. Probably x, y, player, weapon, legs, booster.
using StartRobot = std::array<int, 6>;

struct Map {
    Battlefield field;
    std::vector<MapObject> objects;
    std::vector<Light> lights;
    MapSettings settings;
    std::vector<Trigger> triggers;
    std::vector<StartRobot> robots;
};

struct ObstacleClass {
    std::string model;     // elements/<model>.msh
    int width, depth;      // in cells
    std::string still;     // elements/<still>.msh while an animated object rests, may be empty
    float light_mult = 1;  // lightMult of obstcls.ini
};

// All of these throw std::runtime_error on a file they cannot read.
std::vector<std::string> map_names(const PakSet& paks);
Battlefield load_battlefield(const PakSet& paks, const std::string& name);
Map load_map(const PakSet& paks, const std::string& name);
// obstcls.dat with the light of obstcls.ini, by class name in lower case.
std::map<std::string, ObstacleClass> load_obstacle_classes(const PakSet& paks);

}  // namespace rr
