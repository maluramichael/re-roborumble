// The view of a mission: its camera and what it draws.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/mission.h"
#include "gfx/png.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

// The values of adjust.ini of the game.
const rr::CameraRules kRules{50, 50, 0.07f, 55, 1.5f, 3, 1000, 2000, -300, 0.05f, -1484, -35, 128};

rr::Camera steered(rr::Camera camera, const rr::Controls& controls) {
    rr::steer(camera, controls, kRules, 40, 40);
    return camera;
}

}  // namespace

RE_TEST(camera_moves_like_the_original) {
    const rr::Camera start{0, -25, 4000, 4000, -1000};
    const rr::Camera still = steered(start, {});
    check(still.heading == 0 && still.pitch == -25 && still.x == 4000 && still.y == 4000 && still.z == -1000,
          "nothing held, nothing moves");

    rr::Controls turn;
    turn.turn_left = true;
    check(steered(start, turn).heading == 4, "3.5 rounds to even");
    check(steered(steered(start, turn), turn).heading == 8, "and again");
    turn = {};
    turn.turn_right = true;
    check(steered(start, turn).heading == 252, "a heading is a byte");

    rr::Controls scroll;
    scroll.up = true;
    check(steered(start, scroll).y == 3945 && steered(start, scroll).x == 4000, "up scrolls towards -y");
    scroll = {};
    scroll.right = true;
    check(steered(start, scroll).x == 4055, "right scrolls towards +x");
    rr::Camera edge = start;
    edge.x = 300;
    scroll = {};
    scroll.left = true;
    check(steered(edge, scroll).x == 300, "300 from the edge of the map it stops");
    edge.x = 100000;
    check(steered(edge, {}).x == 200 * 39 - 300, "on both sides");

    rr::Controls zoom;
    zoom.zoom_in = true;
    check(steered(start, zoom).z == -1000, "no nearer than max_zoom");
    zoom = {};
    zoom.zoom_out = true;
    check(steered(start, zoom).z == -1050, "farther by zoom_speed");

    rr::Controls tilt;
    tilt.tilt_down = true;
    check(steered(start, tilt).pitch == -26, "1.5 rounds to even");
    rr::Camera flat = start;
    flat.pitch = -10;
    tilt = {};
    tilt.tilt_up = true;
    check(steered(flat, tilt).pitch == -10, "the pitch ends at -10");
}

RE_TEST(camera_controls_from_keys_and_pointer) {
    check(rr::controls_of({0x2E, 0x26}, 320, 240).turn_left && rr::controls_of({0x26}, 320, 240).up, "keys");
    check(rr::controls_of({}, 0, 240).left && rr::controls_of({}, 639, 240).right, "left and right edge");
    check(rr::controls_of({}, 320, 4).up && rr::controls_of({}, 320, 475).down, "top and bottom edge");
    const rr::Controls outside = rr::controls_of({}, -1, -1);
    check(!outside.left && !outside.up, "a pointer outside does nothing");
}

RE_TEST(lgd_holds_four_bases) {
    std::vector<uint8_t> data(560);
    const float at[3] = {7100, 900, 0};
    const int32_t rings = 3;
    data[0x8c] = 3;
    std::memcpy(&data[0x8c + 0x0c], at, sizeof(at));
    std::memcpy(&data[0x8c + 0x28], &rings, sizeof(rings));
    const std::vector<rr::Base> bases = rr::parse_lgd(data);
    check(bases.size() == 4 && bases[0].state == 0, "four records, the first one empty");
    check(bases.size() == 4 && bases[1].state == 3 && bases[1].x == 7100 && bases[1].y == 900 && bases[1].rings == 3,
          "the second one");
}

// The shots are left in mission-shots next to the test program, for tools/oracle_compare.py against the run of the
// original with tools/oracle/scenarios/mission.txt (docs/slice.md). The steps here are those of the scenario.
RE_TEST_DATA(mission_a1_runs_and_renders) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::Window window(L"test", 640, 480);
    const auto soft = rr::make_soft_renderer(nullptr);
    const auto d3d9 = rr::make_d3d9_renderer(window.handle());
    if (!d3d9) return check(false, "Direct3D 9 device");
    rr::Mission software(paks, 0, 1, *soft), hardware(paks, 0, 1, *d3d9);

    const std::wstring folder = rr::test::exe_folder() + L"\\mission-shots";
    CreateDirectoryW(folder.c_str(), nullptr);
    const auto run = [&](const std::set<int>& keys, int frames) {
        for (int i = 0; i < frames; ++i) {
            software.frame(rr::controls_of(keys, 320, 240));
            hardware.frame(rr::controls_of(keys, 320, 240));
        }
    };
    const auto picture = [](rr::Mission& mission, rr::Renderer& renderer) {
        rr::Image image;
        if (renderer.begin_frame(640, 480, 0xFF000000u)) {
            mission.draw();
            renderer.end_frame(&image);
        }
        for (uint32_t& pixel : image.pixels) pixel = rr::rgb565(pixel);
        return image;
    };
    const auto shot = [&](const wchar_t* name) {
        const rr::Image left = picture(software, *soft), right = picture(hardware, *d3d9);
        check(left.pixels.size() == 640 * 480 && right.pixels.size() == left.pixels.size(), "640x480");
        if (left.pixels.size() != right.pixels.size()) return;
        size_t differ = 0;
        for (size_t i = 0; i < left.pixels.size(); ++i) differ += left.pixels[i] != right.pixels[i];
        const std::string what(name, name + wcslen(name));
        check(differ <= rr::test::renderer_slack(left.pixels.size()), what + ": both renderers, " + std::to_string(differ) + " pixels differ");
        check(rr::write_png(folder + L"\\" + name + L".png", left), "picture written");
        const rr::Camera& c = software.camera();
        re::test::progress(("camera " + what + " h " + std::to_string(c.heading) + " p " + std::to_string(c.pitch) +
                            " x " + std::to_string(c.x) + " y " + std::to_string(c.y) + " z " + std::to_string(c.z))
                               .c_str(),
                           1, 1);
    };

    check(software.flying(), "the camera starts on its way to the base");
    run({0x2E}, 1);  // held keys do nothing on the way
    run({}, 599);
    check(!software.flying(), "and arrives");
    shot(L"06-a1-start");
    run({0x26, 0x27}, 30);
    run({}, 60);
    shot(L"07-a1-moved");
    run({0x2E}, 20);
    run({}, 60);
    shot(L"08-a1-turned");
    run({0x21}, 8);
    run({}, 60);
    shot(L"09-a1-zoomed");
    run({0x24}, 8);
    run({}, 60);
    shot(L"10-a1-tilted");
}
