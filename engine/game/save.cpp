#include "game/save.h"

#include <cstdlib>
#include <fstream>

#include "platform/files.h"

namespace rr {
namespace {

constexpr int kMostMoney = 1000000000;  // far above what a campaign pays, and still safe to add to
constexpr const char* kHead = "re-roborumble save 1";

std::wstring path_of(const std::wstring& folder, int slot) {
    return folder + L"/rr-save" + std::to_wstring(slot) + L".txt";
}

}  // namespace

std::optional<SaveGame> read_save(const std::wstring& folder, int slot) {
    if (folder.empty()) return {};
    std::ifstream in(stream_name(path_of(folder, slot)), std::ios::binary);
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

bool write_save(const std::wstring& folder, int slot, const SaveGame& save) {
    if (folder.empty()) return false;
    const std::wstring path = path_of(folder, slot), next = path + L".new";
    {
        std::ofstream out(stream_name(next), std::ios::binary);
        out << kHead << "\nname=" << save.name << "\nside=" << save.side << "\nmoney=" << save.money << "\n";
        for (const auto& [name, value] : save.variables) out << name << "=" << value << "\n";
        out << "end\n";
        out.close();
        if (!out) return false;
    }
    return replace_file(next, path);
}

}  // namespace rr
