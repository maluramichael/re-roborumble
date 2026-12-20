// The slot machine the professor lets you haggle with (bandit.cpp of rr_soft.exe): it slides in over the talk, three
// reels spin, every press stops the next one, and their sum is what the price changes by.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "assets/pak.h"
#include "gfx/image.h"

namespace rr {

// The icons of a reel: -5, -10, -15, +5, +10, +15 percent, the thumb up (free) and the thumb down (no sale).
constexpr int kBanditFree = 6, kBanditRefused = 7;
// The 30 places of a reel (0x534d48); all three reels read the same shuffled strip.
constexpr std::array<int, 30> kBanditStrip{0, 0, 0, 5, 2, 1, 3, 6, 2, 4, 7, 0, 1, 3, 0,
                                           4, 5, 3, 0, 0, 7, 0, 5, 2, 1, 3, 5, 2, 1, 3};

// What the first `stopped` reels come to: kFree, kRefused or the percent. Three alike, or one each of -5, -10, -15 or
// of +5, +10, +15, count twice.
struct BanditScore {
    static constexpr int kFree = 1, kRefused = -1;  // every percent is a multiple of 5
    int result = 0;
    bool doubled = false;
};
BanditScore bandit_score(const std::array<int, 3>& icons, int stopped);

class Bandit {
public:
    // Reads its pictures and its settings of adjust.ini. The seed shuffles the strip.
    Bandit(const PakSet& paks, uint32_t seed);

    // A press on the button of the machine, or space, stops the next reel. Once the last one stands, space or escape
    // close it; escape also before that, with what stands.
    void click(int x, int y);
    void key(int vk);
    // One picture, `milliseconds` after the last.
    void tick(int milliseconds);
    void paint(Image& to) const;
    bool closed() const { return closed_; }  // it has slid out again
    bool ready() const { return state_ == State::kPlaying; }
    int result() const { return bandit_score(icons(), stopped_).result; }
    std::array<int, 3> icons() const;  // as the reels show them
    int stopped() const { return stopped_; }
    std::vector<std::string> take_sounds() { return std::exchange(sounds_, {}); }

private:
    enum class State { kFalling, kPlaying, kDone, kLeaving };
    void press();
    void step();  // one tick of its logic

    Image body_;
    std::array<Image, 8> icons_;
    std::array<Image, 3> buttons_;
    int x_ = 0, y_ = 0, reel_x_ = 0, reel_y_ = 0, reel_dist_ = 0, button_x_ = 0, button_y_ = 0, button_margin_ = 0;
    int fall_ = 1, button_speed_ = 1, logic_speed_ = 0, timeout_ = 0;
    std::array<int, 3> speeds_{}, blink_{};  // ticks per place of each reel; red, green, blue
    std::array<int, 30> strip_{};
    std::array<int, 3> places_{};
    State state_ = State::kFalling;
    bool pressed_ = false, closed_ = false;
    int hidden_ = 0;  // rows of the machine still above the picture
    int stopped_ = 0, ticks_ = 0, button_ = 0, frame_ = 0, done_ = 0, open_ms_ = 0;
    int64_t ms_ = 0;
    int blinking_ = -1, blinks_ = 1;  // the reel that blinks, -1 all; how often
    std::vector<std::string> sounds_;
};

}  // namespace rr
