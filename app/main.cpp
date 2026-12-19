// roborumble [-data <folder>] [-renderer d3d9|gdi|auto] [-shot <png>] [-quit <frames>] [-background]
// Without switches: a window, game data from the folder of the program. Exit codes: 1 error, 2 bad switches,
// 3 no game data. Errors also go to roborumble.log next to the program.
#include <windows.h>

#include <mmsystem.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/menu.h"
#include "game/mission.h"
#include "gfx/png.h"
#include "gfx/renderer.h"
#include "options.h"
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

// The last sound stays playing until the next one. Silent in background mode.
void play(const rr::PakSet& paks, const std::vector<std::string>& sounds) {
    static std::map<std::string, std::vector<uint8_t>> loaded;  // PlaySound reads the memory while it plays
    if (sounds.empty() || rr::background_mode() || !paks.contains(sounds.back())) return;
    std::vector<uint8_t>& data = loaded[sounds.back()];
    if (data.empty()) data = paks.read(sounds.back());
    PlaySoundA(reinterpret_cast<LPCSTR>(data.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

// The main menu and then the mission, at the largest whole scale that fits.
int run(const rr::Options& options) {
    const std::wstring folder = rr::find_pak_folder(options.data.empty() ? program_folder() : options.data);
    if (folder.empty())
        return fail(3, "Game data not found. Put roborumble.exe into the Robo Rumble folder or pass -data <folder>.");
    const rr::PakSet paks(folder);
    rr::Menu menu(paks);

    rr::Window window(L"Robo Rumble (re-roborumble)", rr::Menu::kWidth, rr::Menu::kHeight);
    std::unique_ptr<rr::Renderer> renderer;
    if (options.backend != rr::Backend::kGdi) renderer = rr::make_d3d9_renderer(window.handle());
    if (!renderer) {
        if (options.backend == rr::Backend::kD3d9) return fail(1, "Direct3D 9 is not available.");
        renderer = rr::make_soft_renderer(window.handle());
    }
    re::log_line("renderer %s, %zu archives", renderer->name(), paks.archive_count());
    const int texture = renderer->add_texture(menu.picture());
    const bool shot = !options.shot.empty();

    std::unique_ptr<rr::Mission> mission;
    std::set<int> held;
    int pointer_x = -1, pointer_y = -1;  // in the 640x480 of the game
    double due = 0;                      // mission frames not run yet

    DWORD before = GetTickCount();
    for (int frame = 1; window.pump() && !menu.quit(); ++frame) {
        int width = 0, height = 0;
        window.size(width, height);
        const re::Fit view = re::fit(width, height, rr::Menu::kWidth, rr::Menu::kHeight, true, 0, false);
        for (const rr::Event& event : window.take_events()) {
            bool repeated = false;  // a key held down: the mission takes it once
            const int x = static_cast<int>(std::floor(view.to_virtual_x(static_cast<float>(event.x))));
            const int y = static_cast<int>(std::floor(view.to_virtual_y(static_cast<float>(event.y))));
            switch (event.type) {
                case rr::Event::Type::kRelease:
                case rr::Event::Type::kRightClick:
                    break;  // the mission takes them below
                case rr::Event::Type::kMove:
                    pointer_x = event.x < 0 ? -1 : x;
                    pointer_y = event.y < 0 ? -1 : y;
                    if (!mission && event.x >= 0) menu.move(x, y);  // the menu keeps its pointer where it left
                    break;
                case rr::Event::Type::kClick:
                    if (!mission) menu.click(x, y);
                    break;
                case rr::Event::Type::kKey:
                    repeated = !held.insert(event.key).second;
                    if (!mission) menu.key(event.key);
                    break;
                case rr::Event::Type::kKeyUp:
                    held.erase(event.key);
                    break;
                case rr::Event::Type::kBlur:
                    held.clear();
                    break;
            }
            // The pointer that left the picture stays at -1, -1.
            const bool outside = event.type == rr::Event::Type::kMove && event.x < 0;
            if (mission && !repeated) mission->input({event.type, outside ? -1 : x, outside ? -1 : y, event.key}, held);
        }
        const DWORD now = GetTickCount();
        const int passed = static_cast<int>(now - before);
        before = now;
        if (mission) {
            // A stall does not make the camera jump: at most a quarter of a second is caught up.
            due = std::min(due + passed * rr::kFramesPerSecond / 1000.0, rr::kFramesPerSecond / 4.0);
            while (due >= 1) {
                mission->frame(rr::controls_of(held, pointer_x, pointer_y));
                due -= 1;
            }
        } else if (!shot) {
            menu.tick(passed);  // a screenshot shows the first picture
            if (const int level = menu.take_start()) {
                mission = std::make_unique<rr::Mission>(paks, menu.side(), level, *renderer);
                mission->input({rr::Event::Type::kMove, pointer_x, pointer_y, 0}, held);
                // A mission draws the pointer of the original; one without rules has no commands and shows the
                // system's.
                window.show_pointer(!mission->world());
            }
        }
        play(paks, menu.take_sounds());
        if (mission) play(paks, mission->take_sounds());
        for (const std::string& what : menu.take_unbuilt()) re::log_line("not built yet: %s", what.c_str());

        if (renderer->begin_frame(width, height, 0)) {
            if (mission) {
                mission->draw(view.x, view.y, view.scale);
            } else {
                if (menu.changed()) renderer->update_texture(texture, menu.picture());
                renderer->draw_quad(texture, view.x, view.y, rr::Menu::kWidth * view.scale,
                                    rr::Menu::kHeight * view.scale);
            }
            rr::Image readback;
            const bool shown = renderer->end_frame(shot ? &readback : nullptr);
            if (shot) {
                if (!shown) return fail(1, "cannot read the frame back");
                return rr::write_png(options.shot, readback) ? 0 : fail(1, "cannot write the screenshot");
            }
        }
        if (frame == options.quit_after) break;
        if (shot && frame > 100) return fail(1, "no frame to capture");
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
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
