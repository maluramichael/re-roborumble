// The window of the game on re::Window of anvil, which has the window procedure, the modes and the pointer. Here is
// what is the game's own: which input it gets, and the input of unattended runs where there is no window to send it to.
#include "platform/window.h"

#ifdef _WIN32
#include <windows.h>

#include <filesystem>
#else
#include <SDL.h>
#include <unistd.h>

#include <cstdlib>
#include <fstream>
#endif

#include <stdexcept>

#include "re/background.h"
#include "re/log.h"
#include "re/vk.h"

namespace rr {
namespace {

constexpr const char* kBackground = "ROBORUMBLE_BACKGROUND";

#ifdef _WIN32
constexpr bool kOnWindows = true;
#else
constexpr bool kOnWindows = false;
#endif

Event::Type button_type(int key, bool down) {
    switch (key) {
        case re::kVkRButton:
            return down ? Event::Type::kRightClick : Event::Type::kRightRelease;
        case re::kVkMButton:
            return down ? Event::Type::kMiddleClick : Event::Type::kMiddleRelease;
        default:
            return down ? Event::Type::kClick : Event::Type::kRelease;
    }
}

// Printable Latin-1 is the same in code page 1252. ponytail: the few signs 1252 has beyond it are dropped.
bool printable(int code_point) {
    return (code_point >= 32 && code_point < 127) || (code_point >= 160 && code_point < 256);
}

// Adds what the game gets of an event of the window: all but typed control characters and the return of the focus.
void translate(const re::WindowEvent& event, std::vector<Event>& out) {
    using Type = re::WindowEvent::Type;
    switch (event.type) {
        case Type::KeyDown:
            return out.push_back({Event::Type::kKey, 0, 0, event.key});
        case Type::KeyUp:
            return out.push_back({Event::Type::kKeyUp, 0, 0, event.key});
        case Type::Text:
            if (printable(event.value)) out.push_back({Event::Type::kChar, 0, 0, event.value});
            return;
        case Type::MouseMove:
            return out.push_back({Event::Type::kMove, event.x, event.y, 0});
        case Type::MouseLeave:
            return out.push_back({Event::Type::kMove, -1, -1, 0});
        case Type::ButtonDown:
        case Type::ButtonUp:
            return out.push_back({button_type(event.key, event.type == Type::ButtonDown), event.x, event.y, 0});
        case Type::Wheel:
            return out.push_back({Event::Type::kWheel, 0, 0, event.value});
        case Type::FocusLost:
            return out.push_back({Event::Type::kBlur, 0, 0, 0});
        case Type::FocusGained:
            return;
    }
}

#ifdef _WIN32
// Keys pressed together with Alt are not for the game. F10, the key of the internal menu, is a system key too;
// Alt+Enter and Alt+F4 are the window's.
bool is_alt_key(const void* message) {
    const MSG& msg = *static_cast<const MSG*>(message);
    return msg.message == WM_SYSKEYDOWN && msg.wParam != VK_F10 && msg.wParam != VK_RETURN && msg.wParam != VK_F4;
}
#endif

}  // namespace

bool background_mode() {
    return re::background_mode(kBackground);
}

Window::Window(const std::string& title, int width, int height, bool card)
    : title_(title), width_(width), height_(height) {
#ifdef _WIN32
    static_cast<void>(card);  // Direct3D takes every window
    open(false);
#else
    if (background_mode()) {
        read_script();
        return;
    }
    SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");
    try {
        open(card);
    } catch (const std::runtime_error& error) {
        if (!card) throw;
        re::log_line("no window for OpenGL: %s", error.what());
        open(false);
    }
#endif
}

void Window::open(bool opengl) {
    shown_.reset();
    re::WindowOptions options;
    options.background_env = kBackground;
    options.events = kOnWindows || !background_mode();
    options.oversize = true;  // for pictures of unattended runs
    shown_ = opengl ? std::make_unique<re::Window>(title_, width_, height_, re::GlConfig{}, options)
                    : std::make_unique<re::Window>(title_, width_, height_, options);
    if (on_screen()) {
        shown_->set_escape_closes(false);
        shown_->set_presentation(false, false);
        shown_->set_cursor_hidden(true);
        shown_->set_text_input(true);
#ifdef _WIN32
        shown_->set_paint([] {});  // the main loop draws
        shown_->set_event_hook(is_alt_key);
#else
        shown_->set_client_size(width_, height_);  // the constructor takes points
#endif
    }
    shown_->set_mode(mode_);
}

bool Window::on_screen() const {
    return shown_ && (kOnWindows || !shown_->background());
}

bool Window::pump() {
    if (shown_ && !shown_->pump_messages()) return false;
    settle_size();  // Alt+Enter may have switched back to the window
#ifdef _WIN32
    return true;
#else
    return play_script();
#endif
}

std::vector<Event> Window::take_events() {
    std::vector<Event> out;
#ifndef _WIN32
    out.swap(scripted_);
#endif
    if (!shown_) return out;
    for (const re::WindowEvent& event : shown_->take_events()) translate(event, out);
    return out;
}

void Window::size(int& width, int& height) const {
    const bool real = on_screen();
    width = real ? shown_->width() : width_;
    height = real ? shown_->height() : height_;
    if (kOnWindows && real && shown_->minimized()) width = height = 0;  // nothing to draw
}

int Window::fitting_scale(int width, int height) {
    return re::Window::fitting_scale(width, height, kBackground);
}

re::WindowMode Window::mode() const {
    return shown_ ? shown_->mode() : mode_;
}

void Window::set_mode(re::WindowMode mode) {
    mode_ = mode == re::WindowMode::Windowed ? mode : re::WindowMode::Borderless;
    if (shown_) shown_->set_mode(mode_);
    settle_size();
}

void Window::set_client_size(int width, int height) {
    width_ = width;
    height_ = height;
    size_waits_ = true;
    settle_size();
}

// The window of anvil takes no size while it is borderless.
void Window::settle_size() {
    if (!size_waits_ || !shown_ || shown_->mode() != re::WindowMode::Windowed) return;
    size_waits_ = false;
    shown_->set_client_size(width_, height_);
}

void Window::confine_pointer(bool on) {
    if (shown_) shown_->set_mouse_confined(on);
}

void Window::show_pointer(bool show) {
    if (shown_) shown_->set_cursor_hidden(!show);
}

void Window::show(const Image& frame) {
    if (on_screen()) shown_->present(frame.pixels.data(), frame.width, frame.height);
}

#ifndef _WIN32
void Window::read_script() {
    const char* const path = std::getenv("ROBORUMBLE_INPUT");
    if (!path) return;
    std::ifstream file(path);
    auto at = std::chrono::steady_clock::now();
    for (std::string what; file >> what;) {
        int first = 0, second = 0;
        if (what == "wait" && file >> first) at += std::chrono::milliseconds(first);
        if (what == "click" && file >> first >> second) script_.push_back({at, first, second});
    }
    parent_ = getppid();
}

// Such a run ends with the program that started it: a test cut off at its time limit would leave it running unseen for
// good.
bool Window::play_script() {
    while (!script_.empty() && std::chrono::steady_clock::now() >= script_.front().at) {
        scripted_.push_back({Event::Type::kClick, script_.front().x, script_.front().y, 0});
        script_.erase(script_.begin());
    }
    return !parent_ || getppid() == parent_;
}
#endif

void show_error(const std::string& what) {
#ifdef _WIN32
    MessageBoxW(nullptr, std::filesystem::u8path(what).c_str(), L"re-roborumble", MB_OK | MB_ICONERROR);
#else
    re::sdl::show_error_box("re-roborumble", what.c_str());
#endif
}

}  // namespace rr
