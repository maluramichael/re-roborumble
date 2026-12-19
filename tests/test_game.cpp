// The end of a mission and the saved games, driven by the events a player makes.
#include <windows.h>

#include <memory>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "game/save.h"
#include "gfx/png.h"
#include "gfx/renderer.h"
#include "platform/window.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kShiftKey = 0x10, kReturn = 0x0D;

// A folder for saved games without any: the temp folder keeps what the last run left.
std::wstring no_saves(const wchar_t* name) {
    const std::wstring folder = rr::test::temp_folder(name);
    for (int slot = 1; slot <= rr::kSaveSlots; ++slot)
        DeleteFileW((folder + L"\\rr-save" + std::to_wstring(slot) + L".txt").c_str());
    return folder;
}

struct Player {
    rr::Game& game;
    rr::Renderer& renderer;
    std::wstring shots;

    void send(rr::Event::Type type, int x, int y, int key) { game.input({type, x, y, key}); }
    void frames(int count) {
        for (int i = 0; i < count; ++i) game.frame();
    }
    // A click and a frame; the pointer then rests out of the way of the answers.
    void click(int x, int y) {
        send(rr::Event::Type::kClick, x, y, 0);
        send(rr::Event::Type::kRelease, x, y, 0);
        send(rr::Event::Type::kMove, 600, 300, 0);
        frames(1);
    }
    void press(int key) {
        send(rr::Event::Type::kKey, 0, 0, key);
        send(rr::Event::Type::kKeyUp, 0, 0, key);
        frames(1);
    }
    void cheat(int first, int second) {
        for (const int key : {kShiftKey, first, second}) send(rr::Event::Type::kKey, 0, 0, key);
        for (const int key : {kShiftKey, first, second}) send(rr::Event::Type::kKeyUp, 0, 0, key);
        frames(1);
    }
    // Through the doors: how many frames they took.
    int doors() {
        int count = 0;
        while (game.doors() && count < 200) frames(1), ++count;
        return count;
    }
    void shot(const wchar_t* name) {
        rr::Image picture;
        renderer.begin_frame(640, 480, 0);
        game.draw();
        renderer.end_frame(&picture);
        check(rr::write_png(shots + L"\\" + name + L".png", picture), "picture written");
    }
    std::string said() const {
        std::string out;
        for (const std::string& line : game.menu().talk().caption) out += line + "\n";
        for (const rr::Choice& choice : game.menu().talk().choices)
            for (const std::string& line : choice.lines) out += line + "\n";
        return out;
    }
    bool says(const char* text) const { return said().find(text) != std::string::npos; }

    // As tools/oracle/scenarios/briefing.txt does it: the talk of the president, Red Star, the briefing, start.
    void to_the_first_mission() {
        for (int i = 0; i < 8; ++i) click(320, 440);
        click(530, 130);
        for (int i = 0; i < 3; ++i) click(200, 250);
        click(300, 169);
        click(200, 300);
        click(380, 141);
        for (int i = 0; i < 4; ++i) click(200, 250);
        click(300, 169);
        click(200, 250);
    }
};

}  // namespace

RE_TEST(campaign_values_and_saved_games) {
    const std::string table = "# side level: time efficiency energy\nside a 1: 195 100 3\nside b 1: 10 20 1\n";
    const std::vector<uint8_t> data(table.begin(), table.end());
    const rr::Records record = rr::parse_records(data, 0, 1);
    check(record.seconds == 195 && record.efficiency == 100 && record.energy == 3, "the records of a mission");
    check(rr::parse_records(data, 1, 1).efficiency == 20, "of the other side");
    check(rr::money_text(0) == "$0" && rr::money_text(1000) == "$1 000" && rr::money_text(6500000) == "$6 500 000",
          "money in groups of three");

    rr::Report report;
    report.seconds = 3725;
    report.most = {200, 59};
    check(rr::fill_report("Spieldauer: \\playing_time", report, "\n") == "Spieldauer: \\1:02:05", "a value column");
    check(rr::fill_report("lebte |OWN_MOST_RESISTANT Minuten", report, "\n") == "lebte 3 Minuten", "minutes");

    const std::wstring folder = no_saves(L"rr-saves");
    check(!rr::read_save(folder, 1), "no game yet");
    check(rr::write_save(folder, 1, {"-ab", 1, 6500000, {{"CURRENT_LEVEL", 2}, {"SEEN", 1}}}), "written");
    const auto save = rr::read_save(folder, 1);
    check(save && save->name == "-ab" && save->side == 1 && save->money == 6500000 &&
              save->variables.at("CURRENT_LEVEL") == 2 && save->variables.at("SEEN") == 1,
          "and read back");
    const std::string cut = "re-roborumble save 1\nname=x\nCURRENT_LEVEL=2\n";
    rr::test::write_file(folder + L"\\rr-save2.txt", {cut.begin(), cut.end()});
    check(!rr::read_save(folder, 2), "a file that stops early is no game");
    check(!rr::write_save(L"", 1, {}), "without a folder nothing is saved");
}

// Victory, the doors, the question, saving, the report of the advisor, and loading the game again.
RE_TEST_DATA(campaign_wins_reports_saves_and_loads) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring folder = no_saves(L"rr-campaign");
    const std::wstring shots = rr::test::exe_folder() + L"\\end-shots";
    CreateDirectoryW(shots.c_str(), nullptr);

    rr::Game game(paks, *renderer, folder);
    Player player{game, *renderer, shots};
    player.to_the_first_mission();
    check(game.mission() && game.mission()->world(), "the first mission runs");
    if (!game.mission() || !game.mission()->world()) return;
    player.frames(14 * rr::kFramesPerSecond);
    player.press(kReturn);
    check(!game.doors(), "Enter does nothing while it runs");

    player.cheat('W', 'N');
    check(game.mission()->world()->outcome() == rr::Outcome::kWon, "Shift+W+N wins");
    player.frames(5 * rr::kFramesPerSecond);
    player.shot(L"won");
    check(!game.doors() && game.mission(), "the message stays until Enter");
    player.press(kReturn);
    check(game.doors(), "the doors shut");
    player.frames(14);
    player.shot(L"doors");
    check(player.doors() == 30 - 1 - 14 + 15, "in 30 frames and open again in 15");
    check(!game.mission(), "back in the room");
    check(game.menu().level() == 2 && game.menu().money() == 6500000,
          "the next level; time and energy bonus on the account");
    check(player.says("speichern"), "the robot asks whether to save");
    player.shot(L"prompt");

    player.click(200, 250);
    player.click(300, 142);  // yes
    player.click(200, 250);  // "where?"
    check(game.menu().talk().choices.size() == 9, "nine slots");
    player.shot(L"slots");
    player.click(300, 155);  // the third
    check(game.menu().typing(), "and a name is asked for");
    player.press(kReturn);
    check(game.menu().typing(), "without one nothing is saved");
    for (const char c : std::string("abc")) player.send(rr::Event::Type::kChar, 0, 0, c);
    player.press(0x08);
    check(player.says("ab_"), "backspace takes a letter away");
    player.shot(L"name");
    player.press(kReturn);

    check(player.says("Spieldauer: \\0:00:14") && player.says("\\0:03:15"), "the report: time and record");
    check(player.says("Effizienz: \\0 %") && player.says("\\$3 000 000"), "efficiency and time bonus");
    player.shot(L"report");
    player.click(200, 250);
    check(player.says("Info des Tages"), "one fact of the day");
    player.shot(L"fact");
    player.click(200, 250);
    player.shot(L"tip");
    check(game.menu().talk().shown, "a tip for the next mission");
    player.click(200, 250);
    check(!game.menu().talk().shown, "and the bubble closes");

    const auto saved = rr::read_save(folder, 3);
    check(saved && saved->name == "ab" && saved->money == 6500000 && saved->side == 0, "slot 3 holds the campaign");

    // A second start of the game: main menu, "load".
    rr::Game again(paks, *renderer, folder);
    Player loader{again, *renderer, shots};
    for (int i = 0; i < 8; ++i) loader.click(320, 440);
    loader.click(530, 130);
    loader.click(360, 435);  // the robot
    loader.click(200, 250);
    check(loader.says("Spiel laden"), "the main menu");
    loader.click(300, 120);
    check(again.menu().talk().choices.size() == 1 && loader.says("ab"), "the one saved game is listed");
    loader.shot(L"load");
    loader.click(300, 165);
    check(again.doors(), "doors to the loaded game");
    loader.doors();
    check(again.menu().level() == 2 && again.menu().money() == 6500000 && !again.mission(), "as it was saved");
    loader.shot(L"loaded");
    check(again.menu().talk().choices.size() == 2 && loader.says("Mission"), "the briefing is offered");
}

// Defeat: no report and no saving, the mission starts over.
RE_TEST_DATA(campaign_defeat_restarts_the_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"\\end-shots";
    CreateDirectoryW(shots.c_str(), nullptr);

    rr::Game game(paks, *renderer, no_saves(L"rr-defeat"));
    Player player{game, *renderer, shots};
    player.to_the_first_mission();
    if (!game.mission() || !game.mission()->world()) return check(false, "the first mission runs");
    player.frames(2 * rr::kFramesPerSecond);
    player.press(0x20);  // the build screen
    check(game.mission()->building(), "open");
    player.cheat('L', 'S');
    player.frames(1);
    check(game.mission()->world()->outcome() == rr::Outcome::kLost && !game.mission()->building(),
          "Shift+L+S loses and closes the build screen");
    player.shot(L"lost");
    player.press(kReturn);
    player.doors();
    const rr::World* world = game.mission() ? game.mission()->world() : nullptr;
    check(
        world && world->outcome() == rr::Outcome::kRunning && world->funds(0) == 1600 && game.menu().money() == 2500000,
        "the mission starts over, the account is as before");
    player.shot(L"restarted");

    // The second try is won; "no" to saving goes straight to the report.
    player.cheat('W', 'N');
    player.press(kReturn);
    player.doors();
    player.click(200, 250);
    player.click(300, 168);  // no
    check(player.says("Verlorene Robos: \\0") && game.menu().level() == 2, "the report, without saving");
}
