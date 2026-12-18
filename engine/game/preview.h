// The mission preview of the briefing: a small window into the map, seen by the cameras of lev-<side>-<n>.seq. Only
// the ground so far; obstacles, models and light are not drawn yet. All numbers are measured on the original with a
// probe map (docs/exploration.md).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "gfx/image.h"

namespace rr {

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
    int width = 0, height = 0;    // in cells of 200 units
    std::vector<uint16_t> cells;  // row by row, an index into textures
    std::vector<Image> textures;  // an empty one is black
};

// maps/<name>/<name>.bf with the textures its .dct names. Throws std::runtime_error.
Ground load_ground(const PakSet& paks, const std::string& name);

constexpr int kPreviewWidth = 180, kPreviewHeight = 135;
Image render_preview(const Ground& ground, const Camera& camera);

}  // namespace rr
