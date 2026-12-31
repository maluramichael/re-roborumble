// All positions and sizes are those of the original, measured on its picture (docs/exploration.md).
#include "game/menu.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <utility>

#include "assets/picture.h"
#include "assets/text.h"
#include "game/save.h"
#include "re/vk.h"

namespace rr {
namespace {

constexpr int kRobo = 4, kRepresentative = 0, kAdvisor = 1, kSpy = 2, kProfessor = 3;
constexpr int kMissions = 16;
// The nine boosters in the order of lang.ini (732..740) and their prices of the professor (0x4cb054).
constexpr int kBoosterPrices[] = {1000000, 1000000, 1000000, 1000000, 1000000, 1000000, 15000000, 10000000, 10000000};
// The base upgrades (770..777, 0x4cb0f4) and the secret inventions (0x4cb0b4).
constexpr int kUpgradePrices[] = {3500000, 5000000, 4000000, 7000000, 2000000, 4000000, 5500000, 3000000};
constexpr int kInventionPrices[] = {9000000, 9000000, 4000000};

// The lines of a text of lang.ini, split at '@'; one at the end gives no empty line.
std::vector<std::string> at_lines(const std::string& text) {
    std::vector<std::string> lines(1);
    for (const char c : text)
        if (c == '@')
            lines.emplace_back();
        else
            lines.back() += c;
    if (lines.size() > 1 && lines.back().empty()) lines.pop_back();
    return lines;
}

constexpr int kCamouflage = 6, kMaxWeapon = 7, kMaxDefense = 8;
constexpr int kCamouflageLevel = 15;  // the professor sells it from this mission on
// What the two maximum boosters are made of: fire power, range, fire rate; speed, turning, shield.
constexpr unsigned kWeaponParts = 1u << 2 | 1u << 3 | 1u << 4, kDefenseParts = 1u << 0 | 1u << 1 | 1u << 5;
constexpr int kBackspace = 8;
constexpr size_t kNameLength = 24;
constexpr int kNameDelayMs = 800;  // talker_desc_timeout in adjust.ini
constexpr const char* kClickSound = "wav/menu1.wav";
constexpr const char* kBannerSound = "wav/window.wav";
// Top left of the preview window.
constexpr int kPreviewX = 271, kPreviewY = 73;
// The portraits of the two leaders on the picture of the choice: left, top, right, bottom. Our guess at where the
// original takes a click; it names the side under the mouse.
constexpr int kLeaders[2][4] = {{416, 42, 640, 236}, {430, 258, 625, 466}};
constexpr int kPitch = 19;  // lines of a talk; its bubble counts 20 per line

struct Character {
    const char* file;
    int x, y, width, height;  // its button and the frame around the chosen one
};
// In the order of their names in lang.ini (300..304 Red Star, 310..314 Terraflux).
constexpr Character kCharacters[] = {
    {"pres", 93, 404, 46, 66},    {"advsr", 154, 404, 46, 66}, {"spy", 214, 403, 47, 67},
    {"proffs", 274, 403, 47, 67}, {"robo", 337, 405, 47, 66},
};

std::string text_of(const std::vector<uint8_t>& data) {
    return {data.begin(), data.end()};
}

// The colour as the 16 bit screen of the original shows it.
uint32_t screen_colour(int r, int g, int b) {
    r &= 0xF8;
    g &= 0xFC;
    b &= 0xF8;
    return 0xFF000000u | static_cast<uint32_t>((r | r >> 5) << 16 | (g | g >> 6) << 8 | (b | b >> 5));
}

void put(Image& to, int x, int y, uint32_t colour) {
    if (x >= 0 && y >= 0 && x < to.width && y < to.height) to.pixels[static_cast<size_t>(y) * to.width + x] = colour;
}

void outline(Image& to, int x, int y, int width, int height, uint32_t colour) {
    for (int column = x; column < x + width; ++column) {
        put(to, column, y, colour);
        put(to, column, y + height - 1, colour);
    }
    for (int row = y; row < y + height; ++row) {
        put(to, x, row, colour);
        put(to, x + width - 1, row, colour);
    }
}

// Yellow of the frame: it swells and fades three times a second.
int pulse(int milliseconds) {
    return 132 + static_cast<int>(std::lround(32 * std::sin(milliseconds % 333 * 6.2831853 / 333)));
}

// Pixels with alpha 0 stay away.
void blit(Image& to, const Image& from, int x, int y) {
    for (int row = 0; row < from.height; ++row)
        for (int column = 0; column < from.width; ++column) {
            const uint32_t pixel = from.pixels[static_cast<size_t>(row) * from.width + column];
            if (pixel >> 24) put(to, x + column, y + row, pixel);
        }
}

}  // namespace

Image Menu::load(const std::string& name) const {
    const std::vector<uint8_t> data = paks_.read(name);
    return name.compare(name.size() - 4, 4, ".tga") == 0 ? decode_tga(data) : decode_pcx(data);
}

Menu::Menu(const PakSet& paks, std::string save_folder, int last_side)
    : paks_(paks),
      text_(paks.read("eusml1.pcx"), paks.read("eusml1.fnt")),
      bright_(paks.read("eusml2.pcx"), paks.read("eusml2.fnt")),
      red_(paks.read("eusml3.pcx"), paks.read("eusml3.fnt")),
      big_(paks.read("bigfont.pcx"), paks.read("bigfont.fnt")),
      save_folder_(std::move(save_folder)) {
    intro_background_ = load("intro/prestalk.tga");
    choice_background_ = load("intro/cyl.tga");
    background_ = load("briefing/bg.tga");
    cursor_ = load("effect/mouse.pcx");
    make_transparent(cursor_, 0);
    bullet_ = load("effect/ar_rgt.pcx");
    make_transparent(bullet_, bullet_.pixels.front() & 0xFFFFFF);
    lang_ = "\n" + text_of(paks.read("lang.ini"));
    intro_ = parse_intro(text_of(paks.read("intro.scr")));
    if (intro_.empty()) throw std::runtime_error("intro.scr: nothing is said");
    last_side_ = last_side == 1 || last_side == 2 ? last_side : 0;
    load_side(last_side_ == 2 ? 1 : 0);
    new_campaign();
    if (last_side_) {
        // As the original: straight to the answers of the robot, without its greeting.
        screen_ = Screen::kTalk;
        character_ = kRobo;
        say("do_menu");
    }
}

void Menu::load_side(int side) {
    side_ = side;
    const std::string folder = side == 0 ? "briefing/a/" : "briefing/b/";
    const DialogFile common = parse_dialog(text_of(paks_.read("common.dlg")));
    leader_ = load(folder + "leader.tga");
    make_transparent(leader_, 0x00FF00);  // Terraflux's has a green back
    portraits_.clear();
    buttons_off_.clear();
    buttons_on_.clear();
    names_.clear();
    dialogs_.clear();
    for (int i = 0; i <= kRobo; ++i) {
        const std::string name = kCharacters[i].file;
        portraits_.push_back(load(folder + name + ".tga"));
        make_transparent(portraits_.back(), 0x00FF00);
        buttons_off_.push_back(load(folder + "g_" + name + ".tga"));
        buttons_on_.push_back(load(folder + "s_" + name + ".tga"));
        names_.push_back(lang_text(lang_, (side == 0 ? 300 : 310) + i));
        const std::string file = name == "pres" ? "presid" : name;
        dialogs_.emplace_back(parse_dialog(text_of(paks_.read((side == 0 ? "a-" : "b-") + file + ".dlg"))), common);
    }
}

void Menu::new_campaign() {
    screen_ = Screen::kIntro;
    intro_line_ = 0;
    variables_ = {{"CURRENT_LEVEL", 1}};
    money_ = kStartMoney;
    spy_price_ = -1;
    report_.reset();
    typing_ = list_ = haggled_ = in_mission_ = false;
    held_ = 0;
    bandit_.reset();
    banner_.clear();
    talk_ = previous_ = Talk();
    view_ = 0;
    selected_ = -1;
    dirty_ = true;
}

void Menu::next_intro_line() {
    if (++intro_line_ == intro_.size()) screen_ = Screen::kChoose;
    dirty_ = true;
}

void Menu::choose_side(int side) {
    load_side(side);
    last_side_ = side + 1;
    screen_ = Screen::kTalk;
    talk_to(0);  // the president's representative speaks first
}

int Menu::leader_at(int x, int y) const {
    for (int side = 0; side < 2; ++side)
        if (x >= kLeaders[side][0] && y >= kLeaders[side][1] && x < kLeaders[side][2] && y < kLeaders[side][3])
            return side;
    return -1;
}

void Menu::talk_to(int character) {
    character_ = character;
    previous_ = Talk();
    view_ = 0;
    std::string label = dialogs_[character].first();
    // The representative introduces herself in the first mission only.
    if (character == kRepresentative && level() > 1 && level() <= kMissions) label = "R_briefing";
    // After the last mission everyone has a talk of their own (rr_soft.exe 0x4d0600).
    if (level() > kMissions) {
        // For side b the original asks REPRESENTATIVE_LIKES_ME first, which only Red Star sets (0x4cb20b) and the
        // choice of a side clears (0x4e4b8b): it is never set there.
        if (character == kRepresentative) label = side_ == 0 ? "pres_ending" : "pres_ending2";
        if (character == kAdvisor) label = "advisor_ending";
        if (character == kRobo) label = "robo_ending";
    }
    // The spy sells once a mission, the professor has a talk of its own for the first visit of each.
    if (character == kSpy) {
        if (variables_["SPY_BOUGHT"]) label = "close_spy";
        if (level() > kMissions) label = "spy_ending";
    } else if (character == kProfessor) {
        label = "P_" + std::to_string(level());
        if (variables_["PROFESSOR_WELCOME"]) label = variables_["PROFESSOR_DONE"] ? "close_spy" : "P_inventions";
        if (level() > kMissions) label = "prof_ending";
    }
    say(label);
}

// The n-th view of the briefing of the current mission; a script that asks for more keeps the last one.
void Menu::show_view(int view) {
    const std::string side = side_ == 0 ? "a-" : "b-";
    const int level = variables_["CURRENT_LEVEL"];
    const std::string map = side + (level < 10 ? "0" : "") + std::to_string(level);
    if (map != map_) {
        cameras_ = parse_seq(text_of(paks_.read("lev-" + side + std::to_string(level) + ".seq")));
        view_renderer_ = make_soft_renderer(nullptr);
        scene_ = load_scene(paks_, map, *view_renderer_);
        map_ = map;
    }
    view_ = std::min(view, static_cast<int>(cameras_.size()) - 1);
    if (view_ > 0) preview_ = render_preview(scene_, cameras_[static_cast<size_t>(view_)], *view_renderer_);
}

void Menu::say(std::string label) {
    // Actions of the engine that only lead to another label.
    if (label == "R_run_briefing") label = "R_briefing_" + std::to_string(variables_["CURRENT_LEVEL"]);
    if (label == "advisor_random_funny_fact") label = "advisor_funny_fact_" + std::to_string(std::rand() % 8 + 1);
    if (label == "advisor_goto_level") label = level() > kMissions ? "advisor_ending" : "A_" + std::to_string(level());
    if (!trade(label)) return show_banner();
    sounds_.emplace_back(kClickSound);
    dirty_ = true;
    selected_ = -1;
    if (label.rfind("load_slot_", 0) == 0) return load_game(std::atoi(label.c_str() + 10));
    if (label.rfind("save_slot_", 0) == 0) {
        slot_ = std::atoi(label.c_str() + 10);
        name_.clear();
        label = "choose_save_name";
    }
    int saved = 0;
    for (int slot = 1; slot <= kSaveSlots; ++slot) saved += read_save(save_folder_, slot).has_value();
    variables_["NUM_AVAILABLE_GAMES"] = saved;
    typing_ = list_ = false;
    said_ = label;
    Talk talk = dialogs_[character_].run(label, variables_, in_mission_);
    const std::string list = take_commands(talk);
    // The professor picks the invention himself: the first he has not sold yet (0x4ca8ea).
    if (list == "BUYRANDOMINVENTION") {
        for (int i = 0; i < kInventions; ++i)
            if ((purchases().inventions >> i & 1) == 0) return say("buy_secret_" + std::to_string(i));
        return say("P_no_secret_inventions");
    }
    if (act(talk.missing)) return;
    if (!talk.missing.empty()) {
        unbuilt_.push_back(talk.missing);
        notice(talk.missing);
    } else if (!talk.shown && !talk.unbuilt.empty() && list.empty()) {
        notice(talk.unbuilt.front());
    } else {
        show_talk(std::move(talk), list);
    }
}

// The labels of the shops: an offer, a purchase, the spy's price. False: the receipt is shown instead of words.
bool Menu::trade(std::string& label) {
    const auto wanted = [&label](const char* prefix, Ware& ware, int& item, Ware of) {
        const size_t length = std::strlen(prefix);
        if (label.compare(0, length, prefix) != 0) return false;
        ware = of;
        item = std::atoi(label.c_str() + length);
        return true;
    };
    Ware ware{};
    int item = 0;
    if (wanted("buy_booster_", ware, item, Ware::kBooster) || wanted("buy_base_upgrade_", ware, item, Ware::kUpgrade) ||
        wanted("buy_secret_", ware, item, Ware::kInvention)) {
        offer(ware, item);
        label = "P_price";
    } else if (label == "P_price_accepted") {
        if (money_ < price_) {
            label = "P_no_money";
            return true;
        }
        if (!buy()) return false;
        label = ware_ == Ware::kBooster   ? "P_price_accepted_booster"
                : ware_ == Ware::kUpgrade ? "P_price_accepted_base"
                                          : "P_price_accepted_surprise_" + std::to_string(item_ + 1);
    } else if (label == "spy_buy_unit_info") {
        if (spy_price_ < 0) spy_price_ = std::rand() % 5 * 50000 + 400000;
        label = "spy_price";
    } else if (label == "spy_price_accepted") {
        if (money_ < spy_price_) {
            label = "spy_no_money";
        } else {
            money_ -= spy_price_;
            spy_price_ = -1;
            variables_["SPY_BOUGHT"] = 1;
            label = "spy_" + std::to_string(level());
        }
    }
    return true;
}

// Pays the price of the ware offered and writes the receipt. False: the receipt is shown instead of words.
bool Menu::buy() {
    money_ -= price_;
    const char* owned = ware_ == Ware::kBooster ? "BOOSTERS" : ware_ == Ware::kUpgrade ? "UPGRADES" : "INVENTIONS";
    variables_[owned] |= 1 << item_;
    // The receipt (0x4cb3f0). After haggling over a booster or an upgrade it comes instead of the professor's words; a
    // secret he presents first and it follows at P_acquired_secret, haggled or not.
    const bool booster = ware_ == Ware::kBooster;
    receipt_ = lang_text(lang_, booster ? 741 : ware_ == Ware::kUpgrade ? 742 : 743);
    std::vector<std::string> values{money_text(regular_price()), money_text(price_)};
    if (booster) values.insert(values.begin(), lang_text(lang_, 732 + item_));
    for (const std::string& value : values) {
        const size_t at = receipt_.find("%s");
        if (at != std::string::npos) receipt_.replace(at, 2, value);
    }
    const bool instead = haggled_ && ware_ != Ware::kInvention;
    haggled_ = false;
    return !instead;
}

// Carries out the commands of the script the engine knows on its way; the others stay in talk.unbuilt and unbuilt_.
// Returns the command that lists something, or nothing.
std::string Menu::take_commands(Talk& talk) {
    std::string list;
    std::vector<std::string> unbuilt;
    for (const std::string& command : talk.unbuilt) {
        if (command == "OPEN_LEVEL_PREVIEW")
            show_view(1);
        else if (command == "ADVANCE_LEVEL_PREVIEW")
            show_view(view_ + 1);
        else if (command == "CLOSE_LEVEL_PREVIEW")
            view_ = 0;
        else if (command == "LISTGAMES" || command == "CHOOSESAVE" || command == "SAVENAME" ||
                 command == "LISTBOOSTERS" || command == "LISTBASEUPGRADES" || command == "BUYRANDOMINVENTION" ||
                 command == "RUNBANDIT")
            list = command;
        else if (command != "CHECKGAMES" && command != "ENABLEEDIT")
            unbuilt.push_back(command);
    }
    talk.unbuilt = std::move(unbuilt);
    for (const std::string& command : talk.unbuilt) unbuilt_.push_back(command);
    return list;
}

// The actions of the engine a talk ends in; false for any other target.
bool Menu::act(const std::string& missing) {
    if (missing == "do_quit" || missing == "do_quit_2") {
        quit_ = true;
    } else if (missing == "do_newgame") {
        new_campaign();
        last_side_ = 0;
        restarted_ = true;
    } else if (missing == "return_to_game") {
        leave_ = Leave::kResume;
    } else if (missing == "restart_game") {
        leave_ = Leave::kRestart;
    } else if (missing == "play_level") {
        start_ = variables_["CURRENT_LEVEL"];
    } else if (missing == "do_save") {
        save_game();
    } else if (missing == "advisor_report" && character_ != kAdvisor) {
        character_ = kAdvisor;
        say("advisor_report");
    } else if (missing == "P_acquired_secret") {
        show_banner();
    } else if (missing == "spy_no_money") {
        say("do_spy");  // only Terraflux's spy has words for it
    } else {
        return false;
    }
    return true;
}

// Shows the talk with its prices and report filled in, and the list it asks for.
void Menu::show_talk(Talk talk, const std::string& list) {
    talk_ = std::move(talk);
    for (Choice& choice : talk_.choices)
        for (std::string& line : choice.lines) {
            const auto name_price = [&line](const std::string& token, int price) {
                const size_t at = line.find(token);
                if (at != std::string::npos) line.replace(at, token.size(), money_text(price));
            };
            name_price("|SPY_PRICE", spy_price_);
            name_price("|PRICE", price_);
        }
    if (report_)
        for (Choice& choice : talk_.choices)
            for (std::string& line : choice.lines) line = fill_report(line, *report_, lang_);
    if (list == "LISTBOOSTERS")
        list_boosters();
    else if (list == "LISTBASEUPGRADES")
        list_upgrades();
    else if (list == "RUNBANDIT")
        bandit_.emplace(paks_, static_cast<uint32_t>(std::rand()));  // over the bubble that says good luck
    else if (!list.empty())
        list_games(list);
    if (talk_.shown && talk_.choices.size() > 1) previous_ = talk_;
}

// The lists of saved games: the text of the script is the heading, the slots or the name typed are the answers.
void Menu::list_games(const std::string& command) {
    if (talk_.choices.empty()) return;
    list_ = true;
    talk_.caption = talk_.choices.front().lines;
    talk_.choices.clear();
    if (command == "SAVENAME") {
        typing_ = true;
        talk_.choices.push_back({"do_save", {}});
        return show_name();
    }
    const bool saving = command == "CHOOSESAVE";
    for (int slot = 1; slot <= kSaveSlots; ++slot) {
        const std::optional<SaveGame> save = read_save(save_folder_, slot);
        if (!save && !saving) continue;
        talk_.choices.push_back(
            {(saving ? "save_slot_" : "load_slot_") + std::to_string(slot), {save ? save->name : "..."}});
    }
}

// The boosters on offer, then the way back. A booster nobody can think of yet has no name.
void Menu::list_boosters() {
    list_ = true;
    talk_.shown = true;
    talk_.choices.clear();
    const unsigned owned = boosters();
    const auto has = [owned](int booster) { return (owned >> booster & 1) != 0; };
    const bool camouflage = has(kCamouflage);
    for (int i = 0; i < static_cast<int>(std::size(kBoosterPrices)); ++i) {
        bool offered = true;
        if (i == kCamouflage) offered = has(kMaxWeapon) || has(kMaxDefense);
        if (i == kMaxWeapon) offered = (owned & kWeaponParts) == kWeaponParts && !camouflage;
        if (i == kMaxDefense) offered = (owned & kDefenseParts) == kDefenseParts && !camouflage;
        // Camouflage goes with one maximum booster only, and late in the campaign.
        const bool late = i != kCamouflage || (level() >= kCamouflageLevel && has(kMaxWeapon) != has(kMaxDefense));
        Choice choice{"buy_booster_" + std::to_string(i), {"???"}, true};
        if (offered || has(i)) {
            choice.lines = {lang_text(lang_, 732 + i)};
            choice.disabled = has(i) || !late;
        }
        talk_.choices.push_back(std::move(choice));
    }
    talk_.choices.push_back({"P_inventions", {lang_text(lang_, 805)}});
}

// The upgrades come in pairs: the second is offered once the first is bought (0x4c8ed0).
void Menu::list_upgrades() {
    list_ = true;
    talk_.shown = true;
    talk_.choices.clear();
    const unsigned owned = purchases().upgrades;
    for (int i = 0; i < kUpgrades; ++i)
        if (i % 2 == 0 || (owned >> (i - 1) & 1) != 0)
            talk_.choices.push_back(
                {"buy_base_upgrade_" + std::to_string(i), at_lines(lang_text(lang_, 770 + i)), (owned >> i & 1) != 0});
    talk_.choices.push_back({"P_inventions", {lang_text(lang_, 805)}});
}

int Menu::regular_price() const {
    return ware_ == Ware::kBooster   ? kBoosterPrices[item_]
           : ware_ == Ware::kUpgrade ? kUpgradePrices[item_]
                                     : kInventionPrices[item_];
}

void Menu::offer(Ware ware, int item) {
    const int count = ware == Ware::kBooster   ? static_cast<int>(std::size(kBoosterPrices))
                      : ware == Ware::kUpgrade ? static_cast<int>(kUpgrades)
                                               : static_cast<int>(kInventions);
    ware_ = ware;
    item_ = std::clamp(item, 0, count - 1);
    price_ = regular_price();
    haggled_ = false;
    variables_["BOUGHT_ITEM"] = 0;
}

// rr_soft.exe 0x4d374e: what the professor makes of the machine.
void Menu::haggled(int result) {
    std::string label = "P_negotiations_lost";
    if (result != BanditScore::kRefused) {
        const int price = result == BanditScore::kFree ? 0 : price_ + price_ / 100 * result;
        haggled_ = price <= money_;
        label = !haggled_        ? "P_negotiations_nomoney"
                : price == 0     ? "P_negotiations_free"
                : price > price_ ? "P_negotiations_more"
                : price < price_ ? "P_negotiations_less"
                                 : "P_negotiations_nochange";
        price_ = price;
    }
    say(label);
}

void Menu::show_banner() {
    banner_ = receipt_;
    sounds_.emplace_back(kBannerSound);
    talk_ = Talk();
    dirty_ = true;
}

void Menu::dismiss_banner() {
    banner_.clear();
    say("P_inventions");
}

Purchases Menu::purchases() const {
    const auto bits = [this](const char* name) {
        const auto found = variables_.find(name);
        return found == variables_.end() ? 0u : static_cast<unsigned>(found->second);
    };
    return {bits("BOOSTERS"), bits("UPGRADES"), bits("INVENTIONS")};
}

unsigned Menu::boosters() const {
    return purchases().boosters;
}

void Menu::show_name() {
    talk_.choices.front().lines = {name_ + "_"};
    dirty_ = true;
}

void Menu::type(char c) {
    if (!typing_ || name_.size() >= kNameLength) return;
    name_ += c;
    show_name();
}

void Menu::save_game() {
    // The box stays until there is a name.
    if (name_.empty()) return say("choose_save_name");
    if (!write_save(save_folder_, slot_, {name_, side_, money_, variables_})) return notice("Speichern fehlgeschlagen");
    say("save_done");
}

void Menu::load_game(int slot) {
    const std::optional<SaveGame> save = read_save(save_folder_, slot);
    if (!save) return notice("Spielstand nicht lesbar");
    new_campaign();
    load_side(save->side);
    last_side_ = side_ + 1;
    variables_ = save->variables;
    money_ = save->money;
    screen_ = Screen::kTalk;
    loaded_ = level();
    talk_to(0);
}

void Menu::won(const Report& report) {
    report_ = report;
    money_ += report.bonus();
    // Every mission starts with a clean slate of talk variables, only what was bought stays.
    const Purchases bought = purchases();
    variables_ = {{"CURRENT_LEVEL", report.level + 1},
                  {"BOOSTERS", static_cast<int>(bought.boosters)},
                  {"UPGRADES", static_cast<int>(bought.upgrades)},
                  {"INVENTIONS", static_cast<int>(bought.inventions)}};
    screen_ = Screen::kTalk;
    view_ = 0;
    character_ = kRobo;
    previous_ = Talk();
    say("prompt_for_save");
}

void Menu::jump(int side, int level, int money, const Purchases& bought) {
    new_campaign();
    load_side(side);
    last_side_ = side + 1;
    money_ = money;
    variables_ = {{"CURRENT_LEVEL", level},
                  {"BOOSTERS", static_cast<int>(bought.boosters)},
                  {"UPGRADES", static_cast<int>(bought.upgrades)},
                  {"INVENTIONS", static_cast<int>(bought.inventions)}};
    screen_ = Screen::kTalk;
    home();
    sounds_.clear();
}

void Menu::pause_mission() {
    in_mission_ = true;
    leave_ = Leave::kNone;
    held_ = 0;
    typing_ = list_ = false;
    home();
}

void Menu::home() {
    if (screen_ != Screen::kTalk) return;
    bandit_.reset();
    banner_.clear();
    previous_ = Talk();
    view_ = 0;
    character_ = kRobo;
    say("do_menu");
}

int Menu::level() const {
    const auto found = variables_.find("CURRENT_LEVEL");
    return found == variables_.end() ? 1 : found->second;
}

void Menu::notice(const std::string& what) {
    talk_ = Talk();
    talk_.shown = true;
    talk_.choices.push_back({std::string(), {"Noch nicht gebaut:", what}});
}

Menu::Kind Menu::kind() const {
    if (!talk_.shown) return Kind::kNone;
    if (talk_.choices.size() > 1 || list_) return Kind::kChoices;
    return talk_.you ? Kind::kSingle : Kind::kTalker;
}

Menu::Box Menu::box() const {
    int lines = 0, widest = 0;
    for (const Choice& choice : talk_.choices)
        for (const std::string& line : choice.lines) {
            ++lines;
            // The values of the report stand in a column that does not widen the bubble. The original measures a
            // setting with its "#name", which leaves the room for the value beside it.
            const std::string whole = choice.setting.empty() ? line : line + " #" + choice.setting;
            widest = std::max(widest, text_.width(whole.substr(0, whole.find('\\'))));
        }
    if (kind() == Kind::kTalker) {
        // From the right: the portrait stands below the tip of the tail.
        const int height = 20 * lines + 18;
        const int top = std::min(339, (lines == 2 ? 397 : 401) - height);
        return {std::max(5, 421 - widest - 36), top, 421, top + height};
    }
    if (kind() == Kind::kSingle) {
        const int height = 20 * lines + 18;
        const int top = std::max(50, 190 - height);
        return {230, top, 230 + widest + 36, top + height};
    }
    for (const std::string& line : talk_.caption) widest = std::max(widest, text_.width(line) - (list_ ? 6 : 36));
    // An answer takes 25 rows of the picture, every further line of it 20, though they are drawn kPitch apart.
    const int height = 20 * lines + 5 * static_cast<int>(talk_.choices.size()) + 18 + caption_height();
    if (!talk_.you) {  // a talker offering answers, with its tail to the right; a wide one grows to the right
        const int top = std::min(339, 401 - height);
        const int left = std::max(5, 421 - widest - 51);
        return {left, top, std::max(421, left + widest + 51), top + height};
    }
    const int top = std::max(50, 190 - height);
    const int right = std::min(631, 230 + widest + 51);  // a wide one moves left to stay on the screen
    return {right - widest - 51, top, right, top + height};
}

// The question above the answers, if the script has one.
int Menu::caption_height() const {
    return talk_.caption.empty() ? 0 : 10 + 20 * static_cast<int>(talk_.caption.size());
}

int Menu::button_at(int x, int y) const {
    if (screen_ != Screen::kTalk) return -1;
    for (int i = 0; i <= kRobo; ++i) {
        const Character& c = kCharacters[i];
        if (x >= c.x && x < c.x + c.width && y >= c.y && y < c.y + c.height) return i;
    }
    return -1;
}

// The answer under the mouse. As in the original only its height counts.
int Menu::line_at(int y) const {
    if (kind() != Kind::kChoices) return -1;
    int from = box().top + 13 + caption_height();
    for (size_t i = 0; i < talk_.choices.size(); ++i) {
        const int to = from + 20 * static_cast<int>(talk_.choices[i].lines.size()) + 5;
        if (y >= from && y < to) return disabled(static_cast<int>(i)) ? -1 : static_cast<int>(i);
        from = to;
    }
    return -1;
}

void Menu::move(int x, int y) {
    if (x == mouse_x_ && y == mouse_y_) return;
    mouse_x_ = x;
    mouse_y_ = y;
    hover_ms_ = 0;
    selected_ = screen_ == Screen::kTalk ? line_at(y) : -1;
    dirty_ = true;
}

void Menu::click(int x, int y) {
    move(x, y);
    if (bandit_) return bandit_->click(x, y);
    if (!banner_.empty()) return dismiss_banner();
    if (screen_ == Screen::kIntro) return next_intro_line();
    if (screen_ == Screen::kChoose) {
        const int side = leader_at(x, y);
        if (side >= 0) choose_side(side);
        return;
    }
    const int button = button_at(x, y);
    if (button >= 0) {
        if (!in_mission_) return talk_to(button);
        if (button == kRobo) home();
        return;
    }
    if (kind() == Kind::kChoices) {
        const int line = line_at(y);
        if (line >= 0) choose(line);
    } else {
        advance();
    }
}

void Menu::choose(int line) {
    const Choice& choice = talk_.choices[static_cast<size_t>(line)];
    // A setting keeps its page: a switch flips at once, a slider moves while the button is held (hold()).
    if (!choice.setting.empty()) {
        if (bool* on = toggle(choice.setting)) {
            *on = !*on;
            options_changed_ = dirty_ = true;
            sounds_.emplace_back(kClickSound);
        }
        return hold_slider(line, -1);
    }
    const std::string target = choice.target;
    say(target);
}

void Menu::advance() {
    if (!talk_.shown) return;
    const std::string target = talk_.choices.front().target;
    // A bubble that leads to itself is the last one: it closes.
    if (target == said_) {
        sounds_.emplace_back(kClickSound);
        talk_ = Talk();
        dirty_ = true;
        return;
    }
    if (!target.empty()) return say(target);
    // A notice: back to the answers it came from.
    sounds_.emplace_back(kClickSound);
    talk_ = previous_;
    selected_ = -1;
    dirty_ = true;
}

void Menu::key(int vk) {
    if (bandit_) return bandit_->key(vk);
    if (!banner_.empty()) {
        if (vk == re::kVkReturn || vk == re::kVkSpace || vk == re::kVkEscape) dismiss_banner();
        return;
    }
    // The talk of the president: return or space go on, escape skips it.
    if (screen_ == Screen::kIntro) {
        if (vk == re::kVkReturn || vk == re::kVkSpace) next_intro_line();
        if (vk == re::kVkEscape) screen_ = Screen::kChoose, dirty_ = true;
        return;
    }
    if (screen_ == Screen::kChoose) {
        if (vk == re::kVkUp || vk == re::kVkDown) selected_ = vk == re::kVkDown, dirty_ = true;
        if ((vk == re::kVkReturn || vk == re::kVkSpace) && selected_ >= 0) choose_side(selected_);
        return;
    }
    // A name being typed: return saves, escape goes back to the slots.
    if (typing_) {
        if (vk == re::kVkReturn) return say("do_save");
        if (vk == re::kVkEscape) return say("choose_save");
        if (vk == kBackspace && !name_.empty()) name_.pop_back(), show_name();
        return;
    }
    const int count = kind() == Kind::kChoices ? static_cast<int>(talk_.choices.size()) : 0;
    if (vk == re::kVkEscape && in_mission_) {
        leave_ = Leave::kResume;
        return;
    }
    if (vk == re::kVkEscape) {
        character_ = kRobo;
        return say("areyousure_quit");
    }
    if (count && (vk == re::kVkUp || vk == re::kVkDown)) {
        const int step = vk == re::kVkDown ? 1 : count - 1;
        selected_ = selected_ < 0 ? (vk == re::kVkDown ? 0 : count - 1) : (selected_ + step) % count;
        while (disabled(selected_)) selected_ = (selected_ + step) % count;  // the way back is never disabled
        dirty_ = true;
    } else if (vk == re::kVkReturn || vk == re::kVkSpace) {
        if (!count)
            advance();
        else if (selected_ >= 0)
            choose(selected_);
    }
}

void Menu::tick(int milliseconds) {
    if (held_) move_slider();
    if (bandit_) {
        bandit_->tick(milliseconds);
        for (std::string& sound : bandit_->take_sounds()) sounds_.push_back(std::move(sound));
        dirty_ = true;
        if (bandit_->closed()) {
            const int result = bandit_->result();
            bandit_.reset();
            haggled(result);
        }
    }
    if (screen_ == Screen::kTalk &&
        screen_colour(pulse(clock_ms_ + milliseconds), 0, 0) != screen_colour(pulse(clock_ms_), 0, 0))
        dirty_ = true;
    clock_ms_ = (clock_ms_ + milliseconds) % 333;
    if (hover_ms_ >= kNameDelayMs) return;
    hover_ms_ += milliseconds;
    if (hover_ms_ >= kNameDelayMs && button_at(mouse_x_, mouse_y_) >= 0) dirty_ = true;
}

const Image& Menu::picture() {
    if (dirty_) paint();
    dirty_ = false;
    return picture_;
}

std::vector<std::string> Menu::take_sounds() {
    return std::exchange(sounds_, {});
}

std::vector<std::string> Menu::take_unbuilt() {
    return std::exchange(unbuilt_, {});
}

// Gradient between the four talk colours of adjust.ini, a frame of one pixel without corners and a tail of 24 pixels
// towards the speaker. tip_x decides the side.
void Menu::paint_bubble(const Box& box, int tip_x, int tip_y) {
    const bool left = tip_x < box.left;
    const uint32_t frame = screen_colour(140, 140, 140);
    const int x0 = left ? tip_x + 1 : box.left;
    const int x1 = left ? box.right - 1 : tip_x - 1;
    const int y1 = box.bottom - 1;
    const auto fill = [&](int x, int y) {
        const float u = static_cast<float>(x - x0) / std::max(1, x1 - x0);
        const float v = std::clamp(static_cast<float>(y - box.top) / std::max(1, y1 - box.top), 0.0f, 1.0f);
        const float g = 140 * u * (1 - v);
        const float b = 120 * u * (1 - v);
        const float grey = 60 * (1 - u) * v;
        put(picture_, x, y,
            screen_colour(static_cast<int>(grey), static_cast<int>(g + grey), static_cast<int>(b + grey)));
    };
    for (int y = box.top; y < box.bottom; ++y) {
        for (int x = box.left; x < box.right; ++x) fill(x, y);
        put(picture_, box.left - 1, y, frame);
        put(picture_, box.right, y, frame);
    }
    for (int x = box.left; x < box.right; ++x) {
        put(picture_, x, box.top - 1, frame);
        put(picture_, x, box.bottom, frame);
    }
    const int out = left ? -1 : 1;  // from the tip inwards is -out
    const int base = left ? box.left - 1 : box.right;
    for (int dy = -12; dy <= 12; ++dy) {
        const int y = tip_y + dy, rise = 2 * std::abs(dy);
        const int edge = tip_x - out * rise;
        if (std::abs(dy) < 12)
            for (int x = edge - out; x != base - out; x -= out) fill(x, y);
        put(picture_, edge, y, frame);
        if (dy != 0) put(picture_, edge + out, y, frame);
    }
}

void Menu::paint() {
    // The pictures of the intro are a line or two off 640x480: cut to it.
    picture_.width = kWidth;
    picture_.height = kHeight;
    picture_.pixels.assign(static_cast<size_t>(kWidth) * kHeight, 0xFF000000u);
    if (screen_ == Screen::kIntro)
        paint_intro();
    else if (screen_ == Screen::kChoose)
        paint_choice();
    else
        paint_room();
    if (!banner_.empty()) paint_banner();
    if (bandit_) bandit_->paint(picture_);
    blit(picture_, cursor_, mouse_x_ - 2, mouse_y_ - 2);
}

// The red box in the middle of the picture, as measured on the original.
void Menu::paint_banner() {
    const std::vector<std::string> lines = at_lines(banner_);
    int widest = 0;
    for (const std::string& line : lines) widest = std::max(widest, text_.width(line));
    const int width = 2 * (widest / 2) + 21, height = 20 * static_cast<int>(lines.size()) + 11;
    const int left = 310 - widest / 2, top = 240 - height / 2;
    const uint32_t frame = screen_colour(255, 255, 255);
    for (int y = 0; y < height; ++y) {
        const float v = static_cast<float>(y) / (height - 1);
        for (int x = 0; x < width; ++x) {
            const float u = static_cast<float>(x) / (width - 1);
            const float grey = 65 * (1 - u) * v;
            const int red = static_cast<int>((190 - 70 * u) * (1 - v) + grey);
            put(picture_, left + x, top + y, screen_colour(red, static_cast<int>(grey), static_cast<int>(grey)));
        }
        put(picture_, left - 1, top + y, frame);
        put(picture_, left + width, top + y, frame);
    }
    for (int x = 0; x < width; ++x) {
        put(picture_, left + x, top - 1, frame);
        put(picture_, left + x, top + height, frame);
    }
    for (size_t i = 0; i < lines.size(); ++i)  // its shadow is one pixel less deep than that of the talk
        bright_.draw(picture_, 320 - widest / 2, top + 20 + 20 * static_cast<int>(i), lines[i], true, false, 2);
}

// The president speaks to the left of his portrait's right side, the leaders to the right of theirs.
void Menu::paint_intro() {
    blit(picture_, intro_background_, 0, 0);
    const IntroLine& line = intro_[intro_line_];
    int widest = 0;
    for (const std::string& text : line.lines) widest = std::max(widest, text_.width(text));
    // A little larger than the bubbles of the talk.
    const int width = widest + 41, height = 20 * static_cast<int>(line.lines.size()) + 21;
    Box b{};
    int tip_x = 0;
    if (line.who == IntroLine::Who::kPresident) {
        b = {190, 260, 190 + width, 260 + height};
        tip_x = b.left - 25;
    } else {
        const bool top = line.who == IntroLine::Who::kSideA;
        b = top ? Box{451 - width, 130, 451, 130 + height} : Box{431 - width, 441 - height, 431, 441};
        tip_x = b.right + 24;
    }
    paint_bubble(b, tip_x, b.top + 16);
    const Font& font = line.who == IntroLine::Who::kPresident ? red_ : text_;
    int y = b.top + 25;
    for (const std::string& text : line.lines) {
        font.draw(picture_, b.left + 15, y, text);
        y += kPitch;
    }
    red_.draw(picture_, 10, 470, lang_text(lang_, 599));
    text_.draw(picture_, 60, 470, lang_text(lang_, 601));
}

void Menu::paint_choice() {
    blit(picture_, choice_background_, 0, 0);
    for (int i = 0; i < 3; ++i) {
        const std::string title = lang_text(lang_, i);
        constexpr int kBaseline[] = {220, 250, 283};  // as measured, the lines are not evenly spaced
        big_.draw(picture_, 120 - big_.width(title) / 2, kBaseline[i], title);
    }
    // The name of the side left of the mouse, or on the portrait chosen with the keys.
    const int hovered = leader_at(mouse_x_, mouse_y_);
    const int side = selected_ >= 0 ? selected_ : hovered;
    if (side < 0) return;
    const std::string name = lang_text(lang_, 506 + side);
    const int x = selected_ >= 0 ? kLeaders[side][0] + 60 : mouse_x_ - red_.width(name);
    const int y = selected_ >= 0 ? kLeaders[side][3] - 20 : mouse_y_;
    red_.draw(picture_, x, y, name);
}

void Menu::paint_room() {
    picture_ = background_;
    blit(picture_, leader_, 43, 40);
    blit(picture_, portraits_[static_cast<size_t>(character_)], 400, 200);
    for (int i = 0; i <= kRobo; ++i) {
        const Character& c = kCharacters[i];
        blit(picture_, (i == character_ ? buttons_on_ : buttons_off_)[static_cast<size_t>(i)], c.x, c.y);
        if (i != character_) continue;
        const int yellow = pulse(clock_ms_);
        outline(picture_, c.x, c.y, c.width, c.height, screen_colour(yellow, yellow, 0));
        outline(picture_, c.x + 2, c.y + 2, c.width - 4, c.height - 4, screen_colour(yellow / 2, yellow / 2, 0));
    }
    if (view_ > 0) blit(picture_, preview_, kPreviewX, kPreviewY);
    if (!bandit_) {  // the original leaves the money out while the machine is there
        const std::string money = money_text(money_);
        text_.draw(picture_, (kWidth - text_.width(money)) / 2, 13, money);
    }

    if (talk_.shown) {
        const Box b = box();
        const bool from_you = talk_.you;
        if (from_you)
            paint_bubble(b, b.left - 25, list_ ? std::min(b.bottom - 17, 179) : b.bottom - 17);
        else
            paint_bubble(b, b.right + 24, std::max(349, b.top + 16));
        if (kind() == Kind::kChoices) {
            int y = b.top + 25;
            for (const std::string& line : talk_.caption) {
                text_.draw(picture_, b.left + 15, y, line);
                y += kPitch;
            }
            y = b.top + 27 + caption_height();
            for (size_t i = 0; i < talk_.choices.size(); ++i) {
                blit(picture_, bullet_, b.left + 4, y - 16);
                const Font& font = static_cast<int>(i) == selected_ ? bright_ : text_;
                const int x = b.left + 25 + (static_cast<int>(i) == selected_);  // one to the right under the mouse
                const std::vector<std::string>& lines = talk_.choices[i].lines;
                for (size_t j = 0; j < lines.size(); ++j)
                    font.draw(picture_, x, y + kPitch * static_cast<int>(j), lines[j], true, talk_.choices[i].disabled);
                if (!talk_.choices[i].setting.empty()) paint_setting(talk_.choices[i].setting, b, y, font);
                y += 20 * static_cast<int>(lines.size()) + 5;
            }
        } else {
            int y = b.top + 25;
            for (const Choice& choice : talk_.choices)
                for (const std::string& line : choice.lines) {
                    const size_t value = line.find('\\');
                    text_.draw(picture_, b.left + 15, y, line.substr(0, value));
                    if (value != std::string::npos) {
                        const std::string number = line.substr(value + 1);
                        bright_.draw(picture_, b.right - 36 - bright_.width(number), y, number);
                    }
                    y += kPitch;
                }
        }
    }

    const int button = button_at(mouse_x_, mouse_y_);
    if (button >= 0 && hover_ms_ >= kNameDelayMs)
        bright_.draw(picture_, mouse_x_, mouse_y_, names_[static_cast<size_t>(button)]);
}

}  // namespace rr
