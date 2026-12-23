#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "gfx/renderer.h"

namespace rr::test {

// How many of pixels the two renderers may differ in on game data: affine texture coordinates that fall on the edge of
// a texel are rounded by the card in its own precision. Exact pictures of made up data: test_gfx.cpp.
inline size_t renderer_slack(size_t pixels) {
    return pixels / 50000;
}
std::wstring widen(const std::string& path);
// A fresh folder below the test's own temp folder.
std::wstring temp_folder(const wchar_t* name);
std::wstring exe_folder();
void make_folder(const std::wstring& folder);
void remove_file(const std::wstring& path);
void write_file(const std::wstring& path, const std::vector<uint8_t>& data);
std::vector<uint8_t> read_file(const std::wstring& path);

// What the software renderer is compared with: Direct3D 9, null without a device. On macOS, where it is the only one, a
// second software renderer: the pictures and the rules are checked there too, the comparison itself says nothing.
std::unique_ptr<Renderer> other_renderer(HWND__* window);

struct Click {
    int x, y;
};
// Runs the game next to the test program and returns its exit code; -1 if it cannot start or hangs.
int run_game(const std::vector<std::wstring>& args);
// Starts it hidden, sends it the clicks once its window has been up for wait milliseconds, and returns its exit code.
int click_to_quit(const std::vector<std::wstring>& args, const std::vector<Click>& clicks, int wait);

}  // namespace rr::test
