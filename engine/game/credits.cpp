#include "game/credits.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "assets/text.h"
#include "re/vk.h"

namespace rr {
namespace {

// rr_soft.exe 0x518560: cell, head, legs and state of the thirteen.
struct Start {
    Tile at;
    int head, legs, state;
};
constexpr Start kStarts[] = {
    {{8, 2}, 9, 8, 500},     {{8, 4}, 9, 8, 0x864},   {{8, 6}, 9, 8, 0x1064},  {{8, 8}, 1, 1, 0x1864},
    {{6, 8}, 1, 1, 0x22bc},  {{4, 8}, 1, 1, 0x2abc},  {{2, 8}, 15, 8, 0x32bc}, {{1, 6}, 10, 8, 0x3a58},
    {{1, 4}, 10, 8, 0x4258}, {{1, 2}, 14, 8, 0x4a58}, {{4, 1}, 15, 8, 0x51f4}, {{6, 2}, 14, 8, 0x59f4},
};
// The corners the groups of states 100, 500, 600 and 700 walk to (0x5178a0).
constexpr Tile kCorners[] = {{8, 2}, {2, 2}, {2, 8}, {8, 8}};
constexpr int kGroups[] = {1, 5, 6, 7};
constexpr float kAimX = 1000, kAimY = 400;  // where they fire
constexpr float kSpace = 25, kLine = 150, kTitleGap = 50;

// rr_soft.exe 0x5189e0: the models of the characters beyond a to z, by both codes of page 1250.
struct Character {
    unsigned char code, other;
    const char* model;
};
constexpr Character kCharacters[] = {
    {0xa5, 0xb9, "aa"}, {0xc6, 0xe6, "cc"}, {0xca, 0xea, "ee"},  {0xb3, 0xa3, "ll"}, {0xd1, 0xf1, "nn"},
    {0xd3, 0xf3, "oo"}, {0x9c, 0x8c, "ss"}, {0x8f, 0x9f, "zzz"}, {0xbf, 0xaf, "zz"}, {',', 0, "pr"},
    {'-', 0, "my"},     {'/', 0, "sl"},     {':', 0, "2k"},      {0xc4, 0xe4, "au"}, {0xcb, 0xeb, "eu"},
    {0xd6, 0xf6, "ou"}, {0xdc, 0xfc, "uu"}, {0xdf, 0, "beta"},   {'2', 0, "2"},      {'3', 0, "3"},
};

std::string model_of(unsigned char c) {
    if (c < 128 && std::isalpha(c)) return std::string(1, static_cast<char>(std::tolower(c)));
    for (const Character& k : kCharacters)
        if (c == k.code || (k.other && c == k.other)) return k.model;
    return {};
}

}  // namespace

Credits::Credits(const PakSet& paks, Renderer& renderer) : paks_(paks), mission_(paks, 0, 0, renderer) {
    const std::map<std::string, std::string> v = ini_values(paks.read("adjust.ini"));
    const auto number = [&](const char* key) { return std::strtof(v.at(key).c_str(), nullptr); };
    centre_ = number("credits_font_center");
    small_ = number("credits_small_text_scale");
    big_ = number("credits_big_text_scale");
    small_disp_ = number("credits_small_font_disp");
    big_disp_ = number("credits_big_font_disp");
    height_ = number("credits_chars_height");
    pause_ = static_cast<int>(number("credits_pause"));
    const std::vector<uint8_t> dat = paks.read("credits.dat");
    std::string line;
    for (const uint8_t c : dat) {
        if (c == '\n')
            text_.push_back(std::exchange(line, {}));
        else if (c != '\r')
            line += static_cast<char>(c);
    }
    text_.push_back(line);

    mission_.ground_ = false;
    mission_.hide_hud();
    mission_.hold_still();
    mission_.look({0, -35.2f, 943, 751, -1484.33f});  // 0x519594
    for (const Start& s : kStarts) walkers_.push_back({mission_.world()->place(0, s.head, s.legs, s.at), s.state, -1});
}

void Credits::key(int vk) {
    if (vk == 'P') paused_ = !paused_;
    if (vk == re::kVkReturn || vk == re::kVkEscape || vk == re::kVkSpace) done_ = true;
}

void Credits::frame() {
    if (paused_ || done_) return;
    mission_.frame({});
    while (ticks_ < mission_.world()->ticks()) tick();
    if (end_in_ > 0 && --end_in_ == 0) done_ = true;
}

// rr_soft.exe 0x5178a0, once a tick. A state above 0x400 is a late start. Below it, the hundreds name the corner and
// the rest the step: walk there, wait for the next page, wait, then three shots with short waits between.
void Credits::tick() {
    ++ticks_;
    if (hold_ > 0) --hold_;
    World& world = *mission_.world();
    for (Walker& w : walkers_) {
        if (w.state > 0x400) {
            w.state -= 0x400;
            continue;
        }
        const int step = w.state % 100;
        const int group = static_cast<int>(std::find(std::begin(kGroups), std::end(kGroups), w.state / 100) - kGroups);
        const auto wait = [&w](int ticks) {
            if (w.wait < 0)
                w.wait = ticks;
            else if (--w.wait < 0)
                ++w.state;
        };
        if (step == 0) {
            const Tile to = kCorners[group];
            const Robot& r = world.robots()[w.robot];
            if (r.next < 0 && static_cast<int>(r.x / 200) == to.x && static_cast<int>(r.y / 200) == to.y)
                ++w.state;
            else if (r.next < 0)
                world.move(w.robot, to);
        } else if (step == 1) {
            // A page stays until no shot flies any more, a second and a half at least.
            // ponytail: the original waits until no light burns; add the fires if pages turn too early.
            if (end_in_ < 0 && page_at_ + 90 < ticks_ && world.shots().empty()) next_page();
            if (hold_ == 0) ++w.state;
        } else if (step == 2) {
            wait(60);
        } else if (step == 9) {
            w.state = kGroups[(group + 1) % 4] * 100;
        } else if (step % 2 == 0) {
            wait(10);
        } else if (hold_ == 0) {
            world.salute(w.robot, kAimX, kAimY);
            ++w.state;
        }
    }
}

// rr_soft.exe 0x519130: the lines up to the next blank one, '@' splits a line. The first line of the file is the
// title, in small letters; the names below it are big.
void Credits::next_page() {
    while (read_ < text_.size() && text_[read_].empty()) ++read_;
    lines_.clear();
    size_t titles = 0;
    for (bool first = true; read_ < text_.size() && !text_[read_].empty(); ++read_, first = false) {
        for (const std::string& part : split(text_[read_], '@')) lines_.push_back(part);
        if (first) titles = lines_.size();
    }
    page_at_ = ticks_;
    hold_ = pause_;
    mission_.props_.clear();
    if (lines_.empty()) {
        end_in_ = 2 * kFramesPerSecond;
        return;
    }
    ++page_;
    if (lines_.size() == 1) return write(lines_[0], 750, 1.4f, big_disp_);
    float y = lines_.size() == 5 ? 400.0f : lines_.size() == 6 ? 350.0f : 600.0f;
    for (size_t i = 0; i < lines_.size(); ++i, y += kLine) {
        const bool title = i < titles;
        write(lines_[i], y, title ? small_ : big_, title ? small_disp_ : big_disp_);
        if (i + 1 == titles) y += kTitleGap;
    }
}

void Credits::write(const std::string& line, float y, float scale, float disp) {
    const auto width = [&](char c) {
        if (c == ' ') return kSpace * scale * disp;
        const std::string name = model_of(static_cast<unsigned char>(c));
        return name.empty() ? 0.0f : glyph(name).width * scale * disp;
    };
    float total = 0;
    for (const char c : line) total += width(c);
    float x = centre_ - total / 2;
    for (const char c : line) {
        const float w = width(c), middle = x + w / 2;
        x += w;
        const std::string name = model_of(static_cast<unsigned char>(c));
        if (name.empty()) continue;
        for (const Scene::Batch& batch : glyph(name).batches) {
            Mission::Prop prop{batch, {middle, y, 0}};
            for (Scene::Point& p : prop.batch.points) {
                p.x = middle + p.x * scale;
                p.y = y + p.y * scale;
                p.z *= scale * height_;
                p.light = 0x8C8C8C;  // measured on the original, the fire about them adds to it
            }
            mission_.props_.push_back(std::move(prop));
        }
    }
}

const Credits::Glyph& Credits::glyph(const std::string& name) {
    const auto [found, added] = glyphs_.try_emplace(name);
    if (!added) return found->second;
    const std::string path = "credits/" + name;
    const Mission::Animated model = mission_.load_animated(paks_, path, path + ".msa", 1.0f, 15);
    Glyph& g = found->second;
    float low = 0, high = 0;
    for (size_t i = 0; i < model.batches.size(); ++i) {
        Scene::Batch batch = model.batches[i];
        batch.points = model.frames[0][i];
        for (Scene::Point& p : batch.points) {
            // Loaded with x and y swapped, as the models of the robots. The foot of a letter is at y 0, up is -y.
            const float across = p.y, up = p.x;
            p.x = across;
            p.y = -up;
            low = std::min(low, across);
            high = std::max(high, across);
        }
        g.batches.push_back(std::move(batch));
    }
    g.width = high - low;
    return g;
}

}  // namespace rr
