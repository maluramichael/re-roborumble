// Helpers for the text files of the game: lines ending in CR LF, names without regard to case.
#pragma once
#include <cstdint>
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

inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    return s;
}

}  // namespace rr
