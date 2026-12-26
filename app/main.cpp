// roborumble [-data <folder>] [-renderer d3d9|gdi|auto] [-shot <png>] [-quit <frames>] [-background] [-skipintro]
//            [-ini <file>] [-showcase-record <mp4> [-showcase-speed <n>] [-showcase-nomusic]]
// F10 (menu_key in roborumble.ini) opens the settings, with cheats = 1 also a teleporter (game/internal_menu.h).
// Without switches: a window, game data from the folder of the program. Exit codes: 1 error, 2 bad switches,
// 3 no game data. Errors also go to roborumble.log next to the program.
#ifdef _WIN32
#include <windows.h>

#include <mmsystem.h>
#include <shellapi.h>
#endif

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
#include "platform/files.h"
#include "platform/sound.h"
#include "platform/window.h"
#include "re/log.h"
#include "re/scale.h"
#include "showcase.h"

namespace {

int fail(int code, const std::string& what) {
    re::log_line("error: %s", what.c_str());
    if (!rr::background_mode()) rr::show_error(what);
    return code;
}

// Sounds play over each other, `loop` (null for none) goes on beside them. Silent in background mode.
void play(const rr::PakSet& paks, const std::vector<std::string>& sounds, const char* loop) {
    static std::map<std::string, std::vector<uint8_t>> loaded;  // a voice reads the memory while it plays
    static rr::Voices voices;                                   // after the samples: it closes first
    if (rr::background_mode()) return;
    const auto sample = [&](const std::string& name) -> const std::vector<uint8_t>* {
        if (!paks.contains(name)) return nullptr;
        std::vector<uint8_t>& data = loaded[name];
        if (data.empty()) data = paks.read(name);
        return &data;
    };
    for (const std::string& name : sounds)
        if (const std::vector<uint8_t>* data = sample(name)) voices.play(*data);
    voices.ambient(loop ? sample(loop) : nullptr);
}

// roborumble.ini for the menu behind F10; without a file it keeps nothing.
re::menu::Store settings_of(const std::wstring& ini) {
    return {[ini](const char*, const char* key) {
                return ini.empty() ? std::optional<std::string>() : rr::ini_value_in(ini, key);
            },
            [ini](const char*, const char* key, const std::string& value) {
                if (!ini.empty()) rr::set_ini_value(ini, key, value);
            }};
}

// The films, the menu and the missions, at the largest whole scale that fits.
int run(const rr::Options& options) {
    const std::wstring folder = rr::find_pak_folder(options.data.empty() ? rr::program_folder() : options.data);
    if (folder.empty())
        return fail(3, "Game data not found. Put the program into the Robo Rumble folder or pass -data <folder>.");
    if (!options.record.empty()) {
        rr::Showcase showcase;
        showcase.video = options.record;
        showcase.speed = options.speed;
        showcase.music = !options.no_music;
        showcase.stop_after = options.quit_after;
        showcase.d3d9 = options.backend != rr::Backend::kGdi;
        return rr::record_showcase(folder, showcase);
    }
    const rr::PakSet paks(folder);

    // Unattended runs take the films as the original does, start as the first time and read no settings, unless
    // -ini names a file.
    const std::wstring ini = !options.ini.empty()    ? options.ini
                             : rr::background_mode() ? std::wstring()
                                                     : rr::program_folder() + L"/roborumble.ini";
    const rr::Backend backend = options.backend ? *options.backend
                                : ini.empty()   ? rr::Backend::kAuto
                                                : rr::renderer_setting(ini);

    rr::Window window(L"Robo Rumble (re-roborumble)", rr::Menu::kWidth, rr::Menu::kHeight);
    std::unique_ptr<rr::Renderer> renderer;
    if (backend != rr::Backend::kGdi) renderer = rr::make_d3d9_renderer(window.handle());
    if (!renderer) {
        if (backend == rr::Backend::kD3d9) return fail(1, "Direct3D 9 is not available.");
        renderer = rr::make_soft_renderer(window.handle());
    }
    re::log_line("renderer %s, %zu archives", renderer->name(), paks.archive_count());
    // The fact the advisor tells.
    std::srand(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
    const bool skip = options.skip_intro || (!ini.empty() && rr::skip_intro_setting(ini));
    int last_side = ini.empty() ? 0 : rr::ini_number(ini, "last_side").value_or(0);
    rr::Game game(paks, *renderer, rr::program_folder(), skip ? std::wstring() : folder + L"/../PAK2", last_side);
    const bool shot = !options.shot.empty();
    // Unseen the menu behind F10 stays shut, as nobody could close it; a test may ask for it.
    if (!rr::background_mode() || std::getenv("ROBORUMBLE_MENU_TEST"))
        game.add_internal_menu(settings_of(ini), !ini.empty() && rr::ini_number(ini, "cheats").value_or(0) != 0);
    std::string internal_row = "closed";  // of that menu, for the log
    double due = 0;                       // frames not run yet

#ifdef _WIN32
    // One millisecond for the waits below and a clock that does not tick in steps of 15.6 ms (that made the camera
    // move in jerks: now 0, now 2 frames at once).
    struct Period {
        Period() { timeBeginPeriod(1); }
        ~Period() { timeEndPeriod(1); }
    } period;
#endif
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
            if (const rr::InternalMenu* internal = game.internal_menu(); internal) {
                const std::string row = internal->selected();
                if (row != internal_row) re::log_line("internal menu: %s", row.c_str());
                internal_row = row;
            }
            if (const std::string to = game.take_jumped(); !to.empty()) re::log_line("teleport: %s", to.c_str());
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
        play(paks, game.take_sounds(), game.ambience());
        if (auto wav = game.take_film_sound())
            rr::play_film_sound(std::move(*wav), game.films() ? game.films()->name() : std::string());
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
        rr::Window::wait(static_cast<int>(std::max<long long>(0, 16 - spent.count())));
    }
    return 0;
}

// The program, args without its name.
int run_program(const std::vector<std::wstring>& args) {
    re::log_open(rr::narrow(rr::program_folder() + L"/roborumble.log"));  // anvil takes the code page of the system
    rr::Options options;
    const std::string bad = rr::parse_options(args, options);
#ifdef _WIN32
    if (options.background) _putenv_s("ROBORUMBLE_BACKGROUND", "1");
#else
    if (options.background) setenv("ROBORUMBLE_BACKGROUND", "1", 1);
#endif
    if (!bad.empty()) return fail(2, bad);
    try {
        return run(options);
    } catch (const std::exception& error) {
        return fail(1, error.what());
    }
}

}  // namespace

#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    // SetProcessDPIAware arrived with Vista: fetch it if it is there.
    if (const auto aware = GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware"))
        reinterpret_cast<BOOL(WINAPI*)()>(aware)();
    int count = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!argv) return 1;
    const std::vector<std::wstring> args(argv + 1, argv + count);
    LocalFree(reinterpret_cast<HLOCAL>(argv));
    return run_program(args);
}
#else
int main(int argc, char** argv) {
    std::vector<std::wstring> args;
    for (int i = 1; i < argc; ++i) args.push_back(rr::widen(argv[i]));
    return run_program(args);
}
#endif
