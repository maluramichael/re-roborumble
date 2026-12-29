#include "game/game.h"

#include <algorithm>
#include <cstdio>

#include "assets/picture.h"
#include "assets/text.h"
#include "re/vk.h"

namespace rr {
namespace {

constexpr const char* kDoorSound = "wav/door.wav";
// The tracks of the CD (rr_soft.exe 0x4e8740; adjust.ini: menu_track_no, first_game_track, last_game_track). A mission
// starts with one by its number and goes on through all of them, in a circle.
constexpr int kMenuTrack = 2, kFirstTrack = 3, kLastTrack = 9, kCreditsTrack = 8;
constexpr int kLevelBaseline = 110;  // of "LEVEL %d" on the door
constexpr int kShutStep = 30;        // the step_ at which closing doors have met
// What the teleporter's "everything" gives: the money, and every booster, base upgrade and invention.
constexpr int kAllMoney = 99999999;
constexpr Purchases kAllBought{(1u << kBoosters) - 1, (1u << kUpgrades) - 1, (1u << kInventions) - 1};
// Before the intro of a new campaign the original darkens the shut doors in 22 steps of at least 60 ms.
constexpr int kFadeFrames = 80;

bool points(Event::Type type) {
    return type != Event::Type::kKey && type != Event::Type::kKeyUp && type != Event::Type::kChar &&
           type != Event::Type::kBlur && type != Event::Type::kWheel;
}

// The event with its pointer in pixels of the picture that `fit` places, through the middle of the pixel of the frame
// as it was drawn. -1, -1, a pointer that left, stays.
Event in_picture(Event event, const re::Fit& fit) {
    if (!points(event.type) || (event.type == Event::Type::kMove && event.x < 0)) return event;
    event.x = static_cast<int>(std::floor(fit.to_virtual_x(static_cast<float>(event.x) + 0.5f)));
    event.y = static_cast<int>(std::floor(fit.to_virtual_y(static_cast<float>(event.y) + 0.5f)));
    return event;
}

}  // namespace

void Game::show_in(int width, int height, bool wide, bool blur) {
    layout_ = layout_of(width, height, wide, blur);
    if (mission_) mission_->set_size(layout_.width, layout_.height);
}

Event Game::on_page(Event event) const {
    return in_picture(event, layout_.page);
}

// A pointer moved beyond the picture of the mission stays at its edge and scrolls there; a click beside it keeps its
// place, to hit nothing.
Event Game::on_map(Event event) const {
    const Event at = in_picture(event, layout_.view);
    const bool left = event.type == Event::Type::kMove && event.x < 0;
    if (left || !points(at.type) || at.type == Event::Type::kClick || at.type == Event::Type::kRightClick) return at;
    Event kept = at;
    kept.x = std::clamp(at.x, 0, layout_.width - 1);
    kept.y = std::clamp(at.y, 0, layout_.height - 1);
    return kept;
}

void Game::enter_mission() {
    mission_->set_size(layout_.width, layout_.height);
    mission_->set_modern(menu_.options().modern);
    mission_->input(on_map({Event::Type::kMove, pointer_x_, pointer_y_, 0}), held_);
}

Game::Game(const PakSet& paks, Renderer& renderer, std::wstring save_folder, std::wstring films_folder, int last_side)
    : paks_(paks),
      renderer_(renderer),
      menu_(paks, std::move(save_folder), last_side),
      big_(paks.read("bigfont.pcx"), paks.read("bigfont.fnt")),
      films_folder_(std::move(films_folder)),
      menu_backdrop_(renderer),
      door_backdrop_(renderer),
      film_backdrop_(renderer),
      shop_backdrop_(renderer) {
    menu_backdrop_.set(menu_.picture());
    Image shop = decode_tga(paks_.read("effect/shop.tga"));
    for (uint32_t& pixel : shop.pixels)
        if ((pixel & 0xFFFFFF) == 0x00FF00) pixel = 0xFF000000u;  // the holes for the models, black behind them
    shop_backdrop_.set(shop);
    const CameraRules rules = parse_camera_rules(paks_.read("adjust.ini"));
    OptionValues options;
    options.camera = {static_cast<int>(rules.scroll_speed), static_cast<int>(rules.rotate_speed),
                      static_cast<int>(rules.zoom_speed)};
    menu_.set_options(options);
    menu_texture_ = renderer_.add_texture(menu_.picture());
    door_texture_ = renderer_.add_texture(menu_.picture());  // same size, painted when the doors are needed
    film_texture_ = renderer_.add_texture(menu_.picture());
    own_textures_ = renderer_.texture_count();
    if (menu_.last_side()) {
        // The original opens the doors on the main menu. Shut until the films are over; the next frame opens them.
        shut_doors(menu_.level(), Behind::kOpen);
        sounds_.clear();
        step_ = kShutStep;
    }
    // With a side the original shows the logos alone: the intro belongs to a new campaign.
    start_films(0, menu_.last_side() ? Films::kIntro : Films::kShows);
}

void Game::add_internal_menu(re::menu::Store store, bool cheats) {
    internal_ = std::make_unique<InternalMenu>(paks_, std::move(store), cheats);
    internal_texture_ = renderer_.add_texture(menu_.picture());  // same size, painted when the menu is open
    own_textures_ = renderer_.texture_count();
}

// Nothing is saved by a jump: the campaign only stands somewhere else, and only a slot picked in the room keeps it.
void Game::teleport(const Jump& jump) {
    end_mission();
    report_.reset();
    if (!jump.level) {
        jumped_ = "menu";
        return menu_.home();
    }
    const Level& to = *jump.level;
    jumped_ = to.map;
    if (!to.number) {
        // A map alone: the campaign of the menu stays as it is.
        mission_ = std::make_unique<Mission>(paks_, 0, 0, renderer_, Purchases{}, &since_warning_, to.map);
        start_music(0);
        enter_mission();
        return;
    }
    const int money = jump.kit == Kit::kCarried ? menu_.money()
                      : jump.kit == Kit::kFresh ? Menu::kStartMoney
                                                : kAllMoney;
    const Purchases bought = jump.kit == Kit::kCarried ? menu_.purchases()
                             : jump.kit == Kit::kFresh ? Purchases{}
                                                       : kAllBought;
    menu_.jump(to.side, to.number, money, bought);
    since_warning_ = 0;
    start_campaign_mission(to.number);
}

void Game::start_films(int first, int end) {
    if (films_folder_.empty()) return;
    films_ = std::make_unique<Films>(paks_, films_folder_, first, end);
    end_films();
}

void Game::end_films() {
    if (auto sound = films_->take_sound()) film_sound_ = std::move(sound);
    if (films_->done()) films_.reset();
}

void Game::input(const Event& from) {
    bool repeated = false;  // a key held down: the mission takes it once
    switch (from.type) {
        case Event::Type::kMove:
            pointer_x_ = from.x;
            pointer_y_ = from.y;
            break;
        case Event::Type::kKey:
            repeated = !held_.insert(from.key).second;
            break;
        case Event::Type::kKeyUp:
            held_.erase(from.key);
            break;
        case Event::Type::kBlur:
            held_.clear();
            break;
        default:
            break;
    }
    const Event event = on_page(from);  // for the menus and the films
    if (internal_) {
        // Not over the films, the credits or the doors. The end of a key held always gets there.
        const bool busy = films_ || credits_ || doors(), was_open = internal_->is_open();
        if ((was_open || !busy || event.type != Event::Type::kKey) && internal_->input(event)) {
            // A frame being drawn with the mouse ends: its button comes up over the menu.
            if (!was_open && internal_->is_open() && mission_) mission_->input({Event::Type::kBlur, 0, 0, 0}, held_);
            if (const std::optional<Jump> jump = internal_->take_jump()) teleport(*jump);
            return;
        }
    }
    if (films_) {
        const bool key =
            event.type == Event::Type::kKey && !repeated && (event.key == re::kVkEscape || event.key == re::kVkSpace);
        if (event.type == Event::Type::kMove && event.x >= 0) menu_.move(event.x, event.y);
        if (key || event.type == Event::Type::kClick || event.type == Event::Type::kRightClick) {
            films_->skip();
            end_films();
        }
        return;
    }
    if (credits_) {
        if (event.type == Event::Type::kKey && !repeated) credits_->key(event.key);
        return;
    }
    if (doors()) return;
    if (!mission_ || room_) return menu_input(event);
    const World* world = mission_->world();
    // rr_soft.exe 0x4047d5. On the build screen Esc closes that.
    if (event.type == Event::Type::kKey && event.key == re::kVkEscape && !repeated && world &&
        world->outcome() == Outcome::kRunning && !mission_->building())
        return open_room();
    const Event at = on_map(from);
    const bool click = at.type == Event::Type::kClick || at.type == Event::Type::kRightClick;
    const bool beside = click && (at.x < 0 || at.y < 0 || at.x >= layout_.width || at.y >= layout_.height);
    mission_->set_modern(menu_.options().modern);
    mission_->set_picture(menu_.options().picture);
    if (!repeated && !beside) mission_->input(at, held_);
    if (!(mission_->picture_options() == menu_.options().picture)) menu_.change_picture(mission_->picture_options());
    if (mission_->ended()) {
        const bool won = mission_->world()->outcome() == Outcome::kWon;
        shut_doors(level_ + won, won ? Behind::kDebriefing : Behind::kRestart);
    }
}

void Game::open_room() {
    // A frame being drawn with the mouse ends here.
    mission_->input({Event::Type::kBlur, 0, 0, 0}, held_);
    room_ = true;
    if (const Event at = on_page({Event::Type::kMove, pointer_x_, pointer_y_, 0}); pointer_x_ >= 0)
        menu_.move(at.x, at.y);
    menu_.pause_mission();
}

void Game::menu_input(const Event& event) {
    switch (event.type) {
        // The menu keeps its pointer where it left.
        case Event::Type::kMove:
            if (event.x >= 0) menu_.move(event.x, event.y);
            break;
        case Event::Type::kClick:
            menu_.click(event.x, event.y);
            break;
        case Event::Type::kRightClick:
            menu_.right_click(event.x, event.y);
            break;
        case Event::Type::kRelease:
        case Event::Type::kRightRelease:
        case Event::Type::kBlur:
            menu_.release();
            break;
        case Event::Type::kKey:
            menu_.key(event.key);
            break;
        case Event::Type::kChar:
            menu_.type(static_cast<char>(event.key));
            break;
        case Event::Type::kKeyUp:
        case Event::Type::kMiddleClick:
        case Event::Type::kMiddleRelease:
        case Event::Type::kWheel:
            break;
    }
    if (const int level = menu_.take_loaded()) {
        end_mission();
        shut_doors(level, Behind::kOpen);
    }
    if (menu_.take_new_campaign()) {
        end_mission();
        shut_doors(1, Behind::kIntro);
    }
    switch (menu_.take_leave()) {
        case Menu::Leave::kNone:
            break;
        case Menu::Leave::kResume:
            room_ = false;
            menu_.mission_over();
            mission_->input(on_map({Event::Type::kMove, pointer_x_, pointer_y_, 0}), held_);
            break;
        case Menu::Leave::kRestart:
            start_mission(level_);
            break;
    }
}

void Game::end_mission() {
    mission_.reset();
    room_ = false;
    menu_.mission_over();
    renderer_.drop_textures(own_textures_);
}

void Game::start_mission(int level) {
    end_mission();
    mission_ = std::make_unique<Mission>(paks_, menu_.side(), level, renderer_, menu_.purchases(), &since_warning_);
    enter_mission();
    level_ = level;
    report_.reset();
}

// A mission begun again after a loss keeps the music that plays (0x4045cd is only on the way from the menu).
void Game::start_music(int level) {
    track_ = kFirstTrack + std::max(level - 1, 0) % (kLastTrack - kFirstTrack + 1);
}

void Game::shut_doors(int level, Behind behind) {
    Image door = decode_tga(paks_.read("effect/door.tga"));
    const std::vector<uint8_t> lang = paks_.read("lang.ini");
    char text[64];
    // rr_soft.exe 0x4113a0: the last mission and what follows it have words of their own.
    const int words = level == 16 ? 508 : level == 17 ? 509 : 505;
    std::snprintf(text, sizeof(text), lang_text("\n" + std::string(lang.begin(), lang.end()), words).c_str(), level);
    big_.draw(door, 320 - big_.width(text) / 2, kLevelBaseline, text);
    renderer_.update_texture(door_texture_, door);
    door_backdrop_.set(door);
    step_ = 0;
    faded_ = 0;
    closing_ = true;
    behind_ = behind;
    sounds_.push_back({kDoorSound});
}

// Measured on the original: they speed up, shut in 30 frames and open in 15.
int Game::covered() const {
    if (closing_) return std::min(320, step_ * (3 * step_ - 2) / 8);
    return 320 - std::min(320, 3 * step_ * (step_ + 1) / 2);
}

void Game::frame() {
    if (internal_open()) return;
    if (films_) {
        films_->tick();
        end_films();
        return;
    }
    if (credits_due_) return roll_credits();
    if (doors()) {
        ++step_;
        if (closing_ && covered() >= 320 && behind_ == Behind::kIntro) {
            // They do not open again: the films, or the president, follow in their place.
            if (++faded_ == kFadeFrames) {
                step_ = -1;
                start_films(Films::kIntro);
            }
        } else if (closing_ && covered() >= 320) {
            if (behind_ == Behind::kRestart) {
                // rr_soft.exe 0x4d39a0: losing the last mission has a film of its own.
                if (level_ == 16) start_films(Films::kOutro2, Films::kOutro2 + 1);
                start_mission(level_);
            } else if (behind_ == Behind::kDebriefing) {
                end_mission();
                menu_.won(*report_);
                // 0x411230: outro and credits, then the hideout.
                if (level_ == 16) {
                    credits_due_ = true;
                    start_films(Films::kOutro, Films::kOutro + 1);
                }
            }
            closing_ = false;
            step_ = 0;
            sounds_.push_back({kDoorSound});
        } else if (!closing_ && covered() <= 0) {
            step_ = -1;
        }
        return;
    }
    if (mission_ && !room_) {
        mission_->set_speeds(menu_.options().camera);
        const Event at = on_map({Event::Type::kMove, pointer_x_, pointer_y_, 0});
        mission_->set_modern(menu_.options().modern);
        mission_->frame(controls_of(held_, at.x, at.y, mission_->picture_width(), mission_->picture_height(),
                                    menu_.options().modern));
        const World* world = mission_->world();
        if (!report_ && world && world->outcome() == Outcome::kWon)
            report_ = make_report(*world, parse_records(paks_.read("hiscores.dat"), menu_.side(), level_), level_,
                                  mission_->seconds());
        return;
    }
    clock_ += 1000;
    menu_.tick(clock_ / kFramesPerSecond);
    clock_ %= kFramesPerSecond;
    if (const int level = menu_.take_start()) start_campaign_mission(level);
}

void Game::start_campaign_mission(int level) {
    start_mission(level);
    start_music(level);
    // 0x404580: a film before the briefing of the last mission.
    if (level == 16) start_films(Films::kAliens, Films::kAliens + 1);
}

void Game::roll_credits() {
    if (!credits_) credits_ = std::make_unique<Credits>(paks_, renderer_);
    credits_->frame();
    if (!credits_->done()) return;
    credits_.reset();
    credits_due_ = false;
}

void Game::draw(const Layout& layout) {
    const float x = layout.page.x, y = layout.page.y, scale = layout.page.scale;
    renderer_.set_gamma(menu_.options().picture.gamma_value());
    if (films_) {
        if (films_->changed()) {
            renderer_.update_texture(film_texture_, films_->picture());
            film_backdrop_.set(films_->picture());
        }
        film_backdrop_.draw(layout, layout.page);
        renderer_.draw_quad(film_texture_, x, y, Menu::kWidth * scale, Menu::kHeight * scale);
        return;
    }
    if (credits_) return credits_->draw(x, y, scale);
    if (mission_ && !room_) {
        mission_->set_picture(menu_.options().picture);
        if (mission_->building()) shop_backdrop_.draw(layout, mission_->shop_place(layout.view));
        mission_->draw(layout.view.x, layout.view.y, layout.view.scale);
    } else {
        // While the doors shut on a game just loaded or a new one, the room as it was stays behind them.
        if (!(doors() && closing_ && (behind_ == Behind::kOpen || behind_ == Behind::kIntro)) && menu_.changed()) {
            renderer_.update_texture(menu_texture_, menu_.picture());
            menu_backdrop_.set(menu_.picture());
        }
        menu_backdrop_.draw(layout, layout.page);
        renderer_.draw_quad(menu_texture_, x, y, Menu::kWidth * scale, Menu::kHeight * scale);
    }
    if (doors()) draw_doors(layout);
    if (internal_open()) {
        if (internal_->changed()) renderer_.update_texture(internal_texture_, internal_->picture());
        renderer_.clear_depth();
        renderer_.draw_quad(internal_texture_, x, y, Menu::kWidth * scale, Menu::kHeight * scale);
    }
}

// Each half of the picture of the door slides in from its side, cut off at the edge of the picture. Where a mission
// shows beyond the 640x480 picture the halves come from the edge of the frame, their borders behind them.
void Game::draw_doors(const Layout& layout) {
    const int in = covered();
    if (in <= 0) return;
    renderer_.clear_depth();
    const float x = layout.page.x, y = layout.page.y, scale = layout.page.scale;
    const float beside = mission_ ? std::max(0.0f, (x - layout.view.x) / scale) : 0;
    const float above = mission_ ? std::max(0.0f, (y - layout.view.y) / scale) : 0;
    // From left to right in pixels of the picture.
    const auto strip = [&](float left, float right, float u0, float u1, float top, float bottom, uint32_t light) {
        const float a = x + left * scale, b = x + right * scale, c = y + top * scale, d = y + bottom * scale;
        Vertex quad[] = {{a, c, u0, 0}, {b, c, u1, 0}, {b, d, u1, 1}, {a, c, u0, 0}, {b, d, u1, 1}, {a, d, u0, 1}};
        for (Vertex& corner : quad) corner.light = light;
        renderer_.draw(door_texture_, quad, 6);
    };
    const float inner = static_cast<float>(in) * (320 + beside) / 320 - beside;  // the edge of the left half
    if (beside > 0 || above > 0) {
        strip(-beside, inner, 0, 0.5f, -above, 480 + above, 0);
        strip(640 - inner, 640 + beside, 0.5f, 1, -above, 480 + above, 0);
    }
    const uint32_t grey = static_cast<uint32_t>(255 - 255 * faded_ / kFadeFrames) * 0x010101u;
    // The borders of the door go with its halves, over those of the menu too.
    const float reach = static_cast<float>(in) * (x / 320 + scale), end = static_cast<float>(layout.frame_width);
    door_backdrop_.draw(layout, layout.page, 0, reach, grey);
    door_backdrop_.draw(layout, layout.page, end - reach, end, grey);
    strip(inner - static_cast<float>(in), inner, static_cast<float>(320 - in) / 640, 0.5f, 0, 480, grey);
    strip(640 - inner, 640 - inner + static_cast<float>(in), 0.5f, static_cast<float>(320 + in) / 640, 0, 480, grey);
}

std::vector<Cue> Game::going_sounds() const {
    return heard() && !films_ && !room_ && !internal_open() ? heard()->going_sounds() : std::vector<Cue>();
}

std::vector<Cue> Game::take_sounds() {
    std::vector<Cue> out = std::exchange(sounds_, {});
    for (std::string& sound : menu_.take_sounds()) out.push_back({std::move(sound)});
    if (credits_)
        for (Cue& sound : credits_->take_sounds()) out.push_back(std::move(sound));
    if (mission_)
        for (Cue& sound : mission_->take_sounds()) out.push_back(std::move(sound));
    return out;
}

// The original changes the track where the program goes from one of these to another; a film stops it (0x4ebfb0).
Game::Music Game::music() const {
    if (films_) return {};
    if (credits_due_) return {kCreditsTrack, true};
    if (mission_) return {track_, false};
    // The first start is silent up to the hideout: the president and the choice of a side.
    if (menu_.screen() != Menu::Screen::kTalk) return {};
    return {kMenuTrack, true};
}

void Game::next_track() {
    if (track_ != 0) track_ = track_ < kLastTrack ? track_ + 1 : kFirstTrack;
}

}  // namespace rr
