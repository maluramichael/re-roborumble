// Terraflux 3: no base of the computer, but 44 robots in eight hangars around that of the human. They come in waves.
#include "game/ai_helpers.h"
#include "game/world.h"

namespace rr {
namespace {

constexpr int kComputer = 0;
constexpr int kFirstWait = 10, kNextWait = 30;  // thinks

// Ten by ten cells from the top left one on, and the wave that leaves it.
struct Hangar {
    Tile from;
    int wave;
    bool holds(Tile t) const { return t.x >= from.x && t.x < from.x + 10 && t.y >= from.y && t.y < from.y + 10; }
};
constexpr int kLastWave = 5;
constexpr Hangar kHangars[] = {{{20, 0}, 0}, {{20, 40}, 1}, {{40, 20}, 2}, {{0, 20}, 3},
                               {{40, 0}, 4}, {{0, 40}, 4},  {{0, 0}, 5},   {{40, 40}, 5}};

bool in_hangar_of(int wave, Tile t) {
    for (const Hangar& hangar : kHangars)
        if (hangar.wave == wave && hangar.holds(t)) return true;
    return false;
}

}  // namespace

// rr_soft.exe 0x502850: the robots of the last wave have the weapon bonus (0x47b6b0).
void World::terraflux_stage_3() {
    waits_ = kFirstWait;
    for (Robot& r : robots_)
        if (in_hangar_of(kLastWave, tile_of(r.x, r.y))) r.bonuses |= 1 << kWeaponBonus;
}

// 0x502700, the waves 0x5021a0: with at most one of the robots sent so far left, the next wave goes for the base of
// the human. patrol: -1 in the hangar, where they stand and shoot at what they see, 1 sent.
void World::terraflux_3() {
    int sent = 0;
    for (const Robot& r : robots_) sent += !r.dead && r.player == kComputer && r.patrol >= 0;
    if (sent <= 1) {
        if (waits_ < 0) waits_ = kNextWait;
        if (--waits_ < 0) {
            // An oddity of the original: it asks for no player. A robot of the human in the hangar attacks its own
            // base.
            for (int i = 0; i < static_cast<int>(robots_.size()); ++i) {
                Robot& r = robots_[i];
                if (r.dead || r.siege >= 0 || !in_hangar_of(wave_, tile_of(r.x, r.y))) continue;
                r.patrol = 1;
                besiege(i, human_);
            }
            ++wave_;
        }
    }
    if (!bases_[human_].standing) return hunt(kComputer);
    for (int i = static_cast<int>(robots_.size()) - 1; i >= 0; --i) {
        const Robot& r = robots_[i];
        if (!r.dead && r.player == kComputer && r.patrol >= 0 && r.siege < 0) besiege(i, human_);
    }
}

}  // namespace rr
