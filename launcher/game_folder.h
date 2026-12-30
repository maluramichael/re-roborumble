#pragma once
// Where the player's copy of Robo Rumble is: one set of rules for the launcher and the setup.
#include <string>
#include <vector>

namespace rr {

// The name of the installed program, the key of its Apps entry and the value in it that keeps the game folder.
inline constexpr char kInstallName[] = "re-roborumble";
inline constexpr char kInstallGameValue[] = "GameDir";

// Empty if the folder holds the game data (CD layout, installed game or GOG), else a sentence that says what to choose.
std::string game_folder_error(const std::string& folder);

// Where a copy may be: the folder the setup was given, then GOG's. Empty entries where there is none.
std::vector<std::string> game_folder_candidates();

}  // namespace rr
