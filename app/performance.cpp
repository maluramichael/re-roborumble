#include "performance.h"

#include "re/file.h"
#include "re/log.h"
#include "re/vk.h"

namespace rr {

bool performance_allowed(const Options& options, bool background, bool asked_by_test) {
    return options.shot.empty() && options.record.empty() && (!background || asked_by_test);
}

void PerformanceDisplay::load(const std::string& path) {
    const re::IniFile ini = load_ini(path);
    display_.set_level(re::perf::level_from(ini.get("", re::perf::kLevelKey).value_or("")));
    display_.set_corner(re::perf::corner_from(ini.get("", re::perf::kCornerKey).value_or("")));
}

bool PerformanceDisplay::takes(const Event& event, const std::string& path) {
    const bool down = event.type == Event::Type::kKey;
    if (event.type == Event::Type::kBlur) ctrl_ = held_ = false;
    if (!down && event.type != Event::Type::kKeyUp) return false;
    if (event.key == re::kVkControl) ctrl_ = down;
    if (event.key != re::perf::kKey) return false;
    if (held_) {
        held_ = down;
        return true;
    }
    if (!down || !display_.key(event.key, ctrl_)) return false;
    held_ = true;
    const char* level = re::perf::kLevelNames[static_cast<int>(display_.level())];
    re::log_line("performance display: %s", level);
    if (!path.empty()) {
        re::IniFile ini = load_ini(path);
        ini.set("", re::perf::kLevelKey, level);
        ini.save(re::native_path(path));
    }
    return true;
}

const re::perf::Image* PerformanceDisplay::next_picture(int width, int height) {
    display_.frame();
    return display_.image(width, height);
}

}  // namespace rr
