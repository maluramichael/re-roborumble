#pragma once
#include <string>
#include <utility>
#include <vector>

#include "gfx/image.h"

struct HWND__;  // NOLINT(bugprone-reserved-identifier): the name windows.h gives it; window_sdl.cpp has its own

namespace rr {

// ROBORUMBLE_BACKGROUND (or -background): tests and agent runs while someone else uses the machine. The window is
// never activated and sits outside all screens, no message boxes.
bool background_mode();

// Input in client pixels (kClick and kRelease: the left button, kRightClick and kRightRelease: the right one); key is a
// virtual key code, with kChar the character typed (code page 1252). A pointer that leaves the client area moves to -1,
// -1; kBlur: the window lost the keyboard, held keys are released.
struct Event {
    enum class Type { kMove, kClick, kRelease, kRightClick, kKey, kKeyUp, kBlur, kChar, kRightRelease };
    Type type;
    int x, y, key;
};

// A window with a client area of the given size. The close button ends it. The system pointer is hidden over the
// client area unless asked for: the menu draws its own.
class Window {
public:
    Window(const std::wstring& title, int width, int height);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    HWND__* handle() const { return handle_; }
    // Handles pending messages; false once the window is closed.
    bool pump();
    // Sleeps until input arrives, at most this long.
    static void wait(int milliseconds);
    void size(int& width, int& height) const;
    void show_pointer(bool show) { pointer_ = show; }
    bool pointer_shown() const { return pointer_; }
    // What came in with pump() since the last call.
    std::vector<Event> take_events() { return std::exchange(events_, {}); }
    void push(const Event& event) { events_.push_back(event); }  // for the window procedure

private:
    HWND__* handle_ = nullptr;
    bool pointer_ = false;
    std::vector<Event> events_;
};

// The software renderer shows its frame, as large as the client area.
void show_pixels(HWND__* window, const Image& frame);
// A message box.
void show_error(const std::string& what);

}  // namespace rr
