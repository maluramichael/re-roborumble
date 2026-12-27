// Everything the game wants heard, on its way into the mixer: the sounds with the volume and panning of their place in
// each picture, what goes on for a while, the films and the music. The program and the recording share it.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "game/hearing.h"
#include "game/sound_settings.h"
#include "platform/mixer.h"

namespace rr {

class Soundscape {
public:
    // The music lies beside the archives in pak_folder. Without music the films, whose sound has music in it, are
    // silent too. paks and mixer outlive this.
    Soundscape(const PakSet& paks, Mixer& mixer, std::wstring pak_folder, bool music = true);

    void set(const SoundSettings& settings);
    // Once a picture, after the frames of the game that lie in it. `starts` is what they have asked for.
    void update(Game& game, const std::vector<Cue>& starts);

    // What sounds at the moment, for the tests.
    struct Voice {
        Cue cue;
        bool goes_on = false;  // as long as it is asked for
        Loudness loudness{};   // as given to the mixer
        bool heard = true;     // near enough
        Mixer::Id id = 0;
    };
    const std::vector<Voice>& voices() const { return voices_; }
    int track() const { return track_; }  // of the music, 0 for none

private:
    std::shared_ptr<const std::vector<uint8_t>> sample(const std::string& name);
    void start(const Cue& cue, bool goes_on, const Camera* ear, bool hushed);
    // `hushed`: placed sounds are not heard while the settings are open.
    void weigh(Voice& voice, const Camera* ear, bool hushed) const;
    void film(Game& game);
    void music(Game& game);

    const PakSet& paks_;
    Mixer& mixer_;
    const std::wstring pak_folder_;
    const bool music_;
    SoundSettings settings_;
    std::map<std::string, std::shared_ptr<const std::vector<uint8_t>>> samples_;
    std::vector<Voice> voices_;
    int track_ = 0;
    bool track_plays_ = false;
    bool missing_told_ = false;
    struct Film {
        std::string name;
        double seconds = 0;  // 0: silent
        int peak = 0;
    } film_;
};

}  // namespace rr
