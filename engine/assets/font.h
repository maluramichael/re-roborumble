// Bitmap fonts: a .pcx with the glyphs and a .fnt with 256 records of six int32 (code page 1252): left, top, right and
// bottom of the glyph in the picture (inclusive), its advance and the picture row of its baseline. Palette colour 0 of
// the picture is see-through.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/image.h"

namespace rr {

class Font {
public:
    // Throws std::runtime_error if the two files do not fit together.
    Font(const std::vector<uint8_t>& pcx, const std::vector<uint8_t>& fnt);
    int width(const std::string& text) const;
    // One letter cut out of the picture, empty if there is nothing to see; top is its first row and counts from the
    // baseline, the pen then moves on by advance.
    Image glyph(char c, int& top, int& advance) const;
    // x is the pen, y the baseline. With shadow the text is first drawn black, `depth` pixels deep down right.
    // stipple draws every other pixel only, the look of an answer that cannot be chosen.
    void draw(Image& to, int x, int y, const std::string& text, bool shadow = true, bool stipple = false,
              int depth = 3) const;

private:
    struct Glyph {
        int left, top, right, bottom, advance, baseline;
    };
    void draw_at(Image& to, int x, int y, const std::string& text, bool black, bool stipple) const;

    Image picture_;
    std::vector<Glyph> glyphs_;
};

}  // namespace rr
