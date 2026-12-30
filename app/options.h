#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "game/option_values.h"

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
    std::string ini;                         // -ini: the settings file, read and written even in the background
    std::optional<bool> borderless;          // -mode window|borderless; without it the ini file decides
    std::optional<bool> blur;                // -borders blur|black
    std::optional<std::array<int, 2>> size;  // -res WxH or auto (0, 0)
    std::string record;     // -showcase-record: play the campaign by itself into this video (showcase.h) and quit
    double speed = 1;       // -showcase-speed: of that video, 1 or more
    bool no_music = false;  // -showcase-nomusic: no background music in it
};

// args without the program name. Returns an empty string or what is wrong with them.
std::string parse_options(const std::vector<std::string>& args, Options& out);

// The roborumble.ini of a run: the file of -ini, else the one beside the program. Unattended runs take the films as
// the original does, start as the first time and read no settings, unless -ini names a file: empty then.
std::string settings_file(const Options& options, bool background, const std::string& program_folder);

// auto, d3d9, opengl or gdi.
std::optional<Backend> backend_named(const std::string& name);

// "WxH" with at least 320x240 and at most 16384 a side, or "auto" (0, 0).
std::optional<std::array<int, 2>> size_named(const std::string& name);

// How the game is shown.
struct Display {
    bool borderless = false;    // window_mode = window|borderless
    std::array<int, 2> size{};  // resolution = auto|WxH of the window, (0, 0) auto
    bool wide = true;           // wide_view = 0|1: a mission fills the window instead of 4:3
    bool blur = true;           // borders = blur|black: beside menus, talks, films and the build screen
};
Display display_setting(const std::string& path);

// An ini file of the program has one "key = value" a line and no sections; the first line of a key counts. The value of
// that line in the text of such a file, and the text with it replaced or appended, every other line as it is. The
// launcher reads and writes roborumble.ini with these too.
std::optional<std::string> ini_value_of(const std::string& text, const std::string& key);
std::string with_ini_value(const std::string& text, const std::string& key, const std::string& value);

// The value of the line "key = value" in the ini file at path.
std::optional<std::string> ini_value_in(const std::string& path, const std::string& key);
// Replaces that line or appends it; every other line stays. A folder that cannot be written keeps the old file.
void set_ini_value(const std::string& path, const std::string& key, const std::string& value);
// The number of the line "key = number" in the ini file at path.
std::optional<int> ini_number(const std::string& path, const std::string& key);
// Replaces that line or appends it; every other line stays. A folder that cannot be written keeps the old file.
void set_ini_number(const std::string& path, const std::string& key, int value);

// renderer = auto|d3d9|opengl|gdi in the ini file at path, auto if it says nothing else.
Backend renderer_setting(const std::string& path);
// skip_intro = 0|1 in the ini file at path, 1 if it says nothing; then that default is written into it.
bool skip_intro_setting(const std::string& path);
// music_volume and sound_volume from 0 to 100, reverse_stereo = 0|1.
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
