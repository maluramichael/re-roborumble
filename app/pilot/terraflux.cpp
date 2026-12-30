// The missions of Terraflux, the second campaign: the human is player 1, Red Star's computer player 0.
#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {

bool start_terraflux(Player& player) {
    player.to_the_first_mission(kTerraflux);
    return player.game.mission() && player.game.mission()->world();
}

}  // namespace rr::pilot
