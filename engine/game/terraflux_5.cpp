// Terraflux 5: two bases of the computer against one of the human. What the second one builds joins the first. Every
// robot gets a round of its own, some leave theirs by chance to storm the base of the human.
#include <algorithm>
#include <array>
#include <iterator>

#include "game/ai_helpers.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr int kComputer = 0, kSecondBase = 2;

// The cells a robot walks to one after the other, from the last one back to the first.
struct Round {
    int base = 0, weapon = 0;  // which robots take it: the base that built them and their head
    int length = 0;
    std::array<Tile, 8> cells{};
    int fork = -1;   // with so many cells reached it leaves the round with one chance in two
    int leaves = 0;  // and goes this far down kWayOut
};
// In the order new robots are given one, each to one robot at a time.
constexpr Round kRounds[] = {
    {0, kMagneton, 4, {{{1, 6}, {3, 6}, {1, 6}, {1, 1}}}},
    {0, kMagneton, 2, {{{4, 6}, {6, 6}}}},
    {0, kMagneton, 2, {{{10, 6}, {12, 6}}}},
    {0, kRockets, 6, {{{7, 5}, {19, 4}, {34, 4}, {35, 15}, {34, 4}, {19, 4}}}},
    {2, kRockets, 8, {{{34, 22}, {33, 34}, {21, 35}, {22, 27}, {21, 21}, {22, 27}, {21, 35}, {33, 34}}}},
    {2, kRockets, 6, {{{31, 18}, {22, 18}, {19, 16}, {6, 16}, {19, 16}, {22, 18}}}, 4, 3},
    {2, kRockets, 6, {{{6, 17}, {20, 17}, {20, 20}, {31, 20}, {20, 20}, {20, 17}}}, 4, 1},
    {0, kRockets, 2, {{{21, 15}, {21, 7}}}},
    {0, kRockets, 1, {{{5, 3}}}},
    {0, kRockets, 1, {{{5, 2}}}},
    {0, kRockets, 1, {{{5, 1}}}},
};
constexpr int kRoundCount = static_cast<int>(std::size(kRounds)), kFirstGuard = 8;
// The way to the base of the human. The guards start at the first cell, the others further on; the last is a detour
// that every second robot takes.
constexpr Tile kWayOut[] = {{13, 17}, {19, 16}, {6, 16}, {3, 25}, {12, 25}};
constexpr int kDetour = 4;
// As far as the human may come before the guards beside the first base stay for good.
constexpr Area kNorthEdge{{0, 0}, {50, 6}};

// patrol of a robot, -1 while it has nothing to do: the round times kSteps plus the cells of it reached, then the same
// for the way out. A step of its own between two cells takes a think, as in the original.
constexpr int kSteps = 20, kLeaving = kRoundCount * kSteps, kStorming = kLeaving + kSteps;
constexpr int kForked = 10;  // added to the cells reached once the robot has stayed on its round
constexpr int kPosted = 2;   // of a guard that stays

constexpr Area only(Tile at) {
    return {at, at};
}

}  // namespace

// rr_soft.exe 0x506240
void World::terraflux_stage_5() {
    // The last one laid blows first (0x419f50).
    winds_ = {{{{8, 18}, {9, 23}}, -1, 0}, {{{13, 18}, {14, 23}}, 1, 0}, {{{14, 23}, {19, 24}}, 0, -1}};
    for (const Wind& wind : winds_)
        for (int y = wind.area.from.y; y <= wind.area.to.y; ++y)
            for (int x = wind.area.from.x; x <= wind.area.to.x; ++x) grid_.at({x, y}) |= kWind;
}

// 0x503170: cell after cell in rows, so a robot blown into the next cell of the row is moved once more. Nothing stops
// it, neither walls nor robots.
void World::blow_winds() {
    for (const Wind& wind : winds_)
        for (int y = wind.area.from.y; y <= wind.area.to.y; ++y)
            for (int x = wind.area.from.x; x <= wind.area.to.x; ++x) {
                const int robot = occupant_[y * grid_.width + x];
                if (robot < 0) continue;
                Robot& r = robots_[robot];
                // Between two cells it counts as on the corner of its step once it is on none of them (0x44a340).
                Tile at = tile_of(r.x, r.y);
                if (r.stepping && std::find(r.step.begin(), r.step.end(), at) == r.step.end()) at = r.step[1];
                if (at != Tile{x, y}) continue;
                unmark(robot);
                r.x += wind_speed_ * static_cast<float>(wind.dx);
                r.y += wind_speed_ * static_cast<float>(wind.dy);
                mark(robot);
            }
}

// 0x503260 (ai_b5.cpp), once for each of the two bases.
void World::terraflux_5() {
    if (!bases_[human_].standing) return hunt_everywhere();
    std::vector<bool> taken(kRoundCount);
    for (const Robot& r : robots_)
        if (!r.dead && r.player == kComputer && r.patrol >= 0 && r.patrol < kLeaving) taken[r.patrol / kSteps] = true;
    if (next_.weapon < 0) next_ = robot_for_a_round(kComputer, taken);
    const bool visited = std::any_of(robots_.begin(), robots_.end(), [&](const Robot& r) {
        return !r.dead && r.player == human_ && kNorthEdge.holds(tile_of(r.x, r.y));
    });
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        const Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol < 0)
            take_a_round(i, taken);
        else if (r.patrol < kFirstGuard * kSteps)
            go_round(i);
        else if (r.patrol < kLeaving)
            stand_beside_the_base(i, visited);
        else if (r.patrol < kStorming)
            leave_for_the_human(i);
        else
            storm_the_human(i);
    }
    Order& second = chosen_[kSecondBase];
    if (second.weapon >= 0 && enqueue(kSecondBase, second.weapon, second.legs, second.booster)) second = {};
    // The code looks for the robots on the rounds of the second base among those of player 2, who has none: it always
    // finds the three rounds empty.
    if (second.weapon < 0) second = robot_for_a_round(kSecondBase, std::vector<bool>(kRoundCount));
}

// With the base of the human gone.
void World::hunt_everywhere() {
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        const Robot& r = robots_[i];
        if (r.dead || r.player != kComputer || r.order >= 0) continue;
        if (const int prey = nearest_enemy(robots_, r); prey >= 0) attack(i, prey);
    }
}

// The first empty one for its base and head, if there is any.
void World::take_a_round(int robot, std::vector<bool>& taken) {
    Robot& r = robots_[robot];
    for (int k = 0; k < kRoundCount; ++k) {
        if (taken[k] || kRounds[k].base != r.maker || kRounds[k].weapon != r.weapon) continue;
        r.patrol = k * kSteps;
        taken[k] = true;
        return;
    }
}

// What a base builds next: a Magneton, else a Rocket Launcher, while it has fewer of them, built and ordered, than
// there are empty rounds.
Order World::robot_for_a_round(int base, const std::vector<bool>& taken) {
    for (const int weapon : {kMagneton, kRockets}) {
        int wanted = 0;
        for (int k = 0; k < kRoundCount; ++k)
            wanted += !taken[k] && kRounds[k].base == base && kRounds[k].weapon == weapon;
        for (const Order& order : orders_[base]) wanted -= order.weapon == weapon;
        for (const Robot& r : robots_)
            wanted -= !r.dead && r.player == kComputer && r.maker == base && r.weapon == weapon;
        if (wanted <= 0) continue;
        return {weapon, kFourLegs, 0, weapon == kMagneton ? kRangeBooster : draw(2) - 1};
    }
    return {};
}

// Goes for the enemy it sees, else on to a cell drawn in the area; true once it is there.
bool World::advance(int robot, const Area& to) {
    const Robot& r = robots_[robot];
    const int enemy = foe(r);
    if (enemy >= 0) {
        if (r.order != enemy) attack(robot, enemy);
        return false;
    }
    if (r.next < 0) send(robot, to);
    return to.holds(tile_of(r.x, r.y));
}

void World::go_round(int robot) {
    Robot& r = robots_[robot];
    const Round& round = kRounds[r.patrol / kSteps];
    const int start = r.patrol - r.patrol % kSteps, forked = r.patrol - start >= kForked ? kForked : 0;
    const int reached = r.patrol - start - forked;
    if (reached == round.fork && forked == 0)
        r.patrol = draw(10) < 5 ? kLeaving + round.leaves : r.patrol + kForked;
    else if (reached == round.length)
        r.patrol = start;
    else if (advance(robot, only(round.cells[reached])))
        ++r.patrol;
}

// Once there it ends its way (0x4401d0). With a robot of the human in the north it stays for good, eight times in ten.
void World::stand_beside_the_base(int robot, bool visited) {
    Robot& r = robots_[robot];
    const int step = r.patrol % kSteps;
    if (step == kPosted) {
        keep_guard(robot);
    } else if (step == 0) {
        r.patrol += advance(robot, only(kRounds[r.patrol / kSteps].cells[0]));
    } else {
        r.order = -1;
        r.guarded = tile_of(r.x, r.y);
        r.patrol = visited && draw(10) > 1 ? r.patrol + 1 : kLeaving;
    }
}

void World::leave_for_the_human(int robot) {
    Robot& r = robots_[robot];
    const int reached = r.patrol - kLeaving;
    // The first cell and the detour are each followed by a think that only decides.
    if (reached == kDetour)
        r.patrol = draw(2) == 0 ? r.patrol + kForked : kStorming;
    else if (reached == kForked)
        r.patrol = kLeaving + 1;
    else if (advance(robot, only(kWayOut[reached % kForked])))
        r.patrol = reached == 0 ? kLeaving + kForked : reached > kForked ? kStorming : r.patrol + 1;
}

// It turns to whom it sees on its way and back to the base once it sees nobody.
void World::storm_the_human(int robot) {
    const Robot& r = robots_[robot];
    if (r.order >= 0) {
        if (foe(r) < 0) besiege(robot, human_);
    } else if (r.siege < 0) {
        besiege(robot, human_);
    } else if (const int enemy = nearest_seen(robots_, r); enemy >= 0) {
        attack(robot, enemy);
    }
}

}  // namespace rr
