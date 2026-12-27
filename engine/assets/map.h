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

constexpr uint16_t kNoTexture = 0xFFFF;

// The nine bytes of a cell of the ground.
struct Cell {
    uint16_t texture;           // index into Battlefield::textures
    uint16_t liquid;            // the second layer: water, acid or ice in a pit, kNoTexture without
    uint8_t turn, liquid_turn;  // how the texture lies in the cell: quarter turns 0 to 3, +4 mirrored u, +8 mirrored v
    uint8_t level;              // height step of the corner at the top left of the cell, 0 to 4 downwards
    std::array<uint8_t, 2> jitter;  // shift of that corner in x and y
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
    std::vector<uint8_t> diagonals;  // .flp: a set bit splits the cell from its top right to its bottom left
};

// sound, soundStartFrame, soundFrameCnt and soundAttenuation of obstcls.ini.
struct ObstacleSound {
    int number = -1;           // as the original counts its sounds, -1 none
    int start = 0, every = 0;  // in ticks, 0: never
    int volume = 0;
};

struct ObstacleClass {
    std::string model;     // elements/<model>.msh
    int width, depth;      // in cells
    std::string still;     // elements/<still>.msh while an animated object rests, may be empty
    float light_mult = 1;  // lightMult of obstcls.ini
    // The rest of obstcls.ini is for the part that moves on an animated class: its turn (256 is a full one), how far
    // below the floor it stands, its scale, its middle, where it stands for each quarter turn of the object, the height
    // of its light above the floor as a negative number, whether that light comes from all sides alike, and whether a
    // switch opens it (a gate).
    int angle = 0;
    float level = 0, scale = 1, center_x = 0, center_y = 0, light_level = -100;
    std::array<std::array<float, 2>, 4> place{};
    bool ambient = false, switched = false;
    int open_frame = 0, shut_frame = 0;    // of a gate: frame2 and frame1 of its .msa
    ObstacleSound sound{}, still_sound{};  // the second from the section of `still`
};

// A main base of maps/<name>/<name>.lgd: four of them, state 0 is none, state 3 has its vortex.
constexpr int kBases = 4;
struct Base {
    int state, rings;
    float x, y, z;
};

// All of these throw std::runtime_error on a file they cannot read.
std::vector<Base> parse_lgd(const std::vector<uint8_t>& data);
std::vector<std::string> map_names(const PakSet& paks);
Battlefield load_battlefield(const PakSet& paks, const std::string& name);
Map load_map(const PakSet& paks, const std::string& name);
// obstcls.dat with the light of obstcls.ini, by class name in lower case.
std::map<std::string, ObstacleClass> load_obstacle_classes(const PakSet& paks);

}  // namespace rr
