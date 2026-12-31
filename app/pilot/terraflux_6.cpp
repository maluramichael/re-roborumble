// How Terraflux 6 is won.
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {
namespace {

constexpr int kComputer = 0;
constexpr rr::Tile kLaserPart{80, 64}, kRange{286, 420};  // on the build screen
constexpr int kEastCar = 2;                               // its track goes through both doors in the north
constexpr int kWestRockets = 3, kEastRockets = 4;         // the robots of the mission by their number

struct Pair {  // a cell for each of the two
    rr::Tile first, second;
};
// The way to a place to shoot from, clear of the tracks, and the robots that are to fall from there.
struct Stand {
    std::vector<Pair> way;
    std::vector<int> targets;
};

class Snipers {
public:
    explicit Snipers(Player& player) : player_(player), pilot_{player} {
        pilot_.by_map = true;
        pilot_.stop_at_edge = true;
    }

    void play() {
        build();
        walk({{{26, 43}, {27, 43}}, {{25, 41}, {26, 42}}});
        // The rocket launcher in the west has just gone up its eastern lane and turns to the other one.
        const rr::Robot& west = robots()[kWestRockets];
        float before = 0;
        wait([&] {
            const bool up = west.y < before;
            before = west.y;
            return west.dead || (up && west.x > 19 * rr::kCell && west.y < 34 * rr::kCell);
        });
        take({{{{20, 38}, {21, 39}}, {{20, 31}, {21, 31}}, {{28, 31}, {28, 30}}}, {kWestRockets}});
        walk({{{21, 31}, {20, 31}},
              {{21, 39}, {20, 38}},
              {{26, 41}, {25, 41}},
              {{27, 43}, {26, 43}},
              {{36, 43}, {35, 43}},
              {{35, 38}, {35, 39}},
              {{33, 36}, {34, 37}}});
        for (int i = 0; i < 2; ++i) through_the_doors(i);
        for (const Stand& stand : std::vector<Stand>{
                 {{{{29, 28}, {28, 28}}}, {kEastRockets}},
                 {{{{12, 27}, {13, 28}}}, {5, 6}},  // the magnetons
                 // The four in ambush, before anybody walks into their trap.
                 {{{{19, 27}, {20, 27}}, {{17, 24}, {17, 23}}, {{16, 24}, {16, 23}}}, {9, 10}},
                 {{{{13, 24}, {12, 24}}}, {8}},
                 {{{{11, 25}, {12, 25}}}, {7}},
             })
            take(stand);
        const Pair before_the_base{{13, 3}, {13, 2}};
        walk({{{20, 23}, {19, 23}}, {{20, 8}, {20, 9}}, {{18, 3}, {18, 2}}, before_the_base});
        raze();
        walk({before_the_base});
        wait([] { return false; });  // the launchers at their posts are in range, and the last one ends the mission
    }

private:
    const std::vector<rr::Robot>& robots() { return pilot_.world().robots(); }
    bool over() { return pilot_.world().outcome() != rr::Outcome::kRunning; }
    void wait(const std::function<bool()>& done, int frames = 90000) {
        for (int i = 0; i < frames && !over() && !done(); ++i) player_.frames(1);
    }
    void take(const Stand& stand) {
        walk(stand.way);
        wait([&] {
            return std::all_of(stand.targets.begin(), stand.targets.end(), [&](int i) { return robots()[i].dead; });
        });
    }

    // Two lasers with the range booster. Each leaves the base at once, whose attackers hit what stands beside it.
    void build() {
        player_.press(kSpaceKey);
        player_.click(kLaserPart.x, kLaserPart.y);
        player_.click(kRange.x, kRange.y);
        player_.press(kEnterKey);
        player_.press(kEnterKey);
        player_.press(kSpaceKey);
        for (size_t i = 0; i < two_.size(); ++i) {
            wait([&] { return pilot_.own().size() > i; }, 2000);
            const std::vector<size_t> own = pilot_.own();
            if (own.size() <= i) return;
            two_[i] = own.back();
            if (i == 0) two_[1] = two_[0];  // alone until the second one is built
            walk({{{35, 43}, {i == 0 ? 35 : 36, 43}}});
        }
    }

    bool there(size_t i, rr::Tile cell) {
        const rr::Robot& r = robots()[two_[i]];
        return r.dead || std::hypot(r.x / rr::kCell - 0.5f - cell.x, r.y / rr::kCell - 0.5f - cell.y) < 0.5f;
    }
    void send(size_t i, rr::Tile cell) {
        if (robots()[two_[i]].dead) return;
        pilot_.select({two_[i]});
        if (!pilot_.mission().selected().empty()) pilot_.click_cell(cell);
    }
    // Both from cell to cell, each to its own so that nobody is pushed onto a track. Who stands still too early,
    // because the other one was in the way, is sent again.
    void walk(const std::vector<Pair>& way) {
        for (const Pair& cells : way) {
            const std::array<rr::Tile, 2> to{cells.first, cells.second};
            const auto arrived = [&] { return there(0, to[0]) && there(1, to[1]); };
            for (int tries = 0; tries < 40 && !over() && !arrived(); ++tries) {
                for (size_t i = 0; i < to.size(); ++i)
                    if (!there(i, to[i]) && robots()[two_[i]].next < 0) send(i, to[i]);
                wait(arrived, 60);
            }
        }
    }

    // The passage to the north is the track itself in two places, with room beside it before, between and behind them.
    void through_the_doors(size_t i) {
        for (const rr::Tile cell : {rr::Tile{33, 33}, rr::Tile{33, 31}, rr::Tile{26 + static_cast<int>(i), 28}}) {
            if (robots()[two_[i]].dead) return;
            pilot_.select({two_[i]});
            const rr::Robot& r = robots()[two_[i]];
            pilot_.scroll_to(r);
            // The car goes south here: it has just passed.
            const rr::Car& car = pilot_.world().cars()[kEastCar];
            wait([&] { return car.x > 35.5f * rr::kCell && car.x < 40 * rr::kCell && car.y > 33 * rr::kCell; });
            pilot_.click_cell(cell);
            wait([&] { return there(i, cell); }, 1500);
        }
    }

    void raze() {
        for (int round = 0; round < 1500 && !over() && pilot_.world().base(kComputer).standing; ++round) {
            for (const size_t i : pilot_.own())
                if (robots()[i].siege != kComputer) {
                    pilot_.select({i});
                    if (!pilot_.mission().selected().empty()) pilot_.click_base(kComputer);
                }
            player_.frames(20);
        }
    }

    Player& player_;
    Autopilot pilot_;
    std::array<size_t, 2> two_{};
};

}  // namespace

// The base cannot be saved: what the funds pay for is two robots, too weak for its three attackers. Its wave takes
// these along. Two lasers with the range booster shoot further than anything of the computer, and nobody of it comes
// for them, so they go from one place out of reach to the next and win without the base.
void outrange_the_guards(Player& player) {
    for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
    Snipers(player).play();
}

}  // namespace rr::pilot
