#include "game/backdrop.h"

#include <algorithm>

#include "re/viewport.h"

namespace rr {
namespace {

// Stretched this far once for each picture and to the frame with the nearest texel: blending the texels while drawing
// takes the software renderer several times as long, and the picture is too smooth to show the difference.
constexpr int kColumns = 480, kRows = 270;

}  // namespace

Backdrop::Backdrop(Renderer& renderer)
    : renderer_(renderer),
      texture_(renderer.add_texture(
          {kColumns, kRows, std::vector<uint32_t>(static_cast<size_t>(kColumns) * kRows, 0xFF000000u), {}})) {}

void Backdrop::set(const Image& picture) {
    Image small{kColumns, kRows, {}, {}};
    re::make_backdrop(picture.pixels.data(), picture.width, picture.height, kColumns, kRows, small.pixels);
    for (uint32_t& pixel : small.pixels) pixel |= 0xFF000000u;
    renderer_.update_texture(texture_, small);
}

void Backdrop::draw(const Layout& layout, const re::Fit& picture, float from, float to, uint32_t light) const {
    if (!layout.blur) return;
    const float width = static_cast<float>(layout.frame_width), height = static_cast<float>(layout.frame_height);
    const auto piece = [&](float left, float top, float right, float bottom) {
        left = std::max(left, from), right = std::min(right, to);
        if (left >= right || top >= bottom) return;
        const auto corner = [&](float x, float y) { return Vertex{x, y, x / width, y / height, 0, light}; };
        const Vertex a = corner(left, top), b = corner(right, top), c = corner(right, bottom), d = corner(left, bottom);
        const Vertex triangles[] = {a, b, c, a, c, d};
        renderer_.draw(texture_, triangles, 6);
    };
    const float right = picture.x + 640 * picture.scale, bottom = picture.y + 480 * picture.scale;
    piece(0, 0, width, picture.y);
    piece(0, picture.y, picture.x, bottom);
    piece(right, picture.y, width, bottom);
    piece(0, bottom, width, height);
}

}  // namespace rr
