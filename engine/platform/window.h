#pragma once
#include <string>
#include <utility>
#include <vector>

struct HWND__;

namespace rr {

// ROBORUMBLE_BACKGROUND (or -background): tests and agent runs while someone else uses the machine. The window is
// never activated and sits outside all screens, no message boxes.
bool background_mode();

// Input in client pixels; key is a virtual key code.
struct Event {
    enum class Type { kMove, kClick, kKey };
    Type type;
    int x, y, key;
};

// A window with a client area of the given size. The close button ends it. The system pointer is hidden over the
// client area: the game draws its own.
class Window {
public:
    Window(const std::wstring& title, int width, int height);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    HWND__* handle() const { return handle_; }
    // Handles pending messages; false once the window is closed.
    bool pump();
    void size(int& width, int& height) const;
    // What came in with pump() since the last call.
    std::vector<Event> take_events() { return std::exchange(events_, {}); }
    void push(const Event& event) { events_.push_back(event); }  // for the window procedure

private:
    HWND__* handle_ = nullptr;
    std::vector<Event> events_;
};

}  // namespace rr
