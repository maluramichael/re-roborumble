// What the computer does in a mission: what it builds and where it sends its robots. Read from rr_soft.exe
// (docs/exploration.md, "Der Computergegner"): the computer thinks every third tick (0x47baf0), then runs the code of
// the mission.
// ponytail: only Red Star 1 to 3; every mission has code of its own.
#include <array>

#include "game/world.h"

namespace rr {
namespace {

constexpr int kThinkEvery = 3;  // computer_ai_every
constexpr int kHuman = 0, kComputer = 1;
constexpr int kLaser = 8, kPulse = 9, kEraser = 10;
constexpr int kLegs2A = 8, kJetCar = 12, kSpeedBooster = 0;

// Mission 3 (0x4f70c0): the posts of the four erasers, the cells of the defense bonuses.
constexpr Tile kPosts[4] = {{7, 7}, {17, 6}, {20, 6}, {7, 14}};

// Mission 2 (0x4f62f0): the two guards walk into these cells and stay.
constexpr Tile kGuardFrom{21, 22}, kGuardTo{22, 22};

// The ways of the others (0x4f6524), one drawn for each robot; past the last cell it goes for the base of the human.
struct Way {
    int length;
    std::array<Tile, 3> cells;
};
constexpr Way kWays[8] = {{2, {{{42, 2}, {42, 41}}}},           {2, {{{38, 5}, {39, 39}}}},
                          {3, {{{39, 5}, {37, 31}, {25, 32}}}}, {3, {{{36, 8}, {36, 25}, {22, 27}}}},
                          {3, {{{7, 8}, {13, 25}, {21, 28}}}},  {3, {{{2, 2}, {2, 37}, {10, 39}}}},
                          {3, {{{5, 5}, {5, 32}, {20, 32}}}},   {3, {{{5, 5}, {5, 32}, {9, 39}}}}};

Tile cell_of(const Robot& r) {
    return {static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

int nearest_seen(const std::vector<Robot>& robots, const Robot& from) {
    int nearest = -1;
    float best = 0;
    for (const int v : from.seen) {
        const float dx = robots[v].x - from.x, dy = robots[v].y - from.y, far = dx * dx + dy * dy;
        if (!robots[v].dead && (nearest < 0 || far < best)) nearest = v, best = far;
    }
    return nearest;
}

}  // namespace

void World::think() {
    if (++thought_ < kThinkEvery) return;
    thought_ = 0;
    // What the mission's code chose the last time goes into the production once the funds reach.
    if (next_.weapon != 0 && enqueue(kComputer, next_.weapon, next_.legs, next_.booster)) next_ = {};
    if (level_ == 1) alarm();
    if (level_ == 2) red_star_2();
    if (level_ == 3) red_star_3();
}

// Mission A1: the robots of the computer wait until one of them sees an enemy, then all of them go for it.
void World::alarm() {
    const int count = static_cast<int>(robots_.size());
    for (int i = count - 1; i >= 0; --i) {
        if (robots_[i].dead || robots_[i].player != kComputer) continue;
        const int enemy = nearest_seen(robots_, robots_[i]);
        if (enemy < 0) continue;
        for (int j = count - 1; j >= 0; --j)
            if (!robots_[j].dead && robots_[j].player == kComputer && robots_[j].order < 0) attack(j, enemy);
        return;
    }
}

// Mission A2 (0x4f62f0): two robots with a pulse gun hold the middle, all further ones have a laser, jet car legs and
// the speed booster and search the map for the base of the human.
void World::red_star_2() {
    const int count = static_cast<int>(robots_.size());
    if (!bases_[kHuman].standing) return hunt();
    int guards = 0;
    for (const Robot& r : robots_) guards += !r.dead && r.player == kComputer && r.weapon == kPulse;
    for (const Order& order : orders_[kComputer]) guards += order.weapon == kPulse;
    next_ = guards < 2 ? Order{kPulse, kLegs2A, 0} : Order{kLaser, kJetCar, 0, kSpeedBooster};
    for (int i = count - 1; i >= 0; --i) {
        if (robots_[i].dead || robots_[i].player != kComputer) continue;
        if (robots_[i].weapon == kPulse)
            guard(i);
        else
            patrol(i);
    }
}

// Once the base of the human is gone there is nothing left to search for: they go for whom they see.
void World::hunt() {
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        if (robots_[i].dead || robots_[i].player != kComputer || robots_[i].order >= 0) continue;
        const int enemy = nearest_seen(robots_, robots_[i]);
        if (enemy >= 0) attack(i, enemy);
    }
}

// Mission A3 (0x4f70c0): four robots with an eraser take the posts, all further ones have a laser or a pulse gun, some
// with the speed booster, and go for the base of the human three at a time and more.
// patrol of an eraser: -1 no post yet, else ten times the post, plus 1 once there. Of the others: -1 new, 0 waiting for
// company, 1 on the way to the base.
void World::red_star_3() {
    if (!bases_[kHuman].standing) return hunt();
    int erasers = 0, waiting = 0;
    std::array<bool, 4> held{};
    for (const Order& order : orders_[kComputer]) erasers += order.weapon == kEraser;
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer) continue;
        if (r.weapon != kEraser) {
            waiting += r.patrol == 0;
            continue;
        }
        ++erasers;
        if (r.patrol >= 10) held[r.patrol / 10 - 1] = true;
    }
    if (erasers < 4) {
        next_ = {kEraser, kLegs2A, 0};
    } else {
        const int weapon = kLaser + draw(2);
        const int booster = draw(2) - 1;  // none or the speed booster
        next_ = {weapon, kLegs2A, 0, booster};
    }
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.weapon == kEraser) {
            for (int k = 0; r.patrol < 0 && k < 4; ++k)
                if (!held[k]) r.patrol = 10 * (k + 1), held[k] = true;
            if (r.patrol >= 10 && r.patrol % 10 == 0) {
                const Tile at = kPosts[r.patrol / 10 - 1];
                if (post(i, at, at, false)) ++r.patrol;
            }
        } else if (r.patrol < 0) {
            r.patrol = 0;
        } else if (r.patrol == 0) {
            r.patrol = waiting > 2;
        } else if (r.siege < 0 || r.next < 0) {
            move(i, bases_[kHuman].at);
        }
    }
}

// Sends a robot into the row of cells from `from` to `to`; true once it enters one, where its walk then ends
// (0x47b8b0, 0x4401d0). `send` orders it anew even while it walks.
bool World::post(int robot, Tile from, Tile to, bool send) {
    Robot& r = robots_[robot];
    if (send || r.next < 0) move(robot, {from.x + draw(to.x - from.x + 1), from.y});
    const Tile next = r.next >= 0 ? r.route[r.next] : cell_of(r);
    const int taken = occupant_[next.y * grid_.width + next.x];
    if (next.x < from.x || next.x > to.x || next.y < from.y || next.y > to.y || (taken >= 0 && taken != robot))
        return false;
    if (r.next >= 0) {
        r.route.erase(r.route.begin(), r.route.begin() + r.next);
        r.next = 0;
        r.target = next;
        r.rethink = 0;
    }
    return true;
}

// patrol: -1 not sent yet, 0 on the way to the post, 1 there for good.
void World::guard(int robot) {
    const int patrol = robots_[robot].patrol;
    if (patrol != 1) robots_[robot].patrol = post(robot, kGuardFrom, kGuardTo, patrol < 0);
}

// patrol: -1 no way drawn yet, else ten times the way plus how many of its cells the robot has reached.
void World::patrol(int robot) {
    Robot& r = robots_[robot];
    if (r.patrol < 0) {
        r.patrol = 10 * draw(8);
        return;
    }
    const Way& way = kWays[r.patrol / 10];
    const int reached = r.patrol % 10;
    if (reached >= way.length) {
        if (r.siege < 0 || r.next < 0) move(robot, bases_[kHuman].at);
        return;
    }
    const Tile to = way.cells[reached];
    if (r.next < 0) move(robot, to);
    if (cell_of(r) == to) ++r.patrol;
}

}  // namespace rr
