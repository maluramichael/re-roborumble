#include "game/films.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

#include "platform/files.h"
#include "re/log.h"

namespace rr {
namespace {

constexpr int kWidth = 640, kHeight = 480, kTicksPerSecond = 60;

struct Show {
    const char* name;
    bool doubled;  // every row of the film goes to every second row of the screen, black between
    int x, y;
    int baseline;  // of the first subtitle line
    int hold;      // ticks the last picture stays
    int group;     // what one Esc ends
};
constexpr Show kShow[] = {
    {"topware", false, 0, 80, 405, 0, 0},
    {"logo", false, 80, 112, 405, 0, 0},
    {"rr-logo", true, 0, 60, 405, 0, 0},
    {"intro0", true, 0, 60, 405, 0, 1},
    {"intro", true, 0, 40, 420, 0, 1},
    {"intro1", true, 0, 60, 360, 240, 1},
    // rr_soft.exe 0x4e40e0, 0x4e4460, 0x4e47e0.
    {"aliens", true, 0, 60, 405, 0, 2},
    {"outro", true, 0, 60, 405, 0, 3},
    {"outro2", true, 0, 60, 450, 0, 4},
};

std::vector<uint8_t> read_whole(const std::string& path) {
    std::ifstream file(stream_name(path), std::ios::binary | std::ios::ate);
    if (!file) return {};
    std::vector<uint8_t> data(static_cast<size_t>(file.tellg()));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return file ? data : std::vector<uint8_t>();
}

std::vector<uint8_t> wav_of(const Avi& film) {
    if (film.sound.empty()) return {};
    std::vector<uint8_t> out;
    const auto tag = [&](const char* t) { out.insert(out.end(), t, t + 4); };
    const auto put = [&](uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    const int block = film.channels * film.bits / 8;
    tag("RIFF");
    put(static_cast<uint32_t>(36 + film.sound.size()), 4);
    tag("WAVE");
    tag("fmt ");
    put(16, 4);
    put(1, 2);  // PCM
    put(film.channels, 2);
    put(film.sample_rate, 4);
    put(film.sample_rate * block, 4);
    put(block, 2);
    put(film.bits, 2);
    tag("data");
    put(static_cast<uint32_t>(film.sound.size()), 4);
    out.insert(out.end(), film.sound.begin(), film.sound.end());
    return out;
}

// BT.601 with black at 16, as the films are made. The original leaves this to Intel's DLL, so it is an assumption.
uint32_t rgb(int y, int u, int v) {
    const int c = 298 * (y - 16) + 128, d = u - 128, e = v - 128;
    const auto byte = [](int value) { return static_cast<uint32_t>(std::clamp(value >> 8, 0, 255)); };
    return 0xFF000000u | byte(c + 409 * e) << 16 | byte(c - 100 * d - 208 * e) << 8 | byte(c + 516 * d);
}

}  // namespace

std::vector<Subtitle> parse_subtitles(const std::string& dsc) {
    std::vector<Subtitle> out;
    for (size_t from = 0; from < dsc.size();) {
        const size_t end = std::min(dsc.find('\n', from), dsc.size());
        std::string line = dsc.substr(from, end - from);
        from = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t arrow = line.find("->");
        if (arrow != std::string::npos) out.push_back({std::atof(line.c_str()), line.substr(arrow + 2)});
    }
    return out;
}

Films::Films(const PakSet& paks, std::string folder, int first, int end)
    : paks_(paks),
      folder_(std::move(folder)),
      font_(paks.read("eusml1.pcx"), paks.read("eusml1.fnt")),
      picture_{kWidth, kHeight, std::vector<uint32_t>(kWidth * kHeight, 0xFF000000u), {}},
      end_(end) {
    static_assert(std::size(kShow) == kAll);
    load(first);
}

std::string Films::name() const {
    return done() ? "" : kShow[show_].name;
}

void Films::load(int show) {
    ticks_ = 0;
    fed_ = -1;
    decoded_ = {};
    subtitles_.clear();
    for (show_ = show; !done(); ++show_) {
        const std::string name = kShow[show_].name;
        try {
            std::vector<uint8_t> data = read_whole(folder_ + "/" + name + ".avi");
            if (data.empty()) {  // GOG's version comes without films
                re::log_line("film %s: not in the game folder", name.c_str());
                continue;
            }
            film_ = read_avi(std::move(data));
            if (film_.frames.empty() || film_.rate <= 0 || film_.scale <= 0) throw std::runtime_error("no pictures");
        } catch (const std::exception& error) {
            re::log_line("film %s: %s", name.c_str(), error.what());
            continue;
        }
        const std::string dsc = name + ".dsc";
        if (paks_.contains(dsc)) {
            const std::vector<uint8_t> text = paks_.read(dsc);
            subtitles_ = parse_subtitles(std::string(text.begin(), text.end()));
        }
        sound_ = wav_of(film_);
        return;
    }
    film_ = {};
    sound_.emplace();
}

int Films::frame() const {
    const long long n = static_cast<long long>(ticks_) * film_.rate / (kTicksPerSecond * film_.scale);
    return static_cast<int>(std::min<long long>(n, static_cast<long long>(film_.frames.size()) - 1));
}

void Films::tick() {
    if (done()) return;
    ++ticks_;
    const long long length =
        static_cast<long long>(film_.frames.size()) * kTicksPerSecond * film_.scale / film_.rate + kShow[show_].hold;
    if (ticks_ >= length) load(show_ + 1);
}

void Films::skip() {
    if (done()) return;
    int next = show_;
    while (next < end_ && kShow[next].group == kShow[show_].group) ++next;
    load(next);
}

const Image& Films::picture() {
    if (done() || !changed()) return picture_;
    painted_ = key();
    const Show& show = kShow[show_];
    const int now = frame();
    // Every picture is a key frame, so frames that are not shown need no decoding; an empty one repeats the last.
    int source = now;
    while (source > fed_ && film_.frames[source].size == 0) --source;
    if (source > fed_) {
        try {
            const Avi::Chunk& chunk = film_.frames[source];
            decode_indeo5(film_.data.data() + chunk.offset, chunk.size, decoded_);
        } catch (const std::exception& error) {
            re::log_line("film %s, picture %d: %s", show.name, source, error.what());
        }
        fed_ = source;
    }
    std::fill(picture_.pixels.begin(), picture_.pixels.end(), 0xFF000000u);
    const int width = std::min(decoded_.width, kWidth - show.x), step = show.doubled ? 2 : 1;
    for (int row = 0; row < decoded_.height && show.y + row * step < kHeight; ++row) {
        uint32_t* to = &picture_.pixels[static_cast<size_t>(show.y + row * step) * kWidth + show.x];
        const uint8_t* y = &decoded_.y[static_cast<size_t>(row) * decoded_.width];
        const size_t chroma = static_cast<size_t>(row / 4) * decoded_.chroma_width();
        for (int x = 0; x < width; ++x) to[x] = rgb(y[x], decoded_.u[chroma + x / 4], decoded_.v[chroma + x / 4]);
    }
    paint_subtitle(now);
    return picture_;
}

// The one before fades out over four frames of the film, then the new one fades in over four.
void Films::paint_subtitle(int now) {
    const auto start = [&](size_t i) {
        return static_cast<int>(std::ceil(subtitles_[i].seconds * film_.rate / film_.scale - 1e-9));
    };
    size_t count = 0;
    while (count < subtitles_.size() && start(count) <= now) ++count;
    if (!count) return;
    size_t shown = count - 1;
    const int age = now - start(shown);
    int alpha = std::min(255, 64 * age);
    if (shown > 0) {
        if (age < 4) {
            --shown;
            alpha = 255 - 64 * age;
        } else {
            alpha = std::min(255, 64 * (age - 4));
        }
    }
    if (alpha <= 0) return;

    int y = kShow[show_].baseline, top = 0, advance = 0;
    const int height = font_.glyph('W', top, advance).height;
    std::string rest = subtitles_[shown].text + "@";
    for (size_t at; (at = rest.find('@')) != std::string::npos; rest.erase(0, at + 1), y += height + 4) {
        const std::string line = rest.substr(0, at);
        int x = (kWidth - font_.width(line)) / 2;
        for (const char c : line) {
            const Image glyph = font_.glyph(c, top, advance);
            for (int row = 0; row < glyph.height; ++row)
                for (int column = 0; column < glyph.width; ++column) {
                    const uint32_t pixel = glyph.pixels[static_cast<size_t>(row) * glyph.width + column];
                    const int tx = x + column, ty = y + top + row;
                    if (!(pixel >> 24) || tx < 0 || tx >= kWidth || ty < 0 || ty >= kHeight) continue;
                    // Faded towards black, not towards what lies behind: the text stands on the black bars.
                    const auto fade = [&](int shift) { return ((pixel >> shift & 0xFF) * alpha / 255) << shift; };
                    picture_.pixels[static_cast<size_t>(ty) * kWidth + tx] = 0xFF000000u | fade(16) | fade(8) | fade(0);
                }
            x += advance;
        }
    }
}

}  // namespace rr
