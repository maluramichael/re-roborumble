#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "gfx/image.h"
#include "re/sdl/window.h"  // re::WindowMode: window or borderless over the screen

struct HWND__;  // NOLINT(bugprone-reserved-identifier): the name windows.h gives it; window_sdl.cpp has its own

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

// The largest whole factor with which a picture of width x height fits into the room, at least 1.
inline int whole_scale(long across, long down, int width, int height) {
    return static_cast<int>(std::max(1L, std::min(across / width, down / height)));
}

// A window with a client area of the given size. The close button ends it. The system pointer is hidden over the
// client area unless asked for: the menu draws its own. Alt+Enter switches between window and borderless.
class Window {
public:
    // card: for make_card_renderer(). On macOS and Linux such a window cannot take the pixels of the software renderer,
    // unless that function gives up on it. On Windows, and in background mode, every window does for both.
    Window(const std::string& title, int width, int height, bool card = false);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    HWND__* handle() const { return handle_; }
    // Handles pending messages; false once the window is closed.
    bool pump();
    // Sleeps until input arrives, at most this long.
    static void wait(int milliseconds);
    void size(int& width, int& height) const;
    // The largest whole factor with which a window of width x height and its frame fit on the desktop, at least 1.
    static int fitting_scale(int width, int height);
    // Borderless: without a frame over the whole screen the window stands on, no mode of the display is switched.
    // In background mode the mode is only noted.
    void set_mode(re::WindowMode mode);
    re::WindowMode mode() const;
    // True if Alt+Enter switched the mode since the last call, to store the setting.
    bool take_mode_changed();
    // The client area of the window; while borderless, that of the window it goes back to.
    void set_client_size(int width, int height);
    // Keeps the pointer inside the window while it is in front, for the edges that scroll. Call every frame.
    void confine_pointer(bool on);
    void toggle_fullscreen();  // for Alt+Enter
    void show_pointer(bool show) { pointer_ = show; }
    bool pointer_shown() const { return pointer_; }
    // What came in with pump() since the last call.
    std::vector<Event> take_events() { return std::exchange(events_, {}); }
    void push(const Event& event) { events_.push_back(event); }  // for the window procedure

private:
    HWND__* handle_ = nullptr;
    bool pointer_ = false;
    std::vector<Event> events_;
    re::WindowMode mode_ = re::WindowMode::Windowed;
    bool mode_changed_ = false;
#ifdef _WIN32  // on macOS anvil's window keeps these itself
    bool confined_ = false;
    int restore_x_ = 0, restore_y_ = 0, restore_width_ = 0, restore_height_ = 0;  // of the window, while borderless
#endif
};

// The software renderer shows its frame, as large as the client area.
void show_pixels(HWND__* window, const Image& frame);
// A message box.
void show_error(const std::string& what);

}  // namespace rr
