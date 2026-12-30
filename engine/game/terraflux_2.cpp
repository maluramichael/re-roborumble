// Terraflux 2: the computer builds chain guns and homing missiles. The chain guns come down the left edge of the map in
// a pack, the homing missiles one after the other through the two lanes of the middle.
#include <array>

#include "game/ai_helpers.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr int kComputer = 0;
constexpr int kMostRobots = 8, kPack = 3;

struct Area {
    Tile from, to;
    bool holds(Tile t) const { return t.x >= from.x && t.x <= to.x && t.y >= from.y && t.y <= to.y; }
};

// The way of the chain guns: from the top they gather in the corner, then go down the edge and to the gate, from which
// on every robot attacks the base.
constexpr Area kTop{{5, 1}, {40, 6}}, kCorner{{1, 1}, {4, 4}}, kEdge{{1, 5}, {4, 34}};
constexpr Area kLowEdge{{1, 35}, {4, 38}}, kLow{{1, 35}, {10, 38}}, kGate{{11, 35}, {13, 38}};

// The two lanes of the homing missiles: one waits on the first post until another stands on the second.
struct Lane {
    Tile first, second, end;
    Area lower, exit;  // the last cells down to the end, the row from which they attack
};
constexpr Area kHomeGround{{1, 1}, {40, 15}};
constexpr int kMiddle = 19;  // from this column on a robot takes the right one
constexpr Lane kLanes[2] = {{{11, 16}, {11, 25}, {10, 32}, {{10, 26}, {10, 32}}, {{10, 32}, {18, 32}}},
                            {{27, 16}, {27, 25}, {28, 32}, {{28, 26}, {28, 32}}, {{20, 32}, {27, 32}}}};

}  // namespace

// rr_soft.exe 0x501630 (ai_b2.cpp). A think ends with the first order a homing missile gets.
void World::terraflux_2() {
    if (next_.weapon < 0) {
        auto count = orders_[kComputer].size();
        for (const Robot& r : robots_) count += !r.dead && r.player == kComputer;
        if (count < kMostRobots) {
            const int weapon = draw(2) != 0 ? kChainGun : kHoming;
            next_ = {weapon, kTwoLegsFirepower, 0, draw(4)};
        }
    }
    if (!bases_[human_].standing) return hunt(kComputer);

    const auto send = [&](int robot, const Area& area) {
        const int x = area.from.x + draw(area.to.x - area.from.x + 1);
        move(robot, {x, area.from.y + draw(area.to.y - area.from.y + 1)});
    };
    const auto taken = [&](Tile t) { return (grid_.at(t) & kTaken) != 0; };
    // Whether a post is free of robots and nobody is on the way to it, as it is before the first order of this think.
    std::array<bool, 2> first_open{}, second_open{};
    const auto wanted = [&](Tile t) {
        for (const Robot& r : robots_)
            if (!r.dead && r.player == kComputer && r.weapon == kHoming && r.next >= 0 && r.route.front() == t)
                return true;
        return false;
    };
    for (int i = 0; i < 2; ++i) {
        first_open[i] = !taken(kLanes[i].first) && !wanted(kLanes[i].first);
        second_open[i] = !taken(kLanes[i].second) && !wanted(kLanes[i].second);
    }
    int gathered = 0;
    for (const Robot& r : robots_) gathered += !r.dead && r.player == kComputer && kCorner.holds(tile_of(r.x, r.y));

    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        const Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        const Tile at = tile_of(r.x, r.y);
        if (r.next < 0 && r.weapon == kChainGun) {
            if (kTop.holds(at)) {
                send(i, kCorner);
            } else if (kCorner.holds(at)) {
                if (gathered >= kPack) send(i, kLowEdge);
            } else if (kEdge.holds(at)) {
                send(i, kLowEdge);
            } else if (kLow.holds(at) || r.siege < 0) {
                send(i, kGate);
            }
        } else if (r.next < 0) {
            const int side = at.x < kMiddle ? 0 : 1;
            const Lane& lane = kLanes[side];
            const bool posted = at == lane.first || at == lane.second;
            if (kHomeGround.holds(at) && first_open[side] && !posted && r.siege < 0)
                return send(i, {lane.first, lane.first});
            if (taken(lane.first) && second_open[side] && !posted) return send(i, {lane.second, lane.second});
            if (at == lane.first && taken(lane.second)) return send(i, {lane.end, lane.end});
            if (lane.lower.holds(at)) return send(i, lane.exit);
            if (lane.exit.holds(at)) {
                if (r.siege < 0) move(i, bases_[human_].at);
                return;
            }
        }
        if (kGate.holds(at) && r.siege < 0) move(i, bases_[human_].at);
    }
}

}  // namespace rr
