// The performance display (re/perf.h of anvil) in this program: Ctrl+F11, the settings, and that it is never part of a
// picture that is compared or recorded.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "gfx/renderer.h"
#include "options.h"
#include "performance.h"
#include "platform/window.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

namespace {

using re::test::check;
using Type = rr::Event::Type;

bool press(rr::PerformanceDisplay& display, int key, const std::string& ini = {}) {
    return display.takes({Type::kKey, 0, 0, key}, ini);
}
bool release(rr::PerformanceDisplay& display, int key) {
    return display.takes({Type::kKeyUp, 0, 0, key}, {});
}

}  // namespace

RE_TEST(performance_stays_out_of_test_runs) {
    const rr::Options played;
    check(rr::performance_allowed(played, false, false), "while somebody plays");
    check(!rr::performance_allowed(played, true, false), "not unseen: tests, pictures");
    check(rr::performance_allowed(played, true, true), "unless a test asks for it");
    rr::Options shot, recording;
    shot.shot = "a.png";
    recording.record = "a.mp4";
    check(!rr::performance_allowed(shot, false, true), "never in the picture of -shot");
    check(!rr::performance_allowed(recording, false, true), "never in a recording of the autopilot");

    rr::PerformanceDisplay off(false);
    press(off, re::kVkControl);
    check(!press(off, re::kVkF11) && off.level() == re::perf::Level::Off, "not allowed: the key is the game's");
    check(off.next_picture(640, 480) == nullptr, "and there is no picture");
}

RE_TEST(performance_ctrl_f11_goes_through_the_levels) {
    using re::perf::Level;
    const std::string ini = rr::test::temp_folder("rr-performance") + "/roborumble.ini";
    const std::string lines = "performance_corner = bottom_left\n";
    rr::test::write_file(ini, {lines.begin(), lines.end()});
    rr::PerformanceDisplay display(true);
    display.load(ini);
    check(display.level() == Level::Off && display.next_picture(640, 480) == nullptr, "off by default");

    check(!press(display, re::kVkF11, ini) && !release(display, re::kVkF11), "F11 alone is the game's");
    check(!press(display, re::kVkControl, ini), "and so is Ctrl");
    check(press(display, re::kVkF11, ini) && display.level() == Level::Small, "Ctrl+F11: small");
    check(press(display, re::kVkF11, ini) && display.level() == Level::Small, "held down it counts once");
    check(release(display, re::kVkF11), "its release is taken too");
    check(rr::load_ini(ini).get("", "performance_display") == "small", "kept in the ini file");
    const re::perf::Image* picture = display.next_picture(640, 480);
    check(picture && picture->x < 320 && picture->y > 240, "in the corner of the ini file");
    check(press(display, re::kVkF11, ini) && release(display, re::kVkF11) && display.level() == Level::Detailed,
          "then detailed");
    check(press(display, re::kVkF11, ini) && release(display, re::kVkF11) && display.level() == Level::Off, "then off");
    check(rr::load_ini(ini).get("", "performance_display") == "off", "off is kept too");

    display.takes({Type::kBlur, 0, 0, 0}, ini);  // Ctrl let go while another window was in front
    check(!press(display, re::kVkF11, ini) && display.level() == Level::Off, "no Ctrl any more");
}

// What end_frame() reads back is what the pictures of -shot, of the screenshot key and of the comparisons are made of.
RE_TEST(performance_is_drawn_after_the_picture_is_read_back) {
    const uint32_t red = 0xFFFF0000u, blue = 0xFF0000FFu;
    const std::vector<uint32_t> square(4, red);
    const re::perf::Image overlay{square.data(), 2, 2, 10, 20, 3, 1};
    rr::Window window{"test", 64, 48};
    const auto soft = rr::make_soft_renderer(nullptr);
    const auto card = rr::test::other_renderer(window.handle());
    for (rr::Renderer* renderer : {soft.get(), card.get()}) {
        if (!renderer) continue;
        const std::string name = renderer->name();
        rr::Image out;
        renderer->set_overlay(&overlay);
        if (!renderer->begin_frame(64, 48, blue)) continue;
        check(renderer->end_frame(&out), name + ": shown");
        check(std::count(out.pixels.begin(), out.pixels.end(), blue) == 64 * 48,
              name + ": not in the picture read back");
    }
    // The software renderer and OpenGL draw into their frame after that: reading it once more shows the overlay where
    // it belongs, two pixels enlarged three times.
    for (rr::Renderer* renderer : {soft.get(), card.get()}) {
        if (!renderer || std::string(renderer->name()) == "d3d9") continue;
        rr::Image shown;
        renderer->end_frame(&shown);
        check(std::count(shown.pixels.begin(), shown.pixels.end(), red) == 36 && shown.pixels[20 * 64 + 10] == red &&
                  shown.pixels[25 * 64 + 15] == red,
              std::string(renderer->name()) + ": but on the window's picture");
    }
    // The next frame draws as before: the overlay changes no state that stays.
    if (card && card->begin_frame(64, 48, blue)) {
        const int white = card->add_texture({1, 1, {0xFFFFFFFF}});
        card->set_overlay(nullptr);
        card->draw_quad(white, 0, 0, 32, 48);
        rr::Image out;
        card->end_frame(&out);
        check(std::count(out.pixels.begin(), out.pixels.end(), 0xFFFFFFFFu) == 32 * 48,
              std::string(card->name()) + " draws as before");
    }
}

#ifdef _WIN32
// The whole program with real key messages: the key, the row of the menu behind F10, the ini file.
RE_TEST_DATA(app_performance_display_switches) {
    const std::string ini = rr::test::temp_folder("rr-performance") + "/roborumble.ini";
    const std::string data = rr::test::path_of_argument(game_dir);
    const std::string log = "performance display: ";
    for (const char* renderer : {"gdi", "auto"}) {
        const std::string settings = std::string("skip_intro = 1\nrenderer = ") + renderer + "\n";
        rr::test::write_file(ini, {settings.begin(), settings.end()});
        rr::test::remove_file(rr::test::exe_folder() + "/roborumble.log");
        _putenv_s("ROBORUMBLE_PERF_TEST", "1");
        const int code = rr::test::press_to_quit({"-data", data, "-ini", ini}, {{re::kVkF11, log + "small", 1, true},
                                                                                {re::kVkF11, log + "detailed", 1, true},
                                                                                {re::kVkF11, log + "off", 1, true},
                                                                                {re::kVkF11, log + "small", 2, true}});
        _putenv_s("ROBORUMBLE_PERF_TEST", "");
        check(code == 0, "exit code " + std::to_string(code));
        check(rr::load_ini(ini).get("", "performance_display") == "small", "stored");
    }
}

RE_TEST_DATA(app_shot_has_no_performance_display) {
    const std::string folder = rr::test::temp_folder("rr-performance");
    const std::string ini = folder + "/roborumble.ini", data = rr::test::path_of_argument(game_dir);
    const auto shot = [&](const std::string& settings, const std::string& to) {
        rr::test::write_file(ini, {settings.begin(), settings.end()});
        check(rr::test::run_game({"-data", data, "-ini", ini, "-renderer", "gdi", "-shot", folder + to}) == 0, "shot");
        return rr::test::read_file(folder + to);
    };
    const std::vector<uint8_t> plain = shot("skip_intro = 1\n", "/off.png");
    check(!plain.empty() && shot("skip_intro = 1\nperformance_display = detailed\n", "/on.png") == plain,
          "the same picture with the display switched on");
}
#endif
