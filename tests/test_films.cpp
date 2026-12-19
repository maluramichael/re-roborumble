// The films before the menu: their order, what one Esc ends, the subtitles. The pictures and the sound themselves are
// checked against ffmpeg in test_video.cpp.
#include <windows.h>

#include <algorithm>
#include <string>
#include <vector>

#include "game/films.h"
#include "gfx/png.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

RE_TEST(films_subtitle_lines) {
    const std::vector<rr::Subtitle> lines = rr::parse_subtitles("no=2\r\n0.5 ->one@two\r\n12.0 ->");
    check(lines.size() == 2, "two subtitles, the count is no subtitle");
    check(lines.size() == 2 && lines[0].seconds == 0.5 && lines[0].text == "one@two", "time and text");
    check(lines.size() == 2 && lines[1].seconds == 12.0 && lines[1].text.empty(), "an empty text clears");
}

RE_TEST_DATA(films_run_in_order_and_skip_by_group) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::wstring folder = rr::find_pak_folder(rr::test::widen(game_dir)) + L"/../PAK2";
    const std::wstring shots = rr::test::exe_folder() + L"\\film-shots";
    CreateDirectoryW(shots.c_str(), nullptr);

    rr::Films films(paks, folder);
    std::vector<std::string> order;
    int ticks = 0, sounds = 0;
    for (; !films.done() && ticks < 20000; ++ticks) {
        if (order.empty() || order.back() != films.name()) order.push_back(films.name());
        if (const auto wav = films.take_sound(); wav && wav->size() > 44) ++sounds;
        films.tick();
    }
    const std::vector<std::string> all = {"topware", "logo", "rr-logo", "intro0", "intro", "intro1"};
    check(order == all, "the order of the original");
    check(sounds == 6, "each with its sound");
    // Pictures at 15 a second, then intro1 stays for four seconds.
    check(ticks == (187 + 91 + 228 + 200 + 1487 + 225) * 4 + 240, "length, " + std::to_string(ticks));
    const auto silence = films.take_sound();
    check(silence && silence->empty(), "silence at the end");

    rr::Films skipped(paks, folder);
    skipped.skip();
    check(skipped.name() == "intro0", "Esc ends the logos");
    skipped.skip();
    check(skipped.done(), "and then the intro");

    // Which rows of the picture have something that is not black.
    const auto lit = [](const rr::Image& picture, int from, int to) {
        const auto black = [](uint32_t pixel) { return (pixel & 0xFFFFFF) == 0; };
        return !std::all_of(picture.pixels.begin() + from * 640, picture.pixels.begin() + to * 640, black);
    };
    const auto shot = [&](rr::Films& at, int frame, const std::wstring& file) {
        for (int i = 0; i < frame * 4; ++i) at.tick();
        const rr::Image& picture = at.picture();
        check(rr::write_png(shots + L"\\" + file + L".png", picture), "picture written");
        return picture;
    };
    rr::Films logos(paks, folder);
    const rr::Image logo = shot(logos, 100, L"topware");
    check(lit(logo, 80, 400) && !lit(logo, 0, 80) && !lit(logo, 400, 480), "topware from row 80 to 400");

    // intro0 is black: all there is to see is the narrator's line, from 0.5 s on.
    rr::Films intro(paks, folder);
    intro.skip();
    check(!lit(intro.picture(), 0, 480), "black before the first line");
    const rr::Image line = shot(intro, 30, L"intro0");
    check(lit(line, 385, 430) && !lit(line, 0, 385), "the subtitle at its place");

    rr::Films mars(paks, folder);
    mars.skip();
    while (mars.name() == "intro0") mars.tick();
    const rr::Image scene = shot(mars, 300, L"intro");
    check(lit(scene, 40, 400), "intro from row 40 on");
    check(std::all_of(scene.pixels.begin() + 41 * 640, scene.pixels.begin() + 42 * 640,
                      [](uint32_t pixel) { return (pixel & 0xFFFFFF) == 0; }),
          "every second row stays black");
}
