#include "game/internal_menu.h"

#include <algorithm>
#include <cstdlib>
#include <map>

#include "assets/picture.h"
#include "game/option_values.h"
#include "gfx/renderer.h"
#include "re/key_names.h"
#include "re/menu_standard.h"
#include "re/perf.h"
#include "re/settings_keys.h"
#include "re/vk.h"

namespace rr {
namespace {

using re::menu::Entry;
using re::menu::Kind;
using re::menu::Nav;
namespace settings = re::settings;

constexpr int kMissions = 16;
constexpr re::menu::Style kStyle{{0, 0, 640, 480}, 460, 24, 14, 0};
constexpr int kBaseline = 17;  // below the top of a line, for the font of the talks
constexpr uint32_t kPanel = 0xFF101820, kBorder = 0xFF8C8C8C;

constexpr const char* kSides[] = {"0", "1", "2"};  // last_side of roborumble.ini
constexpr const char* kRenderers[] = {"auto", kCardName, "gdi"};
constexpr int kLastSize = static_cast<int>(std::size(kWindowSizes)) - 1;
constexpr const char* kKits[] = {"as carried", "as in a new game", "everything"};

constexpr SoundSettings kSound;
constexpr CameraSpeeds kCamera;

std::string label_of(std::string_view id) {
    static const std::map<std::string, std::string, std::less<>> kLabels = {
        {"0", "ask"},
        {"1", "Red Star"},
        {"2", "Terraflux"},
        {kCardName, kCardLabel},
        {"gdi", "software"},
        {"auto", "automatic"},
        {"last_side", "Side"},
        {"skip_intro", "Skip the intro"},
        {"renderer", "Renderer"},
        {"windowed", "window"},
        {"borderless", "full screen"},
        {"window", "Window mode"},
        {"size", "Window size"},
        {"wide_view", "Fill the screen in missions"},
        {"blur", "blurred picture"},
        {"black", "black"},
        {"borders", "Borders"},
        {"menu_key", "Menu key"},
        {"music_volume", "Music"},
        {"sfx_volume", "Effects"},
        {"reverse_stereo", "Swap left and right"},
        {"texture_filter", "Smooth textures"},
        {"mipmaps", "Mip-maps"},
        {"robot_shadows", "Shadows of robots"},
        {"gamma", "Gamma"},
        {"scroll_speed", "Scroll speed"},
        {"rotate_speed", "Turning speed"},
        {"zoom_speed", "Zoom speed"},
        {"level", "Mission or map"},
        {"kit", "What you have"},
        {"go", "Go there"},
        {"home", "Back to the main menu"},
        {"modern_controls", "Modern controls"},
        {"key_up", "Move the view up"},
        {"key_left", "Move the view left"},
        {"key_down", "Move the view down"},
        {"key_right", "Move the view right"},
        {"key_attack_move", "Attack-move"},
        {"key_screenshot", "Screenshot"},
        {"performance_display", "Performance display"},
        {"performance_corner", "Corner of the display"},
        {"top_left", "top left"},
        {"top_right", "top right"},
        {"bottom_left", "bottom left"},
        {"bottom_right", "bottom right"}};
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
            terra.push_back({map, "Terraflux " + std::to_string(number), 1, number});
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
    hooks.key_name = [](int vk) { return std::string(re::key_name(vk)); };
    hooks.key_code = [](std::string_view name) {
        const int vk = re::key_from_name(name);
        return bindable(vk) ? vk : -1;
    };
    hooks.act = [this](const char* id) {
        Jump jump;
        jump.kit = static_cast<Kit>(menu_.value("kit"));
        if (std::string_view(id) == "go") jump.level = levels_[static_cast<size_t>(menu_.value("level"))];
        jump_ = jump;
        menu_.close();
    };
    hooks.hint = [](std::string_view id) -> std::string {
        if (id == "last_side" || id == "skip_intro" || id == "renderer") return "Counts from the next start.";
        if (id == settings::kWindowKey) return "Alt+Enter switches too.";
        if (id == "wide_view") return "Off: the 4:3 picture of the original.";
        if (id == "borders") return "What stands beside menus, talks, films and the build screen.";
        if (id == "texture_filter") return "F in a mission. The 3D version of the original had it on.";
        if (id == "mipmaps") return "M in a mission. The 3D version of the original had them on.";
        if (id == "robot_shadows") return "S in a mission. The 3D version of the original had them on.";
        if (id == "gamma") return "25 changes nothing, more is brighter.";
        if (id == "performance_display") return "Frames per second and frame time. Ctrl+F11 switches it too.";
        if (id == "reverse_stereo") return "The original has left and right swapped.";
        if (id == "modern_controls") return "Right button orders, wheel zooms, middle button turns.";
        if (id.rfind("key_", 0) == 0) return "Enter or a click, then the new key: A to Z, 0 to 9, F1 to F12.";
        if (id == settings::kMenuKeyKey) return "Enter or a click, then F1 to F12.";
        return {};
    };
    menu_ = re::menu::Menu(entries(), std::move(hooks));
    menu_.set_developer(!levels_.empty());
    menu_.load(store_);  // the key that opens it may be another one
}

std::vector<Entry> InternalMenu::entries() const {
    using re::menu::kTabControls, re::menu::kTabGame, re::menu::kTabPicture, re::menu::kTabSound;
    std::vector<Entry> out = {
        {"last_side", kTabGame, Kind::Choice, "", "last_side", 0, 0, 2, 1, kSides},
        re::menu::skip_intro_entry(""),
        {"scroll_speed", kTabGame, Kind::Number, "", "scroll_speed", kCamera.scroll, 0, 100, 5},
        {"rotate_speed", kTabGame, Kind::Number, "", "rotate_speed", kCamera.rotate, 0, 100, 5},
        {"zoom_speed", kTabGame, Kind::Number, "", "zoom_speed", kCamera.zoom, 0, 100, 5},
    };

    // The shared rows without integer_scale, which this game has not.
    const std::vector<Entry> shared = re::menu::window_entries("", false);
    const auto shared_row = [&](std::string_view id) {
        return *std::find_if(shared.begin(), shared.end(), [id](const Entry& entry) { return entry.id == id; });
    };
    Entry window = shared_row(settings::kWindowKey);
    window.def = 0;  // a window, not borderless as in the other games
    const PictureOptions picture;
    out.push_back(
        {settings::kRendererKey, kTabPicture, Kind::Choice, "", settings::kRendererKey, 0, 0, 2, 1, kRenderers});
    out.push_back(window);
    out.push_back({kSizeRow, kTabPicture, Kind::Choice, "", kSizeRow, 0, 0, kLastSize, 1, kWindowSizes});
    out.push_back({"wide_view", kTabPicture, Kind::Toggle, "", "wide_view", 1});
    out.push_back(shared_row(settings::kBordersKey));
    out.push_back({"texture_filter", kTabPicture, Kind::Toggle, "", "texture_filter", picture.filter});
    out.push_back({"mipmaps", kTabPicture, Kind::Toggle, "", "mipmaps", picture.mipmaps});
    out.push_back({"robot_shadows", kTabPicture, Kind::Toggle, "", "robot_shadows", picture.shadows});
    out.push_back({"gamma", kTabPicture, Kind::Number, "", "gamma", picture.gamma, 0, 100, 5});
    const std::vector<Entry> performance = re::perf::menu_entries(kTabPicture, "");
    out.insert(out.end(), performance.begin(), performance.end());

    std::vector<Entry> volumes = re::menu::volume_entries("", {"music", "sfx"});
    volumes[0].def = kSound.music;
    volumes[1].def = kSound.effects;
    out.insert(out.end(), volumes.begin(), volumes.end());
    out.push_back({"reverse_stereo", kTabSound, Kind::Toggle, "", "reverse_stereo", kSound.reverse_stereo});

    const ModernControls modern;
    out.push_back(re::menu::menu_key_entry(""));
    out.push_back({"modern_controls", kTabControls, Kind::Toggle, "", "modern_controls", 0});
    out.push_back({"key_up", kTabControls, Kind::Key, "", "key_up", modern.up});
    out.push_back({"key_left", kTabControls, Kind::Key, "", "key_left", modern.left});
    out.push_back({"key_down", kTabControls, Kind::Key, "", "key_down", modern.down});
    out.push_back({"key_right", kTabControls, Kind::Key, "", "key_right", modern.right});
    out.push_back({"key_attack_move", kTabControls, Kind::Key, "", "key_attack_move", modern.attack_move});
    out.push_back({"key_screenshot", kTabControls, Kind::Key, "", "key_screenshot", modern.screenshot});

    if (names_.empty()) return out;
    const auto cheat = [&](const char* id, Kind kind, int max, const char* const* names) {
        Entry entry{id, re::menu::kTabCheats, kind, nullptr, nullptr, 0, 0, max, 1, names};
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
    reload();
    menu_.open();
}

void InternalMenu::reload() {
    menu_.load(store_);
    dirty_ = true;
}

bool InternalMenu::binds_here(int key) const {
    const Entry& row = *menu_.rows()[static_cast<size_t>(menu_.row())];
    if (std::string_view(row.id) == settings::kMenuKeyKey) return key >= re::kVkF1 && key <= re::kVkF12;
    return bindable(key);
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
        case Type::kMiddleClick:
        case Type::kMiddleRelease:
        case Type::kWheel:
            return is_open();
        case Type::kKey: {
            if (held_ && event.key == held_) return true;
            const bool toggles = event.key == menu_.value(settings::kMenuKeyKey);
            // A row that waits for its new key takes the next one that can be bound; Esc gives up.
            if (is_open() && menu_.capturing()) {
                if (event.key == re::kVkEscape || toggles)
                    menu_.nav(Nav::Back);
                else if (binds_here(event.key))
                    menu_.capture(event.key);
                held_ = event.key;
                dirty_ = true;
                return true;
            }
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
