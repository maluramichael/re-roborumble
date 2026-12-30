// What players reported in one of our games counts in all of them: one or more cases per kind, the kind starts the
// name. The kinds are listed in the handbook of the rebuilds.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "assets/pak.h"
#include "game/layout.h"
#include "game/save.h"
#include "options.h"
#include "pacing.h"
#include "platform/window.h"
#include "player.h"
#include "re/file.h"
#include "re/launcher/system.h"
#include "re/log.h"
#include "re/test.h"
#include "re/user_dir.h"
#include "re/vk.h"
#include "roborumble_launcher.h"
#include "support.h"

using re::test::check;
using rr::test::paks_of;
using rr::test::pick;
using rr::test::skip;

namespace fs = std::filesystem;

namespace {

#ifdef _WIN32
constexpr const char* kExe = "roborumble.exe";
#else
constexpr const char* kExe = "roborumble";
#endif
constexpr int kNoData = 3;

fs::path path_of(const std::string& utf8) {
    return fs::u8path(utf8);
}

// A fresh folder below the test program, where run_program() can start a copy of the game.
std::string fresh(const std::string& name) {
    const std::string folder = rr::test::exe_folder() + "/reports/" + name;
    fs::remove_all(path_of(folder));
    fs::create_directories(path_of(folder));
    return folder;
}

void file_in(const std::string& path, const std::string& text) {
    fs::create_directories(path_of(path).parent_path());
    rr::test::write_file(path, {text.begin(), text.end()});
}

std::string content(const std::string& path) {
    std::ifstream file(path_of(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// An archive that holds nothing: enough to be found, not enough to play.
void empty_archive(const std::string& pak_folder) {
    file_in(pak_folder + "/BKG.PAK", std::string("VFSD\0\0\0\0DSFV", 12));
}

// The game program in a folder of its own, started there without the launcher; its exit code.
int run_copy(const std::string& folder, std::vector<std::string> args) {
    // A new file each time: macOS kills a program that was written over after it had run ("Code Signature Invalid").
    fs::remove(path_of(folder + "/" + kExe));
    fs::copy_file(path_of(rr::test::exe_folder() + "/" + kExe), path_of(folder + "/" + kExe));
    args.insert(args.begin(), "-background");
    const std::string below = folder.substr(rr::test::exe_folder().size() + 1);
    return rr::test::run_program(below + "/roborumble", args);
}

std::string log_in(const std::string& folder) {
    std::string log = content(folder + "/roborumble.log");
    log.erase(std::remove(log.begin(), log.end(), '\r'), log.end());
    return log;
}

// The data of the game in a folder of its own, without music and films.
void copy_data(const std::string& game_dir, const std::string& to) {
    fs::create_directories(path_of(to + "/PAK"));
    const std::string from = rr::find_pak_folder(rr::test::path_of_argument(game_dir));
    for (const fs::directory_entry& entry : fs::directory_iterator(path_of(from)))
        fs::copy_file(entry.path(), path_of(to + "/PAK") / entry.path().filename());
}

// Every file of these folders of the repository, with its text.
std::vector<std::pair<std::string, std::string>> sources(const std::vector<const char*>& folders) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const char* folder : folders)
        for (const fs::directory_entry& entry : fs::recursive_directory_iterator(path_of(RR_SOURCE "/") / folder))
            if (entry.is_regular_file()) {
                const std::string path = entry.path().u8string();
                out.emplace_back(path, content(path));
            }
    return out;
}

// The files that hold one of these words, with the word.
std::string containing(const std::vector<std::pair<std::string, std::string>>& files,
                       const std::vector<const char*>& words) {
    std::string out;
    for (const auto& [path, text] : files)
        for (const char* word : words)
            if (text.find(word) != std::string::npos) out += path + " has " + word + "; ";
    return out;
}

// The longest run of hex bytes separated by commas, as a table copied from a program would be written.
size_t longest_byte_table(const std::string& text) {
    size_t best = 0, run = 0;
    for (size_t at = 0; at + 4 <= text.size(); ++at) {
        const auto hex = [&](size_t i) { return std::isxdigit(static_cast<unsigned char>(text[i])) != 0; };
        if (text[at] != '0' || (text[at + 1] | 32) != 'x' || !hex(at + 2) || !hex(at + 3) ||
            (at + 4 < text.size() && hex(at + 4)))
            continue;
        ++run;
        best = std::max(best, run);
        size_t next = at + 4;
        while (next < text.size() && std::isspace(static_cast<unsigned char>(text[next]))) ++next;
        if (next >= text.size() || text[next] != ',') {
            run = 0;
            at += 3;
            continue;
        }
        for (++next; next < text.size() && std::isspace(static_cast<unsigned char>(text[next])); ++next) {
        }
        if (next >= text.size() || text[next] != '0') run = 0;
        at = next - 1;
    }
    return best;
}

}  // namespace

RE_TEST(report_portable_data_given_by_hand_or_found_around_the_program) {
    const std::string program = fresh("portable-program"), game = fresh("portable-game");
    empty_archive(game + "/PAK");
    check(run_copy(program, {"-data", game, "-quit", "1"}) != kNoData, "-data finds the game");
    check(log_in(program).find("layout PAK\n") != std::string::npos, "and the log, beside the program, says where");

    for (const char* layout : {"PAK", "DATA/PAK", "DATA/DATA/PAK"}) {
        std::string name = std::string("portable-inside-") + layout;
        std::replace(name.begin(), name.end(), '/', '-');
        const std::string inside = fresh(name);
        empty_archive(inside + "/" + layout);
        check(run_copy(inside, {"-quit", "1"}) != kNoData, std::string(layout) + ": found without -data");
        check(log_in(inside).find(std::string("layout ") + layout + "\n") != std::string::npos,
              std::string(layout) + ": the log names the layout");
    }
}

RE_TEST(report_portable_settings_log_and_saves_lie_beside_the_program) {
    rr::Options options;
    check(rr::settings_file(options, false, "P") == "P/roborumble.ini", "the ini beside the program");
    check(rr::settings_file(options, true, "P").empty(), "none unattended");
    options.ini = "mine.ini";
    check(rr::settings_file(options, false, "P") == "mine.ini", "-ini goes before it");
    check(content(RR_SOURCE "/app/main.cpp").find("rr::Game game(paks, *renderer, own_folder()") != std::string::npos,
          "the saves of the game go there too");
}

RE_TEST(report_portable_no_registry_and_no_admin_rights) {
    const auto files = sources({"engine", "app", "launcher"});
    check(files.size() > 50, "the sources were read");
    const std::string found = containing(files, {"RegCreateKey", "RegSetValue", "HKEY_", "requireAdministrator"});
    check(found.empty(), "no registry, no admin rights: " + found);
}

namespace {

// Sets variables of the environment and puts the old values back at the end.
class Environment {
public:
    Environment() = default;
    Environment(const Environment&) = delete;
    Environment& operator=(const Environment&) = delete;
    ~Environment() {
        for (auto old = old_.rbegin(); old != old_.rend(); ++old) re::launcher::set_env(old->first, old->second);
    }
    void set(const std::string& name, const std::string& value) {
        old_.emplace_back(name, re::launcher::env_value(name));
        re::launcher::set_env(name, value);
    }
    // The user folder of the person lies below `home` then, on every system.
    void home(const std::string& folder) {
        for (const char* name : {"APPDATA", "HOME", "XDG_CONFIG_HOME"}) set(name, folder);
    }

private:
    std::vector<std::pair<std::string, std::string>> old_;
};

// Writes down what the launcher offers.
struct RecordingView : re::launcher::ui::BoxView {
    RecordingView() : BoxView(rr::launcher::theme()) {}
    std::vector<std::string> messages, actions;

    void offer(re::launcher::Severity severity, const std::string& text, const std::string& action,
               const std::function<void()>& act) override {
        messages.push_back(text);
        actions.push_back(action);
        BoxView::offer(severity, text, action, act);
    }
};

// The launcher of the game, whose game runs unseen.
struct UnseenGame : rr::launcher::Launcher {
    using rr::launcher::Launcher::Launcher;

protected:
    std::vector<std::string> arguments() override {
        std::vector<std::string> out = rr::launcher::Launcher::arguments();
        out.push_back("-background");
        return out;
    }
};

}  // namespace

// Installed under Program Files, on a read-only medium: the program folder cannot be written.
RE_TEST(report_folder_names_no_write_rights) {
    const std::string program = fresh("readonly-program"), home = fresh("readonly-home");
    Environment env;
    env.home(home);
    const std::string user = re::user_dir(rr::kAppId);
    check(user.rfind(home, 0) == 0, "the user folder is the temporary one: " + user);
    check(rr::data_folder(program, true) == program, "a writable program folder keeps everything");
    const std::string folder = rr::data_folder(program, false);
    check(folder == user && re::dir_exists(folder), "else the user folder, which is made: " + folder);

    const std::string ini = rr::settings_file({}, false, folder);
    check(rr::skip_intro_setting(ini) && fs::exists(path_of(ini)), "the ini is written there");
    rr::SaveGame save;
    check(rr::write_save(folder, 1, save), "a saved game is written there");
    re::log_open(folder + "/roborumble.log");
    re::log_line("x");
    re::log_open("");  // lets go of the file: a run that repeats the case removes the folder
    check(!content(folder + "/roborumble.log").empty(), "the log is written there");
    check(fs::directory_iterator(path_of(program)) == fs::directory_iterator(), "nothing beside the program");

    const std::string main = content(RR_SOURCE "/app/main.cpp");
    check(main.find("rr::data_folder(program, re::dir_writable(program))") != std::string::npos,
          "the program asks for that folder");
    check(main.find("rr::settings_file(options, rr::background_mode(), own_folder())") != std::string::npos &&
              main.find("own_folder() + \"/roborumble.log\"") != std::string::npos &&
              main.find("rr::save_screenshot(own_folder(), readback)") != std::string::npos,
          "and writes there");
}

// Play, and the game is gone at once: the launcher says where the log is.
RE_TEST(report_start_failure) {
    const std::string program = fresh("start-program"), game = fresh("start-game");
    Environment env;
    env.home(fresh("start-home"));
    fs::copy_file(path_of(rr::test::exe_folder() + "/" + kExe), path_of(program + "/" + kExe));
    empty_archive(game + "/PAK");
    env.set("ROBORUMBLE_BACKGROUND", "");  // else the launcher does not watch the game
    RecordingView view;
    UnseenGame launcher(view);
    view.attach(launcher);
    launcher.start(program, {"-data", game});
    launcher.texts.language = "en";
    view.set_motion(false);
    launcher.start_watch_ms = 30000;
    check(launcher.play(), "the game starts");
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (view.messages.empty() && std::chrono::steady_clock::now() < limit) {
        view.tick(0.01);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(launcher.engine_exit_code() != 0, "an exit code other than 0");
    const std::string want =
        "The game ended right after the start. The log says why: " + re::join_path(program, "roborumble.log");
    check(view.messages == std::vector<std::string>{want},
          "the sentence with the path: " + (view.messages.empty() ? std::string() : view.messages.front()));
    check(view.actions == std::vector<std::string>{"Open the log"}, "and the button");
    check(!content(program + "/roborumble.log").empty(), "the log is there");
}

RE_TEST(report_other_edition_the_three_layouts_are_found) {
    const std::string game = fresh("layouts");
    check(rr::find_pak_folder(game).empty(), "nothing there");
    for (const char* layout : {"DATA/DATA/PAK", "DATA/PAK", "PAK"}) {
        empty_archive(game + "/" + layout);
        check(rr::find_pak_folder(game) == game + "/" + layout, std::string(layout) + " is found");
    }
}

RE_TEST(report_other_edition_a_folder_without_data_says_where_and_what) {
    const std::string program = fresh("nodata-program"), game = fresh("nodata-game");
    check(run_copy(program, {"-data", game}) == kNoData, "exit code 3");
    const std::string log = log_in(program);
    const size_t at = log.find("error: ");
    check(at != std::string::npos, "one error");
    if (at == std::string::npos) return;
    const std::string error = log.substr(at);
    check(log.find("error: ", at + 1) == std::string::npos, "only one");
    check(error.find("nodata-game") != std::string::npos, "it names the folder: " + error);
    check(error.find("BKG.PAK") != std::string::npos && error.find("-data") != std::string::npos,
          "and what to do: " + error);
}

// Music, films and PAK2 are not in every edition.
RE_TEST_DATA(report_other_edition_without_music_and_films_the_game_starts) {
    const std::string program = fresh("bare-program"), game = fresh("bare-game");
    copy_data(game_dir, game);
    // A campaign that has a side: the logos, then the main menu with its music.
    file_in(program + "/roborumble.ini", "skip_intro = 0\nlast_side = 1\n");
    check(run_copy(program, {"-data", game, "-ini", program + "/roborumble.ini", "-quit", "60"}) == 0,
          "60 frames, exit code 0");
    const std::string log = log_in(program);
    for (const char* missing : {"film topware: not in the game folder", "no music: MUSIC/Track02.ogg"})
        check(log.find(missing) != std::string::npos, std::string("the log says: ") + missing);
}

// The game folder and the program folder with an umlaut, Cyrillic letters and a space.
RE_TEST(report_folder_names_ini_and_log_outside_ascii) {
    const std::string program = fresh("names/Prog \xc3\xbc \xd0\x98\xd0\xb3\xd1\x80\xd1\x8b"),
                      game = fresh("names/Spiel \xc3\xbc \xd0\x98\xd0\xb3\xd1\x80\xd1\x8b");
    empty_archive(game + "/PAK");
    check(run_copy(program, {"-data", game, "-ini", program + "/roborumble.ini", "-quit", "1"}) != kNoData,
          "the game data is found");
    check(content(program + "/roborumble.ini").find("skip_intro") != std::string::npos, "the ini is written");
    const std::string log = log_in(program);
    check(log.find("layout PAK\n") != std::string::npos && log.find("\nerror: ") != std::string::npos,
          "the log is written: " + log);
}

RE_TEST_DATA(report_folder_names_the_game_starts_and_saves_outside_ascii) {
    const std::string program = fresh("names/Spielen \xc3\xbc \xd0\x98\xd0\xb3\xd1\x80\xd1\x8b"),
                      game = fresh("names/Daten \xc3\xbc \xd0\x98\xd0\xb3\xd1\x80\xd1\x8b");
    copy_data(game_dir, game);
    check(run_copy(program, {"-data", game, "-ini", program + "/roborumble.ini", "-quit", "30"}) == 0, "it starts");
    check(log_in(program).find("renderer ") != std::string::npos, "with a log");
    // The menu of the program saves into the folder of the program.
    const rr::PakSet paks = paks_of(game_dir);
    rr::Menu menu(paks, program);
    menu.jump(0, 1, 1000, {});
    menu.won(rr::Report{});
    skip(menu);
    check(pick(menu, "save") && pick(menu, "save_slot_1"), "into the first slot");
    menu.type('s');
    menu.key(re::kVkReturn);
    check(rr::read_save(program, 1).has_value(), "the save is there");
}

// The first lines tell a helper what he is looking at: version, system, game folder, last step before an error.
RE_TEST(report_failed_start_log_has_version_system_folder_and_last_step) {
    const std::string program = fresh("failure-program"), game = fresh("failure-game");
    check(run_copy(program, {"-data", game}) == kNoData, "no data: exit code 3");
    std::string log = log_in(program);
    check(log.rfind("re-roborumble ", 0) == 0 &&
              (std::isdigit(static_cast<unsigned char>(log[14])) || log.rfind("dev", 14) == 14),
          "the version first: " + log);
    const bool system = log.find("Windows ") != std::string::npos || log.find("Darwin ") != std::string::npos ||
                        log.find("Linux ") != std::string::npos;
    check(system, "the system: " + log);
    check(log.find("game folder ") != std::string::npos && log.find("layout none\n") != std::string::npos,
          "the folder and what was found in it: " + log);

    // With a data folder that cannot be played the step before the error is named.
    empty_archive(game + "/PAK");
    check(run_copy(program, {"-data", game}) == 1, "exit code 1");
    log = log_in(program);
    const size_t error = log.find("\nerror: ");
    const size_t step = log.rfind("step: ", error);
    check(error != std::string::npos && step != std::string::npos && log.find('\n', step) == error,
          "the line before the error is the step: " + log);
}

// Very wide screens: the pictures and the mouse reach every edge.
RE_TEST(report_wide_screen_the_corners_map_into_the_picture_and_back) {
    for (const auto& [width, height] : {std::pair<int, int>{3440, 1440}, {5120, 1440}}) {
        const std::string name = std::to_string(width) + "x" + std::to_string(height);
        const rr::Layout layout = rr::layout_of(width, height, true, true);
        const float scale = layout.view.scale;
        check(scale == 3 && layout.width > 1100, name + ": the mission shows more of the map");
        const float right = layout.view.x + static_cast<float>(layout.width) * scale;
        const float bottom = layout.view.y + static_cast<float>(layout.height) * scale;
        check(layout.view.x < scale && layout.view.y < scale && right > static_cast<float>(width) - scale &&
                  bottom > static_cast<float>(height) - scale,
              name + ": it fills the frame");
        for (const int x : {0, width - 1})
            for (const int y : {0, height - 1}) {
                const rr::Event at = rr::in_view({rr::Event::Type::kMove, x, y, 0}, layout);
                check(at.x >= 0 && at.x < layout.width && at.y >= 0 && at.y < layout.height,
                      name + ": a corner is inside the mission, " + std::to_string(at.x) + " " + std::to_string(at.y));
                const float back = layout.view.x + (static_cast<float>(at.x) + 0.5f) * scale;
                const float down = layout.view.y + (static_cast<float>(at.y) + 0.5f) * scale;
                check(
                    std::abs(back - static_cast<float>(x)) <= scale && std::abs(down - static_cast<float>(y)) <= scale,
                    name + ": and back");
            }
        // The menus, 640x480 in the middle: its corners come back, beside them nothing is hit.
        for (const int x : {0, 639})
            for (const int y : {0, 479}) {
                const int fx = static_cast<int>(layout.page.x + (static_cast<float>(x) + 0.5f) * layout.page.scale);
                const int fy = static_cast<int>(layout.page.y + (static_cast<float>(y) + 0.5f) * layout.page.scale);
                const rr::Event at = rr::in_picture({rr::Event::Type::kClick, fx, fy, 0}, layout.page);
                check(at.x == x && at.y == y, name + ": the page at " + std::to_string(x) + " " + std::to_string(y));
            }
        check(rr::in_picture({rr::Event::Type::kClick, 0, 0, 0}, layout.page).x < 0, name + ": the border");
    }
    // The window at the start: as large a factor as the work area takes, never below 1.
    const int wide = rr::Window::fitting_scale(640, 480), narrow = rr::Window::fitting_scale(320, 480);
    check(wide >= 1 && narrow >= wide && rr::Window::fitting_scale(100000, 480) == 1, "start size");
}

// A machine that runs for weeks: only differences of the clock count.
RE_TEST(report_long_uptime_frame_times_do_not_depend_on_the_clock) {
    using namespace std::chrono;
    const auto frames = [](milliseconds start) {
        steady_clock::time_point now{duration_cast<steady_clock::duration>(start)};
        rr::Pacer pacer(now, 60);
        std::vector<int> out;
        for (int i = 0; i < 300; ++i) {
            now += milliseconds(i == 150 ? 2000 : 16 + i % 2);  // one stall
            out.push_back(pacer.take(now));
        }
        return out;
    };
    const std::vector<int> at_zero = frames(milliseconds(0));
    check(at_zero[150] == 15, "a stall is caught up by at most a quarter of a second");
    check(frames(duration_cast<milliseconds>(hours(28 * 24))) == at_zero, "after 28 days");
    check(frames(milliseconds((1LL << 32) - 500)) == at_zero, "over the wrap of 32 bit milliseconds");
}

// Films of the tested editions play with the game's own decoder (test_video.cpp:
// video_films_as_ffmpeg_decodes_them). One that cannot be read is left out, the game goes on to the menu.
RE_TEST_DATA(report_movies_broken_films_are_skipped_and_named) {
    const std::string program = fresh("films-program"), game = fresh("films-game");
    copy_data(game_dir, game);
    const std::string films = rr::find_pak_folder(rr::test::path_of_argument(game_dir)) + "/../PAK2/";
    std::string cut = content(films + "topware.avi"), foreign = content(films + "logo.avi");
    const std::string header("RIFF\0\0\0\0AVI ", 12);
    cut = cut.size() > 5000 ? cut.substr(0, 5000) : header;  // GOG's version comes without films
    const size_t codec = foreign.find("IV50", 100);
    if (codec != std::string::npos) foreign.replace(codec, 4, "XXXX");
    file_in(game + "/PAK2/topware.avi", cut);
    file_in(game + "/PAK2/logo.avi", foreign.empty() ? header : foreign);
    check(run_copy(program, {"-data", game, "-quit", "60"}) == 0, "the game goes on");
    const std::string log = log_in(program);
    for (const char* named : {"film topware: avi", "film logo: avi"})
        check(log.find(named) != std::string::npos, std::string("the log names it: ") + named);
}

RE_TEST(report_no_original_content_no_assembly_and_no_byte_tables) {
    const auto files = sources({"engine", "app", "launcher"});
    check(files.size() > 50, "the sources were read");
    const std::string assembly = containing(files, {"__asm", "__emit", " asm(", "\tasm("});
    check(assembly.empty(), "no assembly: " + assembly);
    std::string tables;
    for (const auto& [path, text] : files)
        if (longest_byte_table(text) >= 32) tables += path + " ";
    check(tables.empty(), "no table of bytes: " + tables);
}

RE_TEST(report_no_original_content_every_picture_names_its_source) {
    const std::string list = content(RR_SOURCE "/docs/quellen.md");
    size_t pictures = 0;
    std::string unnamed;
    for (const char* folder : {"launcher/art", "docs"})
        for (const fs::directory_entry& entry : fs::recursive_directory_iterator(path_of(RR_SOURCE "/") / folder)) {
            const std::string ext = entry.path().extension().u8string();
            if (ext != ".png" && ext != ".jpg" && ext != ".ico" && ext != ".svg") continue;
            ++pictures;
            const std::string name = entry.path().filename().u8string();
            if (list.find(name) == std::string::npos) unnamed += name + " ";
        }
    check(unnamed.empty(), "docs/quellen.md does not name: " + unnamed);
    check(pictures >= 10, "the pictures were found");
    check(content(RR_SOURCE "/docs/oracle.md").find("tools/oracle/") != std::string::npos,
          "the original's side is explained");
}
