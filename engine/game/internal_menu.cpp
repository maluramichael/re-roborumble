#include "game/internal_menu.h"

#include <algorithm>
#include <cstdlib>
#include <map>

#include "assets/picture.h"
#include "game/option_values.h"
#include "re/vk.h"

namespace rr {
namespace {

using re::menu::Entry;
using re::menu::Kind;
using re::menu::Nav;

constexpr int kMissions = 16;
constexpr re::menu::Style kStyle{{0, 0, 640, 480}, 460, 24, 14, 0};
constexpr int kBaseline = 17;  // below the top of a line, for the font of the talks
constexpr uint32_t kPanel = 0xFF101820, kBorder = 0xFF8C8C8C;

constexpr const char* kSides[] = {"0", "1", "2"};  // last_side of roborumble.ini
constexpr const char* kRenderers[] = {"auto", "d3d9", "gdi"};
constexpr const char* kKits[] = {"as carried", "as in a new game", "everything"};

constexpr SoundSettings kSound;
constexpr CameraSpeeds kCamera;

std::string label_of(std::string_view id) {
    static const std::map<std::string, std::string, std::less<>> kLabels = {{"0", "ask"},
                                                                            {"1", "Red Star"},
                                                                            {"2", "Terraflux"},
                                                                            {"d3d9", "Direct3D 9"},
                                                                            {"gdi", "software"},
                                                                            {"auto", "automatic"},
                                                                            {"last_side", "Side at the start"},
                                                                            {"skip_intro", "Skip logos and intro"},
                                                                            {"renderer", "Renderer"},
                                                                            {"menu_key", "Key of this menu, F"},
                                                                            {"music_volume", "Music volume"},
                                                                            {"sound_volume", "Sound volume"},
                                                                            {"reverse_stereo", "Swap left and right"},
                                                                            {"scroll_speed", "Scroll speed"},
                                                                            {"rotate_speed", "Turning speed"},
                                                                            {"zoom_speed", "Zoom speed"},
                                                                            {"level", "Mission or map"},
                                                                            {"kit", "What you have"},
                                                                            {"go", "Go there"},
                                                                            {"home", "Back to the main menu"}};
    const auto found = kLabels.find(id);
    return found != kLabels.end() ? found->second : std::string(id);
}

void fill(Image& to, int x, int y, int w, int h, uint32_t colour) {
    for (int row = std::max(y, 0); row < std::min(y + h, to.height); ++row)
        for (int column = std::max(x, 0); column < std::min(x + w, to.width); ++column)
            to.pixels[static_cast<size_t>(row) * to.width + column] = colour;
}

}  // namespace

std::vector<Level> levels_of(const PakSet& paks) {
    std::vector<Level> red, terra, other;
    for (const std::string& name : paks.names()) {
        // maps/<map>/<map>.map; a copy of another map in a folder of its own (a-10/a-09) is none.
        if (name.rfind("maps/", 0) != 0) continue;
        const size_t slash = name.find('/', 5);
        if (slash == std::string::npos) continue;
        const std::string map = name.substr(5, slash - 5);
        if (name != "maps/" + map + "/" + map + ".map") continue;
        const bool campaign = map.size() == 4 && (map[0] == 'a' || map[0] == 'b') && map[1] == '-';
        const int number = campaign ? std::atoi(map.c_str() + 2) : 0;
        if (number < 1 || number > kMissions)
            other.push_back({map, "Map " + map + " (map only)", 0, 0});
        else if (map[0] == 'a')
            red.push_back({map, "Red Star " + std::to_string(number), 0, number});
        else
            // Terraflux has no rules yet: its maps are shown without robots.
            terra.push_back({map, "Terraflux " + std::to_string(number) + " (map only)", 1, 0});
    }
    red.insert(red.end(), terra.begin(), terra.end());
    red.insert(red.end(), other.begin(), other.end());
    return red;
}

InternalMenu::InternalMenu(const PakSet& paks, re::menu::Store store, bool cheats)
    : store_(std::move(store)),
      text_(paks.read("eusml1.pcx"), paks.read("eusml1.fnt")),
      bright_(paks.read("eusml2.pcx"), paks.read("eusml2.fnt")),
      cursor_(decode_pcx(paks.read("effect/mouse.pcx"))),
      levels_(cheats ? levels_of(paks) : std::vector<Level>()),
      menu_({}, {}) {
    make_transparent(cursor_, 0);
    for (const Level& level : levels_) names_.push_back(level.name.c_str());
    re::menu::Hooks hooks;
    hooks.label = label_of;
    hooks.changed = [this](const char*, int) { menu_.save(store_); };
    hooks.act = [this](const char* id) {
        Jump jump;
        jump.kit = static_cast<Kit>(menu_.value("kit"));
        if (std::string_view(id) == "go") jump.level = levels_[static_cast<size_t>(menu_.value("level"))];
        jump_ = jump;
        menu_.close();
    };
    hooks.hint = [](std::string_view id) -> std::string {
        if (id == "last_side" || id == "skip_intro" || id == "renderer") return "Counts from the next start.";
        if (id == "reverse_stereo") return "The original has left and right swapped.";
        return {};
    };
    menu_ = re::menu::Menu(entries(), std::move(hooks));
    menu_.set_developer(!levels_.empty());
    menu_.load(store_);  // the key that opens it may be another one
}

std::vector<Entry> InternalMenu::entries() const {
    std::vector<Entry> out = {
        {"last_side", "Game", Kind::Choice, "", "last_side", 0, 0, 2, 1, kSides},
        {"skip_intro", "Game", Kind::Toggle, "", "skip_intro", 1},
        {"renderer", "Game", Kind::Choice, "", "renderer", 0, 0, 2, 1, kRenderers},
        {"menu_key", "Game", Kind::Number, "", "menu_key", 10, 1, 12, 1},
        {"music_volume", "Game", Kind::Number, "", "music_volume", kSound.music, 0, 100, 5},
        {"sound_volume", "Game", Kind::Number, "", "sound_volume", kSound.effects, 0, 100, 5},
        {"reverse_stereo", "Game", Kind::Toggle, "", "reverse_stereo", kSound.reverse_stereo},
        {"scroll_speed", "Game", Kind::Number, "", "scroll_speed", kCamera.scroll, 0, 100, 5},
        {"rotate_speed", "Game", Kind::Number, "", "rotate_speed", kCamera.rotate, 0, 100, 5},
        {"zoom_speed", "Game", Kind::Number, "", "zoom_speed", kCamera.zoom, 0, 100, 5},
    };
    if (names_.empty()) return out;
    const auto cheat = [&](const char* id, Kind kind, int max, const char* const* names) {
        Entry entry{id, "Teleporter", kind, nullptr, nullptr, 0, 0, max, 1, names};
        entry.developer = true;
        out.push_back(entry);
    };
    cheat("level", Kind::Choice, static_cast<int>(names_.size()) - 1, names_.data());
    cheat("kit", Kind::Choice, static_cast<int>(std::size(kKits)) - 1, kKits);
    cheat("go", Kind::Action, 0, nullptr);
    cheat("home", Kind::Action, 0, nullptr);
    return out;
}

void InternalMenu::open() {
    menu_.load(store_);
    menu_.open();
}

bool InternalMenu::input(const Event& event) {
    using Type = Event::Type;
    switch (event.type) {
        case Type::kKeyUp:
            if (event.key == held_) {
                held_ = 0;
                return true;
            }
            return is_open();
        case Type::kBlur:
            held_ = 0;
            clicked_ = false;
            return false;  // the game lets go of its keys too
        case Type::kMove:
            x_ = event.x;
            y_ = event.y;
            if (!is_open()) return false;
            break;
        case Type::kRelease:
            return std::exchange(clicked_, false) || is_open();
        case Type::kRightRelease:
            return is_open();
        case Type::kKey: {
            if (held_ && event.key == held_) return true;
            const bool toggles = event.key == re::kVkF1 - 1 + menu_.value("menu_key");
            if (!is_open()) {
                if (!toggles) return false;
                held_ = event.key;
                open();
                dirty_ = true;
                return true;
            }
            static const std::map<int, Nav> kKeys = {{re::kVkUp, Nav::Up},          {re::kVkDown, Nav::Down},
                                                     {re::kVkLeft, Nav::Left},      {re::kVkRight, Nav::Right},
                                                     {re::kVkPrior, Nav::PrevTab},  {re::kVkNext, Nav::NextTab},
                                                     {re::kVkTab, Nav::NextTab},    {re::kVkReturn, Nav::Activate},
                                                     {re::kVkSpace, Nav::Activate}, {re::kVkEscape, Nav::Back}};
            const auto found = kKeys.find(event.key);
            if (toggles)
                menu_.close();
            else if (found != kKeys.end())
                menu_.nav(found->second);
            else if (event.key == re::kVkBack)
                menu_.backspace();
            // What activates or leaves must not reach the game while it is held.
            if (toggles || event.key == re::kVkReturn || event.key == re::kVkSpace || event.key == re::kVkEscape)
                held_ = event.key;
            dirty_ = true;
            return true;
        }
        case Type::kChar:
            if (!is_open()) return false;
            menu_.type(static_cast<char>(event.key));
            dirty_ = true;
            return true;
        case Type::kClick:
        case Type::kRightClick:
            if (!is_open()) return false;
            x_ = event.x;
            y_ = event.y;
            clicked_ = event.type == Type::kClick;
            break;
    }
    // The pointer and its buttons: a click takes a tab or a row, the right button steps a value back.
    const re::menu::Hit at = re::menu::hit(menu_.layout(canvas(nullptr), kStyle), x_, y_);
    const bool click = event.type == Type::kClick, back = event.type == Type::kRightClick;
    if (at.area == re::menu::Hit::Area::Tab && click) menu_.select(at.index, 0);
    if (at.area == re::menu::Hit::Area::Row && menu_.select(menu_.tab(), at.index) && (click || back))
        menu_.nav(click ? Nav::Activate : Nav::Left);
    dirty_ = true;
    // The pointer stays known to the game, which draws it again once the menu is gone.
    return event.type != Type::kMove;
}

re::menu::Canvas InternalMenu::canvas(Image* out) const {
    re::menu::Canvas canvas;
    canvas.text_width = [this](const std::string& text) { return text_.width(text); };
    if (!out) return canvas;
    canvas.fill = [out](int x, int y, int w, int h, std::uint32_t) {
        fill(*out, x - 1, y - 1, w + 2, h + 2, kBorder);
        fill(*out, x, y, w, h, kPanel);
    };
    canvas.text = [this, out](int x, int y, const std::string& text, std::uint32_t colour) {
        // The fonts of the game have their own colours: the bright one for the chosen tab and row.
        const bool chosen = colour == 0xFFFFFFFFu || colour == 0xFFFFFF60u;
        (chosen ? bright_ : text_).draw(*out, x, y + kBaseline, text, true, colour == 0xFF606060u);
    };
    return canvas;
}

const Image& InternalMenu::picture() {
    if (!dirty_) return picture_;
    dirty_ = false;
    picture_.width = 640;
    picture_.height = 480;
    picture_.pixels.assign(static_cast<size_t>(640) * 480, 0);
    if (!is_open()) return picture_;
    menu_.draw(canvas(&picture_), kStyle);
    for (int row = 0; row < cursor_.height; ++row)
        for (int column = 0; column < cursor_.width; ++column) {
            const uint32_t pixel = cursor_.pixels[static_cast<size_t>(row) * cursor_.width + column];
            if (pixel >> 24 && x_ >= 0 && y_ >= 0) fill(picture_, x_ - 2 + column, y_ - 2 + row, 1, 1, pixel);
        }
    return picture_;
}

std::string InternalMenu::selected() const {
    const std::vector<const Entry*> rows = menu_.rows();
    if (!is_open() || rows.empty()) return "closed";
    const Entry& entry = *rows[static_cast<size_t>(menu_.row())];
    const std::string shown = menu_.shown(entry);
    return std::string(entry.tab) + " " + entry.id + (shown.empty() ? "" : " " + shown);
}

}  // namespace rr
