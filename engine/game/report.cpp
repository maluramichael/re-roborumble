#include "game/report.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "assets/text.h"

namespace rr {
namespace {

constexpr int kBig = 3000000, kSmall = 1000000;
constexpr int kTicksPerSecondTimes2 = 75;  // 5 ticks in 8 frames at 60 frames a second

// The big bonus for beating the record, the small one for reaching it.
int bonus(int better_by) {
    return better_by > 0 ? kBig : better_by == 0 ? kSmall : 0;
}

}  // namespace

Records parse_records(const std::vector<uint8_t>& hiscores_dat, int side, int level) {
    const std::string text(hiscores_dat.begin(), hiscores_dat.end());
    const std::string start = std::string("\nside ") + (side == 0 ? 'a' : 'b') + " " + std::to_string(level) + ":";
    const size_t at = ("\n" + text).find(start);
    Records r;
    if (at == std::string::npos ||
        std::sscanf(("\n" + text).c_str() + at + start.size(), "%d %d %d", &r.seconds, &r.efficiency, &r.energy) != 3)
        throw std::runtime_error("hiscores.dat: no records for level " + std::to_string(level));
    return r;
}

Report make_report(const World& world, const Records& record, int level, int seconds) {
    Report out;
    out.level = level;
    out.record = record;
    out.seconds = seconds;
    out.destroyed = world.losses();
    for (const Robot& robot : world.robots()) {
        const int p = robot.player == world.human() ? 0 : 1;  // every computer player counts as the enemy
        const int life = ((robot.dead ? robot.died : world.ticks()) - robot.born) * 2 / kTicksPerSecondTimes2;
        out.most[p] = std::max(out.most[p], life);
        // 0 stands for none yet.
        if (life > 0 && (out.least[p] == 0 || life < out.least[p])) out.least[p] = life;
        out.best[p] = std::max(out.best[p], robot.kills);
        if (p == 0) ++out.produced;
    }
    for (int p = 0; p < kPlayers; ++p) out.shots[p == world.human() ? 0 : 1] += world.shots_fired(p);
    out.efficiency = out.produced == 0 ? 0 : (out.produced - out.destroyed) * 100 / out.produced;
    // Without a base there is no energy: Red Star 12, Terraflux 11 and 12 (rr_soft.exe 0x4d3ac5).
    const MainBase& base = world.base(world.human());
    out.energy = base.standing ? base.stages : 0;
    // Reaching the record time pays nothing: the original asks for a shorter one first (0x4d3a23).
    out.time_bonus = seconds < record.seconds ? kBig : 0;
    out.efficiency_bonus = bonus(out.efficiency - record.efficiency);
    out.energy_bonus = bonus(out.energy - record.energy);
    return out;
}

std::string money_text(int amount) {
    std::string digits = std::to_string(amount);
    for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) digits.insert(static_cast<size_t>(at), 1, ' ');
    return "$" + digits;
}

std::string fill_report(std::string line, const Report& r, const std::string& lang) {
    const auto time = [](int seconds) {
        char text[32];
        std::snprintf(text, sizeof(text), "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
        return std::string(text);
    };
    const auto percent = [](int value) { return std::to_string(value) + " %"; };
    const std::pair<const char*, std::string> values[] = {
        {"\\playing_time", "\\" + time(r.seconds)},
        {"\\time_record", "\\" + time(r.record.seconds)},
        {"\\time_bonus", "\\" + money_text(r.time_bonus)},
        {"\\rbe", "\\" + lang_text(lang, 570 + r.energy)},
        {"\\energy_record", "\\" + lang_text(lang, 570 + r.record.energy)},
        {"\\energy_bonus", "\\" + money_text(r.energy_bonus)},
        {"\\robos_produced", "\\" + std::to_string(r.produced)},
        {"\\robos_destroyed", "\\" + std::to_string(r.destroyed)},
        {"\\efficiency_record", "\\" + percent(r.record.efficiency)},
        {"\\efficiency_bonus", "\\" + money_text(r.efficiency_bonus)},
        {"\\efficiency", "\\" + percent(r.efficiency)},
        {"|OWN_SHOTS_TOTAL", std::to_string(r.shots[0])},
        {"|ENEMY_SHOTS_TOTAL", std::to_string(r.shots[1])},
        {"|OWN_MOST_RESISTANT", std::to_string(r.most[0] / 60)},
        {"|ENEMY_MOST_RESISTANT", std::to_string(r.most[1] / 60)},
        {"|OWN_LEAST_RESISTANT", std::to_string(r.least[0])},
        {"|ENEMY_LEAST_RESISTANT", std::to_string(r.least[1])},
        {"|OWN_BEST_SHOOTER", std::to_string(r.best[0])},
        {"|ENEMY_BEST_SHOOTER", std::to_string(r.best[1])},
    };
    for (const auto& [name, value] : values) {
        const size_t at = line.find(name);
        if (at != std::string::npos) line.replace(at, std::string(name).size(), value);
    }
    return line;
}

}  // namespace rr
