// The view of a mission: its camera and what it draws.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "assets/pak.h"
#include "game/mission.h"
#include "gfx/image.h"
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

namespace {

// A mission run by both renderers side by side. The shots are left in mission-shots next to the test program, for
// tools/oracle_compare.py against the runs of the original (docs/slice.md).
struct Pair {
    rr::PakSet paks;
    rr::Window window{"test", 640, 480};
    std::unique_ptr<rr::Renderer> soft = rr::make_soft_renderer(nullptr);
    std::unique_ptr<rr::Renderer> d3d9 = rr::test::other_renderer(window.handle());
    std::unique_ptr<rr::Mission> software, hardware;
    const std::string folder = rr::test::exe_folder() + "/mission-shots";

    explicit Pair(const std::string& game, int level = 1, unsigned boosters = 0)
        : paks(rr::find_pak_folder(rr::test::path_of_argument(game))) {
        rr::test::make_folder(folder);
        if (!d3d9) return;
        software = std::make_unique<rr::Mission>(paks, 0, level, *soft, rr::Purchases{boosters});
        hardware = std::make_unique<rr::Mission>(paks, 0, level, *d3d9, rr::Purchases{boosters});
    }

    // The picture at this count of the mission, from both renderers.
    rr::Image at(int frames, const std::string& what) {
        for (rr::Mission* m : {software.get(), hardware.get()}) m->set_frames(frames);
        shot(what);
        return picture(*software, *soft);
    }

    void run(const std::set<int>& keys, int frames) {
        for (int i = 0; i < frames; ++i) {
            software->frame(rr::controls_of(keys, 320, 240));
            hardware->frame(rr::controls_of(keys, 320, 240));
        }
    }

    static rr::Image picture(rr::Mission& mission, rr::Renderer& renderer) {
        rr::Image image;
        if (renderer.begin_frame(640, 480, 0xFF000000u)) {
            mission.draw();
            renderer.end_frame(&image);
        }
        for (uint32_t& pixel : image.pixels) pixel = rr::rgb565(pixel);
        return image;
    }

    void shot(const std::string& what) {
        const rr::Image left = picture(*software, *soft), right = picture(*hardware, *d3d9);
        check(left.pixels.size() == 640 * 480 && right.pixels.size() == left.pixels.size(), "640x480");
        if (left.pixels.size() != right.pixels.size()) return;
        size_t differ = 0;
        for (size_t i = 0; i < left.pixels.size(); ++i) differ += left.pixels[i] != right.pixels[i];
        check(differ <= rr::test::renderer_slack(left.pixels.size()),
              what + ": both renderers, " + std::to_string(differ) + " pixels differ");
        check(rr::write_png(folder + "/" + rr::test::path_of_argument(what) + ".png", left), "picture written");
        const rr::Camera& c = software->camera();
        re::test::progress(("camera " + what + " h " + std::to_string(c.heading) + " p " + std::to_string(c.pitch) +
                            " x " + std::to_string(c.x) + " y " + std::to_string(c.y) + " z " + std::to_string(c.z))
                               .c_str(),
                           1, 1);
    }
};

size_t differences(const rr::Image& a, const rr::Image& b) {
    size_t differ = 0;
    for (size_t i = 0; i < a.pixels.size() && i < b.pixels.size(); ++i) differ += a.pixels[i] != b.pixels[i];
    return differ;
}

void look_at(Pair& pair, float x, float y) {
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        rr::Camera camera = m->camera();
        camera.x = x, camera.y = y;
        m->look(camera);
    }
}

}  // namespace

// The steps are those of tools/oracle/scenarios/mission.txt.
RE_TEST_DATA(mission_a1_runs_and_renders) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");

    check(pair.software->flying(), "the camera starts on its way to the base");
    pair.run({0x2E}, 1);  // held keys do nothing on the way
    pair.run({}, 599);
    check(!pair.software->flying(), "and arrives");
    pair.shot("06-a1-start");
    pair.run({0x26, 0x27}, 30);
    pair.run({}, 60);
    pair.shot("07-a1-moved");
    pair.run({0x2E}, 20);
    pair.run({}, 60);
    pair.shot("08-a1-turned");
    pair.run({0x21}, 8);
    pair.run({}, 60);
    pair.shot("09-a1-zoomed");
    pair.run({0x24}, 8);
    pair.run({}, 60);
    pair.shot("10-a1-tilted");
}

// As tools/oracle/scenarios/mission3.txt: the weapon bonuses, the defense bonuses of the computer and, later, its
// erasers on them. The camera moves by the right clicks on the map display of the scenario.
RE_TEST_DATA(mission_3_draws_its_bonuses) {
    Pair pair(game_dir, 3);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    pair.shot("m3-start");
    const auto right_click = [&](int x, int y) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            m->input({rr::Event::Type::kRightClick, x, y, 0}, {});
        pair.run({}, 130);
    };
    right_click(567, 64);
    pair.shot("m3-weapon");
    right_click(586, 94);
    pair.shot("m3-defense");
    pair.run({}, 3000);
    pair.shot("m3-erasers");
}

// The discharge of a buzzer and a robot in the hop of the magnetic head, in both renderers.
RE_TEST_DATA(mission_5_draws_a_discharge_and_a_thrown_robot) {
    Pair pair(game_dir, 5);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    const rr::World& world = *pair.software->world();
    // Two times six free cells in a row, three rows apart, with nobody near.
    rr::Tile at{-1, -1};
    const rr::Grid& grid = world.grid();
    for (int y = 8; at.x < 0 && y < grid.height - 8; ++y)
        for (int x = 4; at.x < 0 && x < grid.width - 10; ++x) {
            bool fits = true;
            for (int i = 0; i < 6; ++i)
                fits &= grid.free({x + i, y}, rr::legs_mask(0)) && grid.free({x + i, y + 3}, rr::legs_mask(0));
            for (const rr::Robot& r : world.robots()) fits &= std::abs(static_cast<int>(r.y) / 200 - y) >= 8;
            if (fits) at = {x, y};
        }
    if (at.x < 0) return check(false, "A5 has such a place");
    size_t victim = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        m->world()->place(0, 11, 0, at);
        m->world()->place(2, 0, 0, {at.x + 1, at.y});
        m->world()->place(0, 5, 0, {at.x, at.y + 3});
        victim = m->world()->place(2, 0, 0, {at.x + 1, at.y + 3});
    }
    look_at(pair, (at.x + 1) * 200.0f, (at.y + 2) * 200.0f);
    const auto pink = [&] {
        const rr::Image seen = Pair::picture(*pair.software, *pair.soft);
        return std::count_if(seen.pixels.begin(), seen.pixels.end(), [](uint32_t p) {
            return (p >> 16 & 255) > 120 && (p & 255) > 60 && (p >> 16 & 255) > (p >> 8 & 255) + 50;
        });
    };
    const auto calm = pink();
    const auto discharging = [&] {
        return std::any_of(world.shots().begin(), world.shots().end(),
                           [](const rr::Shot& shot) { return shot.weapon == 11 && shot.delay == 0; });
    };
    bool hopped = false, zapped = false;
    for (int frame = 0; frame < 1200 && !(hopped && zapped); ++frame) {
        pair.run({}, 1);
        if (!hopped && world.robots()[victim].lift > 10) pair.shot("magnet-thrown"), hopped = true;
        if (!zapped && discharging()) {
            pair.run({}, 4);
            check(pink() > calm + 100,
                  "the ribbon is pink: " + std::to_string(pink()) + " after " + std::to_string(calm));
            pair.shot("buzzer");
            zapped = true;
        }
    }
    check(hopped && zapped, "both happened");
}

// As tools/oracle/scenarios/mission4.txt: the start, and the own base behind its gates.
RE_TEST_DATA(mission_4_draws_its_gates) {
    Pair pair(game_dir, 4);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    pair.shot("m4-start");
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
        m->input({rr::Event::Type::kRightClick, 546, 53, 0}, {});
    pair.run({}, 130);
    pair.shot("m4-base");
}

// A robot on the switch in front of the second gate of mission A4: green mesh, light and floor spot, and dark again
// once it has walked off. The ring was compared with tools/oracle/scenarios/switch.txt.
RE_TEST_DATA(a_pressed_floor_switch_glows_green) {
    Pair pair(game_dir, 4);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    look_at(pair, 7 * 200.0f + 100, 21 * 200.0f + 100);
    pair.run({}, 1);
    // The strongly green pixels about the middle of the picture, clear of the vortex of the own base, in both
    // renderers alike. Only there: at the sides the two differ in a few texel edges of the floor under the water.
    const auto green = [&] {
        const rr::Image seen = Pair::picture(*pair.software, *pair.soft);
        const rr::Image other = Pair::picture(*pair.hardware, *pair.d3d9);
        int count = 0;
        size_t differ = 0;
        for (int row = 170; row < 300; ++row)
            for (int col = 250; col < 390; ++col) {
                const uint32_t p = seen.pixels[row * 640 + col];
                const int r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255;
                count += g > 120 && g > r + 40 && g > b + 40;
                differ += p != other.pixels[row * 640 + col];
            }
        check(differ <= rr::test::renderer_slack(640 * 480), "both renderers, " + std::to_string(differ) + " differ");
        return count;
    };
    const int dark = green();
    std::vector<size_t> holders;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
        holders.push_back(m->world()->place(0, 0, 0, {7, 21}));
    pair.run({}, 170);  // past the glow a new robot appears in
    const int lit = green();
    check(rr::write_png(pair.folder + "/switch-lit.png", Pair::picture(*pair.software, *pair.soft)), "picture written");
    check(lit > dark + 1500, "green " + std::to_string(dark) + " to " + std::to_string(lit));
    size_t i = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
        check(m->world()->move(holders[i++], {7, 18}), "it walks off");
    pair.run({}, 500);
    check(pair.software->world()->glows().empty(), "no glow left");
    check(green() < dark + 300, "green " + std::to_string(green()) + " again");
}

// As tools/oracle/scenarios/mission5.txt: the start of missions 5 and 6 and one later view of each.
RE_TEST_DATA(missions_5_and_6_draw_their_views) {
    for (const auto& [level, x, y, name] : {std::tuple{5, 590, 67, "m5-fans"}, std::tuple{6, 598, 55, "m6-enemies"}}) {
        Pair pair(game_dir, level);
        if (!pair.d3d9) return check(false, "Direct3D 9 device");
        pair.run({}, 600);
        pair.shot("m" + std::to_string(level) + "-start");
        if (level == 6) {
            // The own base has one stage left: only the red ring turns, no yellow or green one.
            const rr::Image seen = Pair::picture(*pair.software, *pair.soft);
            int red = 0, green = 0;
            for (int row = 170; row < 210; ++row)
                for (int col = 260; col < 370; ++col) {
                    const uint32_t p = seen.pixels[row * 640 + col];
                    red += p >> 16 & 255, green += p >> 8 & 255;
                }
            check(green * 2 < red,
                  "the vortex is red, green " + std::to_string(green) + " of red " + std::to_string(red));
        }
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            m->input({rr::Event::Type::kRightClick, x, y, 0}, {});
        pair.run({}, 130);
        pair.shot(name);
    }
}

// The computer's base of mission A2 is shot down: a lost stage sends out three red rings without fire of its own and
// shakes the camera; the third one takes the base, which goes up in fire.
RE_TEST_DATA(a_blown_base_draws_its_rings) {
    Pair pair(game_dir, 2);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    const rr::World& world = *pair.software->world();
    const rr::Tile base = world.base(1).at;
    look_at(pair, base.x * 200.0f + 100, base.y * 200.0f + 100);
    pair.run({}, 1);
    const auto red = [&] {
        const rr::Image seen = Pair::picture(*pair.software, *pair.soft);
        return std::count_if(seen.pixels.begin(), seen.pixels.end(),
                             [](uint32_t p) { return (p >> 16 & 255) > 150 && (p >> 8 & 255) < 60 && (p & 255) < 60; });
    };
    for (int stage = 3; stage >= 1; --stage) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            for (const size_t i : rr::test::gather(*m->world(), 0, 1, base, 12))
                m->world()->move(i, {base.x + 1, base.y});
        const float heading = pair.software->camera().heading;
        const auto calm = red();
        for (int frame = 0; frame < 4000 && world.base(1).stages == stage; ++frame) pair.run({}, 1);
        check(world.base(1).stages == stage - 1, "stage " + std::to_string(stage) + " blows up");
        check(world.waves().size() == (stage > 1 ? 3u : 4u), "its rings start");
        const std::string name = stage > 1 ? "wave-stage" + std::to_string(stage) : "wave-fall";
        // The pictures at the heading from before: how far the shake has turned it is chance, and at some headings the
        // two renderers differ in more pixels of the ground on the edge of a texel than renderer_slack allows.
        const auto straight = [&](const std::string& what) {
            const rr::Camera shaken = pair.software->camera();
            rr::Camera still = shaken;
            still.heading = heading;
            for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->look(still);
            pair.shot(what);
            for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->look(shaken);
        };
        pair.run({}, 23);
        straight(name + "-a");
        pair.run({}, 27);
        check(red() > calm + 5000, "the rings are red: " + std::to_string(red()) + " after " + std::to_string(calm));
        straight(name + "-b");
        pair.run({}, 200);
        check(world.waves().empty(), "and are gone");
        check(red() < calm + 5000, "with their light: " + std::to_string(red()));
        if (stage == 3) check(pair.software->camera().heading != heading, "the camera has shaken");
    }
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->input({rr::Event::Type::kKey, 0, 0, 0x0D}, {});
    pair.run({}, 30);
    const float quarter = pair.software->camera().heading;
    check(static_cast<int>(quarter) % 64 == 0, "Enter turns it to a quarter: " + std::to_string(quarter));
}

// As tools/oracle/scenarios/mission7.txt: the start of missions 7 and 8 and one later view of each.
RE_TEST_DATA(missions_7_and_8_draw_their_views) {
    for (const auto& [level, x, y, name] : {std::tuple{7, 565, 57, "m7-gate"}, std::tuple{8, 570, 49, "m8-squad"}}) {
        Pair pair(game_dir, level);
        if (!pair.d3d9) return check(false, "Direct3D 9 device");
        pair.run({}, 600);
        pair.shot("m" + std::to_string(level) + "-start");
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            m->input({rr::Event::Type::kRightClick, x, y, 0}, {});
        pair.run({}, 130);
        pair.shot(name);
    }
}

// As tools/oracle/scenarios/spots.txt: SPOT1 of mission 4 sweeps the floor, SPOT3 of mission 8 pulses orange. The
// counts are those the oracle read from its frame counter.
RE_TEST_DATA(spotlights_light_the_floor) {
    const auto click = [](Pair& pair, int x, int y) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            m->input({rr::Event::Type::kRightClick, x, y, 0}, {});
        pair.run({}, 130);
    };
    // Pixels a good deal more orange than grey: the light of a SPOT3 on the floor.
    const auto orange = [](const rr::Image& seen) {
        return std::count_if(seen.pixels.begin(), seen.pixels.end(), [](uint32_t p) {
            const int r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255;
            return r > 60 && r > 2 * b && r > g + 15;
        });
    };
    {
        Pair pair(game_dir, 4);
        if (!pair.d3d9) return check(false, "Direct3D 9 device");
        pair.run({}, 600);
        pair.at(3149, "spot-m4-start");
        click(pair, 571, 95);
        const rr::Image first = pair.at(3289, "spot-m4");
        const rr::Image later = pair.at(3349, "spot-m4-later");
        check(differences(first, later) > 2000, "the spot sweeps: " + std::to_string(differences(first, later)));
    }
    Pair pair(game_dir, 8);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    pair.at(6757, "spot-m8-start");
    click(pair, 570, 49);
    pair.at(6897, "spot-m8-squad");
    pair.at(6913, "spot-m8-squad-later");
    click(pair, 559, 60);
    pair.at(7053, "spot-m8-spot");
    pair.at(7085, "spot-m8-spot-later");
    // Strongest at a quarter of 64 pictures, weakest at 0.
    const rr::Image bright = pair.at(64 * 100 + 32, "spot-m8-bright");
    const rr::Image dim = pair.at(64 * 100, "spot-m8-dim");
    check(orange(bright) > orange(dim) + 2000,
          "the light pulses: " + std::to_string(orange(bright)) + " against " + std::to_string(orange(dim)));
}

// As tools/oracle/scenarios/mission9.txt: the start of missions 9 and 10 and the computer's base a while later.
RE_TEST_DATA(missions_9_and_10_draw_their_views) {
    for (const auto& [level, x, y] : {std::tuple{9, 584, 55}, std::tuple{10, 581, 66}}) {
        Pair pair(game_dir, level);
        if (!pair.d3d9) return check(false, "Direct3D 9 device");
        const std::string name = "m" + std::to_string(level);
        pair.run({}, 600);
        pair.shot(name + "-start");
        pair.run({}, 3000);
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            m->input({rr::Event::Type::kRightClick, x, y, 0}, {});
        pair.run({}, 130);
        pair.shot(name + "-computer");
    }
}

// As tools/oracle/scenarios/mission11.txt: the start of missions 11 and 12, later the base of the second computer
// and the place the jet cars stood.
RE_TEST_DATA(missions_11_and_12_draw_their_views) {
    for (const auto& [level, x, y, wait, later] :
         {std::tuple{11, 583, 91, 3000, "m11-computer"}, std::tuple{12, 583, 94, 600, "m12-later"}}) {
        Pair pair(game_dir, level);
        if (!pair.d3d9) return check(false, "Direct3D 9 device");
        pair.run({}, 600);
        pair.shot("m" + std::to_string(level) + "-start");
        pair.run({}, wait);
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            m->input({rr::Event::Type::kRightClick, x, y, 0}, {});
        pair.run({}, 130);
        pair.shot(later);
    }
}

// As tools/oracle/scenarios/mission13.txt: the start of missions 13 and 14 and later the base of the computer, in 13
// with the rail cars around it.
RE_TEST_DATA(missions_13_and_14_draw_their_views) {
    for (const auto& [level, x, y, wait, later] :
         {std::tuple{13, 573, 78, 600, "m13-cars"}, std::tuple{14, 575, 55, 900, "m14-computer"}}) {
        Pair pair(game_dir, level);
        if (!pair.d3d9) return check(false, "Direct3D 9 device");
        pair.run({}, 600);
        pair.shot("m" + std::to_string(level) + "-start");
        pair.run({}, wait);
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
            m->input({rr::Event::Type::kRightClick, x, y, 0}, {});
        pair.run({}, 130);
        pair.shot(later);
    }
}

// As tools/oracle/scenarios/mission15.txt: the start of mission 15 and later the base of the computer with its guards.
RE_TEST_DATA(mission_15_draws_its_views) {
    Pair pair(game_dir, 15);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    pair.shot("m15-start");
    pair.run({}, 4000);
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
        m->input({rr::Event::Type::kRightClick, 601, 107, 0}, {});
    pair.run({}, 130);
    pair.shot("m15-computer");
}

// A whirlwind with what it carries and an infected robot, on open ground of mission 15.
RE_TEST_DATA(mission_15_draws_a_whirlwind_and_the_infected) {
    Pair pair(game_dir, 15);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        m->world()->place(1, rr::kHolo, rr::kSnailLegs, {12, 31});
        m->world()->place(0, rr::kForceField, 0, {15, 31});
        m->world()->place(1, rr::kInfector, rr::kSnailLegs, {18, 31});
        m->world()->place(0, rr::kForceField, 0, {20, 31});
    }
    const rr::World& world = *pair.software->world();
    const auto carried = [&] {
        for (const rr::Robot& r : world.robots())
            if (r.carried) return true;
        return false;
    };
    const auto ill = [&] {
        for (const rr::Robot& r : world.robots())
            if (!r.dead && r.infected > 0) return true;
        return false;
    };
    for (int i = 0; i < 1200 && !carried(); ++i) pair.run({}, 1);
    check(carried(), "one in the air");
    look_at(pair, 15 * 200.0f, 31 * 200.0f + 100);
    pair.run({}, 4);
    pair.shot("m15-whirlwind");
    for (int i = 0; i < 1200 && !ill(); ++i) pair.run({}, 1);
    check(ill(), "one ill");
    look_at(pair, 19 * 200.0f, 31 * 200.0f + 100);
    pair.run({}, 4);
    pair.shot("m15-infected");
}

// The two standing beams of a laser with the weapon bonus, with the smoke at their end, and the balls of an infector
// with their glow and trails, on the same open ground.
RE_TEST_DATA(mission_15_draws_the_boosted_laser_and_the_infector) {
    Pair pair(game_dir, 15);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        const size_t laser = m->world()->place(1, 8 /* laser */, rr::kSnailLegs, {12, 31});
        const_cast<rr::Robot&>(m->world()->robots()[laser]).bonuses |= 1 << rr::kWeaponBonus;
        m->world()->place(0, 1 /* rocket launcher */, 0, {15, 31});
        const size_t infector = m->world()->place(1, rr::kInfector, rr::kSnailLegs, {18, 36});
        // The computer sends a new robot of its own somewhere: the order to attack keeps this one at it.
        m->world()->attack(infector, m->world()->place(0, 1 /* rocket launcher */, 0, {20, 36}));
    }
    const rr::World& world = *pair.software->world();
    const auto flying = [&](int weapon, int age) -> const rr::Shot* {
        for (const rr::Shot& s : world.shots())
            if (s.weapon == weapon && s.age >= age) return &s;
        return nullptr;
    };
    // Whichever comes first is taken first: the beam once it has grown (full length, trembling end, smoke), the balls
    // once their trails are some places long.
    bool beam = false, ball = false;
    for (int i = 0; i < 2400 && !(beam && ball); ++i) {
        pair.run({}, 1);
        if (const rr::Shot* s = beam ? nullptr : flying(8, 8)) {
            beam = s->beam;
            look_at(pair, 13 * 200.0f + 100, 31 * 200.0f + 100);
            pair.run({}, 4);
            pair.shot("m15-beam");
        }
        if (const rr::Shot* s = ball ? nullptr : flying(rr::kInfector, 3)) {
            ball = true;
            look_at(pair, s->x, s->y);
            pair.run({}, 1);
            pair.shot("m15-infector");
        }
    }
    check(beam, "a beam stands");
    check(ball, "an infector has fired");
}

// A nitrogrenade over the water of mission 5: in flight, its cloud, and the ice with what froze on and beside it.
RE_TEST_DATA(mission_5_draws_the_nitrogrenade_and_the_ice) {
    Pair pair(game_dir, 5);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    size_t thrower = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        thrower = m->world()->place(0, rr::kNitro, 0 /* two legs */, {15, 10});
        m->world()->place(1, 0 /* chain gun */, 0, {14, 11});
        // Nobody else shoots, so that the picture keeps them.
        for (const rr::Robot& r : m->world()->robots()) const_cast<rr::Robot&>(r).passive = true;
    }
    const rr::World& world = *pair.software->world();
    look_at(pair, 15 * 200.0f + 100, 12 * 200.0f + 100);
    pair.run({}, 80);
    pair.shot("nitro-before");
    // Onto dry ground first: there it leaves its cloud.
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
        m->world()->salute(thrower, 13 * 200.0f + 100, 10 * 200.0f + 100);
    pair.run({}, 30);
    pair.shot("nitro-flight");
    const auto cloud = [&] {
        for (const rr::Blast& b : world.blasts())
            if (b.cloud) return true;
        return false;
    };
    for (int i = 0; i < 600 && !cloud(); ++i) pair.run({}, 1);
    check(cloud(), "it has burst");
    pair.run({}, 12);
    pair.shot("nitro-cloud");
    // Then onto the water, with another robot swimming in it.
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        m->world()->place(1, 0, 1 /* four legs */, {17, 13});
        m->world()->salute(thrower, 15 * 200.0f + 100, 13 * 200.0f + 100);
    }
    for (int i = 0; i < 600 && !world.icy(); ++i) pair.run({}, 1);
    check(world.icy(), "the water freezes");
    pair.run({}, 100);
    pair.shot("nitro-ice");
}

// A beam between two force fields, an amphibian and a hovercraft on the water of mission 10.
RE_TEST_DATA(mission_10_draws_a_force_field_and_what_floats) {
    Pair pair(game_dir, 10);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    const rr::Grid& grid = pair.software->world()->grid();
    const auto wet = [&](rr::Tile t) { return grid.inside(t) && (grid.at(t) & rr::kWater) != 0; };
    rr::Tile water{-1, -1};
    int nearest = 1 << 30;
    for (int row = 2; row < grid.height - 2; ++row)
        for (int column = 2; column < grid.width - 4; ++column) {
            const int apart = (column - 7) * (column - 7) + (row - 7) * (row - 7);
            if (apart < nearest && wet({column, row}) && wet({column + 2, row}) && wet({column + 1, row}))
                water = {column, row}, nearest = apart;
        }
    if (water.x < 0) return check(false, "water on the map");
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        m->world()->place(0, rr::kForceField, 0, {3, 7});
        m->world()->place(0, rr::kForceField, 0, {7, 7});
        m->world()->place(0, 0, 5, water);
        m->world()->place(0, 0, 13, {water.x + 2, water.y});
    }
    pair.run({}, 60);
    check(!pair.software->world()->fields().empty(), "the beam is up");
    look_at(pair, 5 * 200.0f + 100, 7 * 200.0f + 150);
    pair.shot("m10-field");
    look_at(pair, (water.x + 1) * 200.0f + 100, water.y * 200.0f + 100);
    pair.shot("m10-water");
}

// The oil of two oilers on open ground, the second with the weapon bonus of mission 8.
RE_TEST_DATA(mission_8_draws_oil) {
    Pair pair(game_dir, 8);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        m->world()->place(0, 4, 4, {17, 22});
        m->world()->place(2, 0, 0, {17, 25});
        m->world()->place(0, 4, 4, {19, 25});  // on the bonus
        m->world()->place(2, 0, 0, {22, 25});
    }
    const rr::World& world = *pair.software->world();
    for (int i = 0; i < 2000 && world.puddles().size() < 2; ++i) pair.run({}, 1);
    if (world.puddles().size() < 2) return check(false, "both spill their oil");
    pair.run({}, 60);
    look_at(pair, 19 * 200.0f, 25 * 200.0f);
    pair.shot("m8-oil");
}

// A mined robot carries the seconds it has left.
RE_TEST_DATA(mission_4_draws_a_mine) {
    Pair pair(game_dir, 4);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 6400);  // the lasers of the escort lie in wait by now
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->world()->place(0, 3, 3, {11, 38});
    const rr::World& world = *pair.software->world();
    const auto mined = [&] {
        return std::find_if(world.robots().begin(), world.robots().end(),
                            [](const rr::Robot& r) { return r.mine > 0; });
    };
    for (int i = 0; i < 2000 && mined() == world.robots().end(); ++i) pair.run({}, 1);
    if (mined() == world.robots().end()) return check(false, "a robot is mined");
    look_at(pair, mined()->x, mined()->y);
    pair.shot("m4-mine");
}

// The cube of A11 in its states, placed where the original was traced (tools/oracle/scenarios/cube.txt): folded, while
// it unfolds and unfolded, then rolling off.
RE_TEST_DATA(mission_a11_draws_the_cube_unfolding) {
    Pair pair(game_dir, 11);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    pair.run({0x28}, 5);  // the arrow down, the cube is to stand in the middle
    size_t cube = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        const rr::World& world = *m->world();
        const uint32_t mask = rr::legs_mask(rr::kCubeLegs);
        const auto open = [&](int x, int y) { return world.grid().inside({x, y}) && world.grid().free({x, y}, mask); };
        // The free cell with free cells beside it that is nearest to the ground before the base.
        const rr::Tile at{world.base(0).at.x, world.base(0).at.y - 3};
        rr::Tile spot{-1, -1};
        for (int ring = 0; ring < 12 && spot.x < 0; ++ring)
            for (int y = at.y - ring; y <= at.y + ring && spot.x < 0; ++y)
                for (int x = at.x - ring; x <= at.x + ring; ++x)
                    if (open(x, y) && open(x - 1, y) && open(x + 1, y) && open(x, y - 1) && open(x, y + 1)) {
                        spot = {x, y};
                        break;
                    }
        check(spot.x >= 0, "a free spot");
        cube = m->world()->place(0, 0, rr::kCubeLegs, spot);
    }
    const auto robot = [&] { return pair.software->world()->robots()[cube]; };
    pair.run({}, 100);  // unfolded and past the glow of its appearing, the pictures are taken as it folds up
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        const rr::Robot& r = m->world()->robots()[cube];
        check(m->world()->move(cube, {static_cast<int>(r.x) / 200 - 1, static_cast<int>(r.y) / 200}), "a way");
    }
    std::vector<rr::Image> pictures;
    for (const int morph : {5, 15, 25, 30}) {
        for (int i = 0; i < 300 && robot().morph < morph; ++i) pair.run({}, 1);
        check(robot().morph == morph, "at " + std::to_string(morph));
        const std::string name = "cube-" + std::to_string(morph);
        pair.shot(name);
        pictures.push_back(pair.picture(*pair.software, *pair.soft));
    }
    for (size_t i = 1; i < pictures.size(); ++i)
        check(differences(pictures[i - 1], pictures[i]) > 100, "it changes its shape");
}

// rr_soft.exe 0x4f4da0: a cube that has rolled a cell throws up dust, grey clouds about it (the original draws them in
// the run of tools/oracle/scenarios/dust.txt).
RE_TEST_DATA(mission_a11_draws_the_dust_of_a_cube) {
    Pair pair(game_dir, 11);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    pair.run({0x28}, 5);
    size_t cube = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        const rr::World& world = *m->world();
        const uint32_t mask = rr::legs_mask(rr::kCubeLegs);
        const auto open = [&](int x, int y) { return world.grid().inside({x, y}) && world.grid().free({x, y}, mask); };
        const rr::Tile at{world.base(0).at.x, world.base(0).at.y - 3};
        rr::Tile spot{-1, -1};
        for (int ring = 0; ring < 12 && spot.x < 0; ++ring)
            for (int y = at.y - ring; y <= at.y + ring && spot.x < 0; ++y)
                for (int x = at.x - ring; x <= at.x + ring; ++x)
                    if (open(x, y) && open(x - 1, y)) {
                        spot = {x, y};
                        break;
                    }
        check(spot.x >= 0, "a free spot");
        cube = m->world()->place(0, 0, rr::kCubeLegs, spot);
        check(m->world()->move(cube, {spot.x - 1, spot.y}), "a way");
    }
    const auto robot = [&] { return pair.software->world()->robots()[cube]; };
    // Bright and without colour, as the smoke is.
    const auto grey = [&](const std::string& what) {
        pair.shot(what);
        const rr::Image seen = pair.picture(*pair.software, *pair.soft);
        return std::count_if(seen.pixels.begin(), seen.pixels.end(), [](uint32_t p) {
            const int r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255;
            return std::min({r, g, b}) > 60 && std::max({r, g, b}) - std::min({r, g, b}) < 30;
        });
    };
    for (int i = 0; i < 300 && robot().hop < 28; ++i) pair.run({}, 1);
    const auto before = grey("dust-before");
    for (int i = 0; i < 100 && robot().dust_at < 0; ++i) pair.run({}, 1);
    check(robot().dust_at >= 0, "it lands");
    pair.run({}, 3);
    const auto landed = grey("dust-landed");
    check(landed > before + 500, "dust: " + std::to_string(before) + " grey pixels, then " + std::to_string(landed));
}

// rr_soft.exe 0x43cd85: a robot takes the light a shot throws on the floor, seen at the oracle as a blue tint on a
// robot while bolts of a laser fly past it.
RE_TEST_DATA(a_robot_takes_the_floor_light_of_a_shot) {
    Pair pair(game_dir, 2);  // the computer of A2 builds laser robots, so their parts are loaded
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    size_t shooter = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        rr::World& world = *m->world();
        const rr::Tile at{world.base(0).at.x, world.base(0).at.y - 4};
        shooter = world.place(0, 8, 8, at);  // a laser on two legs
        const size_t victim = world.place(1, 8, 8, {at.x + 3, at.y});
        check(world.attack(shooter, victim), "it can shoot");
    }
    const auto lit = [&] {
        const rr::Robot& robot = pair.software->world()->robots()[shooter];
        return pair.software->robot_light(robot.x, robot.y);
    };
    pair.shot("shot-light-before");
    const uint32_t calm = lit();
    for (int i = 0;
         i < 300 && (pair.software->world()->shots().empty() || pair.software->world()->shots()[0].delay > 0); ++i)
        pair.run({}, 1);
    check(!pair.software->world()->shots().empty(), "a bolt flies");
    pair.shot("shot-light");
    const uint32_t blue = lit();
    // It has walked a little meanwhile, over ground of another brightness: blue rises far more than red and green.
    const auto rise = [&](int shift) {
        return static_cast<int>(blue >> shift & 255) - static_cast<int>(calm >> shift & 255);
    };
    check(rise(0) > rise(16) + 60 && rise(0) > rise(8) + 60,
          "blue above all: " + std::to_string(calm) + ", then " + std::to_string(blue));
}

// The tracks of the caterpillar run while it takes a step, a picture every four frames (rr_soft.exe 0x43cc7b), and
// stand with it. Only the count of the frames changes between the pictures, the world stands.
RE_TEST_DATA(mission_a6_runs_the_tracks_of_a_caterpillar) {
    Pair pair(game_dir, 6);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    using rr::kCaterpillar;
    size_t tracks = 0;
    rr::Tile spot{-1, -1};
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        const rr::World& world = *m->world();
        const auto open = [&](int x, int y) {
            return world.grid().inside({x, y}) && world.grid().free({x, y}, rr::legs_mask(kCaterpillar));
        };
        // Open ground of 4 x 4 cells, the nearest to the ground before the base: nothing stands before the robot.
        const auto clear = [&](int x, int y) {
            bool all = true;
            for (int dx = 0; dx < 4; ++dx)
                for (int dy = -2; dy <= 1; ++dy) all = all && open(x + dx, y + dy);
            return all;
        };
        const rr::Tile at{world.base(0).at.x, world.base(0).at.y - 3};
        for (int ring = 0; ring < 20 && spot.x < 0; ++ring)
            for (int y = at.y - ring; y <= at.y + ring && spot.x < 0; ++y)
                for (int x = at.x - ring; x <= at.x + ring && spot.x < 0; ++x)
                    if (clear(x, y)) spot = {x, y};
        check(spot.x >= 0, "a free way");
        tracks = m->world()->place(0, 0, kCaterpillar, spot);
    }
    const auto robot = [&] { return pair.software->world()->robots()[tracks]; };
    pair.run({}, 100);  // past the glow of its appearing
    // What of the picture at this count lies in the box of the robot.
    const auto shown = [&](int frames, const std::string& what) {
        look_at(pair, robot().x, robot().y);
        const rr::Image whole = pair.at(frames, what);
        const rr::Box box = pair.software->box_of(robot()).value_or(rr::Box{});
        rr::Image cut;
        for (int y = std::max(0, static_cast<int>(box.y1)); y < std::min(480, static_cast<int>(box.y2)); ++y)
            for (int x = std::max(0, static_cast<int>(box.x1)); x < std::min(640, static_cast<int>(box.x2)); ++x)
                cut.pixels.push_back(whole.pixels.at(static_cast<size_t>(y) * 640 + x));
        check(cut.pixels.size() > 400, "the robot is in the picture");
        return cut;
    };
    const auto change = [&](const std::string& what) {
        const int frames = pair.software->frames() / 16 * 16 + 16;
        const rr::Image first = shown(frames, what + "-0"), next = shown(frames + 4, what + "-1");
        const rr::Image round = shown(frames + 16, what + "-4");
        check(differences(first, round) == 0, what + ": the same after four pictures of the tracks");
        return differences(first, next);
    };
    check(!robot().stepping && change("tracks-standing") == 0, "they stand with the robot");
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
        check(m->world()->move(tracks, {spot.x + 3, spot.y}), "a way");
    for (int i = 0; i < 300 && !robot().stepping; ++i) pair.run({}, 1);
    pair.run({}, 4);
    const size_t moved = change("tracks-walking");
    check(robot().stepping && moved > 50, "and run while it walks, " + std::to_string(moved) + " pixels");
}

// The flame below a jet pack (rr_soft.exe 0x44e7d0): a picture of its four every frame, only once the robot is more
// than 10 up, and none below other legs. Only the count of the frames changes between the pictures, the world stands.
RE_TEST_DATA(mission_a14_draws_the_flame_of_the_jet_pack) {
    Pair pair(game_dir, 14);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    using rr::kFourTires;
    // Open ground of 5 x 5 cells for each, the nearest to the base.
    const auto put = [&](int legs) {
        rr::Tile spot{-1, -1};
        size_t robot = 0;
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
            const rr::World& world = *m->world();
            const auto clear = [&](int x, int y) {
                bool all = true;
                for (int dx = -2; dx <= 2; ++dx)
                    for (int dy = -2; dy <= 2; ++dy)
                        all = all && world.grid().inside({x + dx, y + dy}) &&
                              world.grid().free({x + dx, y + dy}, rr::legs_mask(kFourTires));
                return all;
            };
            const rr::Tile at = world.base(0).at;
            for (int ring = 0; ring < 30 && spot.x < 0; ++ring)
                for (int y = at.y - ring; y <= at.y + ring && spot.x < 0; ++y)
                    for (int x = at.x - ring; x <= at.x + ring && spot.x < 0; ++x)
                        if (clear(x, y)) spot = {x, y};
            check(spot.x >= 0, "open ground");
            robot = m->world()->place(0, 0, legs, spot);
        }
        return robot;
    };
    // How much of the picture around the robot changes with the frame, and whether it is the same after four.
    const auto flicker = [&](size_t index, const std::string& what) {
        const rr::Robot robot = pair.software->world()->robots()[index];
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
            rr::Camera camera = m->camera();
            camera.x = robot.x, camera.y = robot.y;
            m->look(camera);
        }
        const rr::Box box = pair.software->box_of(robot).value_or(rr::Box{});
        const auto cut = [&](int frames) {
            const rr::Image whole = pair.at(frames, what + "-" + std::to_string(frames % 16));
            const int side = static_cast<int>(box.x2 - box.x1);
            rr::Image part;
            for (int y = std::max(0, static_cast<int>(box.y1)); y < std::min(480, static_cast<int>(box.y2) + side); ++y)
                for (int x = std::max(0, static_cast<int>(box.x1)); x < std::min(640, static_cast<int>(box.x2)); ++x)
                    part.pixels.push_back(whole.pixels.at(static_cast<size_t>(y) * 640 + x));
            check(part.pixels.size() > 400, "the robot is in the picture");
            return part;
        };
        const int frames = pair.software->frames() / 16 * 16 + 16;
        const rr::Image first = cut(frames);
        check(differences(first, cut(frames + 4)) == 0, what + ": the same after four frames");
        return differences(first, cut(frames + 1));
    };
    const size_t pack = put(rr::kJetPack);
    check(flicker(pack, "jet-ground") == 0, "no flame on the ground");
    pair.run({}, 100);
    const size_t flame = flicker(pack, "jet-flame");
    check(flame > 30, "a flame in the air, " + std::to_string(flame) + " pixels");
    const size_t tires = put(kFourTires);
    pair.run({}, 100);
    check(flicker(tires, "jet-tires") == 0, "none below other legs");
}

// As tools/oracle/scenarios/robots.txt: a robot at the base walks off, and a look at the robots of the enemy.
RE_TEST_DATA(mission_a1_draws_its_robots) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    rr::World& world = *pair.software->world();
    check(world.robots().size() == 9, "the robots of the .ir");
    size_t built = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) built = m->world()->place(0, 0, 0, {35, 2});
    // The appear effect: nothing of the robot at first, then a glow that fades in, is covered by one texture and fades
    // out, and after 768 ms the robot as the ground lights it. By the frames of the mission from the build on.
    const rr::Image appear_0 = pair.at(600, "appear-0");
    std::vector<rr::Image> appear;
    for (const int frames : {13, 6, 11, 14}) {  // 13, 19, 30 and 44 frames after the build
        pair.run({}, frames);
        const std::string name = "appear-" + std::to_string(appear.size() + 1);
        pair.shot(name);
        appear.push_back(pair.picture(*pair.software, *pair.soft));
    }
    pair.run({}, 6);
    pair.shot("robots-built");
    const rr::Image finished = pair.picture(*pair.software, *pair.soft);
    for (size_t i = 0; i < appear.size(); ++i)
        check(differences(appear[i], finished) > 50 && differences(appear[i], appear_0) > 0,
              "appear " + std::to_string(i + 1) + " shows the effect");
    check(differences(appear_0, finished) > 500, "and at first there is no robot");

    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) check(m->world()->move(built, {38, 6}), "a way");
    for (int i = 0; i < 100 && world.robots()[built].stride < 20; ++i) pair.run({}, 1);
    pair.shot("robots-walking");
    pair.run({}, 600);
    const rr::Robot& robot = world.robots()[built];
    // Where the original stops, and the frame its legs keep (trace of the scenario).
    check(
        std::fabs(robot.x - 7694.8f) < 1 && std::fabs(robot.y - 1296.4f) < 1 && robot.heading == 32,
        "arrived at " + std::to_string(robot.x) + " " + std::to_string(robot.y) + " " + std::to_string(robot.heading));
    check(11 + ((robot.stride + 1) / 2 - 11) % 39 == 23, "frame of the legs at stride " + std::to_string(robot.stride));
    pair.shot("robots-walked");

    // The start robots of the enemy, in the south.
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        rr::Camera camera = m->camera();
        camera.x = 2900, camera.y = 6052;  // where the click on the small map of the scenario ends
        m->look(camera);
    }
    pair.shot("robots-enemy");
}

// No run of the computer takes a weapon bonus, so here it lies on every cell but the posts.
RE_TEST_DATA(mission_3_draws_a_robot_with_both_bonuses) {
    Pair pair(game_dir, 3);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        for (int y = 0; y < m->world()->grid().height; ++y)
            for (int x = 0; x < m->world()->grid().width; ++x) m->world()->drop_bonus(rr::kWeaponBonus, {x, y});
        for (const rr::Tile post : {rr::Tile{7, 7}, {17, 6}, {20, 6}, {7, 14}})
            m->world()->drop_bonus(rr::kDefenseBonus, post);
    }
    pair.run({}, 4000);
    const auto& robots = pair.software->world()->robots();
    const auto boosted = std::find_if(robots.begin(), robots.end(), [](const rr::Robot& r) {
        return !r.dead && r.has(rr::kWeaponBonus) && r.has(rr::kDefenseBonus);
    });
    if (boosted == robots.end()) return check(false, "an eraser carries both bonuses");
    look_at(pair, boosted->x, boosted->y);
    pair.shot("m3-boosted");
}

// rr_soft.exe 0x43e7c0: the two afterimages of a robot with the speed bonus, and the flames on top of the muzzle flash
// of a chain gun with the weapon bonus.
RE_TEST_DATA(mission_a1_draws_what_the_bonuses_add) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    constexpr rr::Tile kHere{17, 12};
    size_t fast = 0, gunner = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        rr::World& world = *m->world();
        world.drop_bonus(rr::kSpeedBonus, kHere);
        world.drop_bonus(rr::kWeaponBonus, {kHere.x, kHere.y + 4});
        fast = world.place(0, 0, 0, kHere);
        gunner = world.place(2, 0, 0, {kHere.x, kHere.y + 4});
    }
    // Changes a robot of both missions for the next picture, without a tick.
    const auto set = [&](size_t robot, int bonuses, int fired) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
            rr::Robot& r = const_cast<rr::Robot&>(m->world()->robots()[robot]);
            r.bonuses = bonuses;
            r.fired = fired;
        }
    };
    const rr::World& world = *pair.software->world();
    const auto here = [&](size_t i) { look_at(pair, world.robots()[i].x, world.robots()[i].y); };

    here(fast);
    pair.run({}, 130);
    const int speed = 1 << rr::kSpeedBonus;
    rr::Image with = pair.at(1001, "speed-standing");
    set(fast, 0, -1);
    rr::Image without = pair.at(1001, "speed-standing-without");
    check(differences(with, without) == 0, "a robot that stands leaves none");
    set(fast, speed, -1);

    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->world()->move(fast, {kHere.x + 6, kHere.y});
    pair.run({}, 10);
    with = pair.at(1001, "speed-walking");
    set(fast, 0, -1);
    without = pair.at(1001, "speed-walking-without");
    check(differences(with, without) > 200, "afterimages: " + std::to_string(differences(with, without)));
    set(fast, speed, -1);

    here(gunner);
    pair.run({}, 130);
    const int weapon = 1 << rr::kWeaponBonus;
    // The glow over a robot with the weapon bonus (0x43f594).
    set(gunner, weapon, -1);
    with = pair.at(1001, "glow");
    set(gunner, 0, -1);
    without = pair.at(1001, "glow-without");
    check(differences(with, without) > 5000, "the glow: " + std::to_string(differences(with, without)) + " pixels");
    // What the flash of 16 ticks ago adds to the picture, with and without the bonus.
    size_t added[2];
    for (const bool armed : {false, true}) {
        const std::string name = armed ? "flash-big" : "flash-plain";
        set(gunner, armed ? weapon : 0, 16);
        with = pair.at(1001, name);
        set(gunner, armed ? weapon : 0, -1);
        without = pair.at(1001, name + "-without");
        added[armed] = differences(with, without);
    }
    check(added[0] > 0 && added[1] > added[0] + 200,
          "a flame on top: " + std::to_string(added[1]) + " against " + std::to_string(added[0]) + " pixels");
}

// A fight as the player sees it: rocket and chain gun robots come up to the enemy's, which turn their heads and shoot
// back. Pictures of the shots, the muzzle flash, an explosion and a soul on its way home.
RE_TEST_DATA(mission_a1_draws_a_fight) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    std::set<size_t> mine;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        for (int x = 28; x <= 30; ++x) mine.insert(m->world()->place(0, 1, 0, {x, 29}));
        for (int x = 28; x <= 30; ++x) mine.insert(m->world()->place(0, 0, 0, {x, 30}));
        mine.insert(m->world()->place(0, 0, 0, {31, 31}));  // alone among them: it falls
        rr::Camera camera = m->camera();
        camera.x = 5900, camera.y = 6300;
        m->look(camera);
    }
    // Selected for their life bars: a frame pulled over the picture.
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        m->input({rr::Event::Type::kClick, 2, 2, 0}, {});
        m->input({rr::Event::Type::kMove, 637, 477, 0}, {});
        m->input({rr::Event::Type::kRelease, 637, 477, 0}, {});
    }
    pair.shot("fight-start");
    const rr::World& world = *pair.software->world();
    const std::vector<rr::Robot>& robots = world.robots();
    // One picture of each thing, the first time it happens; the frame after the tick, so that it shows.
    bool shots = false, flash = false, burst = false, soul = false, hit = false;
    for (int frame = 0; frame < 3000 && !(shots && flash && burst && soul); ++frame) {
        pair.run({}, 1);
        hit = hit || std::any_of(mine.begin(), mine.end(), [&](size_t i) { return robots[i].hp < robots[i].max_hp; });
        if (!flash && std::any_of(robots.begin(), robots.end(), [](const rr::Robot& r) { return r.fired == 8; })) {
            pair.shot("fight-flash");
            flash = true;
        }
        if (!shots && world.shots().size() >= 4 && world.shots().front().age >= 12) {
            pair.shot("fight-shots");
            shots = true;
        }
        if (!burst &&
            std::any_of(world.blasts().begin(), world.blasts().end(), [](const rr::Blast& b) { return b.death; })) {
            pair.run({}, 20);
            pair.shot("fight-burst");
            burst = true;
        }
        if (!soul && !world.souls().empty() && world.souls().front().age == 80) {
            pair.shot("fight-soul");
            soul = true;
        }
    }
    check(hit, "they are hit");
    check(flash, "a chain gun fired");
    check(shots, "rockets flew");
    check(burst, "a robot was destroyed");
    check(soul, "the soul of an own one rose");
}

// As tools/oracle/scenarios/select.txt, with the events of mouse and keyboard only: the clicks are the same places of
// the picture, and the robot ends where the original sends its own.
RE_TEST_DATA(mission_a1_selects_and_commands) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    rr::World& world = *pair.software->world();
    size_t built = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) built = m->world()->place(0, 0, 0, {35, 2});

    std::set<int> held;
    const auto send = [&](rr::Event::Type type, int x, int y, int key = 0) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->input({type, x, y, key}, held);
    };
    const auto click = [&](int x, int y) {
        send(rr::Event::Type::kMove, x, y);
        send(rr::Event::Type::kClick, x, y);
        send(rr::Event::Type::kRelease, x, y);
    };
    const auto right_click = [&] { send(rr::Event::Type::kRightClick, 600, 300); };
    const auto press = [&](int key) { send(rr::Event::Type::kKey, 0, 0, key); };
    const std::set<size_t> none, own{built};
    const auto selected = [&]() -> const std::set<size_t>& { return pair.software->selected(); };

    // Nothing is selected after building, so a click on the ground sends nobody.
    click(150, 150);
    check(selected() == none && world.robots()[built].next < 0, "no selection, no order");
    send(rr::Event::Type::kMove, 600, 300);

    // The box of the original about this robot: columns 262 to 376, rows 282 to 396.
    const std::optional<rr::Box> box = pair.software->box_of(world.robots()[built]);
    check(box && std::abs(box->x1 - 262) <= 1 && std::abs(box->y1 - 282) <= 1 && std::abs(box->x2 - 376) <= 1 &&
              std::abs(box->y2 - 396) <= 1,
          box ? "box " + std::to_string(box->x1) + " " + std::to_string(box->y1) + " " + std::to_string(box->x2) + " " +
                    std::to_string(box->y2)
              : "no box");

    // Once into the build screen and out, as the scenario does: the tip about the map display follows. Then the pointer
    // rests on the robot until its name shows.
    press(0x20);
    press(0x20);
    send(rr::Event::Type::kMove, 320, 340);
    pair.run({}, 60);
    pair.shot("select-08-over");

    click(320, 340);
    check(selected() == own, "a click selects the own robot");
    send(rr::Event::Type::kMove, 600, 300);
    pair.run({}, 60);
    pair.shot("select-09-selected");

    click(150, 150);
    check(world.robots()[built].next >= 0, "a click on the ground sends it");
    pair.run({}, 1);
    pair.shot("select-10-mark");
    pair.run({}, 600);
    const rr::Robot& robot = world.robots()[built];
    check(std::fabs(robot.x - 7500.861f) < 1 && std::fabs(robot.y - 1294.484f) < 1 && robot.heading == 64,
          "where the original stops: " + std::to_string(robot.x) + " " + std::to_string(robot.y));

    right_click();
    check(selected() == none, "the right button deselects");

    // A frame only from 61 pixels on.
    send(rr::Event::Type::kClick, 80, 80);
    send(rr::Event::Type::kMove, 120, 120);
    check(selected() == none, "40 pixels draw no frame");
    send(rr::Event::Type::kMove, 560, 420);
    check(selected() == own, "a frame selects what it touches");
    pair.run({}, 1);
    pair.shot("select-16-frame");
    // Left out of the window: the frame stays where it last was.
    send(rr::Event::Type::kMove, -1, -1);
    pair.run({}, 1);
    check(selected() == own, "a frame does not jump when the pointer leaves the picture");
    send(rr::Event::Type::kRelease, 560, 420);
    check(selected() == own, "and keeps it");

    held = {0x11};
    const rr::Box walked = pair.software->box_of(robot).value_or(rr::Box{});
    click(walked.x1 + 20, walked.y1 + 20);
    check(selected() == none, "Ctrl and a click take it out");
    click(walked.x1 + 20, walked.y1 + 20);
    check(selected() == own, "and put it back");

    held = {0x10};
    press('1');
    check(!pair.software->messages().empty() && pair.software->messages().back() ==
                                                    "Gruppe 1 gespeichert. Dr\xFC"
                                                    "cken Sie 1, um sie aufzurufen.",
          "a saved group is told");
    pair.run({}, 1);
    pair.shot("select-18-grouped");
    held = {};
    right_click();
    press('2');
    check(selected() == none, "an empty group does nothing");
    press('1');
    check(selected() == own && pair.software->flying(), "1 brings the group back and flies to it");
    send(rr::Event::Type::kMove, 600, 300);
    pair.run({}, 120);
    check(pair.software->camera().x == 7500 && pair.software->camera().y == 1300, "to the middle of its cell");
    pair.shot("select-19-recalled");
}

// A robot is sent and the camera moved by clicks on the map display alone, and the clicks in the view answer with the
// sounds of the original. At the start the map is turned half round: a pixel is 150 units, its middle is (582, 71).
RE_TEST_DATA(mission_a1_map_display) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    rr::World& world = *pair.software->world();
    size_t built = 0;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) built = m->world()->place(0, 0, 0, {35, 2});
    const auto send = [&](rr::Event::Type type, int x, int y) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->input({type, x, y, 0}, {});
    };
    const auto click = [&](int x, int y) {
        send(rr::Event::Type::kMove, x, y);
        send(rr::Event::Type::kClick, x, y);
        send(rr::Event::Type::kRelease, x, y);
    };
    const auto heard = [&] {
        std::string names;
        for (const rr::Cue& cue : pair.software->take_sounds()) names += cue.name + " ";
        return names;
    };

    pair.software->take_sounds();
    click(320, 340);
    std::string sounds = heard();
    check(sounds == "wav/click.wav ", "a selected robot answers: " + sounds);
    click(150, 150);
    sounds = heard();
    check(sounds == "wav/go-there.wav ", "so does one sent over the ground: " + sounds);

    // Cell (33, 7) on the map display.
    click(565, 88);
    sounds = heard();
    check(sounds.empty() && pair.software->selected().count(built) == 1, "the map sends without a word: " + sounds);
    pair.run({}, 900);
    const rr::Robot& robot = world.robots()[built];
    check(static_cast<int>(robot.x / 200) == 33 && static_cast<int>(robot.y / 200) == 7,
          "it walks to the cell: " + std::to_string(robot.x) + " " + std::to_string(robot.y));

    send(rr::Event::Type::kRightClick, 575, 60);
    const rr::Camera& camera = pair.software->camera();
    check(std::fabs(camera.x - 5150) < 1 && std::fabs(camera.y - 5750) < 1,
          "the right button jumps there: " + std::to_string(camera.x) + " " + std::to_string(camera.y));
    check(pair.software->selected().count(built) == 1, "and leaves the selection");
    pair.run({}, 1);
    pair.shot("map-jumped");

    // Turned by an eighth: the map turns along, so a point above its middle stays ahead of the camera.
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        rr::Camera turned = m->camera();
        turned.heading = 160;
        m->look(turned);
    }
    pair.run({}, 1);
    pair.shot("map-turned");
    send(rr::Event::Type::kRightClick, 582, 51);
    // 20 pixels are 3000 units, along minus sine and minus cosine of the heading.
    check(std::fabs(camera.x - 6221.3f) < 2 && std::fabs(camera.y - 6221.3f) < 2,
          "ahead on the turned map: " + std::to_string(camera.x) + " " + std::to_string(camera.y));

    send(rr::Event::Type::kRightClick, 300, 300);
    sounds = heard();
    check(pair.software->selected().empty() && sounds == "wav/click.wav ", "off the map it deselects: " + sounds);
}

// The build screen, as tools/oracle/scenarios/build.txt drives the original: with events of mouse and keyboard only a
// robot is chosen, ordered and built.
RE_TEST_DATA(mission_a1_builds_a_robot) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    rr::World& world = *pair.software->world();
    const rr::Image view = pair.at(pair.software->frames(), "build-energy");
    const auto pixel = [&](int x, int y) { return view.pixels[y * view.width + x] & 0xFFFFFF; };
    check(pixel(400, 445) == 0xFF0000 && pixel(398, 440) == 0x848284 && pixel(402, 440) == 0x000000,
          "the mark of the energy bar");
    check(pixel(450, 444) == 0x8CD34A && pixel(618, 441) == 0xFF1800 && pixel(473, 444) == 0x848284 &&
              pixel(620, 444) == 0x000000,
          "its colours and frame");
    const auto send = [&](rr::Event::Type type, int x, int y, int key = 0) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->input({type, x, y, key}, {});
    };
    const auto click = [&](int x, int y) {
        send(rr::Event::Type::kMove, x, y);
        send(rr::Event::Type::kClick, x, y);
        send(rr::Event::Type::kRelease, x, y);
    };
    const auto move = [&](int x, int y) { send(rr::Event::Type::kMove, x, y); };
    const auto press = [&](int key) { send(rr::Event::Type::kKey, 0, 0, key); };
    const auto heard = [&](const char* name) {
        const std::vector<rr::Cue> sounds = pair.software->take_sounds();
        return std::any_of(sounds.begin(), sounds.end(), [&](const rr::Cue& cue) { return cue.name == name; });
    };
    constexpr int kSpace = 0x20, kEnter = 0x0D, kEscape = 0x1B;

    pair.software->take_sounds();
    move(600, 300);
    press(kSpace);
    check(pair.software->building() && heard("wav/shop-on.wav"), "space opens the build screen");
    check(pair.software->chosen() == std::pair{0, 0}, "chain gun on two legs");
    pair.run({}, 208);  // the 200 frames of the scenario and those the oracle holds the key
    pair.shot("build-07-open");

    // A pointer that rests on a part gets its name and values, those the original shows (s08, s10 of build.txt).
    using Lines = std::vector<std::string>;
    move(80, 160);
    pair.run({}, 14);
    check(pair.software->description().empty(), "not before 14 frames");
    pair.run({}, 1);
    check(pair.software->description() ==
              Lines{"Raketenwerfer", "Feuerkraft 110", "Nachladezeit 4", "Reichweite 7", "Preis 150"},
          "the rocket launcher");
    pair.run({}, 15);
    pair.shot("build-hover-weapon");
    move(80, 60);
    pair.run({}, 1);
    check(pair.software->description().empty(), "another part starts anew");
    pair.run({}, 14);
    check(pair.software->description() == Lines{"MG", "Feuerkraft 100", "Nachladezeit 2", "Reichweite 5", "Preis 100"},
          "the chain gun");
    move(505, 65);
    pair.run({}, 30);
    check(pair.software->description() == Lines{"2-Bein", "Geschwindigkeit 100", "Panzerung 100", "Preis 100"},
          "the legs");
    pair.shot("build-hover-legs");
    move(80, 250);  // a slot the mission leaves empty
    pair.run({}, 30);
    check(pair.software->description().empty(), "no part, no description");
    move(600, 300);

    click(80, 160);
    check(pair.software->chosen() == std::pair{1, 0}, "a click takes the rocket launcher");
    click(80, 250);  // a slot the mission leaves empty
    click(505, 150);
    check(pair.software->chosen() == std::pair{1, 0}, "and an empty slot takes nothing");
    click(80, 60);
    click(505, 60);
    check(pair.software->chosen() == std::pair{0, 0}, "back to the chain gun");

    const int funds = world.funds(0), cost = world.rules().cost(0, 0);
    check(cost == 200 && world.orders(0).empty(), "it costs 200");
    click(320, 130);
    check(world.funds(0) == funds - cost && world.orders(0).size() == 1, "a click on the robot orders it");
    check(heard("wav/release.wav") && pair.software->building(), "and the screen stays open");
    pair.run({}, 4);
    pair.shot("build-ordering");
    pair.run({}, 26);
    pair.shot("build-ordered");

    press(kEnter);
    check(world.orders(0).size() == 2, "Enter orders one more");
    press(kEscape);
    check(!pair.software->building(), "Esc closes");
    press(kSpace);
    send(rr::Event::Type::kRightClick, 600, 300);
    check(!pair.software->building(), "so does the right button");
    press(kSpace);
    press(kSpace);
    check(!pair.software->building(), "and space");

    pair.run({}, 60);
    pair.shot("build-pending");
    const size_t robots = world.robots().size();
    pair.software->take_sounds();
    for (int i = 0; i < 3000 && world.robots().size() == robots; ++i) pair.run({}, 1);
    check(world.robots().size() == robots + 1 && world.robots().back().weapon == 0 && world.robots().back().legs == 0,
          "the robot is built");
    check(pair.software->messages().size() == 1 && heard("wav/scanner.wav"), "and reported");
    if (!pair.software->messages().empty())
        check(pair.software->messages().back() == "Robo fertiggestellt: MG + 2-Bein A.",
              pair.software->messages().back());
    pair.run({}, 1);
    pair.shot("build-ready");
    pair.run({}, 3000);
    check(world.orders(0).empty() && pair.software->messages().empty(), "the messages go again");

    // The robot built last takes an order: a click selects it, a click on the ground sends it.
    const size_t built = world.robots().size() - 1;
    const float x = world.robots()[built].x, y = world.robots()[built].y;
    const std::optional<rr::Box> box = pair.software->box_of(world.robots()[built]);
    if (!box) return check(false, "the built robot is in the picture");
    click((box->x1 + box->x2) / 2, (box->y1 + box->y2) / 2);
    check(pair.software->selected() == std::set<size_t>{built}, "a click selects the built robot");
    click(320, 420);  // ground: the other robot stands further up
    check(pair.software->selected() == std::set<size_t>{built} && world.robots()[built].next >= 0,
          "and a click on the ground sends it");
    pair.run({}, 600);
    check(world.robots()[built].x != x || world.robots()[built].y != y, "where it walks");

    // Without funds nothing is ordered.
    press(kSpace);
    for (int i = 0; i < 20; ++i) press(kEnter);
    check(world.funds(0) < world.rules().cost(0, 0) && world.funds(0) >= 0, "the funds run out");
    const size_t queued = world.orders(0).size();
    press(kEnter);
    check(world.orders(0).size() == queued, "kein Geld, no order");
    pair.run({}, 12);
    pair.shot("build-no-funds");
}

// The boosters on the build screen, as the original shows the fire power one, then all a player can own at once.
RE_TEST_DATA(mission_a1_draws_its_boosters) {
    Pair pair(game_dir, 1, 1u << rr::kPowerBooster);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    const auto send = [&](Pair& to, rr::Event::Type type, int x, int y, int key = 0) {
        for (rr::Mission* m : {to.software.get(), to.hardware.get()}) m->input({type, x, y, key}, {});
    };
    pair.run({}, 600);
    send(pair, rr::Event::Type::kMove, 600, 300);
    send(pair, rr::Event::Type::kKey, 0, 0, 0x20);
    pair.run({}, 208);
    pair.shot("booster-open");
    send(pair, rr::Event::Type::kMove, 203, 427);
    pair.run({}, 30);
    pair.shot("booster-hover");
    send(pair, rr::Event::Type::kClick, 203, 427);
    send(pair, rr::Event::Type::kRelease, 203, 427);
    check(pair.software->chosen_booster() == rr::kPowerBooster, "a click takes it");
    send(pair, rr::Event::Type::kMove, 600, 300);
    pair.run({}, 30);
    pair.shot("booster-chosen");
    send(pair, rr::Event::Type::kClick, 203, 427);
    send(pair, rr::Event::Type::kRelease, 203, 427);
    check(pair.software->chosen_booster() == -1, "a second click lets it go");

    Pair all(game_dir, 1, 0xFF);
    send(all, rr::Event::Type::kKey, 0, 0, 0x20);
    all.run({}, 30);
    all.shot("booster-all");
}

// The acid of the first mission waves with the pictures, once in 128, and the floor of its pit sways, once in 96.
RE_TEST_DATA(mission_a1_acid_waves) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    look_at(pair, 2000, 1250);
    const rr::Image before = pair.at(833, "wave-833");
    const rr::Image later = pair.at(865, "wave-865");
    const size_t moved = differences(before, later);
    check(moved > 20000, "the wave moves: " + std::to_string(moved) + " pixels");
    // The acid adds no red: what differs in it is the floor below.
    size_t floor = 0;
    for (size_t i = 640 * 250; i < 640 * 340; ++i)
        floor += (before.pixels[i] >> 16 & 255) != (later.pixels[i] >> 16 & 255);
    check(floor > 5000, "the floor of the pit sways: " + std::to_string(floor) + " pixels");
    // Without the tip line at the bottom: its "TIP" blinks to another beat.
    rr::Image above = before, back = pair.at(833 + 384, "wave-1217");
    above.pixels.resize(above.pixels.size() * 450 / 480);
    check(differences(above, back) == 0, "and all is back after 384 pictures");
    // The pictures of tools/oracle/scenarios/acid.txt: the counter of the original stood at 683 and 715 there, which
    // is 811 and 843 of the same wave.
    pair.at(811, "07-acid");
    pair.at(843, "08-acid-later");
}

// A turret of the second mission (11ani): its moving part runs with the ticks, while the wave is the same again.
RE_TEST_DATA(mission_a2_obstacles_move) {
    Pair pair(game_dir, 2);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    look_at(pair, 4700, 5900);
    const rr::Image before = pair.at(640, "obstacle-640");
    const size_t moved = differences(before, pair.at(640 + 128, "obstacle-768"));
    check(moved > 100, "the obstacle moves: " + std::to_string(moved) + " pixels");
}

// As tools/oracle/scenarios/mission2.txt: the start of mission 2, its build screen with the homing missile, the robot
// built, and later the two guards of the computer in the middle of the map, jumped to over the map display.
RE_TEST_DATA(mission_a2_runs_as_the_original) {
    Pair pair(game_dir, 2);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    const auto send = [&](rr::Event::Type type, int x, int y, int key) {
        for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->input({type, x, y, key}, {});
    };
    const auto click = [&](rr::Event::Type type, int x, int y) {
        send(rr::Event::Type::kMove, x, y, 0);
        send(type, x, y, 0);
        send(rr::Event::Type::kRelease, x, y, 0);
        send(rr::Event::Type::kMove, 600, 300, 0);
    };
    const auto space = [&] { send(rr::Event::Type::kKey, 0, 0, 0x20); };
    rr::World& world = *pair.software->world();

    pair.run({}, 660);
    pair.shot("m2-start");
    space();
    pair.run({}, 208);
    pair.shot("m2-build");
    send(rr::Event::Type::kMove, 80, 250, 0);
    send(rr::Event::Type::kClick, 80, 250, 0);
    send(rr::Event::Type::kRelease, 80, 250, 0);
    pair.run({}, 60);
    pair.shot("m2-homing");
    check(pair.software->chosen() == std::pair{2, 0}, "mission 2 offers the homing missile");
    click(rr::Event::Type::kClick, 320, 130);
    check(world.funds(0) == 1150, "a robot with it costs 350");
    pair.run({}, 60);
    space();
    pair.run({}, 1500);
    pair.shot("m2-built");
    check(!world.robots().empty() && std::any_of(world.robots().begin(), world.robots().end(),
                                                 [](const rr::Robot& r) { return r.player == 0 && r.weapon == 2; }),
          "it is built");
    pair.run({}, 3000);
    click(rr::Event::Type::kRightClick, 580, 75);
    pair.run({}, 160);
    pair.shot("m2-guards");
}

// Homing missiles against the pulse of the computer's guards, a picture of each in flight.
RE_TEST_DATA(mission_a2_draws_missiles_and_pulses) {
    Pair pair(game_dir, 2);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 660);
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        for (const int x : {20, 21, 22}) m->world()->place(0, 2, 0, {x, 27});
        for (const int x : {21, 22}) m->world()->place(1, 9, 8, {x, 22});
    }
    look_at(pair, 4400, 4900);
    const rr::World& world = *pair.software->world();
    const auto flies = [&](int weapon) {
        return std::any_of(world.shots().begin(), world.shots().end(),
                           [&](const rr::Shot& s) { return s.weapon == weapon && s.delay == 0 && s.age >= 6; });
    };
    bool missile = false, pulse = false;
    for (int frame = 0; frame < 1000 && !(missile && pulse); ++frame) {
        pair.run({}, 1);
        if (!missile && flies(2)) {
            pair.shot("m2-missile");
            missile = true;
        }
        if (!pulse && flies(9)) {
            pair.shot("m2-pulse");
            pulse = true;
        }
    }
    check(missile, "a homing missile flies");
    check(pulse, "a pulse flies");
    // The ribbon stays behind for a moment when its rocket is gone, then it has drawn itself in.
    for (int frame = 0; frame < 1000 && flies(2); ++frame) pair.run({}, 1);
    check(!flies(2) && pair.software->ribbons() > 0, "the ribbon outlives its missile");
    for (int frame = 0; frame < 100 && pair.software->ribbons() > 0; ++frame) pair.run({}, 1);
    check(pair.software->ribbons() == 0, "and is gone after its 20 places");
}

// The jet car legs the computer of mission 2 builds, at the base of the player.
RE_TEST_DATA(mission_a2_draws_the_jet_car) {
    Pair pair(game_dir, 2);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 660);
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) m->world()->place(0, 8, 12, {24, 39});
    pair.run({}, 60);
    pair.shot("m2-jetcar");
}

// An enemy laser hits a robot of the player: the burst on the target, the head of the shooter and the sound.
RE_TEST_DATA(mission_a1_draws_an_enemy_attack) {
    Pair pair(game_dir);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    std::vector<size_t> mine;
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()}) {
        // A chain gun robot: it hardly lives long enough to matter.
        mine = {m->world()->place(0, 0, 0, {29, 31})};
        rr::Camera camera = m->camera();
        camera.x = 5900, camera.y = 6200;
        m->look(camera);
    }
    const rr::World& world = *pair.software->world();
    const rr::Robot& target = world.robots()[mine[0]];
    pair.software->take_sounds();
    std::set<std::string> heard;
    for (int frame = 0; target.hp == target.max_hp && frame < 1500; ++frame) {
        pair.run({}, 1);
        for (const rr::Cue& sound : pair.software->take_sounds()) heard.insert(sound.name);
    }
    check(target.hp < target.max_hp, "an enemy hit");
    check(heard.count("wav/wb-laser.wav") == 1, "its laser is heard");
    pair.run({}, 4);
    pair.shot("enemy-hit");
}

// Red Star 16: an alien, the laser shield about the first switches, the glows of a pressed group and the shut gates.
RE_TEST_DATA(mission_16_draws_its_aliens_shield_switches_and_gates) {
    Pair pair(game_dir, 16);
    if (!pair.d3d9) return check(false, "Direct3D 9 device");
    pair.run({}, 600);
    pair.shot("m16-start");
    const rr::Robot& alien = pair.software->world()->robots()[2];
    look_at(pair, alien.x, alien.y);
    pair.shot("m16-alien");
    look_at(pair, 9900, 11300);
    pair.shot("m16-shield");
    for (rr::Mission* m : {pair.software.get(), pair.hardware.get()})
        m->world()->place(3, rr::kAlienHead, rr::kAlienLegs, {40, 74});
    pair.run({}, 60);
    look_at(pair, 8100, 14900);
    pair.shot("m16-switch");
    look_at(pair, 8100, 12100);
    pair.shot("m16-gates");
}

// How high rr_soft.exe puts its fire balls and its rockets (ROB-6215). A1 is flat where the robots stand, at 10.
RE_TEST_DATA(fire_balls_and_rockets_are_as_high_as_in_the_original) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto renderer = rr::make_soft_renderer(nullptr);
    constexpr rr::Tile kHere{17, 12};
    constexpr int kComputer = 2;
    using rr::kChainGun, rr::kRockets, rr::kHoming;

    rr::Mission mission(paks, 0, 1, *renderer);
    rr::World& world = *mission.world();
    const size_t shooter = world.place(0, kRockets, 0, kHere);
    const size_t prey = world.place(kComputer, kChainGun, 0, {kHere.x + 3, kHere.y});
    world.attack(shooter, prey);
    float low = 1000, high = -1000;
    int down = 0;  // fire balls of a destroyed robot
    for (int frame = 0; frame < 3000 && down < 10; ++frame) {
        mission.frame({});
        for (const rr::Shot& shot : world.shots()) {
            if (shot.from != shooter) continue;
            const float z = mission.flight(world.robots()[shooter], shot.weapon, shot.age);
            low = std::min(low, z), high = std::max(high, z);
        }
        down = 0;
        for (const auto& ball : mission.fire_balls()) down += std::fabs(ball[2] - 180) < 0.5f;
    }
    check(low > 95 && high < 115, "a rocket flies at " + std::to_string(low) + " to " + std::to_string(high));
    check(down >= 10, "a robot goes up 170 over its feet, balls there: " + std::to_string(down));
    const float cruise = mission.flight(world.robots()[shooter], kHoming, 100);
    check(cruise > 50 && cruise < 75, "a heat guided rocket cruises at " + std::to_string(cruise));

    rr::Mission siege(paks, 0, 2, *renderer);
    rr::World& town = *siege.world();
    const rr::Tile base = town.base(1).at;
    for (const size_t i : rr::test::gather(town, 0, kChainGun, base, 4)) town.move(i, {base.x + 1, base.y});
    float ball = -1000;
    for (int frame = 0; frame < 3000 && ball < -999; ++frame) {
        siege.frame({});
        for (const rr::Blast& b : town.blasts())
            if (b.base) ball = siege.fire_balls().back()[2];
    }
    check(std::fabs(ball - 70) < 0.5f, "a chain gun bursts on a base 70 over it, " + std::to_string(ball));
}

// rr_soft.exe 0x439f80 and 0x4a1780 (ROB-6277): a robot in acid or water throws a fire ball every 14th frame, and a
// projectile of the infector flies on past what it was aimed at until it comes under the ground, where it bursts.
RE_TEST_DATA(fire_balls_of_a_soaked_robot_and_of_an_infector_orb_on_the_ground) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto renderer = rr::make_soft_renderer(nullptr);

    // Mission 15 loads the infector, whose meshes say how high the orb leaves; open ground.
    rr::Mission dry(paks, 0, 15, *renderer);
    rr::World& world = *dry.world();
    const size_t shooter = world.place(0, rr::kInfector, rr::kSnailLegs, {12, 31});
    const float x = world.robots()[shooter].x, y = world.robots()[shooter].y;
    world.salute(shooter, x + 600, y);
    float ball = -1000, far = 0, ground = 0;
    for (int frame = 0; frame < 600 && ball < -999; ++frame) {
        dry.frame({});
        for (const rr::Blast& b : world.blasts())
            if (b.placed) ball = dry.fire_balls().back()[2], far = b.x - x, ground = -world.depth(b.x, b.y);
    }
    check(far > 620, "it flies past the spot aimed at, " + std::to_string(far));
    check(ball - ground > 55 && ball - ground <= 70, "and bursts on the ground, " + std::to_string(ball - ground));

    for (int level = 1; level <= 16; ++level) {
        rr::Mission wet(paks, 0, level, *renderer);
        rr::World& sea = *wet.world();
        for (int cy = 1; cy < sea.grid().height - 1; ++cy)
            for (int cx = 1; cx < sea.grid().width - 1; ++cx) {
                const float at_x = cx * 200.0f + 100, at_y = cy * 200.0f + 100;
                if (!(sea.grid().at({cx, cy}) & rr::kAcid) || sea.depth(at_x, at_y) < 20) continue;
                const size_t bather = sea.place(0, rr::kForceField, 0, {cx, cy});
                const float deep = sea.depth(at_x, at_y);
                int balls = 0, first = 0, last = 0;
                for (int frame = 0; frame < 400 && balls < 4; ++frame) {
                    wet.frame({});
                    for (const rr::Blast& b : sea.blasts()) {
                        // A frame without a tick still shows the last one's.
                        if (!b.placed || b.robot != bather || (balls && sea.ticks() == last)) continue;
                        if (!balls++) first = sea.ticks();
                        last = sea.ticks();
                        const float z = wet.fire_balls().back()[2];
                        check(std::fabs(z - (70 - deep)) < 0.5f, "70 over the ground under it, " + std::to_string(z));
                    }
                }
                check(balls == 4 && last - first == 3 * 14,
                      std::to_string(balls) + " balls in " + std::to_string(last - first) + " ticks");
                return;
            }
    }
    check(false, "no acid in any mission");
}
