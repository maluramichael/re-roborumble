#include "assets/font.h"

#include <algorithm>
#include <stdexcept>

#include "assets/picture.h"

namespace rr {
namespace {

constexpr int kMaxBaseline = 4096;  // the largest picture

}  // namespace

Font::Font(const std::vector<uint8_t>& pcx, const std::vector<uint8_t>& fnt) : picture_(decode_pcx(pcx)) {
    if (fnt.size() != 256 * 6 * 4) throw std::runtime_error(".fnt: not 256 records");
    // Colour 0 of the palette, whatever it looks like, is the background: the pixel in the corner has it.
    make_transparent(picture_, picture_.pixels[0] & 0xFFFFFF);
    glyphs_.resize(256);
    for (size_t c = 0; c < 256; ++c) {
        int v[6];
        for (size_t i = 0; i < 6; ++i) {
            const uint8_t* b = &fnt[(c * 6 + i) * 4];
            v[i] = static_cast<int>(b[0] | b[1] << 8 | b[2] << 16 | static_cast<uint32_t>(b[3]) << 24);
        }
        Glyph& g = glyphs_[c];
        g = {v[0], v[1], v[2], v[3], v[4], v[5]};
        const bool inside = g.left >= 0 && g.top >= 0 && g.right >= g.left && g.bottom >= g.top &&
                            g.right < picture_.width && g.bottom < picture_.height;
        if (!inside) g = {0, 0, -1, 0, g.advance, 0};  // nothing to draw
        if (g.advance < 0 || g.advance > 256) throw std::runtime_error(".fnt: bad advance");
        if (g.baseline < -kMaxBaseline || g.baseline > kMaxBaseline) throw std::runtime_error(".fnt: bad baseline");
    }
}

int Font::width(const std::string& text) const {
    int width = 0;
    for (const char c : text) width += glyphs_[static_cast<uint8_t>(c)].advance;
    return width;
}

Image Font::glyph(char c, int& top, int& advance) const {
    const Glyph& g = glyphs_[static_cast<uint8_t>(c)];
    top = g.top - g.baseline;
    advance = g.advance;
    Image out{std::max(0, g.right - g.left + 1), g.right < g.left ? 0 : g.bottom - g.top + 1, {}};
    for (int row = 0; row < out.height; ++row) {
        const uint32_t* from = &picture_.pixels[static_cast<size_t>(g.top + row) * picture_.width + g.left];
        out.pixels.insert(out.pixels.end(), from, from + out.width);
    }
    return out;
}

void Font::draw(Image& to, int x, int y, const std::string& text, bool shadow, bool stipple, int depth) const {
    if (shadow)
        for (int d = 1; d <= depth; ++d) draw_at(to, x + d, y + d, text, true, stipple);
    draw_at(to, x, y, text, false, stipple);
}

void Font::draw_at(Image& to, int x, int y, const std::string& text, bool black, bool stipple) const {
    for (const char c : text) {
        const Glyph& g = glyphs_[static_cast<uint8_t>(c)];
        // A space has an empty record at 0,0: its one pixel is see-through.
        for (int row = g.top; row <= g.bottom && g.right >= g.left; ++row) {
            const int ty = y + row - g.baseline;
            if (ty < 0 || ty >= to.height) continue;
            for (int column = g.left; column <= g.right; ++column) {
                const int tx = x + column - g.left;
                const uint32_t pixel = picture_.pixels[static_cast<size_t>(row) * picture_.width + column];
                if (tx >= 0 && tx < to.width && pixel >> 24 && (!stipple || (tx + ty) & 1))
                    to.pixels[static_cast<size_t>(ty) * to.width + tx] = black ? 0xFF000000u : pixel;
            }
        }
        x += g.advance;
    }
}

}  // namespace rr
