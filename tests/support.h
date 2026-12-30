#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/mission.h"
#include "game/world.h"
#include "gfx/image.h"
#include "gfx/renderer.h"

namespace rr::test {

// How many of pixels the two renderers may differ in on game data: affine texture coordinates that fall on the edge of
// a texel are rounded by the card in its own precision. Exact pictures of made up data: test_gfx.cpp.
inline size_t renderer_slack(size_t pixels) {
    return pixels / 50000;
}
// An argument of the test program, which Windows gives in the code page of the system, as a path (UTF-8).
std::string path_of_argument(const std::string& argument);
// A fresh folder below the test's own temp folder.
std::string temp_folder(const char* name);
std::string exe_folder();
void make_folder(const std::string& folder);
void remove_file(const std::string& path);
void write_file(const std::string& path, const std::vector<uint8_t>& data);
std::vector<uint8_t> read_file(const std::string& path);

// Whether this system has to have a graphics card, or a driver that stands in for one: a test fails without it. Linux
// need not, unless ROBORUMBLE_TEST_GL=1 says so.
bool card_expected();
// Such a driver rounds texture coordinates in its own way, a card draws the pixels of the software renderer.
bool drawn_by_software_driver();
// What the software renderer is compared with: the graphics card, null without one. Where none is expected a second
// software renderer: the pictures and the rules are checked there too, the comparison itself says nothing.
std::unique_ptr<Renderer> other_renderer(Window* window);

struct Click {
    int x, y;
};
// A picture of a mission after so many frames, which is the picture counter of the original (0x535b30). With a click
// the right button jumps to that place of the small map right after the picture before.
struct View {
    std::string name;
    int frame;
    std::optional<Click> map = {};
    std::function<void(Mission&)> look = {};  // more checks at this moment
};
// Takes the views with both renderers, checks that they draw the same and writes them to the folder mission-shots
// beside the test program. The pictures of the software renderer in 16 bit colours, none without a graphics card.
std::vector<Image> compare_views(const PakSet& paks, int side, int level, const std::vector<View>& views);
// Runs the game or another program next to the test program and returns its exit code; -1 if it cannot start or has
// not ended after 5 minutes (the test then ends it). Prints exit code and duration.
int run_game(const std::vector<std::string>& args);
int run_program(const std::string& name, const std::vector<std::string>& args);
// The same for a program anywhere, path with ".exe". Windows only.
int run_exe(const std::string& path, const std::vector<std::string>& args);
// Starts it hidden, sends it the clicks once its window has been up for wait milliseconds, and returns its exit code.
int click_to_quit(const std::vector<std::string>& args, const std::vector<Click>& clicks, int wait);

// A key pressed in the hidden game (down and up, F10 as a system key) and a line its log then holds, `times` times in
// all; an empty line: nothing to wait for.
struct Stroke {
    int key;
    std::string logged;
    int times = 1;
    bool ctrl = false;  // pressed while Ctrl is held
};
// Starts the game hidden, presses one stroke after the other, waits for the line of each, closes the window and returns
// the exit code. Windows only.
int press_to_quit(const std::vector<std::string>& args, const std::vector<Stroke>& strokes);

// Robots of a player on free cells of the rings three to five cells about a cell.
inline std::vector<size_t> gather(rr::World& world, int player, int weapon, rr::Tile about, size_t count) {
    std::vector<size_t> out;
    for (int ring = 3; ring <= 5; ++ring)
        for (int y = about.y - ring; y <= about.y + ring && out.size() < count; ++y)
            for (int x = about.x - ring; x <= about.x + ring && out.size() < count; ++x) {
                const rr::Tile at{x, y};
                const bool on_ring = std::max(std::abs(x - about.x), std::abs(y - about.y)) == ring;
                if (on_ring && world.grid().inside(at) && world.grid().free(at, rr::legs_mask(0) | rr::kTaken))
                    out.push_back(world.place(player, weapon, 0, at));
            }
    return out;
}

inline rr::Tile tile_of(const rr::Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

inline void ticks(rr::World& world, int count) {
    for (int i = 0; i < count; ++i) world.tick();
}

// The energy a robot has lost.
inline int lost(const rr::World& world, size_t robot) {
    return world.robots()[robot].max_hp - world.robots()[robot].hp;
}

inline rr::PakSet paks_of(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(path_of_argument(game_dir)));
}

}  // namespace rr::test
