#include "options.h"

#include <cstdlib>
#include <cwchar>
#include <fstream>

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
        if (name != L"-data" && name != L"-shot" && name != L"-renderer" && name != L"-quit" && name != L"-ini")
            return "unknown switch " + narrow(name);
        if (++i == args.size()) return narrow(name) + " needs a value";
        const std::wstring& value = args[i];
        if (name == L"-data") {
            out.data = value;
        } else if (name == L"-ini") {
            out.ini = value;
        } else if (name == L"-shot") {
            out.shot = value;
            out.background = true;
        } else if (name == L"-quit") {
            out.quit_after = static_cast<int>(std::wcstol(value.c_str(), nullptr, 10));
            if (out.quit_after <= 0) return "-quit needs a number of frames";
            out.background = true;
        } else if (value == L"d3d9") {
            out.backend = Backend::kD3d9;
        } else if (value == L"gdi") {
            out.backend = Backend::kGdi;
        } else if (value == L"auto") {
            out.backend = Backend::kAuto;
        } else {
            return "-renderer is d3d9, gdi or auto";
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

}  // namespace

std::optional<int> ini_number(const std::wstring& path, const std::string& key) {
    std::ifstream ini(stream_name(path));
    for (std::string line; std::getline(ini, line);)
        if (const char* value = ini_value(line, key)) return std::atoi(value);
    return std::nullopt;
}

void set_ini_number(const std::wstring& path, const std::string& key, int value) {
    const std::string wanted = key + " = " + std::to_string(value);
    std::string out;
    bool found = false;
    {
        std::ifstream ini(stream_name(path), std::ios::binary);
        for (std::string line; std::getline(ini, line);) {
            const bool ended = !ini.eof(), cr = !line.empty() && line.back() == '\r';
            const bool ours = !found && ini_value(line, key);
            found = found || ours;
            out += ours ? wanted + (cr ? "\r" : "") : line;
            if (ended) out += '\n';
        }
    }
    if (!found) out += (out.empty() || out.back() == '\n' ? "" : "\n") + wanted + "\n";
    std::ofstream(stream_name(path), std::ios::binary) << out;
}

bool skip_intro_setting(const std::wstring& path) {
    if (const std::optional<int> value = ini_number(path, "skip_intro")) return *value != 0;
    set_ini_number(path, "skip_intro", 1);
    return true;
}

}  // namespace rr
