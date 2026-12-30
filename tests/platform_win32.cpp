// The parts of support.h that need the system: Windows.
#include <windows.h>

#include <d3d9.h>

#include <cstdio>
#include <filesystem>

#include "re/file.h"
#include "re/test.h"
#include "support.h"

namespace rr::test {
namespace {

// A test runs next to builds and games, at BelowNormal priority: a start of a second has taken more than 80 s.
constexpr DWORD kPatience = 5 * 60 * 1000;

std::wstring wide(const std::string& utf8) {
    return std::filesystem::u8path(utf8).wstring();
}

// A started program in a job of its own, so that what it starts (the launcher the game) can be ended with it.
struct Child {
    PROCESS_INFORMATION process = {};
    HANDLE job = nullptr;
    std::string name;
    DWORD started = 0;
};

std::string beside_test(const std::string& name) {
    return exe_folder() + "\\" + name + ".exe";
}

// A program with these arguments, each in quotes; name is what the output calls it.
bool start(const std::vector<std::string>& args, Child& child, const std::string& name = "roborumble",
           const std::string& path = {}) {
    const std::wstring exe = wide(path.empty() ? beside_test(name) : path);
    std::wstring command = L"\"" + exe + L"\"";
    for (const std::string& arg : args) command += L" \"" + wide(arg) + L"\"";
    STARTUPINFOW startup = {sizeof(startup)};
    child.name = name;
    child.started = GetTickCount();
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr,
                        &startup, &child.process))
        return false;
    child.job = CreateJobObjectW(nullptr, nullptr);
    AssignProcessToJobObject(child.job, child.process.hProcess);
    ResumeThread(child.process.hThread);
    return true;
}

// Waits for the program to end; -1 and ended by us if it does not.
int finish(const Child& child) {
    const HANDLE process = child.process.hProcess;
    const bool ended = WaitForSingleObject(process, kPatience) == WAIT_OBJECT_0;
    DWORD code = static_cast<DWORD>(-1);
    if (ended) {
        GetExitCodeProcess(process, &code);
    } else {
        TerminateJobObject(child.job, 1);
        TerminateProcess(process, 1);  // our own child, if the job did not take it
        WaitForSingleObject(process, 5000);
    }
    std::printf("     %s (PID %lu): %s %d after %.1f s\n", child.name.c_str(), child.process.dwProcessId,
                ended ? "exit code" : "did not end, stopped by the test:", static_cast<int>(code),
                (GetTickCount() - child.started) / 1000.0);
    CloseHandle(child.job);
    CloseHandle(child.process.hThread);
    CloseHandle(process);
    return static_cast<int>(code);
}

// The window of the started game; null if it ends or does not show one.
HWND window_of(const Child& child) {
    HWND window = nullptr;
    while (!window && GetTickCount() - child.started < kPatience &&
           WaitForSingleObject(child.process.hProcess, 10) == WAIT_TIMEOUT) {
        for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"anvil_window", nullptr)) != nullptr;) {
            DWORD owner = 0;
            GetWindowThreadProcessId(w, &owner);
            if (owner == child.process.dwProcessId) window = w;
        }
    }
    return window;
}

// Waits until the log of the programs next to the test holds `line` that many times; false if the game ends first.
bool logged(const Child& child, const std::string& line, int times) {
    const DWORD from = GetTickCount();
    for (;;) {
        const std::vector<uint8_t> data = read_file(exe_folder() + "\\roborumble.log");
        const std::string text(data.begin(), data.end());
        int found = 0;
        for (size_t at = text.find(line); at != std::string::npos; at = text.find(line, at + 1)) ++found;
        if (found >= times) return true;
        if (GetTickCount() - from > 60 * 1000 || WaitForSingleObject(child.process.hProcess, 20) != WAIT_TIMEOUT)
            return false;
    }
}

}  // namespace

std::string path_of_argument(const std::string& argument) {
    return re::from_ansi(argument);
}

std::string temp_folder(const char* name) {
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::string folder = std::filesystem::path(temp).u8string() + name;
    make_folder(folder);
    return folder;
}

bool card_expected() {
    return true;
}

// The runners of the CI draw with WARP, the software driver of Microsoft.
bool drawn_by_software_driver() {
    const HMODULE library = LoadLibraryW(L"d3d9.dll");
    if (!library) return false;
    const auto create = reinterpret_cast<IDirect3D9*(WINAPI*)(UINT)>(GetProcAddress(library, "Direct3DCreate9"));
    IDirect3D9* d3d = create ? create(D3D_SDK_VERSION) : nullptr;
    D3DADAPTER_IDENTIFIER9 adapter = {};
    if (d3d) {
        d3d->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &adapter);
        d3d->Release();
    }
    FreeLibrary(library);
    return adapter.VendorId == 0x1414;
}

std::unique_ptr<Renderer> other_renderer(Window* window) {
    return make_card_renderer(window);
}

int run_program(const std::string& name, const std::vector<std::string>& args) {
    Child child;
    return start(args, child, name) ? finish(child) : -1;
}

int run_exe(const std::string& path, const std::vector<std::string>& args) {
    Child child;
    return start(args, child, std::filesystem::u8path(path).filename().u8string(), path) ? finish(child) : -1;
}

int run_game(const std::vector<std::string>& args) {
    return run_program("roborumble", args);
}

int click_to_quit(const std::vector<std::string>& args, const std::vector<Click>& clicks, int wait) {
    // As aware of the DPI as the game: otherwise Windows rescales the positions on their way to it.
    if (const auto aware = GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"))
        reinterpret_cast<BOOL(WINAPI*)()>(aware)();
    std::vector<std::string> hidden = args;
    hidden.insert(hidden.begin(), "-background");
    Child child;
    if (!start(hidden, child)) {
        re::test::check(false, "the game starts");
        return -1;
    }
    const HWND window = window_of(child);
    re::test::check(window != nullptr, "its window");
    Sleep(static_cast<DWORD>(wait));
    for (const Click& at : clicks)
        if (window) PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(at.x, at.y));
    return finish(child);
}

int press_to_quit(const std::vector<std::string>& args, const std::vector<Stroke>& strokes) {
    std::vector<std::string> hidden = args;
    hidden.insert(hidden.begin(), "-background");
    Child child;
    if (!start(hidden, child)) {
        re::test::check(false, "the game starts");
        return -1;
    }
    const HWND window = window_of(child);
    re::test::check(window != nullptr, "its window");
    for (const Stroke& stroke : strokes) {
        if (!window) break;
        const bool system = stroke.key == VK_F10;
        if (stroke.ctrl) PostMessageW(window, WM_KEYDOWN, VK_CONTROL, 0);
        PostMessageW(window, system ? WM_SYSKEYDOWN : WM_KEYDOWN, static_cast<WPARAM>(stroke.key), 0);
        PostMessageW(window, system ? WM_SYSKEYUP : WM_KEYUP, static_cast<WPARAM>(stroke.key), 0);
        if (stroke.ctrl) PostMessageW(window, WM_KEYUP, VK_CONTROL, 0);
        if (stroke.logged.empty() || logged(child, stroke.logged, stroke.times)) continue;
        re::test::check(false, "the log says: " + stroke.logged);
        break;
    }
    if (window) PostMessageW(window, WM_CLOSE, 0, 0);
    return finish(child);
}

}  // namespace rr::test
