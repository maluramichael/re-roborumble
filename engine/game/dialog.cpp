#include "game/dialog.h"

#include <cstdlib>
#include <cstring>
#include <sstream>
#include <utility>

namespace rr {
namespace {

std::vector<std::string> words(const std::string& line) {
    std::istringstream in(line);
    std::vector<std::string> out;
    for (std::string word; in >> word;) out.push_back(word);
    return out;
}

// "Volume #sound_fx_volume" -> "Volume" and the setting "sound_fx_volume"
std::string without_setting(std::string line, std::string& setting) {
    const size_t at = line.rfind(" #");
    if (at != std::string::npos && at + 2 < line.size() && line[at + 2] >= 'a' && line[at + 2] <= 'z') {
        setting = line.substr(at + 2);
        line.erase(at);
    }
    return line;
}

void add_text(Choice& choice, const std::string& line) {
    size_t from = 0;
    for (size_t at; (at = line.find('@', from)) != std::string::npos; from = at + 1)
        choice.lines.push_back(line.substr(from, at - from));
    choice.lines.push_back(without_setting(line.substr(from), choice.setting));
}

void trim_blank_lines(DialogFile& file) {
    for (auto& node : file.nodes)
        for (Choice& choice : node.second.choices)
            while (!choice.lines.empty() && choice.lines.back().find_first_not_of(' ') == std::string::npos)
                choice.lines.pop_back();
}

}  // namespace

DialogFile parse_dialog(const std::string& text) {
    DialogFile file;
    Node* node = nullptr;
    bool in_entry = false;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t indent = line.find_first_not_of(" \t");
        if (indent == std::string::npos) {
            if (in_entry) node->choices.back().lines.emplace_back();
            continue;
        }
        if (line[indent] == ':') {
            const std::vector<std::string> label = words(line.substr(indent + 1));
            if (label.empty()) continue;
            node = &file.nodes[label[0]];
            if (file.first.empty()) file.first = label[0];
            in_entry = false;
        } else if (!node) {
            continue;
        } else if (line.compare(indent, 2, ">>") == 0) {
            const std::vector<std::string> target = words(line.substr(indent + 2));
            node->choices.push_back({target.empty() ? std::string() : target[0], {}});
            in_entry = true;
        } else if (indent >= 4 && in_entry) {
            add_text(node->choices.back(), line.substr(4));
        } else {
            in_entry = false;
            const std::string command = line.substr(indent);
            const std::vector<std::string> parts = words(command);
            if (parts.empty()) continue;  // white space other than blanks and tabs
            if (parts[0] == "YOU")
                node->you = true;
            else if (parts[0] != "TALKER" && parts[0] != "SWITCH")
                node->commands.push_back(command);
        }
    }
    trim_blank_lines(file);
    return file;
}

std::vector<IntroLine> parse_intro(const std::string& text) {
    static const std::pair<const char*, IntroLine::Who> kWho[] = {{"president_text ", IntroLine::Who::kPresident},
                                                                  {"side_a_text ", IntroLine::Who::kSideA},
                                                                  {"side_b_text ", IntroLine::Who::kSideB}};
    std::vector<IntroLine> out;
    bool goes_on = false;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!goes_on) {
            size_t skip = 0;
            for (const auto& [command, who] : kWho)
                if (line.rfind(command, 0) == 0) {
                    out.push_back({who, {}});
                    skip = std::strlen(command);
                }
            if (!skip) continue;
            line.erase(0, skip);
        }
        goes_on = !line.empty() && line.back() == '\\';
        if (goes_on) line.pop_back();
        out.back().lines.push_back(line);
    }
    return out;
}

Dialog::Dialog(DialogFile character, DialogFile common)
    : character_(std::move(character)), common_(std::move(common)) {}

Talk Dialog::run(const std::string& start, Variables& variables, bool in_mission) const {
    Talk talk;
    std::string label = start;
    for (int jumps = 0; jumps < 32; ++jumps) {  // a script that only jumps ends here
        if (in_mission && label == "do_menu") label = "do_menu_in_game";
        const Node* node = nullptr;
        for (const DialogFile* file : {&character_, &common_}) {
            const auto it = file->nodes.find(label);
            if (it != file->nodes.end()) {
                node = &it->second;
                break;
            }
        }
        if (!node) {
            talk.missing = label;
            return talk;
        }
        std::string next;
        for (const std::string& command : node->commands) {
            const std::vector<std::string> w = words(command);
            if (w[0] == "GOTO" && w.size() == 2) {
                next = w[1];
            } else if (w[0] == "IF" && w.size() >= 6 && w[4] == "THEN") {
                const int value = variables[w[1]], other = std::atoi(w[3].c_str());
                const bool yes = w[2] == "=" ? value == other : w[2] == ">" ? value > other : value < other;
                if (yes)
                    next = w[5];
                else if (w.size() == 8 && w[6] == "ELSE")
                    next = w[7];
            } else if (w[0] == "SETVARIABLE" && w.size() == 3) {
                variables[w[1]] = std::atoi(w[2].c_str());
            } else if (w[0] == "QUESTION") {
                Choice caption;
                add_text(caption, command.size() > 9 ? command.substr(9) : std::string());
                talk.caption = std::move(caption.lines);
            } else if (w[0] != "CLOSEWINDOW") {  // closing is what an empty node does anyway
                talk.unbuilt.push_back(w[0]);
            }
            if (!next.empty()) break;
        }
        if (!next.empty()) {
            label = next;
            continue;
        }
        talk.shown = !node->choices.empty();
        talk.you = node->you;
        talk.choices = node->choices;
        return talk;
    }
    talk.missing = label;
    return talk;
}

}  // namespace rr
