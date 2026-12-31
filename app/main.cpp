// roborumble [-data <folder>] [-renderer d3d9|opengl|gdi|auto] [-shot <png>] [-quit <frames>]
//            [-background] [-skipintro] [-ini <file>]
//            [-mode windowed|borderless] [-res <WxH>|auto] [-borders blur|black]
//            [-showcase-record <mp4> [-showcase-speed <n>] [-showcase-nomusic]]
// F10 (menu_key in roborumble.ini) opens the settings, with cheats = 1 also a teleporter (game/internal_menu.h).
// Ctrl+F11 goes through the performance display (performance.h).
// Without switches: a window, game data from the folder of the program. Exit codes: 1 error, 2 bad switches,
// 3 no game data. Errors also go to roborumble.log next to the program, or, if that folder cannot be written, into the
// user folder, where the settings, saves and screenshots go then too.
#ifdef _WIN32
#include <windows.h>

#include <mmsystem.h>
#else
#include <sys/utsname.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "game/screenshot.h"
#include "game/soundscape.h"
#include "gfx/image.h"
#include "gfx/renderer.h"
#include "options.h"
#include "pacing.h"
#include "performance.h"
#include "platform/mixer.h"
#include "platform/window.h"
#include "re/audio_output.h"
#include "re/file.h"
#include "re/log.h"
#include "re/os.h"
#include "re/settings_keys.h"
#include "re/user_dir.h"
#include "showcase.h"

namespace {

// For the first line of the log, so that a report says on what the game ran.
std::string system_name() {
#ifdef _WIN32
    // GetVersionEx tells a program that does not name Windows 10 in a manifest that it is 6.2.
    OSVERSIONINFOW version = {};
    version.dwOSVersionInfoSize = sizeof(version);
    if (const auto get = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"))
        reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(get)(&version);
    return "Windows " + std::to_string(version.dwMajorVersion) + "." + std::to_string(version.dwMinorVersion) +
           " build " + std::to_string(version.dwBuildNumber);
#else
    utsname name = {};
    uname(&name);
    return std::string(name.sysname) + " " + name.release;
#endif
}

// What the program does next: the last such line before an error says where it stopped.
void step(const char* what) {
    re::log_line("step: %s", what);
}

int fail(int code, const std::string& what) {
    re::log_line("error: %s", what.c_str());
    if (!rr::background_mode()) rr::show_error(what);
    return code;
}

// roborumble.ini for the menu behind F10; without a file it keeps nothing. `changed` is called after a change.
re::menu::Store settings_of(const std::string& ini, std::function<void()> changed) {
    return {[ini](const char*, const char* key) {
                return ini.empty() ? std::optional<std::string>() : rr::menu_setting(ini, key);
            },
            [ini, changed = std::move(changed)](const char*, const char* key, const std::string& value) {
                if (ini.empty()) return;
                rr::save_setting(ini, key, value);
                changed();
            }};
}

// The folder of the program: the game data is looked for there.
std::string program_folder() {
    return re::program_dir("roborumble", "PAK/BKG.PAK");  // the marker only counts inside a macOS app
}

// Where the settings, the saves, the screenshots and the log go: asked once, so that all of a run lies together.
const std::string& own_folder() {
    static const std::string folder = [] {
        const std::string program = program_folder();
        return rr::data_folder(program, re::dir_writable(program));
    }();
    return folder;
}

// -showcase-record: the autopilot plays the campaign into a video.
int record(const rr::Options& options, const std::string& folder) {
    rr::Showcase showcase;
    showcase.video = options.record;
    showcase.paks = folder;
    showcase.speed = options.speed;
    showcase.music = !options.no_music;
    showcase.stop_after = options.quit_after;
    showcase.card = options.backend != rr::Backend::kGdi;
    return rr::record_showcase(folder, showcase);
}

// The display with what the switches set.
rr::Display with_switches(rr::Display display, const rr::Options& options) {
    if (options.borderless) display.borderless = *options.borderless;
    if (options.size) display.size = *options.size;
    if (options.blur) display.blur = *options.blur;
    return display;
}

// The inner size of the window: the setting, else the menu at the largest whole scale that fits.
std::array<int, 2> client_size(const rr::Display& to) {
    if (to.size[0]) return to.size;
    const int times = rr::background_mode() ? 1 : rr::Window::fitting_scale(rr::Menu::kWidth, rr::Menu::kHeight);
    return std::array<int, 2>{rr::Menu::kWidth * times, rr::Menu::kHeight * times};
}

// The window went to or from the whole screen (Alt+Enter): the display, the stored one and the ini file follow.
void follow_mode(const rr::Window& window, rr::Display& display, rr::Display& stored, const std::string& ini) {
    display.borderless = window.mode() != re::WindowMode::Windowed;
    stored.borderless = display.borderless;
    if (!ini.empty())
        rr::save_setting(ini, re::settings::kWindowKey, re::settings::kWindowValues[display.borderless ? 1 : 0]);
}

// The renderer of the backend, the software one where the card fails; nullptr where the one named is missing.
std::unique_ptr<rr::Renderer> make_renderer(rr::Window& window, rr::Backend backend, bool card) {
    std::unique_ptr<rr::Renderer> renderer;
    if (card) renderer = rr::make_card_renderer(&window, backend != rr::Backend::kAuto);
    if (!renderer && backend != rr::Backend::kD3d9 && backend != rr::Backend::kOpenGl)
        renderer = rr::make_soft_renderer(&window);
    return renderer;
}

// The side last played goes into the ini file once it changes.
void keep_last_side(const std::string& ini, rr::Game& game, int& last_side) {
    if (ini.empty() || game.menu().last_side() == last_side) return;
    last_side = game.menu().last_side();
    rr::save_setting(ini, "last_side", std::to_string(last_side));
}

// The picture a player asked for in a mission, into the folder of the screenshots.
void save_asked_picture(bool shown, const rr::Image& readback) {
    const std::string name = shown ? rr::save_screenshot(own_folder(), readback) : std::string();
    re::log_line("screenshot: %s", name.empty() ? "failed" : name.c_str());
}

// The end of a run with -shot: the first picture into its file.
int write_shot(const std::string& file, bool shown, const rr::Image& readback) {
    if (!shown) return fail(1, "cannot read the frame back");
    return rr::write_png(file, readback) ? 0 : fail(1, "cannot write the screenshot");
}

// One event for the game; what the menu behind F10 shows and where the teleporter went go into the log.
void hand_on(rr::Game& game, const rr::Event& event, std::string& internal_row) {
    game.input(event);
    if (const rr::InternalMenu* internal = game.internal_menu(); internal) {
        const std::string row = internal->selected();
        if (row != internal_row) re::log_line("internal menu: %s", row.c_str());
        internal_row = row;
    }
    if (const std::string to = game.take_jumped(); !to.empty()) re::log_line("teleport: %s", to.c_str());
}

// The films, the menu and the missions; menus at the largest whole scale that fits, a mission over the whole window.
int run(const rr::Options& options) {
    const std::string game_folder = options.data.empty() ? program_folder() : options.data;
    const std::string folder = rr::find_pak_folder(game_folder);
    re::log_line("game folder %s, layout %s", game_folder.c_str(),
                 folder.empty() ? "none" : folder.c_str() + game_folder.size() + 1);
    if (folder.empty())
        return fail(3, "Game data not found in " + game_folder +
                           ": no PAK/BKG.PAK or DATA/PAK/BKG.PAK there. Put the program into the Robo Rumble folder "
                           "or pass -data <folder>.");
    if (!options.record.empty()) return record(options, folder);
    step("reading the archives");
    const rr::PakSet paks(folder);

    const std::string ini = rr::settings_file(options, rr::background_mode(), own_folder());
    const rr::Backend backend = options.backend ? *options.backend
                                : ini.empty()   ? rr::Backend::kAuto
                                                : rr::renderer_setting(ini);

    // As the ini file has it, the switches before it. `stored` follows the file, so that a change of the menu behind
    // F10 counts and the switches keep theirs until then.
    rr::Display stored = ini.empty() ? rr::Display{} : rr::display_setting(ini);
    rr::Display display = with_switches(stored, options);
    const bool card = backend == rr::Backend::kAuto || backend == rr::kCard;
    step("opening the window");
    rr::Window window("Robo Rumble (re-roborumble)", client_size(display)[0], client_size(display)[1], card);
    if (display.borderless) window.set_mode(re::WindowMode::Borderless);
    const std::unique_ptr<rr::Renderer> renderer = make_renderer(window, backend, card);
    if (!renderer)
        return fail(1, backend == rr::Backend::kD3d9 ? "Direct3D 9 is not available." : "OpenGL is not available.");
    re::log_line("renderer %s, %zu archives", renderer->name(), paks.archive_count());
    // The fact the advisor tells.
    std::srand(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
    const bool skip = options.storm_drain || options.skip_intro || (!ini.empty() && rr::skip_intro_setting(ini));
    int last_side = ini.empty() ? 0 : rr::load_ini(ini).get_int("", "last_side", 0);
    step("loading the game");
    rr::Game game(paks, *renderer, own_folder(), skip ? std::string() : folder + "/../PAK2", last_side);
    const bool shot = !options.shot.empty();
    step("loading the sound");
    constexpr int kSoundRate = 44100;
    rr::Mixer mixer(kSoundRate);
    rr::Soundscape soundscape(paks, mixer, folder);
    rr::PerformanceDisplay performance(
        rr::performance_allowed(options, rr::background_mode(), std::getenv("ROBORUMBLE_PERF_TEST") != nullptr));
    const auto apply_settings = [&] {
        if (ini.empty()) return;
        const rr::Display now = rr::display_setting(ini);
        if (now.size != stored.size)
            display.size = now.size, window.set_client_size(client_size(now)[0], client_size(now)[1]);
        if (now.borderless != stored.borderless) {
            display.borderless = now.borderless;
            window.set_mode(now.borderless ? re::WindowMode::Borderless : re::WindowMode::Windowed);
        }
        if (now.wide != stored.wide) display.wide = now.wide;
        if (now.blur != stored.blur) display.blur = now.blur;
        stored = now;
        game.menu().set_options(rr::option_values(ini, game.menu().options()));
        soundscape.set(game.menu().options().sound);
        performance.load(ini);
    };
    apply_settings();
    re::AudioOutputOptions audio;
    audio.background_env = "ROBORUMBLE_BACKGROUND";
    audio.ahead_ms = 93;  // four buffers of 1024 pairs, as the game had before anvil
    const re::AudioOutput output(kSoundRate, [&mixer](int16_t* out, size_t pairs) { mixer.render(out, pairs); }, audio);
    // Unseen the menu behind F10 stays shut, as nobody could close it; a test may ask for it.
    if (!rr::background_mode() || std::getenv("ROBORUMBLE_MENU_TEST"))
        game.add_internal_menu(settings_of(ini, apply_settings), !ini.empty() && rr::cheats_setting(ini));
    if (options.storm_drain) game.start_storm_drain();
    std::string internal_row = "closed";  // of that menu, for the log

#ifdef _WIN32
    // One millisecond for the waits below and a clock that does not tick in steps of 15.6 ms (that made the camera
    // move in jerks: now 0, now 2 frames at once).
    struct Period {
        Period() { timeBeginPeriod(1); }
        ~Period() { timeEndPeriod(1); }
    } period;
#endif
    step("running");
    rr::Pacer pacer(std::chrono::steady_clock::now(), rr::kFramesPerSecond);
    for (int frame = 1; window.pump() && !game.quit(); ++frame) {
        int width = 0, height = 0;
        window.size(width, height);
        game.show_in(width, height, display.wide, display.blur);
        for (const rr::Event& event : window.take_events()) {
            if (performance.takes(event, ini))
                game.reload_settings_menu();
            else
                hand_on(game, event, internal_row);
        }
        const auto started = std::chrono::steady_clock::now();
        for (int due = pacer.take(started); due > 0; --due)
            if (!shot) game.frame();  // a screenshot shows the first picture
        keep_last_side(ini, game, last_side);
        if (window.take_mode_changed()) follow_mode(window, display, stored, ini);
        window.show_pointer(game.system_pointer());
        // Over the whole screen the pointer stays on it, or the edges would not scroll with a second screen.
        window.confine_pointer(window.mode() != re::WindowMode::Windowed && game.mission() && !game.in_room() &&
                               !game.paused());
        if (game.menu().take_options_changed()) {
            soundscape.set(game.menu().options().sound);
            if (!ini.empty()) rr::set_option_values(ini, game.menu().options());
        }
        soundscape.update(game, game.take_sounds());
        for (const std::string& what : game.take_unbuilt()) re::log_line("not built yet: %s", what.c_str());

        if (renderer->begin_frame(width, height, 0)) {
            game.draw();
            rr::Image readback;
            const bool picture = game.mission() && game.mission()->take_screenshot_request();
            renderer->set_overlay(performance.next_picture(width, height));
            const bool shown = renderer->end_frame(shot || picture ? &readback : nullptr);
            if (picture) save_asked_picture(shown, readback);
            if (shot) return write_shot(options.shot, shown, readback);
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
int run_program(const std::vector<std::string>& args) {
    const std::string log = own_folder() + "/roborumble.log";
    re::log_open(log);
    re::log_line("re-roborumble %s, %s", ROBORUMBLE_VERSION, system_name().c_str());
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
    return run_program(re::command_line());
}
#else
int main(int argc, char** argv) {
    return run_program(std::vector<std::string>(argv + 1, argv + argc));
}
#endif
