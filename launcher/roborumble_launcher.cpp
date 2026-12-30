#include "roborumble_launcher.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include "assets/pak.h"
#include "gfx/renderer.h"
#include "options.h"
#include "platform/files.h"
#include "re/launcher/performance.h"

extern const unsigned char roborumble_title[], roborumble_lettering[], roborumble_icon[], roborumble_spine[];
extern const unsigned int roborumble_title_size, roborumble_lettering_size, roborumble_icon_size, roborumble_spine_size;

namespace rr::launcher {

using namespace re::launcher;
namespace ui = re::launcher::ui;

namespace {

// The launcher holds paths in UTF-8, the engine takes them wide.
std::wstring wide(const std::string& utf8) {
#ifdef _WIN32
    const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (size <= 1) return std::wstring();
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &out[0], size);
    out.pop_back();  // the zero
    return out;
#else
    return rr::widen(utf8);
#endif
}

// GOG's version comes without films: there is nothing to skip.
bool has_films(const std::string& folder) {
    const std::wstring pak = find_pak_folder(wide(folder));
    return pak.empty() || file_exists(pak + L"/../PAK2/topware.avi");
}

bool has_save(const std::string& folder) {
    for (char slot = '1'; slot <= '9'; ++slot)
        if (re::launcher::file_exists(join_path(folder, std::string("rr-save") + slot + ".txt"))) return true;
    return false;
}

// A value as the engine takes it, so that the window shows what the game does.
std::string as_the_engine_reads(const std::string& key, const std::string& value) {
    const int number = std::atoi(value.c_str());
    if (key == "skip_intro") return number ? "1" : "0";
    if (key == "last_side") return number == 1 || number == 2 ? std::to_string(number) : "0";
    if (key == "cheats") return number ? "1" : "0";
    if (key == "menu_key") return number >= 1 && number <= 12 ? std::to_string(number) : "10";
    if (key == "music_volume" || key == "sound_volume" || key == "scroll_speed" || key == "rotate_speed" ||
        key == "zoom_speed" || key == "gamma")
        return std::to_string(std::clamp(number, 0, 100));
    if (key == "reverse_stereo") return number ? "1" : "0";
    if (key == "window_mode") return value == "borderless" ? value : "window";
    if (key == "resolution") return size_named(value) ? value : "auto";
    if (key == "wide_view") return number ? "1" : "0";
    if (key == "borders") return value == "black" ? value : "blur";
    if (key == "modern_controls") return number ? "1" : "0";
    if (key == "texture_filter" || key == "mipmaps" || key == "robot_shadows") return number ? "1" : "0";
    if (key.rfind("key_", 0) == 0) return key_name(key_code(value));
    if (key == re::perf::kLevelKey) return re::perf::kLevelNames[static_cast<int>(re::perf::level_from(value))];
    if (key == re::perf::kCornerKey) return re::perf::kCornerNames[static_cast<int>(re::perf::corner_from(value))];
    return backend_named(value) ? value : "auto";
}

}  // namespace

Info info() {
    return {"re-roborumble", "Robo Rumble", ROBORUMBLE_VERSION, "ROBORUMBLE", {"roborumble"}};
}

ui::Theme theme() {
    ui::Theme t;
    t.dark = ui::rgb(0x1B2A3A);
    t.light = ui::rgb(0xFFFFFF);
    t.main = ui::rgb(0xFF9A3C);  // Red Star; Terraflux has its own, see restyle()
    t.on_main = ui::rgb(0x16202B);
    t.hot = ui::rgb(0xFFE14D);
    t.table = ui::rgb(0x33485C);
    t.play = ui::rgb(0xE02D24);
    t.on_play = ui::rgb(0xFFFFFF);
    ui::decode_png(roborumble_title, roborumble_title_size, &t.title);
    ui::decode_png(roborumble_lettering, roborumble_lettering_size, &t.lettering);
    ui::decode_png(roborumble_icon, roborumble_icon_size, &t.icon);
    ui::decode_png(roborumble_spine, roborumble_spine_size, &t.spine);
    t.name = "Robo Rumble";
    t.folder_hint = "Choose your Robo Rumble folder, the one with DATA or PAK in it.";
    return t;
}

Launcher::Launcher(ui::BoxView& view) : re::launcher::Launcher(rr::launcher::info(), view), box_(view) {}

void Launcher::declare() {
    texts.language = "en";  // the labels of this game have no other language yet, a mix of two reads badly
    IniSpec game{"game", "roborumble.ini"};
    game.beside_only = true;  // the engine reads no other place
    add_ini(game);            // first: the one -ini names
    add_ini({"own", "launcher.ini"});

    model.add("", Kind::Path, "game_dir", "Game folder").stored("own", "launcher", "data").as_switch("-data");

    model.add_page("settings", "Settings");
    model.add("settings", Kind::Check, "skip_intro", "Skip logos and intro")
        .in_group("Game")
        .with_default("1")
        .stored("game", "", "skip_intro")
        .as_flag({"-skipintro"})
        .disabled_when([this](const re::launcher::Model& m) {
            return has_films(m.value("game_dir")) ? std::string() : tr("This copy has no films.");
        });
    model.add("settings", Kind::Choice, "last_side", "Side")
        .in_group("Game")
        .with_choices({{"0", "Ask me"}, {"1", "Red Star"}, {"2", "Terraflux"}})
        .with_default("0")
        .with_help("Which campaign the game opens with. Only Red Star can be played so far.")
        .stored("game", "", "last_side");
    model.add("settings", Kind::Choice, "renderer", "Renderer")
        .in_group("Game")
        .with_choices({{"auto", "Automatic"}, {kCardName, kCardLabel}, {"gdi", "Software"}})
        .with_default("auto")
        .with_help("Automatic falls back to software.")
        .stored("game", "", "renderer")
        .as_switch("-renderer")
        .arg.none = "auto";
    Control& menu_key = model.add("settings", Kind::Choice, "menu_key", "Key of the settings menu")
                            .in_group("Game")
                            .with_default("10")
                            .with_help("Opens the settings while you play.")
                            .stored("game", "", "menu_key");
    for (int f = 1; f <= 12; ++f) menu_key.choices.push_back({std::to_string(f), "F" + std::to_string(f)});
    model.add("settings", Kind::Choice, "window_mode", "Show as")
        .in_group("Picture")
        .with_choices({{"window", "Window"}, {"borderless", "Full screen"}})
        .with_default("window")
        .with_help("Full screen is a window without a frame at the size of the screen. Alt+Enter switches too.")
        .stored("game", "", "window_mode")
        .as_switch("-mode")
        .arg.none = "window";
    Control& size = model.add("settings", Kind::Choice, "resolution", "Window size")
                        .in_group("Picture")
                        .with_default("auto")
                        .with_help("Automatic is the largest whole multiple of 640x480 that fits the desktop.")
                        .stored("game", "", "resolution")
                        .as_switch("-res");
    size.arg.none = "auto";
    for (const char* name : kWindowSizes)
        size.choices.push_back({name, std::string(name) == "auto" ? "Automatic" : name});
    model.add("settings", Kind::Check, "wide_view", "Fill the screen in missions")
        .in_group("Picture")
        .with_default("1")
        .with_help("Shows more of the map. Off: the 4:3 picture of the original with black borders.")
        .stored("game", "", "wide_view");
    model.add("settings", Kind::Choice, "borders", "Borders")
        .in_group("Picture")
        .with_choices({{"blur", "Blurred picture"}, {"black", "Black"}})
        .with_default("blur")
        .with_help("What stands beside the menus, talks, films and the build screen on a wide screen.")
        .stored("game", "", "borders")
        .as_switch("-borders")
        .arg.none = "blur";
    const PictureOptions picture;
    for (const auto& [key, label, on, help] :
         {std::tuple<const char*, const char*, bool, const char*>{
              "texture_filter", "Smooth textures", picture.filter,
              "The 3D version of the original had this, mip-maps and shadows on, the software version had none. F "
              "switches it in a mission."},
          {"mipmaps", "Mip-maps", picture.mipmaps,
           "Smaller textures for what is far away, so that it flickers less. M switches them in a mission."},
          {"robot_shadows", "Shadows of robots", picture.shadows, "S switches them in a mission."}})
        model.add("settings", Kind::Check, key, label)
            .in_group("Picture")
            .with_default(on ? "1" : "0")
            .with_help(help)
            .stored("game", "", key);
    model.add("settings", Kind::Slider, "gamma", "Gamma")
        .in_group("Picture")
        .with_range(0, 100, 5)
        .with_default(std::to_string(picture.gamma))
        .with_help("25 changes nothing, more is brighter.")
        .stored("game", "", "gamma");
    add_performance_display(model, "settings", "game", "");
    for (const char* key : {re::perf::kLevelKey, re::perf::kCornerKey}) model.find(key)->group = "Picture";
    const SoundSettings sound;
    model.add("settings", Kind::Slider, "music_volume", "Music volume")
        .in_group("Sound")
        .with_range(0, 100, 5)
        .with_default(std::to_string(sound.music))
        .with_help("Needs MUSIC/Track02.ogg to Track09.ogg in the game folder, as GOG has them.")
        .stored("game", "", "music_volume");
    model.add("settings", Kind::Slider, "sound_volume", "Sound volume")
        .in_group("Sound")
        .with_range(0, 100, 5)
        .with_default(std::to_string(sound.effects))
        .stored("game", "", "sound_volume");
    model.add("settings", Kind::Check, "reverse_stereo", "Swap left and right")
        .in_group("Sound")
        .with_default("0")
        .with_help("The original plays what lies on the right of the picture on the left.")
        .stored("game", "", "reverse_stereo");
    const CameraSpeeds camera;
    for (const auto& [key, label, speed] :
         {std::tuple<const char*, const char*, int>{"scroll_speed", "Scroll speed", camera.scroll},
          {"rotate_speed", "Turning speed", camera.rotate},
          {"zoom_speed", "Zoom speed", camera.zoom}})
        model.add("settings", Kind::Slider, key, label)
            .in_group("Camera")
            .with_range(0, 100, 5)
            .with_default(std::to_string(speed))
            .stored("game", "", key);
    model.add("settings", Kind::Button, "log", "Open the log")
        .in_group("Folders")
        .disabled_when([this](const re::launcher::Model&) {
            return re::launcher::file_exists(join_path(dir(), "roborumble.log")) ? std::string()
                                                                                 : tr("There is no log yet.");
        });
    model.add("settings", Kind::Button, "saves", "Open the saved games")
        .in_group("Folders")
        .disabled_when([this](const re::launcher::Model&) {
            return has_save(dir()) ? std::string() : tr("No game has been saved yet.");
        });

    model.add_page("controls", "Controls");
    model.add("controls", Kind::Check, "modern_controls", "Modern controls")
        .in_group("Mouse and keys")
        .with_default("0")
        .with_help(
            "Right button orders, wheel zooms, middle button turns, the keys below move the view. Off: the "
            "controls of the original.")
        .stored("game", "", "modern_controls");
    const ModernControls modern;
    for (const auto& [key, label, vk] :
         {std::tuple<const char*, const char*, int>{"key_up", "Move the view up", modern.up},
          {"key_left", "Move the view left", modern.left},
          {"key_down", "Move the view down", modern.down},
          {"key_right", "Move the view right", modern.right},
          {"key_attack_move", "Attack-move", modern.attack_move},
          {"key_screenshot", "Screenshot", modern.screenshot}}) {
        Control& bound = model.add("controls", Kind::Choice, key, label)
                             .in_group("Keys of the modern controls")
                             .with_default(key_name(vk))
                             .stored("game", "", key);
        for (int code = '0'; code <= 0x7B; ++code)
            if (const std::string name = key_name(code); !name.empty()) bound.choices.push_back({name, name});
    }

    model.add_page("workshop", "Workshop", true);
    model.add("workshop", Kind::Check, "cheats", "Teleporter for testers")
        .in_group("Testing")
        .with_help("In the game F10 then has a tab that takes you into every mission and map.")
        .with_default("0")
        .stored("game", "", "cheats");
    // The rest is for one start only: passed to the game, never stored.
    const char* const once = "For one start";
    Control& shot = model.add("workshop", Kind::Path, "-shot", "Screenshot, then quit");
    shot.in_group(once).with_help("The window stays hidden.").as_switch("-shot");
    shot.path_kind = PathKind::SaveFile;
    shot.filter = "Picture|*.png";
    model.add("workshop", Kind::Text, "-quit", "Quit after frames")
        .in_group(once)
        .with_help("60 frames are a second. The window stays hidden.")
        .as_switch("-quit")
        .with_check([](const re::launcher::Model&, const std::string& v) {
            return v.find_first_not_of("0123456789") == std::string::npos && (v.empty() || std::atoi(v.c_str()) > 0)
                       ? std::string()
                       : std::string("Quit after frames: a whole number, 1 or more.");
        });
    Control& video = model.add("workshop", Kind::Path, "-showcase-record", "Record the campaign to (mp4)");
    video.in_group(once)
        .with_help("The game plays the Red Star campaign by itself, unseen, and writes the video. Needs ffmpeg.")
        .as_switch("-showcase-record");
    video.path_kind = PathKind::SaveFile;
    video.filter = "Video|*.mp4";
    model.add("workshop", Kind::Text, "-showcase-speed", "Speed of the video")
        .in_group(once)
        .with_help("1 is the speed of the game, 2 plays twice as fast.")
        .as_switch("-showcase-speed")
        .with_check([](const re::launcher::Model&, const std::string& v) {
            return v.empty() || std::atof(v.c_str()) >= 1 ? std::string()
                                                          : std::string("Speed of the video: a number, 1 or more.");
        });
    model.add("workshop", Kind::Check, "-showcase-nomusic", "Record without music")
        .in_group(once)
        .with_help("Effects stay. The films have music in their sound and run silently.")
        .with_default("0")
        .as_flag({"-showcase-nomusic"});
    Control& other = model.add("workshop", Kind::Path, "-ini", "Settings file");
    other.in_group(once).with_help("The game reads and writes this one instead of roborumble.ini.").as_switch("-ini");
    other.path_kind = PathKind::OpenFile;
    other.filter = "Settings|*.ini";
}

void Launcher::loaded() {
    restyle();
}

void Launcher::changed(const std::string&) {
    restyle();
}

void Launcher::restyle() {
    const std::string side = model.value("last_side"), renderer = model.value("renderer");
    ui::Theme& t = box_.theme();
    t.main = ui::rgb(side == "2" ? 0x3FC0AB : 0xFF9A3C);
    const std::string who = side == "1" ? "Red Star" : side == "2" ? "Terraflux" : "Side asked in the game";
    const std::string how = renderer == kCardName ? std::string(", ") + kCardLabel
                            : renderer == "gdi"   ? ", software"
                                                  : "";
    t.piece_lines["settings"] = who + how;
    t.piece_lines["controls"] = model.value("modern_controls") == "1" ? "Modern mouse and keys" : "As in the original";
    t.piece_lines["workshop"] = "Teleporter, and tests for one start";
    box_.refresh();
}

std::vector<std::string> Launcher::folder_candidates() {
    return {gog_path("1947156754")};  // Robo Rumble at GOG
}

FolderState Launcher::check_folder(const std::string& folder) {
    FolderState base = re::launcher::Launcher::check_folder(folder);
    if (base.ok && find_pak_folder(wide(folder)).empty())
        return {false, Severity::Error,
                tr("No Robo Rumble data here: choose the folder with DATA or PAK in it (PAK\\BKG.PAK).")};
    return base;
}

std::optional<std::string> Launcher::read_value(const Control& control, const IniFile& ini, const IniRef& ref) {
    if (ref.ini != "game") return re::launcher::Launcher::read_value(control, ini, ref);
    // As the engine reads it: no sections, the first line of a key counts.
    const std::optional<std::string> value = ini_value_of(ini.text(), ref.key);
    // A key the engine does not know stays its default.
    if (!value || (ref.key.rfind("key_", 0) == 0 && key_code(*value) < 0)) return std::nullopt;
    return as_the_engine_reads(ref.key, *value);
}

bool Launcher::write_value(const Control& control, IniFile& ini, const std::string& ini_id) {
    if (ini_id != "game") return re::launcher::Launcher::write_value(control, ini, ini_id);
    ini.parse(with_ini_value(ini.text(), control.ini[0].key, control.normalized()));
    return true;
}

std::vector<std::string> Launcher::arguments() {
    std::vector<std::string> out = re::launcher::Launcher::arguments();
    // -ini of the launcher names the settings file it wrote: the game reads that one.
    if (!switches().ini.empty() && model.value("-ini").empty()) out.insert(out.end(), {"-ini", switches().ini});
    return out;
}

void Launcher::pressed(const std::string& id, Progress&) {
    opened = id == "log" ? join_path(dir(), "roborumble.log") : dir();
    if (!background()) open_path(opened);
}

}  // namespace rr::launcher
