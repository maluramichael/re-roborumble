// The parts of support.h that need the system: Windows.
#include <windows.h>

#include "re/test.h"
#include "support.h"

namespace rr::test {
namespace {

// The game or another program next to the test with these arguments, each in quotes.
bool start(const std::vector<std::wstring>& args, PROCESS_INFORMATION& process,
           const std::wstring& name = L"roborumble") {
    const std::wstring exe = exe_folder() + L"\\" + name + L".exe";
    std::wstring command = L"\"" + exe + L"\"";
    for (const std::wstring& arg : args) command += L" \"" + arg + L"\"";
    STARTUPINFOW startup = {sizeof(startup)};
    return CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup,
                          &process) != FALSE;
}

int finish(const PROCESS_INFORMATION& process, DWORD milliseconds) {
    DWORD code = static_cast<DWORD>(-1);
    if (WaitForSingleObject(process.hProcess, milliseconds) == WAIT_OBJECT_0)
        GetExitCodeProcess(process.hProcess, &code);
    else
        TerminateProcess(process.hProcess, 1);  // our own child
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(code);
}

}  // namespace

std::wstring temp_folder(const wchar_t* name) {
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::wstring folder = std::wstring(temp) + name;
    make_folder(folder);
    return folder;
}

void make_folder(const std::wstring& folder) {
    CreateDirectoryW(folder.c_str(), nullptr);
}

void remove_file(const std::wstring& path) {
    DeleteFileW(path.c_str());
}

std::unique_ptr<Renderer> other_renderer(HWND__* window) {
    return make_d3d9_renderer(window);
}

int run_program(const std::wstring& name, const std::vector<std::wstring>& args) {
    PROCESS_INFORMATION process = {};
    return start(args, process, name) ? finish(process, 60000) : -1;
}

int run_game(const std::vector<std::wstring>& args) {
    return run_program(L"roborumble", args);
}

int click_to_quit(const std::vector<std::wstring>& args, const std::vector<Click>& clicks, int wait) {
    // As aware of the DPI as the game: otherwise Windows rescales the positions on their way to it.
    if (const auto aware = GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"))
        reinterpret_cast<BOOL(WINAPI*)()>(aware)();
    std::vector<std::wstring> hidden = args;
    hidden.insert(hidden.begin(), L"-background");
    PROCESS_INFORMATION process = {};
    if (!start(hidden, process)) {
        re::test::check(false, "the game starts");
        return -1;
    }
    HWND window = nullptr;
    for (int i = 0; i < 1000 && !window; ++i) {
        for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"re-roborumble", nullptr)) != nullptr;) {
            DWORD owner = 0;
            GetWindowThreadProcessId(w, &owner);
            if (owner == process.dwProcessId) window = w;
        }
        Sleep(10);
    }
    re::test::check(window != nullptr, "its window");
    Sleep(static_cast<DWORD>(wait));
    for (const Click& at : clicks)
        if (window) PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(at.x, at.y));
    return finish(process, 30000);
}

}  // namespace rr::test
