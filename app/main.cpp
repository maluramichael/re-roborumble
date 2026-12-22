// roborumble [-data <folder>] [-renderer d3d9|gdi|auto] [-shot <png>] [-quit <frames>] [-background] [-skipintro]
//            [-ini <file>]
// Without switches: a window, game data from the folder of the program. Exit codes: 1 error, 2 bad switches,
// 3 no game data. Errors also go to roborumble.log next to the program.
#include <windows.h>

#include <mmsystem.h>
#include <shellapi.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "gfx/png.h"
#include "gfx/renderer.h"
#include "options.h"
#include "platform/sound.h"
#include "platform/window.h"
#include "re/log.h"
#include "re/scale.h"

namespace {

std::wstring program_folder() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full = path;
    return full.substr(0, full.find_last_of(L"\\/"));
}

// anvil opens the file with the ANSI code page.
void open_log() {
    const std::wstring path = program_folder() + L"\\roborumble.log";
    char narrow[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, path.c_str(), -1, narrow, sizeof(narrow) - 1, nullptr, nullptr);
    re::log_open(narrow);
}

int fail(int code, const std::string& what) {
    re::log_line("error: %s", what.c_str());
    if (!rr::background_mode()) MessageBoxA(nullptr, what.c_str(), "re-roborumble", MB_OK | MB_ICONERROR);
    return code;
}

// Sounds play over each other. Silent in background mode.
void play(const rr::PakSet& paks, const std::vector<std::string>& sounds) {
    static std::map<std::string, std::vector<uint8_t>> loaded;  // a voice reads the memory while it plays
    static rr::Voices voices;                                   // after the samples: it closes first
    if (rr::background_mode()) return;
    for (const std::string& name : sounds) {
        if (!paks.contains(name)) continue;
        std::vector<uint8_t>& data = loaded[name];
        if (data.empty()) data = paks.read(name);
        voices.play(data);
    }
}

// The sound of a film, in place of whatever plays; an empty one stops it. Silent in background mode.
void play_film(std::vector<uint8_t> wav) {
    static std::vector<uint8_t> playing;  // PlaySound reads the memory while it plays
    if (rr::background_mode()) return;
    PlaySoundA(nullptr, nullptr, 0);
    playing = std::move(wav);
    if (!playing.empty())
        PlaySoundA(reinterpret_cast<LPCSTR>(playing.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

// The films, the menu and the missions, at the largest whole scale that fits.
int run(const rr::Options& options) {
    const std::wstring folder = rr::find_pak_folder(options.data.empty() ? program_folder() : options.data);
    if (folder.empty())
        return fail(3, "Game data not found. Put roborumble.exe into the Robo Rumble folder or pass -data <folder>.");
    const rr::PakSet paks(folder);

    rr::Window window(L"Robo Rumble (re-roborumble)", rr::Menu::kWidth, rr::Menu::kHeight);
    std::unique_ptr<rr::Renderer> renderer;
    if (options.backend != rr::Backend::kGdi) renderer = rr::make_d3d9_renderer(window.handle());
    if (!renderer) {
        if (options.backend == rr::Backend::kD3d9) return fail(1, "Direct3D 9 is not available.");
        renderer = rr::make_soft_renderer(window.handle());
    }
    re::log_line("renderer %s, %zu archives", renderer->name(), paks.archive_count());
    std::srand(GetTickCount());  // the fact the advisor tells
    // Unattended runs take the films as the original does, start as the first time and read no settings, unless
    // -ini names a file.
    const std::wstring ini = !options.ini.empty()    ? options.ini
                             : rr::background_mode() ? std::wstring()
                                                     : program_folder() + L"\\roborumble.ini";
    const bool skip = options.skip_intro || (!ini.empty() && rr::skip_intro_setting(ini));
    int last_side = ini.empty() ? 0 : rr::ini_number(ini, "last_side").value_or(0);
    rr::Game game(paks, *renderer, program_folder(), skip ? std::wstring() : folder + L"/../PAK2", last_side);
    const bool shot = !options.shot.empty();
    double due = 0;  // frames not run yet

    // One millisecond for the waits below and a clock that does not tick in steps of 15.6 ms (that made the camera
    // move in jerks: now 0, now 2 frames at once).
    struct Period {
        Period() { timeBeginPeriod(1); }
        ~Period() { timeEndPeriod(1); }
    } period;
    auto before = std::chrono::steady_clock::now();
    for (int frame = 1; window.pump() && !game.quit(); ++frame) {
        int width = 0, height = 0;
        window.size(width, height);
        const re::Fit view = re::fit(width, height, rr::Menu::kWidth, rr::Menu::kHeight, true, 0, false);
        for (rr::Event event : window.take_events()) {
            // Into the 640x480 of the game; a pointer that left the window stays at -1, -1.
            const bool outside = event.type == rr::Event::Type::kMove && event.x < 0;
            event.x = outside ? -1 : static_cast<int>(std::floor(view.to_virtual_x(static_cast<float>(event.x))));
            event.y = outside ? -1 : static_cast<int>(std::floor(view.to_virtual_y(static_cast<float>(event.y))));
            game.input(event);
        }
        const auto started = std::chrono::steady_clock::now();
        // A stall does not make the camera jump: at most a quarter of a second is caught up.
        due = std::min(due + std::chrono::duration<double>(started - before).count() * rr::kFramesPerSecond,
                       rr::kFramesPerSecond / 4.0);
        before = started;
        while (due >= 1) {
            if (!shot) game.frame();  // a screenshot shows the first picture
            due -= 1;
        }
        if (!ini.empty() && game.menu().last_side() != last_side) {
            last_side = game.menu().last_side();
            rr::set_ini_number(ini, "last_side", last_side);
        }
        window.show_pointer(game.system_pointer());
        play(paks, game.take_sounds());
        if (auto wav = game.take_film_sound()) play_film(std::move(*wav));
        for (const std::string& what : game.take_unbuilt()) re::log_line("not built yet: %s", what.c_str());

        if (renderer->begin_frame(width, height, 0)) {
            game.draw(view.x, view.y, view.scale);
            rr::Image readback;
            const bool shown = renderer->end_frame(shot ? &readback : nullptr);
            if (shot) {
                if (!shown) return fail(1, "cannot read the frame back");
                return rr::write_png(options.shot, readback) ? 0 : fail(1, "cannot write the screenshot");
            }
        }
        if (frame == options.quit_after) break;
        if (shot && frame > 100) return fail(1, "no frame to capture");
        // Up to one frame (16 ms) from the start of this one, less what it took. A picture that waited for the screen
        // (Present with vertical sync) or took long is followed by the next one at once.
        const auto spent =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, static_cast<DWORD>(std::max<long long>(0, 16 - spent.count())),
                                  QS_ALLINPUT);
    }
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    // SetProcessDPIAware arrived with Vista: fetch it if it is there.
    if (const auto aware = GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"))
        reinterpret_cast<BOOL(WINAPI*)()>(aware)();
    int count = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!argv) return 1;
    const std::vector<std::wstring> args(argv + 1, argv + count);
    LocalFree(reinterpret_cast<HLOCAL>(argv));

    open_log();
    rr::Options options;
    const std::string bad = rr::parse_options(args, options);
    if (options.background) _putenv_s("ROBORUMBLE_BACKGROUND", "1");
    if (!bad.empty()) return fail(2, bad);
    try {
        return run(options);
    } catch (const std::exception& error) {
        return fail(1, error.what());
    }
}
