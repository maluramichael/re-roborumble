// As rr_soft.exe 0x4f0fe0 (the window), 0x4f0cf0 (a tick) and 0x4f15b0 (a picture).
#include "game/bandit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

#include "assets/picture.h"
#include "assets/text.h"
#include "re/vk.h"

namespace rr {
namespace {

constexpr int kPercent[] = {-5, -10, -15, 5, 10, 15};
constexpr const char* kButtonSound = "wav/bandbtn.wav";
constexpr const char* kReelSound = "wav/bandit.wav";

// What the 16 bit screen of the original takes for this colour.
uint32_t screen_bits(uint32_t colour) {
    return colour & 0xF8FCF8;
}

// Leaves out the pixels of the key colour; rows from `skip` on.
void draw(Image& to, const Image& from, int x, int y, uint32_t key, int skip = 0) {
    for (int row = skip; row < from.height; ++row)
        for (int column = 0; column < from.width; ++column) {
            const uint32_t pixel = from.pixels[static_cast<size_t>(row) * from.width + column];
            const int tx = x + column, ty = y + row - skip;
            if (screen_bits(pixel) != key && tx >= 0 && ty >= 0 && tx < to.width && ty < to.height)
                to.pixels[static_cast<size_t>(ty) * to.width + tx] = pixel;
        }
}

}  // namespace

BanditScore bandit_score(const std::array<int, 3>& icons, int stopped) {
    BanditScore score;
    unsigned seen = 0;
    for (int i = 0; i < stopped; ++i) {
        if (icons[i] == kBanditFree) return {BanditScore::kFree, true};
        if (icons[i] == kBanditRefused) return {BanditScore::kRefused, true};
        score.result += kPercent[icons[i]];
        seen |= 1u << icons[i];
    }
    score.doubled = stopped == 3 && ((icons[0] == icons[1] && icons[0] == icons[2]) || seen == 7u || seen == 7u << 3);
    if (score.doubled) score.result *= 2;
    return score;
}

Bandit::Bandit(const PakSet& paks, uint32_t seed) {
    const auto values = ini_values(paks.read("adjust.ini"));
    const auto text = [&](const char* key) {
        const auto found = values.find(key);
        if (found == values.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
        return found->second;
    };
    const auto number = [&](const char* key) { return whole_number(text(key), std::string("adjust.ini: ") + key); };
    const auto triple = [&](const char* key) {
        std::array<int, 3> out{};
        if (std::sscanf(text(key).c_str(), "%d,%d,%d", &out[0], &out[1], &out[2]) != 3)
            throw std::runtime_error(std::string("adjust.ini: bad ") + key);
        return out;
    };
    x_ = number("bandit_pos_x");
    y_ = number("bandit_pos_y");
    reel_x_ = number("bandit_x_start");
    reel_y_ = number("bandit_y_start");
    reel_dist_ = number("bandit_icon_dist");
    button_x_ = number("przycisk_x");
    button_y_ = number("przycisk_y");
    button_margin_ = number("przycisk_frame");
    fall_ = std::max(1, number("bandit_fall_speed"));
    button_speed_ = std::max(1, number("bandit_button_speed"));
    logic_speed_ = number("bandit_logic_speed");
    timeout_ = number("bandit_timeout");
    speeds_ = triple("bandit_speeds");
    for (int& speed : speeds_) speed = std::max(1, speed);
    blink_ = triple("bandit_blink_color");

    body_ = decode_tga(paks.read("effect/bandit.tga"));
    for (size_t i = 0; i < icons_.size(); ++i)
        icons_[i] = decode_tga(paks.read("effect/ohb_" + std::to_string(i + 1) + ".tga"));
    for (size_t i = 0; i < buttons_.size(); ++i)
        buttons_[i] = decode_tga(paks.read("effect/button" + std::to_string(i + 1) + ".tga"));
    hidden_ = body_.height;

    // The strip is shuffled with the random number of the game logic.
    std::vector<int> left(kBanditStrip.begin(), kBanditStrip.end());
    for (int& place : strip_) {
        seed = (seed * 0x33161 + 0x427) & 0xffff;
        const size_t drawn = seed % left.size();
        place = left[drawn];
        left[drawn] = left.back();
        left.pop_back();
    }
}

std::array<int, 3> Bandit::icons() const {
    return {strip_[places_[0]], strip_[places_[1]], strip_[places_[2]]};
}

void Bandit::press() {
    if (state_ != State::kPlaying || pressed_) return;
    pressed_ = true;
    if (button_ == 0) button_ = 1;
    sounds_.emplace_back(kButtonSound);
}

void Bandit::click(int x, int y) {
    const int left = x_ + button_x_ - button_margin_, top = y_ + button_y_ - button_margin_;
    if (x >= left && y >= top && x < left + buttons_[0].width + 2 * button_margin_ &&
        y < top + buttons_[0].height + 2 * button_margin_)
        press();
}

void Bandit::key(int vk) {
    if (state_ == State::kFalling || state_ == State::kLeaving) return;
    if (vk == re::kVkSpace && state_ == State::kPlaying) return press();
    if (vk == re::kVkSpace || vk == re::kVkEscape) state_ = State::kLeaving;
}

void Bandit::step() {
    ++ticks_;
    bool moved = false;
    for (int reel = stopped_; reel < 3; ++reel) {
        if (pressed_ && reel == stopped_) {
            pressed_ = false;
            const int icon = icons()[reel];
            ++stopped_;
            const bool special = icon == kBanditFree || icon == kBanditRefused;
            if (special || stopped_ == 3) {
                state_ = State::kDone;
                done_ = frame_;
                blinking_ = special ? reel : -1;
                blinks_ = bandit_score(icons(), stopped_).doubled ? 5 : 1;
                return;
            }
            continue;
        }
        if (ticks_ % speeds_[reel] != 0) continue;
        places_[reel] = (std::rand() + places_[reel]) % static_cast<int>(strip_.size());
        moved = true;
    }
    if (moved) sounds_.emplace_back(kReelSound);
}

void Bandit::tick(int milliseconds) {
    ++frame_;
    if (button_ != 0) button_ = (button_ + 1) % (3 * button_speed_);
    switch (state_) {
        case State::kFalling:
            hidden_ = std::max(0, hidden_ - fall_);
            if (hidden_ == 0) state_ = State::kPlaying;
            break;
        case State::kPlaying: {
            ms_ += milliseconds;
            const int due = static_cast<int>(ms_ * logic_speed_ / 1000);
            while (ticks_ < due && state_ == State::kPlaying) step();
            break;
        }
        case State::kDone:
            open_ms_ += milliseconds;
            if (open_ms_ > timeout_) state_ = State::kLeaving;
            break;
        case State::kLeaving:
            hidden_ += fall_;
            if (hidden_ >= body_.height) hidden_ = body_.height, closed_ = true;
            break;
    }
}

void Bandit::paint(Image& to) const {
    draw(to, body_, x_, y_, 0, hidden_);
    if (button_ != 0) {
        const Image& frame = buttons_[button_ / button_speed_];
        draw(to, frame, x_ + button_x_, y_ + button_y_, screen_bits(frame.pixels.front()));
    }
    if (hidden_ != 0) return;
    const bool done = state_ == State::kDone;
    for (int reel = 0; reel < 3; ++reel) {
        Image shown = icons_[icons()[reel]];
        const int phase = (frame_ - done_) * 8;
        if (done && phase <= blinks_ * 256 && (blinking_ < 0 || blinking_ == reel)) {
            const double factor = 1 - std::cos(phase * 6.283185307179586 / 256);
            for (uint32_t& pixel : shown.pixels) {
                const uint32_t bits = screen_bits(pixel);
                uint32_t lit = 0xFF000000u;
                for (int part = 0; part < 3; ++part) {
                    const int shift = 16 - 8 * part;
                    const int value =
                        static_cast<int>(bits >> shift & 0xFF) + static_cast<int>(std::lround(blink_[part] * factor));
                    lit |= static_cast<uint32_t>(std::min(255, value)) << shift;
                }
                pixel = lit;
            }
        }
        // The key is a colour no icon has, so all of it is drawn.
        draw(to, shown, (x_ + reel_x_ + reel * reel_dist_) & ~1, y_ + reel_y_, 0x01000000);
    }
}

}  // namespace rr
