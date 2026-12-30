// re-roborumble-setup.exe from the outside (setup/main.cpp, anvil::setup): silent, everything below a test root beside
// the test program, nothing in the profile of the user. Windows only.
#ifdef _WIN32
#include <windows.h>

#include <filesystem>

#include "game_folder.h"
#include "re/test.h"
#include "support.h"

namespace {

namespace fs = std::filesystem;
using re::test::check;

fs::path path(const std::string& utf8) {
    return fs::u8path(utf8);
}

std::string text(const fs::path& file) {
    const std::vector<uint8_t> data = rr::test::read_file(file.u8string());
    return {data.begin(), data.end()};
}

// A test root and the setup beside the test program. Taken away again at the end.
struct Installation {
    fs::path base = path(rr::test::exe_folder()) / "setup-test";
    fs::path root = base / "root", app = root / "app";
    std::string setup = rr::test::exe_folder() + "\\re-roborumble-setup.exe";

    Installation() {
        fs::remove_all(base);
        fs::create_directories(base);
    }
    ~Installation() {
        std::error_code ignored;  // the uninstaller may still be on its way out
        fs::remove_all(base, ignored);
    }
    Installation(const Installation&) = delete;
    Installation& operator=(const Installation&) = delete;

    int install(const std::string& game, const std::vector<std::string>& more = {}) const {
        std::vector<std::string> args = {"/S", "/testroot", root.u8string()};
        if (!game.empty()) args.insert(args.end(), {"/game", game});
        args.insert(args.end(), more.begin(), more.end());
        return rr::test::run_exe(setup, args);
    }

    // The installed uninstaller, as the Apps entry starts it. It deletes itself about a second after its end.
    void uninstall() const {
        const fs::path own = app / "re-roborumble-setup.exe";
        const int code = rr::test::run_exe(own.u8string(), {"/S", "/testroot", root.u8string(), "/uninstall"});
        check(code == 0, "uninstall ends with 0, got " + std::to_string(code));
        for (int wait = 0; wait < 100 && fs::exists(own); ++wait) Sleep(100);
        check(!fs::exists(own), "the uninstaller is gone");
    }
};

const char* const kInstalled[] = {
    "roborumble.exe",  "re-roborumble-launcher.exe", "LICENSE.txt", "NOTICE.txt", "THIRD_PARTY.txt",
    "OFL-Archivo.txt", "re-roborumble-setup.exe"};

// What the player leaves in the install folder.
const char* const kPlayers[] = {"roborumble.ini", "launcher.ini", "rr-save1.txt"};

}  // namespace

RE_TEST(setup_finds_the_game_in_every_layout) {
    const fs::path base = path(rr::test::temp_folder("roborumble-layouts"));
    for (const char* layout : {"cd/PAK", "installed/DATA/PAK", "gog/DATA/DATA/PAK"}) {
        fs::create_directories(base / layout);
        rr::test::write_file((base / layout / "BKG.PAK").u8string(), {});
    }
    for (const char* folder : {"cd", "installed", "gog"})
        check(rr::game_folder_error((base / folder).u8string()).empty(), folder);
    check(!rr::game_folder_error((base / "nothing").u8string()).empty(), "a folder without the data");
}

RE_TEST(setup_round_trip) {
    const Installation setup;
    const fs::path game = setup.base / "The Game";
    fs::create_directories(game / "PAK");
    rr::test::write_file((game / "PAK" / "BKG.PAK").u8string(), {});

    check(setup.install("") == 3, "3 without a game folder");
    check(setup.install((setup.base / "nothing").u8string()) == 3, "3 for a folder without the game");
    check(!fs::exists(setup.app), "nothing was installed");

    const int code = setup.install(game.u8string(), {"/desktop"});
    check(code == 0, "install ends with 0, got " + std::to_string(code));
    for (const char* name : kInstalled) check(fs::exists(setup.app / name), name);
    const fs::path menu = setup.root / "startmenu" / "re-roborumble" / "re-roborumble.lnk";
    const fs::path desktop = setup.root / "desktop" / "re-roborumble.lnk";
    check(fs::exists(menu) && fs::exists(desktop), "the links");

    for (const char* name : kPlayers) rr::test::write_file((setup.app / name).u8string(), {'m', 'y'});
    check(setup.install(game.u8string()) == 0, "installing again ends with 0");
    for (const char* name : kPlayers) check(text(setup.app / name) == "my", std::string(name) + " after an update");

    const std::string engine = (setup.app / "roborumble.exe").u8string();
    const std::string no_data = rr::test::temp_folder("no-data");
    check(rr::test::run_exe(engine, {"-background", "-data", no_data}) == 3, "the installed engine starts");

    setup.uninstall();
    for (const char* name : kInstalled) check(!fs::exists(setup.app / name), std::string(name) + " is gone");
    check(!fs::exists(menu) && !fs::exists(desktop), "the links are gone");
    for (const char* name : kPlayers) check(text(setup.app / name) == "my", std::string(name) + " is kept");

    check(setup.install(game.u8string()) == 0, "installing once more ends with 0");
    for (const char* name : kPlayers) check(text(setup.app / name) == "my", std::string(name) + " is still there");
    setup.uninstall();
}

RE_TEST_DATA(setup_installed_game_plays) {
    const Installation setup;
    const std::string game = fs::absolute(path(rr::test::path_of_argument(game_dir))).make_preferred().u8string();
    check(setup.install(game) == 0, "install ends with 0");
    const int code = rr::test::run_exe((setup.app / "roborumble.exe").u8string(),
                                       {"-background", "-data", game, "-skipintro", "-quit", "30"});
    check(code == 0, "the installed game ran 30 frames, got " + std::to_string(code));
    setup.uninstall();
}
#endif
