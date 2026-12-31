// The missions of Terraflux, the second campaign: the human is player 1, Red Star's computer player 0.
#include <string>
#include <vector>

#include "game/save.h"
#include "pilot.h"
#include "strategies.h"

namespace rr::pilot {
namespace {

struct Step {
    int level;
    const char* plan;  // for the caption
    void (*play)(Player&);
    std::vector<const char*> shopping;  // from the professor
    int tries = 1;
};

// One try from the saved game, which starts a little later each time. True once it is won and saved.
bool try_step(const Campaign& campaign, const Step& step, int attempt) {
    const Watch& watch = campaign.watch;
    rr::Game game(campaign.paks, campaign.renderer, campaign.folder);
    Player player{game, campaign.renderer, campaign.shots, watch};
    const std::string mission = "t" + std::to_string(step.level);
    watch.now("Terraflux " + std::to_string(step.level) + "\nof 16\n" + step.plan);
    const bool started =
        step.level == 1 ? start_terraflux(player) : load_and_start(player, step.level, step.shopping, kTerraflux);
    if (!started) return false;
    player.shot((mission + "-start").c_str());
    for (int i = 0; i < 1200 && attempt > 0 && game.mission()->flying(); ++i) player.frames(1);
    player.frames(attempt * 37);
    step.play(player);
    const rr::World& world = *game.mission()->world();
    tell(watch, step.level, world);
    const bool won = world.outcome() == rr::Outcome::kWon;
    watch.claim(won || attempt + 1 < step.tries, "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (!won) return false;
    player.shot((mission + "-won").c_str());
    save_won_mission(player, mission.c_str());
    const auto saved = rr::read_save(campaign.folder, 3);
    const int next = step.level + 1;
    watch.claim(player.says("Verlorene Robos") && game.menu().level() == next, "the debriefing of the advisor");
    player.shot((mission + "-report").c_str());
    return saved && saved->side == kTerraflux && saved->variables.at("CURRENT_LEVEL") == next;
}

bool win_and_save(const Campaign& campaign, const Step& step) {
    for (int attempt = 0; attempt < step.tries; ++attempt)
        if (try_step(campaign, step, attempt)) return true;
    return false;
}

}  // namespace

bool start_terraflux(Player& player) {
    player.to_the_first_mission(kTerraflux);
    return player.game.mission() && player.game.mission()->world();
}

bool save_after_terraflux_1(const Campaign& campaign) {
    return win_and_save(campaign, {1, "Lure them past the erasers", lure_through_the_passage, {}});
}

bool save_after_terraflux_2(const Campaign& campaign) {
    return save_after_terraflux_1(campaign) &&
           win_and_save(campaign, {2, "Pulse guns for the base", [](Player& player) { overrun(player, 700); }, {}});
}

bool save_after_terraflux_3(const Campaign& campaign) {
    return save_after_terraflux_2(campaign) &&
           win_and_save(campaign, {3, "Hold the base against six waves", hold_the_island, {}});
}

// Not every start time wins, so a try that is lost is loaded again, as in mission 4 of Red Star.
bool save_after_terraflux_4(const Campaign& campaign) {
    return save_after_terraflux_3(campaign) &&
           win_and_save(campaign, {4,
                                   "Out through their own gate",
                                   open_the_gate,
                                   {"B:Feuerfrequenz", "Basisenergie", "Automatische Regeneration"},
                                   4});
}

bool save_after_terraflux_5(const Campaign& campaign) {
    return save_after_terraflux_4(campaign) &&
           win_and_save(campaign,
                        {5, "One base after the other", raid_two_bases, {"B:Geschwindigkeit", "Produktionszeit"}});
}

bool save_after_terraflux_6(const Campaign& campaign) {
    return save_after_terraflux_5(campaign) &&
           win_and_save(campaign, {6, "Shoot from out of their reach", outrange_the_guards, {"B:Reichweite"}});
}

bool save_after_terraflux_7(const Campaign& campaign) {
    return save_after_terraflux_6(campaign) &&
           win_and_save(campaign, {7, "Drive past them to their base", drive_past_them, {}, 3});
}

bool save_after_terraflux_8(const Campaign& campaign) {
    return save_after_terraflux_7(campaign) &&
           win_and_save(campaign, {8, "Rush the computer base through the tunnels", rush_the_computer_base, {}, 3});
}

}  // namespace rr::pilot
