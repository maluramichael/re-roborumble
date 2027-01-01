#pragma once
#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "gfx/image.h"
#include "re/window.h"

namespace rr {

// ROBORUMBLE_BACKGROUND (or -background): tests and agent runs while someone else uses the machine. The window is
// never activated and sits outside all screens, no message boxes.
bool background_mode();

// Input in client pixels (kClick and kRelease: the left button, kRightClick and kRightRelease: the right one); key is a
// virtual key code, with kChar the character typed (code page 1252), with kWheel the turn (120 a notch, away from the
// hand positive; no place). A pointer that leaves the client area moves to -1, -1; kBlur: the window lost the keyboard,
// held keys are released.
struct Event {
    enum class Type {
        kMove,
        kClick,
        kRelease,
        kRightClick,
        kKey,
        kKeyUp,
        kBlur,
        kChar,
        kRightRelease,
        kMiddleClick,
        kMiddleRelease,
        kWheel
    };
    Type type;
    int x, y, key;
};

// A window with a client area of the given size. The close button ends it. The system pointer is hidden over the
// client area unless asked for: the menu draws its own. Alt+Enter switches between window and borderless.
class Window {
public:
    // card: for make_card_renderer(). On macOS and Linux such a window cannot take the pixels of the software renderer,
    // unless that function gives up on it. On Windows, and in background mode, every window does for both.
    Window(const std::string& title, int width, int height, bool card = false);
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // The window of anvil. Null in background mode on macOS and Linux, until a renderer opens it for OpenGL.
    re::Window* shown() const { return shown_.get(); }
    // Opens it in place of the one that is there: with an OpenGL context, or one that shows pixels. In background mode
    // on macOS and Linux it stays hidden and takes no input. Throws std::runtime_error, then there is none.
    void open(bool opengl);
#ifdef _WIN32
    HWND__* handle() const { return shown_->handle(); }
#endif
    // Handles pending messages; false once the window is closed.
    bool pump();
    // Sleeps until input arrives, at most this long.
    static void wait(int milliseconds) { re::Window::wait(milliseconds); }
    // Of the client area; 0, 0 while there is nothing to draw because it is minimised (Windows).
    void size(int& width, int& height) const;
    // The largest whole factor with which a window of width x height and its frame fit on the desktop, at least 1.
    static int fitting_scale(int width, int height);
    // Borderless: without a frame over the whole screen the window stands on, no mode of the display is switched.
    // In background mode the mode is only noted.
    void set_mode(re::WindowMode mode);
    re::WindowMode mode() const;
    // True if Alt+Enter switched the mode since the last call, to store the setting.
    bool take_mode_changed() { return shown_ && shown_->take_mode_changed(); }
    // The client area of the window; while borderless, that of the window it goes back to.
    void set_client_size(int width, int height);
    // Keeps the pointer inside the window while it is in front, for the edges that scroll. Call every frame.
    void confine_pointer(bool on);
    void show_pointer(bool show);
    // What came in with pump() since the last call.
    std::vector<Event> take_events();
    // The software renderer shows its frame, as large as the client area.
    void show(const Image& frame);

private:
    bool on_screen() const;
    void settle_size();

    std::unique_ptr<re::Window> shown_;
    std::string title_;
    int width_, height_;  // asked for, count where there is no window on the screen
    bool size_waits_ = false;
    re::WindowMode mode_ = re::WindowMode::Windowed;
#ifndef _WIN32
    // In background mode the lines of the file ROBORUMBLE_INPUT names are the input ("wait 1500", "click 320 188"), as
    // tests on Windows post messages to the hidden window.
    void read_script();
    bool play_script();

    struct Click {
        std::chrono::steady_clock::time_point at;
        int x = 0, y = 0;
    };
    std::vector<Click> script_;
    std::vector<Event> scripted_;  // of it, since the last take_events()
    int parent_ = 0;               // the process that started this one; 0: no script
#endif
};

// A message box.
void show_error(const std::string& what);

}  // namespace rr
