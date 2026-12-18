// roborumble [-data <folder>] [-renderer d3d9|gdi|auto] [-texture <name>] [-shot <png>] [-quit <frames>] [-background]
// Without switches: a window, game data from the folder of the program. Exit codes: 1 error, 2 bad switches,
// 3 no game data. Errors also go to roborumble.log next to the program.
#include <windows.h>

#include <shellapi.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/texture.h"
#include "gfx/png.h"
#include "gfx/renderer.h"
#include "options.h"
#include "platform/window.h"
#include "re/log.h"

namespace {

// The original's resolution.
constexpr int kWidth = 640;
constexpr int kHeight = 480;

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

// Shows one texture of the game at the largest whole scale that fits.
int run(const rr::Options& options) {
    const std::wstring folder = rr::find_pak_folder(options.data.empty() ? program_folder() : options.data);
    if (folder.empty())
        return fail(3, "Game data not found. Put roborumble.exe into the Robo Rumble folder or pass -data <folder>.");
    const rr::PakSet paks(folder);
    const rr::Image picture = rr::decode_3df(paks.read(options.texture));

    rr::Window window(L"Robo Rumble (re-roborumble)", kWidth, kHeight);
    std::unique_ptr<rr::Renderer> renderer;
    if (options.backend != rr::Backend::kGdi) renderer = rr::make_d3d9_renderer(window.handle());
    if (!renderer) {
        if (options.backend == rr::Backend::kD3d9) return fail(1, "Direct3D 9 is not available.");
        renderer = rr::make_soft_renderer(window.handle());
    }
    re::log_line("renderer %s, %zu archives", renderer->name(), paks.archive_count());
    const int texture = renderer->add_texture(picture);
    const bool shot = !options.shot.empty();

    for (int frame = 1; window.pump(); ++frame) {
        int width = 0, height = 0;
        window.size(width, height);
        if (renderer->begin_frame(width, height, 0)) {
            const int scale = std::max(1, std::min(width / picture.width, height / picture.height));
            const int w = picture.width * scale, h = picture.height * scale;
            const int x = (width - w) / 2, y = (height - h) / 2;  // whole pixels
            renderer->draw_quad(texture, static_cast<float>(x), static_cast<float>(y), static_cast<float>(w),
                                static_cast<float>(h));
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
