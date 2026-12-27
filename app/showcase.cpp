#include "showcase.h"

#include <algorithm>
#include <optional>
#include <stdexcept>

#include "game/save.h"
#include "platform/files.h"
#include "re/log.h"

namespace rr {
namespace {

constexpr int kWidth = 1920, kHeight = 1080, kRate = 48000;
// The 4:3 picture of the game in the middle: the engine has no wider view.
constexpr float kScale = 2.25f;
constexpr int kLeft = (kWidth - 1440) / 2;
// The step is written into the black bar on the right, at twice the size of the font.
constexpr int kCaptionScale = 2, kCaptionWidth = kLeft / kCaptionScale, kCaptionTop = 16;

}  // namespace

Recording::Recording(const PakSet& paks, Renderer& renderer, const Showcase& showcase)
    : paks_(paks),
      renderer_(renderer),
      showcase_(showcase),
      font_(paks.read("eusml1.pcx"), paks.read("eusml1.fnt")),
      mixer_(kRate),
      pacer_(showcase.speed) {
    re::VideoFormat format;
    format.width = kWidth;
    format.height = kHeight;
    format.fps = kFramesPerSecond;
    format.audio_rate = kRate;
    if (!recorder_.open(utf8(showcase.video), format)) throw std::runtime_error(recorder_.error());
    re::log_line("showcase: music %s", showcase.music ? "on" : "off, the films run silently");
}

pilot::Watch Recording::watch() {
    pilot::Watch watch;
    watch.check = [this](bool ok, const std::string& what) {
        if (ok) return;
        failed_ = true;
        note("not as planned: " + what);
    };
    watch.report = [this](const std::string& line) { note(line); };
    watch.frame = [this](Game& game) { frame(game); };
    watch.step = [this](const std::string& text) { step(text); };
    watch.rehearse = [this](bool on) { unseen_ = on; };
    watch.read = showcase_.read_frames;
    watch.whole_films = true;
    return watch;
}

const std::vector<uint8_t>* Recording::sample(const std::string& name) {
    if (!paks_.contains(name)) return nullptr;
    std::vector<uint8_t>& data = samples_[name];
    if (data.empty()) data = paks_.read(name);
    return &data;
}

// The same sound starts once a picture, however many frames of the game lie in it.
void Recording::frame(Game& game) {
    if (unseen_) {  // a try that may be lost: nothing of it goes into the video
        game.take_sounds();
        game.take_film_sound();
        game.take_unbuilt();
        return;
    }
    for (std::string& name : game.take_sounds())
        if (std::find(sounds_.begin(), sounds_.end(), name) == sounds_.end()) sounds_.push_back(std::move(name));
    if (auto wav = game.take_film_sound()) mixer_.film(showcase_.music ? std::move(*wav) : std::vector<uint8_t>());
    mixer_.ambient(game.ambience() ? sample(game.ambience()) : nullptr);
    game.take_unbuilt();
    if (!pacer_.step()) return;
    for (const std::string& name : sounds_)
        if (const std::vector<uint8_t>* data = sample(name)) mixer_.play(*data);
    sounds_.clear();
    // A screen saver or a locked screen takes the Direct3D device: the run stands still until it is back.
    for (int second = 0; !renderer_.begin_frame(kWidth, kHeight, 0); ++second) {
        if (second == 0) re::log_line("showcase: waiting for the Direct3D device");
        if (second == 600) throw std::runtime_error("cannot draw a picture: the Direct3D device is gone");
        Window::wait(1000);
    }
    game.draw(kLeft, 0, kScale);
    if (!renderer_.end_frame(&image_)) throw std::runtime_error("cannot read a picture back");
    for (int y = 0; y < caption_.height * kCaptionScale; ++y)
        for (int x = 0; x < caption_.width * kCaptionScale; ++x) {
            const uint32_t pixel =
                caption_.pixels[static_cast<size_t>(y / kCaptionScale) * caption_.width + x / kCaptionScale];
            if (pixel >> 24) image_.pixels[static_cast<size_t>(y + kCaptionTop) * kWidth + kWidth - kLeft + x] = pixel;
        }
    picture();
    if (showcase_.stop_after && recorder_.frames() >= showcase_.stop_after) throw Enough();
}

// The picture as it is, with what the mixer has next.
void Recording::picture() {
    sound_.resize(recorder_.samples_due() * 2);
    mixer_.render(sound_.data(), sound_.size() / 2);
    if (!recorder_.frame(image_.pixels.data(), image_.pixels.size() * sizeof(uint32_t), sound_.data()))
        throw std::runtime_error(recorder_.error());
}

// Words wrapped to the width of the bar, '\n' starts a new line, every line centred.
void Recording::step(const std::string& text) {
    std::vector<std::string> lines(1);
    std::string word;
    for (const char c : text + "\n") {
        if (c != ' ' && c != '\n') {
            word += c;
            continue;
        }
        const std::string longer = lines.back().empty() ? word : lines.back() + ' ' + word;
        if (font_.width(longer) <= kCaptionWidth - 4 || lines.back().empty())
            lines.back() = longer;
        else
            lines.push_back(word);
        word.clear();
        if (c == '\n') lines.emplace_back();
    }
    std::string flat = text;
    std::replace(flat.begin(), flat.end(), '\n', ' ');
    note(flat);

    int top = 0, advance = 0;
    const int line_height = font_.glyph('W', top, advance).height + 6;
    caption_ = {kCaptionWidth, static_cast<int>(lines.size()) * line_height + 8, {}, {}};
    caption_.pixels.assign(static_cast<size_t>(caption_.width) * caption_.height, 0);
    for (size_t i = 0; i < lines.size(); ++i)
        font_.draw(caption_, (kCaptionWidth - font_.width(lines[i])) / 2, static_cast<int>(i + 1) * line_height,
                   lines[i]);
}

// A log line with the place in the video, for chapters and for cutting.
void Recording::note(const std::string& text) const {
    re::log_line("showcase: [%.1f] %s%s", static_cast<double>(recorder_.frames()) / kFramesPerSecond, text.c_str(),
                 unseen_ ? " (unseen)" : "");
}

void Recording::hold(int seconds) {
    if (image_.pixels.empty()) return;
    for (int i = 0; i < seconds * kFramesPerSecond; ++i) picture();
}

void Recording::finish() {
    if (!recorder_.finish()) throw std::runtime_error(recorder_.error());
    re::log_line("showcase: %lld pictures, %.1f s", recorder_.frames(),
                 static_cast<double>(recorder_.frames()) / kFramesPerSecond);
}

int record_showcase(const std::wstring& pak_folder, const Showcase& showcase) {
    const PakSet paks(pak_folder);
    // Off screen in background mode: Direct3D draws far faster than the software renderer and gives the same picture.
    std::optional<Window> window;
    std::unique_ptr<Renderer> renderer;
    if (showcase.d3d9) {
        window.emplace(L"Robo Rumble (re-roborumble)", Menu::kWidth, Menu::kHeight);
        renderer = make_d3d9_renderer(window->handle());
    }
    if (!renderer) renderer = make_soft_renderer(nullptr);
    re::log_line("showcase: renderer %s", renderer->name());
    Recording recording(paks, *renderer, showcase);
    pilot::Watch watch = recording.watch();
    watch.frame = [&window, take = watch.frame](Game& game) {
        if (window) window->pump();
        take(game);
    };

    // Saved games of its own, not those of the player.
    const std::wstring saves = showcase.video + L".saves";
    const auto clear = [&saves] {
        for (int slot = 1; slot <= kSaveSlots; ++slot)
            remove_path(saves + L"/rr-save" + std::to_wstring(slot) + L".txt");
    };
    if (!make_folder(saves)) throw std::runtime_error("cannot create " + narrow(saves));
    clear();
    const auto done = [&](bool ok) {
        recording.finish();
        clear();
        remove_path(saves);
        return ok && !recording.failed() ? 0 : 1;
    };
    try {
        const bool there = pilot::save_after_the_fifteenth_mission(paks, *renderer, watch, saves, {});
        if (there) pilot::finish_the_campaign(paks, *renderer, watch, saves, {}, pak_folder + L"/../PAK2");
        recording.hold(5);
        return done(there);
    } catch (const Recording::Enough&) {
        return done(true);
    }
}

}  // namespace rr
