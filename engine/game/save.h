// The saved campaigns: the state between two missions, one file per slot. The original writes an encrypted save.N into
// the game folder; ours is a text file of its own name, so both can lie in one folder.
// ponytail: the original's files are not read; decode them if somebody wants to carry a campaign over.
#pragma once
#include <optional>
#include <string>

#include "game/dialog.h"

namespace rr {

constexpr int kSaveSlots = 9;  // the original lists slots 1 to 9

struct SaveGame {
    std::string name;  // code page 1252
    int side = 0, money = 0;
    Variables variables;  // of the talks, CURRENT_LEVEL among them
};

// folder\rr-save<slot>.txt. Empty if there is none or it does not read.
std::optional<SaveGame> read_save(const std::wstring& folder, int slot);
// Replaces the slot only once the new file is complete. False if it cannot be written.
bool write_save(const std::wstring& folder, int slot, const SaveGame& save);

}  // namespace rr
