// Where the pictures of the game lie in a frame of the window. The menus, films, talks and the build screen are
// 640x480 pictures: as large as they fit with their proportions. A mission can take the whole frame instead, with the
// same factor, and shows more of the map for it.
#pragma once
#include <algorithm>
#include <cmath>

#include "platform/window.h"
#include "re/scale.h"

namespace rr {

struct Layout {
    re::Fit page;  // the 640x480 pictures
    re::Fit view;  // the picture of a mission, width x height pixels of the original
    int width = 640, height = 480;
    int frame_width = 0, frame_height = 0;  // 0: not known, then nothing is drawn beside the pictures
    bool blur = false;                      // beside the 640x480 pictures: they themselves, blurred, or black
};

// wide: the mission fills the frame; without it its picture is that of the original, 640x480. blur: see Layout.
inline Layout layout_of(int frame_width, int frame_height, bool wide, bool blur = false) {
    Layout out;
    out.frame_width = frame_width;
    out.frame_height = frame_height;
    out.blur = blur && frame_width > 0 && frame_height > 0;
    out.page = re::fit(frame_width, frame_height, 640, 480, true, 0, false);
    out.view = out.page;
    if (!wide || frame_width <= 0 || frame_height <= 0) return out;
    const float scale = out.page.scale;
    out.width = std::max(640, static_cast<int>(static_cast<float>(frame_width) / scale));
    out.height = std::max(480, static_cast<int>(static_cast<float>(frame_height) / scale));
    out.view.x = std::floor((static_cast<float>(frame_width) - static_cast<float>(out.width) * scale) / 2);
    out.view.y = std::floor((static_cast<float>(frame_height) - static_cast<float>(out.height) * scale) / 2);
    return out;
}

inline bool points(Event::Type type) {
    return type != Event::Type::kKey && type != Event::Type::kKeyUp && type != Event::Type::kChar &&
           type != Event::Type::kBlur && type != Event::Type::kWheel;
}

// The event with its pointer in pixels of the picture that `fit` places, through the middle of the pixel of the frame
// as it was drawn. -1, -1, a pointer that left, stays.
inline Event in_picture(Event event, const re::Fit& fit) {
    if (!points(event.type) || (event.type == Event::Type::kMove && event.x < 0)) return event;
    event.x = static_cast<int>(std::floor(fit.to_virtual_x(static_cast<float>(event.x) + 0.5f)));
    event.y = static_cast<int>(std::floor(fit.to_virtual_y(static_cast<float>(event.y) + 0.5f)));
    return event;
}

// A pointer moved beyond the picture of the mission stays at its edge and scrolls there; a click beside it keeps its
// place, to hit nothing.
inline Event in_view(Event event, const Layout& layout) {
    const Event at = in_picture(event, layout.view);
    const bool left = event.type == Event::Type::kMove && event.x < 0;
    if (left || !points(at.type) || at.type == Event::Type::kClick || at.type == Event::Type::kRightClick) return at;
    Event kept = at;
    kept.x = std::clamp(at.x, 0, layout.width - 1);
    kept.y = std::clamp(at.y, 0, layout.height - 1);
    return kept;
}

}  // namespace rr
