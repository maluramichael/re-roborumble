// The last pages of the game: the names of credits.dat come up page by page, the robots fire about them, they end by
// themselves or by a key, and both renderers draw them alike.
#include <memory>
#include <string>

#include "assets/pak.h"
#include "game/credits.h"
#include "gfx/png.h"
#include "platform/window.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

rr::PakSet paks_of(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(rr::test::widen(game_dir)));
}

rr::Image picture(rr::Credits& credits, rr::Renderer& renderer) {
    rr::Image image;
    if (renderer.begin_frame(640, 480, 0xFF000000u)) {
        credits.draw(0, 0, 1);
        renderer.end_frame(&image);
    }
    for (uint32_t& pixel : image.pixels) pixel = rr::rgb565(pixel);
    return image;
}

}  // namespace

RE_TEST_DATA(credits_show_every_page_and_end) {
    const rr::PakSet paks = paks_of(game_dir);
    const auto renderer = rr::make_soft_renderer(nullptr);
    rr::Credits credits(paks, *renderer);
    credits.frame();
    check(credits.page() == 0, "the robots walk before the first page");
    int frames = 1;
    std::string first;
    for (; !credits.done() && frames < 60 * 600; ++frames) {
        credits.frame();
        if (first.empty() && !credits.lines().empty()) first = credits.lines()[0];
    }
    check(first == "Metropolis:", "the first page is the first line of credits.dat");
    check(credits.page() == 34, "every page of credits.dat comes up");
    check(credits.done(), "they end by themselves");
    check(credits.world().shots_fired(0) > 100, "the robots fire");

    rr::Credits other(paks, *renderer);
    other.key('P');
    for (int i = 0; i < 600; ++i) other.frame();
    check(other.page() == 0 && !other.done(), "P holds them");
    other.key(re::kVkEscape);
    check(other.done(), "Esc ends them");
}

RE_TEST_DATA(credits_look_alike_in_both_renderers) {
    const rr::PakSet paks = paks_of(game_dir);
    rr::Window window{L"test", 640, 480};
    const auto soft = rr::make_soft_renderer(nullptr);
    const auto d3d9 = rr::test::other_renderer(window.handle());
    if (!d3d9) return check(false, "Direct3D 9 device");
    rr::Credits software(paks, *soft), hardware(paks, *d3d9);
    const std::wstring folder = rr::test::exe_folder() + L"/mission-shots";
    rr::test::make_folder(folder);
    // A page at rest, then the fire about it.
    for (const int until : {180, 420}) {
        static int frames = 0;
        for (; frames < until; ++frames) software.frame(), hardware.frame();
        const rr::Image left = picture(software, *soft), right = picture(hardware, *d3d9);
        const std::wstring name = folder + L"/credits-" + std::to_wstring(until);
        rr::write_png(name + L".png", left);
        size_t differ = 0;
        for (size_t i = 0; i < left.pixels.size() && i < right.pixels.size(); ++i)
            differ += left.pixels[i] != right.pixels[i];
        std::printf("credits %d: %zu pixels differ\n", until, differ);
        check(left.pixels.size() == 640 * 480 && right.pixels.size() == left.pixels.size() && differ <= 6,
              "both renderers draw the same picture");
    }
}
