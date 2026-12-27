// Sounds that overlap, as the original mixes them, and the sound of a film.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rr {

constexpr uint32_t kMaxSampleRate = 192000;

// The two chunks of a .wav file in memory. Both are empty if it is not a wave file of plain samples.
struct Sample {
    const uint8_t* format = nullptr;
    size_t format_size = 0;
    const uint8_t* data = nullptr;
    size_t size = 0;
};
Sample parse_wav(const std::vector<uint8_t>& file);
// Loudest sample of 16 bit sound, 0 to 32768.
int peak_of(const Sample& sample);

class Voices {
public:
    Voices();
    ~Voices();
    // Starts the .wav beside what still plays; with all voices taken the oldest gives way. `wav` has to stay as long
    // as the Voices do. False if it is no wave file or there is nothing to play it on.
    bool play(const std::vector<uint8_t>& wav);
    // Repeats `wav` beside all voices for as long as it is asked for; null ends it. To be called every frame.
    void ambient(const std::vector<uint8_t>* wav);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// The sound of the film `name`, in place of the one before; an empty one stops it. The one that ends is logged:
// how much of it the device took. Silent in background mode, but the device takes it all the same.
void play_film_sound(std::vector<uint8_t> wav, const std::string& name);
// That log line.
void log_film_sound(const std::string& name, const Sample& sample, double seconds_played, int peak);

}  // namespace rr
