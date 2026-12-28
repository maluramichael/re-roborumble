// The keys and the menus of a running mission, driven by the events of a player through the whole Game. The places of
// the clicks are those of the original's picture, as tools/oracle/scenarios/ingame.txt and options.txt use them.
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/picture.h"
#include "game/game.h"
#include "game/save.h"
#include "game/screenshot.h"
#include "gfx/png.h"
#include "platform/files.h"
#include "player.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;
using rr::test::Player;

namespace {

using Type = rr::Event::Type;

// A game in mission A1, reached as a player with cheats would.
struct InMission {
    const rr::PakSet paks;
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    std::map<std::string, std::string> ini = {{"skip_intro", "1"}};
    std::wstring saves, shots;
    std::unique_ptr<rr::Game> game;
    std::unique_ptr<Player> player;

    explicit InMission(const std::string& data) : paks(rr::find_pak_folder(rr::test::widen(data))) {
        saves = rr::test::temp_folder(L"rr-ingame");
        for (int slot = 1; slot <= rr::kSaveSlots; ++slot)
            rr::test::remove_file(saves + L"/rr-save" + std::to_wstring(slot) + L".txt");
        shots = rr::test::exe_folder() + L"/ingame-shots";
        rr::test::make_folder(shots);
        game = std::make_unique<rr::Game>(paks, *renderer, saves);
        game->add_internal_menu(rr::test::store_in(ini), true);
        player = std::make_unique<Player>(Player{*game});
        player->press(re::kVkF10);
        player->press(re::kVkPrior);
        teleport(2);
    }
    // From the open F10 menu, `down` rows above "Go there".
    void teleport(int down) {
        player->press(re::kVkDown, down);
        player->press(re::kVkReturn);
    }
    void again() {
        player->press(re::kVkF10);
        teleport(0);
    }
    void shot(const char* name) {
        rr::write_png(shots + L"/" + rr::test::widen(name) + L".png", rr::test::picture(*game, *renderer));
    }
    int ticks() const { return game->mission()->world()->ticks(); }
    // The first answer on screen leads here.
    std::string first() const {
        const rr::Talk& talk = game->menu().talk();
        return talk.choices.empty() ? std::string() : talk.choices.front().target;
    }
    size_t answers() const { return game->menu().talk().choices.size(); }
    // An answer by the keys of the menu.
    void choose(const std::string& target) {
        const rr::Talk& talk = game->menu().talk();
        for (size_t i = 0; i < talk.choices.size(); ++i)
            if (talk.choices[i].target == target) {
                player->press(re::kVkDown, static_cast<int>(i) + 1);
                player->press(re::kVkReturn);
                return;
            }
        check(false, "no answer " + target);
    }
    // A button held over (x, y) for so many frames.
    void hold(int x, int y, int frames, Type button = Type::kClick) {
        game->input({button, x, y, 0});
        player->frames(frames);
        game->input({button == Type::kClick ? Type::kRelease : Type::kRightRelease, x, y, 0});
    }
};

}  // namespace

RE_TEST_DATA(ingame_esc_opens_the_room_and_the_mission_stands_still) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(400);

    player.press(re::kVkEscape);
    check(game.in_room(), "Esc opens the room");
    std::vector<std::string> targets;
    for (const rr::Choice& choice : game.menu().talk().choices) targets.push_back(choice.target);
    check(targets == std::vector<std::string>{"return_to_game", "restart_game", "ask_newgame", "multiplayer", "load",
                                              "options", "areyousure_quit"},
          "the answers of do_menu_in_game");
    const int ticks = at.ticks();
    const rr::Camera camera = game.mission()->camera();
    player.down(re::kVkRight);
    player.frames(120);
    player.up(re::kVkRight);
    check(at.ticks() == ticks && game.mission()->camera().x == camera.x, "nothing moves behind the room");
    at.shot("room");
    // The other characters take no click: the president's representative stands left.
    player.click(115, 440);
    check(at.first() == "return_to_game", "only the robot");

    player.press(re::kVkEscape);
    check(!game.in_room(), "Esc goes back");
    player.frames(60);
    check(at.ticks() > ticks, "the mission goes on");
    player.press(re::kVkEscape);
    player.click(300, 75);  // Zurück zur Mission
    check(!game.in_room(), "back by the answer");

    // On the build screen Esc closes that and opens no room.
    player.press(re::kVkSpace);
    player.press(re::kVkEscape);
    check(!game.in_room() && !game.mission()->building(), "Esc leaves the build screen");

    player.press(re::kVkEscape);
    const int before = at.ticks();
    player.click(300, 100);  // Mission neu starten
    check(!game.in_room() && game.mission() && at.ticks() < before, "the mission begins again");

    // A saved game of mission 2.
    check(rr::write_save(at.saves, 1, {"two", 0, 1000, {{"CURRENT_LEVEL", 2}}}), "saved game written");
    player.press(re::kVkEscape);
    at.choose("load");
    at.choose("load_slot_1");
    check(!game.mission() && game.menu().level() == 2, "the saved game is loaded, the mission is over");
    player.frames(200);  // the doors

    at.again();
    check(game.mission() != nullptr, "in a mission again");
    player.press(re::kVkEscape);
    check(game.in_room(), "and its room");
    player.click(300, 125);  // Neue Kampagne starten
    check(at.first() == "answer_newgame", "asked first: " + at.first());
    player.press(re::kVkReturn);
    at.choose("do_newgame");
    check(!game.mission() && game.menu().level() == 1, "a new campaign ends the mission");
    player.frames(200);

    at.again();
    player.press(re::kVkEscape);
    player.click(300, 225);  // Spiel verlassen
    player.press(re::kVkReturn);
    at.choose("quit_01");
    for (int i = 0; i < 3 && !game.quit(); ++i) player.press(re::kVkReturn);
    check(game.quit(), "quit from the room");
}

RE_TEST_DATA(ingame_options_change_sound_and_camera) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(400);
    const auto options = [&] { return game.menu().options(); };
    const auto open = [&](int page) {
        player.click(300, 200);  // Einstellungen vornehmen
        check(at.first() == "do_options", "the robot asks first");
        player.click(300, 300);
        check(at.first() == "options_sound", "the three pages");
        player.click(300, page);
    };
    check(options().camera.scroll == 55 && options().camera.rotate == 50 && options().camera.zoom == 50 &&
              options().sound.effects == 95 && options().sound.music == 30 && !options().sound.reverse_stereo,
          "the defaults of adjust.ini and of the original");

    player.press(re::kVkEscape);
    player.click(300, 200);
    player.click(300, 300);
    at.shot("options");
    player.click(300, 97);  // Sound
    check(at.answers() == 4 && game.menu().talk().choices[0].setting == "sound_fx_volume", "the sound page");
    at.shot("sound");
    at.hold(300, 308, 30, Type::kRightClick);
    check(options().sound.effects == 100, "the right button raises the effects, to 100 at most");
    at.hold(300, 333, 10);
    check(options().sound.music == 19, "the left one lowers the music a step a frame");
    player.frames(10);
    check(options().sound.music == 19, "and it stops when the button is let go");
    player.click(300, 358);  // Stereoeffekte umkehren
    check(options().sound.reverse_stereo && at.answers() == 4, "the switch flips and the page stays");
    check(game.menu().take_options_changed() && !game.menu().take_options_changed(), "the program hears of it once");
    at.shot("sound-changed");
    player.click(300, 383);  // Zurück
    check(at.first() == "return_to_game", "back to the menu of the mission");

    open(122);  // Display
    check(at.answers() == 7, "the display page");
    for (const int line : {233, 258, 283, 308, 333, 358}) player.click(300, line);
    check(at.answers() == 7 && !game.menu().take_options_changed(), "what reads inaktiv changes nothing");
    at.shot("video");
    player.click(300, 383);
    check(at.first() == "return_to_game", "back");

    open(147);  // Steuerung
    check(at.answers() == 4 && game.menu().talk().choices[0].setting == "scroll_speed", "the controls page");
    at.hold(300, 308, 20);
    at.hold(300, 333, 5, Type::kRightClick);
    at.hold(300, 358, 80);
    check(options().camera.scroll == 34 && options().camera.rotate == 56 && options().camera.zoom == 0,
          "three sliders: " + std::to_string(options().camera.scroll) + " " + std::to_string(options().camera.rotate) +
              " " + std::to_string(options().camera.zoom));
    at.shot("controls");
    player.press(re::kVkEscape);

    const auto scrolled = [&](int key) {
        const float from = game.mission()->camera().x;
        player.down(key);
        player.frames(10);
        player.up(key);
        return std::fabs(game.mission()->camera().x - from);
    };
    const float slow = scrolled(re::kVkLeft);
    player.press(re::kVkEscape);
    open(147);
    at.hold(300, 308, 80, Type::kRightClick);
    player.press(re::kVkEscape);
    const float fast = scrolled(re::kVkRight);
    check(slow > 0 && fast > slow * 2,
          "the camera scrolls as the slider says: " + std::to_string(slow) + " " + std::to_string(fast));
}

RE_TEST_DATA(ingame_help_and_pause) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(600);
    rr::Mission& mission = *game.mission();
    at.shot("view");

    player.press(re::kVkF1);
    check(mission.helping(), "F1 shows the help");
    int ticks = at.ticks();
    player.frames(60);
    check(at.ticks() > ticks, "the game goes on behind it");
    at.shot("help");
    player.press(re::kVkF1);
    check(!mission.helping(), "F1 takes it away");

    player.press('P');
    check(mission.paused(), "P pauses");
    ticks = at.ticks();
    const int frames = mission.frames();
    const int seconds = mission.seconds();
    player.frames(120);
    check(at.ticks() == ticks && mission.frames() == frames && mission.seconds() == seconds, "nothing moves");
    at.shot("pause");
    // The camera and the commands still work.
    const float x = mission.camera().x;
    player.down(re::kVkRight);
    player.frames(10);
    player.up(re::kVkRight);
    check(std::fabs(mission.camera().x - x) > 1,
          "the camera scrolls while paused: " + std::to_string(mission.camera().x));
    player.press('P');
    player.frames(60);
    check(!mission.paused() && at.ticks() > ticks, "P goes on");

    // F, M and S: the software renderer of the original has nothing they switch.
    const rr::Image before = rr::test::picture(game, *at.renderer);
    for (const int key : {0x46, 0x4D, 0x53}) player.press(key);  // F, M, S
    check(rr::test::picture(game, *at.renderer).pixels == before.pixels && !mission.paused() && !mission.helping(),
          "F, M and S change nothing");

    player.press('D');
    check(mission.take_screenshot_request() && !mission.take_screenshot_request(), "D asks for one picture");
    const std::string name = rr::save_screenshot(at.saves, before);
    const std::wstring path = at.saves + L"/" + rr::test::widen(name);
    check(!name.empty() && rr::decode_tga(rr::test::read_file(path)).pixels == before.pixels,
          "written as TGA: " + name);
    const std::string next = rr::save_screenshot(at.saves, before);
    check(!next.empty() && next != name, "no picture is overwritten: " + next);
    rr::test::remove_file(path);
    rr::test::remove_file(at.saves + L"/" + rr::test::widen(next));
}

RE_TEST_DATA(ingame_camera_keys) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(600);
    rr::Mission& mission = *game.mission();
    const auto go = [&](int key) {
        player.press(key);
        player.frames(60);
        return mission.camera();
    };
    const auto same = [](const rr::Camera& a, const rr::Camera& b) {
        return a.heading == b.heading && a.x == b.x && a.y == b.y && a.z == b.z;
    };
    const rr::Camera home = mission.camera();

    const rr::Camera turned = go(re::kVkF4);
    check(std::fabs(std::fabs(turned.heading - home.heading) - 128) < 1 && turned.x == home.x, "F4 turns half round");

    // Without a key kept, F5 does nothing; Shift keeps the camera, the key alone flies back.
    check(same(go(re::kVkF5), turned), "nothing kept yet");
    player.down(re::kVkShift);
    player.press(re::kVkF5);
    player.up(re::kVkShift);
    check(!mission.messages().empty() && mission.messages().back().find('1') != std::string::npos,
          "it says which position was kept");
    go(re::kVkF4);
    check(same(go(re::kVkF5), turned), "F5 goes back to it");
    for (const int key : {re::kVkF6, re::kVkF7, re::kVkF8}) {
        player.down(re::kVkShift);
        player.press(key);
        player.up(re::kVkShift);
        const rr::Camera kept = mission.camera();
        go(re::kVkF4);
        check(same(go(key), kept), "F" + std::to_string(key - re::kVkF1 + 1) + " keeps one of its own");
    }

    // Ctrl+F1 to F4, in mission 7 with its three bases (a-07.lgd); the fourth player has none there.
    player.press(re::kVkF10);
    player.press(re::kVkUp, 2);
    player.press(re::kVkRight, 6);
    player.press(re::kVkDown, 2);
    player.press(re::kVkReturn);
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A7");
    player.frames(600);
    constexpr float kBases[][2] = {{1900, 1500}, {8300, 8100}, {8500, 1500}};
    for (const int i : {1, 2, 0, 3}) {
        const rr::Camera from = game.mission()->camera();
        player.down(re::kVkControl);
        player.press(re::kVkF1 + i);
        player.up(re::kVkControl);
        player.frames(60);
        const rr::Camera to = game.mission()->camera();
        const std::string what = "Ctrl+F" + std::to_string(i + 1) + " at " + std::to_string(static_cast<int>(to.x)) +
                                 " " + std::to_string(static_cast<int>(to.y));
        if (i == 3)
            check(same(from, to), "no base, no flight: " + what);
        else
            check(std::fabs(to.x - kBases[i][0]) < 1 && std::fabs(to.y - kBases[i][1]) < 1 &&
                      to.heading == from.heading && to.z == from.z,
                  what);
    }
    check(!game.mission()->helping(), "Ctrl+F1 shows no help");
}
