#include "platform/window.h"

#include <windows.h>

#include <windowsx.h>

#include <algorithm>
#include <stdexcept>

#include "re/background.h"

namespace rr {
namespace {

// The texts of the program are UTF-8, the window functions of Windows take wide ones.
std::wstring wide(const std::string& text) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), n);
    return out;
}

constexpr wchar_t kClass[] = L"re-roborumble";

// The outer rectangle of a window with this client area, in the middle of the work area of the monitor; one too large
// for it starts in its top left corner, so the title bar stays reachable.
RECT centred(HMONITOR monitor, int width, int height) {
    RECT frame = {0, 0, width, height};
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    MONITORINFO info = {};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    const LONG outer_width = frame.right - frame.left, outer_height = frame.bottom - frame.top;
    const LONG left = std::max(info.rcWork.left, (info.rcWork.left + info.rcWork.right - outer_width) / 2);
    const LONG top = std::max(info.rcWork.top, (info.rcWork.top + info.rcWork.bottom - outer_height) / 2);
    return {left, top, left + outer_width, top + outer_height};
}

LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    Window* self = reinterpret_cast<Window*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
        // F10, the key of the internal menu, comes as a system key. Handed on it would open the window's own menu,
        // which then takes the arrows.
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
            // Alt+Enter switches the mode and never reaches the game; held down it does so once.
            if (message == WM_SYSKEYDOWN && wparam == VK_RETURN && (lparam & (1 << 29))) {
                if (self && !(lparam & (1 << 30))) self->toggle_fullscreen();
                return 0;
            }
            if (wparam != VK_F10) return DefWindowProcW(window, message, wparam, lparam);
            if (self) self->push({message == WM_SYSKEYDOWN ? Event::Type::kKey : Event::Type::kKeyUp, 0, 0, VK_F10});
            return 0;
        case WM_KEYDOWN:
            if (self) self->push({Event::Type::kKey, 0, 0, static_cast<int>(wparam)});
            return 0;
        case WM_KEYUP:
            if (self) self->push({Event::Type::kKeyUp, 0, 0, static_cast<int>(wparam)});
            return 0;
        case WM_CHAR:
            // Printable Latin-1 is the same in code page 1252. ponytail: the few signs 1252 has beyond it are dropped.
            if (self && ((wparam >= 32 && wparam < 127) || (wparam >= 160 && wparam < 256)))
                self->push({Event::Type::kChar, 0, 0, static_cast<int>(wparam)});
            return 0;
        case WM_SYSCHAR:
            if (wparam == VK_RETURN) return 0;  // handled, or Windows beeps
            return DefWindowProcW(window, message, wparam, lparam);
        case WM_GETMINMAXINFO:  // larger than the screen for pictures of unattended runs
            reinterpret_cast<MINMAXINFO*>(lparam)->ptMaxTrackSize = {16384, 16384};
            return 0;
        case WM_KILLFOCUS:
            if (self) self->confine_pointer(false);
            if (self) self->push({Event::Type::kBlur, 0, 0, 0});
            return 0;
        case WM_MOUSELEAVE:
            if (self) self->push({Event::Type::kMove, -1, -1, 0});
            return 0;
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, window, 0};
            TrackMouseEvent(&track);
        }
            [[fallthrough]];
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            // The window keeps the mouse while the left or middle button is down, so a drag ends wherever it is let go.
            if (message == WM_LBUTTONDOWN || message == WM_MBUTTONDOWN) SetCapture(window);
            if (message == WM_LBUTTONUP || message == WM_MBUTTONUP) ReleaseCapture();
            if (self)
                self->push({message == WM_MOUSEMOVE     ? Event::Type::kMove
                            : message == WM_LBUTTONDOWN ? Event::Type::kClick
                            : message == WM_LBUTTONUP   ? Event::Type::kRelease
                            : message == WM_RBUTTONUP   ? Event::Type::kRightRelease
                            : message == WM_MBUTTONDOWN ? Event::Type::kMiddleClick
                            : message == WM_MBUTTONUP   ? Event::Type::kMiddleRelease
                                                        : Event::Type::kRightClick,
                            GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam), 0});
            return 0;
        case WM_MOUSEWHEEL:
            if (self) self->push({Event::Type::kWheel, 0, 0, GET_WHEEL_DELTA_WPARAM(wparam)});
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lparam) != HTCLIENT || (self && self->pointer_shown()))
                return DefWindowProcW(window, message, wparam, lparam);
            SetCursor(nullptr);
            return TRUE;
        case WM_ERASEBKGND:
            return 1;  // the renderer covers the whole client area
        case WM_PAINT:
            ValidateRect(window, nullptr);  // the main loop draws
            return 0;
        default:
            return DefWindowProcW(window, message, wparam, lparam);
    }
}

}  // namespace

bool background_mode() {
    return re::background_mode("ROBORUMBLE_BACKGROUND");
}

Window::Window(const std::string& title, int width, int height, bool) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW type = {};
    type.lpfnWndProc = procedure;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    type.lpszClassName = kClass;
    RegisterClassW(&type);  // fails harmlessly the second time

    const bool hidden = background_mode();
    const POINT origin = {0, 0};
    const RECT frame = centred(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), width, height);
    // Created off screen in background mode: Windows may replace the first ShowWindow with the caller's request.
    handle_ = CreateWindowExW(0, kClass, wide(title).c_str(), WS_OVERLAPPEDWINDOW,
                              hidden ? re::kBackgroundPos : frame.left, hidden ? re::kBackgroundPos : frame.top,
                              frame.right - frame.left, frame.bottom - frame.top, nullptr, nullptr, instance, nullptr);
    if (!handle_) throw std::runtime_error("cannot create the window");
    SetWindowLongPtrW(handle_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    if (hidden)
        SetWindowPos(handle_, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
        ShowWindow(handle_, SW_SHOWNORMAL);
}

Window::~Window() {
    confine_pointer(false);
    if (IsWindow(handle_)) DestroyWindow(handle_);
}

int Window::fitting_scale(int width, int height) {
    RECT work = {}, frame = {0, 0, 0, 0};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    return whole_scale(work.right - work.left - (frame.right - frame.left),
                       work.bottom - work.top - (frame.bottom - frame.top), width, height);
}

re::WindowMode Window::mode() const {
    return mode_;
}

void Window::toggle_fullscreen() {
    set_mode(mode_ == re::WindowMode::Windowed ? re::WindowMode::Borderless : re::WindowMode::Windowed);
    mode_changed_ = true;
}

bool Window::take_mode_changed() {
    return std::exchange(mode_changed_, false);
}

void Window::set_mode(re::WindowMode mode) {
    if (mode != re::WindowMode::Windowed) mode = re::WindowMode::Borderless;
    if (mode == mode_) return;
    mode_ = mode;
    if (background_mode()) return;  // unattended runs take no screen
    if (mode == re::WindowMode::Windowed) {
        SetWindowLongW(handle_, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(handle_, HWND_NOTOPMOST, restore_x_, restore_y_, restore_width_, restore_height_,
                     SWP_FRAMECHANGED);
        return;
    }
    if (IsZoomed(handle_)) ShowWindow(handle_, SW_RESTORE);
    RECT window = {};
    GetWindowRect(handle_, &window);
    restore_x_ = window.left, restore_y_ = window.top;
    restore_width_ = window.right - window.left, restore_height_ = window.bottom - window.top;
    MONITORINFO info = {};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(handle_, MONITOR_DEFAULTTONEAREST), &info);
    const RECT& screen = info.rcMonitor;
    SetWindowLongW(handle_, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(handle_, HWND_TOP, screen.left, screen.top, screen.right - screen.left, screen.bottom - screen.top,
                 SWP_FRAMECHANGED);
}

void Window::set_client_size(int width, int height) {
    const RECT frame = centred(MonitorFromWindow(handle_, MONITOR_DEFAULTTONEAREST), width, height);
    if (mode_ == re::WindowMode::Borderless && !background_mode()) {
        restore_x_ = frame.left, restore_y_ = frame.top;
        restore_width_ = frame.right - frame.left, restore_height_ = frame.bottom - frame.top;
        return;
    }
    SetWindowPos(handle_, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | (background_mode() ? SWP_NOMOVE : 0));
}

void Window::confine_pointer(bool on) {
    on = on && !background_mode() && GetForegroundWindow() == handle_;
    if (on) {
        RECT client = {};
        GetClientRect(handle_, &client);
        MapWindowPoints(handle_, nullptr, reinterpret_cast<POINT*>(&client), 2);
        ClipCursor(&client);
    } else if (confined_) {
        ClipCursor(nullptr);
    }
    confined_ = on;
}

bool Window::pump() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return IsWindow(handle_) != FALSE;
}

void Window::size(int& width, int& height) const {
    RECT client = {};
    GetClientRect(handle_, &client);
    width = client.right;
    height = client.bottom;
}

void Window::wait(int milliseconds) {
    MsgWaitForMultipleObjects(0, nullptr, FALSE, static_cast<DWORD>(milliseconds), QS_ALLINPUT);
}

void show_pixels(HWND__* window, const Image& frame) {
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = frame.width;
    info.bmiHeader.biHeight = -frame.height;  // top down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    const HDC dc = GetDC(window);
    SetDIBitsToDevice(dc, 0, 0, frame.width, frame.height, 0, 0, 0, frame.height, frame.pixels.data(), &info,
                      DIB_RGB_COLORS);
    ReleaseDC(window, dc);
}

void show_error(const std::string& what) {
    // what may name a file, so in UTF-8.
    MessageBoxW(nullptr, wide(what).c_str(), L"re-roborumble", MB_OK | MB_ICONERROR);
}

}  // namespace rr
