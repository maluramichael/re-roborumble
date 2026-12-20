// What the computer does in a mission: what it builds and where it sends its robots. Read from rr_soft.exe
// (docs/exploration.md, "Der Computergegner"): the computer thinks every third tick (0x47baf0), then runs the code of
// the mission.
// ponytail: only Red Star 1 to 8; every mission has code of its own. That of 5 does nothing but what its setup does
// once (hazards.cpp).
#include <algorithm>
#include <array>
#include <iterator>

#include "game/world.h"

namespace rr {
namespace {

constexpr int kThinkEvery = 3;  // computer_ai_every
constexpr int kHuman = 0, kComputer = 1, kNobody = 2;
constexpr int kMagneton = 5, kLaser = 8, kPulse = 9, kEraser = 10;
constexpr int kLegs2A = 8, kJetCar = 12;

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

// Mission 6 (0x4f97d0): the posts taken once the base of the human is gone.
constexpr Tile kLairs[5] = {{9, 25}, {17, 13}, {35, 10}, {32, 14}, {32, 4}};

// Mission 4 (0x4f7800): where the convoy drives in a phase. Those of the whole convoy keep the formation around the
// carrier, the others are cells of the map.
struct Stop {
    int phase;
    Tile to;
    bool formation;
};
constexpr Stop kStops[] = {
    {0, {27, 45}, true},    {2, {27, 47}, true},    {4, {10, 47}, true},    {7, {3, 47}, true},
    {9, {3, 36}, true},     {11, {10, 36}, true},   {13, {19, 37}, true},   {15, {43, 38}, true},
    {17, {43, 30}, true},   {20, {27, 20}, true},   {22, {30, 1}, false},   {110, {2, 34}, false},
    {120, {10, 34}, false}, {130, {10, 38}, false}, {200, {46, 37}, false}, {210, {45, 33}, false},
    {220, {42, 36}, false}, {410, {16, 29}, false}, {420, {19, 34}, false}, {430, {23, 21}, false}};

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
    // In mission A7 it is the third base that builds.
    const int builder = level_ == 7 ? kNobody : kComputer;
    if (next_.weapon != 0 && enqueue(builder, next_.weapon, next_.legs, next_.booster)) next_ = {};
    if (level_ == 1) alarm();
    if (level_ == 2) red_star_2();
    if (level_ == 3) red_star_3();
    if (level_ == 4) red_star_4();
    if (level_ == 6) red_star_6();
    if (level_ == 7) red_star_7();
    if (level_ == 8) red_star_8();
}

// Goes for an enemy it sees, else walks to the cell; true once it is there.
bool World::march(int robot, Tile to) {
    Robot& r = robots_[robot];
    const int enemy = nearest_seen(robots_, r);
    if (enemy >= 0) {
        if (r.order < 0) attack(robot, enemy);
        return false;
    }
    if (r.order >= 0) r.order = -1, stop(robot);
    if (r.next < 0) move(robot, to);
    return cell_of(r) == to;
}

// Mission A7 (0x4f9dc0). The computer starts with eight strong robots before its base; the gate in front of them opens
// only while a robot stands on its switch. The third base far up builds lasers for it: four guard that base, two fetch
// the speed bonuses there and one of them goes on to hold the switch. Then those before the gate go out and on to the
// base of the human. Once the ground before the gate is left, all of them attack.
// patrol: -1 new, 10 to 14 fetching a bonus, 20 to the switch, 21 on it, 40 waiting for a post at the third base, 41 to
// 48 on the way to one and there, 100 waiting for the gate, 101 through it, 200 attacking, 300 where it is.
void World::red_star_7() {
    constexpr Tile kBonuses[2] = {{33, 5}, {32, 9}}, kSwitch{11, 40}, kDoor{28, 40};
    constexpr Tile kPostsOfThird[4] = {{-2, -2}, {-4, -4}, {-4, 4}, {-2, 2}};  // from its base
    next_ = {kLaser, kLegs2A, 0, kSpeedBooster};
    int guards = 0, grabbers = 0;
    std::array<bool, 4> manned{};
    bool held = false;  // one of them is still on the ground before the gate
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer) continue;
        guards += r.patrol >= 40 && r.patrol <= 49;
        grabbers += r.patrol >= 10 && r.patrol <= 19;
        if (r.patrol >= 41 && r.patrol <= 48) manned[(r.patrol - 41) / 2] = true;
        const Tile at = cell_of(r);
        held |= at.x >= 29 && at.x <= 42 && at.y >= 38 && at.y <= 40;
    }
    all_out_ |= !held;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol < 200 && all_out_) r.patrol = 200;
        const Tile at = cell_of(r);
        if (r.patrol < 0) {
            if (at.y >= 21)
                r.patrol = 100;
            else if (guards < 4)
                r.patrol = 40, ++guards;
            else if (grabbers < 2)
                r.patrol = 10, ++grabbers;
            else
                r.patrol = 300;
        } else if (r.patrol == 10 || r.patrol == 12) {
            const Tile bonus = kBonuses[(r.patrol - 10) / 2];
            if (r.has(kWeaponBonus) || (grid_.at(bonus) & kBonusMask) == 0)
                r.patrol += 2;
            else if (march(i, bonus))
                ++r.patrol;
        } else if (r.patrol == 11 || r.patrol == 13 || r.patrol == 14) {
            r.patrol = 20;
        } else if (r.patrol == 20) {
            if (march(i, kSwitch)) r.patrol = 21;
        } else if (r.patrol == 40) {
            for (int k = 0; k < 4; ++k)
                if (!manned[k]) {
                    r.patrol = 41 + 2 * k;
                    manned[k] = true;
                    break;
                }
        } else if (r.patrol >= 41 && r.patrol <= 47 && r.patrol % 2 != 0) {
            const Tile off = kPostsOfThird[(r.patrol - 41) / 2];
            const Tile to{bases_[kNobody].at.x + off.x, bases_[kNobody].at.y + off.y};
            if (r.next < 0) move(i, to);
            if (cell_of(r) == to) ++r.patrol;
        } else if (r.patrol == 100) {
            if (r.next < 0 && (grid_.at(kDoor) & kTaken) == 0) {
                const int x = 12 + draw(16), y = 39 + draw(3);
                move(i, {x, y});
            }
            if (at.x >= 12 && at.x <= 27 && at.y >= 39 && at.y <= 41) r.patrol = 101;
        } else if (r.patrol == 101) {
            r.patrol = 200;
        } else if (r.patrol == 200 && r.order < 0) {
            const int enemy = nearest_seen(robots_, r);
            if (enemy >= 0)
                attack(i, enemy);
            else if (bases_[kHuman].standing && r.siege < 0)
                move(i, bases_[kHuman].at);
        }
    }
}

// Mission A8 (0x4fa8a0), after a wait of 80 thinks: the squads go for the base of the human one after the other, one
// robot a think. The next squad follows once less than two of the one before are left. Lost with the base.
// patrol: the squad.
void World::red_star_8() {
    if (waits_ > 0) {
        --waits_;
        return;
    }
    if (!bases_[kHuman].standing) return decide(Outcome::kLost);
    std::array<int, 8> left{};
    for (const Robot& r : robots_)
        if (!r.dead && r.player == kComputer && r.patrol >= 0) ++left[r.patrol];
    for (const int squad : squads_) {
        if (left[squad] == 0) continue;
        for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
            const Robot& r = robots_[i];
            if (r.dead || r.player != kComputer || r.patrol != squad || r.siege >= 0) continue;
            move(i, bases_[kHuman].at);
            break;
        }
        if (left[squad] > 1) return;
    }
}

// Mission A4: a convoy brings the prototype to the tunnel at the top of the map. Its carrier, the robot with the
// magnetic head, has to be left alone while the others are destroyed: lost if it falls or drives into the tunnel, won
// once it is the only one left. With two pulse guns or less it belongs to nobody and stays where it is. The lasers of
// the escort drive ahead of it to lie in wait.
// patrol: the phase of the original, -1 before the formation is taken.
void World::red_star_4() {
    int carrier = -1, left = 0, guards = 0;
    for (size_t i = 0; i < robots_.size(); ++i) {
        const Robot& r = robots_[i];
        if (r.dead || (r.player != kComputer && r.player != kNobody)) continue;
        ++left;
        if (r.weapon == kMagneton) carrier = static_cast<int>(i);
        guards += r.player == kComputer && r.weapon == kPulse;
    }
    if (carrier < 0) return decide(Outcome::kLost);
    if (left == 1) return decide(Outcome::kWon);
    if (cell_of(robots_[carrier]).y == 1) return decide(Outcome::kLost);
    if (guards <= 2) robots_[carrier].player = kNobody;
    robots_[carrier].passive = true;

    // How many of the computer are in a phase of the convoy (below 23) or in a group of ten of the lasers' own.
    std::array<int, 23> at{};
    std::array<int, 51> group{};
    int ambushing = 0, returning = 0;  // lasers not yet in wait, not yet back
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer || r.patrol < 0) continue;
        if (r.patrol < 23) ++at[r.patrol];
        if (r.patrol >= 100) ++group[r.patrol / 10];
        ambushing += r.weapon == kLaser && r.patrol < 300;
        returning += r.weapon == kLaser && r.patrol < 500;
    }
    // The first of the three ways no laser has taken, for one that stands in `phase`.
    const auto take = [&](int& phase, int first) {
        for (int way = first; way < first + 30; way += 10)
            if (group[way / 10] == 0) {
                phase = way;
                group[way / 10] = 1;
                return;
            }
    };
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol < 0) {
            r.offset = {cell_of(r).x - cell_of(robots_[carrier]).x, cell_of(r).y - cell_of(robots_[carrier]).y};
            r.patrol = 0;
            continue;
        }
        int& phase = r.patrol;
        const auto stop =
            std::find_if(std::begin(kStops), std::end(kStops), [&](const Stop& s) { return s.phase == phase; });
        if (stop != std::end(kStops)) {
            const Tile to = stop->formation ? Tile{stop->to.x + r.offset.x, stop->to.y + r.offset.y} : stop->to;
            if (r.next < 0) move(i, to);
            if (cell_of(r) == to) ++phase;
            continue;
        }
        switch (phase) {
            case 1:
            case 3:
            case 8:
            case 10:
            case 12:
            case 16:
            case 21:
                if (at[phase - 1] == 0) ++phase;
                break;
            case 5:
                if (at[4] == 0) phase = r.weapon == kLaser ? 100 : 6;
                break;
            case 6:
                if (group[10] + group[11] + group[12] + group[13] == 0) phase = 7;
                break;
            case 14:
                if (ambushing == 0) phase = 15;
                break;
            case 18:
                if (at[17] != 0 || group[41] + group[42] + group[43] != 0) break;
                for (Robot& other : robots_)
                    if (!other.dead && other.player == kComputer && other.weapon == kLaser) other.patrol = 400;
                phase = 19;
                at[17] = 1;  // one of them in a think
                break;
            case 19:
                if (returning == 0) phase = 20;
                break;
            case 100:
                take(phase, 110);
                break;
            case 111:
            case 121:
            case 131:
                phase = 140;
                break;
            case 140:
                if (at[14] != 0) phase = 141;
                break;
            case 141:
                take(phase, 200);
                break;
            case 201:
            case 211:
            case 221:
                phase = 300;
                break;
            case 400:
                take(phase, 410);
                break;
            case 411:
            case 421:
            case 431:
                phase = 500;
                break;
            default:  // 300 and 500: where it stays
                break;
        }
    }
}

// Mission A6 (0x4f97d0), after a wait of 80 thinks: all of them go for the base of the human. Once that is gone, the
// first five take posts, the sixth and all further ones go for a robot of the human. Each think moves one of them on.
// patrol: -1 not sent yet, 0 to the base, 1 waiting for a post, else ten times the post, plus 1 once there; 100 hunts.
void World::red_star_6() {
    if (waits_ > 0) {
        --waits_;
        return;
    }
    // The oldest robot of the human.
    int prey = -1;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i)
        if (!robots_[i].dead && robots_[i].player == kHuman) prey = i;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol < 0) {
            move(i, bases_[kHuman].at);
            r.patrol = 0;
            return;
        }
        if (r.patrol == 0) {
            if (bases_[kHuman].standing) continue;
            r.patrol = 1;
            return;
        }
        if (r.patrol == 1) {
            const auto posted = std::count_if(robots_.begin(), robots_.end(),
                                              [](const Robot& o) { return o.player == kComputer && o.patrol >= 30; });
            r.patrol = posted < 5 ? 30 + 10 * static_cast<int>(posted) : 100;
            return;
        }
        if (r.patrol == 100) {
            if (prey >= 0 && r.order < 0) attack(i, prey);
            continue;
        }
        const Tile to = kLairs[r.patrol / 10 - 3];
        if (r.patrol % 10 == 0) {
            if (!post(i, to, to, false)) continue;
            ++r.patrol;
        } else if (r.patrol == 31) {
            r.patrol = 32;  // it stays
        } else if (r.patrol == 32) {
            continue;
        } else {
            r.patrol = 100;
        }
        return;
    }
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
