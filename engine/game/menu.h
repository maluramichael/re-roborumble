// The main menu of the game, which is a talk with the robot Zuom IV: the room of the briefing, the portraits, five
// buttons for the characters, the money and the bubbles of the talk, driven by common.dlg and the *.dlg of the
// character. The picture is composed here at 640x480, as the original draws it in software, and is the same for both
// renderers. No window and no files of its own: it reads from the PakSet and says which sounds to play.
#pragma once
#include <string>
#include <vector>

#include "assets/font.h"
#include "assets/pak.h"
#include "game/dialog.h"
#include "gfx/image.h"

namespace rr {

class Menu {
public:
    static constexpr int kWidth = 640, kHeight = 480;

    // Starts awake: Zuom IV has just greeted the player. Throws if a file of the menu is missing.
    explicit Menu(const PakSet& paks);

    void move(int x, int y);
    void click(int x, int y);
    // Virtual key code. Up/down choose a line, return or space take it or click the talk away, escape asks to quit.
    // The original has no keys in its menu; this is ours.
    void key(int vk);
    // Time passes: the name of a button appears after the pointer rested on it.
    void tick(int milliseconds);

    // The picture, repainted if something changed since the last call.
    const Image& picture();
    bool changed() const { return dirty_; }
    bool quit() const { return quit_; }
    // Sounds asked for since the last call, as names in the archives ("wav/menu1.wav").
    std::vector<std::string> take_sounds();
    // Commands and actions the engine cannot do yet, as they came up since the last call.
    std::vector<std::string> take_unbuilt();

private:
    enum class Kind { kNone, kTalker, kChoices, kSingle };
    struct Box {
        int left, top, right, bottom;  // inside of the bubble, right and bottom exclusive
        bool contains(int x, int y) const { return x >= left && x < right && y >= top && y < bottom; }
    };

    void talk_to(int character);
    void say(const std::string& label);
    void notice(const std::string& what);
    void choose(int line);
    void advance();
    Kind kind() const;
    Box box() const;
    int caption_height() const;
    int button_at(int x, int y) const;
    int line_at(int y) const;
    void paint();
    void paint_bubble(const Box& box, int tip_x, int tip_y);
    Image load(const std::string& name) const;

    const PakSet& paks_;
    Font text_, bright_;
    Image background_, leader_, cursor_, bullet_;
    std::vector<Image> portraits_, buttons_off_, buttons_on_;
    std::vector<std::string> names_;
    std::vector<Dialog> dialogs_;
    Variables variables_;
    Image picture_;
    Talk talk_, previous_;  // previous_: the choices a notice returns to
    int character_ = 0;
    int mouse_x_ = 420, mouse_y_ = 240;
    int selected_ = -1;  // line under the mouse or chosen with the keys
    int hover_ms_ = 0;
    int clock_ms_ = 0;  // for the pulsing frame
    bool dirty_ = true, quit_ = false;
    std::string money_;
    std::vector<std::string> sounds_, unbuilt_;
};

}  // namespace rr
