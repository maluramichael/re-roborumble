// For the backends on a graphics card, which cannot combine bits while they blend: draw_glow() reads a copy of the
// frame, one for each run of triangles that share no pixel, so that each sees the ones before it as in the software
// renderer.
#pragma once
#include <algorithm>
#include <cmath>

namespace rr {

// Whether two triangles share no pixel: all of one lies beyond a side of the other, or on it (the fill rule gives a
// pixel on a shared side to one of them).
template <class Corner>
bool apart(const Corner* a, const Corner* b) {
    const auto beyond = [](const Corner* one, const Corner* other) {
        for (int i = 0; i < 3; ++i) {
            const Corner &p = one[i], &q = one[(i + 1) % 3], &third = one[(i + 2) % 3];
            const auto side = [&](const Corner& v) {
                return double(q.x - p.x) * (v.y - p.y) - double(q.y - p.y) * (v.x - p.x);
            };
            const double in = side(third);
            if (side(other[0]) * in <= 0 && side(other[1]) * in <= 0 && side(other[2]) * in <= 0) return true;
        }
        return false;
    };
    return beyond(a, b) || beyond(b, a);
}

// The corners [first, end) and the pixels of the frame they may touch.
struct GlowRun {
    int first, end;
    int left, top, right, bottom;
    bool empty() const { return left >= right || top >= bottom; }
};

// The longest run from corner `first` on; count is a multiple of 3.
template <class Corner>
GlowRun glow_run(const Corner* corners, int first, int count, int width, int height) {
    int end = first + 3;
    const auto alone = [&](int next) {
        for (int i = first; i < next; i += 3)
            if (!apart(&corners[i], &corners[next])) return false;
        return true;
    };
    while (end < count && alone(end)) end += 3;
    float left = corners[first].x, top = corners[first].y, right = left, bottom = top;
    for (int i = first + 1; i < end; ++i) {
        left = std::min(left, corners[i].x), right = std::max(right, corners[i].x);
        top = std::min(top, corners[i].y), bottom = std::max(bottom, corners[i].y);
    }
    return {first,
            end,
            std::max(static_cast<int>(std::floor(left)), 0),
            std::max(static_cast<int>(std::floor(top)), 0),
            std::min(static_cast<int>(std::ceil(right)) + 1, width),
            std::min(static_cast<int>(std::ceil(bottom)) + 1, height)};
}

}  // namespace rr
