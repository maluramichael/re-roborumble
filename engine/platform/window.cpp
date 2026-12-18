#include "platform/window.h"

#include <windows.h>

#include <stdexcept>

#include "re/background.h"

namespace rr {
namespace {

constexpr wchar_t kClass[] = L"re-roborumble";

LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE) DestroyWindow(window);
            return 0;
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

}  // namespace rr
