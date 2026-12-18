// Stands in for the game in tools/test_oracle_guard.py and does, on purpose, what the guard must stop.
// ORACLE_PROBE: idle, window (on the visible desktop, never shown) or sound (loads the driver, plays nothing).
#include <windows.h>

#include <cstdlib>
#include <cstring>

int main() {
    const char* mode = std::getenv("ORACLE_PROBE");
    if (!mode) return 2;
    if (std::strcmp(mode, "window") == 0) {
        HDESK visible = OpenDesktopA("Default", 0, FALSE, GENERIC_ALL);
        if (!visible || !SetThreadDesktop(visible)) return 2;
        // Without WS_VISIBLE and off the screen: nothing to see, but a window the guard finds.
        if (!CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "STATIC", "", WS_POPUP, -32000, -32000, 0, 0, nullptr,
                             nullptr, nullptr, nullptr))
            return 2;
    } else if (std::strcmp(mode, "sound") == 0) {
        if (!LoadLibraryA("wdmaud.drv")) return 2;
    }
    Sleep(2000);
    return 0;
}
