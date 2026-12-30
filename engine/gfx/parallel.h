// The cores of the machine for one piece of work, started and ended with it.
#pragma once
#include <algorithm>
#include <cstddef>
#include <thread>
#include <vector>

namespace rr {

// Threads that run work() beside the calling one, for `tasks` pieces that work() takes from a counter of its own until
// none is left. None with a single core or a single task: the calling thread has to work as well. They have ended when
// this goes.
class Helpers {
public:
    template <class Work>
    Helpers(size_t tasks, const Work& work) {
        const size_t cores = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
        for (size_t i = 1; i < std::min(cores, tasks); ++i) threads_.emplace_back(work);
    }
    Helpers(const Helpers&) = delete;
    Helpers& operator=(const Helpers&) = delete;
    ~Helpers() {
        for (std::thread& thread : threads_) thread.join();
    }

private:
    std::vector<std::thread> threads_;
};

}  // namespace rr
