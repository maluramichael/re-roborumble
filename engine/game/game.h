// The whole game on screen: the menu, a mission and the doors of the original between them. It takes the events of a
// player and runs 60 frames a second, so the program and the tests drive it alike.
#pragma once
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "game/backdrop.h"
#include "game/credits.h"
#include "game/films.h"
#include "game/internal_menu.h"
#include "game/layout.h"
#include "game/menu.h"
#include "game/mission.h"

namespace rr {

class Game {
public:
    // Saved games lie in save_folder. With a folder of films they run before the menu and before a new campaign, as in
    // the original. last_side: see Menu; with one the doors open on the main menu. paks and renderer outlive the game.
    // Throws std::runtime_error.
    Game(const PakSet& paks, Renderer& renderer, std::string save_folder, std::string films_folder = {},
         int last_side = 0);

    void start_storm_drain();

    // The size of the frame the game is shown in, and whether a mission fills it (wide) or keeps the 640x480 picture of
    // the original. blur: beside the 640x480 pictures they show themselves, blurred, instead of black; a mission has
    // black there and so have the credits, whose ground is black. Without a call the frame is 640x480.
    void show_in(int width, int height, bool wide, bool blur);
    // One event of the mouse or keyboard, x and y in pixels of the frame; a pointer that left is at -1, -1. While the
    // doors move only the keys held are noted.
    void input(const Event& event);
    // 1/kFramesPerSecond of a second passes.
    void frame();
    // The picture into the open frame of show_in().
    void draw() { draw(layout_); }
    // The 640x480 picture at (x, y) of the open frame, scale times as large, for pictures no window shows.
    void draw(float x, float y, float scale) {
        Layout layout;
        layout.page = layout.view = {scale, x, y};
        draw(layout);
    }

    // The menu behind F10 (internal_menu.h): the settings, read and written through `store`, and with cheats the
    // teleporter. Without this call there is none. While it is open the game stands still.
    void add_internal_menu(re::menu::Store store, bool cheats);
    const InternalMenu* internal_menu() const { return internal_.get(); }  // null without
    // The settings were changed from outside the menu behind F10: it reads them again.
    void reload_settings_menu() {
        if (internal_) internal_->reload();
    }
    // The map the teleporter has just led to, "menu" for the main menu; empty without a jump.
    std::string take_jumped() { return std::exchange(jumped_, {}); }

    Menu& menu() { return menu_; }
    const Films* films() const { return films_.get(); }        // null once they are over
    const Credits* credits() const { return credits_.get(); }  // after the last mission
    Mission* mission() { return mission_.get(); }              // null in the menu
    // Esc in a mission: the room is on screen, the mission stands still behind it.
    bool in_room() const { return room_; }
    bool doors() const { return step_ >= 0; }
    bool quit() const { return menu_.quit(); }
    // A map shown alone has no pointer of its own and shows the system's.
    bool system_pointer() const { return mission_ && !mission_->world() && !room_ && !internal_open(); }
    std::vector<Cue> take_sounds();
    // What goes on beside them for as long as it is asked for (the rain).
    std::vector<Cue> going_sounds() const;
    // The mission on screen or that of the credits, whose places are heard from its camera; null without.
    const Mission* heard() const { return credits_ ? &credits_->mission() : mission_.get(); }
    // The settings are open.
    bool paused() const { return internal_open(); }
    // The track of the CD for what is on screen, 0 for silence. One that does not repeat is followed by next_track().
    struct Music {
        int track = 0;
        bool repeats = false;
    };
    Music music() const;
    void next_track();
    std::vector<std::string> take_unbuilt() { return menu_.take_unbuilt(); }
    // The sound of the films as a WAV file, when it changes; empty for silence.
    std::optional<std::vector<uint8_t>> take_film_sound() { return std::exchange(film_sound_, std::nullopt); }

private:
    // What lies behind the doors once they are shut.
    enum class Behind { kRestart, kDebriefing, kOpen, kIntro };
    void start_mission(int level);
    void start_music(int level);
    void end_mission();                      // and give up its textures
    void start_campaign_mission(int level);  // with the film that goes before it
    void open_room();
    void menu_input(const Event& event);
    void teleport(const Jump& jump);
    bool internal_open() const { return internal_ && internal_->is_open(); }
    void start_films(int first, int end = Films::kShows);
    void end_films();  // once they are done
    void shut_doors(int level, Behind behind);
    int covered() const;  // how far each half of the door is in, 0 to 320
    void draw(const Layout& layout);
    void draw_doors(const Layout& layout);
    // A pointer event with its place in the 640x480 picture, or in that of the mission (kept inside it).
    Event on_page(Event event) const;
    Event on_map(Event event) const;
    // Gives a new mission the size of its picture and the place of the pointer.
    void enter_mission();
    void roll_credits();  // once the outro is over

    const PakSet& paks_;
    Renderer& renderer_;
    Menu menu_;
    Font big_;
    std::string films_folder_;
    std::unique_ptr<Films> films_;
    std::optional<std::vector<uint8_t>> film_sound_;
    std::unique_ptr<Credits> credits_;
    bool credits_due_ = false;  // the last mission is won: outro, credits, then the doors open
    std::unique_ptr<Mission> mission_;
    bool room_ = false;  // the menu is on screen over mission_ (Esc)
    // Ticks since the own base was last reported under attack. The original counts them from its start, over all
    // missions.
    int since_warning_ = 0;
    int level_ = 1;  // of mission_
    int track_ = 0;  // of the music in mission_
    std::unique_ptr<InternalMenu> internal_;
    int internal_texture_ = 0;
    std::string jumped_;
    std::optional<Report> report_;  // of mission_, once won
    std::set<int> held_;
    int pointer_x_ = -1, pointer_y_ = -1;  // in pixels of the frame
    Layout layout_;
    int menu_texture_ = 0, door_texture_ = 0, film_texture_ = 0;
    Backdrop menu_backdrop_, door_backdrop_, film_backdrop_, shop_backdrop_;
    size_t own_textures_ = 0;  // of the renderer: what lies beyond belongs to the mission
    int clock_ = 0;            // sixtieths of a millisecond
    int step_ = -1;            // frames the doors have moved, -1 without doors
    int faded_ = 0;            // frames the shut doors have darkened, before the intro
    bool closing_ = false;
    Behind behind_ = Behind::kOpen;
    std::vector<Cue> sounds_;
};

}  // namespace rr
