// The talks and the main menu made of them.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "assets/font.h"
#include "assets/pak.h"
#include "assets/picture.h"
#include "game/dialog.h"
#include "game/menu.h"
#include "gfx/png.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

const char* const kScript =
    ":start\r\nSWITCH\r\nIF SEEN = 1 THEN ask ELSE hello\r\n\r\n"
    ":hello\r\nTALKER\r\n  >>ask\r\n    One, \r\n     two.@Three.\r\n\r\nSETVARIABLE SEEN 1\r\n\r\n"
    ":ask\r\nYOU\r\n  >>gone\r\n    Volume #sound_fx_volume\r\n  >>start\r\n    No\r\nQUESTION I need...\r\n\r\n"
    ":later\r\nSWITCH\r\nRUNBANDIT\r\nIF SEEN > 0 THEN ask\r\n\r\n:end";

}  // namespace

RE_TEST(dialog_reads_and_runs_a_script) {
    const rr::DialogFile file = rr::parse_dialog(kScript);
    const rr::Dialog dialog(file, rr::parse_dialog(":gone\r\nTALKER\r\n  >>x\r\n    From common.\r\n"));
    rr::Variables variables;
    check(dialog.first() == "start", "the first label is the entry");
    rr::Talk talk = dialog.run("start", variables);
    check(talk.shown && !talk.you && talk.choices.size() == 1, "the ELSE branch talks");
    check(talk.choices[0].lines == std::vector<std::string>{"One, ", " two.", "Three."}, "text keeps its spaces");
    check(variables["SEEN"] == 1, "a command after the text runs");
    talk = dialog.run("start", variables);
    check(talk.you && talk.choices.size() == 2, "the THEN branch asks");
    check(talk.choices[0].lines == std::vector<std::string>{"Volume"}, "the name of a setting is no text");
    check(talk.caption == std::vector<std::string>{"I need..."}, "caption");
    check(dialog.run("gone", variables).choices.size() == 1, "found in common");
    talk = dialog.run("later", variables);
    check(talk.shown && talk.unbuilt == std::vector<std::string>{"RUNBANDIT"}, "unbuilt commands are passed over");
    check(dialog.run("nowhere", variables).missing == "nowhere", "a label that is none");
    const rr::Talk loop = rr::Dialog(rr::parse_dialog(":a\nSWITCH\nGOTO a\n"), {}).run("a", variables);
    check(!loop.shown && loop.missing == "a", "a script that only jumps ends");
}

RE_TEST(pictures_decode) {
    // 2x1, 24 bit, bottom up: blue, green.
    std::vector<uint8_t> tga(18);
    tga[2] = 2;
    tga[12] = 2;
    tga[14] = 1;
    tga[16] = 24;
    tga.insert(tga.end(), {255, 0, 0, 0, 255, 0});
    rr::Image image = rr::decode_tga(tga);
    check(image.pixels == std::vector<uint32_t>{0xFF0000FF, 0xFF00FF00}, "tga");
    rr::make_transparent(image, 0x00FF00);
    check(image.pixels[1] == 0x0000FF00, "see-through colour");

    // 4x1: a run of three of colour 1, then colour 0.
    std::vector<uint8_t> pcx(128);
    pcx[0] = 10;
    pcx[2] = 1;
    pcx[3] = 8;
    pcx[8] = 3;
    pcx[65] = 1;
    pcx[66] = 4;
    pcx.insert(pcx.end(), {0xC3, 1, 0, 12});
    std::vector<uint8_t> palette(768);
    palette[3] = 0xAA;
    pcx.insert(pcx.end(), palette.begin(), palette.end());
    check(rr::decode_pcx(pcx).pixels == std::vector<uint32_t>{0xFFAA0000, 0xFFAA0000, 0xFFAA0000, 0xFF000000}, "pcx");

    // The glyph 'A' is the first three pixels, its baseline the only row; the last pixel is the background.
    std::vector<uint8_t> fnt(256 * 24);
    const uint8_t record[] = {0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0};
    std::memcpy(&fnt['A' * 24], record, sizeof(record));
    std::vector<uint8_t> glyphs = pcx;
    glyphs[128] = 0xC1;  // background first, so that the corner pixel is colour 0
    glyphs[129] = 0;
    glyphs.insert(glyphs.begin() + 130, {0xC3, 1});
    glyphs.erase(glyphs.begin() + 132);
    glyphs[8] = 3;
    const rr::Font font(glyphs, fnt);
    check(font.width("AA") == 10, "advance");
    for (const std::vector<uint8_t>& bad : {std::vector<uint8_t>(), std::vector<uint8_t>(900)}) {
        bool thrown = false;
        try {
            rr::decode_pcx(bad);
        } catch (const std::exception&) {
            thrown = true;
        }
        check(thrown, "a broken file is refused");
    }
}

RE_TEST_DATA(pictures_decode_all) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    int pictures = 0, good = 0, fonts = 0;
    for (const std::string& name : paks.names()) {
        const std::string extension = name.substr(name.find_last_of('.') + 1);
        if (extension != "tga" && extension != "pcx" && extension != "fnt") continue;
        try {
            if (extension == "fnt") {
                const rr::Font font(paks.read(name.substr(0, name.size() - 3) + "pcx"), paks.read(name));
                check(font.width("A") > 0, name + " has an A");
                ++fonts;
                continue;
            }
            ++pictures;
            const rr::Image image =
                extension == "tga" ? rr::decode_tga(paks.read(name)) : rr::decode_pcx(paks.read(name));
            good += !image.pixels.empty();
        } catch (const std::exception& error) {
            check(false, name + ": " + error.what());
        }
    }
    check(good == pictures && pictures > 0, std::to_string(good) + " of " + std::to_string(pictures) + " pictures");
    check(fonts > 0, std::to_string(fonts) + " fonts");
    re::test::progress("pictures", good, pictures);
}

// Every label of every talk runs; what the scripts want beyond the engine is exactly this list.
RE_TEST_DATA(dialogs_of_the_game_run) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const auto load = [&](const std::string& name) {
        const std::vector<uint8_t> data = paks.read(name);
        return rr::parse_dialog({data.begin(), data.end()});
    };
    const rr::DialogFile common = load("common.dlg");
    // common.dlg also jumps to labels that only the file of the talking character has.
    std::set<std::string> everywhere;
    for (const std::string side : {"a-", "b-"})
        for (const std::string name : {"robo", "presid", "advsr", "spy", "proffs"})
            for (const auto& node : load(side + name + ".dlg").nodes) everywhere.insert(node.first);
    std::set<std::string> commands, actions;
    int files = 0;
    for (const std::string side : {"a-", "b-"})
        for (const std::string name : {"robo", "presid", "advsr", "spy", "proffs"}) {
            const rr::DialogFile file = load(side + name + ".dlg");
            const rr::Dialog dialog(file, common);
            ++files;
            for (const rr::DialogFile* part : {&file, &common})
                for (const auto& [label, node] : part->nodes) {
                    const auto target = [&, part = part](const std::string& to) {
                        const bool own = part == &file ? file.nodes.count(to) > 0 : everywhere.count(to) > 0;
                        if (!own && !common.nodes.count(to)) actions.insert(to);
                    };
                    rr::Variables variables;
                    for (const std::string& command : dialog.run(label, variables).unbuilt) commands.insert(command);
                    for (const rr::Choice& choice : node.choices) target(choice.target);
                    for (const std::string& line : node.commands) {
                        const std::string word = line.substr(0, line.find(' '));
                        const size_t then = line.find(" THEN ");
                        if (word == "GOTO")
                            target(line.substr(5, line.find_last_not_of(' ') - 4));
                        else if (word == "IF" && then != std::string::npos)
                            target(line.substr(then + 6, line.find(' ', then + 6) - then - 6));
                        else if (word != "SETVARIABLE" && word != "QUESTION" && word != "CLOSEWINDOW")
                            commands.insert(word);
                    }
                }
        }
    const std::set<std::string> expected_commands = {"ADVANCE_LEVEL_PREVIEW",
                                                     "BUYRANDOMINVENTION",
                                                     "CHECKGAMES",
                                                     "CHOOSESAVE",
                                                     "CLOSE_LEVEL_PREVIEW",
                                                     "ENABLEEDIT",
                                                     "HOSTNAME",
                                                     "LISTBASEUPGRADES",
                                                     "LISTBOOSTERS",
                                                     "LISTGAMES",
                                                     "LISTSERVERS",
                                                     "LOOKFORSERVERS",
                                                     "MULTIPLAYERSTATS",
                                                     "MULTIPLAYERWINDOW",
                                                     "OPEN_LEVEL_PREVIEW",
                                                     "RUNBANDIT",
                                                     "SAVENAME",
                                                     "STARTSERVER"};
    const std::set<std::string> expected_actions = {"P_acquired_secret",
                                                    "P_negotiations",
                                                    "P_price_accepted",
                                                    "R_run_briefing",
                                                    "advisor_goto_level",
                                                    "advisor_random_funny_fact",
                                                    "bumps",
                                                    "dddddddd",
                                                    "do_newgame",
                                                    "do_quit",
                                                    "do_quit_2",
                                                    "do_save",
                                                    "ffffffffffff",
                                                    "fffffffffffff",
                                                    "filtering",
                                                    "gamma",
                                                    "lowquality",
                                                    "mipmaps",
                                                    "multiplayer_address_specified",
                                                    "music_volume",
                                                    "notexistent",
                                                    "play_level",
                                                    "restart_game",
                                                    "return_to_game",
                                                    "rotate_speed",
                                                    "run_multiplayer",
                                                    "scroll_speed",
                                                    "shadows",
                                                    "sound_fx_volume",
                                                    "sound_reverse",
                                                    "spy_buy_unit_info",
                                                    "spy_price_accepted",
                                                    "zoom_speed"};
    const auto listed = [](const std::set<std::string>& found, const std::set<std::string>& expected) {
        std::string difference;
        for (const std::string& name : found)
            if (!expected.count(name)) difference += " +" + name;
        for (const std::string& name : expected)
            if (!found.count(name)) difference += " -" + name;
        return difference;
    };
    check(commands == expected_commands, "commands:" + listed(commands, expected_commands));
    check(actions == expected_actions, "actions:" + listed(actions, expected_actions));
    re::test::progress("dialog files", files + 1, 11);
}

// The states of tools/oracle/scenarios/menu.txt. The pictures are left in menu-shots next to the test program, for
// tools/oracle_compare.py against the run of the original (docs/slice.md).
RE_TEST_DATA(menu_runs_and_renders) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    rr::Menu menu(paks);
    const std::wstring folder = rr::test::exe_folder() + L"\\menu-shots";
    CreateDirectoryW(folder.c_str(), nullptr);
    std::vector<uint32_t> last;
    const auto shot = [&](const wchar_t* name) {
        const rr::Image& picture = menu.picture();
        check(picture.width == 640 && picture.height == 480, "640x480");
        check(picture.pixels != last, "every state looks different");
        last = picture.pixels;
        check(rr::write_png(folder + L"\\" + name + L".png", picture), "picture written");
    };
    const auto click_and_leave = [&](int x, int y) {
        menu.click(x, y);
        menu.move(600, 300);
    };
    const auto rest_on = [&](int x) {
        menu.move(x, 435);
        menu.tick(1000);
    };

    menu.move(600, 300);
    shot(L"menu-gruss");
    check(menu.take_sounds().empty(), "silent until something is clicked");
    click_and_leave(200, 250);
    shot(L"menu-haupt");
    check(menu.take_sounds() == std::vector<std::string>{"wav/menu1.wav"}, "a click sounds");
    check(paks.contains("wav/menu1.wav"), "the sound is there");
    menu.move(300, 120);
    shot(L"menu-hover");
    rest_on(110);
    shot(L"name-presid");
    rest_on(175);
    shot(L"name-advsr");
    rest_on(235);
    shot(L"name-spy");
    rest_on(295);
    shot(L"name-proffs");
    rest_on(360);
    shot(L"name-robo");
    click_and_leave(300, 171);
    shot(L"menu-ende-frage");
    click_and_leave(200, 250);
    shot(L"menu-ende-antwort");
    click_and_leave(300, 171);  // "Nein."
    check(!menu.quit(), "no quit after Nein");
    click_and_leave(300, 120);
    shot(L"menu-laden");
    click_and_leave(200, 250);
    click_and_leave(300, 95);
    click_and_leave(200, 250);
    click_and_leave(300, 120);
    click_and_leave(200, 250);
    shot(L"mehrspieler-antworten");
    // Loading: counting the saved games is not built, the script then finds none, as the original does without any.
    check(menu.take_unbuilt() == std::vector<std::string>{"CHECKGAMES"}, "only loading is unbuilt up to here");
    click_and_leave(235, 435);
    shot(L"spion");
    click_and_leave(200, 250);
    shot(L"spion-2");
    click_and_leave(116, 435);
    shot(L"knopf-presid");
    click_and_leave(177, 435);
    shot(L"knopf-advsr");
    click_and_leave(297, 435);
    shot(L"knopf-proffs");

    // An action the engine cannot do yet is named, and a click returns to the answers.
    click_and_leave(360, 435);
    const std::vector<uint32_t> main_menu = menu.picture().pixels;
    click_and_leave(300, 70);  // new campaign
    click_and_leave(200, 250);
    menu.click(300, 145);  // "Ja"
    menu.move(600, 300);
    check(menu.take_unbuilt() == std::vector<std::string>{"do_newgame"}, "reported");
    check(!menu.quit() && menu.picture().pixels != main_menu, "a notice instead");
    click_and_leave(200, 250);

    // Keys: escape asks, up and down choose, return takes.
    menu.key(re::kVkEscape);
    menu.key(re::kVkReturn);  // the question
    menu.key(re::kVkDown);
    menu.key(re::kVkDown);
    menu.key(re::kVkUp);
    menu.key(re::kVkReturn);  // "Ja."
    check(!menu.quit(), "the robot says goodbye first");
    menu.key(re::kVkReturn);
    check(menu.quit(), "Spiel verlassen");
}
