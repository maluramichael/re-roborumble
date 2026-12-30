// How many frames of the game are due in a turn of the main loop. Only differences of the clock count, so where it
// starts and how long it has run do not matter.
#pragma once
#include <algorithm>
#include <chrono>

namespace rr {

class Pacer {
public:
    using Time = std::chrono::steady_clock::time_point;

    Pacer(Time start, int per_second) : before_(start), per_second_(per_second) {}

    // The frames to run at `now`. A stall does not make the camera jump: at most a quarter of a second is caught up.
    int take(Time now) {
        due_ = std::min(due_ + std::chrono::duration<double>(now - before_).count() * per_second_, per_second_ / 4.0);
        before_ = now;
        const int frames = static_cast<int>(due_);
        due_ -= frames;
        return frames;
    }

private:
    Time before_;
    int per_second_;
    double due_ = 0;  // frames not run yet
};

}  // namespace rr
