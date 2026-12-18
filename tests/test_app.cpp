#include <windows.h>

#include <string>
#include <vector>

#include "options.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

// Runs roborumble.exe next to the test program; -1 if it cannot start or hangs.
int run_game(const std::wstring& args) {
    const std::wstring exe = rr::test::exe_folder() + L"\\roborumble.exe";
    std::wstring command = L"\"" + exe + L"\" " + args;
    STARTUPINFOW startup = {sizeof(startup)};
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
        return -1;
    DWORD code = static_cast<DWORD>(-1);
    if (WaitForSingleObject(process.hProcess, 60000) == WAIT_OBJECT_0)
        GetExitCodeProcess(process.hProcess, &code);
    else
        TerminateProcess(process.hProcess, 1);  // our own child
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(code);
}

}  // namespace

RE_TEST(app_options) {
    rr::Options options;
    check(rr::parse_options({L"-data", L"x", L"-renderer", L"gdi", L"-shot", L"a.png"}, options).empty(), "parses");
    check(options.data == L"x" && options.backend == rr::Backend::kGdi && options.background, "-shot runs hidden");
    check(!rr::parse_options({L"-renderer", L"x"}, options).empty(), "unknown renderer");
    check(!rr::parse_options({L"-data"}, options).empty(), "missing value");
    check(!rr::parse_options({L"-nope"}, options).empty(), "unknown switch");
}

RE_TEST(app_reports_missing_data) {
    check(run_game(L"-background -data \"" + rr::test::temp_folder(L"no-data") + L"\"") == 3, "exit code 3");
}

RE_TEST_DATA(app_shot_same_in_both_renderers) {
    const std::wstring folder = rr::test::temp_folder(L"shot");
    std::vector<uint8_t> first;
    for (const std::wstring renderer : {L"d3d9", L"gdi"}) {
        const std::wstring png = folder + L"\\" + renderer + L".png";
        DeleteFileW(png.c_str());
        const int code = run_game(L"-data \"" + rr::test::widen(game_dir) + L"\" -renderer " + renderer + L" -shot \"" +
                                  png + L"\"");
        check(code == 0, "-shot exits with 0, got " + std::to_string(code));
        const std::vector<uint8_t> data = rr::test::read_file(png);
        check(data.size() > 640 * 480, "a 640x480 picture");
        if (first.empty())
            first = data;
        else
            check(data == first, "both renderers give the same picture");
    }
}

// Clicks sent to the hidden window, through to "Spiel verlassen".
RE_TEST_DATA(app_clicks_to_quit) {
    // As aware of the DPI as the game: otherwise Windows rescales the positions on their way to it.
    if (const auto aware = GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"))
        reinterpret_cast<BOOL(WINAPI*)()>(aware)();
    const std::wstring exe = rr::test::exe_folder() + L"\\roborumble.exe";
    std::wstring command = L"\"" + exe + L"\" -background -data \"" + rr::test::widen(game_dir) + L"\"";
    STARTUPINFOW startup = {sizeof(startup)};
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup,
                        &process)) {
        check(false, "the game starts");
        return;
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
    check(window != nullptr, "its window");
    // The eight sentences of the president, the Red Star leader, the button of Zuom IV; then greeting, "Spiel
    // verlassen", the question, "Ja.", goodbye.
    std::vector<POINT> clicks(8, {320, 440});
    for (const POINT& at : {POINT{530, 130}, {360, 435}, {200, 250}, {300, 171}, {200, 250}, {300, 145}, {200, 250}})
        clicks.push_back(at);
    for (const POINT& at : clicks)
        if (window) PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(at.x, at.y));
    DWORD code = static_cast<DWORD>(-1);
    if (WaitForSingleObject(process.hProcess, 30000) == WAIT_OBJECT_0)
        GetExitCodeProcess(process.hProcess, &code);
    else
        TerminateProcess(process.hProcess, 1);  // our own child
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    check(code == 0, "the game ends itself with 0, got " + std::to_string(static_cast<int>(code)));
}

RE_TEST_DATA(app_starts_and_quits) {
    check(run_game(L"-data \"" + rr::test::widen(game_dir) + L"\" -quit 30") == 0, "30 frames, exit code 0");
}
