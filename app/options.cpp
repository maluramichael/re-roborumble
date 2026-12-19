#include "options.h"

#include <cstdlib>
#include <cwchar>
#include <fstream>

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
        if (name != L"-data" && name != L"-shot" && name != L"-renderer" && name != L"-quit")
            return "unknown switch " + narrow(name);
        if (++i == args.size()) return narrow(name) + " needs a value";
        const std::wstring& value = args[i];
        if (name == L"-data") {
            out.data = value;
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

bool skip_intro_setting(const std::wstring& path) {
    bool ends_line = true;
    {
        std::ifstream ini(path);
        for (std::string line; std::getline(ini, line);) {
            ends_line = !ini.eof();
            const size_t key = line.find_first_not_of(" \t"), equals = line.find('=');
            if (key == std::string::npos || equals == std::string::npos || line.compare(key, 10, "skip_intro") != 0)
                continue;
            if (line.find_first_not_of(" \t", key + 10) != equals) continue;  // a longer key
            return std::atoi(line.c_str() + equals + 1) != 0;
        }
    }
    std::ofstream ini(path, std::ios::app);  // a folder that cannot be written keeps the default
    ini << (ends_line ? "" : "\n") << "skip_intro = 1\n";
    return true;
}

}  // namespace rr
