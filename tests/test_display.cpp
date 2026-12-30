// The game in windows of other sizes than 640x480: where its pictures lie, that clicks hit what they show, that the
// interface keeps to its corners, that both renderers draw the same, and how long a picture takes.
#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "game/layout.h"
#include "gfx/image.h"
#include "options.h"
#include "platform/window.h"
#include "player.h"
#include "re/file.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

using Type = rr::Event::Type;

constexpr std::array<std::array<int, 2>, 5> kSizes{{{640, 480}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}}};

// A game in mission A1 whose frame is width x height, reached through the teleporter.
struct Screen {
    std::map<std::string, std::string> ini = {{"skip_intro", "1"}};
    rr::Renderer& renderer;
    rr::Game game;
    rr::test::Player player{game};
    int width, height;
    rr::Layout layout;

    Screen(const rr::PakSet& paks, rr::Renderer& renderer, int width, int height)
        : renderer(renderer),
          game(paks, renderer, rr::test::temp_folder("rr-display")),
          width(width),
          height(height),
          layout(rr::layout_of(width, height, true)) {
        game.show_in(width, height, true, true);
        game.add_internal_menu(rr::test::store_in(ini), true);
        player.press(re::kVkF10);
        player.press(re::kVkPrior);
        player.press(re::kVkDown, 2);
        player.press(re::kVkReturn);
        for (int i = 0; i < 2000 && game.mission() && game.mission()->flying(); ++i) game.frame();
    }
    rr::Mission& mission() { return *game.mission(); }
    // The pixel of the frame in the middle of the pixel (x, y) of the picture that `fit` places.
    static std::array<int, 2> pixel(const re::Fit& fit, int x, int y) {
        return {static_cast<int>(fit.x + (static_cast<float>(x) + 0.5f) * fit.scale),
                static_cast<int>(fit.y + (static_cast<float>(y) + 0.5f) * fit.scale)};
    }
    void send(Type type, const re::Fit& fit, int x, int y) {
        const std::array<int, 2> at = pixel(fit, x, y);
        game.input({type, at[0], at[1], 0});
    }
    void click(const re::Fit& fit, int x, int y, Type type = Type::kClick) {
        send(type, fit, x, y);
        send(type == Type::kClick ? Type::kRelease : Type::kRightRelease, fit, x, y);
    }
    rr::Image picture() {
        rr::Image out;
        if (renderer.begin_frame(width, height, 0)) {
            game.draw();
            renderer.end_frame(&out);
        }
        return out;
    }
    // A tick of the game and its picture, without reading it back.
    double milliseconds_a_picture() {
        constexpr int kPictures = 100;
        picture();  // the size is set up, and the card has done it
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < kPictures; ++i) {
            game.frame();
            if (!renderer.begin_frame(width, height, 0)) break;
            game.draw();
            renderer.end_frame(nullptr);
        }
        picture();  // waits for what the card still has to do
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / kPictures;
    }
};

size_t differing(const rr::Image& a, const rr::Image& b) {
    if (a.width != b.width || a.height != b.height) return a.pixels.size() + 1;
    size_t n = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) n += a.pixels[i] != b.pixels[i];
    return n;
}

// The pixels of `wide` from (x, y) on that are not those of `original` from (ox, oy) on.
size_t apart_in_piece(const rr::Image& wide, int x, int y, const rr::Image& original, int ox, int oy, int w, int h) {
    size_t n = 0;
    for (int row = 0; row < h; ++row)
        for (int column = 0; column < w; ++column)
            n += wide.pixels.at(static_cast<size_t>(y + row) * wide.width + x + column) !=
                 original.pixels.at(static_cast<size_t>(oy + row) * original.width + ox + column);
    return n;
}

bool inside(const re::Fit& page, int x, int y) {
    const float column = (static_cast<float>(x) + 0.5f - page.x) / page.scale;
    const float row = (static_cast<float>(y) + 0.5f - page.y) / page.scale;
    return column >= 0 && row >= 0 && column < 640 && row < 480;
}

// The pixels beside the 640x480 picture at `page`, those of them that are not black, and the ones inside.
struct Borders {
    size_t all = 0, lit = 0, inside = 0;
};
Borders borders_of(const rr::Image& image, const re::Fit& page) {
    Borders out;
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x) {
            if (inside(page, x, y)) {
                ++out.inside;
                continue;
            }
            ++out.all;
            out.lit += (image.pixels[static_cast<size_t>(y) * image.width + x] & 0xFFFFFF) != 0;
        }
    return out;
}

// The pixels inside the 640x480 picture at `page` that differ, or those beside it.
size_t differing_where(bool within, const rr::Image& a, const rr::Image& b, const re::Fit& page) {
    size_t n = 0;
    for (int y = 0; y < a.height; ++y)
        for (int x = 0; x < a.width; ++x) {
            const size_t i = static_cast<size_t>(y) * a.width + x;
            n += inside(page, x, y) == within && a.pixels[i] != b.pixels.at(i);
        }
    return n;
}

// An own robot that shows in the middle of the picture, the same in both games.
size_t own_robot(Screen& wide, Screen& original) {
    size_t found = 0;
    for (Screen* screen : {&wide, &original}) {
        rr::World& world = *screen->mission().world();
        const std::vector<size_t> placed = rr::test::gather(world, 0, 0, world.base(0).at, 1);
        check(!placed.empty(), "a robot beside the base");
        found = placed.empty() ? 0 : placed.front();
        rr::Camera camera = screen->mission().camera();
        camera.x = world.robots()[found].x, camera.y = world.robots()[found].y;
        screen->mission().look(camera);
        screen->player.frames(30);
    }
    return found;
}

void check_borders(const rr::PakSet& paks, rr::Window& window, const std::string& shots, int width, int height) {
    const auto soft = rr::make_soft_renderer(nullptr), card = rr::test::other_renderer(&window);
    check(card != nullptr, "Direct3D 9");
    if (!card) return;
    Screen game(paks, *soft, width, height), hardware(paks, *card, width, height);
    check(game.game.mission() && game.mission().world(), "in the mission");
    if (!game.game.mission() || !game.mission().world()) return;
    const rr::Layout layout = game.layout;
    const std::string size = std::to_string(width) + "x" + std::to_string(height);
    const auto in_both = [&](bool blur) {
        for (Screen* screen : {&game, &hardware}) screen->game.show_in(width, height, true, blur);
    };
    const auto pictures = [&](const std::string& what, const re::Fit& page) {
        const std::string name = size + " " + what;
        in_both(false);
        const rr::Image black = game.picture();
        in_both(true);
        const rr::Image blur = game.picture(), other = hardware.picture();
        const Borders of_black = borders_of(black, page), of_blur = borders_of(blur, page);
        check(of_black.lit == 0, name + ": black beside the picture");
        // What is black in the picture stays black beside it, and these pictures are largely black.
        check(of_blur.lit * 2 >= of_blur.all,
              name + ": blurred, " + std::to_string(of_blur.lit) + " of " + std::to_string(of_blur.all));
        check(of_blur.all == static_cast<size_t>(width) * height - of_blur.inside, name + ": all beside it");
        check(differing_where(true, black, blur, page) == 0, name + ": the same picture in the middle");
        check(differing_where(false, blur, other, page) <= rr::test::renderer_slack(blur.pixels.size()),
              name + ": both renderers blur alike");
        rr::write_png(shots + "/" + rr::test::path_of_argument("borders-" + size + "-" + what) + ".png", blur);
    };
    in_both(false);
    const rr::Image mission = game.picture();
    in_both(true);
    check(differing(mission, game.picture()) == 0, size + ": the mission is the same with both");

    for (Screen* screen : {&game, &hardware}) screen->player.press(re::kVkSpace), screen->player.frames(2);
    check(game.mission().building(), size + ": the build screen");
    pictures("build", game.mission().shop_place(layout.view));
    for (Screen* screen : {&game, &hardware}) {
        screen->player.press(re::kVkSpace);
        screen->game.input({Type::kMove, -1, -1, 0});
        screen->player.press(re::kVkEscape);
    }
    check(game.game.in_room(), size + ": the room");
    pictures("room", layout.page);
    if (width == 640) return;
    const double blurred = game.milliseconds_a_picture(), blurred_card = hardware.milliseconds_a_picture();
    in_both(false);
    std::printf("time %s room: software %.2f ms blurred, %.2f black, second renderer %.2f and %.2f\n", size.c_str(),
                blurred, game.milliseconds_a_picture(), blurred_card, hardware.milliseconds_a_picture());
}

}  // namespace

RE_TEST(display_layout_keeps_the_pages_and_widens_the_mission) {
    struct Case {
        int w, h, canvas_w, canvas_h;
        float scale, page_x, view_x;
    };
    for (const Case& c : {Case{640, 480, 640, 480, 1, 0, 0}, Case{1280, 720, 853, 480, 1.5f, 160, 0},
                          Case{1920, 1080, 960, 540, 2, 320, 0}, Case{2560, 1440, 853, 480, 3, 320, 0},
                          Case{3440, 1440, 1146, 480, 3, 760, 1}, Case{1280, 1024, 640, 512, 2, 0, 0},
                          Case{320, 240, 640, 480, 0.5f, 0, 0}}) {
        const std::string name = std::to_string(c.w) + "x" + std::to_string(c.h);
        const rr::Layout wide = rr::layout_of(c.w, c.h, true), original = rr::layout_of(c.w, c.h, false);
        check(wide.width == c.canvas_w && wide.height == c.canvas_h && wide.view.scale == c.scale &&
                  wide.view.x == c.view_x && wide.page.x == c.page_x && wide.page.scale == c.scale,
              name + ": " + std::to_string(wide.width) + "x" + std::to_string(wide.height));
        check(original.width == 640 && original.height == 480 && original.view.x == original.page.x, name + " 4:3");
        check(static_cast<float>(wide.width) * c.scale <= static_cast<float>(c.w) &&
                  static_cast<float>(wide.height) * c.scale <= static_cast<float>(c.h),
              name + ": nothing outside the frame");
    }
}

RE_TEST(display_settings_and_switches) {
    check(
        rr::size_named("1920x1080") == std::array<int, 2>{1920, 1080} && rr::size_named("auto") == std::array<int, 2>{},
        "sizes");
    for (const char* bad : {"", "1920", "1920x", "x1080", "100x100", "1920x1080p", "99999x1080"})
        check(!rr::size_named(bad), std::string("no size: ") + bad);
    rr::Options options;
    check(rr::parse_options({"-mode", "borderless", "-res", "1280x720", "-borders", "black"}, options).empty() &&
              options.borderless == true && options.size == std::array<int, 2>{1280, 720} && options.blur == false,
          "-mode, -res and -borders");
    for (const char* word : {"windowed", "window"}) {  // the second: what older versions were told
        rr::Options mode;
        check(rr::parse_options({"-mode", word}, mode).empty() && mode.borderless == false, word);
    }
    rr::Options odd;
    check(!rr::parse_options({"-mode", "exclusive"}, odd).empty() && !rr::parse_options({"-res", "big"}, odd).empty() &&
              !rr::parse_options({"-borders", "white"}, odd).empty(),
          "other values are refused");
    const std::string ini = rr::test::temp_folder("rr-display") + "/display.ini";
    rr::test::remove_file(ini);
    const rr::Display plain = rr::display_setting(ini);
    check(!plain.borderless && plain.size == std::array<int, 2>{} && plain.wide, "a window, its size by itself, wide");
    re::IniFile file = rr::load_ini(ini);
    file.set("", "window", "borderless");
    file.set("", "width", "1600");
    file.set("", "height", "900");
    file.set("", "wide_view", "0");
    file.save(re::native_path(ini));
    check(plain.blur && rr::display_setting(ini).blur, "blurred borders without a line for them");
    file.set("", "borders", "black");
    file.save(re::native_path(ini));
    const rr::Display set = rr::display_setting(ini);
    check(set.borderless && set.size == std::array<int, 2>{1600, 900} && !set.wide && !set.blur, "as the file says");
}

#ifdef _WIN32  // the keys of the window of Windows; on macOS anvil's window switches by itself
RE_TEST(display_alt_enter_switches_and_stays_out_of_the_game) {
    check(rr::background_mode(), "unattended");
    rr::Window window{"test", 640, 480};
    window.pump();
    window.take_events();
    const LPARAM alt = 1 << 29, held = 1 << 30;
    SendMessageW(window.handle(), WM_SYSKEYDOWN, VK_RETURN, alt);
    SendMessageW(window.handle(), WM_SYSCHAR, VK_RETURN, alt);
    SendMessageW(window.handle(), WM_SYSKEYDOWN, VK_RETURN, alt | held);
    check(window.mode() == re::WindowMode::Borderless && window.take_mode_changed() && !window.take_mode_changed(),
          "once over the screen");
    check(window.take_events().empty(), "the game gets no Enter");
    SendMessageW(window.handle(), WM_SYSKEYDOWN, VK_RETURN, alt);
    check(window.mode() == re::WindowMode::Windowed && window.take_mode_changed(), "and back");
    window.set_client_size(1280, 720);
    int width = 0, height = 0;
    window.size(width, height);
    check(width == 1280 && height == 720, "another size: " + std::to_string(width) + "x" + std::to_string(height));
    check(rr::Window::fitting_scale(640, 480) >= 1 && rr::Window::fitting_scale(100000, 100000) == 1, "start size");
}
#endif

RE_TEST_DATA(display_borders_are_blurred_or_black) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::Window window{"test", 800, 600};
    const std::string shots = rr::test::exe_folder() + "/display-shots";
    rr::test::make_folder(shots);
    // 1280x1024 has its borders above and below, 640x480 none.
    for (const auto& [width, height] :
         std::array<std::array<int, 2>, 4>{{{1920, 1080}, {3440, 1440}, {1280, 1024}, {640, 480}}})
        check_borders(paks, window, shots, width, height);
}

// With a side chosen before, the game starts with the doors that open on the main menu.
RE_TEST_DATA(display_doors_move_alike_with_both_borders) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto renderer = rr::make_soft_renderer(nullptr);
    rr::Game game(paks, *renderer, rr::test::temp_folder("rr-display"), {}, 1);
    constexpr int kWidth = 1920, kHeight = 1080;
    const re::Fit page = rr::layout_of(kWidth, kHeight, true).page;
    const auto picture = [&](bool blur) {
        rr::Image out;
        game.show_in(kWidth, kHeight, true, blur);
        if (renderer->begin_frame(kWidth, kHeight, 0)) {
            game.draw();
            renderer->end_frame(&out);
        }
        return out;
    };
    int moving = 0;
    for (int frame = 0; frame < 20; frame += 4) {
        const std::string name = "frame " + std::to_string(frame);
        const rr::Image black = picture(false), blur = picture(true);
        check(borders_of(black, page).lit == 0 && borders_of(blur, page).lit > 0, name + ": the borders");
        check(differing_where(true, black, blur, page) == 0, name + ": the same picture in the middle");
        rr::write_png(rr::test::exe_folder() + "/display-doors-" + std::to_string(frame) + ".png", blur);
        moving += game.doors();
        for (int i = 0; i < 4; ++i) game.frame();
    }
    check(moving > 1 && !game.doors(), "the doors were seen moving and are open");
}

RE_TEST_DATA(display_mission_in_other_sizes) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::Window window{"test", 800, 600};
    const std::string shots = rr::test::exe_folder() + "/display-shots";
    rr::test::make_folder(shots);
    // The first device on a hidden window presents slowly as long as it lives: it is not one of those measured.
    if (const auto first = rr::test::other_renderer(&window); first && first->begin_frame(640, 480, 0))
        first->end_frame(nullptr);
    for (const auto& [width, height] : kSizes) {
        const std::string name = std::to_string(width) + "x" + std::to_string(height);
        const rr::Layout layout = rr::layout_of(width, height, true);
        const float scale = layout.view.scale;
        const auto soft = rr::make_soft_renderer(nullptr), of_original = rr::make_soft_renderer(nullptr);
        const auto card = rr::test::other_renderer(&window);
        check(card != nullptr, "Direct3D 9");
        if (!card) return;
        Screen wide(paks, *soft, width, height), hardware(paks, *card, width, height);
        // The original's picture at the same factor, to compare the interface with.
        Screen original(paks, *of_original, static_cast<int>(640 * scale), static_cast<int>(480 * scale));
        const int dx = layout.width - 640, dy = layout.height - 480;
        check(wide.game.mission() && wide.mission().world() && !wide.mission().flying(), name + ": in the mission");
        if (!wide.game.mission() || !wide.mission().world()) return;

        const rr::Image soft_picture = wide.picture();
        const size_t apart = differing(soft_picture, hardware.picture());
        check(apart <= rr::test::renderer_slack(soft_picture.pixels.size()),
              name + ": " + std::to_string(apart) + " pixels differ between the renderers");
        rr::write_png(shots + "/" + rr::test::path_of_argument(name) + ".png", soft_picture);

        // The pointer at the right and lower edge of the screen scrolls, wherever the picture ends.
        const rr::Camera before = wide.mission().camera();
        wide.game.input({Type::kMove, width - 1, height - 1, 0});
        wide.player.frames(10);
        const rr::Camera after = wide.mission().camera();
        check(before.x != after.x && before.y != after.y, name + ": the edges scroll");
        wide.game.input({Type::kMove, width / 2, height / 2, 0});
        wide.mission().look(before);
        hardware.player.frames(10);  // the two keep step with the world
        original.player.frames(10);

        // The interface stands in its corners with the pixels of the original: the energy bar of the last base.
        const rr::Image reference = original.picture();
        const rr::Image now = wide.picture();
        if (scale == static_cast<float>(static_cast<int>(scale))) {
            const int s = static_cast<int>(scale), x0 = static_cast<int>(layout.view.x);
            check(apart_in_piece(now, x0 + (404 + dx) * s, static_cast<int>(layout.view.y) + (442 + dy) * s, reference,
                                 404 * s, 442 * s, 210 * s, 5 * s) == 0,
                  name + ": the energy bar in the lower right corner");
        }

        // Without the wide view a mission is the picture of the original, in the middle. Drawn at an offset a few
        // pixels round the other way, as between the renderers.
        wide.game.show_in(width, height, false, true);
        wide.send(Type::kMove, layout.page, 320, 240);
        original.send(Type::kMove, original.layout.view, 320, 240);
        const rr::Image narrow = wide.picture();
        const size_t off = apart_in_piece(narrow, static_cast<int>(layout.page.x), static_cast<int>(layout.page.y),
                                          original.picture(), 0, 0, reference.width, reference.height);
        check(off <= rr::test::renderer_slack(static_cast<size_t>(reference.width) * reference.height),
              name + ": 4:3, " + std::to_string(off) + " pixels differ from the original's picture");
        rr::write_png(shots + "/" + rr::test::path_of_argument(name) + "-4x3.png", narrow);
        wide.game.show_in(width, height, true, true);

        // A click on a robot selects it, a click on the ground beside sends it: as in the original's picture, at the
        // same place from the middle.
        const size_t robot = own_robot(wide, original);
        const std::optional<rr::Box> box = original.mission().box_of(original.mission().world()->robots()[robot]);
        const std::optional<rr::Box> wide_box = wide.mission().box_of(wide.mission().world()->robots()[robot]);
        check(box && wide_box, name + ": the robot is in the picture");
        if (!box || !wide_box) return;
        wide.click(layout.view, (wide_box->x1 + wide_box->x2) / 2, (wide_box->y1 + wide_box->y2) / 2);
        original.click(original.layout.view, (box->x1 + box->x2) / 2, (box->y1 + box->y2) / 2);
        check(wide.mission().selected().count(robot) == 1, name + ": the click selects what it shows");
        check(original.mission().selected().count(robot) == 1, name + ": as in the original picture");
        wide.click(layout.view, 420 + dx / 2, 300 + dy / 2);
        original.click(original.layout.view, 420, 300);
        wide.player.frames(200);
        original.player.frames(200);
        const rr::Robot& sent = wide.mission().world()->robots()[robot];
        const rr::Robot& expected = original.mission().world()->robots()[robot];
        check(sent.x == expected.x && sent.y == expected.y && (sent.x != 0 || sent.y != 0),
              name + ": sent to the same place");

        // The map display at the top right: a click with the right button moves the camera to what it shows.
        wide.click(layout.view, 590 + dx, 60, Type::kRightClick);
        original.click(original.layout.view, 590, 60, Type::kRightClick);
        check(wide.mission().camera().x == original.mission().camera().x &&
                  wide.mission().camera().y == original.mission().camera().y,
              name + ": the map display");

        // The build screen stands in the middle: its slots answer where they show.
        for (Screen* screen : {&wide, &original}) screen->player.press(re::kVkSpace), screen->player.frames(2);
        check(wide.mission().building(), name + ": the build screen");
        for (const auto& [x, y] : {std::pair{83, 153}, {491, 151}, {96, 245}, {481, 247}}) {
            wide.click(layout.view, x + dx / 2, y + dy / 2);
            original.click(original.layout.view, x, y);
            check(wide.mission().chosen() == original.mission().chosen(), name + ": the parts");
        }
        wide.send(Type::kMove, layout.view, 323 + dx / 2, 119 + dy / 2);
        rr::write_png(shots + "/" + rr::test::path_of_argument(name) + "-build.png", wide.picture());
        for (Screen* screen : {&wide, &original}) screen->player.press(re::kVkSpace);
        check(!wide.mission().building(), name + ": closed");

        // Menus keep their proportions: the room over the mission is the original's picture in the middle.
        for (Screen* screen : {&wide, &original}) {
            screen->game.input({Type::kMove, -1, -1, 0});
            screen->player.press(re::kVkEscape);
        }
        check(wide.game.in_room(), name + ": the room");
        for (Screen* screen : {&wide, &original}) screen->player.frames(30);
        const rr::Image room = wide.picture(), room_of_original = original.picture();
        check(apart_in_piece(room, static_cast<int>(layout.page.x), static_cast<int>(layout.page.y), room_of_original,
                             0, 0, room_of_original.width, room_of_original.height) == 0,
              name + ": the menu in the middle");
        rr::write_png(shots + "/" + rr::test::path_of_argument(name) + "-room.png", room);
        for (Screen* screen : {&wide, &hardware}) screen->game.input({Type::kKey, 0, 0, 'D'});  // nothing in the room

        const double soft_ms = wide.milliseconds_a_picture(), card_ms = hardware.milliseconds_a_picture();
        // The room is measured above, the mission after the way back into it.
        std::printf("time %s room: software %.1f ms, second renderer %.1f ms\n", name.c_str(), soft_ms, card_ms);
        for (Screen* screen : {&wide, &hardware}) {
            screen->player.press(re::kVkF10);
            screen->player.press(re::kVkPrior);
            screen->player.press(re::kVkDown, 2);
            screen->player.press(re::kVkReturn);
            for (int i = 0; i < 2000 && screen->game.mission() && screen->mission().flying(); ++i) screen->game.frame();
        }
        std::printf("time %s mission: software %.1f ms, second renderer %.1f ms\n", name.c_str(),
                    wide.milliseconds_a_picture(), hardware.milliseconds_a_picture());
    }
}
