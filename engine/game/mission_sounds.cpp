// What is heard of a mission and from where. The places and the moments are those of the calls of 0x51b860 in
// rr_soft.exe (docs/exploration.md, "Ton").
#include <algorithm>
#include <iterator>
#include <string>

#include "game/grid.h"
#include "game/mission.h"

namespace rr {
namespace {

// What a head sounds like when it fires, by its number.
constexpr const char* kShotSounds[] = {"wa-chain", "wa-rockt", "wa-heat",  "wa-mine2", "wa-oiler", "magnetic",
                                       nullptr,    "nuke",     "wb-laser", "wb-pulse", "wb-erasr", "buzzer",
                                       "nitrogen", "disturb",  "whirlsta", "infector"};
constexpr int kRockets = 1, kHoming = 2;
constexpr int kRainVolume = -300;     // adjust.ini: rain_volume
constexpr int kRicochetTicks = 35;    // adjust.ini: shooting_frames_no, how long a victim of the chain gun rings
constexpr uint32_t kRicochetIn = 20;  // adjust.ini: chaingun_ricochet_time, one tick in so many
constexpr int kSoulDelay = 60;        // adjust.ini: soul_delay

// What a sound belongs to, beside the shots, which have their own number.
constexpr uint32_t kOfRobot = 0x80000000u, kOfSoul = 0x40000000u;

std::string wav(const char* name) {
    return std::string("wav/") + name + ".wav";
}

uint32_t noise_of(int tick, size_t robot, uint32_t salt) {
    uint32_t n = static_cast<uint32_t>(tick) * 7919u + static_cast<uint32_t>(robot) * 104729u + salt;
    n = (n ^ (n >> 15)) * 0x2C1B3C6Du;
    n = (n ^ (n >> 12)) * 0x297A2D39u;
    return n ^ (n >> 15);
}

bool flies_on(int weapon) {
    return weapon == kRockets || weapon == kHoming || weapon == kInfector;
}

}  // namespace

void Mission::sound(const char* name, int volume) {
    sounds_.push_back({wav(name), volume});
}

void Mission::sound_at(const char* name, const Place& at, uint32_t source) {
    sounds_.push_back({wav(name), 0, at, source});
}

Place Mission::place_in_world(const Robot& robot) const {
    return {robot.x, robot.y, stand(robot)};
}

Place Mission::place_in_world(const Shot& shot) const {
    if (shot.weapon == kInfector) return {shot.x, shot.y, orbs(shot)[0][2]};
    if (world_ && flies_on(shot.weapon))
        return {shot.x, shot.y, flight(world_->robots()[shot.from], shot.weapon, shot.age)};
    return {shot.x, shot.y, stand(shot.x, shot.y)};
}

// Once after every tick of the world. What blows up is heard in advance_effects().
void Mission::advance_sounds() {
    if (!world_) return;
    const World& world = *world_;
    const std::vector<Robot>& robots = world.robots();
    for (size_t i = 0; i < robots.size(); ++i) {
        const Robot& r = robots[i];
        if (r.shot_at != world.ticks() || r.weapon < 0 || r.weapon >= static_cast<int>(std::size(kShotSounds)) ||
            !kShotSounds[r.weapon])
            continue;
        uint32_t shot = 0;  // the sound of what flies on goes along with it (0x51ba60)
        for (const Shot& s : world.shots())
            if (s.from == i && flies_on(s.weapon)) shot = std::max(shot, s.id);
        sound_at(kShotSounds[r.weapon], place_in_world(r), shot);
    }
    ringing_.resize(robots.size());
    in_liquid_.resize(robots.size(), -1);
    for (size_t i = 0; i < robots.size(); ++i) {
        const Robot& r = robots[i];
        if (r.dead) continue;
        // 0x43a528: bullets of the chain gun glance off its victim, and at the end the cases fall.
        if (r.struck) ringing_[i] = kRicochetTicks;
        if (ringing_[i] > 0) {
            if (noise_of(world.ticks(), i, 1) % kRicochetIn == 0)
                sound_at(noise_of(world.ticks(), i, 2) % 2 ? "ricoch1" : "ricoch2", place_in_world(r));
            if (--ringing_[i] == 0) sound_at("luski", place_in_world(r));
        }
        // 0x43a965: on the ground it has come from a dry cell into water or acid.
        const Tile at{static_cast<int>(r.x / 200), static_cast<int>(r.y / 200)};
        const bool wet = world.grid().inside(at) && (world.grid().at(at) & (kWater | kAcid)) != 0;
        if (wet && in_liquid_[i] == 0 && !flies(r.legs) && r.lift == 0) sound_at("liquid", place_in_world(r));
        in_liquid_[i] = wet;
    }
    for (const Soul& soul : world.souls())  // 0x4f480f
        if (soul.age == kSoulDelay) sound_at("money", soul_at(soul), kOfSoul | static_cast<uint32_t>(soul.robot));
    for (const Speaker& s : speakers_)
        if (s.due(world.ticks())) sounds_.push_back({wav(s.name.c_str()), s.volume, s.at});
}

std::vector<Cue> Mission::going_sounds() const {
    std::vector<Cue> out;
    if (rain_) out.push_back({wav("rain1"), kRainVolume});
    if (!world_) return out;
    for (size_t i = 0; i < world_->robots().size(); ++i) {
        const Robot& r = world_->robots()[i];
        if (!r.dead && r.infected > 0)
            out.push_back({wav("infect2"), 0, place_in_world(r), kOfRobot | static_cast<uint32_t>(i)});
    }
    for (const Shot& shot : world_->shots())
        if (shot.weapon == kHolo && shot.id != 0) out.push_back({wav("whirlwin"), 0, place_in_world(shot), shot.id});
    return out;
}

std::map<uint32_t, Place> Mission::moving_sources() const {
    std::map<uint32_t, Place> out;
    if (!world_) return out;
    for (const Shot& shot : world_->shots())
        if (flies_on(shot.weapon) && shot.id != 0) out[shot.id] = place_in_world(shot);
    for (const Soul& soul : world_->souls()) out[kOfSoul | static_cast<uint32_t>(soul.robot)] = soul_at(soul);
    return out;
}

}  // namespace rr
