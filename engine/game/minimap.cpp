// The map display at the top right, as rr_soft.exe draws and reads it (docs/exploration.md, "Kleine Karte"). It turns
// with the camera: what lies ahead is up. The numbers are those of adjust.ini.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "game/mission.h"

namespace rr {
namespace {

constexpr float kTurn = 6.2831853f / 256;
constexpr int kMapX = 613, kMapY = 40;  // map_disp_x, map_disp_y
constexpr float kPerUnit = 1.0f / 150;  // pixels of a world unit for the marks on the map
constexpr float kQuad = 0.55f;          // map_scale: the picture of the map under them
constexpr int kEdge = 3;                // map_frame, texels about the map
constexpr int kTexture = 128;
// map_color, on_map_color and the red of the frame through the 8 bit palette, as on pictures of the original.
constexpr uint32_t kGround = 0xFF393C00, kWall = 0xFF181C00, kFrame = 0xFFDE0000;

// The screen pixel in the middle of the map, for a map of width x height cells.
std::array<int, 2> centre(int width, int height) {
    const auto half = [](int cells) {
        const int halved = cells / 2;  // whole cells, as the original counts
        return static_cast<int>(std::lround(halved * 200 / 128.0f));
    };
    return {kMapX - half(width), kMapY + half(height)};
}

void set_minimap_pixel(Image& image, int column, int row, uint32_t colour) {
    if (column < kTexture && row < kTexture) image.pixels[row * kTexture + column] = colour;
}

void mark_terrain(Image& image, const World& world, const std::vector<Base>& bases, int rows) {
    // The cross of five cells a base stands on is taken too, but stays empty on the map.
    const auto under_base = [&](int column, int row) {
        return std::any_of(bases.begin(), bases.end(), [&](const Base& base) {
            return base.state != 0 && std::abs(column - static_cast<int>(base.x / kCell)) +
                                              std::abs(row - static_cast<int>(base.y / kCell)) <=
                                          1;
        });
    };
    const Grid& grid = world.grid();
    const bool storm_drain = world.storm_drain();
    for (int row = 0; row < std::min(grid.height, rows); ++row)
        for (int column = 0; column < grid.width; ++column) {
            const uint32_t flags = grid.at({column, row});
            // Taken and nothing else of the lowest bits: not the border, which the frame shows.
            if ((flags & (0x13 | kRobot)) == kTaken && !under_base(column, row))
                set_minimap_pixel(image, kEdge + column, kEdge + row, kWall);
            else if (storm_drain && (flags & kPit) != 0 && row > 0 && row < rows - 1 && column > 0 &&
                     column < grid.width - 1)
                set_minimap_pixel(image, kEdge + column, kEdge + row, 0xFF264D68);
        }
}

}  // namespace

// At the start of the mission: the ground, a frame and what stands on the cells. A cut map (rr_soft.exe 0x4730e0)
// shows no frame and only the ground of its cells, what stands on them up to the rows that are shown.
void Mission::load_minimap() {
    map_texture_ = renderer_.add_texture(minimap_image());
}

Image Mission::minimap_image() const {
    Image image{kTexture, kTexture, std::vector<uint32_t>(kTexture * kTexture, cut_ ? 0xFF000000u : kGround)};
    const int rows = cut_ ? std::min(height_, scene_.cut_row) : height_;
    for (int i = 0; !cut_ && i < width_; ++i) {
        set_minimap_pixel(image, kEdge + i, kEdge, kFrame);
        set_minimap_pixel(image, kEdge + i, kEdge + height_ - 1, kFrame);
    }
    for (int i = 0; !cut_ && i < height_; ++i) {
        set_minimap_pixel(image, kEdge, kEdge + i, kFrame);
        set_minimap_pixel(image, kEdge + width_ - 1, kEdge + i, kFrame);
    }
    for (int row = 0; cut_ && row < std::min(rows, height_ - 2); ++row)
        for (int column = 0; column < width_ - 2; ++column)
            if (!scene_.hidden[static_cast<size_t>(row) * width_ + column])
                set_minimap_pixel(image, kEdge + column, kEdge + row, kGround);
    if (world_) mark_terrain(image, *world_, bases_, rows);
    return image;
}

std::optional<std::array<float, 2>> Mission::on_minimap(int x, int y) const {
    x -= picture_width_ - 640;  // the map stands at the right edge
    const std::array<int, 2> middle = centre(width_, height_);
    const float c = std::cos(camera_.heading * kTurn), s = std::sin(camera_.heading * kTurn);
    const float dx = (x - middle[0]) / kPerUnit, dy = (y - middle[1]) / kPerUnit;
    const float wx = width_ * kCell / 2 + s * dy + c * dx, wy = height_ * kCell / 2 + c * dy - s * dx;
    if (wx < 0 || wy < 0 || wx >= width_ * kCell || wy >= height_ * kCell) return std::nullopt;
    return std::array<float, 2>{wx, wy};
}

void Mission::draw_minimap(float x, float y, float scale) {
    if (!world_) return;
    x += static_cast<float>(picture_width_ - 640) * scale;
    const std::array<int, 2> middle = centre(width_, height_);
    const float c = std::cos(camera_.heading * kTurn), s = std::sin(camera_.heading * kTurn);

    const float half_x = width_ * kCell * kQuad * kPerUnit, half_y = height_ * kCell * kQuad * kPerUnit;
    const float u = std::min((width_ + 2 * kEdge) * 127.0f / 128, 127.0f) / kTexture;
    const float v = std::min((height_ + 2 * kEdge) * 127.0f / 128, 127.0f) / kTexture;
    // Filled row by row as the original does it, or the thin lines of the walls fall on other pixels.
    const auto corner = [&](float dx, float dy, float tu, float tv) {
        return Vertex{x + (middle[0] + c * dx - s * dy) * scale, y + (middle[1] + s * dx + c * dy) * scale, tu, tv,
                      kNearDepth};
    };
    const Vertex a = corner(-half_x, -half_y, 0, 0), b = corner(half_x, -half_y, u, 0),
                 d = corner(half_x, half_y, u, v), e = corner(-half_x, half_y, 0, v);
    std::vector<Row> rows;
    add_rows(rows, {a, b, d}, kTexture, kTexture, false);
    add_rows(rows, {a, d, e}, kTexture, kTexture, false);
    renderer_.draw_rows(map_texture_, rows.data(), static_cast<int>(rows.size()));

    // A rectangle of one colour, the last column and row included. The fill of the original loses the last column of
    // an odd width that starts on an even column, which shows on the marks of the bases.
    const auto block = [&](uint32_t colour, int x1, int y1, int x2, int y2) {
        if (x1 % 2 == 0 && x2 > x1 && (x2 - x1) % 2 == 0) --x2;
        const float left = x + x1 * scale, top = y + y1 * scale;
        const float right = x + (x2 + 1) * scale, bottom = y + (y2 + 1) * scale;
        const Vertex p{left, top, 0, 0, 0, colour}, q{right, top, 1, 0, 0, colour}, r{right, bottom, 1, 1, 0, colour},
            t{left, bottom, 0, 1, 0, colour};
        const Vertex triangles[] = {p, q, r, p, r, t};
        renderer_.draw(white_, triangles, 6);
    };
    // A point of the world on the screen, before rounding.
    const auto to_map = [&](float wx, float wy) {
        const float dx = (wx - width_ * kCell / 2) * kPerUnit, dy = (wy - height_ * kCell / 2) * kPerUnit;
        return std::array<float, 2>{middle[0] + c * dx - s * dy, middle[1] + s * dx + c * dy};
    };
    // Marks stand on the near corner of their cell.
    const auto cell_of = [&](float wx, float wy) {
        const std::array<float, 2> at = to_map(std::floor(wx / kCell) * kCell, std::floor(wy / kCell) * kCell);
        return std::array<int, 2>{static_cast<int>(std::floor(at[0] + 0.01f)),
                                  static_cast<int>(std::floor(at[1] + 0.01f))};
    };

    for (const Robot& robot : world_->robots()) {
        if (robot.dead) continue;
        const std::array<int, 2> at = cell_of(robot.x, robot.y);
        block(fill_.at(robot.player), at[0], at[1], at[0] + 1, at[1] + 1);
    }
    // The bases pulse from the colour of their player to white, once in 64 frames (bases_blink, on_map_base_size = 2).
    const float pulse = (1 + std::sin((frames_ & 63) * 6.2831853f / 64)) / 2;
    for (int i = 0; i < kBases; ++i) {
        if (bases_[i].state == 0) continue;
        uint32_t colour = 0;
        for (int shift = 0; shift < 24; shift += 8) {
            const float own = static_cast<float>(fill_.at(i) >> shift & 255);
            colour |= static_cast<uint32_t>(std::lround(pulse * 255 + own * (1 - pulse))) << shift;
        }
        const std::array<int, 2> at = cell_of(bases_[i].x, bases_[i].y);
        block(rgb565(colour), at[0] - 1, at[1] - 2, at[0] + 1, at[1] + 2);
        block(rgb565(colour), at[0] - 2, at[1] - 1, at[0] + 2, at[1] + 1);
    }
    // Where the camera is: a square of 13 pixels.
    const std::array<float, 2> eye = to_map(camera_.x, camera_.y);
    const int ex = static_cast<int>(std::lrint(eye[0] + 0.5f)), ey = static_cast<int>(std::lrint(eye[1] + 0.5f));
    for (const int side : {-6, 6}) {
        fill(yellow_bar_, x, y, scale, ex - 6, ey + side, ex + 6, ey + side);
        fill(yellow_bar_, x, y, scale, ex + side, ey - 6, ex + side, ey + 6);
    }
}

}  // namespace rr
