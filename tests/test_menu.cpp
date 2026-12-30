// The talks and the main menu made of them.
#include <algorithm>
#include <cstring>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/font.h"
#include "assets/map.h"
#include "assets/pak.h"
#include "assets/picture.h"
#include "game/dialog.h"
#include "game/light.h"
#include "game/menu.h"
#include "game/preview.h"
#include "gfx/image.h"
#include "platform/window.h"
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

// Through the talk of the president (eight sentences) to the choice of the leader.
void skip_intro(rr::Menu& menu) {
    for (int i = 0; i < 8; ++i) menu.click(320, 440);
}

// As in tools/oracle/scenarios/menu.txt: the Red Star leader, then Zuom IV wakes and greets.
void to_the_greeting(rr::Menu& menu) {
    skip_intro(menu);
    menu.click(530, 130);
    menu.click(360, 435);
    menu.take_sounds();
    menu.take_unbuilt();
}

}  // namespace

RE_TEST(intro_reads_its_script) {
    const std::vector<rr::IntroLine> intro = rr::parse_intro(
        "black\r\nfadein intro\\a.tga\r\n\r\npresident_text One\\\r\ntwo\r\n\r\nside_b_text Three\r\nside_a_text Four");
    check(intro.size() == 3, "three sentences, the other commands say nothing");
    check(intro.size() == 3 && intro[0].who == rr::IntroLine::Who::kPresident &&
              intro[0].lines == std::vector<std::string>{"One", "two"},
          "a backslash goes on in the next line");
    check(intro.size() == 3 && intro[1].who == rr::IntroLine::Who::kSideB && intro[2].who == rr::IntroLine::Who::kSideA,
          "who speaks");
}

// The numbers are those of the original on a map of checkered ground (docs/exploration.md).
RE_TEST(preview_sees_the_ground_as_the_original) {
    const std::vector<rr::Camera> cameras =
        rr::parse_seq("2\r\n0 -35 4100 4100 -1500 90\r\n90 0 4100 4100 -1500 90\r\n");
    check(cameras.size() == 2 && cameras[0].pitch == -35 && cameras[1].heading == 90, "seq");
    bool thrown = false;
    try {
        rr::parse_seq("3\r\n0 0 0 0 0 90\r\n");
    } catch (const std::exception&) {
        thrown = true;
    }
    check(thrown, "a short seq is refused");

    rr::Ground ground;
    ground.width = ground.height = 41;
    for (int y = 0; y < 41; ++y)
        for (int x = 0; x < 41; ++x)
            ground.cells.push_back(static_cast<uint16_t>(x == 23 && y == 20 ? 2 : (x + y) % 2));
    for (const uint32_t colour : {0xFFFF0000u, 0xFF00FF00u, 0xFF0000FFu}) ground.textures.push_back({1, 1, {colour}});

    // Tilted: the rows where one cell gives way to the next, down the column 86 of the window.
    const auto renderer = rr::make_soft_renderer(nullptr);
    rr::Scene map;
    rr::add_ground(map, ground, *renderer);
    const rr::Image tilted = rr::render_preview(map, cameras[0], *renderer);
    std::vector<int> borders;
    for (int y = 1; y < tilted.height; ++y)
        if (tilted.pixels[y * 180 + 86] != tilted.pixels[(y - 1) * 180 + 86]) borders.push_back(y);
    const std::vector<int> original = {5, 10, 16, 22, 29, 38, 48, 61, 75, 93, 117};
    bool close = borders.size() == original.size();
    for (size_t i = 0; close && i < original.size(); ++i) close = std::abs(borders[i] - original[i]) <= 1;
    check(close, "cell borders of the tilted view");

    // Turned by 90 of 256, straight down: the cell three to the east appears down and to the left.
    const rr::Image turned = rr::render_preview(map, cameras[1], *renderer);
    check(turned.pixels[120 * 180 + 47] == 0xFF0000FFu, "the marked cell");
    check(rr::render_preview(map, {0, 0, -9000, -9000, -1500}, *renderer).pixels[0] == 0xFF000000u,
          "black beyond the map");
}

// Every map as a 3D view from above its middle, drawn by both renderers.
RE_TEST(preview_takes_the_half_texture_when_it_shrinks) {
    // Black and white columns, one texel wide: the half texture is their mean, a plain grey.
    rr::Image stripes{64, 64, {}};
    for (int i = 0; i < 64 * 64; ++i) stripes.pixels.push_back(i % 2 ? 0xFFFFFFFFu : 0xFF000000u);
    rr::Ground ground;
    ground.width = ground.height = 1;
    ground.cells = {0};
    ground.textures = {stripes};
    const auto renderer = rr::make_soft_renderer(nullptr);
    rr::Scene map;
    rr::add_ground(map, ground, *renderer);
    const auto centre = [&](float distance) {
        return rr::render_preview(map, {0, 0, 101, 101, -distance}, *renderer).pixels[67 * 180 + 90];
    };
    check(centre(8000) == 0xFF7B7D7Bu, "far away: the half texture, in 16 bit colour");
    const uint32_t close_by = centre(200);
    check(close_by == 0xFF000000u || close_by == 0xFFFFFFFFu, "near: the texture as it is");

    // With a palette the half texture only takes its colours: black is nearer to the mean 127 than white.
    ground.textures[0].palette = {0xFF000000u, 0xFFFFFFFFu};
    rr::Scene paletted;
    rr::add_ground(paletted, ground, *renderer);
    check(rr::render_preview(paletted, {0, 0, 101, 101, -8000}, *renderer).pixels[67 * 180 + 90] == 0xFF000000u,
          "far away: the nearest colour of the palette");
}

// The numbers follow the formulas of the original (docs/exploration.md).
RE_TEST(light_and_shadow_as_the_original) {
    // Red light straight over the corner, reaching 2000 units, and one of half the strength 1000 units beside it.
    const std::vector<rr::Light> lights{{0, 0, -1000, 1, 0, 0, 1, 2000.0f * 2000, 0},
                                        {1000, 0, -1000, 0, 1, 0, 0.5f, 2000.0f * 2000, 0}};
    check(rr::ground_light(lights, 10, 0, 0) == 0xBE5F0A, "cut at 190; a third less at 1000 units of 1732");
    check(rr::ground_light({}, 10, 0, 0) == 0x0A0A0A, "ambient alone");

    rr::MapSettings sun;
    sun.light_z = -30000;
    sun.object_ambient = 10;
    check(rr::object_light(lights, sun, {0, 0, 0}, {0, 0, 1}, 1) == 0xC9370A, "facing up: distance and angle");
    check(rr::object_light(lights, sun, {0, 0, 0}, {0, 0, -1}, 1) == 0x0A0A0A, "facing down: no light reaches");
    const std::vector<rr::Light> none;
    check(rr::object_light(none, sun, {0, 0, 0}, {1, 0, -0.1f}, 1) == 0x050505, "turned a little from the sun");

    // Two cells on a side: the mask has 2 * 2 / 200 texels per unit, the sun stands straight above.
    rr::ShadowMask shadow(sun, 2, 2);
    check(shadow.shade(0xBEBEBE, 0, 0) == 0xBDBDBD, "every light is multiplied by 255 of 256");
    shadow.cast({rr::Position{-10, -10, 50}, rr::Position{300, -10, 50}, rr::Position{-10, 300, 50}});
    check(shadow.shade(0xBEBEBE, 0, 0) == 0x0E0E0E, "shaded: shadow_level 20 of 256");
    check(shadow.shade(0xBEBEBE, 2, 2) == 0xBDBDBD, "outside the triangle");

    rr::ShadowMask below(sun, 2, 2);
    below.cast({rr::Position{-10, 75, 50}, rr::Position{300, 75, 50}, rr::Position{-10, 125, 50}});
    check(below.shade(0xBEBEBE, 0, 0) == 0x656565, "the second texel row of a corner is two rows further");
}

// The Direct3D program of the original: half off below the model, softer on the edges, nothing beside it.
RE_TEST(shadow_of_a_robot_from_above) {
    // A square of 100 units, half as wide as the picture.
    const std::vector<rr::Position> square = {{-50, -50, 0}, {50, -50, 0}, {50, 50, 0},
                                              {-50, -50, 0}, {50, 50, 0},  {-50, 50, 0}};
    const rr::Image shadow = rr::robot_shadow(square, 0.005f, 0);
    const auto texel = [&](int x, int y) { return shadow.pixels[static_cast<size_t>(y) * 32 + x] & 255; };
    check(shadow.width == 32 && shadow.height == 32 && texel(16, 16) == 127, "half in the middle");
    check(texel(3, 16) == 0 && texel(28, 16) == 0 && texel(16, 3) == 0 && texel(16, 28) == 0, "nothing beside it");
    size_t soft = 0;
    for (int x = 0; x < 32; ++x) soft += texel(x, 16) > 0 && texel(x, 16) < 127;
    check(soft == 2, "one soft texel on each side, " + std::to_string(soft));
}

RE_TEST(corners_of_obstacles_share_their_light) {
    rr::Welds welds;
    const int first = 0, second = 0;  // two objects, in the order of the .map
    const uint32_t a = welds.add({0, 0, 0});
    welds.shine(a, 1, &first);
    welds.shine(a, 2, &first);
    check(welds.light(a) == 2, "the last corner of an object counts");
    welds.shine(a, 3, &second);
    check(welds.add({4.9f, -4.9f, 0}) == a && welds.light(a) == 2, "the first object keeps its light");
    check(welds.add({5, 0, 0}) != a, "5 units apart: a corner of its own");
    welds.turn(a, {1, 0, 0});
    welds.turn(a, {0, 0, 1});
    const rr::Position n = welds.normal(a);
    check(std::abs(n[0] - 0.7071f) < 0.001f && n[1] == 0 && n[2] == n[0], "welded faces share one normal");
}

RE_TEST_DATA(preview_renders_every_map) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::Window window("test", rr::kPreviewWidth, rr::kPreviewHeight);
    int rendered = 0;
    size_t differ = 0, pixels = 0;
    for (const std::string& name : rr::map_names(paks)) {
        try {
            const auto soft = rr::make_soft_renderer(nullptr);
            const auto d3d9 = rr::test::other_renderer(&window);
            if (!d3d9) {
                check(false, "Direct3D 9 device");
                return;
            }
            const rr::Map map = rr::load_map(paks, name);
            const rr::Camera camera{0, -35, map.field.width * 100.0f, map.field.height * 100.0f, -3500};
            const rr::Image left = rr::render_preview(rr::load_scene(paks, name, *soft), camera, *soft);
            const rr::Image right = rr::render_preview(rr::load_scene(paks, name, *d3d9), camera, *d3d9);
            const size_t black = static_cast<size_t>(std::count(left.pixels.begin(), left.pixels.end(), 0xFF000000u));
            if (black == left.pixels.size()) check(false, name + ": nothing to see");
            for (size_t i = 0; i < left.pixels.size(); ++i) differ += left.pixels[i] != right.pixels[i];
            pixels += left.pixels.size();
            ++rendered;
        } catch (const std::exception& error) {
            check(false, name + ": " + error.what());
        }
    }
    check(rendered == 44, std::to_string(rendered) + " of 44 maps rendered");
    check(differ <= rr::test::renderer_slack(pixels),
          "both renderers: " + std::to_string(differ) + " of " + std::to_string(pixels) + " pixels differ");
}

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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::Menu menu(paks);
    const std::string folder = rr::test::exe_folder() + "/menu-shots";
    rr::test::make_folder(folder);
    std::vector<uint32_t> last;
    const auto shot = [&](const char* name) {
        const rr::Image& picture = menu.picture();
        check(picture.width == 640 && picture.height == 480, "640x480");
        check(picture.pixels != last, "every state looks different");
        last = picture.pixels;
        check(rr::write_png(folder + "/" + name + ".png", picture), "picture written");
    };
    const auto click_and_leave = [&](int x, int y) {
        menu.click(x, y);
        menu.move(600, 300);
    };
    const auto rest_on = [&](int x) {
        menu.move(x, 435);
        menu.tick(1000);
    };

    check(menu.screen() == rr::Menu::Screen::kIntro && menu.take_sounds().empty(), "the intro starts silent");
    to_the_greeting(menu);
    menu.move(600, 300);
    shot("menu-gruss");
    click_and_leave(200, 250);
    shot("menu-haupt");
    check(menu.take_sounds() == std::vector<std::string>{"wav/menu1.wav"}, "a click sounds");
    check(paks.contains("wav/menu1.wav"), "the sound is there");
    menu.move(300, 120);
    shot("menu-hover");
    rest_on(110);
    shot("name-presid");
    rest_on(175);
    shot("name-advsr");
    rest_on(235);
    shot("name-spy");
    rest_on(295);
    shot("name-proffs");
    rest_on(360);
    shot("name-robo");
    click_and_leave(300, 171);
    shot("menu-ende-frage");
    click_and_leave(200, 250);
    shot("menu-ende-antwort");
    click_and_leave(300, 171);  // "Nein."
    check(!menu.quit(), "no quit after Nein");
    click_and_leave(300, 120);
    shot("menu-laden");
    click_and_leave(200, 250);
    click_and_leave(300, 95);
    click_and_leave(200, 250);
    click_and_leave(300, 120);
    click_and_leave(200, 250);
    shot("mehrspieler-antworten");
    // Loading without a saved game says so and leads back.
    check(menu.take_unbuilt().empty(), "nothing is unbuilt up to here");
    click_and_leave(235, 435);
    shot("spion");
    click_and_leave(200, 250);
    shot("spion-2");
    click_and_leave(116, 435);
    shot("knopf-presid");
    click_and_leave(177, 435);
    shot("knopf-advsr");
    click_and_leave(297, 435);
    shot("knopf-proffs");

    // An action the engine cannot do yet is named, and a click returns to the answers.
    click_and_leave(360, 435);
    const std::vector<uint32_t> main_menu = menu.picture().pixels;
    click_and_leave(300, 70);  // new campaign
    click_and_leave(200, 250);
    menu.click(300, 145);  // "Ja"
    menu.move(600, 300);
    check(menu.take_unbuilt().empty() && menu.screen() == rr::Menu::Screen::kIntro, "the campaign starts over");
    check(!menu.quit() && menu.picture().pixels != main_menu, "with the president");
    to_the_greeting(menu);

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

// From the main menu to the preview of the first mission, as tools/oracle/scenarios/briefing.txt does it in the
// original (Terraflux: briefing-b.txt). The pictures are left in briefing-shots for tools/oracle_compare.py
// (docs/slice.md).
RE_TEST_DATA(briefing_leads_to_the_preview) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    rr::Menu menu(paks);
    const std::string folder = rr::test::exe_folder() + "/briefing-shots";
    rr::test::make_folder(folder);
    const auto shot = [&](const char* name) {
        check(rr::write_png(folder + "/" + name + ".png", menu.picture()), "picture written");
    };
    const auto click = [&](int x, int y, int rest_x = 600, int rest_y = 300) {
        menu.click(x, y);
        menu.move(rest_x, rest_y);
    };
    // Main menu, "new campaign", "yes".
    to_the_greeting(menu);
    click(200, 250);
    click(300, 70);
    click(200, 250);
    click(300, 145);
    check(menu.screen() == rr::Menu::Screen::kIntro, "new campaign");

    menu.move(600, 300);
    shot("01-vorspann");
    for (int i = 1; i <= 8; ++i) {
        menu.click(320, 440);
        if (i == 3) shot("01-seite-b");
        if (i == 5) shot("01-seite-a");
    }
    check(menu.screen() == rr::Menu::Screen::kChoose, "choose a leader");
    menu.move(320, 440);
    shot("02-anfuehrer");
    menu.move(530, 380);
    shot("02-brainpower");
    click(530, 130, 320, 240);
    check(menu.screen() == rr::Menu::Screen::kTalk && menu.side() == 0, "Red Star");
    shot("03-gespraech");

    click(200, 250);
    click(200, 250);  // "A woman?"
    click(200, 250);
    click(300, 169, 600, 300);  // the second of the two answers
    click(200, 300);
    shot("05-missionsfrage");
    click(380, 141, 380, 141);
    check(menu.preview() == 1, "the first view");
    shot("br-1");
    click(200, 250);
    check(menu.preview() == 2, "the second view");
    shot("br-2");
    click(200, 250);
    check(menu.preview() == 0, "closed");
    shot("br-3");
    click(200, 250);
    shot("br-frage");
    check(menu.take_unbuilt().empty(), "nothing on the way is unbuilt");
    click(300, 169);  // "start the mission"
    click(200, 250);
    check(menu.take_unbuilt().empty() && menu.take_start() == 1, "the first mission of Red Star is asked for");
    check(menu.take_start() == 0, "once");

    // Terraflux: its own president's representative, its own briefing. A second start of the game.
    rr::Menu other(paks);
    const auto go = [&](int x, int y, int rest_x = 600, int rest_y = 300) {
        other.click(x, y);
        other.move(rest_x, rest_y);
    };
    const auto picture = [&](const char* name) {
        check(rr::write_png(folder + "/" + name + ".png", other.picture()), "picture written");
    };
    skip_intro(other);
    go(530, 380, 320, 240);
    check(other.screen() == rr::Menu::Screen::kTalk && other.side() == 1, "Terraflux");
    picture("b-gespraech");
    go(200, 250);  // after her greeting
    go(300, 144);
    go(200, 250);  // after the names
    go(300, 125);
    go(200, 250);
    picture("b-frage");
    go(300, 118, 300, 118);  // "What is my first task?"
    go(200, 250);
    check(other.preview() == 1, "a view of b-01");
    picture("b-br-1");
    go(200, 250);
    check(other.preview() == 2, "and the next");
    picture("b-br-2");
    check(other.take_unbuilt().empty(), "nothing unbuilt");
}

namespace {

// Where the talks lead that the engine continues itself: Menu::say, Menu::haggled and the lists of the professor.
std::vector<std::string> engine_leads_to(const std::string& action, int level) {
    const std::string number = std::to_string(level);
    if (action == "R_run_briefing") return {"R_briefing_" + number};
    if (action == "advisor_goto_level") return {"A_" + number};
    if (action == "advisor_random_funny_fact") {
        std::vector<std::string> facts;
        for (int i = 1; i <= 8; ++i) facts.push_back("advisor_funny_fact_" + std::to_string(i));
        return facts;
    }
    if (action == "LISTBOOSTERS" || action == "LISTBASEUPGRADES") return {"P_price"};
    if (action == "BUYRANDOMINVENTION") return {"P_price", "P_no_secret_inventions"};
    if (action == "P_price_accepted")
        return {"P_no_money",
                "P_price_accepted_booster",
                "P_price_accepted_base",
                "P_price_accepted_surprise_1",
                "P_price_accepted_surprise_2",
                "P_price_accepted_surprise_3"};
    if (action == "P_negotiations")
        return {"P_negotiations_free", "P_negotiations_less", "P_negotiations_nochange",
                "P_negotiations_more", "P_negotiations_lost", "P_negotiations_nomoney"};
    if (action == "P_acquired_secret") return {"P_inventions"};
    if (action == "spy_buy_unit_info") return {"spy_price"};
    if (action == "spy_price_accepted") return {"spy_no_money", "spy_" + number};
    if (action == "CHOOSESAVE") return {"choose_save_name"};
    if (action == "do_save") return {"save_done"};
    return {};
}

}  // namespace

// Terraflux between the missions: every label the talks of the briefing room reach before each mission is there and
// says something, and the briefing shows every view of its camera file.
RE_TEST_DATA(terraflux_talks_are_complete) {
    const rr::PakSet paks = rr::test::paks_of(game_dir);
    const auto load = [&](const std::string& name) {
        const std::vector<uint8_t> data = paks.read(name);
        return rr::parse_dialog({data.begin(), data.end()});
    };
    const rr::DialogFile common = load("common.dlg");
    // Ends of a talk: the mission starts, or another character goes on, whose talks are walked on their own.
    const std::set<std::string> ends = {"play_level", "advisor_report"};
    for (int level = 1; level <= 16; ++level) {
        const std::string number = std::to_string(level);
        const std::pair<const char*, std::vector<std::string>> talks[] = {
            {"presid", {level == 1 ? "R_first" : "R_briefing"}},
            {"advsr", {"A_" + number, "advisor_report"}},
            {"spy", {"spy", "close_spy"}},
            {"proffs", {"P_" + number, "P_inventions", "close_spy"}},
            {"robo", {"prompt_for_save"}}};
        for (const auto& [name, starts] : talks) {
            const rr::DialogFile file = load(std::string("b-") + name + ".dlg");
            std::vector<std::string> open = starts;
            std::set<std::string> seen(open.begin(), open.end());
            const auto reach = [&](const std::string& label) {
                if (seen.insert(label).second) open.push_back(label);
            };
            while (!open.empty()) {
                const std::string label = open.back();
                open.pop_back();
                const std::string where = std::string("b-") + name + ", mission " + number + ", " + label;
                const auto own = file.nodes.find(label), shared = common.nodes.find(label);
                if (own == file.nodes.end() && shared == common.nodes.end()) {
                    const std::vector<std::string> next = engine_leads_to(label, level);
                    check(!next.empty() || ends.count(label) > 0, where + " is missing");
                    for (const std::string& to : next) reach(to);
                    continue;
                }
                const rr::Node& node = own != file.nodes.end() ? own->second : shared->second;
                bool list = false;  // the engine fills in the answers
                for (const std::string& command : node.commands) {
                    std::istringstream in(command);
                    std::vector<std::string> words;
                    for (std::string word; in >> word;) words.push_back(word);
                    if (words[0] == "GOTO") reach(words.at(1));
                    if (words[0] == "IF") reach(words.at(5));
                    if (words[0] == "IF" && words.size() == 8) reach(words[7]);
                    list = list || words[0] == "CHOOSESAVE" || words[0] == "SAVENAME";
                    for (const std::string& to : engine_leads_to(words[0], level)) reach(to);
                }
                for (const rr::Choice& choice : node.choices) {
                    if (!list || label == "choose_save_name") reach(choice.target);
                    const bool text = std::any_of(
                        choice.lines.begin(), choice.lines.end(),
                        [](const std::string& line) { return line.find_first_not_of(' ') != std::string::npos; });
                    check(text || list, where + " says something");
                }
            }
        }
    }

    // The same as the player walks it. Mission 16 has no camera file and no view on either side.
    rr::Menu menu(paks);
    for (int level = 1; level <= 16; ++level) {
        const std::string where = "briefing " + std::to_string(level) + ": ";
        menu.jump(1, level, 0, {});
        menu.click(116, 435);  // the representative
        int views = 0;
        bool briefed = false, back = false;
        for (int step = 0; step < 40 && !back; ++step) {
            const std::vector<rr::Choice>& choices = menu.talk().choices;
            const auto brief = std::find_if(choices.begin(), choices.end(), [](const rr::Choice& choice) {
                return choice.target == "R_run_briefing" || choice.target == "R_briefing_1";
            });
            const bool offered = choices.size() > 1 && brief != choices.end();
            back = briefed && offered;
            if (back) break;
            if (choices.size() > 1)
                for (auto at = choices.begin(); at <= (offered ? brief : choices.begin()); ++at) menu.key(re::kVkDown);
            briefed = briefed || offered;
            menu.key(re::kVkReturn);
            if (menu.preview() > 0) {
                // A sentence without a command keeps the view.
                check(menu.preview() == views || menu.preview() == views + 1,
                      where + "view " + std::to_string(menu.preview()) + " after " + std::to_string(views));
                views = menu.preview();
                check(!menu.picture().pixels.empty(), where + "a picture");
            }
        }
        check(back && menu.preview() == 0, where + "it leads back to the question");
        const std::string seq = "lev-b-" + std::to_string(level) + ".seq";
        int cameras = 0;
        if (paks.contains(seq)) {
            const std::vector<uint8_t> data = paks.read(seq);
            cameras = static_cast<int>(rr::parse_seq({data.begin(), data.end()}).size());
        }
        check(paks.contains(seq) == (level < 16) && views == std::max(cameras - 1, 0),
              where + std::to_string(views) + " views of " + std::to_string(cameras) + " cameras");
        check(menu.take_unbuilt().empty(), where + "nothing is unbuilt");
    }
}

// The briefing draws a scene nothing animates: the doors of the gates of A4 stand in it, the mission moves them.
RE_TEST_DATA(briefing_keeps_the_doors_of_the_gates) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> soft = rr::make_soft_renderer(nullptr);
    const auto standing = [&](bool gates_move) {
        const rr::Scene scene = rr::load_scene(paks, "a-04", *soft, gates_move);
        size_t points = 0;
        for (const auto& batch : scene.batches) points += batch.points.size();
        return points;
    };
    check(standing(false) > standing(true), "the doors are in the still scene");
}

// The pipes at the rim of the pit of B1 have a moving part: the briefing draws it as it rests, as the mission does at
// its first tick.
RE_TEST_DATA(briefing_draws_the_resting_moving_parts) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> soft = rr::make_soft_renderer(nullptr);
    const auto points = [](const rr::Scene& scene) {
        size_t sum = 0;
        for (const auto& batch : scene.batches) sum += batch.points.size();
        return sum;
    };
    rr::Scene mission = rr::load_scene(paks, "b-01", *soft, true);
    const size_t before = points(mission);
    rr::animate(mission, 0, 0);
    check(points(mission) > before, "the mission adds its moving parts in animate()");
    check(points(rr::load_scene(paks, "b-01", *soft, false)) == points(mission), "the briefing has them already");
}
