#include "roborumble_launcher.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <cctype>
#include <tuple>
#include "assets/pak.h"
#include "game_folder.h"
#include "gfx/renderer.h"
#include "options.h"
#include "re/file.h"
#include "re/key_names.h"
#include "re/launcher/performance.h"
#include "re/launcher/standard.h"
#include "re/settings_keys.h"

extern const unsigned char roborumble_title[], roborumble_lettering[], roborumble_icon[], roborumble_spine[];
extern const unsigned int roborumble_title_size, roborumble_lettering_size, roborumble_icon_size, roborumble_spine_size;

namespace rr::launcher {

using namespace re::launcher;
namespace ui = re::launcher::ui;
namespace settings = re::settings;

namespace {

// GOG's version comes without films: there is nothing to skip.
bool has_films(const std::string& folder) {
    const std::string pak = find_pak_folder(folder);
    return pak.empty() || re::file_exists(re::native_path(pak + "/../PAK2/topware.avi"));
}

bool has_save(const std::string& folder) {
    for (char slot = '1'; slot <= '9'; ++slot)
        if (re::launcher::file_exists(join_path(folder, std::string("rr-save") + slot + ".txt"))) return true;
    return false;
}

// The value of that line as the engine takes it, so that the window shows what the game does. id: the control, key:
// the line, which has another name than the control if an older version wrote it. Nothing: the engine takes its
// default.
std::optional<std::string> as_the_engine_reads(const IniFile& ini, const std::string& id, const std::string& key) {
    const std::string value = ini.get("", key).value_or("");
    // A key the engine does not know stays its default.
    if (id.rfind("key_", 0) == 0) {
        const int code = re::key_from_name(value);
        return bindable(code) ? std::optional<std::string>(re::key_name(code)) : std::nullopt;
    }
    if (id == settings::kMenuKeyKey) {
        const int code = menu_key_of(value);
        return code ? std::optional<std::string>(re::key_name(code)) : std::nullopt;
    }
    // Anything but borderless is a window, in the word of the version that wrote the line.
    if (id == settings::kWindowKey) return value == "borderless" ? value : key == id ? "windowed" : "window";
    if (id == kWindowSizeId) {
        // One line of an older version, or width and height, which count as soon as both are there.
        if (key != settings::kWidthKey && key != settings::kHeightKey) return size_named(value) ? value : "auto";
        if (!ini.get("", settings::kWidthKey) || !ini.get("", settings::kHeightKey)) return std::nullopt;
        return std::to_string(size_setting(ini)[key == settings::kWidthKey ? 0 : 1]);
    }
    if (id == settings::kBordersKey) return value == "black" ? value : "blur";
    if (id == re::perf::kLevelKey) return re::perf::kLevelNames[static_cast<int>(re::perf::level_from(value))];
    if (id == re::perf::kCornerKey) return re::perf::kCornerNames[static_cast<int>(re::perf::corner_from(value))];
    if (id == settings::kRendererKey) return backend_named(value) ? value : "auto";
    if (id == settings::kSkipIntroKey || id == settings::kCheatsKey) {
        const std::optional<bool> on = settings::parse_switch(value);
        return on ? std::optional<std::string>(*on ? "1" : "0") : std::nullopt;
    }
    const int number = ini.get_int("", key, 0);
    if (number != ini.get_int("", key, 1)) return std::nullopt;  // no number
    if (id == "last_side") return number == 1 || number == 2 ? std::to_string(number) : "0";
    for (const settings::Volume channel : {settings::Volume::Music, settings::Volume::Sfx})
        if (id == settings::kVolumeKeys[static_cast<int>(channel)]) return std::to_string(std::clamp(number, 0, 100));
    if (id == "scroll_speed" || id == "rotate_speed" || id == "zoom_speed" || id == "gamma")
        return std::to_string(std::clamp(number, 0, 100));
    if (id == "reverse_stereo" || id == "wide_view" || id == "modern_controls" || id == "texture_filter" ||
        id == "mipmaps" || id == "robot_shadows")
        return number ? "1" : "0";
    return std::to_string(number);
}

}  // namespace

Info info() {
    return {kAppId, "Robo Rumble", ROBORUMBLE_VERSION, "ROBORUMBLE", {"roborumble"}};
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
    add_ini({"game", "roborumble.ini"});  // first: the one -ini names
    add_ini({"own", "launcher.ini"});

    model.add("", Kind::Path, "game_dir", "Game folder").stored("own", "launcher", "data").as_switch("-data");

    add_standard_page(model, "game");
    add_skip_intro(model, "game", "")
        .in_group("Game")
        .as_flag({"-skipintro"})
        .disabled_when([this](const re::launcher::Model& m) {
            return has_films(m.value("game_dir")) ? std::string() : tr("This copy has no films.");
        });
    model.add("game", Kind::Choice, "last_side", "Side")
        .in_group("Game")
        .with_choices({{"0", "Ask me"}, {"1", "Red Star"}, {"2", "Terraflux"}})
        .with_default("0")
        .with_help("Choose a campaign. Red Star has all 16 missions. Terraflux is playable through mission 7.")
        .stored("game", "", "last_side");
    add_cheats(model, "game", "")
        .in_group("Game")
        .with_help("In the game F10 then has a tab that takes you into every mission and map.");
    add_close_on_play(model, "own", "launcher").in_group("Game");
    model.add("game", Kind::Check, "storm_drain", "Play Storm Drain")
        .in_group("Bonus mission")
        .with_default("0")
        .with_help("Take the pumping station in a standalone battle across flooded tunnels.")
        .as_flag({"-storm-drain"});
    const CameraSpeeds camera;
    for (const auto& [key, label, speed] :
         {std::tuple<const char*, const char*, int>{"scroll_speed", "Scroll speed", camera.scroll},
          {"rotate_speed", "Turning speed", camera.rotate},
          {"zoom_speed", "Zoom speed", camera.zoom}})
        model.add("game", Kind::Slider, key, label)
            .in_group("Camera")
            .with_range(0, 100, 5)
            .with_default(std::to_string(speed))
            .stored("game", "", key);
    model.add("game", Kind::Button, "log", "Open the log")
        .in_group("Folders")
        .disabled_when([this](const re::launcher::Model&) {
            return re::launcher::file_exists(join_path(files(), "roborumble.log")) ? std::string()
                                                                                   : tr("There is no log yet.");
        });
    model.add("game", Kind::Button, "saves", "Open the saved games")
        .in_group("Folders")
        .disabled_when([this](const re::launcher::Model&) {
            return has_save(files()) ? std::string() : tr("No game has been saved yet.");
        });

    add_standard_page(model, "picture");
    add_renderer(model, "game", "", {"auto", kCardName, "gdi"})
        .in_group("Picture")
        .with_help("Automatic falls back to software.")
        .as_switch("-renderer")
        .arg.none = "auto";
    // The size and the mode pass no switch: the game reads both from roborumble.ini.
    add_window_mode(model, "game", "", false, settings::kWindowValues[0])
        .in_group("Picture")
        .formerly("", "window_mode", {{"window", settings::kWindowValues[0]}});
    Control& size = add_window_size(model, "game", "").in_group("Picture").formerly_joined("", "resolution");
    size.with_help("Automatic is the largest whole multiple of 640x480 that fits the desktop.");
    size.choices.clear();  // this game's sizes
    for (const std::string name : kWindowSizes)
        size.choices.push_back({name == "auto" ? "0x0" : name, name == "auto" ? "Automatic" : name});
    model.add("picture", Kind::Check, "wide_view", "Fill the screen in missions")
        .in_group("Picture")
        .with_default("1")
        .with_help("Shows more of the map. Off: the 4:3 picture of the original with black borders.")
        .stored("game", "", "wide_view");
    add_borders(model, "game", "").in_group("Picture").as_switch("-borders").arg.none = settings::kBordersDefault;
    const PictureOptions picture;
    for (const auto& [key, label, on, help] :
         {std::tuple<const char*, const char*, bool, const char*>{
              "texture_filter", "Smooth textures", picture.filter,
              "The 3D version of the original had this, mip-maps and shadows on, the software version had none. F "
              "switches it in a mission."},
          {"mipmaps", "Mip-maps", picture.mipmaps,
           "Smaller textures for what is far away, so that it flickers less. M switches them in a mission."},
          {"robot_shadows", "Shadows of robots", picture.shadows, "S switches them in a mission."}})
        model.add("picture", Kind::Check, key, label)
            .in_group("Picture")
            .with_default(on ? "1" : "0")
            .with_help(help)
            .stored("game", "", key);
    model.add("picture", Kind::Slider, "gamma", "Gamma")
        .in_group("Picture")
        .with_range(0, 100, 5)
        .with_default(std::to_string(picture.gamma))
        .with_help("25 changes nothing, more is brighter.")
        .stored("game", "", "gamma");
    add_performance_display(model, "picture", "game", "");
    for (const char* key : {re::perf::kLevelKey, re::perf::kCornerKey}) model.find(key)->group = "Picture";

    add_standard_page(model, "sound");
    const SoundSettings sound;
    add_volume(model, "game", "", settings::Volume::Music, sound.music)
        .in_group("Sound")
        .with_help("Needs MUSIC/Track02.ogg to Track09.ogg in the game folder, as GOG has them.");
    add_volume(model, "game", "", settings::Volume::Sfx, sound.effects).in_group("Sound").formerly("", "sound_volume");
    model.add("sound", Kind::Check, "reverse_stereo", "Swap left and right")
        .in_group("Sound")
        .with_default("0")
        .with_help("The original plays what lies on the right of the picture on the left.")
        .stored("game", "", "reverse_stereo");

    add_standard_page(model, "controls");
    Control& menu_key = add_menu_key(model, "game", "").in_group("Mouse and keys");
    for (int code = re::kVkF1; code <= re::kVkF12; ++code) menu_key.key_names.push_back(re::key_name(code));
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
                             .with_default(re::key_name(vk))
                             .stored("game", "", key);
        for (int code = '0'; code <= re::kVkF12; ++code)
            if (bindable(code)) bound.choices.push_back({re::key_name(code), re::key_name(code)});
    }
}

// The folder the game writes to, so that both mean the same files.
const std::string& Launcher::files() const {
    if (files_.empty()) files_ = data_folder(dir(), re::dir_writable(dir()));
    return files_;
}

std::string Launcher::ini_path(const IniSpec& spec) const {
    return join_path(files(), spec.file);
}

void Launcher::loaded() {
    info.log_file = join_path(files(), "roborumble.log");  // for "The game ended right after the start"
    // A menu key that is still a number is written as a name with the next save, like a renamed setting.
    if (numbered_menu_key_) model.find(settings::kMenuKeyKey)->from_former = true;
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
    const std::string how = renderer == kCardName ? kCardLabel : renderer == "gdi" ? "Software" : "Automatic renderer";
    t.piece_lines["game"] = who;
    t.piece_lines["picture"] = how;
    t.piece_lines["controls"] = model.value("modern_controls") == "1" ? "Modern mouse and keys" : "As in the original";
    box_.refresh();
}

std::vector<std::string> Launcher::folder_candidates() {
    return game_folder_candidates();
}

FolderState Launcher::check_folder(const std::string& folder) {
    FolderState base = re::launcher::Launcher::check_folder(folder);
    const std::string error = base.ok ? game_folder_error(folder) : std::string();
    if (!error.empty()) return {false, Severity::Error, tr(error)};
    return base;
}

std::optional<std::string> Launcher::read_value(const Control& control, const IniFile& ini, const IniRef& ref) {
    if (ref.ini != "game") return re::launcher::Launcher::read_value(control, ini, ref);
    IniFile engine(kIniRules);  // as the engine reads it, not as the launcher does
    engine.parse(ini.text());
    const std::optional<std::string> line = engine.get("", ref.key);
    if (control.id == settings::kMenuKeyKey)
        numbered_menu_key_ = line && menu_key_of(*line) && std::isdigit(static_cast<unsigned char>(line->front()));
    if (!line) return std::nullopt;
    return as_the_engine_reads(engine, control.id, ref.key);
}

bool Launcher::write_value(const Control& control, IniFile& ini, const std::string& ini_id) {
    if (ini_id != "game") return re::launcher::Launcher::write_value(control, ini, ini_id);
    IniFile engine(kIniRules);
    engine.parse(ini.text());
    const bool written = re::launcher::Launcher::write_value(control, engine, ini_id);  // width and height are two
    ini.parse(engine.text());
    return written;
}

std::vector<std::string> Launcher::arguments() {
    std::vector<std::string> out = re::launcher::Launcher::arguments();
    // -ini of the launcher names the settings file it wrote: the game reads that one.
    if (!switches().ini.empty()) out.insert(out.end(), {"-ini", switches().ini});
    return out;
}

void Launcher::pressed(const std::string& id, Progress&) {
    opened = id == "log" ? join_path(files(), "roborumble.log") : files();
    if (!background()) open_path(opened);
}

}  // namespace rr::launcher
