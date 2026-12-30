// The missions of Terraflux, the second campaign: the human is player 1, Red Star's computer player 0.
#include <string>

#include "game/save.h"
#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {

bool start_terraflux(Player& player) {
    player.to_the_first_mission(kTerraflux);
    return player.game.mission() && player.game.mission()->world();
}

bool save_after_terraflux_1(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots) {
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    watch.now("Terraflux 1\nof 16\nLure them past the erasers");
    if (!start_terraflux(player)) return false;
    player.shot("t1-start");
    lure_through_the_passage(player);
    const rr::World& world = *game.mission()->world();
    tell(watch, 1, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("t1-won");
    save_won_mission(player, "t1");
    const auto saved = rr::read_save(folder, 3);
    watch.claim(player.says("Verlorene Robos") && game.menu().level() == 2, "the debriefing of the advisor");
    player.shot("t1-report");
    return saved && saved->side == kTerraflux && saved->variables.at("CURRENT_LEVEL") == 2;
}

}  // namespace rr::pilot
