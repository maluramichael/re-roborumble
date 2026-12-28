#include "platform/window.h"

#include <windows.h>

#include <windowsx.h>

#include <stdexcept>

#include "re/background.h"

namespace rr {
namespace {

constexpr wchar_t kClass[] = L"re-roborumble";

LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    Window* self = reinterpret_cast<Window*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
        // F10, the key of the internal menu, comes as a system key. Handed on it would open the window's own menu,
        // which then takes the arrows.
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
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
        case WM_KILLFOCUS:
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
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            // The window keeps the mouse while the left button is down, so a drag ends wherever it is let go.
            if (message == WM_LBUTTONDOWN) SetCapture(window);
            if (message == WM_LBUTTONUP) ReleaseCapture();
            if (self)
                self->push({message == WM_MOUSEMOVE     ? Event::Type::kMove
                            : message == WM_LBUTTONDOWN ? Event::Type::kClick
                            : message == WM_LBUTTONUP   ? Event::Type::kRelease
                            : message == WM_RBUTTONUP   ? Event::Type::kRightRelease
                                                        : Event::Type::kRightClick,
                            GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam), 0});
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

Window::Window(const std::wstring& title, int width, int height) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW type = {};
    type.lpfnWndProc = procedure;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    type.lpszClassName = kClass;
    RegisterClassW(&type);  // fails harmlessly the second time

    RECT frame = {0, 0, width, height};
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    const bool hidden = background_mode();
    // Created off screen in background mode: Windows may replace the first ShowWindow with the caller's request.
    const int at = hidden ? re::kBackgroundPos : CW_USEDEFAULT;
    handle_ = CreateWindowExW(0, kClass, title.c_str(), WS_OVERLAPPEDWINDOW, at, at, frame.right - frame.left,
                              frame.bottom - frame.top, nullptr, nullptr, instance, nullptr);
    if (!handle_) throw std::runtime_error("cannot create the window");
    SetWindowLongPtrW(handle_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    if (hidden)
        SetWindowPos(handle_, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
        ShowWindow(handle_, SW_SHOWNORMAL);
}

Window::~Window() {
    if (IsWindow(handle_)) DestroyWindow(handle_);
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
    MessageBoxA(nullptr, what.c_str(), "re-roborumble", MB_OK | MB_ICONERROR);
}

}  // namespace rr
