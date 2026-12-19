#pragma once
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
};

// args without the program name. Returns an empty string or what is wrong with them.
std::string parse_options(const std::vector<std::wstring>& args, Options& out);

// skip_intro = 0|1 in the ini file at path, 1 if it says nothing; then that default is written into it. Every other
// line stays.
bool skip_intro_setting(const std::wstring& path);

}  // namespace rr
