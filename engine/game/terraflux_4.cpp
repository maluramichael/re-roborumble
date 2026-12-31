// Terraflux 4: the computer builds behind a gate. Its kangaroos hop out over the pipes and come down the left edge, the
// others wait until somebody holds the switch of the gate.
#include "game/ai_helpers.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr int kComputer = 0;
constexpr int kMostRobots = 7;

// Where the others wait, the door cell of the gate, the cell beyond it they go to and what counts as there.
constexpr Area kYard{{8, 6}, {17, 10}};
constexpr Tile kDoor{18, 8}, kOutside{22, 12};
constexpr Area kPastTheGate{{21, 10}, {24, 14}};
// The way of the kangaroos.
constexpr Area kLeftEdge{{0, 13}, {2, 15}}, kLowEdge{{2, 29}, {4, 31}};

// patrol of a robot, -1 while it is new. The three of the others and the three of the kangaroos follow each other.
enum Phase { kToTheGate, kToTheBase, kFighting, kDownTheEdge, kToTheLowEdge, kStorming, kOnGuard };

}  // namespace

// rr_soft.exe 0x503090
void World::terraflux_stage_4() {
    drop_bonus(kWeaponBonus, {35, 4});
    drop_bonus(kWeaponBonus, {9, 17});
}

// 0x502910 (ai_b4.cpp)
void World::terraflux_4() {
    if (next_.weapon < 0 && strength(kComputer) < kMostRobots) {
        const int weapon = draw(2) != 0 ? kHoming : kRockets;
        const int booster = draw(10) < 8 ? -1 : kSpeedBooster;
        constexpr int kLegs[3] = {kTwoLegsFirepower, kFourLegs, kKangaroo};
        next_ = {weapon, kLegs[draw(3)], 0, booster};
    }
    const bool shut = (grid_.at(kDoor) & kTaken) != 0;  // by a robot in the door, too
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        Robot& r = robots_[i];
        if (r.dead || r.player != kComputer) continue;
        const Tile at = tile_of(r.x, r.y);
        if (!bases_[human_].standing) {
            if (r.order >= 0) continue;
            if (r.legs == kKangaroo) {
                const int prey = nearest_enemy(robots_, r);
                if (prey >= 0) attack(i, prey);
            } else if (r.patrol != kOnGuard) {
                // It guards the cell it is on now, but ends its way first (0x4401d0).
                r.patrol = kOnGuard;
                r.guarded = at;
            } else if (r.next < 0 && at != r.guarded) {
                move(i, r.guarded);
            }
            continue;
        }
        if (r.patrol < 0) {
            r.patrol = r.legs == kKangaroo ? kDownTheEdge : kToTheGate;
            continue;
        }
        const int enemy = foe(r);
        switch (r.patrol) {
            case kToTheGate:
                if (r.next < 0 && !(shut && kYard.holds(at))) move(i, kOutside);
                if (kPastTheGate.holds(at)) r.patrol = kToTheBase;
                break;
            case kToTheBase:
                // The original orders the attack on the robot and in the same think that on the base, which counts. So
                // it turns to the robot one think later.
                if (enemy >= 0 && r.order < 0) {
                    r.patrol = kFighting;
                    besiege(i, human_);
                } else if (r.siege < 0) {
                    besiege(i, human_);
                }
                break;
            case kFighting:
                if (enemy >= 0) {
                    if (r.order != enemy) attack(i, enemy);
                } else if (r.siege < 0) {
                    besiege(i, human_);
                    r.patrol = kToTheBase;
                }
                break;
            case kDownTheEdge:
            case kToTheLowEdge: {
                const Area& area = r.patrol == kDownTheEdge ? kLeftEdge : kLowEdge;
                if (enemy >= 0) {
                    if (r.order != enemy) attack(i, enemy);
                } else {
                    if (r.next < 0) send(i, area);
                    if (area.holds(at)) ++r.patrol;
                }
                break;
            }
            case kStorming:
                if (r.siege < 0) besiege(i, human_);
                break;
            default:
                break;
        }
    }
}

}  // namespace rr
