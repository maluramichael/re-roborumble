#include "game/grid.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "assets/text.h"

namespace rr {
namespace {

constexpr float kCell = 200;
constexpr uint32_t kBorder = 0x2800011;
// Of an obstacle on the map, in world units: raise_tops counts in 16.16, and the largest map ends at 102400.
constexpr float kFarthest = 400000, kHighest = 8000;

[[noreturn]] void refuse_size(const MapObject& object) {
    throw std::runtime_error("obstacle " + object.kind + ": too large for a map");
}

// The mask of an obstacle: the first layer of elements/<model>.m, "w,d" and then d rows of w characters.
struct Mask {
    int width = 0, depth = 0;
    std::vector<std::string> rows;
};

Mask parse_mask(const std::vector<uint8_t>& data, const std::string& file) {
    const std::vector<std::string> lines = text_lines(data);
    Mask mask;
    if (!lines.empty()) {
        const std::vector<std::string> size = split(lines.front(), ',');
        if (size.size() == 2) {
            mask.width = std::atoi(size[0].c_str());
            mask.depth = std::atoi(size[1].c_str());
        }
    }
    for (size_t i = 1; i < lines.size() && static_cast<int>(mask.rows.size()) < mask.depth; ++i)
        if (static_cast<int>(lines[i].size()) >= mask.width) mask.rows.push_back(lines[i]);
    if (mask.width <= 0 || static_cast<int>(mask.rows.size()) != mask.depth) throw std::runtime_error(file + ": bad");
    return mask;
}

uint32_t mask_flags(char c) {
    switch (c) {
        case 'H':
            return 0x8800021;
        case 'L':
            return 0x10000000;
        case 'X':
            return 0x800001;
        case 'T':
            return 0x20;
        case 'x':
            return 0x800041;
        default:
            return 0;
    }
}

// The cell (i, j) of the turned obstacle, width and depth of the mask swapped on odd turns.
char turned(const Mask& m, int turn, int i, int j) {
    switch (turn) {
        case 1:
            return m.rows[m.depth - 1 - i][j];
        case 2:
            return m.rows[m.depth - 1 - j][m.width - 1 - i];
        case 3:
            return m.rows[i][m.width - 1 - j];
        default:
            return m.rows[j][i];
    }
}

void mark_ground(Grid& grid, const Battlefield& field) {
    for (int y = 1; y < grid.height - 1; ++y)
        for (int x = 1; x < grid.width - 1; ++x) {
            // The depth of a cell is that of its lowest corner. The original loads the corner of a frozen cell five
            // steps higher: the same height (table 0x52f1e4), but a pit under flat ice and the deepest water beside
            // it. Water is only there where the map itself lowers a corner (rr_soft.exe 0x45ae20, 0x4724c0).
            int depth = 0, frozen = 0;
            for (const int corner : {0, 1, grid.width, grid.width + 1}) {
                const Cell& cell = field.cells[y * grid.width + x + corner];
                depth = std::max<int>(depth, cell.level);
                const bool ice = cell.liquid != kNoTexture && lower(field.textures.at(cell.liquid)) == "ice";
                frozen = std::max(frozen, cell.level + (ice ? 5 : 0));
            }
            const uint16_t liquid = field.cells[y * grid.width + x].liquid;
            const std::string name = liquid == kNoTexture ? "" : lower(field.textures.at(liquid));
            uint32_t& flags = grid.at({x, y});
            // A liquid on level ground is only paint: acid stops and hurts nobody there (read from the running
            // original, mission A3, cell (11,9)).
            const bool acid = name.rfind("acid", 0) == 0;
            if (acid && depth >= 1) flags |= kAcid;
            if (depth >= 1 && name.rfind("water", 0) == 0) {
                flags |= kWater;
                if (frozen >= 2) flags |= 0x10000;
                if (frozen >= 3) flags |= 0x20000;
                if (frozen >= 4) flags |= 0x1000000;
            }
            if (frozen != 0 && !acid) flags |= kPit;
        }
}

// rr_soft.exe 0x4f34a0: a face raises the quarter cells of its rows, and notes in `lows` (0x63df80) how far down it
// reaches there. Its corners are whole quarters and whole units of height (0x4f3950), x and height go along the edges
// in 16.16 cut towards 0, and the edge from the first row to the last is divided by one row more than it has.
void raise_tops(Grid& grid, std::vector<float>& lows, const std::array<std::array<float, 3>, 3>& face) {
    struct Corner {
        int x, row, height;
    };
    std::array<Corner, 3> corners;
    for (int i = 0; i < 3; ++i) {
        const auto quarter = [](float value) { return static_cast<int>(std::lround(value / 50.0)); };
        corners[i] = {quarter(face[i][0]) * 65536, quarter(face[i][1]),
                      static_cast<int>(std::lrint(face[i][2])) * 65536};
    }
    const Corner *first = &corners[0], *middle = &corners[1], *last = &corners[2];
    if (middle->row < first->row) std::swap(first, middle);
    if (last->row < middle->row) std::swap(middle, last);
    if (middle->row < first->row) std::swap(first, middle);

    const auto step = [](int by, int rows) { return static_cast<int>(std::lrint(static_cast<float>(by) / rows)); };
    int y = first->row;
    const int rows = last->row - y + 1;
    const int long_x = (last->x - first->x) / rows, long_height = step(last->height - first->height, rows);
    Corner far{first->x, 0, first->height}, near = far;  // on the long edge and on the two short ones
    const auto raise = [&](int x, double height) {
        if (x < 0 || y < 0 || x >= grid.width * 4 || y >= grid.height * 4) return;
        const size_t at = static_cast<size_t>(y) * grid.width * 4 + x;
        const float value = static_cast<float>(height / 65536);
        grid.tops[at] = std::max(grid.tops[at], value);
        lows[at] = std::min(lows[at], value);
    };
    // The rows up to but not including `end`, the near side going on by `dx` and `dh` a row.
    const auto rows_to = [&](int end, int dx, int dh) {
        for (; y < end; ++y) {
            const bool left = (near.x >> 16) < (far.x >> 16);
            const Corner &from = left ? near : far, &to = left ? far : near;
            const int x0 = from.x >> 16, x1 = to.x >> 16;
            if (x0 == x1) raise(x0, far.height);
            for (int x = x0; x <= x1 && x0 != x1; ++x)
                raise(x, from.height + static_cast<double>(to.height - from.height) * (x - x0) / (x1 - x0));
            near.x += dx, near.height += dh;
            far.x += long_x, far.height += long_height;
        }
    };
    if (middle->row > y) {
        const int upper = middle->row - y;
        rows_to(middle->row, (middle->x - first->x) / upper, step(middle->height - first->height, upper));
    } else {
        near = *middle;
    }
    const int lower = last->row - y + 1;
    rows_to(last->row + 1, (last->x - near.x) / lower, step(last->height - near.height, lower));
}

}  // namespace

float Grid::top(float x, float y) const {
    const int column = static_cast<int>(std::lrint(x)) / 50, row = static_cast<int>(std::lrint(y)) / 50;
    if (x < 0 || y < 0 || column >= width * 4 || row >= height * 4) return 0;
    return tops[static_cast<size_t>(row) * width * 4 + column];
}

bool marker(const MeshObject& object) {
    return lower(object.name).find("box") != std::string::npos;
}

Footprint footprint(const Model& model, int width, int depth) {
    const bool stretch = width > 0 && depth > 0;
    float low_x = 1e9f, low_y = 1e9f, high_x = -1e9f, high_y = -1e9f;
    for (const MeshObject& object : model.objects) {
        if (marker(object) == stretch) continue;
        for (const MeshVertex& v : object.vertices) {
            if (stretch && std::fabs(v.z) >= 2) continue;
            low_x = std::min(low_x, v.x);
            low_y = std::min(low_y, v.y);
            high_x = std::max(high_x, v.x);
            high_y = std::max(high_y, v.y);
        }
    }
    Footprint foot;
    foot.width = width;
    foot.depth = depth;
    if (low_x > high_x) return foot;
    foot.x = low_x;
    foot.y = low_y;
    if (!stretch) {
        foot.width = static_cast<int>((high_x - low_x + 100) / kCell);
        foot.depth = static_cast<int>((high_y - low_y + 100) / kCell);
    } else if (high_x > low_x && high_y > low_y) {
        foot.scale_x = width * kCell / (high_x - low_x);
        foot.scale_y = depth * kCell / (high_y - low_y);
        foot.scale_z = std::max(foot.scale_x, foot.scale_y);
    }
    return foot;
}

std::array<float, 2> place(const MeshVertex& v, const Footprint& foot, const MapObject& object) {
    // Turned in quarters about the corner of the model. After half and three quarter turns the original moves it back
    // by one cell only, not by its size.
    const int turn = object.rotation & 3;
    float x = (v.x - foot.x) * foot.scale_x, y = (v.y - foot.y) * foot.scale_y;
    for (int i = 0; i < turn; ++i) {
        const float old = x;
        x = -y;
        y = old;
    }
    x += turn == 1 ? foot.depth * kCell : turn == 2 ? kCell : 0;
    y += turn == 2 ? foot.depth * kCell : turn == 3 ? kCell : 0;
    const std::array<float, 2> at{x + object.x * kCell, y + object.y * kCell};
    if (!(std::fabs(at[0]) <= kFarthest && std::fabs(at[1]) <= kFarthest)) refuse_size(object);
    return at;
}

Grid load_grid(const PakSet& paks, const Map& map, const std::vector<Base>& bases) {
    Grid grid;
    grid.width = map.field.width;
    grid.height = map.field.height;
    grid.flags.assign(static_cast<size_t>(grid.width) * grid.height, 0);
    grid.tops.assign(grid.flags.size() * 16, 0.0f);
    std::vector<float> lows(grid.tops.size(), 1e7f);
    mark_ground(grid, map.field);

    const auto add = [&grid](Tile t, uint32_t flags) {
        if (grid.inside(t)) grid.at(t) |= flags;
    };
    // A base takes a plus of five cells.
    for (const Base& base : bases) {
        if (base.state == 0) continue;
        const Tile t{static_cast<int>(base.x / kCell), static_cast<int>(base.y / kCell)};
        for (const Tile d : {Tile{0, 0}, Tile{-1, 0}, Tile{1, 0}, Tile{0, -1}, Tile{0, 1}})
            add({t.x + d.x, t.y + d.y}, kStatic | kTaken);
    }

    const std::map<std::string, ObstacleClass> classes = load_obstacle_classes(paks);
    std::map<std::string, std::pair<Model, Footprint>> models;
    for (const MapObject& object : map.objects) {
        const auto type = classes.find(lower(object.kind));
        if (type == classes.end()) continue;
        const ObstacleClass& c = type->second;
        // An animated class stands as its still picture, its mask that of the still picture too (rr_soft.exe
        // 0x4a6900): the lamp SPOT3 has the bend of lh3.m, not the empty spot3.m.
        const std::string& name = c.still.empty() ? c.model : c.still;
        auto drawn = models.find(type->first);
        if (drawn == models.end()) {
            Model loaded = load_model(paks, "elements/" + name + ".msh");
            const Footprint foot = footprint(loaded, c.width, c.depth);
            drawn = models.emplace(type->first, std::pair{std::move(loaded), foot}).first;
        }
        const auto& [model, foot] = drawn->second;
        for (const MeshObject& part : model.objects) {
            if (marker(part)) continue;
            for (const Face& face : part.faces) {
                std::array<std::array<float, 3>, 3> corners{};
                for (int i = 0; i < 3; ++i) {
                    const MeshVertex& v = part.vertices.at(face.vertex[i]);
                    const std::array<float, 2> at = place(v, foot, object);
                    corners[i] = {at[0], at[1], v.z * foot.scale_z - object.flags * 75.0f};
                    if (!(std::fabs(corners[i][2]) <= kHighest)) refuse_size(object);
                }
                raise_tops(grid, lows, corners);
            }
        }
        // The box about the drawn parts gives the first cell, half a quarter cell in at each side (rr_soft.exe
        // 0x45e7e0), for a mask too.
        float low_x = 1e9f, low_y = 1e9f, high_x = -1e9f, high_y = -1e9f;
        for (const MeshObject& part : model.objects) {
            if (marker(part)) continue;
            for (const MeshVertex& v : part.vertices) {
                const std::array<float, 2> at = place(v, foot, object);
                low_x = std::min(low_x, at[0]);
                low_y = std::min(low_y, at[1]);
                high_x = std::max(high_x, at[0]);
                high_y = std::max(high_y, at[1]);
            }
        }
        const auto cell = [](float value) { return static_cast<int>(std::lrint(value)) / static_cast<int>(kCell); };
        const Tile from{cell(low_x + 50), cell(low_y + 50)};
        const int turn = object.rotation & 3;
        const std::string file = "elements/" + name + ".m";
        if (paks.contains(file)) {
            const Mask mask = parse_mask(paks.read(file), file);
            const int width = turn & 1 ? mask.depth : mask.width, depth = turn & 1 ? mask.width : mask.depth;
            for (int j = 0; j < depth; ++j)
                for (int i = 0; i < width; ++i) add({from.x + i, from.y + j}, mask_flags(turned(mask, turn, i, j)));
            continue;
        }
        // Without a mask the cells are those the drawn parts cover. A part that is thinner than half a cell takes
        // none, like the end of an air duct.
        for (int y = from.y; y <= cell(high_y - 50); ++y)
            for (int x = from.x; x <= cell(high_x - 50); ++x) add({x, y}, kStatic | kTaken);
    }
    // The border takes the place of whatever an obstacle wrote there (rr_soft.exe 0x45ae20).
    for (int x = 0; x < grid.width; ++x) grid.at({x, 0}) = grid.at({x, grid.height - 1}) = kBorder;
    for (int y = 0; y < grid.height; ++y) grid.at({0, y}) = grid.at({grid.width - 1, y}) = kBorder;
    // rr_soft.exe 0x45ae20, over the nine inner quarters of a cell: an obstacle above 200 stops the jet pack, unless a
    // mask says 'L', and is a tall wall if it also reaches below 400 (adjust.ini tunnel_threshold and -2).
    for (int y = 0; y < grid.height; ++y)
        for (int x = 0; x < grid.width; ++x) {
            float top = 0, low = 1e7f;
            for (int row = 1; row <= 3; ++row)
                for (int column = 1; column <= 3; ++column) {
                    const size_t at = static_cast<size_t>(y * 4 + row) * grid.width * 4 + x * 4 + column;
                    top = std::max(top, grid.tops[at]);
                    low = std::min(low, lows[at]);
                }
            if (top <= 200) continue;
            if (low < 400) grid.at({x, y}) |= kTall;
            if (!(grid.at({x, y}) & mask_flags('L'))) grid.at({x, y}) |= kTooHigh;
        }
    return grid;
}

}  // namespace rr
