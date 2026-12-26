// The sounds of the game mixed into memory instead of a device, for a recording: eight voices as Voices (sound.h), the
// loop beside them and the sound of a film.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "platform/sound.h"

namespace rr {

class Mixer {
public:
    explicit Mixer(int rate) : rate_(rate) {}
    // As Voices::play and Voices::ambient: `wav` has to stay while it sounds.
    bool play(const std::vector<uint8_t>& wav);
    void ambient(const std::vector<uint8_t>* wav);
    // In place of the film sound before; an empty one stops it.
    void film(std::vector<uint8_t> wav);
    // The next `pairs` stereo pairs at the rate of the mixer, at half of full volume. Where the voices together are
    // still too loud, all are turned down and then slowly up again, instead of clipping.
    void render(int16_t* out, size_t pairs);

private:
    struct Track {
        Sample sample;
        double at = 0;  // in frames of the sample
        bool repeat = false;
    };
    Track track(const std::vector<uint8_t>& wav, bool repeat) const;
    static void add(Track& track, int rate, std::vector<int32_t>& sum);

    int rate_;
    std::array<Track, 8> voices_;
    size_t next_ = 0;
    Track loop_, film_;
    const std::vector<uint8_t>* looping_ = nullptr;
    std::vector<uint8_t> film_data_;
    std::vector<int32_t> sum_;
    double gain_ = 1;
};

}  // namespace rr
