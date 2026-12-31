// The view of a mission: the map with the main bases and their vortex, the robots, the camera and its flight to the
// own base at the start, the commands of the player (select, send, group), the build screen and what the view shows of
// the production. The numbers come from adjust.ini and reflux.ini, the behaviour is read from rr_soft.exe
// (docs/exploration.md).
#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "assets/font.h"
#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/pak.h"
#include "game/hearing.h"
#include "game/option_values.h"
#include "game/preview.h"
#include "game/rain.h"
#include "game/snow.h"
#include "game/speakers.h"
#include "game/world.h"
#include "platform/window.h"
#include "re/scale.h"

namespace rr {

// What steers the camera, as held down in one frame of the game.
struct Controls {
    bool left = false, right = false, up = false, down = false;
    bool turn_left = false, turn_right = false, zoom_in = false, zoom_out = false, tilt_up = false, tilt_down = false;
};

// The keys held (virtual key codes) and the pointer in the picture of width x height: arrows and the edges of the
// picture scroll, Del and Page Down turn, Insert and Page Up zoom, Home and End tilt. A pointer outside the picture
// does nothing. With the modern controls their four keys scroll too.
Controls controls_of(const std::set<int>& keys, int x, int y, int width = 640, int height = 480,
                     const ModernControls& modern = {});

// The camera values of adjust.ini. Throws std::runtime_error if one is missing.
struct CameraRules {
    float zoom_speed, rotate_speed, rotate_speed_factor, scroll_speed, view_speed, view_accuracy;
    float max_zoom, min_zoom, board_frame, camera_move_speed, camera_z, camera_view_angle, camera_rot_angle;
};
CameraRules parse_camera_rules(const std::vector<uint8_t>& adjust_ini);

// One frame of the game on a map of width x height cells.
void steer(Camera& camera, const Controls& controls, const CameraRules& rules, int width, int height);

// The frames the game runs per second. The original has no limit of its own and runs with the screen.
// ponytail: fixed; measure the original on a real screen if the speed of camera and vortex feels wrong.
constexpr int kFramesPerSecond = 60;

// The picture of the mission in a frame, as rr_soft.exe 1.08 has it: cut to 0.5 to 637.5 across and 0.5 to 477.5 down,
// the eye at column 319 and row 239, the focal length 637 across and 596.25 (477 / 0.8) downwards. A picture of
// width x height larger than 640x480 has the same eye in its middle and shows more.
inline View game_view(float x, float y, float scale, int width = 640, int height = 480) {
    return {width - 3, height - 3, x + 0.5f * scale, y + 0.5f * scale, scale, 596.25f / 637, true, 637};
}

// The light from the sides +x, -x, +y, -y, above and below, each a colour.
using Sides = std::array<uint32_t, 6>;
constexpr Sides kBuildLight{0, 0xFFFFFF, 0, 0xFFFFFF, 0xFFFFFF, 0};

// The screen box of a robot: what a click has to hit and where its brackets are drawn.
struct Box {
    int x1, y1, x2, y2;
};

class Credits;

class Mission {
    friend class Credits;  // the last pages of the game are played on a map of their own (level 0)

public:
    // Mission level of a side (0 Red Star, 1 Terraflux). The textures go into the renderer, which also draws.
    // Throws std::runtime_error.
    // boosters: a bit for each one the player owns.
    // since_warning, if given, counts the ticks since the last warning about the own base and outlives the mission.
    // view, if given, names a map of maps/ that is shown alone, without robots and rules; side and level are then 0.
    Mission(const PakSet& paks, int side, int level, Renderer& renderer, const Purchases& bought = {},
            int* since_warning = nullptr, const std::string& view = {});

    // One frame of the game, with 5 ticks of the world in 8 frames. The controls have no effect while the camera still
    // flies to the base.
    void frame(const Controls& controls);
    // The size of the picture in pixels of the original, at least 640x480. A larger one shows more of the map, the
    // interface keeps to its corners and the build screen stands in the middle.
    void set_size(int width, int height);
    int picture_width() const { return picture_width_; }
    int picture_height() const { return picture_height_; }
    // One event of the mouse or keyboard, x and y in that picture, with the keys held. The left button selects
    // by click and by frame and sends the selected robots, the right one deselects, 1 to 6 bring a group back, with
    // Shift they keep one. Space opens the build screen: a click takes a weapon or legs, a click on the robot in the
    // middle or Enter orders it; space, Esc or the right button close it. Shift+W+N wins and Shift+L+S loses, the
    // cheats of the original. Once won or lost the mission only takes Enter, which ends it. Does nothing in a mission
    // without rules.
    void input(const Event& event, const std::set<int>& held);
    // With them on (modern_controls.cpp) the right button orders and the left one only selects, the wheel zooms, the
    // middle button turns and tilts, their key and a click march a group that fights on its way, and Ctrl keeps a
    // group.
    void set_modern(const ModernControls& modern) {
        modern_ = modern;
        if (!modern_.on) arming_ = turning_ = false;
    }
    // How the map is drawn. The keys F, M and S change it.
    void set_picture(const PictureOptions& options) { options_ = options; }
    const PictureOptions& picture_options() const { return options_; }
    // Indices into world()->robots().
    const std::set<size_t>& selected() const { return selected_; }
    // Empty if the robot is not in the picture.
    std::optional<Box> box_of(const Robot& robot) const;
    // The picture at (x, y) of the open frame, scale times as large, black around it.
    void draw(float x = 0, float y = 0, float scale = 1);

    // The robots and their rules; null on a map shown alone, which has none.
    World* world() { return world_ ? &*world_ : nullptr; }
    size_t ribbons() const { return ribbons_.size(); }  // behind heat guided rockets and the eraser, for the tests
    // Where the fire balls are that burn or are about to, x, y and height, for the tests.
    std::vector<std::array<float, 3>> fire_balls() const {
        std::vector<std::array<float, 3>> out;
        out.reserve(bursts_.size());
        for (const Spot& ball : bursts_) out.push_back({ball.x, ball.y, ball.z});
        return out;
    }
    // rr_soft.exe 0x43f6f0: the height a projectile leaves at, `level` under the top of the weapon.
    float under_top(const Robot& robot, float level) const;
    // How high a rocket of either kind or a pulse is, `age` ticks after it left.
    float flight(const Robot& from, int weapon, int age) const;

    const Camera& camera() const { return camera_; }
    // As the options page has them.
    void set_speeds(const CameraSpeeds& speeds) {
        rules_.scroll_speed = static_cast<float>(speeds.scroll);
        rules_.rotate_speed = static_cast<float>(speeds.rotate);
        rules_.zoom_speed = static_cast<float>(speeds.zoom);
    }
    const Snow* snow() const { return snow_ ? &*snow_ : nullptr; }
    const Rain* rain() const { return rain_ ? &*rain_ : nullptr; }
    // What sounds for as long as it is asked for: the rain, ill robots, whirlwinds.
    std::vector<Cue> going_sounds() const;
    // Where the things now are that a sound goes along with, by the source of its cue.
    std::map<uint32_t, Place> moving_sources() const;
    bool flying() const { return flight_ < 1; }
    // Puts the camera somewhere and ends the flight.
    void look(const Camera& camera);
    // No shake from a blown base: for the autopilot of the tests, whose strategies any turn of the camera upsets.
    void hold_still() { shakes_ = false; }
    // The map alone, without brackets, small map, money, bars and lines of text: for a picture to show around.
    void hide_hud() { hud_ = false; }
    // The build screen is open instead of the map; the game goes on behind it.
    bool building() const { return building_; }
    // Where the 640x480 of that screen lies in the frame, if draw() puts the picture at `picture`.
    re::Fit shop_place(const re::Fit& picture) const {
        return {picture.scale, picture.x + static_cast<float>(inset_x()) * picture.scale,
                picture.y + static_cast<float>(inset_y()) * picture.scale};
    }
    // P: the game stands still, the camera and the commands do not.
    bool paused() const { return paused_; }
    // F1: the list of keys is over the picture.
    bool helping() const { return help_; }
    // D was pressed since the last call: the picture now on screen is to be saved.
    bool take_screenshot_request() { return std::exchange(picture_due_, false); }
    // Won or lost and the message put away with Enter.
    bool ended() const { return ended_; }
    // How long the game has run.
    int seconds() const { return frames_ / kFramesPerSecond; }
    // The weapon and legs chosen there, as the numbers of reflux.ini.
    std::pair<int, int> chosen() const { return {chosen_weapon_, chosen_legs_}; }
    int chosen_booster() const { return chosen_booster_; }  // -1 none
    // What the build screen says about the part the pointer has rested on: its name, then "label value" line by line.
    // Empty while nothing shows.
    std::vector<std::string> description() const;
    // Frames the build screen was open so far: its models turn and walk with them.
    int spin() const { return spin_; }
    // The messages on the mission view, the oldest first.
    const std::deque<std::string>& messages() const { return messages_; }
    // Sounds to start since the last call.
    std::vector<Cue> take_sounds() { return std::exchange(sounds_, {}); }
    // The number of the frame on screen, which the vortex and the diamonds turn with.
    int frames() const { return frames_; }
    void set_frames(int frames) { frames_ = frames; }
    // The one colour a robot at (x, y) was lit with in the last picture.
    uint32_t robot_light(float x, float y) const;

private:
    // A model whose parts move with its .msa.
    struct Animated {
        // Per frame a triangle list for every material, about the origin of the model.
        std::vector<std::vector<std::vector<Scene::Point>>> frames;
        std::vector<float> top;               // per frame the height of the highest vertex of the .msh
        std::vector<float> lowest;            // per frame what stands it on the height it is drawn at
        std::vector<Scene::Batch> batches;    // one per material
        std::vector<std::vector<int>> owner;  // per material the object of the mesh each triangle belongs to
        uint32_t last = 0;                    // the material of the last face of the mesh
        // All pictures of the materials that name a sequence (the tracks of the caterpillar), by material.
        std::vector<std::pair<size_t, std::vector<Scene::Batch>>> sequences;
        // Which of them batches shows from now on, counted on from the first (rr_soft.exe 0x4224f0).
        void show(int picture) {
            for (const auto& [material, pictures] : sequences) batches[material] = pictures[picture % pictures.size()];
        }
    };
    // The weapon or the legs of a robot, from reflux.ini.
    struct Part {
        Animated model;
        float pivot_z = 0;
        int loop_begin = 1, loop_end = 30;  // the frames a walk repeats
        // The textures of the materials by palette level, for the levels the appear effect uses.
        std::array<std::vector<Scene::Batch>, 16> glows;
        std::optional<Scene::Batch> shadow;  // made when it is first drawn, see shadow_of()
    };
    // A font of the game, its letters put into textures when first written.
    struct Letters {
        std::unique_ptr<Font> font;
        std::array<std::optional<std::array<int, 5>>, 256> glyphs;  // texture (-1: none), width, height, top, advance
        bool solid = false;  // the letters are a white mask: the colour given to write() is the colour seen
    };
    // A sprite of the game: its frames lie in a grid in one texture.
    struct Sprite {
        Scene::Batch batch;
        int columns = 1, rows = 1, count = 1;
    };
    // How a robot stands in the world: what draws it, and draws it again where it was.
    struct Stance {
        float x, y, z, height;  // its feet and the seat of its weapon
        float turn, aim;        // of the legs and of the weapon
        float size;             // of the weapon: it grows out of an unfolding cube
        Part* legs;
        int frame, swing;  // the pictures of the legs and of the head
    };
    // Something in the world that ages with the ticks: a fire, a puff of smoke, the light of an explosion.
    struct Spot {
        float x, y, z;
        int age;  // ticks, below 0: not there yet
    };
    // The dust a landing throws up, about that point.
    struct Dust {
        float x, y, z, scale;
        int age;  // ticks
    };
    // A piece of a destroyed robot: the triangles of one object of a mesh about their middle, on their way down.
    struct Shard {
        Scene::Batch* batch;  // of the model it comes from
        std::vector<Scene::Point> points;
        float x, y, z, dx, dy, dz, turn, spin;
        int age;
        // Every eighth object of a destroyed robot trails smoke (rr_soft.exe 0x48c4e4): the newest place first, one
        // taken up every second tick, and how bright the piece still is (it halves with every bounce and every tick at
        // rest).
        bool trailed = false;
        int glow = 255;
        std::array<std::array<float, 4>, 16> places{};
    };
    void load_effects(const PakSet& paks);
    void advance_effects();
    float jitter(float spread);  // -spread to spread, from seed_
    void advance_shards();
    void advance_robot_effects(const World& world);
    void advance_bases(const World& world);
    void burst(const World& world, const Blast& blast);
    void burst_nuke(const World& world, const Blast& blast);
    void blow_up(const Robot& robot, const Blast& blast);
    float burst_level(const Robot& bearer, const Blast& blast, int weapon) const;
    void burst_on_robot(const Robot& robot, const Blast& blast);
    // How a model falls apart: raised by z, turned by turn, its objects numbered on from first.
    struct Breakup {
        float z = 0, turn = 0;
        int first = 0;
    };
    void shatter(const Robot& robot, Animated& model, int picture, const Breakup& breakup);
    std::vector<Flash> flashes() const;
    std::vector<Lamp> lamps() const;
    // The light of the shockwaves of the bases, on robots and obstacles.
    std::vector<Lamp> wave_lamps() const;
    void draw_waves(const View& view);
    void draw_cars(const World& world, const View& view);
    // The green glows over pressed floor switches: their light, and their mesh.
    void light_switches(std::vector<Flash>& floor, std::vector<Lamp>& lamps) const;
    void draw_switches(const View& view);
    void draw_shield(const View& view);
    void shake_camera();
    void draw_effects(const View& view);
    struct Facing;
    void draw_rings(float x, float y, float high);
    void draw_bonuses(const Grid& grid, const View& view);
    void draw_shards(const View& view, const Facing& facing);
    void draw_marks(const Facing& facing, const Robot& r, size_t i);
    void draw_muzzles(const View& view, const Robot& r, size_t i);
    void draw_fields(const World& world);
    void draw_shot(const World& world, const View& view, const Facing& facing, const Shot& shot);
    void draw_zap(const View& view, const Robot& r, const Shot& shot);
    void draw_beam(const View& view, const Facing& facing, const std::vector<Robot>& robots, const Shot& shot);
    void draw_comet(const View& view, const Facing& facing, const Shot& shot);
    void draw_orbs(const View& view, const Facing& facing, const Shot& shot);
    void draw_projectile(const View& view, const Facing& facing, const std::vector<Robot>& robots, const Shot& shot);
    void draw_trails(const Facing& facing);
    void draw_ribbons(const View& view);
    void draw_fire(const World& world, const Facing& facing);
    void draw_snow(const Facing& facing);
    void draw_rain(const Facing& facing);
    void draw_souls(const World& world, const View& view);
    void draw_soul(const World& world, const Soul& soul, const View& view);
    void draw_dust(const View& view);
    void draw_puddles(const View& view);
    Animated load_animated(const PakSet& paks, const std::string& model, const std::string& animation, float scale,
                           int level) const;
    Part load_part(const PakSet& paks, const std::vector<uint8_t>& reflux, const std::string& section) const;
    Part load_part(const PakSet& paks, const std::string& model, const std::string& animation, float scale) const;
    // What stands for the legs of a robot and which of its pictures: those of an opening cube are a model of their own.
    std::pair<Part*, int> legs_of(const Robot& robot);
    void load_commands(const PakSet& paks);
    // Where the weapon of the robot sits in this picture of its walk, and that picture.
    std::pair<int, float> pose(const Robot& robot) const;
    // One frame of the model, turned about its origin and put at (x, y, z).
    void put(Animated& model, int frame, float x, float y, float z, float turn, uint32_t light, bool glow,
             const Camera& camera, const View& view, const Sides* sides = nullptr,
             std::vector<Scene::Batch>* skin = nullptr, float size = 1);
    // The light of the ground at a point with what flashes there, scaled and raised.
    uint32_t light_at(float x, float y, float mult, float add, const std::vector<Flash>& flashes = {}) const;
    void draw_robots(const World& world, const View& view);
    void draw_shadows(const World& world, const View& view);
    const Scene::Batch& shadow_of(Part& part, bool alien);
    // Things that stand in the world and take the light of the fire like the robots: the letters of the credits.
    struct Prop {
        Scene::Batch batch;  // its points in the world
        std::array<float, 3> at;
    };
    std::vector<Prop> props_;
    bool ground_ = true;  // the credits show none, only black
    Stance stance(const World& world, const Robot& robot);
    float height_at(float x, float y) const;
    float stand(float x, float y) const;    // the z of a robot there
    float stand(const Robot& robot) const;  // the same, hovering or swimming
    // The cell of the ground under a point of the picture.
    std::optional<Tile> ground_cell(int x, int y) const;
    std::optional<size_t> robot_at(const World& world, int x, int y) const;
    bool own_selected(const World& world) const;
    void click(World& world, int x, int y, bool ctrl);
    void input_when_over(const Event& event);
    void move_pointer(const World& world, const Event& event);
    void press(World& world, const Event& event, const std::set<int>& held);  // the left button goes down
    void right_click(const Event& event);
    // The selected own robots go after the enemy.
    void attack_selected(World& world, size_t enemy);
    // True: the event was one of the modern controls and is done.
    bool modern_input(World& world, const Event& event, const std::set<int>& held);
    // Sends the selected own robots to the cell; they stop for every enemy their heads find on the way.
    void attack_move(World& world, Tile cell);
    void march(World& world);  // one tick of those
    void zoom(float notches);
    // Heading and pitch further by so much, in 256ths of a turn.
    void orbit(float turn, float tilt);
    void draw_modern_help(float x, float y, float scale);
    void drag(const World& world, int x, int y);
    void group(const World& world, size_t number, bool keep);
    void draw_mark(const View& view);
    // Brackets, life bars and the frame being drawn with the mouse; (x, y) and scale as in draw().
    void draw_selection(float x, float y, float scale);
    void draw_pointer(float x, float y, float scale);

    // The map display of the view.
    void load_minimap();
    // The map display's picture as the map is shown now.
    Image minimap_image() const;
    // The point of the world under a point of the picture on the map display.
    std::optional<std::array<float, 2>> on_minimap(int x, int y) const;
    void draw_minimap(float x, float y, float scale);
    // Sends the selected own robots to a cell inside the border and marks it; false if nothing was sent.
    bool send(World& world, Tile cell);
    // The name of the robot the pointer has rested on.
    void draw_tooltip(float x, float y, float scale);
    // A new message line with its sound; a quiet one has none.
    void say(std::string text, bool quiet = false);
    void sound(const char* name, int volume = 0);  // from everywhere, a name in wav/
    void sound_at(const char* name, const Place& at, uint32_t source = 0);
    Place place_in_world(const Robot& robot) const;
    Place place_in_world(const Shot& shot) const;
    Place soul_at(const Soul& soul) const;
    void advance_sounds();
    // The status lines of the last tick and their sounds. Before advance_effects: the warning about the base goes above
    // the line of the stage it loses.
    void announce(const World& world);

    void load_shop(const PakSet& paks);
    void open_shop();
    // How far the 640x480 of the build screen lies inside a larger picture, and the view of the map in the picture.
    int inset_x() const { return (picture_width_ - 640) / 2; }
    int inset_y() const { return (picture_height_ - 480) / 2; }
    View map_view(float x, float y, float scale) const {
        View view = game_view(x, y, scale, picture_width_, picture_height_);
        view.mipmaps = options_.mipmaps;
        // Blended texels need the place of each pixel, the pairs give two of them the same.
        view.pairs = view.pairs && !options_.filter;
        return view;
    }
    // What a key does beside the commands of the robots (mission_keys.cpp).
    void key_command(int key, const std::set<int>& held);
    void fly_to(const Camera& camera);
    void draw_overlay(float x, float y, float scale);
    void shop_input(World& world, const Event& event);
    void order(World& world);
    // Messages and the line of the production, one tick or frame further.
    void advance_hud(const World& world, size_t robots_before);
    void draw_shop(float x, float y, float scale);
    // The part of the build screen under a point: a weapon by its number, legs from kParts on, a booster the player
    // owns from 2 * kParts on, -1 none offered there.
    int part_under(int x, int y) const;
    // Name and values of the part the pointer has rested on.
    void draw_description(float x, float y, float scale);
    void draw_hud(float x, float y, float scale);
    // The energy of the main bases in the lower right corner.
    void draw_energy(float x, float y, float scale);
    // The tip line at the foot of the picture: a number of lang.ini.
    void draw_tip(float x, float y, float scale, int number);
    void draw_end(float x, float y, float scale);
    bool over() const { return world_ && world_->outcome() != Outcome::kRunning; }
    // Rectangle of the 640x480 picture, the last column and row included.
    void fill(int texture, float x, float y, float scale, int x1, int y1, int x2, int y2);
    // The corner brackets about a box, their legs length pixels long.
    void corners(int texture, float x, float y, float scale, const Box& box, int length);
    // Text of code page 1252 with the pen at (tx, ty) of the 640x480 picture; returns its width. light tints it.
    int write(Letters& letters, float x, float y, float scale, int tx, int ty, const std::string& text,
              uint32_t light = 0xFFFFFF, bool shadow = true);
    const std::array<int, 5>& glyph(Letters& letters, uint8_t c);

    Renderer& renderer_;
    const MaterialTable names_;  // of the models
    CameraRules rules_{};
    Scene scene_;
    int width_ = 0, height_ = 0;  // of the map, in cells
    std::vector<Base> bases_;
    bool paused_ = false, help_ = false, picture_due_ = false;
    std::array<std::optional<Camera>, 4> stored_;  // by F5 to F8
    int dim_texture_ = 0;                          // a checkerboard over the whole picture
    void sync_bases();
    std::vector<Animated> rings_, diamonds_;
    std::optional<World> world_;
    std::map<int, Part> weapons_, legs_;  // by their number in reflux.ini
    Part cube_;                           // robots/cube.msh, what a cube unfolds to
    float light_mult_ = 0, ambient_ = 0;  // of the robots
    int ticks_due_ = 0;                   // eighths of a tick

    // The fighting in the picture.
    Sprite fire_, smoke_, spark_, magnet_, glow_, danger_, muzzle_, bolt_, pulsar_, zap_, shield_, aura_, oil_, glue_,
        field_;
    // What glows about a projectile: effect/flara1a to 6a, blast1, 3, 5 and 6.
    std::array<Sprite, 10> shines_;
    // The smoke behind a rocket of the launcher or the alien head or behind one of the balls of the infector, the
    // newest place first. It outlives its projectile for a few ticks.
    struct Trail {
        uint32_t shot;
        std::vector<std::array<float, 4>> at;  // x, y, z and how far it rises a tick: 8 places, 10 behind an alien one
        std::array<float, 3> last;             // the place last taken up
        int skip;                              // the newest places that are not drawn
        int orb = -1;                          // which ball of the infector, -1 behind a rocket
        bool alien = false;                    // behind the rocket of the alien head
    };
    // Where the balls of a projectile of the infector are: three, one with the weapon bonus.
    std::vector<std::array<float, 3>> orbs(const Shot& shot) const;
    // The height a shot without a height of its own has over (x, y), that of the weapon it was aimed at.
    float seat_at(const std::vector<Robot>& robots, const Shot& shot, float x, float y) const;
    // The two beams of the boosted laser (effect/laser) and the smoke at their end (effect/smoke1); the little model
    // in each ball of the infector (effect/bullet).
    Sprite long_beam_, beam_smoke_;
    Animated bullet_;
    std::vector<Trail> trails_;
    // The ribbon behind a heat guided rocket or a projectile of the eraser, effect/bluetr: a ring of places, the newest
    // at head. It too outlives its projectile.
    struct Ribbon {
        uint32_t shot;
        std::vector<std::array<float, 3>> at;
        float width, fade;          // at the newest piece, and how much of its light a piece has of the one before
        std::array<float, 3> last;  // the place last taken up
        unsigned pushed = 0;
        int head = 0, skip = 0;  // the newest pieces that are not drawn
        // The eraser: the steps taken up, the heights it starts from and comes down to.
        int steps = 0;
        float from = 0, to = 0, head_height = 0;  // and the height it is at
    };
    std::vector<Ribbon> ribbons_;
    void take_up(Trail& trail, int ticks);
    static void push(Ribbon& ribbon, const std::array<float, 3>& place);
    void advance_trails(const World& world);
    void follow_eraser(const World& world, const Shot& shot, std::vector<uint32_t>& flying);
    void follow_orbs(const World& world, const Shot& shot, std::vector<uint32_t>& flying);
    void follow_rocket(const World& world, const Shot& shot, std::vector<uint32_t>& flying);
    Sprite ribbon_;
    Animated rocket_, speed_bonus_, weapon_bonus_;
    Animated comet_;  // the projectile of the eraser
    // The nitrogrenade: its model, the cloud where it bursts and the ice over a frozen robot.
    Animated granat_, cloud_;
    Sprite frost_;
    struct Cloud {
        float x, y, z;
        int age;
    };
    std::vector<Cloud> clouds_;
    Animated tornado_;  // the whirlwind of a holo head
    Part big_flash_;    // effect/chaingun.msh, the muzzle flash of the chain gun with the weapon bonus
    // Per robot with the speed bonus how it stood after the last ticks, the newest first: its afterimages.
    std::vector<std::deque<Stance>> past_;
    Animated flame_;                          // of the jet packs
    float flame_level_ = 0, flame_from_ = 0;  // how far below them it hangs, and the height it burns from
    std::vector<Spot> bursts_, booms_;
    std::vector<Dust> dusts_;
    std::array<Sprite, 12> dust_;  // every other picture of the smoke, elemtxt/dymek/s3 to s25
    // The ring of a shockwave: its mesh, and its texture at the palette levels a glow of 0 to 255 alpha can have.
    Animated wave_;
    Part switch_glow_;  // effect/sw-glow.msh
    // Mission A16: the five parts of the glow of its switches (effect/alien-d, r, m, l, u) with their places
    // (alien_switch_1 to 5), and the beam of its laser shield (effect/pipe).
    std::vector<Part> alien_glows_;
    std::array<std::array<float, 2>, 5> alien_places_{};
    Animated beam_;
    float beam_stretch_ = 0, beam_shift_ = 0;
    std::array<float, 3> beam_levels_{};
    Part car_;  // effect/taran.msh
    struct {
        float radius = 0, mult = 0;
        uint32_t least = 0;
    } car_light_;               // adjust.ini: taran_light_radius, taran_static_light_mult, taran_ambient
    std::optional<Snow> snow_;  // of Red Star 14
    Sprite flake_;              // effect/snow, four pictures
    std::optional<Rain> rain_;  // of Red Star 5
    Sprite drop_, splash_;      // effect/ice for a drop, effect/rain with four pictures where it lands
    struct {
        float dx = 0, dy = 0, level = 0, turn = 0, range = 0;  // adjust.ini: switch_*
    } switch_;
    std::array<Scene::Batch, 16> wave_glows_{};
    int shake_ = 0;  // pictures the camera still shakes
    bool shakes_ = true;
    bool hud_ = true;
    std::array<int, kPlayers> shown_stages_{3, 3, 3, 3};
    std::vector<Shard> shards_;
    std::vector<Lamp> lamps_;   // only while the robots are drawn
    std::vector<Flash> floor_;  // what flashes on the ground in this picture
    uint32_t seed_ = 0;
    float ring_x_ = 0, ring_y_ = 0, ring_z_ = 0, diamond_z_ = 0, diamond_speed_ = 0;
    int black_ = 0;
    Camera camera_{}, from_{}, to_{};
    float flight_ = 0;  // 0 to 1
    int picture_width_ = 640, picture_height_ = 480;
    int frames_ = 0;
    // The cut map of the last mission: the pictures since the last rows came up, -1 while they are cut away.
    static constexpr int kCutRow = 63;
    bool cut_ = false;
    int opened_ = -1;
    void cut_map();  // once a frame: opens the map and holds the camera inside it
    bool ended_ = false;

    PictureOptions options_;

    // The commands of the player.
    ModernControls modern_;
    bool arming_ = false;   // the key of the attack-move came: the next left click is its goal
    bool turning_ = false;  // the middle button is down, last seen at (turn_x_, turn_y_)
    int turn_x_ = 0, turn_y_ = 0;
    float tilt_due_ = 0;  // of the middle button, less than a whole step of the pitch
    struct March {
        Tile to;
        bool fighting = false;
    };
    std::map<size_t, March> marches_;  // robots on an attack-move
    std::set<size_t> selected_, before_drag_;
    std::array<std::vector<size_t>, 6> groups_;
    bool pressed_ = false, dragging_ = false, add_ = false;  // add_: Ctrl was down when the button went down
    int pointer_x_ = -1, pointer_y_ = -1, press_x_ = 0, press_y_ = 0;
    Tile mark_{};
    int mark_frame_ = -100;
    bool mark_red_ = false;
    std::array<int, 4> pointers_{};                       // textures: mouse1 to mouse4.pcx
    std::array<Scene::Batch, 2> marks_{};                 // the ring of the click mark: green, red
    std::array<std::array<int, 2>, kPlayers> colours_{};  // textures per player: frame and filling
    std::array<uint32_t, kPlayers> fill_{};               // FillColor of the players
    int white_ = 0, yellow_bar_ = 0;
    int map_texture_ = 0;
    std::optional<size_t> hover_;  // the robot under the pointer
    int hover_since_ = 0;          // frame it came under it

    // The build screen and the production on the view.
    std::string lang_;
    Letters yellow_, red_, small_, big_;  // eusml1, eusml3, plain, bigfont
    Letters name_;                        // eusml2: the name of a described part
    // The description of a part: its lines are labels and values, row by row.
    struct Description {
        std::string name;
        std::vector<std::pair<std::string, std::string>> rows;
    };
    std::array<Description, 2 * kParts + kBoosters> descriptions_;
    unsigned owned_ = 0;  // boosters of the player, a bit each
    std::array<Animated, kBoosters> booster_models_;
    int chosen_booster_ = -1;
    uint32_t category_colour_ = 0, value_colour_ = 0;
    int underline_ = 0, grey_ = 0, energy_scale_ = 0;  // textures
    int popup_frames_ = 0;                             // hint_initial_popup_time
    int part_ = -1, part_since_ = 0;                   // under the pointer, and the frame it came there
    int shop_picture_ = 0, shop_pointer_ = 0, line_red_ = 0, box_red_ = 0, box_line_ = 0;
    bool building_ = false;
    int chosen_weapon_ = -1, chosen_legs_ = -1;
    int spin_ = 0, openings_ = 0;
    int hint_ = 0;            // the number in lang.ini of the tip line, 0 without
    int ordered_at_ = -1000;  // frame of the last order or refusal
    int line_at_ = -1000;     // frame the red line of an accepted order started
    std::string notice_;      // "Robo bestellt" or "kein Geld"
    std::deque<std::string> messages_;
    int message_frames_ = 0;  // until the oldest message goes
    int own_since_warning_ = 0;
    int* since_warning_ = &own_since_warning_;  // ticks since "base under attack"
    int warning_pause_ = 0, alarm_delay_ = 0;   // bua_timeout, alarm_sound_delay
    int alarm_ = 0;                             // ticks until the alarm sounds again
    int progress_ = 0;                          // of the robot being built, 0 to 50
    std::vector<Cue> sounds_;
    std::vector<Speaker> speakers_;
    // By robot: the ticks the bullets of a chain gun still glance off it, and whether its cell is a liquid, -1 unknown.
    std::vector<int> ringing_, in_liquid_;
};

}  // namespace rr
