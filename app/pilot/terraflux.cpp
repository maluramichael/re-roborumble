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

bool save_after_terraflux_2(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots) {
    if (!save_after_terraflux_1(paks, renderer, watch, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    watch.now("Terraflux 2\nof 16\nPulse guns for the base");
    if (!load_and_start(player, 2, {}, kTerraflux)) return false;
    player.shot("t2-start");
    overrun(player, 700);
    const rr::World& world = *game.mission()->world();
    tell(watch, 2, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("t2-won");
    save_won_mission(player, "t2");
    const auto saved = rr::read_save(folder, 3);
    watch.claim(player.says("Verlorene Robos") && game.menu().level() == 3, "the debriefing of the advisor");
    player.shot("t2-report");
    return saved && saved->side == kTerraflux && saved->variables.at("CURRENT_LEVEL") == 3;
}

bool save_after_terraflux_3(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots) {
    if (!save_after_terraflux_2(paks, renderer, watch, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    watch.now("Terraflux 3\nof 16\nHold the base against six waves");
    if (!load_and_start(player, 3, {}, kTerraflux)) return false;
    player.shot("t3-start");
    hold_the_island(player);
    const rr::World& world = *game.mission()->world();
    tell(watch, 3, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("t3-won");
    save_won_mission(player, "t3");
    const auto saved = rr::read_save(folder, 3);
    watch.claim(player.says("Verlorene Robos") && game.menu().level() == 4, "the debriefing of the advisor");
    player.shot("t3-report");
    return saved && saved->side == kTerraflux && saved->variables.at("CURRENT_LEVEL") == 4;
}

bool save_after_terraflux_4(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                            const std::string& folder, const std::string& shots) {
    if (!save_after_terraflux_3(paks, renderer, watch, folder, shots)) return false;
    // A try that is lost is loaded again and starts a little later, as in mission 4 of Red Star.
    for (int attempt = 0; attempt < 4; ++attempt) {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots, watch};
        watch.now("Terraflux 4\nof 16\nOut through their own gate");
        if (!load_and_start(player, 4, {"B:Feuerfrequenz", "Basisenergie", "Automatische Regeneration"}, kTerraflux))
            return false;
        player.shot("t4-start");
        for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
        player.frames(attempt * 37);
        open_the_gate(player);
        const rr::World& world = *game.mission()->world();
        tell(watch, 4, world);
        if (world.outcome() != rr::Outcome::kWon) continue;
        player.shot("t4-won");
        save_won_mission(player, "t4");
        const auto saved = rr::read_save(folder, 3);
        watch.claim(player.says("Verlorene Robos") && game.menu().level() == 5, "the debriefing of the advisor");
        player.shot("t4-report");
        return saved && saved->side == kTerraflux && saved->variables.at("CURRENT_LEVEL") == 5;
    }
    watch.claim(false, "won by fighting within four tries");
    return false;
}

}  // namespace rr::pilot
