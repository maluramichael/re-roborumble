// The pictures of the README (docs/images/shots.txt): each a scene the engine sets up and draws itself.
// tools/shots.py runs this case with ROBORUMBLE_GALLERY = the folder for the PNGs; without it nothing happens.
// The fights are staged: robots are put on the map, what they then do and how it looks is the engine's.
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "gfx/png.h"
#include "gfx/renderer.h"
#include "platform/files.h"
#include "platform/window.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

struct Studio {
    const rr::PakSet& paks;
    rr::Renderer& renderer;
    std::string folder;

    // The picture of a game or a mission, twice the 640x480 of the original; width, height, left and top cut one out.
    template <class T>
    void shot(T& source, const std::string& name, int width = 1280, int height = 960, int left = 0, int top = 0) {
        rr::Image picture;
        renderer.begin_frame(width, height, 0);
        source.draw(static_cast<float>(-left), static_cast<float>(-top), 2);
        renderer.end_frame(&picture);
        check(rr::write_png(folder + "/" + rr::test::path_of_argument(name) + ".png", picture), name);
    }
};

void run(rr::Mission& mission, int frames) {
    for (int i = 0; i < frames; ++i) mission.frame({});
}

// Flies to the base, then looks at the cell `ahead` cells up the map from it, at the angle of the start.
rr::Tile look_ahead(rr::Mission& mission, int ahead) {
    for (int i = 0; i < 1500 && mission.flying(); ++i) mission.frame({});
    const rr::Tile base = mission.world()->base(0).at;
    rr::Camera camera = mission.camera();
    camera.y += static_cast<float>(ahead) * 200;
    mission.look(camera);
    return {base.x, base.y + ahead};
}

// The parts the mission offers, but for those that make no picture of a fight.
std::vector<int> offered(const rr::World& world, bool weapons) {
    std::vector<int> out;
    for (int i = 0; i < 16; ++i)
        if (weapons ? world.offers_weapon(i) && i != rr::kForceField : world.offers_legs(i) && i != rr::kCubeLegs)
            out.push_back(i);
    return out;
}

// Two lines of robots face each other: the player's on one side, the computer's on the other.
void line_up(rr::World& world, rr::Tile centre) {
    const std::vector<int> weapons = offered(world, true), legs = offered(world, false);
    size_t n = 0;
    for (int dy = -2; dy <= 2; ++dy)
        for (const int dx : {2, 3, -2, -3}) {
            const rr::Tile at{centre.x + dx, centre.y + dy};
            if (!world.grid().inside(at) || !world.grid().free(at, rr::legs_mask(0) | rr::kTaken)) continue;
            world.place(dx > 0 ? 0 : 1, weapons[(n / 2) % weapons.size()], legs[(n / 2) % legs.size()], at);
            ++n;
        }
}

}  // namespace

RE_TEST_DATA(gallery_pictures) {
    const char* target = std::getenv("ROBORUMBLE_GALLERY");
    if (!target || !*target) return;
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    Studio studio{paks, *renderer, rr::test::path_of_argument(target)};

    {  // the cover, 16:9 and without the HUD: rockets between two lines of robots in mission 5
        rr::Mission mission(paks, 0, 5, *renderer);
        line_up(*mission.world(), look_ahead(mission, 4));
        run(mission, 100);
        mission.hide_hud();
        studio.shot(mission, "battle", 1264, 711, 8, 80);
    }
    {  // the same in mission 9, as the player sees it
        rr::Mission mission(paks, 0, 9, *renderer);
        line_up(*mission.world(), look_ahead(mission, 4));
        run(mission, 75);
        studio.shot(mission, "crossfire");
    }
    {  // an army by the base in mission 4, taken with a frame
        rr::Mission mission(paks, 0, 4, *renderer);
        const rr::Tile centre = look_ahead(mission, 3);
        rr::World& world = *mission.world();
        const std::vector<int> weapons = offered(world, true), legs = offered(world, false);
        size_t n = 0;
        for (const int dy : {0, -1, 1})
            for (const int dx : {-1, 1, -2, 2, 0}) {
                const rr::Tile at{centre.x + dx, centre.y + dy};
                if (n >= 9 || !world.grid().inside(at) || !world.grid().free(at, rr::legs_mask(0) | rr::kTaken))
                    continue;
                world.place(0, weapons[n % weapons.size()], legs[n % legs.size()], at);
                ++n;
            }
        run(mission, 120);
        mission.input({rr::Event::Type::kClick, 20, 60, 0}, {});
        mission.input({rr::Event::Type::kMove, 620, 420, 0}, {});
        mission.input({rr::Event::Type::kRelease, 620, 420, 0}, {});
        mission.input({rr::Event::Type::kMove, -1, -1, 0}, {});
        run(mission, 10);
        studio.shot(mission, "army");
    }
    {  // water and pipes of mission 6, where the fight starts at the base
        rr::Mission mission(paks, 0, 6, *renderer);
        const rr::Tile centre = look_ahead(mission, 3);
        mission.world()->place(0, 0, offered(*mission.world(), false).front(), {centre.x - 1, centre.y});
        run(mission, 130);
        studio.shot(mission, "water");
    }
    {  // the build screen of mission 10, the pointer on the rocket launcher
        rr::Mission mission(paks, 0, 10, *renderer);
        look_ahead(mission, 0);
        mission.input({rr::Event::Type::kKey, 0, 0, 0x20}, {});
        mission.input({rr::Event::Type::kKeyUp, 0, 0, 0x20}, {});
        run(mission, 30);
        mission.input({rr::Event::Type::kMove, 80, 160, 0}, {});
        run(mission, 240);
        studio.shot(mission, "build");
    }
    {  // the main menu
        rr::Game game(paks, *renderer, rr::test::temp_folder("rr-gallery"), {}, 1);
        game.input({rr::Event::Type::kMove, -1, -1, 0});
        for (int i = 0; i < 90; ++i) game.frame();
        studio.shot(game, "menu");
    }
}
