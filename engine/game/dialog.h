// The talks of the game (*.dlg), which are also its menus. A file is a list of labels:
//   :label
//   TALKER | YOU | SWITCH          who speaks: the character, the player, nobody
//     >>target                     one entry per answer, its text indented by four spaces below it
//   GOTO x | IF var = n THEN x [ELSE y] | SETVARIABLE var n | QUESTION caption | other commands of the game
// '@' in a text is a line break, "#name" at the end of a line names a setting. Text stays in code page 1252.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

namespace rr {

struct Choice {
    std::string target;
    std::vector<std::string> lines;
    bool disabled = false;     // shown, stippled, and takes no click
    std::string setting = {};  // the "#name" at the end of its line: its value stands beside it
};

struct Node {
    bool you = false;  // the player answers
    std::vector<Choice> choices;
    std::vector<std::string> commands;
};

struct DialogFile {
    std::map<std::string, Node> nodes;
    std::string first;  // label the file starts with
};

DialogFile parse_dialog(const std::string& text);

// A sentence of the talk before a new campaign (intro.scr).
struct IntroLine {
    enum class Who { kPresident, kSideA, kSideB };
    Who who;
    std::vector<std::string> lines;
};

// Lines "president_text ..." and "side_a_text ..." go on while they end in a backslash; the other lines of the script
// only fade the picture in.
std::vector<IntroLine> parse_intro(const std::string& text);

// What a label leads to.
struct Talk {
    bool shown = false;  // false: nothing to say
    bool you = false;
    std::vector<Choice> choices;
    std::vector<std::string> caption;
    std::string missing;               // target without a label: an action of the engine
    std::vector<std::string> unbuilt;  // commands passed over on the way
};

// Variables of the campaign, shared by all talks. Unset ones are 0.
using Variables = std::map<std::string, int>;

class Dialog {
public:
    // Labels are looked up in the character's file first, then in common.dlg.
    Dialog(DialogFile character, DialogFile common);
    const std::string& first() const { return character_.first; }
    // In a mission the main menu is another one (rr_soft.exe 0x4cb284).
    Talk run(const std::string& label, Variables& variables, bool in_mission = false) const;

private:
    DialogFile character_, common_;
};

}  // namespace rr
