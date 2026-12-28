// What the tests that drive the whole Game share: the events of a player, the F10 menu's settings and the picture.
#pragma once
#include <map>
#include <optional>
#include <string>

#include "game/game.h"
#include "re/test.h"

namespace rr::test {

// The settings of the menu in memory.
inline re::menu::Store store_in(std::map<std::string, std::string>& values) {
    return {[&values](const char*, const char* key) -> std::optional<std::string> {
                const auto found = values.find(key);
                return found == values.end() ? std::nullopt : std::optional<std::string>(found->second);
            },
            [&values](const char*, const char* key, const std::string& value) { values[key] = value; }};
}

struct Player {
    rr::Game& game;
    void down(int key) { game.input({rr::Event::Type::kKey, 0, 0, key}); }
    void up(int key) { game.input({rr::Event::Type::kKeyUp, 0, 0, key}); }
    void press(int key, int times = 1) {
        for (int i = 0; i < times; ++i) down(key), up(key);
    }
    void click(int x, int y, rr::Event::Type type = rr::Event::Type::kClick) {
        game.input({type, x, y, 0});
        const bool left = type == rr::Event::Type::kClick;
        game.input({left ? rr::Event::Type::kRelease : rr::Event::Type::kRightRelease, x, y, 0});
    }
    void frames(int n) {
        for (int i = 0; i < n; ++i) game.frame();
    }
    std::string selected() const { return game.internal_menu()->selected(); }
    bool is(const std::string& row) const {
        re::test::check(selected() == row, "selected '" + selected() + "', not '" + row + "'");
        return selected() == row;
    }
};

inline rr::Image picture(rr::Game& game, rr::Renderer& renderer) {
    rr::Image out;
    if (renderer.begin_frame(640, 480, 0)) {
        game.draw();
        renderer.end_frame(&out);
    }
    return out;
}

}  // namespace rr::test
