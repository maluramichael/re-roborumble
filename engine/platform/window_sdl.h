// What Window::handle() points to on macOS and Linux, for the renderer that draws with OpenGL.
#pragma once
#include <sys/types.h>

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "re/sdl/window.h"

struct SDL_Window;
namespace rr {
class Window;
}

struct HWND__ {  // NOLINT(bugprone-reserved-identifier): the name windows.h gives it
    // Null in background mode, until a renderer asks for OpenGL.
    std::unique_ptr<re::sdl::Window> shown;
    rr::Window* window = nullptr;
    std::string title;
    int width = 0, height = 0;  // asked for, counts in background mode
    struct Click {
        int after, x, y;  // milliseconds after the start
    };
    std::vector<Click> script;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    pid_t parent = 0;  // 0: no script

    HWND__() = default;
    HWND__(const HWND__&) = delete;
    HWND__& operator=(const HWND__&) = delete;
    ~HWND__() { close(); }
    SDL_Window* sdl() const { return static_cast<SDL_Window*>(shown->native_handle()); }
    // Opens the window in place of the one that is there: with an OpenGL context, or one that shows pixels. In
    // background mode it stays hidden and takes no input. Throws std::runtime_error, then there is none.
    void open(bool opengl);
    void close();
};
