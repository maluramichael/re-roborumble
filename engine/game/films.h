// The films of the original: at its start, before the talk of the president, three logos, then the intro in three
// parts with its subtitles; before the last mission and at its end one each. Order, places and subtitle timing are
// those of rr_soft.exe (docs/exploration.md). Like the menu it composes a 640x480 picture and says what sound to play;
// no window of its own.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/avi.h"
#include "assets/font.h"
#include "assets/indeo5.h"
#include "assets/pak.h"
#include "gfx/image.h"

namespace rr {

struct Subtitle {
    double seconds;    // of the film, from then on it is shown
    std::string text;  // code page 1252, '@' starts a new line, empty: nothing
};

// A .dsc file: lines "<seconds> -><text>"; anything else is left out.
std::vector<Subtitle> parse_subtitles(const std::string& dsc);

class Films {
public:
    static constexpr int kIntro = 3, kShows = 6;  // three logos, then the intro in three films
    // One film each: before mission 16, after it is won and after it is lost.
    static constexpr int kAliens = 6, kOutro = 7, kOutro2 = 8, kAll = 9;

    // folder holds the .avi files. Shows the films from first up to, not including, end: all of them, the logos (0 to
    // kIntro) or the intro. A film that is missing or broken is left out. paks outlives this.
    Films(const PakSet& paks, std::wstring folder, int first = 0, int end = kShows);

    // 1/60 s passes.
    void tick();
    // Esc or a click: the logos, or the intro, end here.
    void skip();
    bool done() const { return show_ >= end_; }
    // Which film is on screen ("intro0"), empty once done.
    std::string name() const;

    // True if picture() differs from its last result.
    bool changed() const { return key() != painted_; }
    const Image& picture();
    // Set when a film starts or the last one ends: a WAV file to play in place of the current sound, empty for silence.
    std::optional<std::vector<uint8_t>> take_sound() { return std::exchange(sound_, std::nullopt); }

private:
    void load(int show);  // or the next one that can be shown
    int frame() const;    // of the film on screen
    int key() const { return done() ? -1 : show_ * 100000 + frame(); }
    void paint_subtitle(int frame);

    const PakSet& paks_;
    std::wstring folder_;
    Font font_;
    Avi film_;
    Yuv410 decoded_;
    std::vector<Subtitle> subtitles_;
    Image picture_;
    std::optional<std::vector<uint8_t>> sound_;
    int show_ = 0;
    int end_;
    int ticks_ = 0;     // of the film on screen
    int painted_ = -2;  // key() of picture_
    int fed_ = -1;      // last frame given to the decoder
};

}  // namespace rr
