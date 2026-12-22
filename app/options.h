#pragma once
#include <optional>
#include <string>
#include <vector>

namespace rr {

enum class Backend { kAuto, kD3d9, kGdi };

struct Options {
    std::wstring data;  // empty: the folder of the program
    std::wstring shot;  // write one frame to this PNG and quit
    Backend backend = Backend::kAuto;
    int quit_after = 0;  // frames, 0: run until closed
    bool background = false;
    bool skip_intro = false;  // -skipintro
    std::wstring ini;         // -ini: the settings file, read and written even in the background
};

// args without the program name. Returns an empty string or what is wrong with them.
std::string parse_options(const std::vector<std::wstring>& args, Options& out);

// The number of the line "key = number" in the ini file at path.
std::optional<int> ini_number(const std::wstring& path, const std::string& key);
// Replaces that line or appends it; every other line stays. A folder that cannot be written keeps the old file.
void set_ini_number(const std::wstring& path, const std::string& key, int value);

// skip_intro = 0|1 in the ini file at path, 1 if it says nothing; then that default is written into it.
bool skip_intro_setting(const std::wstring& path);

}  // namespace rr
