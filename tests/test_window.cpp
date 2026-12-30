// What the window hands to the game, pinned so that a change of the window code shows. The list is what it reports
// today, odd or not.
#ifdef _WIN32
#include <windows.h>
#else
#include <cstdlib>
#include <fstream>
#endif

#include <string>
#include <vector>

#include "gfx/renderer.h"
#include "platform/files.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

// One line per event: type, x, y, key.
std::string listed(const std::vector<rr::Event>& events) {
    constexpr const char* kNames[] = {"kMove", "kClick", "kRelease",      "kRightClick",  "kKey",           "kKeyUp",
                                      "kBlur", "kChar",  "kRightRelease", "kMiddleClick", "kMiddleRelease", "kWheel"};
    std::string text;
    for (const rr::Event& event : events)
        text += std::string(kNames[static_cast<int>(event.type)]) + " " + std::to_string(event.x) + " " +
                std::to_string(event.y) + " " + std::to_string(event.key) + "\n";
    return text;
}

}  // namespace

#ifdef _WIN32
RE_TEST(window_reports_mouse_keys_and_focus_in_order) {
    check(rr::background_mode(), "unattended");
    rr::Window window{L"test", 640, 480};
    window.pump();
    window.take_events();

    const auto post = [&](UINT message, WPARAM wparam, LPARAM lparam) {
        check(PostMessageW(window.handle(), message, wparam, lparam) != FALSE, "posted " + std::to_string(message));
    };
    post(WM_MOUSEMOVE, 0, MAKELPARAM(10, 20));
    post(WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(11, 21));
    post(WM_LBUTTONUP, 0, MAKELPARAM(12, 22));
    post(WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(13, 23));
    post(WM_RBUTTONUP, 0, MAKELPARAM(14, 24));
    post(WM_MBUTTONDOWN, MK_MBUTTON, MAKELPARAM(15, 25));
    post(WM_MBUTTONUP, 0, MAKELPARAM(16, 26));
    post(WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), MAKELPARAM(17, 27));
    post(WM_KEYDOWN, VK_LEFT, 0);  // a key without a character of its own
    post(WM_KEYUP, VK_LEFT, 0);
    post(WM_SYSKEYDOWN, VK_F10, 0);
    post(WM_SYSKEYUP, VK_F10, 0);
    post(WM_CHAR, 'a', 0);
    post(WM_CHAR, VK_BACK, 0);  // a control character is dropped
    post(WM_CHAR, 0xE4, 0);     // a with umlaut
    post(WM_KILLFOCUS, 0, 0);
    window.pump();

    // The last line: the real pointer is not over the hidden window, so the move is answered with a leave at once,
    // which queues behind everything posted before.
    const std::string expected =
        "kMove 10 20 0\n"
        "kClick 11 21 0\n"
        "kRelease 12 22 0\n"
        "kRightClick 13 23 0\n"
        "kRightRelease 14 24 0\n"
        "kMiddleClick 15 25 0\n"
        "kMiddleRelease 16 26 0\n"
        "kWheel 0 0 -120\n"
        "kKey 0 0 37\n"
        "kKeyUp 0 0 37\n"
        "kKey 0 0 121\n"
        "kKeyUp 0 0 121\n"
        "kChar 0 0 97\n"
        "kChar 0 0 228\n"
        "kBlur 0 0 0\n"
        "kMove -1 -1 0\n";
    const std::string got = listed(window.take_events());
    check(got == expected, "the events in order:\n" + got);
}

// Alt+Enter itself: display_alt_enter_switches_and_stays_out_of_the_game.
RE_TEST(window_reports_nothing_for_a_new_mode_or_size) {
    check(rr::background_mode(), "unattended");
    rr::Window window{L"test", 640, 480};
    window.pump();
    window.take_events();

    window.set_mode(re::WindowMode::Borderless);
    window.set_mode(re::WindowMode::Windowed);
    window.set_client_size(1280, 720);
    window.pump();
    check(window.take_events().empty() && !window.take_mode_changed(), "a change by the program is no input");

    PostMessageW(window.handle(), WM_SYSKEYDOWN, VK_RETURN, 1 << 29);
    PostMessageW(window.handle(), WM_SYSKEYUP, VK_RETURN, 1 << 29);
    window.pump();
    const std::string got = listed(window.take_events());
    check(got.empty() && window.take_mode_changed(), "nor is Alt+Enter with its release:\n" + got);
}
#else
// The hidden window has no SDL window: its input is the script ROBORUMBLE_INPUT names.
RE_TEST(window_reports_scripted_clicks_in_order) {
    check(rr::background_mode(), "unattended");
    const std::string script = rr::narrow(rr::test::temp_folder(L"rr-window")) + "/input.txt";
    {
        std::ofstream file(script);
        file << "wait 20\nclick 320 188\nclick 10 20\nwait 20\nclick 600 400\n";
    }
    setenv("ROBORUMBLE_INPUT", script.c_str(), 1);
    rr::Window window{L"test", 640, 480};
    unsetenv("ROBORUMBLE_INPUT");

    std::vector<rr::Event> events;
    for (int turn = 0; turn < 500 && events.size() < 3; ++turn) {
        check(window.pump(), "the window stays open");
        for (const rr::Event& event : window.take_events()) events.push_back(event);
        rr::Window::wait(10);
    }
    const std::string got = listed(events);
    check(got == "kClick 320 188 0\nkClick 10 20 0\nkClick 600 400 0\n", "the clicks in order:\n" + got);
}
#endif

#ifndef _WIN32
// SDL's dummy driver shows windows nobody sees and has no OpenGL: the window for it becomes one that takes pixels.
RE_TEST(window_without_opengl_takes_the_pixels_of_the_software_renderer) {
    const auto before = [](const char* name) { return std::string(std::getenv(name) ? std::getenv(name) : ""); };
    const std::string driver = before("SDL_VIDEODRIVER"), background = before("ROBORUMBLE_BACKGROUND");
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("ROBORUMBLE_BACKGROUND", "0", 1);
    {
        rr::Window window{L"test", 64, 48, true};
        check(rr::make_card_renderer(window.handle()) == nullptr, "no OpenGL");
        const auto soft = rr::make_soft_renderer(window.handle());
        int width = 0, height = 0;
        window.size(width, height);
        check(width == 64 && height == 48, "the size asked for");
        check(soft->begin_frame(width, height, 0xFF102030) && soft->end_frame(nullptr) && window.pump(), "shown");
    }
    setenv("ROBORUMBLE_BACKGROUND", background.c_str(), 1);
    if (driver.empty())
        unsetenv("SDL_VIDEODRIVER");
    else
        setenv("SDL_VIDEODRIVER", driver.c_str(), 1);
}
#endif
