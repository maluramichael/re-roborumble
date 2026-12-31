// How each mission is won.
#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {

// The first mission, won by fighting: as many chain guns as the funds pay for, all of them after the nearest enemy.
bool win_first_mission(Player& player) {
    player.to_the_first_mission();
    if (!player.game.mission() || !player.game.mission()->world()) return false;
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    player.press(kSpaceKey);
    while (pilot.world().funds(0) >= pilot.world().rules().cost(0, 0)) player.press(kEnterKey);
    player.press(kSpaceKey);
    for (int i = 0; i < 20000 && !pilot.world().orders(0).empty(); ++i) player.frames(1);
    player.watch.claim(pilot.world().orders(0).empty(), "the army is built");

    int target = -1;
    for (int round = 0; round < 600 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        if (round % 2 == 0 || target < 0 || pilot.world().robots()[target].dead) {
            pilot.gather();
            target = pilot.next_enemy();
            if (target < 0) break;
            pilot.scroll_to(pilot.world().robots()[target]);
            if (const auto at = pilot.point_on(target)) player.click(at->first, at->second);
        }
        player.frames(rr::kFramesPerSecond);
    }
    return pilot.world().outcome() == rr::Outcome::kWon;
}

// The later missions: robots with the second head of the side on two legs whenever the funds reach. Each shoots at the
// nearest enemy close within reach, else it goes for the base of the computer; without that base it hunts what is left.
// With a guard it only takes on what comes that close to its own base.
void overrun(Player& player, float reach, float guard, int legs, int wave) {
    Autopilot pilot{player};
    const int me = pilot.world().human(), foe = 1 - me;
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    for (int round = 0; round < 6000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int first = pilot.world().first_part();
        const int cost = pilot.world().rules().cost(first + 1, first + legs);
        if (pilot.world().base(me).standing && pilot.world().funds(me) >= cost) {
            player.press(kSpaceKey);
            player.click(80, 160);  // the rocket launcher or the pulse gun
            if (legs == rr::kAmphibian) player.click(568, 150);
            while (pilot.world().funds(me) >= cost && pilot.world().base(me).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        // Who needs which order: by the enemy to attack, -1 for the base.
        std::map<int, std::vector<size_t>> wanted;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            const bool base = pilot.world().base(foe).standing;
            int enemy = -1;
            float best = base ? reach * reach : 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == me) continue;
                const float home_x = other.x - pilot.world().base(me).at.x * 200.0f,
                            home_y = other.y - pilot.world().base(me).at.y * 200.0f;
                if (guard > 0 && home_x * home_x + home_y * home_y > guard * guard) continue;
                const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            if (enemy >= 0 ? r.order != enemy : base && r.siege != foe) wanted[enemy].push_back(i);
        }
        // The base is attacked in waves: robots that have no order yet wait at home until there are enough.
        if (auto it = wanted.find(-1); it != wanted.end() && static_cast<int>(it->second.size()) < wave)
            wanted.erase(it);
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                if (pilot.world().base(foe).standing) pilot.click_base(foe);
                continue;
            }
            if (pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(20);
    }
}

// The base of mission 4 is walled in. Its south gate is open while a robot stands on the switch beside it: one goes
// there, the others walk out, and the last one follows before the doors have shut again. Returns who is still inside.
std::vector<size_t> leave_the_base(Autopilot& pilot) {
    constexpr rr::Tile kSwitch{7, 25}, kDoor{7, 26}, kRally{15, 30};
    std::vector<size_t> inside, others;
    int keeper = -1;
    for (const size_t i : pilot.own()) {
        const rr::Robot& r = pilot.world().robots()[i];
        const int x = static_cast<int>(r.x) / 200, y = static_cast<int>(r.y) / 200;
        if (x > 10 || y < 20 || y >= kDoor.y) continue;
        inside.push_back(i);
        if (x == kSwitch.x && y == kSwitch.y && r.next < 0)
            keeper = static_cast<int>(i);
        else
            others.push_back(i);
    }
    if (inside.empty()) return inside;
    if (keeper < 0) {
        pilot.select({inside.front()});
        pilot.click_cell(kSwitch);
        return inside;
    }
    for (const rr::Gate& gate : pilot.world().gates()) {
        if (gate.door.x != kDoor.x || gate.door.y != kDoor.y || gate.state != rr::Gate::kOpen) continue;
        pilot.select(others.empty() ? inside : others);
        pilot.click_cell(kRally);
    }
    return inside;
}

// Mission 4: the carrier of the prototype has to be the only one left of its convoy, and alive. Mine spreaders for the
// pulse guns of its escort until two are left, which stops it, then chain guns for the rest. Nothing goes after the
// carrier itself.
void ambush(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    for (int round = 0; round < 9000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        int guns = 0;
        for (const rr::Robot& r : pilot.world().robots()) guns += !r.dead && r.player == 1 && r.weapon == rr::kPulse;
        const int weapon = guns > 2 ? rr::kMines : rr::kChainGun;
        const int cost = pilot.world().rules().cost(weapon, 0);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            weapon == rr::kMines ? player.click(104, 334) : player.click(72, 64);
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        const std::vector<size_t> inside = leave_the_base(pilot);
        // Each robot outside after the nearest of the escort it has a use for.
        std::map<int, std::vector<size_t>> wanted;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            if (std::count(inside.begin(), inside.end(), i)) continue;
            int enemy = -1;
            float best = 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0 || other.weapon == rr::kMagneton) continue;
                if (r.weapon == rr::kMines && (other.mine > 0 || (weapon == rr::kMines && other.weapon != rr::kPulse)))
                    continue;
                const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            if (enemy >= 0 && r.order != enemy) wanted[enemy].push_back(i);
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty() || pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(20);
    }
}

// Mission 7: rocket launchers take the third base, which builds for the computer, and then what has come out through
// the gate. The computer's base lies behind that gate, which is open while a robot stands on the switch far south-west:
// one goes there, the others go through.
void storm(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr rr::Tile kSwitch{11, 40};
    const auto tile = [](const rr::Robot& r) {
        return rr::Tile{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
    };
    const auto walled_in = [&](const rr::Robot& r) { return tile(r).x >= 28 && tile(r).y >= 33; };
    const auto to_switch = [&](const rr::Robot& r) {
        return std::abs(tile(r).x - kSwitch.x) + std::abs(tile(r).y - kSwitch.y);
    };
    for (int round = 0; round < 20000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int cost = pilot.world().rules().cost(rr::kRockets, 0);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            player.click(80, 160);  // the rocket launcher
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        const int foe = pilot.world().base(2).standing ? 2 : 1;
        bool stray = false;  // an enemy is still on this side of the gate
        for (const rr::Robot& r : pilot.world().robots()) stray |= !r.dead && r.player != 0 && tile(r).y < 30;
        int keeper = -1;
        if (foe == 1 && !stray) {
            for (const size_t i : pilot.own()) {
                const rr::Robot& r = pilot.world().robots()[i];
                if (!walled_in(r) && (keeper < 0 || to_switch(r) < to_switch(pilot.world().robots()[keeper])))
                    keeper = static_cast<int>(i);
            }
            if (keeper >= 0) {
                const rr::Robot& k = pilot.world().robots()[keeper];
                if ((k.siege >= 0 || k.next < 0) && to_switch(k) > 0) {
                    pilot.select({static_cast<size_t>(keeper)});
                    pilot.click_cell(kSwitch);
                }
            }
        }
        const bool shut = keeper >= 0 && !pilot.world().gates()[0].open;
        std::map<int, std::vector<size_t>> wanted;  // by the enemy to attack, -1 for the base
        for (const size_t i : pilot.own()) {
            if (static_cast<int>(i) == keeper) continue;
            const rr::Robot& r = pilot.world().robots()[i];
            const bool base = pilot.world().base(foe).standing;
            int enemy = -1;
            float best = base && !(stray && foe == 1) ? 700.0f * 700.0f : 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0) continue;
                const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            if (enemy >= 0 ? r.order != enemy : base && !(shut && !walled_in(r)) && r.siege != foe)
                wanted[enemy].push_back(i);
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                if (pilot.world().base(foe).standing) pilot.click_base(foe);
                continue;
            }
            if (pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(10);
    }
}

namespace {

constexpr int kFirstOilers = 9, kMostOilers = 12;
constexpr float kLeash = 2400;  // of an oiler's enemy from the own base
// The orders that are no enemy to attack: the base of the computer, the march of the party, the rally point at home;
// below -1 a post of an oiler.
constexpr int kTheirBase = -1, kParty = -50, kRally = -60;

float square(float x, float y) {
    return x * x + y * y;
}

rr::Tile cell_of(const rr::Robot& r) {
    return rr::Tile{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
}

// The robot stands in or beside a fresh puddle of the human's oil.
bool oiled(Autopilot& pilot, const rr::Robot& r) {
    for (const rr::Puddle& p : pilot.world().puddles())
        if (p.player == 0 && p.left > 90 && std::abs(int(p.x) / 200 - int(r.x) / 200) <= 1 &&
            std::abs(int(p.y) / 200 - int(r.y) / 200) <= 1)
            return true;
    return false;
}

// What the pilot of mission 9 keeps from one round to the next.
struct Ring {
    rr::Tile home{}, shelter{};
    std::vector<rr::Tile> posts;
    int built = 0, champion = -1;
    bool boosted = false, resting = false;  // boosted: the booster is switched on on the build screen
    std::set<size_t> marching;
};

// Who needs which order: by the enemy to attack, else one of the orders above.
using Wanted = std::map<int, std::vector<size_t>>;

// The champion first, then oilers up to twelve while the base of the computer stands, of them after the first nine
// every fourth a rocket launcher; else rocket launchers.
int next_for_the_ring(Autopilot& pilot, const Ring& ring) {
    if (ring.built == 0) return rr::kHoming;
    int oilers = 0;
    for (const size_t i : pilot.own()) oilers += pilot.world().robots()[i].weapon == rr::kOiler;
    for (const rr::Order& order : pilot.world().orders(0)) oilers += order.weapon == rr::kOiler;
    const bool oiler = oilers < kMostOilers && pilot.world().base(1).standing &&
                       (ring.built < kFirstOilers || (ring.built - kFirstOilers) % 4 != 3);
    return oiler ? rr::kOiler : rr::kRockets;
}

void build_for_the_ring(Player& player, Autopilot& pilot, Ring& ring) {
    constexpr rr::Tile kBooster{203, 427};  // the power booster on the build screen
    const auto affordable = [&] {
        return pilot.world().base(0).standing && pilot.world().orders(0).size() < 3 &&
               pilot.world().funds(0) >= pilot.world().rules().cost(next_for_the_ring(pilot, ring),
                                                                    next_for_the_ring(pilot, ring) == rr::kOiler
                                                                        ? rr::kTwoLegsFirepower
                                                                        : rr::kFourLegs);
    };
    if (!affordable()) return;
    player.press(kSpaceKey);
    while (affordable()) {
        const int weapon = next_for_the_ring(pilot, ring);
        // only the champion is boosted
        if (ring.boosted != (ring.built == 0)) {
            player.click(kBooster.x, kBooster.y);
            ring.boosted = !ring.boosted;
        }
        if (weapon == rr::kOiler)
            player.click(153, 63);
        else if (weapon == rr::kHoming)
            player.click(94, 245);
        else
            player.click(80, 160);
        if (weapon == rr::kOiler)
            player.click(502, 62);
        else
            player.click(491, 150);
        player.press(kEnterKey);
        ++ring.built;
    }
    player.press(kSpaceKey);
}

// The nearest enemy no oiler is after yet that `accept` takes, -1 for none.
template <class Accept>
int pick(Autopilot& pilot, const std::set<int>& taken, const rr::Robot& me, const Accept& accept) {
    int enemy = -1;
    float best = 1e12f;
    for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
        const rr::Robot& other = pilot.world().robots()[e];
        if (other.dead || other.player == 0 || taken.count(static_cast<int>(e)) || !accept(other)) continue;
        const float apart = square(other.x - me.x, other.y - me.y);
        if (apart < best) best = apart, enemy = static_cast<int>(e);
    }
    return enemy;
}

// The middle of the marching party of rocket launchers, and how many it has.
struct Party {
    float x = 0, y = 0;
    int n = 0;
};

// What one round of mission 9 works out: which order each robot needs and which enemies the oilers are after.
struct Orders {
    int round = 0;
    bool stands = false;  // the base of the computer
    Party party;
    std::set<int> taken;  // one oiler to an enemy
    Wanted wanted;
};

constexpr rr::Tile kRingBonuses[] = {{22, 10}, {6, 23}, {21, 1}};  // defense, speed, weapon

// The first of the bonuses still lying there, 3 for none.
int next_bonus(Autopilot& pilot) {
    int step = 0;
    while (step < 3 && !(pilot.world().grid().at(kRingBonuses[step]) & rr::kBonusMask)) ++step;
    return step;
}

// The champion fetches the three bonuses, waits north of the own base while badly hurt, besieges the base of the
// computer and then hunts what is left. It leaves `mine`.
void lead_the_champion(Autopilot& pilot, Ring& ring, std::vector<size_t>& mine, Orders& orders) {
    if (ring.champion < 0 && !mine.empty()) ring.champion = static_cast<int>(mine.front());
    if (ring.champion < 0) return;
    const size_t champion = static_cast<size_t>(ring.champion);
    mine.erase(std::remove(mine.begin(), mine.end(), champion), mine.end());
    const rr::Robot& c = pilot.world().robots()[champion];
    const auto walk_to = [&](rr::Tile to) {
        pilot.select({champion});
        if (!pilot.mission().selected().empty()) pilot.click_cell(to);
    };
    if (c.dead) return;
    const int step = next_bonus(pilot);
    if (c.hp < 350) ring.resting = true;
    if (c.hp >= 480) ring.resting = false;
    if (ring.resting) {
        const int away = std::abs(int(c.x) / 200 - ring.shelter.x) + std::abs(int(c.y) / 200 - ring.shelter.y);
        if ((c.next < 0 || c.siege >= 0 || c.order >= 0) && away > 1) walk_to(ring.shelter);
    } else if (step < 3) {
        if (c.next < 0 || orders.round % 20 == 0) walk_to(kRingBonuses[step]);
    } else if (orders.stands) {
        if (c.siege != 1) orders.wanted[kTheirBase].push_back(champion);
    } else {
        const int enemy = pick(pilot, {}, c, [](const rr::Robot&) { return true; });
        if (enemy >= 0 && c.order != enemy) orders.wanted[enemy].push_back(champion);
    }
}

// Each oiler takes an enemy of its own that is not in oil yet, while the base of the computer stands only one near the
// own base; without one it holds its post.
void post_the_oilers(Autopilot& pilot, const Ring& ring, const std::vector<size_t>& oil, Orders& orders) {
    const rr::Tile home = ring.home;
    const bool stands = orders.stands;
    std::set<int>& taken = orders.taken;
    Wanted& wanted = orders.wanted;
    const auto from_home = [&](const rr::Robot& r) {
        return square(r.x - (home.x * 200.0f + 100), r.y - (home.y * 200.0f + 100));
    };
    for (size_t k = 0; k < oil.size(); ++k) {
        const rr::Robot& r = pilot.world().robots()[oil[k]];
        const int enemy = pick(pilot, taken, r, [&](const rr::Robot& other) {
            return !oiled(pilot, other) && (!stands || from_home(other) < kLeash * kLeash);
        });
        if (enemy >= 0) {
            taken.insert(enemy);
            if (r.order != enemy) wanted[enemy].push_back(oil[k]);
            continue;
        }
        const int post = static_cast<int>(k % ring.posts.size());
        if (r.next < 0 &&
            std::abs(int(r.x) / 200 - ring.posts[post].x) + std::abs(int(r.y) / 200 - ring.posts[post].y) > 1)
            wanted[-2 - post].push_back(oil[k]);
    }
}

// The escorts take an enemy near the party that is not in oil yet, else keep up with it.
void escort_the_party(Autopilot& pilot, const std::vector<size_t>& escorts, Orders& orders) {
    const float cx = orders.party.x, cy = orders.party.y;
    const int n = orders.party.n;
    std::set<int>& taken = orders.taken;
    Wanted& wanted = orders.wanted;
    for (const size_t i : escorts) {
        const rr::Robot& r = pilot.world().robots()[i];
        const int enemy = pick(pilot, taken, r, [&](const rr::Robot& other) {
            return !oiled(pilot, other) && square(other.x - cx / n, other.y - cy / n) < 1600.0f * 1600;
        });
        if (enemy >= 0) {
            taken.insert(enemy);
            if (r.order != enemy) wanted[enemy].push_back(i);
        } else if (r.next < 0 && square(r.x - cx / n, r.y - cy / n) > 600.0f * 600) {
            wanted[kParty].push_back(i);
        }
    }
}

// The party besieges the base of the computer, the others wait south of the own one; with that base gone, what is left
// of the computer is hunted down.
void lead_the_shooters(Autopilot& pilot, const Ring& ring, const std::vector<size_t>& shooters, Orders& orders) {
    const rr::Tile home = ring.home;
    Wanted& wanted = orders.wanted;
    for (const size_t i : shooters) {
        const rr::Robot& r = pilot.world().robots()[i];
        if (!orders.stands) {
            const int enemy = pick(pilot, orders.taken, r, [](const rr::Robot&) { return true; });
            if (enemy >= 0 && r.order != enemy) wanted[enemy].push_back(i);
        } else if (ring.marching.count(i)) {
            if (r.siege != 1) wanted[kTheirBase].push_back(i);
        } else if (r.next < 0 && std::abs(int(r.y) / 200 - (home.y + 2)) + std::abs(int(r.x) / 200 - home.x) > 2) {
            wanted[kRally].push_back(i);
        }
    }
}

void give_the_orders(Player& player, Autopilot& pilot, const Ring& ring, const Orders& orders) {
    const rr::Tile home = ring.home;
    const float cx = orders.party.x, cy = orders.party.y;
    const int n = orders.party.n;
    for (const auto& [order, robots] : orders.wanted) {
        pilot.select(robots);
        if (pilot.mission().selected().empty()) continue;
        if (order < 0) {
            const rr::Tile to = order == kTheirBase ? pilot.world().base(1).at
                                : order == kParty
                                    ? rr::Tile{static_cast<int>(cx / n) / 200, static_cast<int>(cy / n) / 200}
                                : order == kRally ? rr::Tile{home.x, home.y + 2}
                                                  : ring.posts[-2 - order];
            const auto [x, y] = pilot.on_map(to.x * 200.0f + 100, to.y * 200.0f + 100);
            player.click(x, y);
        } else if (!pilot.world().robots()[order].dead) {
            pilot.scroll_to(pilot.world().robots()[order]);
            if (const auto at = pilot.point_on(order)) player.click(at->first, at->second);
        }
    }
}

}  // namespace

// Mission 9: the computer's robots take a fifth of every hit, run four times as fast as they look and do shoot at the
// base of the human. The alien bonuses lie in the open, so the first robot built, homing missiles on a spider with the
// power booster, fetches three of them: defense, speed and weapon. It then besieges the base of the computer, and once
// badly hurt waits north of its own base until the wave of a blown stage heals it. Oilers hold posts around the own
// base meanwhile (a robot in oil holds its fire), twelve at most: oil kills nothing, so whatever else is built is a
// rocket launcher. That wins 49 of 64 start times.
void hold_the_ring(Player& player) {
    Autopilot pilot{player, true};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    Ring ring;
    ring.home = pilot.world().base(0).at;
    ring.shelter = {ring.home.x, ring.home.y - 4};
    for (const rr::Tile d : {rr::Tile{-12, -1}, {12, -1}, {-9, -9}, {7, -7}, {0, -7}, {-12, 7}, {12, 7}, {-16, 0}})
        ring.posts.push_back({std::clamp(ring.home.x + d.x, 2, 47), std::clamp(ring.home.y + d.y, 2, 47)});
    for (int round = 0; round < 30000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        build_for_the_ring(player, pilot, ring);
        std::vector<size_t> mine = pilot.own();
        Orders orders{round, pilot.world().base(1).standing};
        lead_the_champion(pilot, ring, mine, orders);
        std::vector<size_t> oil, shooters;
        for (const size_t i : mine) (pilot.world().robots()[i].weapon == rr::kOiler ? oil : shooters).push_back(i);
        // The rocket launchers march in parties of three or more.
        std::vector<size_t> waiting;
        for (const size_t i : shooters)
            if (!ring.marching.count(i)) waiting.push_back(i);
        if (waiting.size() >= 3) ring.marching.insert(waiting.begin(), waiting.end());
        Party& party = orders.party;
        for (const size_t i : shooters)
            if (ring.marching.count(i))
                party.x += pilot.world().robots()[i].x, party.y += pilot.world().robots()[i].y, ++party.n;
        // Four oilers walk with them, while nine are left at home.
        std::vector<size_t> escorts;
        while (party.n > 0 && escorts.size() < 4 && oil.size() > kFirstOilers) {
            escorts.push_back(oil.back());
            oil.pop_back();
        }
        post_the_oilers(pilot, ring, oil, orders);
        escort_the_party(pilot, escorts, orders);
        lead_the_shooters(pilot, ring, shooters, orders);
        give_the_orders(player, pilot, ring, orders);
        player.frames(8);
    }
}

namespace {

constexpr int kBlockers = 6;

// Chain guns for the blockers first, then rocket launchers, as long as the money lasts.
void build_for_the_cubes(Player& player, Autopilot& pilot, int& built) {
    for (;;) {
        const int weapon = built < kBlockers ? rr::kChainGun : rr::kRockets;
        if (!pilot.world().base(0).standing || pilot.world().funds(0) < pilot.world().rules().cost(weapon, 0)) break;
        player.press(kSpaceKey);
        if (weapon == rr::kChainGun)
            player.click(70, 70);
        else
            player.click(80, 160);
        player.press(kEnterKey);
        player.press(kSpaceKey);
        ++built;
    }
}

// The cells between two robots, along the axes.
int steps(const rr::Robot& a, const rr::Robot& b) {
    return std::abs(cell_of(a).x - cell_of(b).x) + std::abs(cell_of(a).y - cell_of(b).y);
}

// What the pilot of mission 11 keeps from one round to the next.
struct Siege {
    int turn = 0, energy = 0, since = 0, back_until = 0;
};

// The base to take, 0 with all of them gone. Without damage to them for long something is in the way: home for a
// while, then the next.
int choose_foe(Autopilot& pilot, Siege& siege, int now) {
    constexpr int kStuck = 5000, kRest = 1500;
    constexpr int kOrder[3] = {3, 2, 1};  // of the bases of the computers
    int foe = 0, left = 0;
    for (int k = 0; k < 3; ++k) {
        const int b = kOrder[(siege.turn + k) % 3];
        const rr::MainBase& base = pilot.world().base(b);
        if (!base.standing) continue;
        if (foe == 0) foe = b;
        left += base.stages * 10000 + base.energy;
    }
    if (left != siege.energy) siege.energy = left, siege.since = now;
    if (now - siege.since > kStuck) siege.since = siege.back_until = now + kRest, ++siege.turn;
    return foe;
}

// The one of the army nearest to the switch outside the gate of the foe's base walks onto it.
int send_keeper(Autopilot& pilot, const std::vector<size_t>& army, int foe) {
    constexpr rr::Tile kSwitch[4] = {{0, 0}, {23, 5}, {17, 15}, {20, 15}};
    const auto far = [&](const rr::Robot& r) {
        return std::abs(cell_of(r).x - kSwitch[foe].x) + std::abs(cell_of(r).y - kSwitch[foe].y);
    };
    int keeper = -1;
    for (const size_t i : army)
        if (keeper < 0 || far(pilot.world().robots()[i]) < far(pilot.world().robots()[keeper]))
            keeper = static_cast<int>(i);
    const rr::Robot& k = pilot.world().robots()[keeper];
    if ((k.siege >= 0 || k.next < 0) && far(k) > 0) {
        pilot.select({static_cast<size_t>(keeper)});
        pilot.click_cell(kSwitch[foe]);
    }
    return keeper;
}

// With the computers out, one cube after the other: what stands beside it steps back, so that it unfolds, and the
// others keep standing beside theirs.
void unfold(Autopilot& pilot, size_t i, int cube, Wanted& wanted) {
    const rr::Robot& r = pilot.world().robots()[i];
    const rr::Robot& target = pilot.world().robots()[cube];
    bool holds = false;  // beside another cube that stays folded
    for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
        const rr::Robot& other = pilot.world().robots()[e];
        holds |=
            static_cast<int>(e) != cube && !other.dead && other.player != 0 && other.shut() && steps(r, other) <= 1;
    }
    if (holds) return;
    if (!target.shut()) {
        if (r.order != cube) wanted[cube].push_back(i);
    } else if (steps(r, target) <= 2 && r.next < 0) {
        pilot.select({i});
        pilot.click_cell({cell_of(target).x - 4 + static_cast<int>(i % 9), cell_of(target).y - 4});
    }
}

// The nearest robot of a computer within 700 that is no folded cube, -1 for none.
int unfolded_near(Autopilot& pilot, const rr::Robot& r) {
    int enemy = -1;
    float best = 700.0f * 700.0f;
    for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
        const rr::Robot& other = pilot.world().robots()[e];
        if (other.dead || other.player == 0 || other.shut()) continue;
        const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
        if (apart < best) best = apart, enemy = static_cast<int>(e);
    }
    return enemy;
}

// Each group attacks its enemy, the one under -1 the base of the foe.
void attack(Player& player, Autopilot& pilot, const Wanted& wanted, int foe) {
    for (const auto& [enemy, robots] : wanted) {
        pilot.select(robots);
        if (pilot.mission().selected().empty()) continue;
        if (enemy < 0) {
            pilot.click_base(foe);
            continue;
        }
        if (pilot.world().robots()[enemy].dead) continue;
        pilot.scroll_to(pilot.world().robots()[enemy]);
        if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
    }
}

}  // namespace

// Mission 11: a cube unfolds only with the four cells around it free. Six chain guns stand beside the places where the
// computers send their cubes, which so stay folded and hold their fire; with their funds gone rocket launchers take
// their bases through the gates, each open while one stands on the switch outside. Then the cubes are let unfold one
// after the other.
void shut_the_cubes(Player& player) {
    Autopilot pilot{player, true};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kAway = 11000;
    constexpr rr::Tile kPosts[kBlockers] = {{18, 32}, {22, 32}, {23, 32}, {18, 34}, {22, 34}, {17, 32}};
    const rr::Tile home = pilot.world().base(0).at;
    int built = 0;
    Siege siege;
    std::vector<size_t> block;
    for (int round = 0; round < 8000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        build_for_the_cubes(player, pilot, built);
        const std::vector<size_t> mine = pilot.own();
        const auto gone = [&](size_t i) { return pilot.world().robots()[i].dead; };
        block.erase(std::remove_if(block.begin(), block.end(), gone), block.end());
        for (const size_t i : mine)
            if (block.size() < kBlockers && std::find(block.begin(), block.end(), i) == block.end()) block.push_back(i);

        const int now = pilot.world().ticks();
        const int foe = choose_foe(pilot, siege, now);
        int cube = -1;
        for (size_t e = 0; foe == 0 && cube < 0 && e < pilot.world().robots().size(); ++e)
            if (!pilot.world().robots()[e].dead && pilot.world().robots()[e].player != 0) cube = static_cast<int>(e);
        std::vector<size_t> army;
        for (const size_t i : mine)
            if (cube >= 0 || (now > kAway && std::find(block.begin(), block.end(), i) == block.end()))
                army.push_back(i);
        for (size_t k = 0; foe > 0 && k < block.size(); ++k) {
            const rr::Robot& r = pilot.world().robots()[block[k]];
            if (r.next < 0 && cell_of(r) != kPosts[k]) {
                pilot.select({block[k]});
                pilot.click_cell(kPosts[k]);
            }
        }
        const int keeper = foe > 0 && army.size() > 1 ? send_keeper(pilot, army, foe) : -1;

        Wanted wanted;  // by the enemy to attack, -1 for the base
        for (const size_t i : army) {
            if (static_cast<int>(i) == keeper) continue;
            const rr::Robot& r = pilot.world().robots()[i];
            if (cube >= 0) {
                unfold(pilot, i, cube, wanted);
            } else if (now < siege.back_until) {
                if (r.next < 0 || r.siege >= 0) {
                    pilot.select({i});
                    pilot.click_cell({home.x - 4 + static_cast<int>(i % 9), home.y - 4});
                }
            } else if (const int enemy = unfolded_near(pilot, r); enemy >= 0) {
                if (r.order != enemy) wanted[enemy].push_back(i);
            } else if (foe > 0 && r.siege != foe) {
                wanted[-1].push_back(i);
            }
        }
        attack(player, pilot, wanted, foe);
        player.frames(15);
    }
}

namespace {

constexpr float kKeptFrom = 10.6f, kOnLine = 0.6f;  // cells
constexpr float kLongest = 36;                      // from the post to the jet

// The cheapest ways from a cell, a step within reach of a jet counting a hundredfold: the cost and the step before.
struct Ways {
    std::vector<int> cost, before;
};

// The map of mission 12 as the force field heads see it, with the cells of the jets of this round.
struct JetField {
    const rr::Grid& grid;
    int width;
    uint32_t ground;
    std::vector<rr::Tile> jets;

    bool open(rr::Tile c) const { return grid.inside(c) && (grid.at(c) & (ground | rr::kStatic)) == 0; }
    int index(rr::Tile c) const { return c.y * width + c.x; }

    Ways ways(rr::Tile from) const {
        Ways found{std::vector<int>(width * grid.height, 1 << 30), std::vector<int>(width * grid.height, -1)};
        std::set<std::pair<int, int>> todo{{0, index(from)}};
        found.cost[index(from)] = 0;
        while (!todo.empty()) {
            const auto [cost, at] = *todo.begin();
            todo.erase(todo.begin());
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const rr::Tile to{at % width + dx, at / width + dy};
                    if ((dx == 0 && dy == 0) || !open(to) || !open({to.x - dx, to.y}) || !open({to.x, to.y - dy}))
                        continue;
                    const bool near = std::any_of(jets.begin(), jets.end(), [&](rr::Tile j) {
                        return std::hypot(float(to.x - j.x), float(to.y - j.y)) < kKeptFrom;
                    });
                    const int i = index(to), next = cost + (dx != 0 && dy != 0 ? 14 : 10) * (near ? 100 : 1);
                    if (next >= found.cost[i]) continue;
                    todo.erase({found.cost[i], i});
                    found.cost[i] = next, found.before[i] = at;
                    todo.insert({next, i});
                }
        }
        return found;
    }

    // The beam burns only along a free line.
    bool clear(rr::Tile from, rr::Tile to) const {
        const int parts = 4 * std::max(std::abs(to.x - from.x), std::abs(to.y - from.y));
        for (int k = 0; k <= parts; ++k)
            if (!open({static_cast<int>(from.x + 0.5f + float(to.x - from.x) * k / parts),
                       static_cast<int>(from.y + 0.5f + float(to.y - from.y) * k / parts)}))
                return false;
        return true;
    }
};

// The two posts of the force field heads and the jet between them.
struct Line {
    rr::Tile post[2]{};
    int target = -1, hp = 0, patience = 0;
    std::set<std::pair<int, int>> tried;  // posts whose beam did nothing
};

// The jet is gone, has left the line, or the beam has done it no harm for a while.
bool stale(Autopilot& pilot, const JetField& field, Line& line, const std::vector<size_t>& fields) {
    if (line.target < 0 || pilot.world().robots()[line.target].dead) return true;
    const rr::Robot& jet = pilot.world().robots()[line.target];
    const rr::Tile at = cell_of(jet);
    const rr::Tile* post = line.post;
    const float dx = float(post[1].x - post[0].x), dy = float(post[1].y - post[0].y);
    bool off = std::fabs((at.x - post[0].x) * dy - (at.y - post[0].y) * dx) / std::hypot(dx, dy) > kOnLine;
    const rr::Robot &first = pilot.world().robots()[fields[0]], &second = pilot.world().robots()[fields[1]];
    if (cell_of(first) == post[0] && cell_of(second) == post[1] && first.next < 0 && second.next < 0) {
        if (jet.hp < line.hp)
            line.hp = jet.hp, line.patience = 0;
        else if (++line.patience > 12)
            off = true, line.tried.insert({field.index(post[0]), field.index(post[1])});
    }
    return off;
}

// The search for a line: the ways of both force field heads, the jet looked at, and the cheapest line so far.
struct LineSearch {
    const JetField& field;
    std::array<Ways, 2> from;
    Line& line;
    float best = 1e18f;
    int jet = -1, hp = 0;

    // The lines through the jet at `at` along `way`, from as near to it as allowed to as far as a beam reaches.
    void along(rr::Tile at, rr::Tile way) {
        const float unit = std::hypot(float(way.x), float(way.y));
        const int near = static_cast<int>(std::ceil(kKeptFrom / unit));
        const int far = static_cast<int>(kLongest / unit);
        for (int back = near; back <= far; ++back) {
            const rr::Tile behind{at.x - way.x * back, at.y - way.y * back};
            if (!field.open(behind)) continue;
            for (int ahead = near; ahead <= far; ++ahead) {
                const rr::Tile beyond{at.x + way.x * ahead, at.y + way.y * ahead};
                if (field.open(beyond) && field.clear(behind, beyond)) offer(behind, beyond, (back + ahead) * unit);
            }
        }
    }

    // The line between both cells, each head to either end, unless that was tried.
    void offer(rr::Tile behind, rr::Tile beyond, float length) {
        for (const bool turned : {false, true}) {
            const rr::Tile one = turned ? beyond : behind, two = turned ? behind : beyond;
            if (line.tried.count({field.index(one), field.index(two)})) continue;
            const float cost = float(from[0].cost[field.index(one)]) + float(from[1].cost[field.index(two)]) + length;
            if (cost < best) best = cost, line.target = jet, line.hp = hp, line.post[0] = one, line.post[1] = two;
        }
    }
};

// The cheapest pair of posts not tried yet whose free line crosses a jet, around the reach of all of them.
void choose_line(Autopilot& pilot, const JetField& field, Line& line, const std::vector<size_t>& fields) {
    constexpr rr::Tile kWays[8] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}, {2, 1}, {1, 2}, {2, -1}, {1, -2}};
    LineSearch search{field,
                      {field.ways(cell_of(pilot.world().robots()[fields[0]])),
                       field.ways(cell_of(pilot.world().robots()[fields[1]]))},
                      line};
    line.target = -1, line.patience = 0;
    for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
        const rr::Robot& jet = pilot.world().robots()[e];
        if (jet.dead || jet.player == 0) continue;
        search.jet = static_cast<int>(e), search.hp = jet.hp;
        for (const rr::Tile way : kWays) search.along(cell_of(jet), way);
    }
    if (line.target < 0) line.tried.clear();
}

// The robots of the human in one round of mission 12.
struct Squad {
    int round = 0;
    std::vector<size_t> fields, rockets;  // the force field heads and the rocket launchers
};

// Each force field head three cells on along its way to its post.
void walk_to_the_posts(Autopilot& pilot, const JetField& field, const Line& line, const Squad& squad) {
    const std::vector<size_t>& fields = squad.fields;
    for (int k = 0; line.target >= 0 && k < 2; ++k) {
        const rr::Robot& r = pilot.world().robots()[fields[k]];
        const rr::Tile at = cell_of(r);
        if (at == line.post[k] || (r.next >= 0 && squad.round % 4 != 0)) continue;
        const Ways way = field.ways(at);
        std::vector<int> path;
        for (int c = field.index(line.post[k]); c >= 0; c = way.before[c]) path.push_back(c);
        if (path.back() != field.index(at)) continue;
        const int next = path[path.size() > 4 ? path.size() - 4 : 0];
        pilot.select({fields[k]});
        pilot.click_cell({next % field.width, next / field.width});
    }
}

// Without a line one rocket launcher drives a jet on, with one they are back where they started.
void drive_the_jets(Player& player, Autopilot& pilot, const Line& line, const std::vector<size_t>& rockets) {
    constexpr rr::Tile kHome{20, 24};
    if (line.target >= 0) {
        for (const size_t i : rockets)
            if (const rr::Robot& r = pilot.world().robots()[i]; cell_of(r).y < kHome.y - 4 && r.next < 0) {
                pilot.select({i});
                pilot.click_cell(kHome);
            }
        return;
    }
    for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
        if (pilot.world().robots()[e].dead || pilot.world().robots()[e].player == 0) continue;
        pilot.select({rockets[0]});
        if (pilot.mission().selected().empty()) break;
        pilot.scroll_to(pilot.world().robots()[e]);
        if (const auto at = pilot.point_on(static_cast<int>(e))) player.click(at->first, at->second);
        break;
    }
}

}  // namespace

// Mission 12: a jet car of the computer keeps still while no robot of the human is within ten cells of it. The two
// force field heads go to places far apart whose beam crosses one, around the reach of all of them. Where there is no
// such line, a rocket launcher goes for one and so drives it on.
void corner_the_jets(Player& player) {
    Autopilot pilot{player, true};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    const rr::Grid& grid = pilot.world().grid();
    JetField field{grid, grid.width, rr::legs_mask(0) & ~(rr::kTaken | rr::kRobot), {}};
    Line line;
    int still = 0;
    for (int round = 0; round < 2000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        Squad squad{round};
        for (const size_t i : pilot.own())
            (pilot.world().robots()[i].weapon == rr::kForceField ? squad.fields : squad.rockets).push_back(i);
        if (squad.fields.size() < 2) break;
        field.jets.clear();
        bool moving = false;
        for (const rr::Robot& j : pilot.world().robots())
            if (!j.dead && j.player != 0) field.jets.push_back(cell_of(j)), moving |= j.next >= 0;
        still = moving ? 0 : still + 1;
        if (stale(pilot, field, line, squad.fields) && still > 3 && round % 8 == 0)
            choose_line(pilot, field, line, squad.fields);
        walk_to_the_posts(pilot, field, line, squad);
        if (round % 8 == 0 && still > 3 && !squad.rockets.empty()) drive_the_jets(player, pilot, line, squad.rockets);
        player.frames(10);
    }
}

// Mission 13: rail cars circle the base of the computer and run over what is on the track, and the rails are a tall
// wall no kangaroo gets past. Heat guided launchers on two legs wait south of the track and cross it three at a time
// right after a car has passed. There is no money beyond what lost robots pay back, so those waiting at home shoot at
// whatever comes near the own base.
// With the base of the computer gone, everybody goes after what is left, the erasers on the switches among them.
void slip_past_the_cars(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kWave = 3;
    constexpr rr::Tile kWait[] = {{26, 30}, {25, 30}, {27, 30}, {24, 30}, {28, 30}, {26, 31},
                                  {25, 31}, {27, 31}, {24, 31}, {28, 31}, {23, 30}, {29, 30}};
    std::set<size_t> sent;
    size_t next_cell = 0;
    const auto nearest_car = [&] {  // to where the track is crossed
        float best = 1e9f;
        for (const rr::Car& c : pilot.world().cars()) best = std::min(best, std::hypot(c.x - 5300.0f, c.y - 5700.0f));
        return best;
    };
    for (int round = 0; round < 16000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int cost = pilot.world().rules().cost(rr::kHoming, rr::kTwoLegsFirepower);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            player.click(97, 246);  // the heat guided launcher
            player.click(502, 62);  // two legs
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        std::vector<size_t> waiting, idle;
        int walking = 0, intruder = -1;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            const float x = r.x / 200, y = r.y / 200;
            if (sent.count(i)) {
                if (r.siege != 1) idle.push_back(i);
            } else if (x > 22 && x < 31 && y > 29.4f && y < 33) {
                waiting.push_back(i);
            } else {
                ++walking;
                if (r.next >= 0) continue;
                pilot.select({i});
                if (!pilot.mission().selected().empty()) pilot.click_cell(kWait[next_cell++ % std::size(kWait)]);
            }
        }
        for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
            const rr::Robot& r = pilot.world().robots()[e];
            const rr::Tile home = pilot.world().base(0).at;
            if (!r.dead && r.player != 0 && std::hypot(r.x - home.x * 200.0f, r.y - home.y * 200.0f) < 2000)
                intruder = static_cast<int>(e);
        }
        const bool last = pilot.world().funds(0) < cost && pilot.world().orders(0).empty() && walking == 0;
        if (intruder >= 0 && !waiting.empty()) {
            pilot.select(waiting);
            pilot.scroll_to(pilot.world().robots()[intruder]);
            if (const auto at = pilot.point_on(intruder); at && !pilot.mission().selected().empty())
                player.click(at->first, at->second);
        } else if (!waiting.empty() && (waiting.size() >= kWave || last)) {
            pilot.select(waiting);
            const rr::Tile base = pilot.world().base(1).at;
            pilot.scroll_to(base.x * 200.0f + 100, base.y * 200.0f + 100);
            float before = nearest_car();
            for (int i = 0; i < 200; ++i) {
                player.frames(1);
                const float now = nearest_car();
                if (now > before && now > 250 && now < 700) break;
                before = now;
            }
            if (!pilot.mission().selected().empty()) {
                pilot.click_base(1);
                sent.insert(waiting.begin(), waiting.end());
            }
        }
        if (!idle.empty() && round % 3 == 0 && pilot.world().base(1).standing) {
            pilot.select(idle);
            if (!pilot.mission().selected().empty()) pilot.click_base(1);
        }
        // Without its base what is left has to fall too: everybody goes after the closest one.
        if (const int enemy = pilot.world().base(1).standing ? -1 : pilot.next_enemy(); enemy >= 0) {
            std::vector<size_t> others;
            for (const size_t i : pilot.own())
                if (pilot.world().robots()[i].order != enemy) others.push_back(i);
            if (!others.empty()) {
                pilot.select(others);
                pilot.scroll_to(pilot.world().robots()[enemy]);
                if (const auto at = pilot.point_on(enemy); at && !pilot.mission().selected().empty())
                    player.click(at->first, at->second);
            }
        }
        player.frames(20);
    }
}

// Mission 14: a moat lies around the middle of the map and the base of the computer beyond it. Nukes on kangaroo legs,
// the fastest there are, walk to it one by one. Two force fields stay at home for whoever comes near; lost robots pay
// their price back, so the funds last. With the base gone, everything left goes after what is left.
void bomb_the_far_base(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    std::set<size_t> sent;
    for (int round = 0; round < 8000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const bool far_base = pilot.world().base(1).standing;
        std::vector<size_t> home, fresh, idle;
        int guards = 0;
        for (const auto& order : pilot.world().orders(0)) guards += order.weapon == rr::kForceField;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            if (r.weapon != rr::kNukeHead || !far_base) home.push_back(i);
            if (r.weapon != rr::kNukeHead)
                ++guards;
            else if (!sent.count(i))
                fresh.push_back(i);
            else if (r.siege != 1 && r.fuse <= 0)
                idle.push_back(i);
        }
        const int weapon = guards < 2 ? rr::kForceField : rr::kNukeHead, legs = guards < 2 ? 0 : rr::kKangaroo;
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= pilot.world().rules().cost(weapon, legs)) {
            player.press(kSpaceKey);
            if (weapon == rr::kNukeHead) {
                player.click(184, 329);  // the nuke
                player.click(480, 247);  // the kangaroo legs
            } else {
                player.click(171, 246);  // the force field
                player.click(502, 62);   // two legs
            }
            player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        int intruder = -1;
        for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
            const rr::Robot& r = pilot.world().robots()[e];
            const rr::Tile at = pilot.world().base(0).at;
            if (!r.dead && r.player != 0 && (!far_base || std::hypot(r.x - at.x * 200.0f, r.y - at.y * 200.0f) < 800))
                intruder = static_cast<int>(e);
        }
        if (intruder >= 0 && round % 2 == 0) {
            std::vector<size_t> who;
            for (const size_t i : home)
                if (pilot.world().robots()[i].order != intruder) who.push_back(i);
            if (!who.empty()) {
                pilot.select(who);
                pilot.scroll_to(pilot.world().robots()[intruder]);
                if (const auto at = pilot.point_on(intruder); at && !pilot.mission().selected().empty())
                    player.click(at->first, at->second);
            }
        }
        if (far_base && !fresh.empty()) {
            pilot.select(fresh);
            if (!pilot.mission().selected().empty()) {
                pilot.click_base(1);
                sent.insert(fresh.begin(), fresh.end());
            }
        }
        if (far_base && !idle.empty() && round % 5 == 0) {
            pilot.select(idle);
            if (!pilot.mission().selected().empty()) pilot.click_base(1);
        }
        player.frames(20);
    }
}

// Mission 15, with the three inventions of the professor bought before. Snails with heat guided rockets, one after the
// other, go north over the cell (18,5) and then at the base of the computer; an infector within reach comes first. The
// newest stays back, out of the waves of that base, and with the self repair lives to finish what is left.
void strike_first(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    const rr::Tile way{18, 5};
    const auto gap = [](const rr::Robot& r, float x, float y) { return std::hypot(r.x - x, r.y - y); };
    std::set<size_t> passed;  // who has been over the way
    for (int round = 0; round < 12000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const bool own_base = pilot.world().base(0).standing, far_base = pilot.world().base(1).standing;
        if (own_base && pilot.world().orders(0).empty() &&
            pilot.world().funds(0) >= pilot.world().cost(rr::kHoming, rr::kSnailLegs, -1)) {
            player.press(kSpaceKey);
            player.click(94, 245);   // the heat guided rocket
            player.click(547, 331);  // the snail
            player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        const std::vector<size_t> mine = pilot.own();
        const size_t reserve = far_base && mine.size() > 1 ? mine.back() : pilot.world().robots().size();
        const rr::Tile home = pilot.world().base(0).at;
        // The enemy nearest a point, an infector from four times as far; who counts says `skip`.
        const auto nearest = [&](float x, float y, const auto& skip) {
            int enemy = -1;
            float best = 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0 || skip(other)) continue;
                const float apart = gap(other, x, y) / (other.weapon == rr::kInfector ? 4 : 1);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            return enemy;
        };
        // Who needs which order: by the enemy to attack, -1 for the base of the computer.
        std::map<int, std::vector<size_t>> wanted;
        for (const size_t i : mine) {
            const rr::Robot& r = pilot.world().robots()[i];
            const bool attacker = i != reserve;
            // With the own base gone the reserve holds still until something comes near.
            if (!attacker && !own_base &&
                nearest(r.x, r.y, [&](const rr::Robot& other) { return gap(other, r.x, r.y) >= 2000; }) < 0)
                continue;
            const int carrier = nearest(r.x, r.y, [&](const rr::Robot& other) {
                return other.weapon != rr::kInfector || gap(other, r.x, r.y) >= 600;
            });
            if (carrier >= 0) {
                if (r.order != carrier) wanted[carrier].push_back(i);
                continue;
            }
            if (attacker && far_base) {
                if (gap(r, way.x * 200.0f + 100, way.y * 200.0f + 100) < 500) passed.insert(i);
                if (passed.count(i)) {
                    if (r.siege != 1) wanted[-1].push_back(i);
                } else if (r.next < 0 || round % 40 == 0) {
                    pilot.select({i});
                    if (pilot.mission().selected().count(i)) pilot.click_cell(way);
                }
                continue;
            }
            const int enemy = nearest(r.x, r.y, [&](const rr::Robot& other) {
                return far_base && gap(other, home.x * 200.0f, home.y * 200.0f) >= 3000 && gap(other, r.x, r.y) >= 300;
            });
            if (enemy >= 0 && r.order != enemy) wanted[enemy].push_back(i);
        }
        // With the base of the computer gone, all take the same one.
        if (!far_base && !mine.empty()) {
            float x = 0, y = 0;
            for (const size_t i : mine) x += pilot.world().robots()[i].x, y += pilot.world().robots()[i].y;
            const int enemy = nearest(x / mine.size(), y / mine.size(), [](const rr::Robot&) { return false; });
            wanted.clear();
            for (const size_t i : mine)
                if (enemy >= 0 && pilot.world().robots()[i].order != enemy) wanted[enemy].push_back(i);
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                pilot.click_base(1);
            } else if (!pilot.world().robots()[enemy].dead) {
                pilot.scroll_to(pilot.world().robots()[enemy]);
                if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
            }
        }
        player.frames(20);
    }
}

// Mission 16: nothing hurts the three aliens, and they open the way themselves, both gates: the third one stops on the
// middle switch. Their rockets leave no robot alive beside them, so eight hover robots wait below the first gates and
// then in the lower left of the shown part. As the third alien comes down to the switches, all of them, still selected,
// dash to the super weapon: who stands there when the second gate opens wins. They are built well after the start:
// built at once, they are all shot.
void open_the_way(Player& player) {
    Autopilot pilot{player};
    pilot.stop_at_edge = true;  // the view is held to a part of the map, and every order would cost its 400 frames
    player.frames(511);
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kRobots = 8;
    constexpr rr::Tile kWait{24, 60}, kStage{30, 87}, kGoal{39, 88};
    player.press(kSpaceKey);
    player.click(72, 64);    // the chain gun
    player.click(481, 247);  // the third chassis
    for (int i = 0; i < kRobots; ++i) player.press(kEnterKey);
    player.press(kSpaceKey);
    bool open = false, dash = false, gathered = false;
    for (int round = 0; round < 6000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        open = open || !(pilot.world().grid().at({40, 61}) & 0x800000);
        const rr::Robot* third = nullptr;
        for (const rr::Robot& r : pilot.world().robots())
            if (r.weapon == rr::kAlienHead) third = &r;
        dash = dash || (open && third && third->x >= 36 * 200 && third->y >= 69 * 200);
        const rr::Tile to = dash ? kGoal : open ? kStage : kWait;
        std::vector<size_t> idle;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            const rr::Tile at{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
            if (r.next < 0 && std::abs(at.x - to.x) + std::abs(at.y - to.y) > (dash ? 0 : 4)) idle.push_back(i);
        }
        // All are selected while they wait below: when the dash starts, there is time for one click.
        if (dash) {
            if (!idle.empty()) pilot.click_cell(to);
        } else if (!idle.empty()) {
            pilot.select(idle);
            if (!pilot.mission().selected().empty()) pilot.click_cell(to);
        } else if (open && !gathered) {
            gathered = true;
            pilot.gather();
        }
        player.frames(open ? 10 : 120);
    }
}

}  // namespace rr::pilot
