#include "options.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "re/file.h"
#include "re/key_names.h"
#include "re/settings_keys.h"
#include "re/user_dir.h"

namespace rr {

namespace settings = re::settings;

namespace {

constexpr const char* kSfxKey = settings::kVolumeKeys[static_cast<int>(settings::Volume::Sfx)];
constexpr const char* kMusicKey = settings::kVolumeKeys[static_cast<int>(settings::Volume::Music)];

// The older names are read while today's line is missing: window_mode, resolution, sound_volume.
std::optional<std::string> window_of(const re::IniFile& ini) {
    const auto now = ini.get("", settings::kWindowKey);
    return now ? now : ini.get("", "window_mode");
}

std::optional<std::string> sfx_of(const re::IniFile& ini) {
    const auto now = ini.get("", kSfxKey);
    return now ? now : ini.get("", "sound_volume");
}

// Nothing: the file says neither 1 nor 0 in any of their words.
std::optional<bool> switch_of(const re::IniFile& ini, const char* key) {
    return settings::parse_switch(ini.get("", key).value_or(""));
}

// Today's line, and the one of the older name goes.
void write_setting(re::IniFile& ini, const std::string& key, const std::string& value) {
    if (key == kSizeRow) {
        const std::array<int, 2> size = size_named(value).value_or(std::array<int, 2>{});
        ini.set("", settings::kWidthKey, std::to_string(size[0]));
        ini.set("", settings::kHeightKey, std::to_string(size[1]));
        ini.remove("", "resolution");
        return;
    }
    ini.set("", key, value);
    if (key == settings::kWindowKey) ini.remove("", "window_mode");
    if (key == kSfxKey) ini.remove("", "sound_volume");
}

// What the row of the menu behind F10 shows, nothing: its default.
std::optional<std::string> row_of(const re::IniFile& ini, const std::string& key) {
    if (key == kSizeRow) {
        const std::array<int, 2> size = size_setting(ini);
        return size[0] ? std::to_string(size[0]) + "x" + std::to_string(size[1]) : "auto";
    }
    if (key == settings::kWindowKey) return window_of(ini);
    if (key == kSfxKey) return sfx_of(ini);
    if (key == settings::kMenuKeyKey) {
        const int vk = menu_key_of(ini.get("", key).value_or(""));
        return vk ? std::optional<std::string>(re::key_name(vk)) : std::nullopt;
    }
    if (key == settings::kSkipIntroKey) {
        const std::optional<bool> on = switch_of(ini, settings::kSkipIntroKey);
        return on ? std::optional<std::string>(*on ? "1" : "0") : std::nullopt;
    }
    return ini.get("", key);
}

}  // namespace

std::string parse_options(const std::vector<std::string>& args, Options& out) {
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& name = args[i];
        if (name == "-background") {
            out.background = true;
            continue;
        }
        if (name == "-skipintro") {
            out.skip_intro = true;
            continue;
        }
        if (name == "-storm-drain") {
            out.storm_drain = true;
            continue;
        }
        if (name == "-showcase-nomusic") {
            out.no_music = true;
            continue;
        }
        if (name != "-data" && name != "-shot" && name != "-renderer" && name != "-quit" && name != "-ini" &&
            name != "-showcase-record" && name != "-showcase-speed" && name != "-mode" && name != "-res" &&
            name != "-borders")
            return "unknown switch " + name;
        if (++i == args.size()) return name + " needs a value";
        const std::string& value = args[i];
        if (name == "-data") {
            out.data = value;
        } else if (name == "-ini") {
            out.ini = value;
        } else if (name == "-mode") {
            if (value != "windowed" && value != "window" && value != "borderless")
                return "-mode is windowed or borderless";
            out.borderless = value == "borderless";
        } else if (name == "-borders") {
            if (value != "blur" && value != "black") return "-borders is blur or black";
            out.blur = value == "blur";
        } else if (name == "-res") {
            out.size = size_named(value);
            if (!out.size) return "-res is WxH, at least 320x240, or auto";
        } else if (name == "-shot") {
            out.shot = value;
            out.background = true;
        } else if (name == "-showcase-record") {
            out.record = value;
            out.background = true;
        } else if (name == "-showcase-speed") {
            out.speed = std::strtod(value.c_str(), nullptr);
            if (!(out.speed >= 1)) return "-showcase-speed needs a number, 1 or more";
        } else if (name == "-quit") {
            out.quit_after = static_cast<int>(std::strtol(value.c_str(), nullptr, 10));
            if (out.quit_after <= 0) return "-quit needs a number of frames";
            out.background = true;
        } else {
            out.backend = backend_named(value);
            if (!out.backend) return "-renderer is d3d9, opengl, gdi or auto";
        }
    }
    if (out.storm_drain && !out.record.empty()) return "-storm-drain cannot be combined with -showcase-record";
    return {};
}

std::string data_folder(const std::string& program_dir, bool program_dir_writable) {
    const std::string folder = re::choose_data_dir(program_dir, re::user_dir(kAppId), program_dir_writable);
    if (!program_dir_writable) re::make_dirs(folder);
    return folder;
}

std::string settings_file(const Options& options, bool background, const std::string& program_dir) {
    if (!options.ini.empty()) return options.ini;
    return background ? std::string() : program_dir + "/roborumble.ini";
}

std::optional<Backend> backend_named(const std::string& name) {
    if (name == "auto") return Backend::kAuto;
    if (name == "d3d9") return Backend::kD3d9;
    if (name == "opengl") return Backend::kOpenGl;
    if (name == "gdi") return Backend::kGdi;
    return std::nullopt;
}

std::optional<std::array<int, 2>> size_named(const std::string& name) {
    if (name == "auto") return std::array<int, 2>{};
    char* end = nullptr;
    const long width = std::strtol(name.c_str(), &end, 10);
    if (*end != 'x') return std::nullopt;
    const long height = std::strtol(end + 1, &end, 10);
    if (*end != '\0' || width < 320 || height < 240 || width > 16384 || height > 16384) return std::nullopt;
    return std::array<int, 2>{static_cast<int>(width), static_cast<int>(height)};
}

re::IniFile load_ini(const std::string& path) {
    re::IniFile ini(kIniRules);
    ini.load(re::native_path(path));
    return ini;
}

std::array<int, 2> size_setting(const re::IniFile& ini) {
    const auto width = ini.get("", settings::kWidthKey), height = ini.get("", settings::kHeightKey);
    // An older version wrote one line, resolution = auto|WxH.
    const std::string size = width && height ? *width + "x" + *height : ini.get("", "resolution").value_or("");
    return size_named(size).value_or(std::array<int, 2>{});
}

int menu_key_of(const std::string& value) {
    char* end = nullptr;
    const long number = std::strtol(value.c_str(), &end, 10);
    const bool numbered = !value.empty() && *end == '\0';
    const int vk = numbered ? (number >= 1 && number <= 12 ? re::kVkF1 - 1 + static_cast<int>(number) : 0)
                            : re::key_from_name(value);
    return vk >= re::kVkF1 && vk <= re::kVkF12 ? vk : 0;
}

std::optional<std::string> menu_setting(const std::string& path, const std::string& key) {
    return row_of(load_ini(path), key);
}

void save_setting(const std::string& path, const std::string& key, const std::string& value) {
    re::IniFile ini = load_ini(path);
    write_setting(ini, key, value);
    ini.save(re::native_path(path));
}

Display display_setting(const std::string& path) {
    const re::IniFile ini = load_ini(path);
    Display out;
    out.borderless = window_of(ini) == "borderless";
    out.size = size_setting(ini);
    out.wide = ini.get_int("", "wide_view", out.wide) != 0;
    out.blur = ini.get("", settings::kBordersKey) != "black";
    return out;
}

Backend renderer_setting(const std::string& path) {
    return backend_named(load_ini(path).get("", settings::kRendererKey).value_or("")).value_or(Backend::kAuto);
}

bool skip_intro_setting(const std::string& path) {
    re::IniFile ini = load_ini(path);
    if (ini.get("", settings::kSkipIntroKey))
        return switch_of(ini, settings::kSkipIntroKey).value_or(settings::kSkipIntroDefault);
    ini.set_int("", settings::kSkipIntroKey, settings::kSkipIntroDefault);
    ini.save(re::native_path(path));
    return settings::kSkipIntroDefault;
}

bool cheats_setting(const std::string& path) {
    return switch_of(load_ini(path), settings::kCheatsKey).value_or(settings::kCheatsDefault);
}

namespace {

SoundSettings sound_of(const re::IniFile& ini) {
    SoundSettings out;
    out.music = std::clamp(ini.get_int("", kMusicKey, out.music), 0, 100);
    // Today's line, if it says no number, leaves the older one to count, as the launcher reads it.
    out.effects = std::clamp(ini.get_int("", kSfxKey, ini.get_int("", "sound_volume", out.effects)), 0, 100);
    out.reverse_stereo = ini.get_int("", "reverse_stereo", 0) != 0;
    return out;
}

ModernControls modern_of(const re::IniFile& ini) {
    ModernControls out;
    const auto bound = [](const std::optional<std::string>& name, int otherwise) {
        const int vk = re::key_from_name(name.value_or(""));
        return bindable(vk) ? vk : otherwise;
    };
    out.on = ini.get_int("", "modern_controls", 0) != 0;
    out.up = bound(ini.get("", "key_up"), out.up);
    out.left = bound(ini.get("", "key_left"), out.left);
    out.down = bound(ini.get("", "key_down"), out.down);
    out.right = bound(ini.get("", "key_right"), out.right);
    out.attack_move = bound(ini.get("", "key_attack_move"), out.attack_move);
    out.screenshot = bound(ini.get("", "key_screenshot"), out.screenshot);
    return out;
}

}  // namespace

SoundSettings sound_setting(const std::string& path) {
    return sound_of(load_ini(path));
}

ModernControls modern_setting(const std::string& path) {
    return modern_of(load_ini(path));
}

OptionValues option_values(const std::string& path, OptionValues values) {
    const re::IniFile ini = load_ini(path);
    values.sound = sound_of(ini);
    values.modern = modern_of(ini);
    CameraSpeeds& camera = values.camera;
    camera.scroll = std::clamp(ini.get_int("", "scroll_speed", camera.scroll), 0, 100);
    camera.rotate = std::clamp(ini.get_int("", "rotate_speed", camera.rotate), 0, 100);
    camera.zoom = std::clamp(ini.get_int("", "zoom_speed", camera.zoom), 0, 100);
    PictureOptions& picture = values.picture;
    picture.filter = ini.get_int("", "texture_filter", picture.filter) != 0;
    picture.mipmaps = ini.get_int("", "mipmaps", picture.mipmaps) != 0;
    picture.shadows = ini.get_int("", "robot_shadows", picture.shadows) != 0;
    picture.gamma = std::clamp(ini.get_int("", "gamma", picture.gamma), 0, 100);
    return values;
}

void set_option_values(const std::string& path, const OptionValues& values) {
    const std::pair<const char*, int> lines[] = {
        {kMusicKey, values.sound.music},
        {kSfxKey, values.sound.effects},
        {"reverse_stereo", values.sound.reverse_stereo},
        {"scroll_speed", values.camera.scroll},
        {"rotate_speed", values.camera.rotate},
        {"zoom_speed", values.camera.zoom},
        {"texture_filter", values.picture.filter},
        {"mipmaps", values.picture.mipmaps},
        {"robot_shadows", values.picture.shadows},
        {"gamma", values.picture.gamma},
    };
    re::IniFile ini = load_ini(path);
    bool changed = false;
    for (const auto& [key, value] : lines) {
        const std::string text = std::to_string(value);
        if (row_of(ini, key) == text) continue;
        write_setting(ini, key, text);
        changed = true;
    }
    if (changed) ini.save(re::native_path(path));
}

}  // namespace rr
