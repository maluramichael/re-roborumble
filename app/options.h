#pragma once
#include <string>
#include <vector>

namespace rr {

enum class Backend { kAuto, kD3d9, kGdi };

struct Options {
    std::wstring data;  // empty: the folder of the program
    std::wstring shot;  // write one frame to this PNG and quit
    std::string texture = "effect/bigjebut.3df";
    Backend backend = Backend::kAuto;
    int quit_after = 0;  // frames, 0: run until closed
    bool background = false;
};

// args without the program name. Returns an empty string or what is wrong with them.
std::string parse_options(const std::vector<std::wstring>& args, Options& out);

}  // namespace rr
