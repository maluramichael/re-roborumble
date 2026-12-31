// The mission preview of the briefing: a small window into the map, seen by the cameras of lev-<side>-<n>.seq. Ground
// with its pits and the obstacles on it, lit and shaded per corner. All numbers are measured on the original with probe
// maps or read from its software renderer (docs/exploration.md).
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "gfx/renderer.h"

namespace rr {

struct Map;

// One line of a .seq: "heading pitch x y z 90". Angles in 256ths of a turn, x and y are the point of the ground in the
// middle of the view, z is minus the distance from it. Pitch 0 looks straight down. The last number has no effect on
// the preview.
struct Camera {
    float heading, pitch, x, y, z;
};

// The first line is where the mission starts, line n the n-th view of its briefing. Throws std::runtime_error on a
// file that is shorter than its count says.
std::vector<Camera> parse_seq(const std::string& text);

struct Ground {
    int width = 0, height = 0;       // in cells of 200 units
    std::vector<uint16_t> cells;     // row by row, an index into textures
    std::vector<uint8_t> levels;     // row by row, how deep the corner at the top left of the cell lies; may be empty
    std::vector<Image> textures;     // an empty one is black
    std::vector<uint8_t> jitter;     // row by row, two per cell: the shift of its corner in x and y; may be empty
    std::vector<uint32_t> light;     // row by row, (width + 1) * (height + 1) corners; may be empty (full light)
    std::vector<uint8_t> turns;      // row by row, how the texture lies in the cell (Cell::turn); may be empty
    std::vector<uint8_t> diagonals;  // as Map::diagonals; may be empty
    std::vector<uint32_t>
        liquid;  // row by row, the colour of the water, acid or ice in the cell, 0 without; may be empty
    std::vector<float> heights;  // as light: the corners, z growing upwards
};

// The triangles of a map, by texture. The textures live in the renderer the scene was made with.
struct Scene {
    struct Point {
        float x, y, z, u, v;  // world units, z grows upwards
        uint32_t light = 0xFFFFFF;
        // Of an obstacle, for the lamps: which of `centres` it belongs to, and the normal of the corner of what moves.
        // What stands still has no normal here but the one side of the lamps that lights it (Welds::face).
        float nx = 0, ny = 0, nz = 0;
        uint32_t part = 0;
        uint8_t side = 0;
    };
    struct Batch {
        int texture;
        std::vector<Point> points;  // triangle list
        // For the triangles that show the texture smaller than it is: a copy of half its size (or texture again).
        int half = 0;
        std::vector<int> smaller = {};  // with View::mipmaps: a quarter of its size, an eighth and so on; may be empty
        int width = 1, height = 1;      // of texture, in texels
        bool adding = false;            // added to what lies below it
        bool oring = false;             // ORed into what lies below it, in 16 bit colour, lit (liquids)
        bool darkening = false;         // takes its texels off what lies below it (the shadows of robots)
    };
    std::vector<Batch> batches;
    std::vector<std::array<float, 3>> centres;  // where each part of the obstacles takes the light of the lamps
    // The first `ground` batches are the ground: everything after them stands on it and is never hidden by it, as in
    // the original.
    // The light of the corners of the ground, a row of them for every row of cells and one more.
    std::vector<uint32_t> light;
    std::vector<float> heights;  // of the same corners, z growing upwards
    int width = 0, height = 0;   // of the map, in cells
    size_t ground = 0;
    // The last mission cuts its map (rr_soft.exe 0x40cbd0): the ground of the hidden cells is not drawn, and from
    // cut_row on it is lit by cut_share only, 0 until the last rows are shown.
    std::vector<uint8_t> hidden;  // a byte a cell, empty without
    int cut_row = 0x7FFF;
    float cut_share = 0;

    // What moves while a mission runs, for animate(). The batches of the obstacles that move are empty until then.
    std::shared_ptr<const struct Motion> motion;
};

// The picture of the animation a switched obstacle (a gate) on a cell of the map shows.
struct Posed {
    int x, y, frame;
};

// The waves of the liquids as they are in picture `frame` of the mission, and the animated obstacles as they are after
// `tick` ticks of the game. A gate that is not posed is closed.
// The cells of `iced`, row by row, show ice in place of their liquid.
void animate(Scene& scene, int frame, int tick, const std::vector<Posed>& posed = {},
             const std::vector<size_t>& iced = {});

// The corner of the ground at column x and row y, in world units: jitter moves it off its place in the grid.
std::array<float, 2> ground_corner(const Ground& ground, int x, int y);

void add_ground(Scene& scene, const Ground& ground, Renderer& renderer);

// A texture with its half sized one, without points yet; mipmaps: with the smaller ones too.
Scene::Batch make_batch(Renderer& renderer, const Image& image, bool mipmaps = false);

// The ground and the obstacles of maps/<name>/. Liquids and animated obstacles stand until animate() moves them.
// Throws std::runtime_error.
Scene load_scene(const PakSet& paks, const std::string& name, Renderer& renderer, bool gates_move = false);
Scene load_scene(const PakSet& paks, const Map& map, Renderer& renderer, bool gates_move);

// Where a picture of width x height lies in the open frame: its top left corner and how many times as large it is.
struct View {
    int width, height;
    float x = 0, y = 0, scale = 1;
    // The focal length downwards is this part of the one across.
    float tall = 0.9375f;
    // Draw the ground two pixels at a time, see add_rows() of preview.cpp.
    bool pairs = false;
    // The focal length across in pixels of the picture; 0: the width of the picture.
    int focal = 0;
    // Each triangle takes the texture whose texels come nearest to a pixel, from Batch::smaller too. Without it only
    // the half one is used, as in the software renderer of the original.
    bool mipmaps = false;
    // The focal length across in pixels of the frame.
    float lens() const { return static_cast<float>(focal > 0 ? focal : width) * scale; }
};

// Where a point of the world lies in the picture of draw_batch: x and y in the frame and the distance along the view.
std::array<float, 3> project(const Camera& camera, const View& view, float x, float y, float z);
// The way back: the line of the world that shows at (sx, sy) of the frame, the eye and one step along it.
struct Ray {
    std::array<float, 3> from, step;
};
Ray ray_through(const Camera& camera, const View& view, float sx, float sy);

// A triangle that lies on the screen already, cut into the rows the original fills: its corners are pixels of the
// original. width and height are those of the texture; see preview.cpp.
void add_rows(std::vector<Row>& out, std::array<Vertex, 3> triangle, int width, int height, bool paired);
// The triangles of one batch as the camera sees them; glow: see Renderer::draw_glow.
// paired: the ground, see add_rows() of preview.cpp.
void draw_batch(const Scene::Batch& batch, const Camera& camera, const View& view, bool glow, Renderer& renderer,
                bool paired = false);
// A flash that lights the ground about (x, y) for one picture: its colour is added to the light of the corners, less
// the farther away they are, nothing from 640 units on. One that is everywhere (lightning) lights all corners alike.
struct Flash {
    float x, y;
    uint32_t colour;
    bool everywhere = false;
};
// A light on the side of what faces it, full within the inner range, gone beyond the outer one (both squared).
struct Lamp {
    float x, y, z, r, g, b, range2, inner2;
};
// Each triangle by how much it is turned to the lamps, which light the whole thing as they reach its point `at`.
void light_up(std::vector<Scene::Point>& points, const std::vector<Lamp>& lamps, const std::array<float, 3>& at);
// The light with what the flashes add to a corner of the ground at (x, y) of a map of `width` times `height` cells.
uint32_t flashed(uint32_t light, float x, float y, int width, int height, const std::vector<Flash>& flashes);
// The light of the spotlights in picture `frame` of the mission: appends what they throw on the floor and the lamps
// that shine on what stands about them. Their beams are not drawn, as in the original.
void spot_lights(const Scene& scene, int frame, std::vector<Flash>& floor, std::vector<Lamp>& lamps);
// The lamps light the obstacles, the flashes the ground.
void draw_scene(const Scene& scene, const Camera& camera, const View& view, Renderer& renderer,
                const std::vector<Flash>& flashes = {}, const std::vector<Lamp>& lamps = {});

constexpr int kPreviewWidth = 180, kPreviewHeight = 135;
// Black where there is nothing, and as a whole while the renderer cannot draw.
Image render_preview(const Scene& scene, const Camera& camera, Renderer& renderer);

}  // namespace rr
