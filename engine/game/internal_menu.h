// The menu behind F10, the same in every rebuild (anvil re/menu.h): the settings while the game runs, and for testers a
// teleporter into every map of the game data. The original has none of this. The teleporter only shows when "cheats" is
// on, which only the launcher or roborumble.ini switch.
#pragma once
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/font.h"
#include "assets/pak.h"
#include "platform/window.h"
#include "re/menu.h"

namespace rr {

// A map of the game data, maps/<map>/<map>.map.
struct Level {
    std::string map;           // "a-01", "b-16", "dm3", "gameover"
    std::string name;          // as the menu shows it
    int side = 0, number = 0;  // of a mission with rules, number 0: the map alone, without robots
};
// The missions of the two campaigns first, then the other maps.
std::vector<Level> levels_of(const PakSet& paks);

// What the player has after a jump: the money and the purchases carried, those of a new campaign, or everything.
enum class Kit { kCarried, kFresh, kAll };

// Where the teleporter leads; no level: back to the main menu.
struct Jump {
    std::optional<Level> level;
    Kit kit = Kit::kCarried;
};

class InternalMenu {
public:
    // The settings are read and written through `store`, the ini file of the program. paks outlives the menu.
    InternalMenu(const PakSet& paks, re::menu::Store store, bool cheats);
    InternalMenu(const InternalMenu&) = delete;
    InternalMenu& operator=(const InternalMenu&) = delete;

    // True: the event was for this menu, the game does not get it.
    bool input(const Event& event);
    bool is_open() const { return menu_.is_open(); }
    // Reads the values anew, so that the next change does not write an old one back.
    void reload();
    // The 640x480 picture, see-through around the window.
    const Image& picture();
    bool changed() const { return dirty_; }
    // The jump chosen, once.
    std::optional<Jump> take_jump() { return std::exchange(jump_, std::nullopt); }
    // The selected row and its value, for the log.
    std::string selected() const;
    // The table of rows, for the check against the standard tabs.
    std::vector<re::menu::Entry> entries() const;

private:
    void open();
    // Whether the row that waits for its new key takes this one: the key of the menu is an F key.
    bool binds_here(int key) const;
    re::menu::Canvas canvas(Image* out) const;

    re::menu::Store store_;
    Font text_, bright_;
    Image cursor_;
    std::vector<Level> levels_;       // empty without cheats
    std::vector<const char*> names_;  // of levels_
    re::menu::Menu menu_;
    std::optional<Jump> jump_;
    Image picture_;
    bool dirty_ = true;
    int x_ = 320, y_ = 240;
    int held_ = 0;          // the key that opened or left the menu, until it comes up: held down it repeats
    bool clicked_ = false;  // the button went down on the menu: its release is ours too
};

}  // namespace rr
