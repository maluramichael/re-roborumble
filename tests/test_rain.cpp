// The rain and thunderstorm of Red Star 5, as rr_dx5.exe has them.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/mission.h"
#include "gfx/image.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

// Only mission 5 sets enable_rain; rr_dx5.exe lets num_drops 500 fall. The first storm comes after 500 ticks and then
// every 400 to 800. ROBORUMBLE_SHOTS saves two pictures, one of a flash.
RE_TEST_DATA(red_star_5_has_rain_and_storms_and_red_star_4_none) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::Window window("test", 640, 480);
    const auto soft = rr::make_soft_renderer(nullptr);
    const auto d3d9 = rr::test::other_renderer(window.handle());
    if (!d3d9) {
        check(false, "Direct3D 9 device");
        return;
    }
    rr::Mission dry(paks, 0, 4, *soft);
    dry.frame({});
    check(!dry.rain() && dry.going_sounds().empty(), "none in mission 4");
    std::vector<rr::Image> pictures, flashes;
    for (rr::Renderer* renderer : {soft.get(), d3d9.get()}) {
        rr::Mission mission(paks, 0, 5, *renderer);
        const std::vector<rr::Cue> rain = mission.going_sounds();
        check(rain.size() == 1 && rain[0].name == "wav/rain1.wav" && rain[0].volume == -300 && !rain[0].at,
              "the rain sounds, from everywhere");
        const auto picture = [&](std::vector<rr::Image>& into) {
            rr::Image image;
            check(renderer->begin_frame(1280, 960, 0xFF000000u), "a frame");
            mission.draw(0, 0, 2);
            renderer->end_frame(&image);
            into.push_back(image);
        };
        int first_thunder = -1, storms = 0, lit = 0;
        for (int i = 0; i < 2000; ++i) {  // frames
            mission.frame({});
            for (const rr::Cue& sound : mission.take_sounds())
                if (sound.name == "wav/thunder1.wav" || sound.name == "wav/thunder2.wav") {
                    ++storms;
                    if (first_thunder < 0) first_thunder = i;
                }
            if (!mission.rain()) break;
            if (i == 400) picture(pictures);
            if (mission.rain()->flash() && ++lit == 1) picture(flashes);
        }
        check(mission.rain() && mission.rain()->drops().size() == 500, "500 drops");
        if (!mission.rain()) return;
        // A tick of the world every 8 / 5 frames: tick 500 is frame 800.
        check(first_thunder >= 795 && first_thunder <= 810,
              "the first storm at frame " + std::to_string(first_thunder));
        check(storms >= 2 && storms <= 5, std::to_string(storms) + " storms in 2000 frames");
        check(lit >= storms && lit <= 8 * storms, std::to_string(lit) + " frames with lightning");
        // They fall from 1000 to the ground, spread over all the way.
        int low = 0, high = 0, between = 0;
        for (const rr::Drop& d : mission.rain()->drops()) {
            between += d.z >= 0 && d.z <= 1100;
            low += d.z < 500;
            high += d.z >= 500;
        }
        check(between == 500 && low > 100 && high > 100, std::to_string(between) + " in the air, " +
                                                             std::to_string(low) + " low, " + std::to_string(high) +
                                                             " high");
        check(mission.rain()->splashes().size() > 30, std::to_string(mission.rain()->splashes().size()) + " splashes");
    }
    check(pictures.size() == 2 && flashes.size() == 2, "pictures");
    if (pictures.size() != 2 || flashes.size() != 2) return;
    for (const auto* pair : {&pictures, &flashes}) {
        size_t differ = 0;
        for (size_t i = 0; i < (*pair)[0].pixels.size(); ++i) differ += (*pair)[0].pixels[i] != (*pair)[1].pixels[i];
        check(differ <= rr::test::renderer_slack((*pair)[0].pixels.size()),
              "both renderers: " + std::to_string(differ) + " pixels differ");
    }
    if (const char* folder = std::getenv("ROBORUMBLE_SHOTS")) {
        check(rr::write_png(rr::test::path_of_argument(folder) + "/rain5.png", pictures[0]), "picture written");
        check(rr::write_png(rr::test::path_of_argument(folder) + "/rain5-flash.png", flashes[0]), "picture written");
    }
}
