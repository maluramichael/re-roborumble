// The cells robots walk on and the way over them, as rr_soft.exe has them (docs/exploration.md, section "Laufen").
#pragma once
#include <cstdint>
#include <vector>

#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/pak.h"

namespace rr {

struct Tile {
    int x, y;
    bool operator==(const Tile& o) const { return x == o.x && y == o.y; }
    bool operator!=(const Tile& o) const { return !(*this == o); }
};

// The cells from one corner to the other, both in it.
struct Area {
    Tile from, to;
    bool holds(Tile t) const { return t.x >= from.x && t.x <= to.x && t.y >= from.y && t.y <= to.y; }
};

constexpr float kCell = 200;  // 200 to a cell

// Cast first, then divide: dividing the float first rounds differently below zero.
inline Tile tile_of(float x, float y) {
    return {static_cast<int>(x) / static_cast<int>(kCell), static_cast<int>(y) / static_cast<int>(kCell)};
}

// Flags of a cell, the values of the original. Legs walk on a cell if their mask and its flags share no bit.
constexpr uint32_t kTaken = 0x1;         // something stands on it
constexpr uint32_t kTall = 0x20;         // a wall or tunnel too tall to jump over (kangaroo)
constexpr uint32_t kCornerPiece = 0x40;  // a pipe bend: a diagonal step past it does not go round it
constexpr uint32_t kWater = 0x8000;      // any depth; 0x10000, 0x20000 and 0x1000000 are depth 2, 3 and more
constexpr uint32_t kIced = 0x80000;      // a nitrogrenade has frozen the liquid: it is level ground
constexpr uint32_t kAcid = 0x100000;
constexpr uint32_t kPit = 0x200000;  // lower ground: does not block a diagonal step
constexpr uint32_t kRobot = 0x400000;
constexpr uint32_t kStatic = 0x800000;    // stays taken when a robot leaves
constexpr uint32_t kWind = 0x4000000;     // wind blows over it, which stops no legs
constexpr uint32_t kTooHigh = 0x8000000;  // an obstacle too high for the jet pack
// An alien bonus lying on the cell, its number (world.h) in these three bits. It stops no legs.
constexpr uint32_t kBonusShift = 7, kBonusMask = 0x380;

struct Grid {
    int width = 0, height = 0;
    std::vector<uint32_t> flags;  // row by row
    // The height of the obstacles above level 0 in quarters of a cell, 4 x 4 to a cell, 0 without (0x53df80).
    std::vector<float> tops;

    bool inside(Tile t) const { return t.x >= 0 && t.y >= 0 && t.x < width && t.y < height; }
    uint32_t& at(Tile t) { return flags[t.y * width + t.x]; }
    uint32_t at(Tile t) const { return flags[t.y * width + t.x]; }
    bool free(Tile t, uint32_t mask) const { return (flags[t.y * width + t.x] & mask) == 0; }
    float top(float x, float y) const;  // of the obstacles at a point of the world
    // Whether a diagonal step may pass the cell at its side.
    bool passes(Tile t, uint32_t mask) const { return (at(t) & (kPit | kCornerPiece)) != 0 || free(t, mask); }
};

// How a model is put on its cells: the part of it that stands on the ground is stretched over the cells of its class;
// a class without a size takes the model as it is and its size from the BOX markers.
struct Footprint {
    float x = 0, y = 0, scale_x = 1, scale_y = 1, scale_z = 1;
    int width = 0, depth = 0;  // in cells
};

bool marker(const MeshObject& object);
Footprint footprint(const Model& model, int width, int depth);
// Where a vertex of the model lies on the map, x and y in world units.
std::array<float, 2> place(const MeshVertex& v, const Footprint& foot, const MapObject& object);

// Liquids, pits, obstacles, the border and the bases of a map, without robots.
Grid load_grid(const PakSet& paks, const Map& map, const std::vector<Base>& bases);

// The line from `from` towards `to` as far as nothing stands on a cell, `from` last. The original takes it when its
// two searches meet but the way between them cannot be read back.
std::vector<Tile> straight_line(const Grid& grid, Tile from, Tile to);

// How legs get from cell to cell: by single steps, or also by jumps of two and three cells along an axis. The kangaroo
// jumps over everything but tall walls and has to stand on a cell it jumps from, the teleporter over everything.
enum class Reach { kWalk, kHop, kTeleport };

// Whether a cell strictly between the two cells of a straight jump is a tall wall.
bool wall_between(const Grid& grid, Tile from, Tile to);

// The way from `from` to `to` for legs that stay off every cell with a bit of `mask`: the goal first, `from` last.
// Empty if there is none. `to` itself must be free. A way it cannot read back gives the straight line.
std::vector<Tile> find_path(const Grid& grid, uint32_t mask, Tile from, Tile to, Reach reach = Reach::kWalk);

}  // namespace rr
