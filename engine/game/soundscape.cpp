#include "game/soundscape.h"

#include <algorithm>
#include <cstring>
#include <exception>
#include <utility>

#include "platform/sound.h"
#include "re/log.h"

namespace rr {
namespace {

constexpr int kFlatVolume = -100;  // adjust.ini: sound_fx_volume, on what has no place

double seconds_of(const Sample& sample) {
    uint32_t bytes_per_second = 0;
    if (sample.data) std::memcpy(&bytes_per_second, sample.format + 8, 4);
    return bytes_per_second ? static_cast<double>(sample.size) / bytes_per_second : 0;
}

}  // namespace

Soundscape::Soundscape(const PakSet& paks, Mixer& mixer, std::wstring pak_folder, bool music)
    : paks_(paks), mixer_(mixer), pak_folder_(std::move(pak_folder)), music_(music) {
    set({});
}

void Soundscape::set(const SoundSettings& settings) {
    settings_ = settings;
    mixer_.music_gain(settings.music / 100.0);  // the original moves the line of the CD, whose steps are even
}

std::shared_ptr<const std::vector<uint8_t>> Soundscape::sample(const std::string& name) {
    const auto known = samples_.find(name);
    if (known != samples_.end()) return known->second;
    std::shared_ptr<const std::vector<uint8_t>> data;
    if (paks_.contains(name)) data = std::make_shared<const std::vector<uint8_t>>(paks_.read(name));
    return samples_[name] = data;
}

void Soundscape::weigh(Voice& voice, const Camera* ear, bool hushed) const {
    Loudness out{voice.cue.volume, 0};
    if (voice.cue.at) {
        const Loudness there = ear ? loudness_at(*ear, *voice.cue.at) : Loudness{kSilent, 0};
        voice.heard = there.volume > (voice.heard ? kUnheard : kHeardAgain);
        out.pan = settings_.reverse_stereo ? -there.pan : there.pan;
        out.volume = voice.heard && !hushed ? out.volume + there.volume : kSilent;
    } else {
        out.volume += kFlatVolume;
    }
    out.volume = std::clamp(out.volume + effects_volume(settings_.effects), kSilent, 0);
    voice.loudness = out;
}

void Soundscape::start(const Cue& cue, bool goes_on, const Camera* ear, bool hushed) {
    if (!goes_on && !cue.at) {
        // The original has one voice for each sound without a place and starts that over (0x51b3b0).
        const auto same = std::find_if(voices_.begin(), voices_.end(), [&](const Voice& v) {
            return !v.goes_on && !v.cue.at && v.cue.name == cue.name;
        });
        if (same != voices_.end()) {
            mixer_.stop(same->id);
            voices_.erase(same);
        }
    }
    const std::shared_ptr<const std::vector<uint8_t>> wav = sample(cue.name);
    if (!wav) return;
    Voice voice{cue, goes_on};
    weigh(voice, ear, hushed);
    voice.id = mixer_.play(wav, voice.loudness.volume, voice.loudness.pan, goes_on);
    if (voice.id) voices_.push_back(std::move(voice));
}

void Soundscape::update(Game& game, const std::vector<Cue>& starts) {
    const Mission* mission = game.heard();
    const Camera* ear = mission ? &mission->camera() : nullptr;
    const bool hushed = game.paused();
    const std::vector<Cue> going = game.going_sounds();
    const auto same = [](const Cue& a, const Cue& b) { return a.name == b.name && a.source == b.source; };
    // What has ended, is not asked for any more or has lost its mission goes.
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(),
                                 [&](const Voice& v) {
                                     const bool asked =
                                         !v.goes_on || std::any_of(going.begin(), going.end(),
                                                                   [&](const Cue& cue) { return same(cue, v.cue); });
                                     if (asked && (ear || !v.cue.at) && mixer_.playing(v.id)) return false;
                                     mixer_.stop(v.id);
                                     return true;
                                 }),
                  voices_.end());
    for (const Cue& cue : starts) start(cue, false, ear, hushed);
    for (const Cue& cue : going) {
        const auto known =
            std::find_if(voices_.begin(), voices_.end(), [&](const Voice& v) { return v.goes_on && same(cue, v.cue); });
        if (known == voices_.end())
            start(cue, true, ear, hushed);
        else
            known->cue = cue;
    }
    const std::map<uint32_t, Place> moving = mission ? mission->moving_sources() : std::map<uint32_t, Place>();
    for (Voice& voice : voices_) {
        const auto moved = voice.goes_on || !voice.cue.at ? moving.end() : moving.find(voice.cue.source);
        if (moved != moving.end()) voice.cue.at = moved->second;
        weigh(voice, ear, hushed);
        mixer_.change(voice.id, voice.loudness.volume, voice.loudness.pan);
    }
    film(game);
    music(game);
}

// assumption: the films keep a volume of their own, as the original plays them through Video for Windows.
void Soundscape::film(Game& game) {
    std::optional<std::vector<uint8_t>> wav = game.take_film_sound();
    if (!wav) return;
    if (film_.seconds > 0)
        re::log_line("film sound %s: %.1f s given, %.1f s played, peak %d", film_.name.c_str(), film_.seconds,
                     mixer_.film_seconds(), film_.peak);
    if (!music_) wav->clear();
    const Sample sound = parse_wav(*wav);
    film_ = {game.films() ? game.films()->name() : std::string(), seconds_of(sound), peak_of(sound)};
    mixer_.film(std::move(*wav));
}

void Soundscape::music(Game& game) {
    if (!music_) return;
    if (track_plays_ && !mixer_.music_playing()) {
        track_plays_ = false;
        game.next_track();
    }
    const Game::Music wanted = game.music();
    if (wanted.track == track_) return;
    track_ = wanted.track;
    track_plays_ = false;
    mixer_.music(nullptr, false);
    if (!track_) return;
    const std::wstring path = find_music(pak_folder_, track_);
    if (path.empty()) {
        if (!std::exchange(missing_told_, true))
            re::log_line("no music: MUSIC/Track%02d.ogg is not in the game folder", track_);
        return;
    }
    try {
        mixer_.music(open_music(path), wanted.repeats);
        track_plays_ = true;
        re::log_line("music: track %d", track_);
    } catch (const std::exception& error) {
        re::log_line("no music: %s", error.what());
    }
}

}  // namespace rr
