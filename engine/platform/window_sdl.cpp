// The window on SDL2 (macOS, Linux): re::sdl::Window of anvil opens it and shows the pixels or has an OpenGL context,
// an event watch keeps the input in the order it came. In background mode there is no window and SDL is not started,
// unless OpenGL needs a hidden one for its context: the size is the one asked for, and the lines of the file
// ROBORUMBLE_INPUT names are the input ("wait 1500", "click 320 188"), as tests on Windows post messages to the hidden
// window. Such a run ends with the program that started it: a test cut off at its time limit would leave it running
// unseen for good.
#include "platform/window.h"

#include <SDL.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "platform/files.h"
#include "platform/window_sdl.h"
#include "re/background.h"
#include "re/log.h"
#include "re/sdl/keymap.h"
#include "re/sdl/window.h"

namespace rr {
namespace {

// A position in the window, which SDL gives in points, in client pixels.
Event at(const HWND__& window, Event::Type type, int x, int y) {
    int width = 0, height = 0;
    SDL_GetWindowSize(window.sdl(), &width, &height);
    return {type, x * window.shown->width() / std::max(width, 1), y * window.shown->height() / std::max(height, 1), 0};
}

// Printable Latin-1 out of UTF-8, as the window on Windows takes it from code page 1252.
void push_text(Window& window, const char* text) {
    for (const auto* at = reinterpret_cast<const unsigned char*>(text); *at; ++at) {
        int c = *at;
        // U+0080 to U+00FF are two bytes, led by 0xC2 or 0xC3; anything longer is outside Latin-1.
        if ((c == 0xC2 || c == 0xC3) && (at[1] & 0xC0) == 0x80)
            c = (c & 3) << 6 | (*++at & 0x3F);
        else if (c >= 127)
            continue;
        if (c >= 32 && (c < 127 || c >= 160)) window.push({Event::Type::kChar, 0, 0, c});
    }
}

int SDLCALL watch(void* to, SDL_Event* event) {
    const HWND__& handle = *static_cast<HWND__*>(to);
    Window& window = *handle.window;
    if (SDL_GetWindowFromID(event->window.windowID) != handle.sdl()) return 1;  // at the same place in all of these
    switch (event->type) {
        case SDL_MOUSEMOTION:
            window.push(at(handle, Event::Type::kMove, event->motion.x, event->motion.y));
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
            const bool left = event->button.button == SDL_BUTTON_LEFT, down = event->type == SDL_MOUSEBUTTONDOWN;
            const bool right = event->button.button == SDL_BUTTON_RIGHT;
            const bool middle = event->button.button == SDL_BUTTON_MIDDLE;
            if (left || right || middle)
                window.push(at(handle,
                               middle  ? (down ? Event::Type::kMiddleClick : Event::Type::kMiddleRelease)
                               : right ? (down ? Event::Type::kRightClick : Event::Type::kRightRelease)
                                       : (down ? Event::Type::kClick : Event::Type::kRelease),
                               event->button.x, event->button.y));
            break;
        }
        case SDL_MOUSEWHEEL:
            window.push({Event::Type::kWheel, 0, 0, event->wheel.y * 120});
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP: {
            const SDL_Keysym& key = event->key.keysym;
            const int code = re::sdl::vk_from_key(key.sym);
            const bool down = event->type == SDL_KEYDOWN;
            // With Option or Command Enter switches to fullscreen and back (anvil).
            const bool enter = key.sym == SDLK_RETURN || key.sym == SDLK_KP_ENTER;
            if (!code || (down && enter && (key.mod & (KMOD_ALT | KMOD_GUI)))) break;
            window.push({down ? Event::Type::kKey : Event::Type::kKeyUp, 0, 0, code});
            break;
        }
        case SDL_TEXTINPUT:
            push_text(window, event->text.text);
            break;
        case SDL_WINDOWEVENT:
            if (event->window.event == SDL_WINDOWEVENT_FOCUS_LOST) window.push({Event::Type::kBlur, 0, 0, 0});
            if (event->window.event == SDL_WINDOWEVENT_LEAVE) window.push({Event::Type::kMove, -1, -1, 0});
            break;
        default:
            break;
    }
    return 1;
}

void read_script(HWND__& window, const char* path) {
    std::ifstream file(path);
    int after = 0;
    for (std::string what; file >> what;) {
        int first = 0, second = 0;
        if (what == "wait" && file >> first) after += first;
        if (what == "click" && file >> first >> second) window.script.push_back({after, first, second});
    }
    window.parent = getppid();
}

}  // namespace

bool background_mode() {
    return re::background_mode("ROBORUMBLE_BACKGROUND");
}

}  // namespace rr

void HWND__::open(bool opengl) {
    close();
    const char* const background = "ROBORUMBLE_BACKGROUND";
    shown = opengl ? std::make_unique<re::sdl::Window>(title, width, height, re::sdl::GlConfig{}, nullptr, background)
                   : std::make_unique<re::sdl::Window>(title, width, height, nullptr, background);
    if (shown->background()) return;
    shown->set_escape_closes(false);
    shown->set_presentation(false, false);
    SDL_StartTextInput();
    SDL_AddEventWatch(rr::watch, this);
    shown->set_client_size(width, height);  // the constructor of anvil takes points
}

void HWND__::close() {
    if (shown && !shown->background()) SDL_DelEventWatch(rr::watch, this);
    shown.reset();
}

namespace rr {

Window::Window(const std::string& title, int width, int height, bool card) {
    auto window = std::make_unique<HWND__>();
    window->window = this;
    window->title = title;
    window->width = width;
    window->height = height;
    if (background_mode()) {
        if (const char* script = std::getenv("ROBORUMBLE_INPUT")) read_script(*window, script);
    } else {
        SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");
        try {
            window->open(card);
        } catch (const std::exception& error) {
            if (!card) throw;
            re::log_line("no window for OpenGL: %s", error.what());
            window->open(false);
        }
    }
    handle_ = window.release();
}

Window::~Window() {
    delete handle_;
}

bool Window::pump() {
    if (handle_->shown) {
        handle_->shown->set_cursor_hidden(!pointer_);
        const bool open = handle_->shown->pump_messages();
        if (!handle_->shown->background()) return open;
    }
    const auto passed = std::chrono::steady_clock::now() - handle_->start;
    auto& script = handle_->script;
    while (!script.empty() && passed >= std::chrono::milliseconds(script.front().after)) {
        push({Event::Type::kClick, script.front().x, script.front().y, 0});
        script.erase(script.begin());
    }
    return !handle_->parent || getppid() == handle_->parent;
}

void Window::wait(int milliseconds) {
    if (SDL_WasInit(SDL_INIT_VIDEO))
        SDL_WaitEventTimeout(nullptr, milliseconds);
    else
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

void Window::size(int& width, int& height) const {
    const bool seen = handle_->shown && !handle_->shown->background();
    width = seen ? handle_->shown->width() : handle_->width;
    height = seen ? handle_->shown->height() : handle_->height;
}

int Window::fitting_scale(int width, int height) {
    return re::sdl::Window::fitting_scale(width, height, "ROBORUMBLE_BACKGROUND");
}

re::WindowMode Window::mode() const {
    return handle_->shown ? handle_->shown->mode() : mode_;
}

void Window::set_mode(re::WindowMode mode) {
    mode_ = mode;
    if (handle_->shown) handle_->shown->set_mode(mode);
}

// anvil switches on Alt+Enter itself.
void Window::toggle_fullscreen() {
    set_mode(mode() == re::WindowMode::Windowed ? re::WindowMode::Borderless : re::WindowMode::Windowed);
    mode_changed_ = true;
}

bool Window::take_mode_changed() {
    const bool alt_enter = handle_->shown && handle_->shown->take_mode_changed();
    return std::exchange(mode_changed_, false) || alt_enter;
}

void Window::set_client_size(int width, int height) {
    handle_->width = width;
    handle_->height = height;
    if (handle_->shown) handle_->shown->set_client_size(width, height);
}

void Window::confine_pointer(bool on) {
    if (handle_->shown) handle_->shown->set_mouse_confined(on);
}

void show_pixels(HWND__* window, const Image& frame) {
    if (window->shown && !window->shown->background())
        window->shown->present(frame.pixels.data(), frame.width, frame.height);
}

void show_error(const std::string& what) {
    re::sdl::show_error_box("re-roborumble", what.c_str());
}

}  // namespace rr
