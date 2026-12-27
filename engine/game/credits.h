// The last pages of the game (rr_soft.exe 0x5193f0): the names of credits.dat as 3D letters on a black map, thirteen
// robots walking about them and firing at them. After the outro of the last mission, then the hideout follows.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "game/mission.h"

namespace rr {

class Credits {
public:
    // paks and renderer outlive this. Throws std::runtime_error.
    Credits(const PakSet& paks, Renderer& renderer);

    // 1/60 s passes.
    void frame();
    // Enter, Esc and space end them, P holds them.
    void key(int vk);
    bool done() const { return done_; }
    void draw(float x, float y, float scale) { mission_.draw(x, y, scale); }
    std::vector<Cue> take_sounds() { return mission_.take_sounds(); }
    const Mission& mission() const { return mission_; }

    // How many pages have come up, and the lines of the one on screen.
    int page() const { return page_; }
    const std::vector<std::string>& lines() const { return lines_; }
    World& world() { return *mission_.world(); }

private:
    struct Walker {
        size_t robot;
        int state, wait;  // as in the original, see tick()
    };
    struct Glyph {
        std::vector<Scene::Batch> batches;  // one per material, about the middle of its foot
        float width = 0;
    };
    void tick();
    void next_page();
    void write(const std::string& line, float y, float scale, float disp);
    const Glyph& glyph(const std::string& name);

    const PakSet& paks_;
    Mission mission_;
    std::vector<Walker> walkers_;
    std::vector<std::string> text_;  // the lines of credits.dat, blank ones between the pages
    size_t read_ = 0;                // the first line not shown yet
    std::vector<std::string> lines_;
    std::map<std::string, Glyph> glyphs_;
    float centre_ = 0, small_ = 0, big_ = 0, small_disp_ = 0, big_disp_ = 0, height_ = 0;
    int pause_ = 0;  // ticks the robots hold after a new page
    int hold_ = 0;   // what is left of that
    int page_ = 0;
    int page_at_ = 0;  // the tick the page came
    int ticks_ = 0;    // of the world seen by tick()
    int end_in_ = -1;  // frames until the end, once the text is through
    bool paused_ = false, done_ = false;
};

}  // namespace rr
