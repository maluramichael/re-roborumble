#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "game/option_values.h"
#include "re/ini.h"

namespace rr {

enum class Backend { kAuto, kD3d9, kOpenGl, kGdi };
// The one of make_card_renderer() (gfx/renderer.h) on this system.
#ifdef _WIN32
constexpr Backend kCard = Backend::kD3d9;
#else
constexpr Backend kCard = Backend::kOpenGl;
#endif

struct Options {
    std::string data;                // empty: the folder of the program
    std::string shot;                // write one frame to this PNG and quit
    std::optional<Backend> backend;  // -renderer; without it the ini file decides
    int quit_after = 0;              // frames, 0: run until closed
    bool background = false;
    bool skip_intro = false;                 // -skipintro
    bool storm_drain = false;                // -storm-drain
    std::string ini;                         // -ini: the settings file, read and written even in the background
    std::optional<bool> borderless;          // -mode windowed|borderless; without it the ini file decides
    std::optional<bool> blur;                // -borders blur|black
    std::optional<std::array<int, 2>> size;  // -res WxH or auto (0, 0)
    std::string record;     // -showcase-record: play the campaign by itself into this video (showcase.h) and quit
    double speed = 1;       // -showcase-speed: of that video, 1 or more
    bool no_music = false;  // -showcase-nomusic: no background music in it
};

// args without the program name. Returns an empty string or what is wrong with them.
std::string parse_options(const std::vector<std::string>& args, Options& out);

// info.id of the launcher: the name of the folder below the user folder.
inline constexpr const char* kAppId = "re-roborumble";

// Where the program writes settings, saves, screenshots and log: program_dir, or, if that cannot be written, the user
// folder, which is made then.
std::string data_folder(const std::string& program_dir, bool program_dir_writable);

// The roborumble.ini of a run: the file of -ini, else the one in data_folder(). Unattended runs take the films as
// the original does, start as the first time and read no settings, unless -ini names a file: empty then.
std::string settings_file(const Options& options, bool background, const std::string& program_dir);

// auto, d3d9, opengl or gdi.
std::optional<Backend> backend_named(const std::string& name);

// "WxH" with at least 320x240 and at most 16384 a side, or "auto" (0, 0).
std::optional<std::array<int, 2>> size_named(const std::string& name);

// How the game is shown.
struct Display {
    bool borderless = false;    // window = windowed|borderless
    std::array<int, 2> size{};  // width and height of the window, (0, 0) automatic
    bool wide = true;           // wide_view = 0|1: a mission fills the window instead of 4:3
    bool blur = true;           // borders = blur|black: beside menus, talks, films and the build screen
};
Display display_setting(const std::string& path);
// width and height of `ini`, (0, 0) automatic.
std::array<int, 2> size_setting(const re::IniFile& ini);
// F1 to F12 as their code; a number from 1 to 12, as older versions wrote it, is that F key. 0 for anything else.
int menu_key_of(const std::string& value);

// The row `key` of the menu behind F10 as the file at path says it, in today's spelling; nothing: the default.
std::optional<std::string> menu_setting(const std::string& path, const std::string& key);
// Writes such a row, or window after Alt+Enter; the line of an older name goes.
void save_setting(const std::string& path, const std::string& key, const std::string& value);

// How the engine reads roborumble.ini. It has no sections (every key is in section ""), the first line of a key counts,
// keys have their case and quotes belong to the value. The launcher reads and writes the file the same way.
constexpr re::IniRules kIniRules{false, true, true};
// The file at path (UTF-8 or as the system passes it), empty if it is missing. Save to re::native_path(path).
re::IniFile load_ini(const std::string& path);

// renderer = auto|d3d9|opengl|gdi in the ini file at path, auto if it says nothing else.
Backend renderer_setting(const std::string& path);
// skip_intro in the ini file at path, on if it says nothing; then that default is written into it.
bool skip_intro_setting(const std::string& path);
// cheats in the ini file at path, off if it says nothing.
bool cheats_setting(const std::string& path);
// music_volume and sfx_volume from 0 to 100, reverse_stereo = 0|1.
SoundSettings sound_setting(const std::string& path);
// modern_controls = 0|1 and the keys of that set, key_up = W and so on; a key the file names wrongly stays the default.
ModernControls modern_setting(const std::string& path);
// What the options pages of the game change: the sound settings above and scroll_speed, rotate_speed and zoom_speed
// from 0 to 100, texture_filter, mipmaps and robot_shadows = 0|1 and gamma from 0 to 100, 25 of which changes nothing.
// What the file does not name stays as in `values`. modern_setting() comes along.
OptionValues option_values(const std::string& path, OptionValues values);
// Writes what differs from the file.
void set_option_values(const std::string& path, const OptionValues& values);

}  // namespace rr
