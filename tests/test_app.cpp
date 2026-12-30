#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/picture.h"
#include "options.h"
#include "platform/files.h"
#include "platform/mixer.h"
#include "platform/sound.h"
#include "re/test.h"
#include "support.h"

using re::test::check;
using rr::test::Click;
using rr::test::click_to_quit;
using rr::test::run_game;

RE_TEST(wav_chunks) {
    const auto file = [](const std::string& text) { return std::vector<uint8_t>(text.begin(), text.end()); };
    const std::string format("fmt \x10\0\0\0\x01\0\x01\0\x22\x56\0\0\x44\xac\0\0\x02\0\x10\0", 24);
    const std::vector<uint8_t> wav =
        file(std::string("RIFF\0\0\0\0WAVE", 12) + "LIST" + std::string("\x01\0\0\0x\0", 6) + format + "data" +
             std::string("\x02\0\0\0ab", 6));
    const rr::Sample sample = rr::parse_wav(wav);
    check(sample.format_size == 16 && sample.size == 2 && sample.data && *sample.data == 'a', "format and samples");
    check(rr::parse_wav(std::vector<uint8_t>(wav.begin(), wav.end() - 1)).data == nullptr, "cut short");
    check(rr::parse_wav(file("no wave")).data == nullptr, "no wave");
    // Two samples of silence.
    std::vector<uint8_t> silence = wav;
    std::fill(silence.end() - 2, silence.end(), uint8_t{0});  // by index gcc 16 warns about a subscript -1
    rr::Mixer mixer(44100);
    check(mixer.play(std::make_shared<const std::vector<uint8_t>>(silence)) != 0, "a wave is played");
    check(mixer.play(std::make_shared<const std::vector<uint8_t>>(file("no wave"))) == 0, "what is no wave is not");
}

// Nothing is played here: the voices are only fed what the parser accepts.
RE_TEST_DATA(weapon_sounds_parse) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    for (const char* name : {"wa-chain", "wa-rockt", "wa-heat", "wa-mine2", "wa-oiler", "magnetic", "wb-laser",
                             "wb-pulse", "wb-erasr", "buzzer"}) {
        const std::vector<uint8_t> data = paks.read(std::string("wav/") + name + ".wav");
        check(rr::parse_wav(data).size > 0, name);
    }
}

RE_TEST(app_options) {
    rr::Options options;
    check(rr::parse_options({L"-data", L"x", L"-renderer", L"gdi", L"-shot", L"a.png"}, options).empty(), "parses");
    check(options.data == L"x" && options.backend == rr::Backend::kGdi && options.background, "-shot runs hidden");
    check(!rr::parse_options({L"-renderer", L"x"}, options).empty(), "unknown renderer");
    check(!rr::parse_options({L"-data"}, options).empty(), "missing value");
    check(!rr::parse_options({L"-nope"}, options).empty(), "unknown switch");
    check(!options.skip_intro && rr::parse_options({L"-skipintro"}, options).empty() && options.skip_intro,
          "-skipintro");
}

RE_TEST(app_settings_of_the_sound) {
    const std::wstring ini = rr::test::temp_folder(L"ini-sound") + L"/roborumble.ini";
    rr::test::remove_file(ini);
    rr::SoundSettings read = rr::sound_setting(ini);
    check(read.music == 30 && read.effects == 95 && !read.reverse_stereo, "as the original without a file");
    const std::string text = "music_volume = 250\nsound_volume = 40\nreverse_stereo = 1\n";
    rr::test::write_file(ini, {text.begin(), text.end()});
    read = rr::sound_setting(ini);
    check(read.music == 100 && read.effects == 40 && read.reverse_stereo, "from the file, held between 0 and 100");
}

RE_TEST(app_settings_of_the_options_pages) {
    const std::wstring ini = rr::test::temp_folder(L"ini-options") + L"/roborumble.ini";
    const std::string text = "# mine\nzoom_speed = 300\n";
    rr::test::write_file(ini, {text.begin(), text.end()});
    rr::OptionValues values;
    values.camera.scroll = 70;  // as adjust.ini would say
    values = rr::option_values(ini, values);
    check(values.camera.scroll == 70 && values.camera.rotate == 50 && values.camera.zoom == 100 &&
              values.sound.effects == 95,
          "what the file does not name stays");
    values.camera.rotate = 12;
    values.sound.reverse_stereo = true;
    values.picture.filter = values.picture.shadows = true;
    values.picture.gamma = 40;
    rr::set_option_values(ini, values);
    const rr::OptionValues read = rr::option_values(ini, {});
    check(read.camera.rotate == 12 && read.camera.scroll == 70 && read.sound.reverse_stereo, "written and read back");
    check(read.picture == values.picture, "the page of the picture too");
    const std::vector<uint8_t> data = rr::test::read_file(ini);
    check(std::string(data.begin(), data.end()).rfind("# mine", 0) == 0, "other lines stay");
}

RE_TEST(app_setting_skip_intro) {
    const std::wstring ini = rr::test::temp_folder(L"ini") + L"/roborumble.ini";
    rr::test::remove_file(ini);
    const auto text = [&] {
        const std::vector<uint8_t> data = rr::test::read_file(ini);
        return std::string(data.begin(), data.end());
    };
    check(rr::skip_intro_setting(ini), "on by default");
    check(text().find("skip_intro = 1") != std::string::npos, "and written down");
    const std::string off = "skip_intro_more = 1\nother=7\n  skip_intro=0";
    rr::test::write_file(ini, {off.begin(), off.end()});
    check(!rr::skip_intro_setting(ini), "0 is off");
    check(text() == off, "a file that says it stays as it was");
    const std::string without = "other=7";
    rr::test::write_file(ini, {without.begin(), without.end()});
    check(rr::skip_intro_setting(ini) && text().rfind("other=7", 0) == 0, "other lines stay");
    check(rr::skip_intro_setting(ini), "and what was added is read back");
    rr::set_ini_number(ini, "last_side", 2);
    rr::set_ini_number(ini, "last_side", 1);
    check(rr::ini_number(ini, "last_side") == 1 && text() == "other=7\nskip_intro = 1\nlast_side = 1\n",
          "a number is replaced in place");
    check(!rr::ini_number(ini, "last"), "half a key is no key");
}

RE_TEST(app_reports_missing_data) {
    check(run_game({L"-background", L"-data", rr::test::temp_folder(L"no-data")}) == 3, "exit code 3");
}

RE_TEST_DATA(app_shot_same_in_both_renderers) {
    const std::wstring folder = rr::test::temp_folder(L"shot");
    std::vector<uint8_t> first;
    const std::vector<std::wstring> renderers = {rr::test::widen(rr::kCardName), L"gdi"};
    const std::wstring absent = rr::kCard == rr::Backend::kD3d9 ? L"opengl" : L"d3d9";
    check(run_game({L"-data", rr::test::widen(game_dir), L"-renderer", absent, L"-quit", L"1"}) == 1,
          "that of the other systems is refused");
    for (const std::wstring& renderer : renderers) {
        const std::wstring png = folder + L"/" + renderer + L".png";
        rr::test::remove_file(png);
        const int code =
            run_game({L"-data", rr::test::widen(game_dir), L"-skipintro", L"-renderer", renderer, L"-shot", png});
        check(code == 0, "-shot exits with 0, got " + std::to_string(code));
        const std::vector<uint8_t> data = rr::test::read_file(png);
        check(data.size() > 640 * 480, "a 640x480 picture");
        if (first.empty())
            first = data;
        else
            check(data == first, "both renderers give the same picture");
    }
}

// From the main menu: "Spiel verlassen", the question, "Ja.", goodbye.
const std::vector<Click> kQuit = {{300, 171}, {200, 250}, {300, 145}, {200, 250}};

// The clicks of a first start up to the main menu: a click each ends the logos and the intro (without films there is
// nothing to end), the eight sentences of the president, the Red Star leader, the button of Zuom IV, the greeting.
std::vector<Click> first_start(bool films) {
    std::vector<Click> clicks(films ? 10 : 8, {320, 440});
    for (const Click& at : {Click{530, 130}, {360, 435}, {200, 250}}) clicks.push_back(at);
    return clicks;
}

RE_TEST_DATA(app_clicks_to_quit) {
    const std::wstring film = rr::find_pak_folder(rr::test::widen(game_dir)) + L"/../PAK2/topware.avi";
    std::vector<Click> clicks = first_start(rr::file_exists(film));
    clicks.insert(clicks.end(), kQuit.begin(), kQuit.end());
    const int code = click_to_quit({L"-data", rr::test::widen(game_dir)}, clicks, 0);
    check(code == 0, "the game ends itself with 0, got " + std::to_string(code));
}

// The first start asks for a side and remembers it; every later one opens the doors on the main menu.
RE_TEST_DATA(app_normal_launch_lands_on_the_main_menu) {
    const std::wstring ini = rr::test::temp_folder(L"launch") + L"/roborumble.ini";
    rr::test::remove_file(ini);
    const std::vector<std::wstring> args = {L"-data", rr::test::widen(game_dir), L"-skipintro", L"-ini", ini};
    std::vector<Click> clicks = first_start(false);
    clicks.insert(clicks.end(), kQuit.begin(), kQuit.end());
    int code = click_to_quit(args, clicks, 0);
    check(code == 0, "the first start, got " + std::to_string(code));
    check(rr::ini_number(ini, "last_side") == 1, "Red Star is remembered");
    // The doors take a quarter of a second and take no clicks.
    code = click_to_quit(args, kQuit, 1500);
    check(code == 0, "the second start is in the main menu, got " + std::to_string(code));
}

// The sound of a film in the program itself, not in Films alone: what its own start hands to the device, which is
// silent in the background and takes the samples all the same. The log of a film is written when the next one starts.
RE_TEST_DATA(app_film_sound_reaches_the_device) {
    const std::wstring film = rr::find_pak_folder(rr::test::widen(game_dir)) + L"/../PAK2/topware.avi";
    if (!rr::file_exists(film)) return;  // GOG's version comes without films
    // A click after 3 s ends the logos, the first of which (12 s) is still running. The game ends itself after 600
    // frames, at least 9 s.
    check(click_to_quit({L"-data", rr::test::widen(game_dir), L"-quit", L"600"}, {{320, 440}}, 3000) == 0,
          "exit code 0");
    const std::vector<uint8_t> data = rr::test::read_file(rr::test::exe_folder() + L"/roborumble.log");
    const std::string log(data.begin(), data.end());
    const size_t at = log.find("film sound topware: ");
    check(at != std::string::npos, "the log says what became of the first film's sound");
    if (at == std::string::npos) return;
    float given = 0, played = 0;
    int peak = 0;
    check(std::sscanf(log.c_str() + at, "film sound topware: %f s given, %f s played, peak %d", &given, &played,
                      &peak) == 3,
          "in the known form");
    check(given > 1 && peak > 1000, "a film with something to hear");
    check(played > 1.5f && played <= given + 0.1f, "and was played: " + std::to_string(played) + " s");
}

RE_TEST_DATA(app_starts_and_quits) {
    check(run_game({L"-data", rr::test::widen(game_dir), L"-quit", L"30"}) == 0, "30 frames, exit code 0");
}

// roborumble.ini chooses the renderer, -renderer goes before it.
RE_TEST_DATA(app_renderer_from_the_settings) {
    const std::wstring ini = rr::test::temp_folder(L"renderer") + L"/roborumble.ini";
    const std::string text = "renderer = gdi\nskip_intro = 1\n";
    const auto used = [&](const std::vector<std::wstring>& more) {
        rr::test::write_file(ini, {text.begin(), text.end()});
        std::vector<std::wstring> args = {L"-data", rr::test::widen(game_dir), L"-ini", ini, L"-quit", L"2"};
        args.insert(args.end(), more.begin(), more.end());
        check(run_game(args) == 0, "exit code 0");
        const std::vector<uint8_t> log = rr::test::read_file(rr::test::exe_folder() + L"/roborumble.log");
        const std::string lines(log.begin(), log.end());
        const size_t at = lines.rfind("renderer ");
        return at == std::string::npos ? std::string() : lines.substr(at, lines.find(',', at) - at);
    };
    check(used({}) == "renderer gdi", "the settings file");
    const std::string card = rr::kCardName;
    check(used({L"-renderer", rr::test::widen(card)}) == "renderer " + card, "the switch before it");
}

#ifdef _WIN32
// The menu behind F10 with real key messages: from the first screen into Red Star 1, out of that mission into Red
// Star 2. Saved games stay as they are.
RE_TEST_DATA(app_internal_menu_teleports) {
    const std::wstring ini = rr::test::temp_folder(L"teleport") + L"/roborumble.ini";
    const std::string settings = "cheats = 1\nskip_intro = 1\nrenderer = gdi\n";
    rr::test::write_file(ini, {settings.begin(), settings.end()});
    const auto saves = [] {
        std::vector<std::vector<uint8_t>> out;
        for (int slot = 1; slot <= 9; ++slot)
            out.push_back(rr::test::read_file(rr::test::exe_folder() + L"/rr-save" + std::to_wstring(slot) + L".txt"));
        return out;
    };
    const auto before = saves();
    rr::test::remove_file(rr::test::exe_folder() + L"/roborumble.log");
    const std::wstring screenshot = rr::test::exe_folder() + L"/ref00000.tga";
    rr::test::remove_file(screenshot);
    _putenv_s("ROBORUMBLE_MENU_TEST", "1");
    const std::string menu = "internal menu: ", go = menu + "Teleporter go";
    const int code = rr::test::press_to_quit({L"-data", rr::test::widen(game_dir), L"-ini", ini},
                                             {{VK_F10, menu + "Game last_side ask"},
                                              {VK_PRIOR, menu + "Teleporter level Red Star 1"},
                                              {VK_DOWN, menu + "Teleporter kit as carried"},
                                              {VK_DOWN, go},
                                              {VK_RETURN, "teleport: a-01"},
                                              // In the mission from here on.
                                              {VK_F10, go, 2},
                                              {VK_ESCAPE, menu + "closed", 2},
                                              {VK_F10, go, 3},
                                              {VK_UP, ""},
                                              {VK_UP, menu + "Teleporter level Red Star 1", 2},
                                              {VK_RIGHT, menu + "Teleporter level Red Star 2"},
                                              {VK_DOWN, ""},
                                              {VK_DOWN, go, 4},
                                              {VK_RETURN, "teleport: a-02"},
                                              // The key D of a mission: its picture into ref00000.tga.
                                              {'D', "screenshot: ref00000.tga"}});
    _putenv_s("ROBORUMBLE_MENU_TEST", "");
    check(code == 0, "exit code " + std::to_string(code));
    check(saves() == before, "no saved game was touched");
    const rr::Image shot = rr::decode_tga(rr::test::read_file(screenshot));
    check(shot.width == 640 && shot.height == 480, "the picture of the screen is in it");
    rr::test::remove_file(screenshot);
}
#endif
