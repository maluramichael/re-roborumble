#include "game/preview.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/text.h"
#include "assets/texture.h"
#include "game/grid.h"
#include "game/light.h"
#include "gfx/parallel.h"

namespace rr {
namespace {

// One step down of the ground and of an object's flags.
constexpr float kLevel = 75;
constexpr float kTurn = 6.2831853f / 256;
// How far a corner of the ground is moved, by bytes 7 and 8 of its cell.
constexpr std::array<float, 8> kJitter{0, -30, -20, -10, 10, 20, 30, 0};

// The colour of the palette nearest to a mean, the first of equally near ones. Any colour without a palette.
uint32_t nearest(const std::vector<uint32_t>& palette, uint32_t mean) {
    uint32_t best = mean;
    int least = INT_MAX;
    for (const uint32_t colour : palette) {
        int far = 0;
        for (int shift = 0; shift < 24; shift += 8) {
            const int d = static_cast<int>(colour >> shift & 255) - static_cast<int>(mean >> shift & 255);
            far += d * d;
        }
        if (far < least) least = far, best = colour;
    }
    return best;
}

// Every 2 x 2 texels as their mean, in the colours of the texture if it has a palette: as the original makes its half
// textures. The half one has none.
Image halved(const Image& image) {
    Image half{image.width / 2, image.height / 2, {}};
    for (int y = 0; y < half.height; ++y)
        for (int x = 0; x < half.width; ++x) {
            const size_t at = static_cast<size_t>(2 * y) * image.width + 2 * x;
            uint32_t texel = 0xFF000000u;
            for (int shift = 0; shift < 24; shift += 8) {
                uint32_t sum = 0;
                for (const size_t i : {at, at + 1, at + image.width, at + image.width + 1})
                    sum += image.pixels[i] >> shift & 255;
                texel |= sum / 4 << shift;
            }
            half.pixels.push_back(nearest(image.palette, texel));
        }
    return half;
}

// As the original picks the texture of a triangle: the half one when a texture coordinate grows by more than one texel
// from a pixel to the next, to the right or downwards. A coordinate that falls does not count.
bool shrunk(const Vertex& a, const Vertex& b, const Vertex& c, int width, int height) {
    const float x1 = b.x - a.x, y1 = b.y - a.y, x2 = c.x - a.x, y2 = c.y - a.y;
    const float area = x1 * y2 - x2 * y1;
    if (area == 0) return false;
    const auto steep = [&](float d1, float d2) {
        return (d1 * y2 - d2 * y1) / area > 1 || (d2 * x1 - d1 * x2) / area > 1;
    };
    return steep((b.u - a.u) * width, (c.u - a.u) * width) || steep((b.v - a.v) * height, (c.v - a.v) * height);
}

// The mipmap whose texels are nearest to the size of a pixel, 0 the texture itself. The mapping is affine, so it is the
// same all over a triangle, and both backends take the same.
int mipmap_of(const Vertex& a, const Vertex& b, const Vertex& c, int width, int height) {
    const float x1 = b.x - a.x, y1 = b.y - a.y, x2 = c.x - a.x, y2 = c.y - a.y;
    const float area = x1 * y2 - x2 * y1;
    if (area == 0) return 0;
    const float u1 = (b.u - a.u) * width, u2 = (c.u - a.u) * width;
    const float v1 = (b.v - a.v) * height, v2 = (c.v - a.v) * height;
    const float right = std::hypot(u1 * y2 - u2 * y1, v1 * y2 - v2 * y1);
    const float down = std::hypot(u2 * x1 - u1 * x2, v2 * x1 - v1 * x2);
    const float texels = std::max(right, down) / std::fabs(area);
    return texels > 1 ? static_cast<int>(std::lround(std::log2(std::min(texels, 1e6f)))) : 0;
}

// One batch per texture file; a file that is missing draws black.
class Textures {
public:
    Textures(Scene& scene, const PakSet& paks, Renderer& renderer) : scene_(scene), paks_(paks), renderer_(renderer) {}

    std::vector<Scene::Point>& points(const std::string& file) {
        auto found = batches_.find(file);
        if (found == batches_.end()) {
            const Image image = paks_.contains(file) ? decode_3df(paks_.read(file)) : Image{1, 1, {0xFF000000u}};
            found = batches_.emplace(file, scene_.batches.size()).first;
            scene_.batches.push_back(make_batch(renderer_, image, true));
        }
        return scene_.batches[found->second].points;
    }

private:
    Scene& scene_;
    const PakSet& paks_;
    Renderer& renderer_;
    std::map<std::string, size_t> batches_;
};

// Where the corner (dx, dy) of a cell lies on its texture. turn: quarter turns in bits 0 and 1, bit 2 mirrors u and bit
// 3 v before them. The original keeps half a texel of 64 off the left and top edge and a quarter off the others.
std::array<float, 2> ground_uv(uint8_t turn, int dx, int dy) {
    float u = dx ? 63.75f / 64 : 0.5f / 64, v = dy ? 63.75f / 64 : 0.5f / 64;
    if (turn & 4) u = -u;
    if (turn & 8) v = -v;
    for (int i = 0; i < (turn & 3); ++i) {
        const float old = u;
        u = -v;
        v = old;
    }
    return {u < 0 ? u + 1 : u, v < 0 ? v + 1 : v};
}

// Split from the top right to the bottom left instead of from the top left to the bottom right.
bool split_backwards(const Ground& ground, int x, int y) {
    const size_t bit = static_cast<size_t>(y) * 128 + x;
    return bit / 8 < ground.diagonals.size() && (ground.diagonals[bit / 8] >> bit % 8 & 1) != 0;
}

// The liquids of the original (adjust.ini: wuc_water_color, wuc_acid_color, wuc_ice_color), by the name of the second
// layer of a cell. It paints no texture of theirs.
constexpr uint32_t kIce = 0x808080;

// Where a corner is drawn in a picture. A corner in a pit whose cell holds water or acid sways a little, and the floor
// of the pit with it: the original moves it through a triangle wave of 48 steps of a quarter unit, 3 units to either
// side, and takes a step in half of the pictures, each axis by the dice (rr_soft.exe 0x464b30).
// ponytail: every second picture and a phase per corner instead of its rand(), whose sequence cannot be had.
std::array<float, 2> swayed_corner(const Ground& ground, int x, int y, int frame) {
    std::array<float, 2> at = ground_corner(ground, x, y);
    if (x >= ground.width || y >= ground.height || ground.liquid.empty() || ground.levels.empty()) return at;
    const size_t cell = static_cast<size_t>(y) * ground.width + x;
    if (!ground.levels[cell] || !ground.liquid[cell] || ground.liquid[cell] == kIce) return at;
    for (int axis = 0; axis < 2; ++axis) {
        const uint32_t phase = static_cast<uint32_t>(2 * cell + axis) * 2654435761u >> 16;
        const int step = static_cast<int>((frame / 2 + phase) % 48);
        at[axis] += 0.25f * (step <= 12 ? step : step <= 36 ? 24 - step : step - 48);
    }
    return at;
}

// The corners of a cell are those of the cells around it: one height per point of the grid.
void add_cell(std::vector<Scene::Point>& out, const Ground& ground, int x, int y, int frame) {
    const size_t cell = static_cast<size_t>(y) * ground.width + x;
    const uint8_t turn = ground.turns.empty() ? 0 : ground.turns[cell];
    const auto corner = [&](int dx, int dy) {
        const int cx = x + dx, cy = y + dy;
        float z = 0;
        if (cx < ground.width && cy < ground.height && !ground.levels.empty())
            z = -kLevel * ground.levels[static_cast<size_t>(cy) * ground.width + cx];
        const std::array<float, 2> at = swayed_corner(ground, cx, cy, frame);
        const uint32_t light =
            ground.light.empty() ? 0xFFFFFF : ground.light[static_cast<size_t>(cy) * (ground.width + 1) + cx];
        const std::array<float, 2> uv = ground_uv(turn, dx, dy);
        return Scene::Point{at[0], at[1], z, uv[0], uv[1], light};
    };
    const Scene::Point a = corner(0, 0), b = corner(1, 0), c = corner(1, 1), d = corner(0, 1);
    if (split_backwards(ground, x, y))
        out.insert(out.end(), {b, c, d, b, d, a});
    else
        out.insert(out.end(), {a, b, c, a, c, d});
}

uint32_t liquid_colour(const std::string& texture) {
    if (texture.empty()) return 0;
    switch (texture[0] | 0x20) {
        case 'w':
            return 0x0010A0;
        case 'a':
            return 0x004000;
        case 'i':
            return kIce;
        default:
            return 0;
    }
}

// Whether a cell has water, acid or ice one can see: it has the second layer and a corner lies in a pit.
bool flooded(const Ground& ground, int x, int y) {
    if (ground.liquid.empty() || x < 0 || y < 0 || x >= ground.width || y >= ground.height) return false;
    if (!ground.liquid[static_cast<size_t>(y) * ground.width + x] || ground.levels.empty()) return false;
    for (int cy = y; cy <= std::min(y + 1, ground.height - 1); ++cy)
        for (int cx = x; cx <= std::min(x + 1, ground.width - 1); ++cx)
            if (ground.levels[static_cast<size_t>(cy) * ground.width + cx]) return true;
    return false;
}

// The surface of a liquid in a cell: flat, a little below the ground of level 0, waving (ice does not; a wave runs
// through in 128 pictures) and the brighter the more light its corner gets. A corner on level 0 is the shore and gets
// the least. The original ORs the colour onto the ground in 16 bit.
void add_liquid(std::vector<Scene::Point>& out, const Ground& ground, int x, int y, int frame) {
    const auto level = [&](int cx, int cy) -> int {
        if (ground.levels.empty() || cx >= ground.width || cy >= ground.height) return 0;
        return ground.levels[static_cast<size_t>(cy) * ground.width + cx];
    };
    const bool ice = ground.liquid[static_cast<size_t>(y) * ground.width + x] == kIce;
    const auto corner = [&](int dx, int dy) {
        const int cx = x + dx, cy = y + dy;
        const float wave = ice ? 0.0f : std::sin((((cy + 2 * cx) * 64 + frame * 2) & 255) * kTurn);
        const uint32_t light =
            ground.light.empty() ? 0xFFFFFF : ground.light[static_cast<size_t>(cy) * (ground.width + 1) + cx];
        const float factor = level(cx, cy) == 0 ? 0.0f : ice ? 1.0f : 0.7f + 0.15f * wave;
        const float grey = 0.59f * (light >> 16 & 255) + 0.3f * (light >> 8 & 255) + 0.11f * (light & 255);
        // Of 16 steps, 1 to 14; the colour table of the original has 256 entries, one sixteenth of a step each.
        const int entry = static_cast<int>(std::clamp(factor * grey * 1.2f / 17, 1.0f, 14.0f) * 16);
        const uint32_t shine = static_cast<uint32_t>((entry * 255 + 128) / 256) * 0x010101u;
        const std::array<float, 2> at = swayed_corner(ground, cx, cy, frame);
        // Half a unit lower than the original: exactly at 60 the line where the surface cuts a slope is a tie in the
        // depth test of some pixels, which the two backends break differently.
        return Scene::Point{at[0], at[1], -(60.5f + 10 * wave), 0.5f, 0.5f, shine};
    };
    const Scene::Point a = corner(0, 0), b = corner(1, 0), c = corner(1, 1), d = corner(0, 1);
    if (split_backwards(ground, x, y))
        out.insert(out.end(), {b, c, d, b, d, a});
    else
        out.insert(out.end(), {a, b, c, a, c, d});
}

// The parts of an animated model at the first frame of its .msa: turned about their pivot and put where the frame says.
void rest(Model& model, const Animation& animation) {
    if (animation.frames.empty()) return;
    for (size_t i = 0; i < animation.objects.size(); ++i) {
        const std::array<float, 12>& m = animation.frames.front()[i];
        for (MeshObject& object : model.objects) {
            if (object.name != animation.objects[i]) continue;
            for (MeshVertex& v : object.vertices) {
                const float x = v.x - object.point[0], y = v.y - object.point[1], z = v.z - object.point[2];
                v.x = x * m[0] + y * m[3] + z * m[6] + m[9];
                v.y = x * m[1] + y * m[4] + z * m[7] + m[10];
                v.z = x * m[2] + y * m[5] + z * m[8] + m[11];
            }
        }
    }
}

// The light at t of the way from a to b.
uint32_t blend(uint32_t a, uint32_t b, float t) {
    uint32_t light = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const float from = static_cast<float>(a >> shift & 255), to = static_cast<float>(b >> shift & 255);
        light |= static_cast<uint32_t>(std::lrint(from + t * (to - from))) << shift;
    }
    return light;
}

// The side of the lamps a corner takes: where its normal points most, x before y before z, in the order of SideLight,
// where below comes before above (0x4084b4).
uint8_t facing(const Position& n) {
    const float most = std::max({std::abs(n[0]), std::abs(n[1]), std::abs(n[2])});
    if (n[0] == most) return 0;
    if (-n[0] == most) return 1;
    if (n[1] == most) return 2;
    if (-n[1] == most) return 3;
    return -n[2] == most ? 4 : 5;
}

// A corner of an obstacle that waits for its light until the faces of all obstacles are in the welds.
struct Corner {
    Position at;
    uint32_t place;
    const MapObject* object;
    float light_mult;
};

// The triangles of one part of an object where it stands, with a mask they also throw their shadow. The light of a
// point is its place in the welds.
void add_object(Textures& textures, ShadowMask* shadow, Welds& welds, std::vector<Corner>& lit,
                std::vector<Position>& centres, const Model& model, const Footprint& foot, const MapObject& object,
                float light_mult) {
    for (const MeshObject& part : model.objects) {
        if (marker(part) || part.vertices.empty()) continue;
        std::vector<Position> corners;
        corners.reserve(part.vertices.size());
        for (const MeshVertex& v : part.vertices) {
            const std::array<float, 2> at = place(v, foot, object);
            corners.push_back({at[0], at[1], v.z * foot.scale_z - object.flags * kLevel});
        }
        // The lamps light the whole part as they reach the middle of its box (0x4029e0).
        Position low = corners.front(), high = corners.front();
        for (const Position& at : corners)
            for (int k = 0; k < 3; ++k) low[k] = std::min(low[k], at[k]), high[k] = std::max(high[k], at[k]);
        const uint32_t centre = static_cast<uint32_t>(centres.size());
        centres.push_back({(low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2});
        std::vector<uint32_t> places(corners.size());
        for (size_t i = 0; i < corners.size(); ++i) {
            places[i] = welds.add(corners[i]);
            lit.push_back({corners[i], places[i], &object, light_mult});
        }
        std::vector<Position> own(corners.size());  // the normals of this part alone
        for (const Face& face : part.faces) {
            const Position &a = corners.at(face.vertex[0]), &b = corners.at(face.vertex[1]),
                           &c = corners.at(face.vertex[2]);
            const Position u{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            const Position n{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (length <= 1e-5f) continue;
            for (const uint16_t index : face.vertex) {
                welds.turn(places[index], {n[0] / length, n[1] / length, n[2] / length});
                for (int k = 0; k < 3; ++k) own[index][k] += n[k] / length;
            }
        }
        for (size_t i = 0; i < corners.size(); ++i) welds.face(places[i], facing(own[i]), &object);
        for (const Face& face : part.faces) {
            const std::string texture =
                face.material < model.materials.size() ? model.materials[face.material].texture : "";
            // The smoke of AIR-SMOK is an effect the original does not paint as a face.
            // ponytail: left out; draw it see-through when the mission shows effects
            if (face.material >= model.materials.size() || model.materials[face.material].name != "ANI-SMOKE") {
                std::vector<Scene::Point>& out = textures.points(texture + ".3df");
                for (const uint16_t index : face.vertex) {
                    const Position& at = corners[index];
                    const MeshVertex& v = part.vertices[index];
                    out.push_back({at[0], at[1], at[2], v.u, v.v, places[index], 0, 0, 0, centre});
                }
            }
            if (shadow) shadow->cast({corners[face.vertex[0]], corners[face.vertex[1]], corners[face.vertex[2]]});
        }
    }
}

// The part of an animated class that moves.
struct Moving {
    Model model;
    Animation animation;
};

// One animated obstacle of the map (rr_soft.exe 0x4a7cb0).
struct Mover {
    std::shared_ptr<const Moving> what;
    std::vector<size_t> batches;  // of its materials, none for one that is not drawn
    float x, y, z, cos, sin, scale;
    bool resting;  // a gate, closed as long as no switch opens it
    int col, row;  // of its cell of the map
    SideLight light;
    uint32_t centre = 0;  // of Scene::centres
};

constexpr size_t kNotDrawn = static_cast<size_t>(-1);

// A spotlight (rr_soft.exe 0x4a9b80). SPOT1 sweeps a spot over the floor, SPOT2 has four lights circling above one,
// SPOT3 pulses. None of them shows its beam: the original draws the socket only (0x4a9b10, 0x4a9b30).
// ponytail: spot4 stands in no map of the game and throws no light here.
struct Spot {
    int kind;               // 1, 2 or 3
    float x, y;             // the cell and the disp of its turn
    float cos, sin, scale;  // of the turn alone, without the angle of the class
    std::shared_ptr<const Moving> what;
    size_t object = 0, vertex = 0;  // SPOT1: the lowest point of its model, the spot follows it
};

// adjust.ini, the values the exe reads; spot_color and spot3_color are loaded and never used.
struct SpotRules {
    uint32_t colour, colour2, colour3;     // spot_flash_color, spot4_flash_color, spot3_flash_color
    float start, amplitude;                // spot3_start_val, spot3_amplitude
    float range, full, level;              // spotlight_*
    float radius2, range2, full2, level2;  // spot4_*, which SPOT2 takes
    int disp, disp2;                       // spot_frame_disp, spot4_frame_disp
};

SpotRules spot_rules(const std::vector<uint8_t>& adjust_ini) {
    const std::map<std::string, std::string> values = ini_values(adjust_ini);
    const auto text = [&](const char* key) {
        const auto found = values.find(key);
        if (found == values.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
        return found->second.c_str();
    };
    const auto real = [&](const char* key) { return real_number(text(key), std::string("adjust.ini: ") + key); };
    const auto whole = [&](const char* key) { return whole_number(text(key), std::string("adjust.ini: ") + key); };
    const auto colour = [&](const char* key) {
        unsigned r = 0, g = 0, b = 0;
        if (std::sscanf(text(key), "%u,%u,%u", &r, &g, &b) != 3)
            throw std::runtime_error(std::string("adjust.ini: bad ") + key);
        return std::min(r, 255u) << 16 | std::min(g, 255u) << 8 | std::min(b, 255u);
    };
    return {colour("spot_flash_color"), colour("spot4_flash_color"), colour("spot3_flash_color"),
            real("spot3_start_val"),    real("spot3_amplitude"),     real("spotlight_range"),
            real("spotlight_full"),     real("spotlight_level"),     real("spot4_radius"),
            real("spot4_range"),        real("spot4_full"),          real("spot4_level"),
            whole("spot_frame_disp"),   whole("spot4_frame_disp")};
}

void add_mover(std::vector<Scene::Batch>& batches, const Mover& mover, int tick, const std::vector<Posed>& posed) {
    const Model& model = mover.what->model;
    const Animation& animation = mover.what->animation;
    size_t at_frame = mover.resting ? 0 : tick % animation.frames.size();
    for (const Posed& pose : posed)
        if (pose.x == mover.col && pose.y == mover.row) at_frame = pose.frame % animation.frames.size();
    const auto& frame = animation.frames[at_frame];
    std::vector<std::vector<Position>> parts(model.objects.size());
    float lowest = std::numeric_limits<float>::max();
    for (size_t i = 0; i < model.objects.size(); ++i) {
        const MeshObject& part = model.objects[i];
        const auto name = std::find(animation.objects.begin(), animation.objects.end(), part.name);
        if (marker(part) || name == animation.objects.end()) continue;
        for (const MeshVertex& v : part.vertices) {
            const Position at = frame_vertex(part, frame[name - animation.objects.begin()], v);
            parts[i].push_back({at[0] * mover.scale, at[1] * mover.scale, at[2] * mover.scale});
            lowest = std::min(lowest, parts[i].back()[2]);
        }
    }
    // Into the map: x and y of the model are mirrored as they are turned.
    const auto turned = [&](const Position& v) {
        return Position{mover.cos * v[0] + mover.sin * v[1], mover.sin * v[0] - mover.cos * v[1], v[2]};
    };
    for (size_t i = 0; i < model.objects.size(); ++i) {
        const MeshObject& part = model.objects[i];
        const std::vector<Position>& corners = parts[i];
        if (corners.empty()) continue;
        std::vector<Position> normals(corners.size());
        for (const Face& face : part.faces) {
            const Position &a = corners.at(face.vertex[0]), &b = corners.at(face.vertex[1]),
                           &c = corners.at(face.vertex[2]);
            const Position u{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            const Position n{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (length <= 1e-5f) continue;
            for (const uint16_t index : face.vertex)
                for (int k = 0; k < 3; ++k) normals[index][k] += n[k] / length;
        }
        std::vector<Scene::Point> points;
        points.reserve(corners.size());
        for (size_t k = 0; k < corners.size(); ++k) {
            const Position at = turned(corners[k]);
            Position n = turned(normals[k]);
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (length > 0) n = {n[0] / length, n[1] / length, n[2] / length};
            points.push_back({mover.x + at[0], mover.y + at[1], mover.z + at[2] - lowest, part.vertices[k].u,
                              part.vertices[k].v, shine_of(mover.light, n), n[0], n[1], n[2], mover.centre});
        }
        for (const Face& face : part.faces) {
            if (face.material >= mover.batches.size() || mover.batches[face.material] == kNotDrawn) continue;
            for (const uint16_t index : face.vertex)
                batches[mover.batches[face.material]].points.push_back(points[index]);
        }
    }
}

}  // namespace

struct Motion {
    Ground ground;                       // without its textures
    std::map<uint32_t, size_t> liquids;  // batch of each colour
    size_t floors = 0;                   // the batches of the ground textures, the first of the scene
    std::vector<size_t> moving;          // batches of the movers
    std::vector<Mover> movers;
    std::vector<Spot> spots;
    SpotRules spot{};  // read when the map has a spotlight
};

void animate(Scene& scene, int frame, int tick, const std::vector<Posed>& posed, const std::vector<size_t>& iced) {
    if (!scene.motion) return;
    const Motion& motion = *scene.motion;
    for (const auto& liquid : motion.liquids) scene.batches[liquid.second].points.clear();
    Ground frozen;
    if (!iced.empty()) {
        frozen = motion.ground;
        for (const size_t cell : iced)
            if (cell < frozen.liquid.size()) frozen.liquid[cell] = kIce;
    }
    const Ground& ground = iced.empty() ? motion.ground : frozen;
    // The ground is laid anew where a liquid lets it sway.
    const size_t floors = motion.liquids.empty() ? 0 : motion.floors;
    for (size_t i = 0; i < floors; ++i) scene.batches[i].points.clear();
    for (int y = 0; y < ground.height; ++y)
        for (int x = 0; x < ground.width; ++x) {
            const size_t cell = static_cast<size_t>(y) * ground.width + x;
            if (ground.cells[cell] < floors) add_cell(scene.batches[ground.cells[cell]].points, ground, x, y, frame);
            if (flooded(ground, x, y))
                add_liquid(scene.batches[motion.liquids.at(ground.liquid[cell])].points, ground, x, y, frame);
        }
    for (const size_t batch : motion.moving) scene.batches[batch].points.clear();
    for (const Mover& mover : motion.movers) add_mover(scene.batches, mover, tick, posed);
}

void spot_lights(const Scene& scene, int frame, std::vector<Flash>& floor, std::vector<Lamp>& lamps) {
    if (!scene.motion) return;
    const SpotRules& rules = scene.motion->spot;
    // The floor takes the light from a place rounded down to a quarter cell (0x4a4230).
    const auto on_floor = [&](float x, float y, uint32_t colour) {
        const auto quarter = [](float v) {
            const long quarters = std::lrint(v) / 50;  // whole ones
            return static_cast<float>(quarters * 50);
        };
        floor.push_back({quarter(x), quarter(y), colour});
    };
    // A lamp as far above level 0 as the level of the class says: the heights of the original count downwards.
    const auto lamp = [&](float x, float y, float level, uint32_t colour, float range, float full) {
        lamps.push_back({x, y, -level, static_cast<float>(colour >> 16 & 255), static_cast<float>(colour >> 8 & 255),
                         static_cast<float>(colour & 255), range * range, full * full * range * range});
    };
    for (const Spot& spot : scene.motion->spots) {
        const Animation& animation = spot.what->animation;
        const int frames = static_cast<int>(animation.frames.size());
        if (spot.kind == 1) {
            const MeshObject& part = spot.what->model.objects[spot.object];
            const auto name = std::find(animation.objects.begin(), animation.objects.end(), part.name);
            if (name == animation.objects.end()) continue;
            const Position at = frame_vertex(
                part, animation.frames[(frame / 2 + rules.disp) % frames][name - animation.objects.begin()],
                part.vertices[spot.vertex]);
            const float x = spot.x + spot.scale * (spot.cos * at[0] + spot.sin * at[1]),
                        y = spot.y + spot.scale * (spot.sin * at[0] - spot.cos * at[1]);
            on_floor(x, y, rules.colour);
            lamp(x, y, rules.level, rules.colour, rules.range, rules.full);
        } else if (spot.kind == 2) {
            on_floor(spot.x, spot.y, rules.colour2);
            const int first = (frame / 2 + rules.disp2) * 256 / frames;
            for (int i = 0; i < 4; ++i) {
                const float a = ((first + 64 * i) & 255) * kTurn;
                lamp(spot.x + rules.radius2 * std::cos(a), spot.y + rules.radius2 * std::sin(a), rules.level2,
                     rules.colour2, rules.range2, rules.full2);
            }
        } else {
            // Half a turn of the sine, so it swells and ebbs once in 64 pictures and never goes out.
            const int strength =
                static_cast<int>(std::lrint(rules.amplitude * std::sin((frame * 2 & 127) * kTurn) + rules.start));
            uint32_t colour = 0;
            for (int shift = 0; shift < 24; shift += 8)
                colour |= std::min(255u, (rules.colour3 >> shift & 255) * strength >> 8) << shift;
            on_floor(spot.x, spot.y, colour);
            lamp(spot.x, spot.y, rules.level, colour, rules.range, rules.full);
        }
    }
}

uint32_t flashed(uint32_t light, float x, float y, int width, int height, const std::vector<Flash>& flashes) {
    constexpr float kReach = 640;
    // The last two rows of corners at the far edges of a map stay dark: 0x4a4230 ends each row and column before
    // the last one the view reaches, and that is one short of the map's.
    if (x > (width - 1.5f) * kCell || y > (height - 1.5f) * kCell) return light;
    for (const Flash& flash : flashes) {
        const float weight = flash.everywhere ? 1 : 1 - std::hypot(x - flash.x, y - flash.y) / kReach;
        if (weight <= 0) continue;
        const uint32_t t = static_cast<uint32_t>(std::lrint(weight * 255));  // the steps of the table of spots.cpp
        uint32_t out = 0;
        for (int shift = 0; shift < 24; shift += 8)
            out |= std::min(255u, (light >> shift & 255) + ((flash.colour >> shift & 255) * t >> 8)) << shift;
        light = out;
    }
    return light;
}

std::vector<Camera> parse_seq(const std::string& text) {
    std::istringstream in(text);
    int count = 0;
    if (!(in >> count) || count < 1 || count > 64) throw std::runtime_error(".seq: bad count");
    std::vector<Camera> cameras;
    for (int i = 0; i < count; ++i) {
        Camera c{};
        float unused = 0;
        if (!(in >> c.heading >> c.pitch >> c.x >> c.y >> c.z >> unused)) throw std::runtime_error(".seq: short");
        cameras.push_back(c);
    }
    return cameras;
}

std::array<float, 2> ground_corner(const Ground& ground, int x, int y) {
    std::array<float, 2> at{x * kCell, y * kCell};
    if (x >= ground.width || y >= ground.height || ground.jitter.empty()) return at;
    const size_t cell = static_cast<size_t>(y) * ground.width + x;
    // A corner that lies deeper keeps its place.
    if (!ground.levels.empty() && ground.levels[cell]) return at;
    for (int axis = 0; axis < 2; ++axis) at[axis] += kJitter[std::min<size_t>(ground.jitter[2 * cell + axis], 7)];
    return at;
}

Scene::Batch make_batch(Renderer& renderer, const Image& image, bool mipmaps) {
    const auto smallest = [](const Image& of) { return of.width < 2 || of.height < 2; };
    Scene::Batch batch;
    batch.texture = batch.half = renderer.add_texture(image);
    batch.width = image.width, batch.height = image.height;
    if (smallest(image)) return batch;
    Image half = halved(image);
    batch.half = renderer.add_texture(half);
    while (mipmaps && !smallest(half)) {
        half = halved(half);
        batch.smaller.push_back(renderer.add_texture(half));
    }
    return batch;
}

namespace {

// Returns the batch of each liquid colour.
std::map<uint32_t, size_t> ground_batches(Scene& scene, const Ground& ground, Renderer& renderer) {
    const size_t first = scene.batches.size();
    for (const Image& texture : ground.textures)
        scene.batches.push_back(
            make_batch(renderer, texture.pixels.empty() ? Image{1, 1, {0xFF000000u}} : texture, true));
    // The liquids after the ground, which hides them where it is higher, and before what stands on it.
    std::map<uint32_t, size_t> liquids;
    for (int y = 0; y < ground.height; ++y)
        for (int x = 0; x < ground.width; ++x) {
            const size_t cell = static_cast<size_t>(y) * ground.width + x;
            const size_t index = ground.cells[cell];
            if (index < ground.textures.size()) add_cell(scene.batches[first + index].points, ground, x, y, 0);
            if (!flooded(ground, x, y)) continue;
            auto found = liquids.find(ground.liquid[cell]);
            if (found == liquids.end()) {
                found = liquids.emplace(ground.liquid[cell], scene.batches.size()).first;
                Scene::Batch batch = make_batch(renderer, Image{1, 1, {0xFF000000u | ground.liquid[cell]}});
                batch.oring = true;
                scene.batches.push_back(std::move(batch));
            }
            // ponytail: what stands in a liquid is not tinted; the original draws liquids last of all.
            add_liquid(scene.batches[found->second].points, ground, x, y, 0);
        }
    // For what a nitrogrenade freezes.
    if (!liquids.empty() && !liquids.count(kIce)) {
        liquids.emplace(kIce, scene.batches.size());
        Scene::Batch batch = make_batch(renderer, Image{1, 1, {0xFF000000u | kIce}});
        batch.oring = true;
        scene.batches.push_back(std::move(batch));
    }
    scene.ground = scene.batches.size();
    return liquids;
}

// The ground of the map, without its light and heights.
Ground ground_of(const PakSet& paks, const Map& map) {
    Ground ground;
    ground.width = map.field.width;
    ground.height = map.field.height;
    for (const Cell& cell : map.field.cells) {
        ground.cells.push_back(cell.texture);
        ground.levels.push_back(std::min<uint8_t>(cell.level, 4));
        ground.jitter.insert(ground.jitter.end(), cell.jitter.begin(), cell.jitter.end());
        ground.turns.push_back(cell.turn);
        ground.liquid.push_back(cell.liquid == kNoTexture ? 0 : liquid_colour(map.field.textures[cell.liquid]));
    }
    ground.diagonals = map.diagonals;
    for (const std::string& texture : map.field.textures) {
        const std::string file = "bkg/" + texture + ".3df";
        ground.textures.push_back(paks.contains(file) ? decode_3df(paks.read(file)) : Image());
    }
    return ground;
}

// The light and the heights of the corners of the ground.
void light_ground(Ground& ground, const Map& map, const ShadowMask& shadow) {
    for (int y = 0; y <= ground.height; ++y)
        for (int x = 0; x <= ground.width; ++x) {
            const std::array<float, 2> at = ground_corner(ground, x, y);
            const uint32_t light = ground_light(map.lights, map.settings.ground_ambient, at[0], at[1]);
            ground.light.push_back(shadow.shade(light, x, y));
            const bool cell = x < ground.width && y < ground.height;
            ground.heights.push_back(cell ? -kLevel * ground.levels[static_cast<size_t>(y) * ground.width + x] : 0);
        }
}

// SPOT1 to SPOT4 by the digit in the name of the model.
int spot_kind(const std::string& model) {
    return model.find('2') != std::string::npos   ? 2
           : model.find('3') != std::string::npos ? 3
           : model.find('4') != std::string::npos ? 4
                                                  : 1;
}

Spot spot_of(int kind, const MapObject& object, const ObstacleClass& c, const std::shared_ptr<const Moving>& what) {
    const int turn = object.rotation & 3;
    Spot spot{kind,
              object.x * kCell + kCell / 2 + c.place[turn][0],
              object.y * kCell + kCell / 2 + c.place[turn][1],
              std::cos(turn * 64 * kTurn),
              std::sin(turn * 64 * kTurn),
              c.scale,
              what};
    // The lowest point of the model, marker triangles included (0x4aa1e0): for SPOT1 that of one of them.
    float lowest = std::numeric_limits<float>::max();
    for (size_t i = 0; i < what->model.objects.size(); ++i)
        for (size_t k = 0; k < what->model.objects[i].vertices.size(); ++k)
            if (what->model.objects[i].vertices[k].z < lowest)
                lowest = what->model.objects[i].vertices[k].z, spot.object = i, spot.vertex = k;
    return spot;
}

}  // namespace

void add_ground(Scene& scene, const Ground& ground, Renderer& renderer) {
    ground_batches(scene, ground, renderer);
}

Scene load_scene(const PakSet& paks, const std::string& name, Renderer& renderer, bool gates_move) {
    return load_scene(paks, load_map(paks, name), renderer, gates_move);
}

Scene load_scene(const PakSet& paks, const Map& map, Renderer& renderer, bool gates_move) {
    Ground ground = ground_of(paks, map);

    // The obstacles first: the light of the ground needs their shadows.
    const std::map<std::string, ObstacleClass> classes = load_obstacle_classes(paks);
    Scene objects;
    Textures textures(objects, paks, renderer);
    ShadowMask shadow(map.settings, ground.width, ground.height);
    struct Loaded {
        std::vector<Model> parts;
        Footprint foot;
        float light_mult = 1, door_mult = 1;
    };
    std::map<std::string, Loaded> models;
    Welds welds;
    const MaterialTable names = material_table(paks);
    std::vector<Corner> lit;
    const auto motion = std::make_shared<Motion>();
    std::map<std::string, std::shared_ptr<const Moving>> moving;
    Scene parts;  // the batches of what moves, one per texture like the others
    Textures moving_textures(parts, paks, renderer);
    for (const MapObject& object : map.objects) {
        const auto type = classes.find(lower(object.kind));
        if (type == classes.end()) continue;
        // A gate that does not move stands with its doors, as in the briefing.
        const bool still_gate = !gates_move && lower(type->second.model).rfind("gat", 0) == 0;
        auto found = models.find(type->first);
        if (found == models.end()) {
            const ObstacleClass& c = type->second;
            Loaded loaded;
            if (!c.still.empty())
                loaded.parts.push_back(load_drawn_model(paks, "elements/" + c.still + ".msh", "elemtxt/", names));
            // The moving part of an animated class is drawn below; what has nothing else stands as it rests.
            if (c.still.empty() || still_gate) {
                loaded.parts.push_back(load_drawn_model(paks, "elements/" + c.model + ".msh", "elemtxt/", names));
                const std::string animation = "elements/" + c.model + ".msa";
                if (paks.contains(animation)) rest(loaded.parts.back(), parse_animation(paks.read(animation)));
            }
            loaded.foot = footprint(loaded.parts.front(), c.width, c.depth);
            // lightMult is for the moving part: the still one beside it is as dark as any obstacle (oracle, mission 4).
            const bool beside = !c.still.empty() && paks.contains("elements/" + c.model + ".msa");
            loaded.light_mult = beside ? 1 : c.light_mult;
            loaded.door_mult = c.light_mult;
            found = models.emplace(type->first, std::move(loaded)).first;
        }
        const Loaded& loaded = found->second;
        // What stands in a liquid throws no shadow.
        ShadowMask* mask = flooded(ground, object.x, object.y) ? nullptr : &shadow;
        for (size_t i = 0; i < loaded.parts.size(); ++i)
            add_object(textures, mask, welds, lit, objects.centres, loaded.parts[i], loaded.foot, object,
                       i == 0 ? loaded.light_mult : loaded.door_mult);
        // The moving part of the animated classes.
        const ObstacleClass& c = type->second;
        const std::string animation = "elements/" + c.model + ".msa";
        if (c.still.empty() || still_gate || !paks.contains(animation)) continue;
        std::shared_ptr<const Moving>& what = moving[type->first];
        if (!what)
            what = std::make_shared<Moving>(
                Moving{load_drawn_model(paks, "elements/" + c.model + ".msh", "elemtxt/", names),
                       parse_animation(paks.read(animation))});
        if (what->animation.frames.empty()) continue;
        const int turn = object.rotation & 3;
        if (lower(c.model).rfind("spot", 0) == 0) {
            // What moves of a spotlight is its beam, which the original never draws: only its light is left of it.
            const int kind = spot_kind(c.model);
            if (kind == 4) continue;
            if (motion->spots.empty()) motion->spot = spot_rules(paks.read("adjust.ini"));
            motion->spots.push_back(spot_of(kind, object, c, what));
            continue;
        }
        Mover mover{what};
        for (const Material& material : what->model.materials) {
            if (material.name == "ANI-SMOKE") {
                mover.batches.push_back(kNotDrawn);
                continue;
            }
            const std::vector<Scene::Point>* points = &moving_textures.points(material.texture + ".3df");
            size_t at = 0;
            while (&parts.batches[at].points != points) ++at;
            mover.batches.push_back(at);
        }
        const float heading = ((turn * 64 + c.angle + 64) & 255) * kTurn;
        mover.cos = std::cos(heading);
        mover.sin = std::sin(heading);
        mover.scale = c.scale;
        mover.resting = c.switched && lower(c.model) != "19ani";
        mover.col = object.x;
        mover.row = object.y;
        const float x = object.x * kCell + kCell / 2 + c.place[turn][0],
                    y = object.y * kCell + kCell / 2 + c.place[turn][1], floor = -object.flags * kLevel;
        mover.x = x + c.center_x * mover.cos - c.center_y * mover.sin;
        mover.y = y + c.center_y * mover.cos + c.center_x * mover.sin;
        mover.z = floor - c.level;
        // The moving part takes the lamps where it stands on the floor (0x4a8130).
        mover.centre = static_cast<uint32_t>(objects.centres.size());
        objects.centres.push_back({mover.x, mover.y, floor});
        mover.light =
            side_light(map.lights, map.settings.object_ambient, {x, y, -c.light_level}, c.light_mult, c.ambient);
        motion->movers.push_back(std::move(mover));
    }
    for (const Corner& c : lit)
        welds.shine(c.place, object_light(map.lights, map.settings, c.at, welds.normal(c.place), c.light_mult),
                    c.object);
    for (Scene::Batch& batch : objects.batches)
        for (Scene::Point& point : batch.points) {
            point.side = welds.side(point.light);  // until here the light holds the place in the welds
            point.light = welds.light(point.light);
        }

    light_ground(ground, map, shadow);

    Scene scene;
    motion->liquids = ground_batches(scene, ground, renderer);
    motion->floors = ground.textures.size();
    for (Scene::Batch& batch : objects.batches) scene.batches.push_back(std::move(batch));
    scene.centres = std::move(objects.centres);
    const size_t first = scene.batches.size();
    for (Mover& mover : motion->movers)
        for (size_t& batch : mover.batches)
            if (batch != kNotDrawn) batch += first;
    for (Scene::Batch& batch : parts.batches) {
        motion->moving.push_back(scene.batches.size());
        scene.batches.push_back(std::move(batch));
    }
    // The briefing never calls animate(): the moving parts of the animated obstacles stand in it as they rest (the
    // original draws them from the first picture on, rr_soft.exe 0x4a7cb0).
    if (!gates_move)
        for (const Mover& mover : motion->movers) add_mover(scene.batches, mover, 0, {});
    scene.light = ground.light;
    scene.width = ground.width, scene.height = ground.height;
    scene.heights = ground.heights;
    ground.textures.clear();
    motion->ground = std::move(ground);
    scene.motion = motion;
    return scene;
}

std::array<float, 3> project(const Camera& camera, const View& view, float x, float y, float z) {
    const float tilt = -camera.pitch * kTurn, heading = camera.heading * kTurn, distance = -camera.z;
    const float ct = std::cos(tilt), st = std::sin(tilt), ch = std::cos(heading), sh = std::sin(heading);
    const float dx = x - camera.x, dy = y - camera.y;
    const float along = dx * sh + dy * ch - distance * st, up = z - distance * ct;
    const float depth = -st * along - ct * up, focal = view.lens();
    return {view.x + view.width * view.scale / 2 + focal * (dx * ch - dy * sh) / depth,
            view.y + view.height * view.scale / 2 + focal * view.tall * (ct * along - st * up) / depth, depth};
}

Ray ray_through(const Camera& camera, const View& view, float sx, float sy) {
    const float tilt = -camera.pitch * kTurn, heading = camera.heading * kTurn, distance = -camera.z;
    const float ct = std::cos(tilt), st = std::sin(tilt), ch = std::cos(heading), sh = std::sin(heading);
    const float focal = view.lens();
    const float right = (sx - view.x - view.width * view.scale / 2) / focal;
    const float down = (sy - view.y - view.height * view.scale / 2) / (focal * view.tall);
    // Per unit of depth.
    const float along = ct * down - st, up = -st * down - ct;
    return {{camera.x + distance * st * sh, camera.y + distance * st * ch, distance * ct},
            {right * ch + along * sh, -right * sh + along * ch, up}};
}

// The rows of a triangle as the software renderer of the original fills them (rr_soft.exe 0x4b542c): affine in 16.16
// fixed point and sampled on whole pixels. Texture coordinates are taken on the left edge itself and written to the
// first pixel right of it. paired: the ground, which the original writes two pixels at a time, the second with the v of
// the first (0x4e6571).
void add_rows(std::vector<Row>& out, std::array<Vertex, 3> t, int width, int height, bool paired) {
    std::sort(t.begin(), t.end(), [](const Vertex& a, const Vertex& b) { return a.y < b.y; });
    const Vertex &top = t[0], &mid = t[1], &low = t[2];
    const double det = double(mid.x - top.x) * (low.y - top.y) - double(low.x - top.x) * (mid.y - top.y);
    if (det == 0) return;
    // What runs linearly over the triangle: its step to the right and downwards and its value at (0, 0).
    struct Plane {
        float right, down, start;
        double at(double x, double y) const { return double(right) * x + double(down) * y + start; }
    };
    const auto plane = [&](double a, double b, double c) {
        const double right = ((b - a) * (low.y - top.y) - (c - a) * (mid.y - top.y)) / det;
        const double down = ((c - a) * (mid.x - top.x) - (b - a) * (low.x - top.x)) / det;
        return Plane{float(right), float(down), float(a - right * top.x - down * top.y)};
    };
    const double wide = width * 65536.0, high = height * 65536.0;
    const Plane u = plane(top.u * wide, mid.u * wide, low.u * wide);
    const Plane v = plane(top.v * high, mid.v * high, low.v * high);
    // One over the depth, which is linear on screen; in millionths so that a float holds it well.
    const Plane near = plane(1e6 / top.depth, 1e6 / mid.depth, 1e6 / low.depth);
    std::array<Plane, 3> light;
    for (int c = 0; c < 3; ++c) {
        const auto of = [c](const Vertex& a) { return a.light >> (16 - 8 * c) & 255; };
        light[c] = plane(of(top), of(mid), of(low));
    }
    const auto slope = [](const Vertex& a, const Vertex& b) { return b.y == a.y ? 0.0f : (b.x - a.x) / (b.y - a.y); };
    const float longer = slope(top, low);
    const bool long_left = mid.x > top.x + longer * (mid.y - top.y);
    const double du = std::rint(u.right), dv = std::rint(v.right);

    // In double as the original: in float a level edge on an odd row rounds away from both sides and leaves a gap.
    long row = std::lrint(top.y + 0.5);
    for (int half = 0; half < 2; ++half) {
        const Vertex& from = half ? mid : top;
        const long last = std::lrint(half ? low.y - 0.5 : mid.y - 0.4999999);
        if (row > last) continue;
        const float shorter = slope(from, half ? low : mid);
        const float left_slope = long_left ? longer : shorter, right_slope = long_left ? shorter : longer;
        const Vertex &left = long_left ? top : from, &right = long_left ? from : top;
        const float x = left.x + (row - left.y) * left_slope;
        long long xl = std::llrint(x * 65536.0), xr = std::llrint((right.x + (row - right.y) * right_slope) * 65536.0);
        const long long xl_step = std::llrint(left_slope * 65536.0), xr_step = std::llrint(right_slope * 65536.0);
        // Whole numbers, kept as doubles: in a 32 bit build turning a 64 bit one into a double is a call.
        double u_at = std::rint(u.at(x, row)), v_at = std::rint(v.at(x, row));
        const double u_step = std::rint(u.at(left_slope, 1) - u.start),
                     v_step = std::rint(v.at(left_slope, 1) - v.start);
        for (; row <= last; ++row, xl += xl_step, xr += xr_step, u_at += u_step, v_at += v_step) {
            const long first = static_cast<long>(xl >> 16) + 1, end = static_cast<long>(xr >> 16);
            if (end < first) continue;
            // The columns from a to b: column c covers [c, c + 1) and is sampled in its middle.
            const auto strip = [&](long a, long b, float pair) {
                const auto side = [&](long edge) {
                    const double column = edge - 0.5, steps = column - first;
                    uint32_t colour = 0;
                    for (int c = 0; c < 3; ++c) {
                        const double value = std::clamp(light[c].at(column, row), 0.0, 255.0);
                        int whole = static_cast<int>(value);  // std::lround is a call
                        whole += value - whole >= 0.5;
                        colour |= static_cast<uint32_t>(whole) << (16 - 8 * c);
                    }
                    return Row::End{static_cast<float>((u_at + steps * du) / wide),
                                    static_cast<float>((v_at + steps * dv) / high),
                                    static_cast<float>(1e6 / std::max(near.at(column, row), 1e-3)), colour};
                };
                out.push_back(
                    {static_cast<int>(row), static_cast<int>(a), static_cast<int>(b), side(a), side(b), pair});
            };
            long from_column = first;
            const float pair = paired ? static_cast<float>(dv / high) : 0;
            // A row that starts on the second pixel of a pair writes that one by itself.
            if (pair != 0 && first % 2 == 0) {
                strip(first, first + 1, 0);
                ++from_column;
            }
            if (from_column <= end) strip(from_column, end + 1, pair);
        }
    }
}

namespace {

// What a batch comes to on screen with one of its textures: its triangles, cut into rows, or whole if they glow.
struct Triangles {
    std::vector<Row> rows;
    std::vector<Vertex> whole;
};
// For the texture, the half sized one and each of Batch::smaller.
using Built = std::vector<Triangles>;

size_t texture_sizes(const Scene::Batch& batch) {
    return 2 + batch.smaller.size();
}
int texture_of(const Scene::Batch& batch, size_t size) {
    return size == 0 ? batch.texture : size == 1 ? batch.half : batch.smaller[size - 2];
}
Blend blend_of(const Scene::Batch& batch) {
    return batch.adding ? Blend::kAdd : batch.darkening ? Blend::kDarken : Blend::kCover;
}

// Pure: it reads its arguments and nothing else, so batches may be built on several threads at once.
Built build_batch(const Scene::Batch& batch, const Camera& camera, const View& view, bool glow, bool paired,
                  size_t first_point, size_t end_point) {
    const float tilt = -camera.pitch * kTurn, heading = camera.heading * kTurn, distance = -camera.z;
    const float ct = std::cos(tilt), st = std::sin(tilt), ch = std::cos(heading), sh = std::sin(heading);
    const float focal = view.lens();
    const float middle_x = view.x + view.width * view.scale / 2, middle_y = view.y + view.height * view.scale / 2;

    struct Seen {
        float right, down, depth, u, v;
        uint32_t light;
    };
    Built built(texture_sizes(batch));
    const int smallest = batch.half == batch.texture ? 0 : static_cast<int>(built.size()) - 1;
    for (size_t i = first_point; i + 2 < end_point; i += 3) {
        // Five sides add at most five corners to a convex polygon. 19 holds even when rounding makes it concave.
        Seen in[3], out[19], cut[19];
        for (int k = 0; k < 3; ++k) {
            const Scene::Point& p = batch.points[i + k];
            const float dx = p.x - camera.x, dy = p.y - camera.y;
            const float y = dx * sh + dy * ch - distance * st, z = p.z - distance * ct;
            in[k] = {dx * ch - dy * sh, ct * y - st * z, -st * y - ct * z, p.u, p.v, p.light};
        }
        // Cut off what is nearer than the renderer takes and what lies outside the picture, in front of the projection
        // as the original does: the new corners keep u, v and light of their place in the world, and the affine mapping
        // runs between them.
        // A corner is inside a side when right * a + down * b + depth * c + d >= 0.
        const float wide = view.width * view.scale, high = view.height * view.scale;
        const std::array<std::array<float, 4>, 5> sides{{{0, 0, 1, -kNearDepth},
                                                         {focal, 0, middle_x - view.x, 0},
                                                         {-focal, 0, view.x + wide - middle_x, 0},
                                                         {0, focal * view.tall, middle_y - view.y, 0},
                                                         {0, -focal * view.tall, view.y + high - middle_y, 0}}};
        // Most triangles of a map lie wholly outside one side, most of the others inside all of them.
        unsigned outside_one = ~0u, outside_any = 0;
        for (const Seen& s : in) {
            unsigned code = 0;
            for (unsigned k = 0; k < sides.size(); ++k) {
                const std::array<float, 4>& side = sides[k];
                if (!(side[0] * s.right + side[1] * s.down + side[2] * s.depth + side[3] >= 0)) code |= 1u << k;
            }
            outside_one &= code;
            outside_any |= code;
        }
        if (outside_one) continue;
        int count = 3;
        std::copy(in, in + 3, out);
        for (const auto& side : sides) {
            if (!outside_any) break;
            const auto inside = [&side](const Seen& s) {
                return side[0] * s.right + side[1] * s.down + side[2] * s.depth + side[3];
            };
            int kept = 0;
            for (int k = 0; k < count; ++k) {
                const Seen& a = out[k];
                const Seen& b = out[(k + 1) % count];
                const float from = inside(a), to = inside(b);
                if (from >= 0) cut[kept++] = a;
                if ((from >= 0) != (to >= 0)) {
                    const float t = from / (from - to);
                    cut[kept++] = {a.right + t * (b.right - a.right),
                                   a.down + t * (b.down - a.down),
                                   a.depth + t * (b.depth - a.depth),
                                   a.u + t * (b.u - a.u),
                                   a.v + t * (b.v - a.v),
                                   blend(a.light, b.light, t)};
                }
            }
            count = kept;
            std::copy(cut, cut + count, out);
        }
        const auto project = [&](const Seen& s) {
            return Vertex{middle_x + focal * s.right / s.depth,
                          middle_y + focal * view.tall * s.down / s.depth,
                          s.u,
                          s.v,
                          s.depth,
                          s.light};
        };
        for (int k = 2; k < count; ++k) {
            const Vertex a = project(out[0]), b = project(out[k - 1]), c = project(out[k]);
            const int wanted = view.mipmaps ? mipmap_of(a, b, c, batch.width, batch.height)
                                            : static_cast<int>(shrunk(a, b, c, batch.width, batch.height));
            const int shift = std::min(wanted, smallest);
            Triangles& to = built[static_cast<size_t>(shift)];
            if (!glow) {
                add_rows(to.rows, {a, b, c}, batch.width >> shift, batch.height >> shift, paired);
                continue;
            }
            // The glow stays whole triangles, half a pixel on so that they are sampled where rows are: Direct3D copies
            // the frame for every triangle of it.
            for (Vertex v : {a, b, c}) {
                v.x += 0.5f, v.y += 0.5f;
                to.whole.push_back(v);
            }
        }
    }
    return built;
}

void submit(Renderer& renderer, int texture, const Triangles& list, bool lit) {
    if (!list.rows.empty()) renderer.draw_rows(texture, list.rows.data(), static_cast<int>(list.rows.size()));
    if (!list.whole.empty()) renderer.draw_glow(texture, list.whole.data(), static_cast<int>(list.whole.size()), lit);
}

}  // namespace

void draw_batch(const Scene::Batch& batch, const Camera& camera, const View& view, bool glow, Renderer& renderer,
                bool paired) {
    glow = glow || batch.oring;
    const Built built = build_batch(batch, camera, view, glow, paired, 0, batch.points.size());
    const Blend blend = blend_of(batch);
    if (blend != Blend::kCover) renderer.set_blend(blend);
    for (size_t size = 0; size < built.size(); ++size)
        submit(renderer, texture_of(batch, size), built[size], batch.oring);
    if (blend != Blend::kCover) renderer.set_blend(Blend::kCover);
}

namespace {

// What the lamps throw on a thing, taken at one point of it for all of it (0x4029e0, 0x4a8130, 0x43d4b0): a colour
// for each side, full within the inner range, less from there on and nothing beyond the outer one. False when no lamp
// reaches it.
bool lamp_light(const Position& at, const std::vector<Lamp>& lamps, SideLight& sides) {
    sides = {};
    bool reached = false;
    for (const Lamp& lamp : lamps) {
        const float d[3] = {lamp.x - at[0], lamp.y - at[1], lamp.z - at[2]};
        const float far = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        if (far >= lamp.range2 || far == 0) continue;
        const float weight = far < lamp.inner2 ? 1 : 1 - (far - lamp.inner2) / (lamp.range2 - lamp.inner2);
        reached = true;
        for (int axis = 0; axis < 3; ++axis) {
            const float part = d[axis] / std::sqrt(far) * weight;
            // +x, -x, +y, -y, below, above.
            auto& side = sides[2 * axis + ((part > 0) == (axis == 2) ? 1 : 0)];
            const float colour[3] = {lamp.r, lamp.g, lamp.b};
            for (int c = 0; c < 3; ++c) side[c] = std::min(255.0f, side[c] + colour[c] * std::abs(part));
        }
    }
    return reached;
}

void add_light(Scene::Point& point, uint32_t added) {
    uint32_t light = 0;
    for (int shift = 0; shift < 24; shift += 8)
        light |= std::min(255u, (point.light >> shift & 255) + (added >> shift & 255)) << shift;
    point.light = light;
}

}  // namespace

void light_up(std::vector<Scene::Point>& points, const std::vector<Lamp>& lamps, const std::array<float, 3>& at) {
    SideLight sides;
    if (!lamp_light(at, lamps, sides)) return;
    for (size_t t = 0; t + 2 < points.size(); t += 3) {
        const Scene::Point &a = points[t], &b = points[t + 1], &c = points[t + 2];
        const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
        Position n{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length == 0) continue;
        for (float& v : n) v /= length;
        const uint32_t added = shine_of(sides, n);
        for (size_t i = t; i < t + 3; ++i) add_light(points[i], added);
    }
}

void draw_scene(const Scene& scene, const Camera& camera, const View& view, Renderer& renderer,
                const std::vector<Flash>& flashes, const std::vector<Lamp>& lamps) {
    // What the lamps throw on each part of the obstacles; most parts are out of their reach.
    std::vector<SideLight> sides(scene.centres.size());
    std::vector<char> reached(scene.centres.size());
    for (size_t i = 0; i < sides.size(); ++i) reached[i] = lamp_light(scene.centres[i], lamps, sides[i]);
    // What the flashes light is a copy of the batch.
    const size_t count = scene.batches.size();
    std::vector<Scene::Batch> lit(count);
    std::vector<const Scene::Batch*> source(count);
    for (size_t at = 0; at < count; ++at) {
        const Scene::Batch& batch = scene.batches[at];
        source[at] = &batch;
        if (at < scene.ground && !scene.hidden.empty()) {
            // By the cell the middle of a triangle lies in; the rows not yet shown are left out or dimmed.
            lit[at] = batch;
            std::vector<Scene::Point>& points = lit[at].points;
            size_t kept = 0;
            for (size_t i = 0; i + 2 < points.size(); i += 3) {
                const int column = static_cast<int>((points[i].x + points[i + 1].x + points[i + 2].x) / 600);
                const int row = static_cast<int>((points[i].y + points[i + 1].y + points[i + 2].y) / 600);
                const size_t cell = static_cast<size_t>(row) * scene.width + column;
                if (cell < scene.hidden.size() && scene.hidden[cell]) continue;
                const float share = row < scene.cut_row ? 1 : scene.cut_share;
                if (share <= 0) continue;
                for (size_t k = i; k < i + 3; ++k) {
                    Scene::Point point = points[k];
                    if (share < 1) {
                        uint32_t dimmed = 0;
                        for (int shift = 16; shift >= 0; shift -= 8)
                            dimmed = dimmed << 8 | static_cast<uint32_t>((point.light >> shift & 255) * share);
                        point.light = dimmed;
                    }
                    if (!flashes.empty() && share >= 1)
                        point.light = flashed(point.light, point.x, point.y, scene.width, scene.height, flashes);
                    points[kept++] = point;
                }
            }
            points.resize(kept);
            source[at] = &lit[at];
            continue;
        }
        if (batch.adding || batch.oring || (at < scene.ground ? flashes.empty() : lamps.empty())) continue;
        lit[at] = batch;
        source[at] = &lit[at];
        if (at >= scene.ground) {
            for (Scene::Point& point : lit[at].points) {
                if (point.part >= reached.size() || !reached[point.part]) continue;
                const SideLight& side = sides[point.part];
                if (point.nx != 0 || point.ny != 0 || point.nz != 0) {
                    add_light(point, shine_of(side, {point.nx, point.ny, point.nz}));
                    continue;
                }
                // What stands still takes one side as it is, not weighed by how far it is turned to it (0x4029e0).
                uint32_t added = 0;
                for (const float c : side[point.side]) added = added << 8 | static_cast<uint32_t>(std::lrint(c));
                add_light(point, added);
            }
            continue;
        }
        for (Scene::Point& p : lit[at].points) p.light = flashed(p.light, p.x, p.y, scene.width, scene.height, flashes);
    }

    // The triangles of a batch do not depend on one another, nor do the batches: the cores of the machine build the
    // vertices in blocks while the calling thread hands the finished ones to the renderer in their order. What is
    // drawn, and in which order, is what a single thread would draw.
    constexpr size_t kBlock = 3 * 1024;  // points of a block
    struct Block {
        size_t batch, first, end;
        Built built;
        std::atomic<bool> ready{false};
    };
    std::vector<std::unique_ptr<Block>> blocks;
    std::vector<size_t> starts(count + 1);
    for (size_t at = 0; at < count; ++at) {
        starts[at] = blocks.size();
        const size_t points = source[at]->points.size();
        for (size_t first = 0; first < points; first += kBlock)
            blocks.push_back(std::unique_ptr<Block>(new Block{at, first, std::min(points, first + kBlock), {}}));
    }
    starts[count] = blocks.size();
    std::atomic<size_t> next{0};
    const auto build = [&](Block& block) {
        const Scene::Batch& batch = scene.batches[block.batch];
        const bool paired = view.pairs && block.batch < scene.ground && !batch.adding && !batch.oring;
        block.built = build_batch(*source[block.batch], camera, view, batch.oring, paired, block.first, block.end);
        block.ready.store(true, std::memory_order_release);
    };
    const auto work = [&] {
        for (size_t at; (at = next++) < blocks.size();) build(*blocks[at]);
    };
    const Helpers helpers(blocks.size(), work);
    for (size_t at = 0; at < count; ++at) {
        // While a block is not ready the calling thread builds the next one itself instead of waiting.
        for (size_t b = starts[at]; b < starts[at + 1]; ++b)
            while (!blocks[b]->ready.load(std::memory_order_acquire)) {
                const size_t mine = next++;
                if (mine < blocks.size())
                    build(*blocks[mine]);
                else
                    std::this_thread::yield();
            }
        if (at == scene.ground) renderer.clear_depth();
        const Scene::Batch& batch = scene.batches[at];
        const Blend blend = blend_of(batch);
        if (blend != Blend::kCover) renderer.set_blend(blend);
        // All of one texture before the other: where two surfaces lie at one depth the later one wins.
        for (size_t size = 0; size < texture_sizes(batch); ++size)
            for (size_t b = starts[at]; b < starts[at + 1]; ++b) {
                submit(renderer, texture_of(batch, size), blocks[b]->built[size], batch.oring);
                blocks[b]->built[size] = {};
            }
        if (blend != Blend::kCover) renderer.set_blend(Blend::kCover);
    }
}

Image render_preview(const Scene& scene, const Camera& camera, Renderer& renderer) {
    Image image{kPreviewWidth, kPreviewHeight, {}};
    image.pixels.assign(static_cast<size_t>(kPreviewWidth) * kPreviewHeight, 0xFF000000u);
    if (!renderer.begin_frame(kPreviewWidth, kPreviewHeight, 0)) return image;
    draw_scene(scene, camera, {kPreviewWidth, kPreviewHeight, -0.5f, -0.5f}, renderer);
    Image seen;
    if (!renderer.end_frame(&seen)) return image;
    // The original draws 16 bit colour.
    for (uint32_t& pixel : seen.pixels) pixel = rgb565(pixel);
    return seen;
}

}  // namespace rr
