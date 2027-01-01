#ifdef _WIN32
#include <windows.h>
#else
#include <SDL.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "game/preview.h"
#include "gfx/half_texture.h"
#include "gfx/image.h"
#include "gfx/renderer.h"
#include "options.h"
#include "platform/window.h"
#include "re/launcher/canvas.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

rr::Image checker(int width, int height) {
    rr::Image image{width, height, std::vector<uint32_t>(static_cast<size_t>(width) * height)};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            image.pixels[static_cast<size_t>(y) * width + x] =
                0xFF000000u | (x * 37 & 255) << 16 | (y * 59 & 255) << 8 | ((x + y) & 1 ? 200u : 20u);
    return image;
}

constexpr int kRowsWide = 1100, kRowsHigh = 70;

// Rows of all kinds, also beyond the sides of the frame: widths from one pixel to more than the frame and those whose
// light takes the slow way (512, 1024), one light and two, with and without pairs, near and far.
std::vector<rr::Row> rows_of_all_kinds() {
    std::mt19937 random(6729);
    const auto below = [&](int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); };
    const auto end = [&](uint32_t light) {
        const auto place = [&] { return static_cast<float>(below(1 << 22) - (1 << 21)) / (1 << 20); };
        const float u = place(), v = place();
        return rr::Row::End{u, v, 10 + static_cast<float>(below(4000)) / 8, light};
    };
    std::vector<rr::Row> rows;
    for (int i = 0; i < 3000; ++i) {
        const std::array<int, 6> widths{1, 2, 1 + below(40), 512, 1024, 1 + below(1300)};
        const int from = below(kRowsWide + 100) - 50, wide = widths[static_cast<size_t>(i) % widths.size()];
        const uint32_t light = random() & 0xFFFFFF, other = i % 3 == 0 ? light : random() & 0xFFFFFF;
        rows.push_back({below(kRowsHigh + 4) - 2, from, from + wide, end(i % 7 == 0 ? 0xFFFFFF : light),
                        end(i % 7 == 0 ? 0xFFFFFF : other), i % 2 == 0 ? 0 : 1.0f / 64});
    }
    return rows;
}

// The rows as rows, or as the two triangles each of them stands for.
rr::Image picture_of(rr::Renderer& renderer, int texture, const std::vector<rr::Row>& rows, bool as_triangles,
                     bool filtering) {
    rr::Image out;
    if (!renderer.begin_frame(kRowsWide, kRowsHigh, 0x203040)) return out;
    renderer.set_filtering(filtering);
    std::vector<rr::Vertex> corners;
    for (const rr::Row& row : rows) {
        const auto corner = [&](int x, int y, const rr::Row::End& end) {
            return rr::Vertex{
                static_cast<float>(x), static_cast<float>(y), end.u, end.v, end.depth, end.light, row.pair};
        };
        const rr::Vertex a = corner(row.from, row.y, row.first), b = corner(row.to, row.y, row.last),
                         c = corner(row.to, row.y + 1, row.last), d = corner(row.from, row.y + 1, row.first);
        corners.insert(corners.end(), {a, b, c, a, c, d});
    }
    if (as_triangles)
        renderer.draw(texture, corners.data(), static_cast<int>(corners.size()));
    else
        renderer.draw_rows(texture, rows.data(), static_cast<int>(rows.size()));
    renderer.end_frame(&out);
    return out;
}

// allowed: how many pixels of a picture may differ.
void check_rows(rr::Renderer& renderer, size_t allowed) {
    const std::vector<rr::Row> rows = rows_of_all_kinds();
    for (const auto& [width, height] : {std::pair{64, 32}, {24, 10}}) {  // the second: no powers of two
        const int texture = renderer.add_texture(checker(width, height));
        for (const bool filtering : {false, true}) {
            const rr::Image quick = picture_of(renderer, texture, rows, false, filtering);
            const rr::Image slow = picture_of(renderer, texture, rows, true, filtering);
            size_t differ = quick.pixels.empty() || quick.pixels.size() != slow.pixels.size();
            for (size_t i = 0; i < std::min(quick.pixels.size(), slow.pixels.size()); ++i)
                differ += quick.pixels[i] != slow.pixels[i];
            check(differ <= allowed, std::string(renderer.name()) + ": rows as their triangles, texture " +
                                         std::to_string(width) + (filtering ? " filtered" : "") + ", " +
                                         std::to_string(differ) + " pixels differ");
        }
    }
}

// Quads at whole scales, one reaching outside the frame, and triangles with slanted edges mapped 1:1.
rr::Image scene(rr::Renderer& renderer, int texture, int width, int height) {
    rr::Image out;
    if (!renderer.begin_frame(width, height, 0x203040)) return out;
    renderer.draw_quad(texture, 1, 2, 16, 8);
    renderer.draw_quad(texture, 20, 3, 48, 24);
    renderer.draw_quad(texture, -5, 40, 64, 32);
    const auto at = [](float x, float y) { return rr::Vertex{x, y, x / 16, y / 8}; };
    const rr::Vertex triangles[] = {at(70, 2),  at(97, 17), at(66, 41), at(97, 17), at(99, 60),
                                    at(66, 41), at(30, 75), at(75, 60), at(62, 90)};
    renderer.draw(texture, triangles, 9);
    // In depth: a floor running away from the eye, a wall standing in it that it hides in part, and one triangle
    // that covers both because the depth was cleared.
    const rr::Vertex floor[] = {{3, 20, 0, 0, 900}, {93, 22, 6, 0, 900}, {98, 78, 6, 8, 100},
                                {3, 20, 0, 0, 900}, {98, 78, 6, 8, 100}, {1, 74, 0, 8, 100}};
    const rr::Vertex wall[] = {{20, 10, 0, 0, 300}, {81, 12, 3, 0, 300}, {52, 77, 1, 4, 300}};
    const rr::Vertex marker[] = {{40, 30, 0, 0, 2000}, {63, 33, 1, 0, 2500}, {47, 58, 0, 1, 1500}};
    renderer.draw(texture, floor, 6);
    renderer.draw(texture, wall, 3);
    renderer.clear_depth();
    renderer.draw(texture, marker, 3);
    // Lights that blend across a triangle in depth, and one that is the same over all of it.
    const rr::Vertex lit[] = {{2, 45, 0, 0, 500, 0xBDBDBD}, {96, 41, 9, 0, 200, 0x0E1C3F}, {50, 79, 4, 5, 90, 0xFF8001},
                              {60, 1, 0, 0, 0, 0x407F33},   {99, 3, 2, 0, 0, 0x407F33},    {80, 30, 1, 2, 0, 0x407F33}};
    renderer.draw(texture, lit, 6);
    // Glow: two triangles that share a side, one call in Direct3D 9, then one over both, which has to see them.
    const rr::Vertex glow[] = {{10, 10, 0, 0}, {60, 12, 3, 0}, {12, 60, 0, 3}, {60, 12, 3, 0}, {62, 64, 3, 3},
                               {12, 60, 0, 3}, {20, 20, 1, 0}, {70, 30, 3, 1}, {30, 70, 1, 3}};
    renderer.draw_glow(texture, glow, 9, false);
    // The liquids: the same with the light of the corners.
    renderer.draw_glow(texture, lit, 6, true);
    renderer.end_frame(&out);
    return out;
}

// What the display options add: blended texels, a texture taken off what is there, and a gamma.
rr::Image smooth_scene(rr::Renderer& renderer, int texture, int width, int height) {
    rr::Image out;
    renderer.set_gamma(1.5f);
    if (renderer.begin_frame(width, height, 0x203040)) {
        renderer.set_filtering(true);
        const rr::Vertex floor[] = {{0, 0, 0, 0, 900}, {99.5f, 0, 2, 0, 900},  {99.5f, 79, 2, 2, 900},
                                    {0, 0, 0, 0, 900}, {99.5f, 79, 2, 2, 900}, {0, 79, 0, 2, 900}};
        renderer.draw(texture, floor, 6);
        renderer.set_blend(rr::Blend::kDarken);
        const rr::Vertex shade[] = {{10, 10, 0, 0, 1000}, {80, 14, 1, 0, 1000}, {30, 70, 0, 1, 1000}};
        renderer.draw(texture, shade, 3);
        renderer.set_blend(rr::Blend::kCover);
        renderer.set_filtering(false);
        renderer.end_frame(&out);
    }
    renderer.set_gamma(1);
    return out;
}

}  // namespace

RE_TEST(gfx_renderers_match) {
    rr::Window window("test", 100, 80);
    const auto soft = rr::make_soft_renderer(&window);
    const auto card = rr::make_card_renderer(&window);
    check(card || !rr::test::card_expected(), rr::kCardLabel);
    if (!card) return;
    const rr::Image picture = checker(16, 8);
    const int a = soft->add_texture(picture), b = card->add_texture(picture);
    // The second size makes Direct3D reset its device and OpenGL take a new frame.
    for (const int height : {80, 96}) {
        const rr::Image left = scene(*soft, a, 100, height), right = scene(*card, b, 100, height);
        check(left.height == height && right.width == 100 && right.height == height, "both read the frame back");
        size_t differ = 0;
        int most = 0;  // the largest step in one colour
        std::string first;
        for (size_t i = 0; i < left.pixels.size() && i < right.pixels.size(); ++i) {
            const uint32_t l = left.pixels[i], r = right.pixels[i];
            if (l == r) continue;
            for (const int shift : {0, 8, 16})
                most =
                    std::max(most, std::abs(static_cast<int>(l >> shift & 255) - static_cast<int>(r >> shift & 255)));
            char text[64];
            std::snprintf(text, sizeof(text), " %d,%d %06X/%06X", static_cast<int>(i % 100), static_cast<int>(i / 100),
                          l & 0xFFFFFF, r & 0xFFFFFF);
            if (++differ <= 12) first += text;
        }
        // WARP takes the neighbouring texel in 88 pixels on the border between two; a graphics card has to match
        // exactly.
        const size_t allowed = rr::test::drawn_by_software_driver() ? left.pixels.size() / 50 : 0;
        check(differ <= allowed, "same picture, " + std::to_string(differ) + " pixels differ by up to " +
                                     std::to_string(most) + ":" + first);
    }
    // A graphics card blends with 8 bits of its own, so the steps may differ a little.
    const rr::Image left = smooth_scene(*soft, a, 100, 96), right = smooth_scene(*card, b, 100, 96);
    check(left.pixels.size() == 9600 && right.pixels.size() == 9600, "both read the smooth frame back");
    size_t apart = 0;
    int most = 0;
    for (size_t i = 0; i < left.pixels.size() && i < right.pixels.size(); ++i) {
        int step = 0;
        for (const int shift : {0, 8, 16})
            step = std::max(step, std::abs(static_cast<int>(left.pixels[i] >> shift & 255) -
                                           static_cast<int>(right.pixels[i] >> shift & 255)));
        most = std::max(most, step);
        apart += step > 6;
    }
    check(apart <= left.pixels.size() / 50,
          "same smooth picture, " + std::to_string(apart) + " pixels apart, by up to " + std::to_string(most));
}

RE_TEST(gfx_rows_are_their_triangles) {
    check_rows(*rr::make_soft_renderer(nullptr), 0);
    rr::Window window("test", 100, 80);
    const auto card = rr::make_card_renderer(&window);
    check(card || !rr::test::card_expected(), rr::kCardLabel);
    // Direct3D 9 draws both alike. OpenGL counts rows in whole numbers and lets the card blend between the corners of
    // triangles: 25 of 77000 pixels were one step apart on an Apple M5 Max.
    if (card) check_rows(*card, rr::kCard == rr::Backend::kOpenGl ? size_t{kRowsWide} * kRowsHigh / 1000 : 0);
}

// The software renderer draws only when the frame is needed: what was drawn before a change keeps the old one.
RE_TEST(gfx_changes_within_a_frame) {
    const auto soft = rr::make_soft_renderer(nullptr);
    const int texture = soft->add_texture({1, 1, {0xFF7F7F7F}});
    rr::Image out;
    soft->begin_frame(3, 1, 0);
    soft->draw_quad(texture, 0, 0, 1, 1);
    soft->update_texture(texture, {1, 1, {0xFF3F3F3F}});
    soft->draw_quad(texture, 1, 0, 1, 1);
    soft->set_gamma(2);
    soft->draw_quad(texture, 2, 0, 1, 1);
    soft->end_frame(&out);
    check(out.pixels[0] == 0xFF7F7F7F && out.pixels[1] == 0xFF3F3F3F && out.pixels[2] == 0xFF7F7F7F,
          "each with the texture and the gamma of its moment");
}

RE_TEST(gfx_display_options) {
    const auto soft = rr::make_soft_renderer(nullptr);
    const int two = soft->add_texture({2, 1, {0xFF000000, 0xFFFFFFFF}});
    const int grey = soft->add_texture({1, 1, {0xFF7F7F7F}}), white = soft->add_texture({1, 1, {0xFFFFFFFF}});
    rr::Image out;
    const auto wide = [&](bool filter) {
        soft->begin_frame(16, 1, 0);
        soft->set_filtering(filter);
        const rr::Vertex all[] = {{0, 0, 0, 0}, {16, 0, 1, 0}, {16, 1, 1, 1},
                                  {0, 0, 0, 0}, {16, 1, 1, 1}, {0, 1, 0, 1}};
        soft->draw(two, all, 6);
        soft->end_frame(&out);
        return std::set<uint32_t>(out.pixels.begin(), out.pixels.end()).size();
    };
    check(wide(false) == 2, "the nearest texel");
    check(wide(true) > 4, "steps between the two");
    check(wide(false) == 2, "and off again");

    soft->begin_frame(1, 1, 0);
    const auto cover = [&](int texture) {
        const rr::Vertex all[] = {{0, 0, 0, 0, 100}, {4, 0, 0, 0, 100}, {0, 4, 0, 0, 100}};
        soft->draw(texture, all, 3);
    };
    cover(white);
    soft->set_blend(rr::Blend::kDarken);
    cover(grey);
    soft->end_frame(&out);
    check(out.pixels[0] == 0xFF808080, "grey takes half off");

    // round(255 * (127 / 255) ^ (1 / 2)); black, white and what was added before the change too.
    soft->set_gamma(2);
    soft->begin_frame(1, 1, 0);
    cover(grey);
    soft->end_frame(&out);
    check(out.pixels[0] == 0xFFB4B4B4, "gamma 2");
    soft->set_gamma(1);
    soft->begin_frame(1, 1, 0);
    cover(grey);
    soft->end_frame(&out);
    check(out.pixels[0] == 0xFF7F7F7F, "gamma 1 changes nothing");
}

RE_TEST(gfx_fill_rule) {
    const auto soft = rr::make_soft_renderer(nullptr);
    const int white = soft->add_texture({1, 1, {0xFFFFFFFF}});
    rr::Image out;
    soft->begin_frame(4, 4, 0);
    soft->draw_quad(white, 1, 1, 2, 2);
    soft->end_frame(&out);
    check(std::count(out.pixels.begin(), out.pixels.end(), 0xFFFFFFFFu) == 4 && out.pixels[5] == 0xFFFFFFFF &&
              out.pixels[10] == 0xFFFFFFFF,
          "a 2x2 quad covers exactly its four pixels");
}

// Two triangles share a level edge on a whole row. An odd one was drawn by neither when the rows were rounded in
// float (the dark line in mission 4).
RE_TEST(rows_leave_no_gap_at_a_level_edge) {
    for (const float edge : {239.0f, 240.0f}) {
        std::vector<rr::Row> rows;
        rr::add_rows(rows, {{{10, 200, 0, 0, 100}, {100, edge, 1, 1, 100}, {10, edge, 0, 1, 100}}}, 64, 64, false);
        rr::add_rows(rows, {{{10, edge, 0, 0, 100}, {100, edge, 1, 0, 100}, {100, 280, 1, 1, 100}}}, 64, 64, false);
        bool drawn = false;
        for (const rr::Row& row : rows) drawn = drawn || row.y == static_cast<int>(edge);
        check(drawn, "row " + std::to_string(static_cast<int>(edge)) + " is drawn");
    }
}

RE_TEST(gfx_depth) {
    const auto soft = rr::make_soft_renderer(nullptr);
    const int red = soft->add_texture({1, 1, {0xFFFF0000}}), blue = soft->add_texture({1, 1, {0xFF0000FF}});
    const auto cover = [&](int texture, float depth) {
        const rr::Vertex all[] = {{0, 0, 0, 0, depth}, {8, 0, 0, 0, depth}, {0, 8, 0, 0, depth}};
        soft->draw(texture, all, 3);
    };
    rr::Image out;
    soft->begin_frame(2, 2, 0);
    cover(red, 100);
    cover(blue, 200);
    soft->end_frame(&out);
    check(out.pixels[0] == 0xFFFF0000, "the nearer one covers the farther one, whatever the order");
    soft->begin_frame(2, 2, 0);
    cover(red, 100);
    soft->clear_depth();
    cover(blue, 200);
    soft->end_frame(&out);
    check(out.pixels[0] == 0xFF0000FF, "after clear_depth what is drawn covers what is there");
}

RE_TEST(gfx_png_keeps_the_pixels) {
    const std::string path = rr::test::temp_folder("png") + "/picture.png";
    for (const auto& [width, height] : {std::pair{1, 1}, std::pair{3, 2}, std::pair{640, 480}}) {
        rr::Image image{width, height, {}};
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                image.pixels.push_back(0xFF000000u |
                                       static_cast<uint32_t>((x % 256) << 16 | (y % 256) << 8 | (x + y + 7) % 256));
        check(rr::write_png(path, image), "written");
        const std::vector<uint8_t> data = rr::test::read_file(path);
        re::Pixels back;
        check(re::decode_png({data.data(), data.size()}, &back), "reads back");
        check(back.width == width && back.height == height, "same size");
        check(std::equal(image.pixels.begin(), image.pixels.end(), back.argb.begin(), back.argb.end()), "same pixels");
    }
}

RE_TEST(window_background_offscreen) {
    check(rr::background_mode(), "tests run in background mode");
    rr::Window window("test", 320, 200);
    window.pump();
    int width = 0, height = 0;
    window.size(width, height);
    check(width == 320 && height == 200, "client area as requested");
#ifdef _WIN32
    check(MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONULL) == nullptr, "the window is on no screen");
    check(GetForegroundWindow() != window.handle(), "the window is not in the foreground");
#else
    check(!SDL_WasInit(0), "no window at all: SDL has not started");
#endif
}

// snap() takes a whole number instead of floor(), a call in a 32 bit build: it has to give what floor() gives.
RE_TEST(snap_rounds_to_sixteenths_like_floor) {
    size_t wrong = 0;
    const float edges[] = {0, -0.03125f, 0.03125f, -0.0625f, 0.5f, -0.5f, 1e6f, -1e6f, 1e8f, -1e8f, 3e9f, -3e9f};
    for (const float v : edges) wrong += rr::snap(v) != std::floor(v * 16 + 0.5f) / 16;
    for (int i = -40000; i <= 40000; ++i) {
        const float v = static_cast<float>(i) / 64 + (i % 7) * 0.001f;  // on and between the grid
        wrong += rr::snap(v) != std::floor(v * 16 + 0.5f) / 16;
    }
    check(wrong == 0, "snap() agrees with floor() everywhere");
}

// The half textures of the original: the mean of 2 x 2 texels, then the nearest colour of the palette, if there is one.
RE_TEST(gfx_half_texture_takes_the_nearest_colour_of_the_palette) {
    const auto half_of = [](const std::vector<uint32_t>& palette, std::vector<uint32_t> texels) {
        const rr::Image half = rr::halved({2, 2, std::move(texels), palette});
        return half.pixels.size() == 1 && half.palette.empty() ? half.pixels[0] : 0u;
    };
    const std::vector<uint32_t> columns{0xFF000000u, 0xFFFFFFFFu, 0xFF000000u, 0xFFFFFFFFu};
    check(half_of({}, columns) == 0xFF7F7F7Fu, "without a palette the mean itself");
    check(half_of({0xFFFFFFFFu, 0xFF000000u}, columns) == 0xFF000000u, "black is nearer to 127 than white");
    const std::vector<uint32_t> grey(4, 0xFF7F7F7Fu);
    check(half_of({0xFF808080u, 0xFF7E7E7Eu}, grey) == 0xFF808080u &&
              half_of({0xFF7E7E7Eu, 0xFF808080u}, grey) == 0xFF7E7E7Eu,
          "of two equally near colours the first");
    const std::vector<uint32_t> green(4, 0xFF006400u);
    check(half_of({0xFF005A00u, 0xFF006E00u}, green) == 0xFF005A00u, "also when they differ in green alone");
    check(half_of({0xFF000A00u, 0xFF006400u}, green) == 0xFF006400u, "a colour of the palette that is the mean itself");
    check(half_of({0xFFFF007Fu, 0xFF000080u, 0xFF7F7F7Fu}, grey) == 0xFF7F7F7Fu, "blue alone is not enough");
    check(half_of({0xFF007F7Fu, 0xFF7F7F7Fu}, grey) == 0xFF7F7F7Fu, "red counts too");
    check(half_of({0xFF808080u, 0xFFFFFFFFu, 0xFF7F7F7Fu}, grey) == 0xFF7F7F7Fu, "the nearest after a farther one");
    const uint32_t black = 0xFF000000u, blue = 0xFF0000FFu;
    const rr::Image two = rr::halved({4, 2, {black, black, blue, blue, black, black, blue, blue}, {black, blue}});
    check(two.pixels == std::vector<uint32_t>{black, blue}, "two means that differ in blue alone");
    check(half_of({}, {0xFF0000FFu, 0xFF0000FFu, 0xFF00FF00u, 0xFFFF0000u}) == 0xFF3F3F7Fu,
          "each channel its own mean");
}
