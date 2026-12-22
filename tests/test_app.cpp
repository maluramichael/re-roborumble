#include <windows.h>

#include <mmsystem.h>

#include <string>
#include <vector>

#include "assets/pak.h"
#include "options.h"
#include "platform/sound.h"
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

RE_TEST(wav_chunks) {
    const auto file = [](const std::string& text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    const std::string format("fmt \x10\0\0\0\x01\0\x01\0\x22\x56\0\0\x44\xac\0\0\x02\0\x10\0", 24);
    const std::vector<uint8_t> wav =
        file(std::string("RIFF\0\0\0\0WAVE", 12) + "LIST" + std::string("\x01\0\0\0x\0", 6) + format + "data" +
             std::string("\x02\0\0\0ab", 6));
    const rr::Sample sample = rr::parse_wav(wav);
    check(sample.format_size == 16 && sample.size == 2 && sample.data && *sample.data == 'a', "format and samples");
    check(rr::parse_wav(std::vector<uint8_t>(wav.begin(), wav.end() - 1)).data == nullptr, "cut short");
    check(rr::parse_wav(file("no wave")).data == nullptr, "no wave");
    // Two samples of silence, more often than there are voices. A machine without sound has nothing to open.
    std::vector<uint8_t> silence = wav;
    silence[silence.size() - 2] = silence.back() = 0;
    rr::Voices voices;
    bool played = true;
    for (int n = 0; n < 10; ++n) played &= voices.play(silence);
    check(played || waveOutGetNumDevs() == 0, "ten sounds on eight voices");
    check(!voices.play(file("no wave")), "what is no wave is not played");
}

// Nothing is played here: the voices are only fed what the parser accepts.
RE_TEST_DATA(weapon_sounds_parse) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const char* name : {"wa-chain", "wa-rockt", "wa-heat", "wa-mine2", "wa-oiler", "magnetic", "wb-laser",
                             "wb-pulse", "wb-erasr", "buzzer"}) {
        const std::vector<uint8_t> data = paks.read(std::string("wav/") + name + ".wav");
        check(rr::parse_wav(data).size > 0, name);
    }
}

RE_TEST(app_options) {
    rr::Options options;
    check(rr::parse_options({L"-data", L"x", L"-renderer", L"gdi", L"-shot", L"a.png"}, options).empty(), "parses");
    check(options.data == L"x" && options.backend == rr::Backend::kGdi && options.background, "-shot runs hidden");
    check(!rr::parse_options({L"-renderer", L"x"}, options).empty(), "unknown renderer");
    check(!rr::parse_options({L"-data"}, options).empty(), "missing value");
    check(!rr::parse_options({L"-nope"}, options).empty(), "unknown switch");
    check(!options.skip_intro && rr::parse_options({L"-skipintro"}, options).empty() && options.skip_intro,
          "-skipintro");
}

RE_TEST(app_setting_skip_intro) {
    const std::wstring ini = rr::test::temp_folder(L"ini") + L"\\roborumble.ini";
    DeleteFileW(ini.c_str());
    const auto text = [&] {
        const std::vector<uint8_t> data = rr::test::read_file(ini);
        return std::string(data.begin(), data.end());
    };
    check(rr::skip_intro_setting(ini), "on by default");
    check(text().find("skip_intro = 1") != std::string::npos, "and written down");
    const std::string off = "skip_intro_more = 1\nother=7\n  skip_intro=0";
    rr::test::write_file(ini, {off.begin(), off.end()});
    check(!rr::skip_intro_setting(ini), "0 is off");
    check(text() == off, "a file that says it stays as it was");
    const std::string without = "other=7";
    rr::test::write_file(ini, {without.begin(), without.end()});
    check(rr::skip_intro_setting(ini) && text().rfind("other=7", 0) == 0, "other lines stay");
    check(rr::skip_intro_setting(ini), "and what was added is read back");
    rr::set_ini_number(ini, "last_side", 2);
    rr::set_ini_number(ini, "last_side", 1);
    check(rr::ini_number(ini, "last_side") == 1 && text() == "other=7\nskip_intro = 1\nlast_side = 1\n",
          "a number is replaced in place");
    check(!rr::ini_number(ini, "last"), "half a key is no key");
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
        const int code = run_game(L"-data \"" + rr::test::widen(game_dir) + L"\" -skipintro -renderer " + renderer +
                                  L" -shot \"" + png + L"\"");
        check(code == 0, "-shot exits with 0, got " + std::to_string(code));
        const std::vector<uint8_t> data = rr::test::read_file(png);
        check(data.size() > 640 * 480, "a 640x480 picture");
        if (first.empty())
            first = data;
        else
            check(data == first, "both renderers give the same picture");
    }
}

// Starts the game hidden, sends it the clicks once its window has been up for wait milliseconds, and returns its exit
// code; -1 if it did not end by itself.
int click_to_quit(const std::wstring& args, const std::vector<POINT>& clicks, DWORD wait) {
    // As aware of the DPI as the game: otherwise Windows rescales the positions on their way to it.
    if (const auto aware = GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"))
        reinterpret_cast<BOOL(WINAPI*)()>(aware)();
    const std::wstring exe = rr::test::exe_folder() + L"\\roborumble.exe";
    std::wstring command = L"\"" + exe + L"\" -background " + args;
    STARTUPINFOW startup = {sizeof(startup)};
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup,
                        &process)) {
        check(false, "the game starts");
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
    check(window != nullptr, "its window");
    Sleep(wait);
    for (const POINT& at : clicks)
        if (window) PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(at.x, at.y));
    DWORD code = static_cast<DWORD>(-1);
    if (WaitForSingleObject(process.hProcess, 30000) == WAIT_OBJECT_0)
        GetExitCodeProcess(process.hProcess, &code);
    else
        TerminateProcess(process.hProcess, 1);  // our own child
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(code);
}

// From the main menu: "Spiel verlassen", the question, "Ja.", goodbye.
const std::vector<POINT> kQuit = {{300, 171}, {200, 250}, {300, 145}, {200, 250}};

// The clicks of a first start up to the main menu: a click each ends the logos and the intro (without films there is
// nothing to end), the eight sentences of the president, the Red Star leader, the button of Zuom IV, the greeting.
std::vector<POINT> first_start(bool films) {
    std::vector<POINT> clicks(films ? 10 : 8, {320, 440});
    for (const POINT& at : {POINT{530, 130}, {360, 435}, {200, 250}}) clicks.push_back(at);
    return clicks;
}

RE_TEST_DATA(app_clicks_to_quit) {
    const std::wstring film = rr::find_pak_folder(rr::test::widen(game_dir)) + L"/../PAK2/topware.avi";
    std::vector<POINT> clicks = first_start(GetFileAttributesW(film.c_str()) != INVALID_FILE_ATTRIBUTES);
    clicks.insert(clicks.end(), kQuit.begin(), kQuit.end());
    const int code = click_to_quit(L"-data \"" + rr::test::widen(game_dir) + L"\"", clicks, 0);
    check(code == 0, "the game ends itself with 0, got " + std::to_string(code));
}

// The first start asks for a side and remembers it; every later one opens the doors on the main menu.
RE_TEST_DATA(app_normal_launch_lands_on_the_main_menu) {
    const std::wstring ini = rr::test::temp_folder(L"launch") + L"\\roborumble.ini";
    DeleteFileW(ini.c_str());
    const std::wstring args = L"-data \"" + rr::test::widen(game_dir) + L"\" -skipintro -ini \"" + ini + L"\"";
    std::vector<POINT> clicks = first_start(false);
    clicks.insert(clicks.end(), kQuit.begin(), kQuit.end());
    int code = click_to_quit(args, clicks, 0);
    check(code == 0, "the first start, got " + std::to_string(code));
    check(rr::ini_number(ini, "last_side") == 1, "Red Star is remembered");
    // The doors take a quarter of a second and take no clicks.
    code = click_to_quit(args, kQuit, 1500);
    check(code == 0, "the second start is in the main menu, got " + std::to_string(code));
}

RE_TEST_DATA(app_starts_and_quits) {
    check(run_game(L"-data \"" + rr::test::widen(game_dir) + L"\" -quit 30") == 0, "30 frames, exit code 0");
}
