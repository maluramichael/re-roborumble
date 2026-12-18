#include "game/preview.h"

#include <cmath>
#include <sstream>
#include <stdexcept>

#include "assets/texture.h"

namespace rr {
namespace {

constexpr float kCell = 200;
// Focal lengths in pixels of the window: the vertical one is 15/16 of the horizontal one.
constexpr float kFocalX = 180, kFocalY = 168.75f;
constexpr float kTurn = 6.2831853f / 256;

}  // namespace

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

Ground load_ground(const PakSet& paks, const std::string& name) {
    const std::string base = "maps/" + name + "/" + name;
    const std::vector<uint8_t> bf = paks.read(base + ".bf");
    const auto u32 = [&](size_t at) {
        return static_cast<uint32_t>(bf[at] | bf[at + 1] << 8 | bf[at + 2] << 16) | static_cast<uint32_t>(bf[at + 3])
                                                                                        << 24;
    };
    if (bf.size() < 8 || u32(0) < 1 || u32(4) < 1 || u32(0) > 512 || u32(4) > 512 ||
        bf.size() < 8 + static_cast<size_t>(u32(0)) * u32(4) * 9)
        throw std::runtime_error(".bf: bad size");

    Ground ground;
    ground.width = static_cast<int>(u32(0));
    ground.height = static_cast<int>(u32(4));
    for (size_t i = 0; i < static_cast<size_t>(ground.width) * ground.height; ++i)
        ground.cells.push_back(static_cast<uint16_t>(bf[8 + i * 9] | bf[9 + i * 9] << 8));

    const std::vector<uint8_t> dct = paks.read(base + ".dct");
    std::istringstream names({dct.begin(), dct.end()});
    for (std::string texture; names >> texture;) {
        const std::string file = "bkg/" + texture + ".3df";
        ground.textures.push_back(paks.contains(file) ? decode_3df(paks.read(file)) : Image());
    }
    return ground;
}

// One ray per pixel down to the ground, nearest texel. ponytail: the ground is flat and alone here; the 3D renderer of
// the mission replaces this when it draws obstacles and models.
Image render_preview(const Ground& ground, const Camera& camera) {
    Image image{kPreviewWidth, kPreviewHeight, {}};
    image.pixels.assign(static_cast<size_t>(kPreviewWidth) * kPreviewHeight, 0xFF000000u);
    const float tilt = -camera.pitch * kTurn, heading = camera.heading * kTurn, distance = -camera.z;
    const float ct = std::cos(tilt), st = std::sin(tilt), ch = std::cos(heading), sh = std::sin(heading);
    for (int row = 0; row < kPreviewHeight; ++row) {
        const float v = (row + 0.5f - kPreviewHeight / 2.0f) / kFocalY;
        const float down = ct + v * st;
        if (down <= 0.001f) continue;  // above the horizon
        const float t = distance * ct / down;
        // From the point in the middle of the view, turned by the heading.
        const float ly = distance * st + t * (v * ct - st);
        for (int column = 0; column < kPreviewWidth; ++column) {
            const float lx = t * (column + 0.5f - kPreviewWidth / 2.0f) / kFocalX;
            const float x = (camera.x + lx * ch + ly * sh) / kCell;
            const float y = (camera.y - lx * sh + ly * ch) / kCell;
            if (!(x >= 0 && y >= 0 && x < ground.width && y < ground.height)) continue;
            const int cx = static_cast<int>(x), cy = static_cast<int>(y);
            const size_t index = ground.cells[static_cast<size_t>(cy) * ground.width + cx];
            if (index >= ground.textures.size() || ground.textures[index].pixels.empty()) continue;
            const Image& texture = ground.textures[index];
            const int tx = static_cast<int>((x - cx) * texture.width), ty = static_cast<int>((y - cy) * texture.height);
            image.pixels[static_cast<size_t>(row) * kPreviewWidth + column] =
                texture.pixels[static_cast<size_t>(ty) * texture.width + tx];
        }
    }
    return image;
}

}  // namespace rr
