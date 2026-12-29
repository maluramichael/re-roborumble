// The performance display of anvil (re/perf.h, the same in every rebuild) as this program uses it: the two settings of
// roborumble.ini, Ctrl+F11 and the runs whose pictures stay clean.
#pragma once
#include <string>

#include "options.h"
#include "platform/window.h"
#include "re/perf.h"

namespace rr {

// False for the runs whose pictures are compared or recorded: -shot, -showcase-record and the unseen ones, unless a
// test asks for the display (ROBORUMBLE_PERF_TEST).
bool performance_allowed(const Options& options, bool background, bool asked_by_test);

class PerformanceDisplay {
public:
    explicit PerformanceDisplay(bool allowed) { display_.set_allowed(allowed); }
    // performance_display and performance_corner of the ini file at path.
    void load(const std::wstring& path);
    // True: this was Ctrl+F11, its repeat or its release, and the game does not get it. A new level goes to the log and
    // into the ini file at path, if there is one.
    bool takes(const Event& event, const std::wstring& path);
    // Once for every presented frame: the picture to draw over a window of this size, null for none.
    const re::perf::Image* next_picture(int width, int height);
    re::perf::Level level() const { return display_.level(); }

private:
    re::perf::Display display_;
    bool ctrl_ = false;
    bool held_ = false;  // F11 is down and was taken
};

}  // namespace rr
