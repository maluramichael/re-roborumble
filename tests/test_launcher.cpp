// The launcher: a control for every switch and setting of the engine, roborumble.ini as the engine reads it, the game
// folder, and the game started with what was chosen.
#include <chrono>
#include <fstream>
#include <iterator>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "options.h"
#include "re/launcher/canvas.h"
#include "re/launcher/standard.h"
#include "re/launcher/system.h"
#include "re/perf.h"
#include "re/settings_keys.h"
#include "re/test.h"
#include "roborumble_launcher.h"
#include "support.h"

using re::test::check;
using namespace re::launcher;
namespace settings = re::settings;
namespace ui = re::launcher::ui;

namespace {

std::string content(const std::string& path) {
    std::string text;
    read_file(path, &text);
    return text;
}

// What the first group of `pattern` matches in a source file of the engine.
std::set<std::string> in_source(const char* file, const char* pattern) {
    const std::string text = content(std::string(RR_SOURCE "/") + file);
    const std::regex expression(pattern);
    std::set<std::string> out;
    for (std::sregex_iterator at(text.begin(), text.end(), expression), end; at != end; ++at) out.insert((*at)[1]);
    return out;
}

// The launcher without a window, in a folder of its own with a game folder that holds what is looked for.
struct Rig {
    ui::BoxView view{rr::launcher::theme()};
    rr::launcher::Launcher launcher{view};
    std::string dir, game, ini;

    explicit Rig(const std::string& settings = {}) {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        dir = join_path(join_path(executable_dir(), "launcher-model"), std::to_string(stamp));
        game = join_path(dir, "game");
        check(write_file(join_path(game, "PAK/BKG.PAK"), "x"), "a game folder");
        ini = join_path(dir, "roborumble.ini");
        if (!settings.empty()) check(write_file(ini, settings), "write the ini");
        view.attach(launcher);
        launcher.start(dir, {"-background", "-ini", ini, "-data", game});
    }
    std::string value(const char* id) const { return launcher.model.value(id); }
};

}  // namespace

RE_TEST(launcher_every_switch_and_setting_has_a_control) {
    std::set<std::string> switches = in_source("app/options.cpp", "\"(-[a-z-]+)\"");
    check(switches.size() >= 7, "the switches of the engine were read");
    // -background: the launcher hands it on by itself, a control would start a game nobody can see.
    check(switches.erase("-background") == 1, "-background is a switch");
    std::set<std::string> keys = in_source("app/options.cpp", "get(?:_int)?\\(\"\", \"([a-z_]+)\"");
    const std::set<std::string> of_main = in_source("app/main.cpp", "get(?:_int)?\\(\"\", \"([a-z_]+)\"");
    keys.insert(of_main.begin(), of_main.end());
    // And what the menu behind F10 reads and writes.
    const std::set<std::string> of_menu = in_source("engine/game/internal_menu.cpp", "\"\", \"([a-z_]+)\"");
    keys.insert(of_menu.begin(), of_menu.end());
    check(keys == std::set<std::string>{"gamma",          "key_attack_move", "key_down",     "key_left",
                                        "key_right",      "key_screenshot",  "key_up",       "last_side",
                                        "mipmaps",        "modern_controls", "resolution",   "reverse_stereo",
                                        "robot_shadows",  "rotate_speed",    "scroll_speed", "sound_volume",
                                        "texture_filter", "wide_view",       "window_mode",  "zoom_speed"},
          "the settings of the engine were read");
    // The shared ones are read under the names of re/settings_keys.h, and app/performance.cpp two more of anvil.
    keys.insert({settings::kWindowKey, settings::kWidthKey, settings::kHeightKey, settings::kBordersKey,
                 settings::kRendererKey, settings::kVolumeKeys[1], settings::kVolumeKeys[2], settings::kSkipIntroKey,
                 settings::kCheatsKey, settings::kMenuKeyKey, re::perf::kLevelKey, re::perf::kCornerKey});

    // Developer switches, without a control: the launcher passes them on with -set.
    // -mode and -res: the game reads the window from roborumble.ini, the launcher writes it there.
    for (const char* developer :
         {"-shot", "-quit", "-showcase-record", "-showcase-speed", "-showcase-nomusic", "-ini", "-mode", "-res"})
        check(switches.erase(developer) == 1, std::string(developer) + " is a switch");

    Rig rig;
    const std::vector<std::string> missing = rig.launcher.model.uncovered_switches({switches.begin(), switches.end()});
    check(missing.empty(), "no control for " + (missing.empty() ? std::string() : missing.front()));
    check(!rig.launcher.model.find("-background"), "no control runs the game unseen");
    std::set<std::string> held;
    for (const Control& control : rig.launcher.model.controls()) {
        check(!control.has_arg || control.arg.name.empty() || switches.count(control.arg.name) ||
                  control.arg.name == "-renderer",
              "the game does not know " + control.arg.name);
        for (const std::string& flag : control.arg.on)
            check(switches.count(flag) == 1, "the game does not know " + flag);
        for (const IniRef& ref : control.ini)
            if (ref.ini == "game") held.insert(ref.key);
        // What an older version wrote is read by the engine too, as long as the launcher has not moved it.
        for (const FormerName& old : control.former)
            check(keys.erase(old.key) == 1, "the engine does not read the older name " + old.key);
    }
    check(held == keys, "one control per setting of roborumble.ini");
}

RE_TEST(launcher_has_the_standard_pages) {
    Rig rig;
    const std::vector<std::string> problems = standard_problems(rig.launcher.model);
    check(problems.empty(), problems.empty() ? std::string() : problems.front());
    const std::vector<std::string> spelled = setting_problems(rig.launcher.model);
    check(spelled.empty(), spelled.empty() ? std::string() : spelled.front());
}

RE_TEST(launcher_keeps_ini_files_of_players) {
    // As the engine writes it, with a line of another program and a value the engine does not know.
    const std::string before = "other=7\r\nskip_intro=0\r\n  last_side = 2\r\nrenderer = gdi\r\n";
    Rig rig(before);
    check(rig.value("skip_intro") == "0" && rig.value("last_side") == "2" && rig.value("renderer") == "gdi",
          "read: " + rig.value("skip_intro") + " " + rig.value("last_side") + " " + rig.value("renderer"));
    check(rig.launcher.save() && content(rig.ini) == before, "nothing changed, nothing written");
    rig.launcher.set("renderer", rr::kCardName);
    rig.launcher.set("last_side", "1");
    check(rig.launcher.save(), "save");
    check(content(rig.ini) ==
              std::string("other=7\r\nskip_intro=0\r\n  last_side = 1\r\nrenderer = ") + rr::kCardName + "\r\n",
          "only the changed lines: " + content(rig.ini));
    const std::string ini = rig.ini;
    check(rr::renderer_setting(ini) == rr::kCard && rr::load_ini(ini).get_int("", "last_side", 0) == 1,
          "and the engine reads it");
    Rig odd(
        "last_side = 9\nrenderer = glide\nskip_intro = 2\nmusic_volume = 200\nsfx_volume = -5\nreverse_stereo = 3\n");
    check(odd.value("music_volume") == "100" && odd.value("sfx_volume") == "0" && odd.value("reverse_stereo") == "1",
          "the volumes between 0 and 100");
    const Rig keys("key_up = i\nkey_left = Space\n");
    check(keys.value("key_up") == "I" && keys.value("key_left") == "A",
          "a key as the engine takes it: " + keys.value("key_up") + " " + keys.value("key_left"));
    check(odd.value("last_side") == "0" && odd.value("renderer") == "auto" && odd.value("skip_intro") == "1",
          "shown as the engine takes it");
    const Rig words("skip_intro = yes\nmipmaps = \nmusic_volume = loud\n");
    const Rig none("");
    for (const char* key : {"skip_intro", "mipmaps", "music_volume"})
        check(words.value(key) == none.value(key), std::string("no number is the default: ") + key);
    Rig display("performance_display = huge\nperformance_corner = bottom_left\n");
    check(display.value("performance_display") == "off" && display.value("performance_corner") == "bottom_left",
          "the performance display as the engine takes it");
    display.launcher.set("performance_display", "detailed");
    check(display.launcher.save() && rr::load_ini(display.ini).get("", "performance_display") == "detailed",
          "and the engine reads what the launcher wrote");
}

// A file as an older version wrote it: what the player chose must stay, for the launcher and for the engine.
RE_TEST(launcher_reads_the_settings_of_an_older_version) {
    const Rig rig(
        "window_mode = borderless\r\nresolution = 1600x900\r\nmusic_volume = 40\r\nsound_volume = 70\r\n"
        "menu_key = 5\r\nborders = black\r\nrenderer = gdi\r\nskip_intro = 0\r\ncheats = 1\r\n");
    check(rig.value("window") == "borderless" && rig.value("window_size") == "1600x900" &&
              rig.value("music_volume") == "40" && rig.value("sfx_volume") == "70" && rig.value("menu_key") == "F5" &&
              rig.value("borders") == "black" && rig.value("renderer") == "gdi" && rig.value("skip_intro") == "0" &&
              rig.value("cheats") == "1",
          "the launcher shows what was chosen");
    const rr::Display display = rr::display_setting(rig.ini);
    check(display.borderless && display.size == std::array<int, 2>{1600, 900} && !display.blur, "the window");
    const rr::SoundSettings sound = rr::sound_setting(rig.ini);
    check(sound.music == 40 && sound.effects == 70, "the volumes");
    check(rr::renderer_setting(rig.ini) == rr::Backend::kGdi && !rr::skip_intro_setting(rig.ini), "renderer and films");
    check(rr::menu_setting(rig.ini, "menu_key") == "F5" && rr::cheats_setting(rig.ini), "the menu key and cheats");

    Rig saved(content(rig.ini));
    check(saved.launcher.save(), "save");
    const std::string now = content(saved.ini);
    for (const char* line :
         {"window = borderless", "width = 1600", "height = 900", "music_volume = 40", "sfx_volume = 70",
          "menu_key = F5", "borders = black", "renderer = gdi", "skip_intro = 0", "cheats = 1"})
        check(now.find(std::string(line) + "\r\n") != std::string::npos, std::string(line) + " is missing: " + now);
    for (const char* old : {"window_mode", "resolution", "sound_volume"})
        check(now.find(old) == std::string::npos, std::string(old) + " stays: " + now);
    const rr::Display moved = rr::display_setting(saved.ini);
    check(moved.borderless && moved.size == display.size && !moved.blur && rr::sound_setting(saved.ini).effects == 70 &&
              rr::menu_setting(saved.ini, "menu_key") == "F5",
          "and the engine reads the same");
}

// A check box writes 1 and 0, older files may say it in other words.
RE_TEST(launcher_switches_in_any_word) {
    for (const auto& [word, on] : {std::pair{"0", false},
                                   {"no", false},
                                   {"Off", false},
                                   {"false", false},
                                   {"1", true},
                                   {"yes", true},
                                   {"on", true},
                                   {"TRUE", true}}) {
        const Rig rig(std::string("skip_intro = ") + word + "\ncheats = " + word + "\n");
        check(rig.value("skip_intro") == (on ? "1" : "0") && rig.value("cheats") == (on ? "1" : "0"),
              std::string("the launcher: ") + word);
        check(rr::skip_intro_setting(rig.ini) == on && rr::cheats_setting(rig.ini) == on &&
                  rr::menu_setting(rig.ini, "skip_intro") == (on ? "1" : "0"),
              std::string("the engine and the menu: ") + word);
    }
}

RE_TEST(launcher_checks_the_game_folder) {
    Rig rig;
    check(rig.launcher.folder_state().ok, "a folder with PAK/BKG.PAK");
    const Control& skip = *rig.launcher.model.find("skip_intro");
    check(!rig.launcher.model.disabled_reason(skip).empty(), "no films, nothing to skip");
    check(write_file(join_path(rig.game, "PAK2/topware.avi"), "x"), "a film");
    check(rig.launcher.model.disabled_reason(skip).empty(), "films");
    const std::string empty = join_path(rig.dir, "empty");
    check(make_dirs(empty), "an empty folder");
    rig.launcher.set("game_dir", empty);
    check(!rig.launcher.folder_state().ok, "an empty folder is no game");
    // What is passed: the folder, the renderer unless automatic, the films skipped unless unticked.
    rig.launcher.set("game_dir", rig.game);
    const std::string plain = rig.launcher.command_preview();
    check(plain.find("-data") != std::string::npos && plain.find("-skipintro") != std::string::npos &&
              plain.find("-ini") != std::string::npos && plain.find("-renderer") == std::string::npos,
          "automatic passes no renderer: " + plain);
    rig.launcher.set("skip_intro", "0");
    rig.launcher.set("renderer", "gdi");
    const std::string chosen = rig.launcher.command_preview();
    check(chosen.find("-skipintro") == std::string::npos && chosen.find("-renderer gdi") != std::string::npos,
          "the choices are passed: " + chosen);
}

RE_TEST(launcher_opens_the_log_and_the_saved_games) {
    Rig rig;
    Progress progress;
    const Control& log = *rig.launcher.model.find("log");
    const Control& saves = *rig.launcher.model.find("saves");
    check(!rig.launcher.model.disabled_reason(log).empty() && !rig.launcher.model.disabled_reason(saves).empty(),
          "nothing to open yet");
    check(write_file(join_path(rig.dir, "roborumble.log"), "x") && write_file(join_path(rig.dir, "rr-save3.txt"), "x"),
          "a log and a saved game");
    rig.launcher.press("log", progress);
    check(rig.launcher.opened == join_path(rig.dir, "roborumble.log"), "the log: " + rig.launcher.opened);
    rig.launcher.press("saves", progress);
    check(rig.launcher.opened == rig.dir, "the folder of the saved games: " + rig.launcher.opened);
}

RE_TEST(launcher_box_is_readable_for_both_sides) {
    Rig rig;
    for (const char* side : {"1", "2"}) {
        rig.launcher.set("last_side", side);
        const std::vector<std::string> problems = ui::theme_problems(rig.view.theme());
        check(problems.empty(), problems.empty() ? std::string() : problems.front());
        check(!rig.view.theme().title.argb.empty() && !rig.view.theme().lettering.argb.empty() &&
                  !rig.view.theme().icon.argb.empty(),
              "the drawings");
    }
}

// The finished program beside the test, without game data: it draws its window, and Play is refused.
RE_TEST(launcher_program_starts_without_a_game) {
    const std::string folder = rr::test::temp_folder("launcher-window");
    const std::string png = folder + "/window.png", empty = folder + "/empty";
    rr::test::remove_file(png);
    rr::test::make_folder(empty);
    check(rr::test::run_program("re-roborumble-launcher", {"-background", "-shot", png}) == 0, "opens and closes");
    check(rr::test::read_file(png).size() > 10000, "a picture of the window");
    // 3: the exit code of anvil's launcher for no usable game data.
    check(rr::test::run_program("re-roborumble-launcher", {"-background", "-data", empty, "-play"}) == 3,
          "Play without game data is refused");
}

// Launcher, roborumble.ini and game together, unattended: a picture of the game drawn by the chosen renderer.
RE_TEST_DATA(launcher_plays_the_game_with_the_settings) {
    const std::string folder = rr::test::temp_folder("launcher-play");
    const std::string ini = folder + "/roborumble.ini", png = folder + "/shot.png";
    rr::test::remove_file(ini);
    rr::test::remove_file(png);
    const int code = rr::test::run_program(
        "re-roborumble-launcher",
        {"-background", "-ini", ini, "-data", rr::test::path_of_argument(game_dir), "-set", "renderer=gdi", "-set",
         "window=windowed", "-set", "window_size=1280x720", "-set", "-shot=" + png, "-play"});
    check(code == 0, "the launcher and the game end with 0, got " + std::to_string(code));
    const std::vector<uint8_t> shot = rr::test::read_file(png);
    re::launcher::Picture picture;
    check(re::launcher::ui::decode_png(shot.data(), shot.size(), &picture) && picture.width == 1280 &&
              picture.height == 720,
          "the picture of the game, in the chosen size");
    const rr::Display display = rr::display_setting(ini);
    check(rr::renderer_setting(ini) == rr::Backend::kGdi && !display.borderless &&
              display.size == std::array<int, 2>{1280, 720},
          "the choices are in the settings file");
}
