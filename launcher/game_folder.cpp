#include "game_folder.h"

#include "assets/pak.h"
#include "re/launcher/system.h"

namespace rr {

std::string game_folder_error(const std::string& folder) {
    if (!find_pak_folder(folder).empty()) return {};
    return "No Robo Rumble data here: choose the folder with DATA or PAK in it (PAK\\BKG.PAK).";
}

std::vector<std::string> game_folder_candidates() {
    return {re::launcher::setup_entry(kInstallName, kInstallGameValue),
            re::launcher::gog_path("1947156754")};  // Robo Rumble at GOG
}

}  // namespace rr
