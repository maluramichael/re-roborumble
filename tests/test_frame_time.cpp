// Where the time of a mission picture goes, the numbers of docs/architecture.md: preparing its rows and corners, and
// filling the pixels in software or on the graphics card. Both have to give the same picture, up to 3840x2160.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

#include "assets/pak.h"
#include "game/layout.h"
#include "game/mission.h"
#include "platform/files.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kPictures = 30;

// Takes everything and draws nothing: what is left of a picture's time is preparing it.
class NoRenderer final : public rr::Renderer {
public:
    const char* name() const override { return "none"; }
    int add_texture(const rr::Image&) override { return static_cast<int>(textures_++); }
    size_t texture_count() const override { return textures_; }
    void drop_textures(size_t keep) override { textures_ = keep; }
    void update_texture(int, const rr::Image&) override {}
    bool begin_frame(int, int, uint32_t) override { return true; }
    void clear_depth() override {}
    void set_blend(rr::Blend) override {}
    void set_filtering(bool) override {}
    void set_gamma(float) override {}
    void draw(int, const rr::Vertex*, int) override {}
    void draw_rows(int, const rr::Row*, int) override {}
    void draw_glow(int, const rr::Vertex*, int, bool) override {}
    bool end_frame(rr::Image*) override { return true; }

private:
    size_t textures_ = 0;
};

struct Drawn {
    rr::Image last;
    double milliseconds = 0;  // a picture
};

Drawn drawn_by(rr::Renderer& renderer, const rr::PakSet& paks, int level, int width, int height) {
    const rr::Layout layout = rr::layout_of(width, height, true);
    rr::Mission mission(paks, 0, level, renderer);
    mission.set_size(layout.width, layout.height);
    for (int i = 0; i < 2000 && mission.flying(); ++i) mission.frame({});
    Drawn out;
    const auto picture = [&](rr::Image* to) {
        if (!renderer.begin_frame(width, height, 0)) return;
        mission.draw(layout.view.x, layout.view.y, layout.view.scale);
        renderer.end_frame(to);
    };
    picture(&out.last);  // the size is set up, and the card has done it
    const auto start = std::chrono::steady_clock::now();
    for (int i = 1; i < kPictures; ++i) picture(nullptr);
    picture(&out.last);  // waits for what the card still has to do
    const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
    out.milliseconds = took.count() / kPictures;
    return out;
}

}  // namespace

RE_TEST_DATA(frame_time_of_a_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const rr::Window window{"test", 640, 480};
    for (const int level : {1, 16})
        for (const std::array<int, 2>& size : {std::array{640, 480}, {1920, 1080}, {3840, 2160}}) {
            NoRenderer none;
            const auto soft = rr::make_soft_renderer(nullptr), card = rr::test::other_renderer(window.handle());
            check(card != nullptr, rr::kCardLabel);
            if (!card) return;
            const Drawn prepared = drawn_by(none, paks, level, size[0], size[1]);
            const Drawn left = drawn_by(*soft, paks, level, size[0], size[1]);
            const Drawn right = drawn_by(*card, paks, level, size[0], size[1]);
            const std::string name =
                "mission " + std::to_string(level) + ", " + std::to_string(size[0]) + "x" + std::to_string(size[1]);
            std::printf("time %s: prepared in %.2f ms, then software %.2f ms, %s %.2f ms\n", name.c_str(),
                        prepared.milliseconds, left.milliseconds - prepared.milliseconds, card->name(),
                        right.milliseconds - prepared.milliseconds);
            const size_t pixels = static_cast<size_t>(size[0]) * size[1];
            check(left.last.pixels.size() == pixels && right.last.pixels.size() == pixels, name + ": both read back");
            size_t differ = 0;
            for (size_t i = 0; i < std::min(left.last.pixels.size(), right.last.pixels.size()); ++i)
                differ += left.last.pixels[i] != right.last.pixels[i];
            check(differ <= rr::test::renderer_slack(pixels), name + ": " + std::to_string(differ) + " pixels differ");
        }
}
