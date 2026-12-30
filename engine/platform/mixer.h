// All that sounds, mixed into one stream: the sounds of the game with a volume and a panning each, the music and the
// sound of a film. It opens no device: the sound output (anvil) or a recording asks it for samples, so the tests hear
// all of it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "platform/music.h"
#include "platform/sound.h"

namespace rr {

// Volume and panning are in hundredths of a decibel, as the original gives them to DirectSound: volume 0 is full,
// kSilent nothing; a negative panning turns the right side down by as much, a positive one the left side.
constexpr int kSilent = -10000;

class Mixer {
public:
    using Id = uint32_t;  // of a sound that was started, never 0

    // `level` is what full volume comes out as, 1 for all of it.
    explicit Mixer(int rate, double level = 1) : rate_(rate), level_(level) {}

    // Starts the .wav beside what still plays; with all voices taken the oldest that does not repeat gives way.
    // 0 if it is no wave file.
    Id play(std::shared_ptr<const std::vector<uint8_t>> wav, int volume = 0, int pan = 0, bool repeats = false);
    void change(Id id, int volume, int pan);
    void stop(Id id);
    bool playing(Id id) const;

    // In place of the film sound before; an empty one stops it.
    void film(std::vector<uint8_t> wav);
    // How much of it has been mixed.
    double film_seconds() const;

    // In place of the music before; null stops it. `gain` is 0 to 1. Music that does not repeat ends once.
    void music(std::unique_ptr<MusicStream> stream, bool repeats);
    void music_gain(double gain);
    bool music_playing() const;

    // The next `pairs` stereo pairs. Where all together are too loud, all are turned down and then slowly up again,
    // instead of clipping. May run on a thread of its own.
    void render(int16_t* out, size_t pairs);

private:
    struct Track {
        Id id = 0;
        std::shared_ptr<const std::vector<uint8_t>> file;  // what the sample points into
        Sample sample;
        double at = 0;  // in frames of the sample
        double left = 1, right = 1;
        bool repeats = false;
    };
    struct Music {
        std::unique_ptr<MusicStream> stream;
        std::vector<int16_t> pairs;  // decoded and not all played yet
        double at = 0;               // in pairs
        bool repeats = false;
    };
    static constexpr size_t kVoices = 64;

    void add(Track& track);  // without its sample once it has ended
    void add_music();
    bool more_music();

    const int rate_;
    const double level_;
    mutable std::mutex mutex_;  // over all below
    std::vector<Track> voices_;
    Id last_ = 0;
    Track film_;
    double film_seconds_ = 0;
    Music music_;
    double music_gain_ = 1;
    std::vector<int32_t> sum_;
    double gain_ = 1;
};

}  // namespace rr
