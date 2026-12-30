#include "options.h"

#include <algorithm>
#include <cstdlib>
#include <cwchar>
#include <fstream>
#include <iterator>
#include <sstream>

#include "platform/files.h"

namespace rr {

std::string parse_options(const std::vector<std::wstring>& args, Options& out) {
    const auto narrow = [](const std::wstring& s) {
        std::string n;
        for (const wchar_t c : s) n += c < 128 ? static_cast<char>(c) : '?';
        return n;
    };
    for (size_t i = 0; i < args.size(); ++i) {
        const std::wstring& name = args[i];
        if (name == L"-background") {
            out.background = true;
            continue;
        }
        if (name == L"-skipintro") {
            out.skip_intro = true;
            continue;
        }
        if (name == L"-showcase-nomusic") {
            out.no_music = true;
            continue;
        }
        if (name != L"-data" && name != L"-shot" && name != L"-renderer" && name != L"-quit" && name != L"-ini" &&
            name != L"-showcase-record" && name != L"-showcase-speed" && name != L"-mode" && name != L"-res" &&
            name != L"-borders")
            return "unknown switch " + narrow(name);
        if (++i == args.size()) return narrow(name) + " needs a value";
        const std::wstring& value = args[i];
        if (name == L"-data") {
            out.data = value;
        } else if (name == L"-ini") {
            out.ini = value;
        } else if (name == L"-mode") {
            if (value != L"window" && value != L"borderless") return "-mode is window or borderless";
            out.borderless = value == L"borderless";
        } else if (name == L"-borders") {
            if (value != L"blur" && value != L"black") return "-borders is blur or black";
            out.blur = value == L"blur";
        } else if (name == L"-res") {
            out.size = size_named(narrow(value));
            if (!out.size) return "-res is WxH, at least 320x240, or auto";
        } else if (name == L"-shot") {
            out.shot = value;
            out.background = true;
        } else if (name == L"-showcase-record") {
            out.record = value;
            out.background = true;
        } else if (name == L"-showcase-speed") {
            out.speed = std::wcstod(value.c_str(), nullptr);
            if (!(out.speed >= 1)) return "-showcase-speed needs a number, 1 or more";
        } else if (name == L"-quit") {
            out.quit_after = static_cast<int>(std::wcstol(value.c_str(), nullptr, 10));
            if (out.quit_after <= 0) return "-quit needs a number of frames";
            out.background = true;
        } else {
            out.backend = backend_named(narrow(value));
            if (!out.backend) return "-renderer is d3d9, opengl, gdi or auto";
        }
    }
    return {};
}

namespace {

// The value of "key = ..." in this line, else null.
const char* ini_value(const std::string& line, const std::string& key) {
    const size_t at = line.find_first_not_of(" \t"), equals = line.find('=');
    if (at == std::string::npos || equals == std::string::npos || line.compare(at, key.size(), key) != 0)
        return nullptr;
    if (line.find_first_not_of(" \t", at + key.size()) != equals) return nullptr;  // a longer key
    return line.c_str() + equals + 1;
}

std::string text_of(const std::wstring& path) {
    std::ifstream ini(stream_name(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(ini), std::istreambuf_iterator<char>()};
}

}  // namespace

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

Display display_setting(const std::wstring& path) {
    Display out;
    out.borderless = ini_value_in(path, "window_mode") == "borderless";
    out.size = size_named(ini_value_in(path, "resolution").value_or("")).value_or(out.size);
    out.wide = ini_number(path, "wide_view").value_or(1) != 0;
    out.blur = ini_value_in(path, "borders") != "black";
    return out;
}

std::optional<std::string> ini_value_of(const std::string& text, const std::string& key) {
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);)
        if (const char* found = ini_value(line, key)) {
            const std::string value = found;
            const size_t first = value.find_first_not_of(" \t\r");
            if (first == std::string::npos) return std::string();
            return value.substr(first, value.find_last_not_of(" \t\r") + 1 - first);
        }
    return std::nullopt;
}

std::string with_ini_value(const std::string& text, const std::string& key, const std::string& value) {
    const std::string wanted = key + " = " + value;
    std::istringstream lines(text);
    std::string out;
    bool found = false;
    for (std::string line; std::getline(lines, line);) {
        const bool ended = !lines.eof(), cr = !line.empty() && line.back() == '\r';
        const bool ours = !found && ini_value(line, key);
        found = found || ours;
        out += ours ? wanted + (cr ? "\r" : "") : line;
        if (ended) out += '\n';
    }
    if (!found) out += (out.empty() || out.back() == '\n' ? "" : "\n") + wanted + "\n";
    return out;
}

std::optional<std::string> ini_value_in(const std::wstring& path, const std::string& key) {
    return ini_value_of(text_of(path), key);
}

void set_ini_value(const std::wstring& path, const std::string& key, const std::string& value) {
    const std::string out = with_ini_value(text_of(path), key, value);
    std::ofstream(stream_name(path), std::ios::binary) << out;
}

std::optional<int> ini_number(const std::wstring& path, const std::string& key) {
    if (const std::optional<std::string> value = ini_value_in(path, key)) return std::atoi(value->c_str());
    return std::nullopt;
}

void set_ini_number(const std::wstring& path, const std::string& key, int value) {
    set_ini_value(path, key, std::to_string(value));
}

Backend renderer_setting(const std::wstring& path) {
    return backend_named(ini_value_of(text_of(path), "renderer").value_or("")).value_or(Backend::kAuto);
}

bool skip_intro_setting(const std::wstring& path) {
    if (const std::optional<int> value = ini_number(path, "skip_intro")) return *value != 0;
    set_ini_number(path, "skip_intro", 1);
    return true;
}

SoundSettings sound_setting(const std::wstring& path) {
    SoundSettings out;
    out.music = std::clamp(ini_number(path, "music_volume").value_or(out.music), 0, 100);
    out.effects = std::clamp(ini_number(path, "sound_volume").value_or(out.effects), 0, 100);
    out.reverse_stereo = ini_number(path, "reverse_stereo").value_or(0) != 0;
    return out;
}

ModernControls modern_setting(const std::wstring& path) {
    ModernControls out;
    const auto bound = [](const std::optional<std::string>& name, int otherwise) {
        const int vk = key_code(name.value_or(""));
        return vk < 0 ? otherwise : vk;
    };
    out.on = ini_number(path, "modern_controls").value_or(0) != 0;
    out.up = bound(ini_value_in(path, "key_up"), out.up);
    out.left = bound(ini_value_in(path, "key_left"), out.left);
    out.down = bound(ini_value_in(path, "key_down"), out.down);
    out.right = bound(ini_value_in(path, "key_right"), out.right);
    out.attack_move = bound(ini_value_in(path, "key_attack_move"), out.attack_move);
    out.screenshot = bound(ini_value_in(path, "key_screenshot"), out.screenshot);
    return out;
}

OptionValues option_values(const std::wstring& path, OptionValues values) {
    values.sound = sound_setting(path);
    values.modern = modern_setting(path);
    CameraSpeeds& camera = values.camera;
    camera.scroll = std::clamp(ini_number(path, "scroll_speed").value_or(camera.scroll), 0, 100);
    camera.rotate = std::clamp(ini_number(path, "rotate_speed").value_or(camera.rotate), 0, 100);
    camera.zoom = std::clamp(ini_number(path, "zoom_speed").value_or(camera.zoom), 0, 100);
    PictureOptions& picture = values.picture;
    picture.filter = ini_number(path, "texture_filter").value_or(picture.filter) != 0;
    picture.mipmaps = ini_number(path, "mipmaps").value_or(picture.mipmaps) != 0;
    picture.shadows = ini_number(path, "robot_shadows").value_or(picture.shadows) != 0;
    picture.gamma = std::clamp(ini_number(path, "gamma").value_or(picture.gamma), 0, 100);
    return values;
}

void set_option_values(const std::wstring& path, const OptionValues& values) {
    const std::pair<const char*, int> lines[] = {
        {"music_volume", values.sound.music},
        {"sound_volume", values.sound.effects},
        {"reverse_stereo", values.sound.reverse_stereo},
        {"scroll_speed", values.camera.scroll},
        {"rotate_speed", values.camera.rotate},
        {"zoom_speed", values.camera.zoom},
        {"texture_filter", values.picture.filter},
        {"mipmaps", values.picture.mipmaps},
        {"robot_shadows", values.picture.shadows},
        {"gamma", values.picture.gamma},
    };
    for (const auto& [key, value] : lines)
        if (ini_number(path, key) != value) set_ini_number(path, key, value);
}

}  // namespace rr
