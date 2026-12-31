// What the computer does in a mission: what it builds and where it sends its robots. Read from rr_soft.exe
// (docs/exploration.md, "Der Computergegner"): the computer thinks every third tick (0x47baf0), then runs the code of
// the mission.
// Red Star only, every mission has code of its own. That of 5 does nothing but what its setup does once (hazards.cpp).
// Terraflux: terraflux.cpp.
#include <algorithm>
#include <array>
#include <iterator>

#include "game/ai_helpers.h"

namespace rr {
namespace {

constexpr int kThinkEvery = 3;  // computer_ai_every
constexpr int kHuman = 0, kComputer = 1, kNobody = 2;

// The flight of a robot of mission A9, of adjust.ini: min_escape_dist, check_penalty_radius,
// available_penalty_threshold and available_penalty.
constexpr float kEscapeNear = 2000, kCramped = 0.3f;
constexpr int kRoomRadius = 2, kRoom = 20;

// Mission 10 (0x4fbd00): in these states a robot of the computer walks to the cell and then takes the next one.
struct Leg {
    int state;
    Tile to;
};
constexpr Leg kLegs10[] = {{10, {23, 28}}, {20, {22, 27}}, {21, {21, 27}}, {30, {17, 27}}, {40, {23, 20}},
                           {50, {26, 21}}, {60, {18, 24}}, {61, {16, 24}}, {80, {18, 24}}, {81, {16, 24}},
                           {82, {6, 12}},  {83, {37, 12}}, {84, {37, 36}}, {85, {6, 36}}};

// Mission 11 (0x4fc8d0, ai_a11.cpp), for each of the three computer players: the switch of a gate, the cell before it
// and where the first and the second of its two attacking cubes unfold.
constexpr std::array<Tile, 4> kWays11[kPlayers - 1] = {{{{9, 13}, {9, 15}, {18, 31}, {18, 35}}},
                                                       {{{9, 13}, {9, 15}, {22, 31}, {22, 35}}},
                                                       {{{29, 13}, {29, 15}, {23, 33}, {17, 33}}}};

// Mission 13 (0x4fd610, ai_a13.cpp): the switches of the rail cars, which its erasers hold; the walks of its
// teleporters, of which the first starts at the top of the list; and the rounds of its disturbers.
constexpr Tile kSwitches13[4] = {{26, 14}, {26, 24}, {21, 19}, {31, 19}};
struct Walk {
    int length;
    std::array<Tile, 6> cells;
};
constexpr Walk kWalks13[4] = {{6, {{{31, 20}, {33, 20}, {32, 24}, {34, 24}, {36, 24}, {31, 42}}}},
                              {6, {{{31, 20}, {33, 20}, {32, 24}, {34, 24}, {36, 24}, {31, 45}}}},
                              {4, {{{18, 15}, {16, 15}, {10, 42}, {27, 42}}}},
                              {4, {{{21, 27}, {21, 29}, {6, 46}, {27, 46}}}}};
constexpr std::array<Tile, 4> kRounds13[4] = {{{{30, 23}, {27, 23}, {30, 23}, {30, 20}}},
                                              {{{22, 23}, {25, 23}, {22, 23}, {22, 20}}},
                                              {{{22, 15}, {25, 15}, {22, 15}, {22, 18}}},
                                              {{{30, 15}, {27, 15}, {30, 15}, {30, 18}}}};

// Mission 14 (0x4ff1c0, ai_a14.cpp): the walks of its pulse guns and erasers by the state they begin with; the first
// two of the pulse guns go to and fro, the others stay at their end.
struct Guard {
    int state;
    Tile from, to;
    bool round;
};
constexpr Guard kPulses14[4] = {{1, {39, 45}, {6, 45}, true},
                                {11, {6, 47}, {39, 47}, true},
                                {21, {26, 48}, {40, 48}, false},
                                {31, {20, 46}, {5, 46}, false}};
constexpr Tile kErasers14[2] = {{22, 44}, {27, 44}};  // states 21 and 31
constexpr int kAttackRow = 41;                        // from this row on its guards go for an enemy one of them sees

// Mission 15 (0x500010, ai_a15.cpp): in these states a robot walks to the cell, fighting on its way; in the states of
// kHalt it stands still and takes the next one. The switch opens the middle door, which the computer attacks through.
constexpr Leg kLegs15[] = {{10, {6, 6}},  {11, {6, 7}},   {20, {4, 15}}, {30, {6, 3}},   {40, {44, 8}}, {50, {42, 8}},
                           {60, {43, 7}}, {61, {47, 17}}, {70, {43, 7}}, {71, {43, 17}}, {80, {43, 7}}, {81, {41, 17}}};
constexpr int kHalt15[] = {12, 21, 31, 41, 51, 62, 72, 82};
constexpr Tile kSwitch15{28, 34}, kDoor15{42, 18};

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

// The first of the four that nobody has yet, from now on taken; -1 when all are.
int take_first_free(std::array<bool, 4>& taken) {
    for (int k = 0; k < 4; ++k)
        if (!taken[k]) {
            taken[k] = true;
            return k;
        }
    return -1;
}

}  // namespace

int nearest_seen(const std::vector<Robot>& robots, const Robot& from) {
    return nearest_seen(robots, from, [](const Robot&) { return true; });
}

int seen_alive(const std::vector<Robot>& robots, const Robot& from) {
    return static_cast<int>(std::count_if(from.seen.begin(), from.seen.end(), [&](int v) { return !robots[v].dead; }));
}

int nearest_enemy(const std::vector<Robot>& robots, const Robot& from, int weapon) {
    int nearest = -1;
    float best = 0;
    for (size_t i = 0; i < robots.size(); ++i) {
        const Robot& o = robots[i];
        const float dx = o.x - from.x, dy = o.y - from.y, far = dx * dx + dy * dy;
        if (o.dead || o.player == from.player || (weapon >= 0 && o.weapon != weapon)) continue;
        if (nearest < 0 || far < best) nearest = static_cast<int>(i), best = far;
    }
    return nearest;
}

void World::think() {
    if (++thought_ < kThinkEvery) return;
    thought_ = 0;
    if (storm_drain()) return think_storm_drain();
    // What the mission's code chose the last time goes into the production once the funds reach.
    // In mission A7 it is the third base that builds.
    const int builder = red_star(7) ? kNobody : 1 - human_;
    if (next_.weapon >= 0 && enqueue(builder, next_.weapon, next_.legs, next_.booster)) next_ = {};
    if (side_ == 1) return think_terraflux();
    if (red_star(1)) alarm(kComputer);
    if (red_star(2)) red_star_2();
    if (red_star(3)) red_star_3();
    if (red_star(4)) red_star_4();
    if (red_star(6)) red_star_6();
    if (red_star(7)) red_star_7();
    if (red_star(8)) red_star_8();
    if (red_star(9)) red_star_9();
    if (red_star(10)) red_star_10();
    if (red_star(11)) red_star_11();
    if (red_star(12)) red_star_12();
    if (red_star(13)) red_star_13();
    if (red_star(14)) red_star_14();
    if (red_star(15)) red_star_15();
    if (red_star(16)) red_star_16();
}

// Order 5 (0x43c4a4): a standing robot with enemies within min_escape_dist walks to the cell up to three away that lies
// furthest from them; one with little room around it counts less. Without a better cell it goes anywhere.
// ponytail: looked at when the computer thinks, the original looks every tick.
void World::flee(int robot) {
    Robot& r = robots_[robot];
    if (r.next >= 0) return;
    std::vector<size_t> near;
    for (size_t i = 0; i < robots_.size(); ++i) {
        const Robot& o = robots_[i];
        const float dx = o.x - r.x, dy = o.y - r.y;
        if (!o.dead && o.player != r.player && dx * dx + dy * dy < kEscapeNear * kEscapeNear) near.push_back(i);
    }
    if (near.empty()) return;
    const auto far_from = [&](float x, float y) {
        float sum = 0;
        for (const size_t i : near)
            sum += (robots_[i].x - x) * (robots_[i].x - x) + (robots_[i].y - y) * (robots_[i].y - y);
        return sum;
    };
    const uint32_t mask = legs_mask(r.legs);
    const auto open = [&](Tile t) { return grid_.inside(t) && grid_.free(t, mask); };
    const Tile here = tile_of(r.x, r.y);
    float best = 0;
    Tile to{};
    for (int y = here.y - 3; y <= here.y + 3; ++y)
        for (int x = here.x - 3; x <= here.x + 3; ++x) {
            if (!open({x, y})) continue;
            int room = 0;
            for (int dy = -kRoomRadius; dy <= kRoomRadius; ++dy)
                for (int dx = -kRoomRadius; dx <= kRoomRadius; ++dx) room += open({x + dx, y + dy});
            const float far = far_from(x * 200.0f + 100, y * 200.0f + 100) * (room < kRoom ? kCramped : 1);
            if (far > best) best = far, to = {x, y};
        }
    if (best <= far_from(r.x, r.y)) {
        const int x = 1 + draw(grid_.width - 2);
        to = {x, 1 + draw(grid_.height - 2)};
    }
    move(robot, to);
}

// Mission A9 (0x4fb550), after a wait of 80 thinks: robots with alien bonuses. One roams around its base and goes for
// what it sees. All others go for the base of the human, fight up to three enemies and run from more.
// patrol: -1 new, 0 to the base, 1 fighting, 2 fleeing, 4 hunting, 100 roaming, 101 after an enemy.
void World::red_star_9() {
    if (waits_ > 0) {
        --waits_;
        return;
    }
    if (next_.weapon < 0) {
        constexpr int kWeapons[4] = {kLaser, kPulse, kEraser, kBuzzer};
        constexpr int kChassis[4] = {kTwoLegsBrainpower, kSpider, kJetCar, kHovercraft};
        const int weapon = kWeapons[draw(4)];
        next_ = {weapon, kChassis[draw(4)], 0};
    }
    int collectors = 0;
    for (const Robot& r : robots_) collectors += !r.dead && r.player == kComputer && r.patrol >= 100 && r.patrol < 200;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (!bases_[kHuman].standing) r.patrol = 4;
        const int seen = seen_alive(robots_, r), enemy = nearest_seen(robots_, r);
        if (r.patrol < 0) {
            r.bonuses |= 1 << kSpeedBonus | 1 << kDefenseBonus;
            r.patrol = 0;
            if (collectors == 0) r.bonuses |= 1 << kWeaponBonus, r.patrol = 100, collectors = 1;
        } else if (r.patrol == 0) {
            if (r.siege < 0) move(i, bases_[kHuman].at);
            if (seen > 0) r.patrol = seen < 4 ? 1 : 2;
        } else if (r.patrol == 1) {
            if (enemy >= 0 && r.order != enemy) attack(i, enemy);
            if (seen == 0)
                r.patrol = 0;
            else if (seen > 3)
                r.patrol = 2;
        } else if (r.patrol == 2) {
            r.order = r.siege = -1;
            flee(i);
            if (seen == 0) r.patrol = 0;
        } else if (r.patrol == 4) {
            const int prey = r.order < 0 ? nearest_enemy(robots_, r) : -1;
            if (prey >= 0) attack(i, prey);
        } else if (r.patrol == 100) {
            if (r.next < 0) {
                constexpr Tile kCorners[4] = {{-3, -3}, {3, -3}, {3, 3}, {-3, 3}};
                const int dx = draw(7) - 3;
                Tile off{dx, draw(7) - 3};
                if (std::abs(off.x) < 2 && std::abs(off.y) < 2) off = kCorners[draw(4)];
                move(i, {bases_[kComputer].at.x + off.x, bases_[kComputer].at.y + off.y});
            }
            if (enemy >= 0) attack(i, enemy), r.patrol = 101;
        } else if (enemy < 0) {
            r.patrol = 100;
        } else if (r.order != enemy) {
            attack(i, enemy);
        }
    }
}

// Mission A10 (0x4fbd00): five spiders with pulse guns take posts around the base, hovercraft with the attack booster
// follow without end. Of two such, one opens the gate and goes through it for the human, another goes through it and
// then rounds the map until the human's base comes.
// patrol: -1 new, else ten times the post (kLegs10), 100 and 200 attacking.
void World::red_star_10() {
    int spiders = 0;
    std::array<bool, 8> taken{};
    taken[6] = true;  // the original never gives the seventh post away
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer) continue;
        spiders += r.weapon == kPulse && r.legs == kSpider;
        if (r.patrol >= 10 && r.patrol < 90) taken[r.patrol / 10 - 1] = true;
    }
    for (const Order& order : orders_[kComputer]) spiders += order.weapon == kPulse && order.legs == kSpider;
    if (next_.weapon < 0) {
        constexpr int kWeapons[4] = {kLaser, kPulse, kEraser, kBuzzer};
        next_ = spiders < 5 ? Order{kPulse, kSpider, 0, kAttackBooster}
                            : Order{kWeapons[draw(4)], kHovercraft, 0, kAttackBooster};
    }
    int hunters = 0;  // of the force fields of the human, two a think
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        const auto leg =
            std::find_if(std::begin(kLegs10), std::end(kLegs10), [&](const Leg& l) { return l.state == r.patrol; });
        if (leg != std::end(kLegs10)) {
            make_for(i, leg->to);
        } else if (r.patrol < 0) {
            const int first = r.legs == kSpider ? 0 : 5, end = r.legs == kSpider ? 5 : 8;
            for (int k = first; k < end; ++k)
                if (!taken[k]) {
                    r.patrol = 10 * (k + 1);
                    taken[k] = true;
                    break;
                }
        } else if (r.patrol == 62) {
            r.patrol = 100;
        } else if (r.patrol == 86) {
            r.patrol = 82;
        } else if (r.patrol == 100) {
            r.patrol = 200;
        } else if (r.patrol == 200) {
            const int enemy = nearest_seen(robots_, r);
            if (r.order >= 0) {
                if (enemy < 0 && robots_[r.order].weapon != kForceField && bases_[kHuman].standing)
                    move(i, bases_[kHuman].at);
            } else if (r.siege < 0) {
                if (bases_[kHuman].standing) {
                    move(i, bases_[kHuman].at);
                } else {
                    const int prey = nearest_enemy(robots_, r);
                    if (prey >= 0) attack(i, prey);
                }
            } else {
                int prey = hunters < 2 ? nearest_enemy(robots_, r, kForceField) : -1;
                if (prey >= 0)
                    ++hunters;
                else
                    prey = enemy;
                if (prey >= 0) attack(i, prey);
            }
        }
    }
}

// Mission A11 (0x4fc8d0): three computer players without start robots build cubes with a pulse gun or a buzzer and the
// range booster, the next one a11_release_timeout thinks after the last is in the production. A cube walks by the
// switch of a gate and waits before it; one of each player and then a second one go on to unfold near the base of the
// human and attack it. Lost with the base.
//
// patrol: -1 new, 0 and 1 to the switch, 2 waiting, 3 and 6 on the way, 4 and 7 unfolding, 5 and 8 attacking.
void World::red_star_11() {
    if (!bases_[kHuman].standing) return decide(Outcome::kLost);
    for (int player = 1; player < kPlayers; ++player) {
        Order& next = chosen_[player];
        if (next.weapon >= 0 && enqueue(player, next.weapon, next.legs, next.booster)) next = {};
        if (next.weapon < 0) {
            if (release_[player] > 0) {
                --release_[player];
            } else {
                next = {draw(2) != 0 ? kPulse : kBuzzer, kCubeLegs, 0, kRangeBooster};
                release_[player] = release_timeout_;
            }
        }
        int first = 0, second = 0;  // on their way or attacking
        for (const Robot& r : robots_) {
            if (r.dead || r.player != player) continue;
            first += r.patrol >= 3 && r.patrol <= 5;
            second += r.patrol >= 6 && r.patrol <= 8;
        }
        const std::array<Tile, 4>& way = kWays11[player - 1];
        for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
            Robot& r = robots_[i];
            if (r.dead || r.player != player) continue;
            if (r.patrol < 0) {
                r.patrol = 0;
            } else if (r.patrol == 2) {
                if (first == 0)
                    r.patrol = 3, first = 1;
                else if (second == 0)
                    r.patrol = 6;
            } else if (r.patrol == 4 || r.patrol == 7) {
                r.patrol += r.morph == 0;
            } else if (r.patrol == 5 || r.patrol == 8) {
                if (r.siege < 0) move(i, bases_[kHuman].at);
            } else {
                make_for(i, way[r.patrol < 2 ? r.patrol : r.patrol == 3 ? 2 : 3]);
            }
        }
    }
}

// Mission A12 (0x4fd500): no base on either side. The robots of the computer have the speed bonus and flee.
void World::red_star_12() {
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        r.bonuses |= 1 << kSpeedBonus;
        flee(i);
    }
}

// The enemy of its order if it sees it, else the nearest its head can do something to (rr_soft.exe 0x442350).
int World::foe(const Robot& robot) const {
    if (robot.order >= 0 && !robots_[robot.order].dead &&
        std::find(robot.seen.begin(), robot.seen.end(), robot.order) != robot.seen.end())
        return robot.order;
    return nearest_seen(robots_, robot, [&](const Robot& other) { return targets(robot, other); });
}

// The robots of a player, built and ordered.
int World::strength(int player) const {
    auto count = orders_[player].size();
    for (const Robot& r : robots_) count += !r.dead && r.player == player;
    return static_cast<int>(count);
}

// To a cell drawn in the area (rr_soft.exe 0x47b780).
void World::send(int robot, const Area& area) {
    const int x = area.from.x + draw(area.to.x - area.from.x + 1);
    move(robot, {x, area.from.y + draw(area.to.y - area.from.y + 1)});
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
    return tile_of(r.x, r.y) == to;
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
    next_ = {kLaser, kTwoLegsBrainpower, 0, kSpeedBooster};
    int guards = 0, grabbers = 0;
    std::array<bool, 4> manned{};
    bool held = false;  // one of them is still on the ground before the gate
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer) continue;
        guards += r.patrol >= 40 && r.patrol <= 49;
        grabbers += r.patrol >= 10 && r.patrol <= 19;
        if (r.patrol >= 41 && r.patrol <= 48) manned[(r.patrol - 41) / 2] = true;
        const Tile at = tile_of(r.x, r.y);
        held |= at.x >= 29 && at.x <= 42 && at.y >= 38 && at.y <= 40;
    }
    all_out_ |= !held;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol < 200 && all_out_) r.patrol = 200;
        const Tile at = tile_of(r.x, r.y);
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
            make_for(i, {bases_[kNobody].at.x + off.x, bases_[kNobody].at.y + off.y});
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

// Mission A4: how many of the computer are in a phase of the convoy (below 23) or in a group of ten of the lasers' own.
struct World::Convoy {
    std::array<int, 23> at{};
    std::array<int, 51> group{};
    int ambushing = 0, returning = 0;  // lasers not yet in wait, not yet back

    // The first of the three ways no laser has taken, for one that stands in `phase`.
    void take(int& phase, int first) {
        for (int way = first; way < first + 30; way += 10)
            if (group[way / 10] == 0) {
                phase = way;
                group[way / 10] = 1;
                return;
            }
    }
};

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
    if (tile_of(robots_[carrier].x, robots_[carrier].y).y == 1) return decide(Outcome::kLost);
    if (guards <= 2) robots_[carrier].player = kNobody;
    robots_[carrier].passive = true;

    Convoy convoy;
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer || r.patrol < 0) continue;
        if (r.patrol < 23) ++convoy.at[r.patrol];
        if (r.patrol >= 100) ++convoy.group[r.patrol / 10];
        convoy.ambushing += r.weapon == kLaser && r.patrol < 300;
        convoy.returning += r.weapon == kLaser && r.patrol < 500;
    }
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol < 0) {
            r.offset = {tile_of(r.x, r.y).x - tile_of(robots_[carrier].x, robots_[carrier].y).x,
                        tile_of(r.x, r.y).y - tile_of(robots_[carrier].x, robots_[carrier].y).y};
            r.patrol = 0;
            continue;
        }
        const auto stop =
            std::find_if(std::begin(kStops), std::end(kStops), [&](const Stop& s) { return s.phase == r.patrol; });
        if (stop != std::end(kStops))
            make_for(i, stop->formation ? Tile{stop->to.x + r.offset.x, stop->to.y + r.offset.y} : stop->to);
        else
            next_phase_4(r, convoy);
    }
}

// The phases of the convoy that wait for the others, and those of the lasers' own ways.
void World::next_phase_4(Robot& r, Convoy& convoy) {
    int& phase = r.patrol;
    switch (phase) {
        case 1:
        case 3:
        case 8:
        case 10:
        case 12:
        case 16:
        case 21:
            if (convoy.at[phase - 1] == 0) ++phase;
            break;
        case 5:
            if (convoy.at[4] == 0) phase = r.weapon == kLaser ? 100 : 6;
            break;
        case 6:
            if (convoy.group[10] + convoy.group[11] + convoy.group[12] + convoy.group[13] == 0) phase = 7;
            break;
        case 14:
            if (convoy.ambushing == 0) phase = 15;
            break;
        case 18:
            if (convoy.at[17] != 0 || convoy.group[41] + convoy.group[42] + convoy.group[43] != 0) break;
            for (Robot& other : robots_)
                if (!other.dead && other.player == kComputer && other.weapon == kLaser) other.patrol = 400;
            phase = 19;
            convoy.at[17] = 1;  // one of them in a think
            break;
        case 19:
            if (convoy.returning == 0) phase = 20;
            break;
        case 100:
            convoy.take(phase, 110);
            break;
        case 111:
        case 121:
        case 131:
            phase = 140;
            break;
        case 140:
            if (convoy.at[14] != 0) phase = 141;
            break;
        case 141:
            convoy.take(phase, 200);
            break;
        case 201:
        case 211:
        case 221:
            phase = 300;
            break;
        case 400:
            convoy.take(phase, 410);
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
void World::alarm(int computer) {
    const int count = static_cast<int>(robots_.size());
    for (int i = count - 1; i >= 0; --i) {
        if (robots_[i].dead || robots_[i].player != computer) continue;
        const int enemy = nearest_seen(robots_, robots_[i]);
        if (enemy < 0) continue;
        for (int j = count - 1; j >= 0; --j)
            if (!robots_[j].dead && robots_[j].player == computer && robots_[j].order < 0) attack(j, enemy);
        return;
    }
}

// Mission A2 (0x4f62f0): two robots with a pulse gun hold the middle, all further ones have a laser, jet car legs and
// the speed booster and search the map for the base of the human.
void World::red_star_2() {
    const int count = static_cast<int>(robots_.size());
    if (!bases_[kHuman].standing) return hunt(kComputer);
    int guards = 0;
    for (const Robot& r : robots_) guards += !r.dead && r.player == kComputer && r.weapon == kPulse;
    for (const Order& order : orders_[kComputer]) guards += order.weapon == kPulse;
    next_ = guards < 2 ? Order{kPulse, kTwoLegsBrainpower, 0} : Order{kLaser, kJetCar, 0, kSpeedBooster};
    for (int i = count - 1; i >= 0; --i) {
        if (robots_[i].dead || robots_[i].player != kComputer) continue;
        if (robots_[i].weapon == kPulse)
            guard(i);
        else
            patrol(i);
    }
}

// Once the base of the human is gone there is nothing left to search for: they go for whom they see.
void World::hunt(int computer) {
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        if (robots_[i].dead || robots_[i].player != computer || robots_[i].order >= 0) continue;
        const int enemy = nearest_seen(robots_, robots_[i]);
        if (enemy >= 0) attack(i, enemy);
    }
}

// Mission A3 (0x4f70c0): four robots with an eraser take the posts, all further ones have a laser or a pulse gun, some
// with the speed booster, and go for the base of the human three at a time and more.
// patrol of an eraser: -1 no post yet, else ten times the post, plus 1 once there. Of the others: -1 new, 0 waiting for
// company, 1 on the way to the base.
void World::red_star_3() {
    if (!bases_[kHuman].standing) return hunt(kComputer);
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
        next_ = {kEraser, kTwoLegsBrainpower, 0};
    } else {
        const int weapon = kLaser + draw(2);
        const int booster = draw(2) - 1;  // none or the speed booster
        next_ = {weapon, kTwoLegsBrainpower, 0, booster};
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
    const Tile next = r.next >= 0 ? r.route[r.next] : tile_of(r.x, r.y);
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

void World::make_for(int robot, Tile to) {
    Robot& r = robots_[robot];
    if (r.next < 0) move(robot, to);
    if (tile_of(r.x, r.y) == to) ++r.patrol;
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
        if (r.siege < 0 || r.next < 0) move(robot, bases_[human_].at);
        return;
    }
    make_for(robot, way.cells[reached]);
}

// Mission 13 (0x4fd610). The cars run the faster the more of its switches are held, by whomever (0x4fedd0). While the
// base of the human stands the computer keeps four disturbers on their rounds and four erasers on the switches, and
// sends teleporters with other heads on long walks before they attack. Then all attack whom they see.
// patrol of a teleporter: 1000 + ten times its walk + the cells reached, 2000 attacking; of an eraser: 0 free, ten
// times its switch, plus 1 once there; of a disturber: 0 free, ten times its round + the corner it makes for.
void World::red_star_13() {
    const auto held = std::count_if(plates_.begin(), plates_.end(), [](const Plate& p) { return p.held; });
    if (!bases_[kHuman].standing) return hunt(kComputer);
    car_speed_ = car_min_ + static_cast<float>(held) * (car_max_ - car_min_) * 0.2f;
    order_13();
    send_teleporters_13();
    man_switches_13();
    go_rounds_13();
}

// Four disturbers first, then four erasers fifty thinks apart, then teleporters up to twelve robots.
void World::order_13() {
    const auto count = [&](int weapon) {
        int found = 0;
        for (const Robot& r : robots_) found += !r.dead && r.player == kComputer && r.weapon == weapon;
        for (const Order& order : orders_[kComputer]) found += order.weapon == weapon;
        return found;
    };
    const bool few = count(kDisturberHead) < 4;
    if (few && next_.weapon < 0) next_ = {kDisturberHead, kTwoLegsBrainpower, 0, kSpeedBooster};
    if (count(kEraser) < 4) {
        if (next_.weapon < 0) {
            if (eraser_wait_ == 0) {
                next_ = {kEraser, kSpider, 0, kRangeBooster};
                eraser_wait_ = 50;
            } else {
                --eraser_wait_;
            }
        }
    } else if (!few) {
        auto robots = orders_[kComputer].size();
        for (const Robot& r : robots_) robots += !r.dead && r.player == kComputer;
        if (robots < 12 && next_.weapon < 0) next_ = {kLaser + draw(4), kTeleporter, 0, draw(4)};
    }
}

// The walks of the teleporters, one robot on each.
void World::send_teleporters_13() {
    std::array<bool, 4> walked{};
    for (const Robot& r : robots_)
        if (!r.dead && r.player == kComputer && r.legs == kTeleporter && r.patrol >= 1000 && r.patrol < 2000)
            walked[(r.patrol - 1000) / 10] = true;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        const Robot& r = robots_[i];
        if (!r.dead && r.player == kComputer && r.legs == kTeleporter) send_teleporter_13(i, walked);
    }
}

void World::send_teleporter_13(int robot, std::array<bool, 4>& walked) {
    Robot& r = robots_[robot];
    if (r.patrol < 0) {
        if (const int k = take_first_free(walked); k >= 0) r.patrol = 1000 + 10 * k;
    } else if (r.patrol >= 1000 && r.patrol < 2000) {
        const Walk& walk = kWalks13[(r.patrol - 1000) / 10];
        const int reached = r.patrol % 10;
        if (reached < walk.length) {
            make_for(robot, walk.cells[reached]);
        } else if (r.next < 0) {
            r.patrol = 2000;
        }
    } else if (r.patrol == 2000) {
        // With an enemy in sight it stands and fires, else it goes on to the base of the human.
        if (nearest_seen(robots_, r) >= 0) {
            if (r.next >= 0) r.order = r.siege = -1, stop(robot);
        } else if (r.order < 0 && r.siege < 0) {
            move(robot, bases_[kHuman].at);
        }
    }
}

// The erasers take the switches. Every one of them gets the weapon and the defense bonus.
void World::man_switches_13() {
    std::array<bool, 4> manned{};
    for (const Robot& r : robots_)
        if (!r.dead && r.player == kComputer && r.weapon == kEraser && r.patrol >= 10 && r.patrol < 50)
            manned[r.patrol / 10 - 1] = true;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer || r.weapon != kEraser) continue;
        if (r.patrol < 0) {
            r.patrol = 0;
            r.bonuses |= 1 << kWeaponBonus | 1 << kDefenseBonus;
            for (int k = 0; k < 4; ++k)
                if (tile_of(r.x, r.y) == kSwitches13[k]) r.patrol = 10 * (k + 1);
        } else if (r.patrol == 0) {
            if (const int k = take_first_free(manned); k >= 0) r.patrol = 10 * (k + 1);
        } else if (r.patrol < 50 && r.patrol % 10 == 0) {
            make_for(i, kSwitches13[r.patrol / 10 - 1]);
        }
    }
}

// The disturbers go round their four corners.
void World::go_rounds_13() {
    std::array<bool, 4> round{};
    for (const Robot& r : robots_)
        if (!r.dead && r.player == kComputer && r.weapon == kDisturberHead && r.patrol >= 10 && r.patrol < 50)
            round[r.patrol / 10 - 1] = true;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer || r.weapon != kDisturberHead) continue;
        if (r.patrol < 0) {
            r.patrol = 0;
        } else if (r.patrol == 0) {
            if (const int k = take_first_free(round); k >= 0) r.patrol = 10 * (k + 1);
        } else if (r.patrol < 50) {
            const Tile to = kRounds13[r.patrol / 10 - 1][r.patrol % 10];
            if (r.next < 0) move(i, to);
            if (tile_of(r.x, r.y) == to) r.patrol = r.patrol / 10 * 10 + (r.patrol % 10 + 1) % 4;
        }
    }
}

// Mission 14 (0x4ff1c0): four pulse guns and two erasers guard the lower edge, then spiders with a laser, buzzer or
// disturber gather in two boxes and attack once more than three stand in theirs.
// patrol of a guard: the state its walk begins with, plus 1 or 2 on the way. Of the others: 100 or 200 on the way to
// a box, plus 1 waiting there, 2 attacking.
void World::red_star_14() {
    order_14();
    int gathered[2] = {};  // at 42 and at 2
    std::array<bool, 4> watched{};
    std::array<bool, 2> posted{};
    int foe = -1, prey = -1;  // the enemy a pulse gun and an eraser of its sees
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer) continue;
        gathered[0] += in_box_14(r, 42);
        gathered[1] += in_box_14(r, 2);
        if (r.weapon == kPulse) {
            if (r.patrol > 0 && r.patrol <= 40) watched[(r.patrol - 1) / 10] = true;
            if (foe < 0) foe = nearest_seen(robots_, r);
        } else if (r.weapon == kEraser) {
            if (r.patrol > 20 && r.patrol <= 40) posted[(r.patrol - 21) / 10] = true;
            if (prey < 0) prey = nearest_seen(robots_, r);
        }
    }
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        const bool guard = r.weapon == kPulse || r.weapon == kEraser;
        const int enemy = r.weapon == kPulse ? foe : r.weapon == kEraser ? prey : -1;
        if (guard && enemy >= 0 && tile_of(r.x, r.y).y >= kAttackRow) {
            if (r.order != enemy) attack(i, enemy);
        } else if (r.weapon == kPulse) {
            watch_14(i, watched);
        } else if (r.weapon == kEraser) {
            if (r.patrol < 0) {
                for (int k = 0; r.patrol < 0 && k < 2; ++k)
                    if (!posted[k]) r.patrol = 21 + 10 * k, posted[k] = true;
            } else if (r.patrol % 10 == 1) {
                make_for(i, kErasers14[(r.patrol - 21) / 10]);
            }
        } else {
            gather_14(i, gathered);
        }
    }
}

// The guards first, each with the booster left over from the order before, then spiders up to fourteen robots.
void World::order_14() {
    int pulses = 0, erasers = 0, total = static_cast<int>(orders_[kComputer].size());
    for (const Order& order : orders_[kComputer]) {
        pulses += order.weapon == kPulse;
        erasers += order.weapon == kEraser;
    }
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer) continue;
        pulses += r.weapon == kPulse;
        erasers += r.weapon == kEraser;
        ++total;
    }
    if (next_.weapon >= 0) return;
    // assumption: a guard is ordered with the booster left over from the last order, the speed booster at first.
    if (pulses < 4) {
        next_ = {kPulse, kTwoLegsFirepower, 0, booster_};
    } else if (erasers < 2) {
        next_ = {kEraser, kTwoLegsFirepower, 0, booster_};
    } else if (total < 14) {
        constexpr int kHeads[3] = {kLaser, kBuzzer, kDisturberHead};
        const int weapon = kHeads[draw(3)];
        booster_ = draw(4);
        next_ = {weapon, kSpider, 0, booster_};
    }
}

bool World::in_box_14(const Robot& r, int left) {
    const Tile at = tile_of(r.x, r.y);
    return at.x >= left && at.x <= left + 4 && at.y >= 42 && at.y <= 46;
}

// A pulse gun takes the first free one of the four guard walks: to its start, to its end and, on a round, again.
void World::watch_14(int robot, std::array<bool, 4>& watched) {
    Robot& r = robots_[robot];
    if (r.patrol < 0) {
        for (int k = 0; r.patrol < 0 && k < 4; ++k)
            if (!watched[k]) r.patrol = kPulses14[k].state, watched[k] = true;
        return;
    }
    const Guard& at = kPulses14[(r.patrol - 1) / 10];
    const int step = r.patrol - at.state;
    if (step == 0)
        make_for(robot, at.from);
    else if (step == 1)
        make_for(robot, at.to);
    else if (at.round)
        r.patrol = at.state;
}

// The spiders draw one of the two boxes, gather in it and attack once more than three stand there.
void World::gather_14(int robot, const int (&gathered)[2]) {
    Robot& r = robots_[robot];
    if (r.patrol < 0) {
        r.patrol = draw(2) != 0 ? 100 : 200;
    } else if (const int left = r.patrol < 200 ? 42 : 2; r.patrol % 100 == 0) {
        if (r.next < 0) move(robot, {left + draw(5), 42 + draw(5)});
        if (in_box_14(r, left)) ++r.patrol;
    } else if (r.patrol % 100 == 1) {
        if (gathered[r.patrol / 100 - 1] > 3) ++r.patrol;
    } else if (r.order < 0 && r.siege < 0) {
        if (bases_[kHuman].standing) move(robot, bases_[kHuman].at);
    } else if (const int seen = nearest_seen(robots_, r); seen >= 0 && seen != r.order) {
        attack(robot, seen);
    }
}

// Mission 15: how many robots are at each task, and whether the door is open.
struct World::Tasks15 {
    std::array<int, 10> tens{};  // the states 10 to 89
    int ready = 0, second = 0, gathered = 0, keepers = 0;
    bool open = false;
};

// Mission 15 (0x500010): one pulse gun, one eraser, one infector and two holos, then sixteen robots in all. Each new
// one takes the first task that has nobody; the infectors and those of three of the tasks have the weapon bonus.
// patrol: the state, 10 to 2001 as the original counts them.
void World::red_star_15() {
    order_15();
    if (!bases_[kHuman].standing) return hunt(kComputer);

    // How many are at each task; the two of the holos by the state they wait in, too.
    Tasks15 tasks;
    for (const Robot& r : robots_) {
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol >= 10 && r.patrol < 90) ++tasks.tens[r.patrol / 10];
        tasks.ready += r.patrol == 73;
        tasks.second += r.patrol == 83;
        tasks.gathered += r.patrol == 1001;
        tasks.keepers += r.patrol >= 2000 && r.patrol < 2100;
    }
    tasks.open = (grid_.at(kDoor15) & kTaken) == 0;
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        if (r.patrol < 0)
            take_task_15(r, tasks);
        else
            do_task_15(i, tasks);
    }
}

void World::order_15() {
    int total = 0, pulses = 0, erasers = 0, infectors = 0, holos = 0;
    const auto count = [&](int weapon) {
        ++total;
        pulses += weapon == kPulse;
        erasers += weapon == kEraser;
        infectors += weapon == kInfector;
        holos += weapon == kHolo;
    };
    for (const Order& order : orders_[kComputer]) count(order.weapon);
    for (const Robot& r : robots_)
        if (!r.dead && r.player == kComputer) count(r.weapon);
    if (next_.weapon >= 0) return;
    if (pulses < 1) {
        next_ = {kPulse, kTwoLegsBrainpower, 0, draw(4)};
    } else if (erasers < 1) {
        next_ = {kEraser, kTwoLegsBrainpower, 0, draw(4)};
    } else if (infectors < 1) {
        next_ = {kInfector, kTwoLegsBrainpower, 0, kRangeBooster};
    } else if (holos < 2) {
        next_ = {kHolo, kTwoLegsBrainpower, 0, kSpeedBooster};
    } else if (total < 16) {
        constexpr int kHeads[5] = {kLaser, kPulse, kEraser, kBuzzer, kInfector};
        constexpr int kChassis[4] = {kTwoLegsBrainpower, kSpider, kJetCar, kHovercraft};
        const int weapon = kHeads[draw(5)];
        next_ = {weapon, kChassis[draw(4)], 0, kSpeedBooster};
    }
}

void World::take_task_15(Robot& r, Tasks15& tasks) {
    std::array<int, 10>& tens = tasks.tens;
    if (r.weapon == kInfector) r.bonuses |= 1 << kWeaponBonus;
    if (tens[7] == 0 && r.weapon == kHolo) {
        r.patrol = 70, tens[7] = 1;
    } else if (tens[8] == 0 && r.weapon == kHolo) {
        r.patrol = 80, tens[8] = 1;
    } else if (tens[1] == 0 && r.weapon == kPulse) {
        r.patrol = 10, tens[1] = 1;
    } else if (tens[2] == 0 && r.weapon == kEraser) {
        r.patrol = 20, tens[2] = 1;
    } else if (tens[3] == 0) {
        r.patrol = 30, tens[3] = 1;
    } else if (const int free = tens[4] == 0 ? 4 : tens[5] == 0 ? 5 : tens[6] == 0 ? 6 : 0; free != 0) {
        r.patrol = 10 * free, tens[free] = 1;
        r.bonuses |= 1 << kWeaponBonus;
    } else if (tasks.keepers < 2) {
        r.patrol = 2000, ++tasks.keepers;
    } else {
        r.patrol = 1000;
    }
}

// To a cell of the rectangle; the next state once it is in it.
void World::walk_15(int robot, Tile from, Tile to) {
    Robot& r = robots_[robot];
    if (r.next < 0) move(robot, {from.x + draw(to.x - from.x + 1), from.y + draw(to.y - from.y + 1)});
    const Tile at = tile_of(r.x, r.y);
    if (at.x >= from.x && at.x <= to.x && at.y >= from.y && at.y <= to.y) ++r.patrol;
}

void World::fight_on_the_way_15(int robot, Tile to) {
    const int enemy = foe(robots_[robot]);
    if (enemy < 0)
        walk_15(robot, to, to);
    else if (enemy != robots_[robot].order)
        attack(robot, enemy);
}

// The state after one of those that wait for the others or for the door.
int World::waited_15(int patrol, const Tasks15& tasks) {
    if (patrol == 42 || patrol == 52) {
        if (tasks.ready != 0 && tasks.second != 0) ++patrol;
        return tasks.open ? 1002 : patrol;
    }
    if (patrol == 1001) return tasks.gathered > 3 ? 1002 : patrol;
    return tasks.open ? 1002 : patrol;  // 63, 73 and 83
}

// 2000 makes for the switch, 2001 stands on it.
void World::keep_switch_15(int robot) {
    Robot& r = robots_[robot];
    if (r.patrol == 2000) {
        if ((grid_.at(kSwitch15) & kTaken) == 0)
            fight_on_the_way_15(robot, kSwitch15);
        else
            walk_15(robot, {kSwitch15.x - 1, kSwitch15.y - 1}, {kSwitch15.x + 1, kSwitch15.y + 1});
        return;
    }
    stop(robot);
    if ((grid_.at(kSwitch15) & kTaken) == 0) r.patrol = 2000;
}

void World::do_task_15(int robot, const Tasks15& tasks) {
    Robot& r = robots_[robot];
    const auto leg =
        std::find_if(std::begin(kLegs15), std::end(kLegs15), [&](const Leg& l) { return l.state == r.patrol; });
    if (leg != std::end(kLegs15)) {
        fight_on_the_way_15(robot, leg->to);
    } else if (std::find(std::begin(kHalt15), std::end(kHalt15), r.patrol) != std::end(kHalt15)) {
        stop(robot);
        if (++r.patrol == 83 && tasks.open) r.patrol = 1002;
    } else if (r.patrol == 42 || r.patrol == 52 || r.patrol == 63 || r.patrol == 73 || r.patrol == 83 ||
               r.patrol == 1001) {
        r.patrol = waited_15(r.patrol, tasks);
    } else if (r.patrol == 1000) {
        walk_15(robot, {7, 4}, {9, 6});
    } else if (r.patrol == 43 || r.patrol == 53 || r.patrol == 1002) {
        // To the base of the human; at it, on whoever it sees.
        if (r.order >= 0) {
            if (foe(r) < 0) move(robot, bases_[kHuman].at);
        } else if (r.siege < 0) {
            move(robot, bases_[kHuman].at);
        } else if (const int enemy = foe(r); enemy >= 0) {
            attack(robot, enemy);
        }
    } else if (r.patrol == 2000 || r.patrol == 2001) {
        keep_switch_15(robot);
    }
}

// Mission A16 (0x513ee0). The three robots of the computer cannot be destroyed. They walk their ways to the super
// weapon beyond the last gate and open the gates on the way themselves; whoever stands before it first wins.
// patrol: the numbers of the original, one step of a way each.
void World::red_star_16() {
    struct Leg {
        int state;
        Tile to;
    };
    static constexpr Leg kRoutes[] = {
        // The first alien: west, then by chance one of two calls on the base of the human, back east and on as the
        // second.
        {1000, {67, 2}},
        {1001, {63, 2}},
        {1002, {63, 5}},
        {1003, {56, 5}},
        {1004, {56, 2}},
        {1005, {32, 2}},
        {1006, {32, 7}},
        {1007, {17, 7}},
        {1010, {17, 3}},
        {1011, {8, 3}},
        {1013, {17, 3}},
        {1020, {17, 13}},
        {1021, {3, 13}},
        {1022, {3, 8}},
        {1024, {3, 13}},
        {1025, {17, 13}},
        {1100, {17, 7}},
        {1101, {32, 7}},
        {1102, {32, 2}},
        {1103, {56, 2}},
        {1104, {56, 5}},
        {1105, {63, 5}},
        {1106, {63, 2}},
        {1107, {67, 2}},
        {2000, {68, 12}},
        {2001, {64, 12}},
        {2002, {64, 38}},
        {2003, {74, 38}},
        {2004, {74, 55}},
        {2005, {57, 55}},
        {2006, {57, 22}},
        {2007, {52, 22}},
        {2008, {49, 22}},
        {2009, {49, 32}},
        {2010, {39, 32}},
        {2011, {39, 22}},
        {2012, {28, 24}},
        // The second: by the shield to the first switches, then to the last gate.
        {2500, {28, 40}},
        {2501, {36, 46}},
        {2502, {32, 47}},
        {2503, {18, 47}},
        {2504, {14, 42}},
        {2505, {8, 42}},
        {2506, {5, 50}},
        {2507, {5, 55}},
        {2508, {36, 55}},
        {2509, {44, 55}},
        {2510, {45, 56}},
        {2512, {49, 56}},
        {2513, {40, 56}},
        {2514, {40, 72}},
        {2515, {38, 74}},
        {2516, {40, 76}},
        {2517, {40, 86}},
        {2518, {40, 85}},
        {2520, {40, 87}},
        // The others: to the second switches.
        {3000, {8, 25}},
        {3001, {10, 35}},
        {3002, {16, 35}},
        {3003, {15, 42}},
        {3004, {8, 42}},
        {3005, {10, 49}},
        {3006, {10, 52}},
        {3007, {10, 51}},
        {3008, {10, 55}},
        {3009, {20, 55}},
        {3010, {19, 55}},
        {3012, {40, 55}},
        {3013, {40, 74}},
    };
    int aliens = 0, alive = 0;
    bool human_there = false, alien_there = false;
    for (size_t i = 0; i < robots_.size(); ++i) {
        Robot& r = robots_[i];
        const Tile at = tile_of(r.x, r.y);
        const bool there = !r.dead && at.x >= 39 && at.x <= 41 && at.y >= 87 && at.y <= 88;
        human_there |= there && r.player == kHuman;
        if (r.player != 3) continue;
        const int alien = aliens++;
        if (r.dead) continue;
        ++alive;
        alien_there |= there;
        const auto leg =
            std::find_if(std::begin(kRoutes), std::end(kRoutes), [&](const Leg& l) { return l.state == r.patrol; });
        if (leg != std::end(kRoutes)) {
            if (r.next >= 0) continue;
            if (at == leg->to)
                ++r.patrol;
            else
                move(static_cast<int>(i), leg->to);
            continue;
        }
        switch (r.patrol) {
            case 1008:
                r.patrol = draw(2) == 0 ? 1020 : 1010;
                break;
            case 1012:
            case 1023:  // it besieges the base of the human until that is gone
                if (!bases_[kHuman].standing)
                    ++r.patrol;
                else if (r.next < 0)
                    r.siege = kHuman, r.order = -1;
                break;
            case 1014:
            case 1026:
                r.patrol = 1100;
                break;
            case 1108:
                r.patrol = 2000;
                break;
            case 2013:
                r.patrol = alien == 1 ? 2500 : 3000;
                break;
            case 2511:
                shield_ = false, ++r.patrol;
                break;
            case 2519:
                r.patrol += alien_open_[1];
                break;
            case 3011:
                r.patrol += alien_open_[0];
                break;
            default:
                break;
        }
    }
    if (alive == 0 || alien_held_[0] || alien_open_[0]) shield_ = false;
    if (!alien_open_[1]) return;
    if (human_there)
        decide(Outcome::kWon);
    else if (alien_there)
        decide(Outcome::kLost);
}

}  // namespace rr
