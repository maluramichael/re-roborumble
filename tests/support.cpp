#include "support.h"

#include "platform/window.h"
#include "re/file.h"
#include "re/test.h"

namespace rr::test {

std::string exe_folder() {
    return re::executable_dir();
}

void write_file(const std::string& path, const std::vector<uint8_t>& data) {
    re::write_file(re::native_path(path), data);
}

std::vector<uint8_t> read_file(const std::string& path) {
    std::string data;
    if (!re::read_file(re::native_path(path), &data)) return {};
    return {data.begin(), data.end()};
}

void make_folder(const std::string& folder) {
    re::make_dirs(folder);
}

void remove_file(const std::string& path) {
    re::remove_file(path);
}

std::vector<Image> compare_views(const PakSet& paks, int side, int level, const std::vector<View>& views) {
    Window window("test", 640, 480);
    const auto soft = make_soft_renderer(nullptr);
    const auto card = other_renderer(&window);
    re::test::check(card != nullptr, "a graphics card");
    if (!card) return {};
    const std::string folder = exe_folder() + "/mission-shots";
    make_folder(folder);
    std::vector<Image> pictures;
    for (Renderer* renderer : {soft.get(), card.get()}) {
        Mission mission(paks, side, level, *renderer);
        int count = 0;
        mission.input({Event::Type::kMove, 600, 300, 0}, {});
        for (const View& view : views) {
            if (view.map) {
                mission.input({Event::Type::kRightClick, view.map->x, view.map->y, 0}, {});
                mission.input({Event::Type::kRightRelease, view.map->x, view.map->y, 0}, {});
                mission.input({Event::Type::kMove, 600, 300, 0}, {});
            }
            for (; count < view.frame; ++count) mission.frame({});
            Image image;
            re::test::check(renderer->begin_frame(640, 480, 0xFF000000u), "a frame");
            mission.draw();
            renderer->end_frame(&image);
            for (uint32_t& pixel : image.pixels) pixel = rgb565(pixel);
            pictures.push_back(image);
            if (view.look) view.look(mission);
        }
    }
    for (size_t i = 0; i < views.size(); ++i) {
        const std::vector<uint32_t>&left = pictures[i].pixels, &right = pictures[i + views.size()].pixels;
        size_t differ = 0;
        for (size_t k = 0; k < left.size(); ++k) differ += left[k] != right[k];
        re::test::check(differ <= renderer_slack(left.size()),
                        views[i].name + ": both renderers, " + std::to_string(differ) + " pixels differ");
        re::test::check(write_png(folder + "/" + views[i].name + ".png", pictures[i]), "picture written");
    }
    pictures.resize(views.size());
    return pictures;
}

}  // namespace rr::test
