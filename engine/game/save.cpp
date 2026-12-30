#include "game/save.h"

#include <cstdlib>
#include <sstream>

#include "re/file.h"

namespace rr {
namespace {

constexpr int kMostMoney = 1000000000;  // far above what a campaign pays, and still safe to add to
constexpr const char* kHead = "re-roborumble save 1";

std::string path_of(const std::string& folder, int slot) {
    return folder + "/rr-save" + std::to_string(slot) + ".txt";
}

}  // namespace

std::optional<SaveGame> read_save(const std::string& folder, int slot) {
    if (folder.empty()) return {};
    std::string text;
    if (!re::read_file(re::native_path(path_of(folder, slot)), &text)) return {};
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line != kHead) return {};
    SaveGame save;
    bool complete = false;
    while (std::getline(in, line)) {
        if (line == "end") complete = true;
        const size_t equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
        if (key == "name")
            save.name = value;
        else if (key == "side")
            save.side = std::atoi(value.c_str()) != 0;
        else if (key == "money")
            save.money = std::atoi(value.c_str());
        else
            save.variables[key] = std::atoi(value.c_str());
    }
    if (save.money < -kMostMoney || save.money > kMostMoney) return {};
    if (!complete || save.variables["CURRENT_LEVEL"] < 1) return {};
    return save;
}

bool write_save(const std::string& folder, int slot, const SaveGame& save) {
    if (folder.empty()) return false;
    std::ostringstream out;
    out << kHead << "\nname=" << save.name << "\nside=" << save.side << "\nmoney=" << save.money << "\n";
    for (const auto& [name, value] : save.variables) out << name << "=" << value << "\n";
    out << "end\n";
    return re::write_file(re::native_path(path_of(folder, slot)), out.str());
}

}  // namespace rr
