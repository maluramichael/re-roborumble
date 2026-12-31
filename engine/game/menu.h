// Everything between the start and a mission: the talk of the president, the choice of the leader, and the room of the
// briefing with its portraits, five buttons for the characters, the money, the bubbles of the talk and the preview of
// the mission, driven by intro.scr, common.dlg and the *.dlg of the character. The main menu is a talk with the robot
// of the side (Zuom IV for Red Star). The picture is composed here at 640x480, as the original draws it in software,
// and is the same for both renderers. No window and no files of its own: it reads from the PakSet and says which sounds
// to play.
#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "assets/font.h"
#include "assets/pak.h"
#include "game/bandit.h"
#include "game/dialog.h"
#include "game/option_values.h"
#include "game/preview.h"
#include "game/report.h"
#include "game/world.h"
#include "gfx/image.h"

namespace rr {

class Menu {
public:
    static constexpr int kWidth = 640, kHeight = 480;
    // The campaign account at its start, as the original shows it above the leader.
    static constexpr int kStartMoney = 2500000;
    enum class Screen { kIntro, kChoose, kTalk };

    // last_side is what the original keeps as LastSidePlayed: 0 on the first start, which begins with the talk of the
    // president, 1 (Red Star) or 2 (Terraflux) afterwards, which begins in the room with the main menu. Saved games lie
    // in save_folder; without one there are none. Throws if a file of the menu is missing.
    explicit Menu(const PakSet& paks, std::string save_folder = {}, int last_side = 0);

    void move(int x, int y);
    void click(int x, int y);
    // Virtual key code. Up/down choose a line, return or space take it or click the talk away, escape asks to quit.
    // The original has no keys in its menu; this is ours.
    void key(int vk);
    // A character typed (code page 1252): the name of a saved game.
    void type(char c);
    // The mission is won: back in the room, the robot asks whether to save, then the advisor reports.
    void won(const Report& report);
    // For the teleporter (internal_menu.h): the campaign stands before this mission, with this money and these
    // purchases, in the room behind it.
    void jump(int side, int level, int money, const Purchases& bought);
    // And back to the answers of the robot, the main menu. Does nothing before a side is chosen.
    void home();
    // Time passes: the name of a button appears after the pointer rested on it.
    void tick(int milliseconds);
    // The right button: it raises the slider under the mouse as long as it is held, as the left one (click) lowers it.
    void right_click(int x, int y);
    // A button let go.
    void release();

    // The room over a running mission (Esc): the robot with the answers of do_menu_in_game and nobody else.
    void pause_mission();
    // The mission is gone: the room is that of the campaign again.
    void mission_over() { in_mission_ = false; }
    // How the player has left that room, once. A new campaign or a loaded game leave it through take_new_campaign()
    // and take_loaded().
    enum class Leave { kNone, kResume, kRestart };
    Leave take_leave() { return std::exchange(leave_, Leave::kNone); }

    const OptionValues& options() const { return options_; }
    void set_options(const OptionValues& options) { options_ = options, dirty_ = true; }
    // The same for what the player changed outside of the pages, with a key of the mission.
    void change_picture(const PictureOptions& picture) {
        options_.picture = picture;
        options_changed_ = dirty_ = true;
    }
    bool take_options_changed() { return std::exchange(options_changed_, false); }

    // The picture, repainted if something changed since the last call.
    const Image& picture();
    bool changed() const { return dirty_; }
    bool quit() const { return quit_; }
    Screen screen() const { return screen_; }
    int side() const { return side_; }  // 0 Red Star, 1 Terraflux
    // To remember for the next start: 0 none chosen, else side() + 1.
    int last_side() const { return last_side_; }
    // The player has asked for a new campaign, once.
    bool take_new_campaign() { return std::exchange(restarted_, false); }
    // The view of the mission preview on screen, 1 for the first; 0 while there is none.
    int preview() const { return view_; }
    // Sounds asked for since the last call, as names in the archives ("wav/menu1.wav").
    std::vector<std::string> take_sounds();
    // Commands and actions the engine cannot do yet, as they came up since the last call.
    std::vector<std::string> take_unbuilt();
    // The level of the mission to start for side(), once; 0 while none is asked for.
    int take_start() { return std::exchange(start_, 0); }
    // The level of a saved game just loaded, once; 0 without.
    int take_loaded() { return std::exchange(loaded_, 0); }
    int level() const;
    int money() const { return money_; }
    unsigned boosters() const;    // bit per booster the professor has sold
    Purchases purchases() const;  // and everything else of his
    // The slot machine while it is on screen, else null.
    const Bandit* bandit() const { return bandit_ ? &*bandit_ : nullptr; }
    // The notice of a haggled purchase while it is on screen, lines split by '@'.
    const std::string& banner() const { return banner_; }
    // The bubble on screen; while typing a name its one line ends in the cursor.
    const Talk& talk() const { return talk_; }
    bool typing() const { return typing_; }

private:
    enum class Kind { kNone, kTalker, kChoices, kSingle };
    enum class Ware { kBooster, kUpgrade, kInvention };  // what the professor names a price for
    struct Box {
        int left, top, right, bottom;  // inside of the bubble, right and bottom exclusive
        bool contains(int x, int y) const { return x >= left && x < right && y >= top && y < bottom; }
    };

    void new_campaign();
    void choose_side(int side);
    void next_intro_line();
    void load_side(int side);
    void show_view(int view);
    int leader_at(int x, int y) const;
    void talk_to(int character);
    void say(std::string label);
    bool trade(std::string& label);
    bool buy();
    std::string take_commands(Talk& talk);
    bool act(const std::string& missing);
    void show_talk(Talk talk, const std::string& list);
    void list_games(const std::string& command);
    void list_boosters();
    void list_upgrades();
    void offer(Ware ware, int item);
    int regular_price() const;
    void haggled(int result);  // of the slot machine
    void show_banner();        // the receipt_
    void dismiss_banner();
    void paint_banner();
    bool disabled(int line) const { return talk_.choices[static_cast<size_t>(line)].disabled; }
    void load_game(int slot);
    void save_game();
    void show_name();
    void notice(const std::string& what);
    void choose(int line);
    void advance();
    // The number behind a slider, null for the other settings.
    int* slider(const std::string& setting);
    // The same for a switch.
    bool* toggle(const std::string& setting);
    void move_slider();
    // Holds the button over the line, if it is a slider.
    void hold_slider(int line, int direction);
    void paint_setting(const std::string& setting, const Box& box, int baseline, const Font& font);
    Kind kind() const;
    Box box() const;
    int caption_height() const;
    int button_at(int x, int y) const;
    int line_at(int y) const;
    void paint();
    void paint_intro();
    void paint_choice();
    void paint_room();
    void paint_bubble(const Box& box, int tip_x, int tip_y);
    Image load(const std::string& name) const;

    const PakSet& paks_;
    Font text_, bright_, red_, big_;
    Image intro_background_, choice_background_, background_, leader_, cursor_, bullet_;
    std::vector<Image> portraits_, buttons_off_, buttons_on_;
    std::vector<std::string> names_;
    std::vector<Dialog> dialogs_;
    std::string lang_;
    std::vector<IntroLine> intro_;
    Screen screen_ = Screen::kIntro;
    int side_ = 0;
    int last_side_ = 0;
    bool restarted_ = false;
    size_t intro_line_ = 0;
    int view_ = 0;
    std::string map_;                          // of the scene loaded, empty before the first preview
    std::unique_ptr<Renderer> view_renderer_;  // off screen, holds the textures of the scene
    Scene scene_;
    std::vector<Camera> cameras_;
    Image preview_;
    Variables variables_;
    Image picture_;
    Talk talk_, previous_;  // previous_: the choices a notice returns to
    int character_ = 0;
    int mouse_x_ = 420, mouse_y_ = 240;
    int selected_ = -1;  // line under the mouse or chosen with the keys
    int hover_ms_ = 0;
    int clock_ms_ = 0;  // for the pulsing frame
    bool dirty_ = true, quit_ = false;
    int money_ = 0;  // of the campaign account
    Ware ware_ = Ware::kBooster;
    int item_ = 0, price_ = 0;  // the one the professor names a price for
    bool haggled_ = false;      // the price is that of the slot machine
    std::optional<Bandit> bandit_;
    std::string banner_, receipt_;  // on screen; what the last purchase's will say
    int spy_price_ = -1;            // of the information, -1 while none is named
    std::vector<std::string> sounds_, unbuilt_;
    int start_ = 0, loaded_ = 0;
    std::string save_folder_;
    std::optional<Report> report_;  // of the mission won last
    std::string said_;              // the label of the bubble on screen
    std::string name_;              // of the game being saved
    int slot_ = 0;
    bool typing_ = false;
    bool list_ = false;  // the bubble is a list with a heading
    bool in_mission_ = false;
    Leave leave_ = Leave::kNone;
    OptionValues options_;
    bool options_changed_ = false;
    int held_ = 0;  // direction of the button held over a slider
};

}  // namespace rr
