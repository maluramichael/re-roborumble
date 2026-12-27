// The menu behind F10 and its teleporter: the game driven by events, and every map of the data loaded once.
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "gfx/png.h"
#include "platform/files.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

// The settings of the menu in memory.
re::menu::Store store_in(std::map<std::string, std::string>& values) {
    return {[&values](const char*, const char* key) -> std::optional<std::string> {
                const auto found = values.find(key);
                return found == values.end() ? std::nullopt : std::optional<std::string>(found->second);
            },
            [&values](const char*, const char* key, const std::string& value) { values[key] = value; }};
}

struct Player {
    rr::Game& game;
    void down(int key) { game.input({rr::Event::Type::kKey, 0, 0, key}); }
    void up(int key) { game.input({rr::Event::Type::kKeyUp, 0, 0, key}); }
    void press(int key, int times = 1) {
        for (int i = 0; i < times; ++i) down(key), up(key);
    }
    void click(int x, int y, rr::Event::Type type = rr::Event::Type::kClick) {
        game.input({type, x, y, 0});
        if (type == rr::Event::Type::kClick) game.input({rr::Event::Type::kRelease, x, y, 0});
    }
    void frames(int n) {
        for (int i = 0; i < n; ++i) game.frame();
    }
    std::string selected() const { return game.internal_menu()->selected(); }
    bool is(const std::string& row) const {
        check(selected() == row, "selected '" + selected() + "', not '" + row + "'");
        return selected() == row;
    }
};

rr::Image picture(rr::Game& game, rr::Renderer& renderer) {
    rr::Image out;
    if (renderer.begin_frame(640, 480, 0)) {
        game.draw();
        renderer.end_frame(&out);
    }
    return out;
}

}  // namespace

RE_TEST_DATA(internal_menu_teleports) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring saves = rr::test::temp_folder(L"rr-teleport");
    for (int slot = 1; slot <= 9; ++slot) rr::test::remove_file(saves + L"/rr-save" + std::to_wstring(slot) + L".txt");
    const std::wstring shots = rr::test::exe_folder() + L"/menu-shots";
    rr::test::make_folder(shots);

    std::map<std::string, std::string> ini = {{"skip_intro", "1"}};
    rr::Game game(paks, *renderer, saves);
    game.add_internal_menu(store_in(ini), true);
    Player player{game};

    // From the first screen of the program.
    player.press(re::kVkF10);
    if (!player.is("Game last_side ask")) return;
    player.press(re::kVkPrior);
    if (!player.is("Teleporter level Red Star 1")) return;
    player.press(re::kVkRight, 2);
    player.press(re::kVkDown);
    player.is("Teleporter kit as carried");
    rr::write_png(shots + L"/teleporter-main-menu.png", picture(game, *renderer));
    player.press(re::kVkDown);
    player.down(re::kVkReturn);
    player.down(re::kVkReturn);  // held: it means nothing to the mission
    player.up(re::kVkReturn);
    check(game.take_jumped() == "a-03" && game.mission() && game.mission()->world(), "into Red Star 3");
    if (!game.mission() || !game.mission()->world()) return;
    check(game.menu().level() == 3 && game.menu().money() == rr::Menu::kStartMoney, "the campaign stands there");

    // In the mission: it stands still, and the key that leaves the menu means nothing else.
    player.frames(120);
    player.down(re::kVkF10);
    player.down(re::kVkF10);  // held
    player.up(re::kVkF10);
    check(game.internal_menu()->is_open(), "F10 opens it in the mission");
    const int frames = game.mission()->frames();
    player.frames(120);
    check(game.mission()->frames() == frames, "the game stands still");
    check(game.going_sounds().empty(), "and is silent");
    rr::write_png(shots + L"/teleporter-mission.png", picture(game, *renderer));
    player.down(re::kVkEscape);
    player.down(re::kVkEscape);
    player.up(re::kVkEscape);
    check(!game.internal_menu()->is_open() && !game.mission()->building(), "closed, nothing else");
    player.frames(10);
    check(game.mission()->frames() == frames + 10, "it goes on");

    // Everything: Space activates and must not open the build screen.
    player.press(re::kVkF10);
    player.press(re::kVkUp, 2);
    player.press(re::kVkLeft);
    if (!player.is("Teleporter level Red Star 2")) return;
    player.press(re::kVkDown);
    player.press(re::kVkRight, 2);
    if (!player.is("Teleporter kit everything")) return;
    player.press(re::kVkDown);
    player.down(re::kVkSpace);
    player.down(re::kVkSpace);
    player.up(re::kVkSpace);
    check(game.take_jumped() == "a-02" && game.mission() && !game.mission()->building(), "into Red Star 2");
    const rr::Purchases bought = game.menu().purchases();
    check(
        game.menu().money() > 90000000 && bought.boosters == 0x1FF && bought.upgrades == 0xFF && bought.inventions == 7,
        "with everything");
    player.frames(60);

    // A map without rules shows its ground alone and leaves the campaign as it is.
    player.press(re::kVkF10);
    player.press(re::kVkUp, 2);
    player.press(re::kVkRight, 15);
    if (!player.is("Teleporter level Terraflux 1 (map only)")) return;
    player.press(re::kVkDown, 2);
    player.press(re::kVkReturn);
    check(game.take_jumped() == "b-01" && game.mission() && !game.mission()->world(), "the map of Terraflux 1");
    check(game.menu().level() == 2, "the campaign stays");
    player.frames(120);

    // And back to the main menu.
    player.press(re::kVkF10);
    player.press(re::kVkDown);
    if (!player.is("Teleporter home")) return;
    player.press(re::kVkReturn);
    check(game.take_jumped() == "menu" && !game.mission(), "the main menu");
    check(game.menu().screen() == rr::Menu::Screen::kTalk && game.menu().talk().choices.size() > 1, "with its answers");
    player.frames(2);
    rr::write_png(shots + L"/after-home.png", picture(game, *renderer));

    // The mouse: the tab, a row forward and back.
    player.press(re::kVkF10);
    player.press(re::kVkNext);
    if (!player.is("Game last_side ask")) return;
    picture(game, *renderer);
    player.click(185, 132);
    if (!player.is("Teleporter level Terraflux 1 (map only)")) return;  // the choice is kept
    player.click(320, 204);
    player.is("Teleporter kit as carried");  // everything is the last: round to the first
    player.click(320, 204, rr::Event::Type::kRightClick);
    player.is("Teleporter kit everything");
    player.press(re::kVkEscape);

    // A setting is written at once.
    player.press(re::kVkF10);
    player.press(re::kVkNext);
    player.press(re::kVkDown);
    player.press(re::kVkRight);
    check(ini["skip_intro"] == "0", "skip_intro is off");
    // The key of the menu can be another one.
    player.press(re::kVkDown, 2);
    player.press(re::kVkLeft);
    check(ini["menu_key"] == "9", "F9 from now on");
    // The volumes and the sides.
    player.press(re::kVkDown);
    player.is("Game music_volume 30");
    player.press(re::kVkRight);
    player.press(re::kVkDown);
    player.press(re::kVkLeft);
    player.press(re::kVkDown);
    player.press(re::kVkRight);
    check(ini["music_volume"] == "35" && ini["sound_volume"] == "90" && ini["reverse_stereo"] == "1",
          "music " + ini["music_volume"] + ", sounds " + ini["sound_volume"] + ", swapped " + ini["reverse_stereo"]);
    rr::write_png(shots + L"/settings.png", picture(game, *renderer));
    player.press(re::kVkF10);
    check(game.internal_menu()->is_open(), "F10 does nothing any more");
    player.press(re::kVkF9);
    check(!game.internal_menu()->is_open(), "F9 closes");

    for (int slot = 1; slot <= 9; ++slot)
        check(rr::test::read_file(saves + L"/rr-save" + std::to_wstring(slot) + L".txt").empty(), "nothing saved");
}

// Without cheats the menu has the settings alone.
RE_TEST_DATA(internal_menu_hides_the_teleporter_without_cheats) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    std::map<std::string, std::string> ini = {{"menu_key", "5"}};
    rr::Game game(paks, *renderer, {}, {}, 1);
    game.add_internal_menu(store_in(ini), false);
    Player player{game};
    player.frames(60);  // the doors
    player.press(re::kVkF10);
    check(!game.internal_menu()->is_open(), "the key is F5 here");
    player.press(re::kVkF5);
    player.press(re::kVkPrior);
    player.is("Game last_side ask");
    player.press(re::kVkNext);
    player.is("Game last_side ask");
}

// Every map of the data, as the teleporter reaches it, loads and shows something.
RE_TEST_DATA(internal_menu_every_level_loads) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::wstring shots = rr::test::exe_folder() + L"/level-shots";
    rr::test::make_folder(shots);
    const std::vector<rr::Level> levels = rr::levels_of(paks);
    int missions = 0;
    for (const rr::Level& level : levels) missions += level.number != 0;
    check(missions == 16, "the 16 missions of Red Star, got " + std::to_string(missions));
    check(levels.size() >= 32, "and the maps of Terraflux, got " + std::to_string(levels.size()));
    std::string failed;
    for (const rr::Level& level : levels) {
        try {
            const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
            const rr::Purchases all{(1u << rr::kBoosters) - 1, (1u << rr::kUpgrades) - 1, (1u << rr::kInventions) - 1};
            rr::Mission mission(paks, level.side, level.number, *renderer, all, nullptr,
                                level.number ? std::string() : level.map);
            for (int i = 0; i < 200; ++i) mission.frame({});  // the camera flies to the base
            rr::Image image;
            if (renderer->begin_frame(640, 480, 0)) {
                mission.draw();
                renderer->end_frame(&image);
            }
            rr::write_png(shots + L"/" + rr::widen(level.map) + L".png", image);
            size_t lit = 0;
            for (const uint32_t pixel : image.pixels) lit += (pixel & 0xFFFFFF) != 0;
            if (lit < image.pixels.size() / 20) failed += " " + level.map + " (black)";
        } catch (const std::exception& error) {
            failed += " " + level.map + " (" + error.what() + ")";
        }
    }
    check(failed.empty(), "levels that do not load:" + failed);
}
