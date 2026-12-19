// Helpers for the text files of the game: lines ending in CR LF, names without regard to case.
#pragma once
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace rr {

inline std::string trimmed(const std::string& s) {
    const size_t from = s.find_first_not_of(" \t\r\n");
    return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(" \t\r\n") - from + 1);
}

// The lines that say something, without the spaces around them.
inline std::vector<std::string> text_lines(const std::vector<uint8_t>& data) {
    std::istringstream in(std::string(data.begin(), data.end()));
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) {
        line = trimmed(line);
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

inline std::vector<std::string> split(const std::string& line, char separator) {
    std::istringstream in(line);
    std::vector<std::string> fields;
    for (std::string field; std::getline(in, field, separator);) fields.push_back(trimmed(field));
    return fields;
}

// The "name=value" lines of an .ini by name, the first one counts. With a section only the lines below "[section]".
// Comments after a value stay on it.
inline std::map<std::string, std::string> ini_values(const std::vector<uint8_t>& data,
                                                     const std::string& section = {}) {
    std::map<std::string, std::string> values;
    bool inside = section.empty();
    for (const std::string& line : text_lines(data)) {
        if (line.front() == '[' && !section.empty()) inside = line.rfind('[' + section + ']', 0) == 0;
        const size_t equals = line.find('=');
        if (inside && equals != std::string::npos)
            values.emplace(trimmed(line.substr(0, equals)), trimmed(line.substr(equals + 1)));
    }
    return values;
}

// "304=Zuom IV" of lang.ini, in code page 1252; empty without that line. ini starts with a line break.
inline std::string lang_text(const std::string& ini, int number) {
    const std::string key = "\n" + std::to_string(number) + "=";
    const size_t at = ini.find(key);
    if (at == std::string::npos) return {};
    const size_t from = at + key.size();
    return ini.substr(from, ini.find_first_of("\r\n", from) - from);
}

inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    return s;
}

}  // namespace rr
