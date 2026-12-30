// What the window hands to the game, pinned so that a change of the window code shows. The list is what it reports
// today, odd or not.
#ifdef _WIN32
#include <windows.h>
#else
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#endif

#include <exception>
#include <string>
#include <thread>
#include <vector>

#include "gfx/renderer.h"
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
    rr::Window window{"test", 640, 480};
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

// What the window of anvil would tell and this game never got: keys together with Alt, and Alt itself.
RE_TEST(window_keeps_keys_with_alt_to_itself) {
    rr::Window window{"test", 640, 480};
    const LPARAM alt = 1 << 29;
    for (const WPARAM key : {WPARAM{VK_MENU}, WPARAM{'X'}}) {
        SendMessageW(window.handle(), WM_SYSKEYDOWN, key, alt);
        SendMessageW(window.handle(), WM_SYSKEYUP, key, alt);
    }
    const std::string got = listed(window.take_events());
    check(got.empty(), "no key:\n" + got);
}

RE_TEST(window_takes_a_size_set_while_borderless_when_it_is_back) {
    rr::Window window{"test", 640, 480};
    int width = 0, height = 0;
    for (const bool by_key : {false, true}) {
        window.set_mode(re::WindowMode::Borderless);
        window.set_client_size(by_key ? 800 : 1280, by_key ? 600 : 720);
        if (by_key)
            SendMessageW(window.handle(), WM_SYSKEYDOWN, VK_RETURN, 1 << 29);
        else
            window.set_mode(re::WindowMode::Windowed);
        window.pump();
        window.size(width, height);
        check(width == (by_key ? 800 : 1280) && height == (by_key ? 600 : 720),
              std::to_string(width) + "x" + std::to_string(height));
    }
}

// Alt+Enter itself: display_alt_enter_switches_and_stays_out_of_the_game.
RE_TEST(window_reports_nothing_for_a_new_mode_or_size) {
    check(rr::background_mode(), "unattended");
    rr::Window window{"test", 640, 480};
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
    const std::string script = rr::test::temp_folder("rr-window") + "/input.txt";
    {
        std::ofstream file(script);
        file << "wait 20\nclick 320 188\nclick 10 20\nwait 20\nclick 600 400\n";
    }
    setenv("ROBORUMBLE_INPUT", script.c_str(), 1);
    rr::Window window{"test", 640, 480};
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
        rr::Window window{"test", 64, 48, true};
        check(rr::make_card_renderer(&window) == nullptr, "no OpenGL");
        const auto soft = rr::make_soft_renderer(&window);
        int width = 0, height = 0;
        window.size(width, height);
        check(width == 64 && height == 48, "the size asked for");
        check(soft->begin_frame(width, height, 0xFF102030) && soft->end_frame(nullptr) && window.pump(), "shown");

        // What SDL tells of the user comes in its order, in the events of the game.
        window.take_events();
        SDL_Event event = {};
        const Uint32 id = SDL_GetWindowID(static_cast<SDL_Window*>(window.shown()->native_handle()));
        const auto send = [&event](Uint32 type) {
            event.type = type;
            SDL_PushEvent(&event);
            event = {};
        };
        event.motion.windowID = id, event.motion.x = 10, event.motion.y = 20;
        send(SDL_MOUSEMOTION);
        for (const Uint32 type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
            event.button.windowID = id, event.button.button = SDL_BUTTON_RIGHT;
            event.button.x = 11, event.button.y = 21;
            send(type);
        }
        for (const Uint32 type : {SDL_KEYDOWN, SDL_KEYUP}) {
            event.key.windowID = id, event.key.keysym.sym = SDLK_LEFT;
            send(type);
        }
        // sdl2-compat (SDL2 over SDL3, patch 50 and up, Homebrew's) crashes when a text event is pushed to it.
        SDL_version library;
        SDL_GetVersion(&library);
        const bool text = library.patch < 50;
        if (text) {
            event.text.windowID = id;
            std::snprintf(event.text.text, sizeof(event.text.text),
                          "a\xC3\xA4\xE2\x82\xAC");  // the euro sign is dropped
            send(SDL_TEXTINPUT);
        }
        event.window.windowID = id, event.window.event = SDL_WINDOWEVENT_LEAVE;
        send(SDL_WINDOWEVENT);
        event.window.windowID = id, event.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        send(SDL_WINDOWEVENT);
        window.pump();
        const std::string got = listed(window.take_events());
        const std::string typed = text ? "kChar 0 0 97\nkChar 0 0 228\n" : "";
        check(got == "kMove 10 20 0\nkRightClick 11 21 0\nkRightRelease 11 21 0\nkKey 0 0 37\nkKeyUp 0 0 37\n" + typed +
                         "kMove -1 -1 0\nkBlur 0 0 0\n",
              "the events in order:\n" + got);
    }
    setenv("ROBORUMBLE_BACKGROUND", background.c_str(), 1);
    if (driver.empty())
        unsetenv("SDL_VIDEODRIVER");
    else
        setenv("SDL_VIDEODRIVER", driver.c_str(), 1);
}
#endif
#ifdef _WIN32
namespace {

// Runs it with a window that is on a screen, but on a desktop of its own that nobody sees and that gets no input.
template <class Work>
void on_unseen_desktop(const Work& work) {
    const HDESK desktop = CreateDesktopW(L"re-roborumble-test", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    check(desktop != nullptr, "a desktop of its own");
    if (!desktop) return;
    std::exception_ptr error;
    std::thread([&] {
        // First of all: without it the window would appear before the user.
        if (!SetThreadDesktop(desktop)) return check(false, "on that desktop");
        _putenv_s("ROBORUMBLE_BACKGROUND", "0");
        try {
            work();
        } catch (...) {
            error = std::current_exception();
        }
        _putenv_s("ROBORUMBLE_BACKGROUND", "1");
    }).join();
    CloseDesktop(desktop);
    if (error) std::rethrow_exception(error);
}

// The pixels of the client area that are not those of the frame.
size_t wrong_pixels(const rr::Window& window, const rr::Image& frame) {
    const HDC dc = GetDC(window.handle());
    const HDC memory = CreateCompatibleDC(dc);
    const HBITMAP bitmap = CreateCompatibleBitmap(dc, frame.width, frame.height);
    const HGDIOBJ before = SelectObject(memory, bitmap);
    BitBlt(memory, 0, 0, frame.width, frame.height, dc, 0, 0, SRCCOPY);
    SelectObject(memory, before);
    BITMAPINFO info = {};
    info.bmiHeader = {sizeof(info.bmiHeader), frame.width, -frame.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    std::vector<uint32_t> shown(frame.pixels.size());
    GetDIBits(memory, bitmap, 0, static_cast<UINT>(frame.height), shown.data(), &info, DIB_RGB_COLORS);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(window.handle(), dc);
    size_t wrong = 0;
    for (size_t i = 0; i < shown.size(); ++i) wrong += (shown[i] & 0xFFFFFF) != (frame.pixels[i] & 0xFFFFFF);
    return wrong;
}

}  // namespace

RE_TEST(window_on_a_screen_shows_the_software_picture_in_every_mode) {
    on_unseen_desktop([] {
        rr::Window window{"test", 320, 200};
        const auto shows = [&window](const std::string& what) {
            check(window.pump(), what + ": open");
            rr::Image frame;
            window.size(frame.width, frame.height);
            for (int i = 0; i < frame.width * frame.height; ++i)
                frame.pixels.push_back(0xFF000000u | static_cast<uint32_t>(i) * 2654435761u >> 8);
            window.show(frame);
            const size_t wrong = wrong_pixels(window, frame);
            check(!frame.pixels.empty() && wrong == 0, what + ": " + std::to_string(wrong) + " wrong pixels");
            return std::to_string(frame.width) + "x" + std::to_string(frame.height);
        };
        check(shows("window") == "320x200", "the size asked for");
        RECT at = {}, screen = {}, back = {};
        GetWindowRect(window.handle(), &at);

        SendMessageW(window.handle(), WM_SYSKEYDOWN, VK_RETURN, 1 << 29);
        shows("borderless");
        MONITORINFO monitor = {sizeof(monitor)};
        GetMonitorInfoW(MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONEAREST), &monitor);
        GetWindowRect(window.handle(), &screen);
        check(EqualRect(&screen, &monitor.rcMonitor) && window.take_mode_changed(), "over the whole screen");

        SendMessageW(window.handle(), WM_SYSKEYDOWN, VK_RETURN, 1 << 29);
        check(shows("back") == "320x200", "the size it had");
        GetWindowRect(window.handle(), &back);
        check(EqualRect(&at, &back) != FALSE, "and the place");

        window.set_mode(re::WindowMode::Borderless);
        window.set_client_size(400, 300);
        check(shows("borderless with a new size") != "400x300", "not yet");
        window.set_mode(re::WindowMode::Windowed);
        check(shows("window with the new size") == "400x300", "the size set meanwhile");

        SetWindowPos(window.handle(), nullptr, 0, 0, 500, 400, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        shows("resized by the frame");

        int width = 1, height = 1;
        ShowWindow(window.handle(), SW_MINIMIZE);
        window.pump();
        window.size(width, height);
        check(width == 0 && height == 0, "minimised there is nothing to draw");
        ShowWindow(window.handle(), SW_RESTORE);
        shows("restored");

        SendMessageW(window.handle(), WM_CLOSE, 0, 0);
        check(!window.pump(), "closed");
    });
}
#endif
