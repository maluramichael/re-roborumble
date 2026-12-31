// The fighting in the picture of a mission: muzzle flashes, rockets and bolts, what bursts and what is left of a robot,
// and the light of all that. Read from rr_soft.exe, the numbers are those of adjust.ini (docs/exploration.md,
// "Kämpfen im Bild", which also says what is only close to the original).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <stdexcept>
#include <string>

#include "assets/mesh.h"
#include "assets/text.h"
#include "assets/texture.h"
#include "game/mission.h"

namespace rr {
namespace {

constexpr float kTurn = 6.2831853f / 256;
// Heights over the seat of the weapon (chain_gun_level, laser_level).
constexpr float kGunLevel = 55, kLaserLevel = 37;
// A rocket, a heat guided one, a pulse and a projectile of the eraser leave this far under the top of the weapon
// (guided_rocket_level, trailed_rocket_level, pulsar_level, eraser_level; rr_soft.exe takes robot+0x388, the highest
// point of the weapon, not the seat at +0x384). The mesh of a rocket is seen kRocketUp over where the rocket is
// (measured on the oracle, ROB-6215: 0x47c6c0 and 0x47d2b0 pass 25 of it), its smoke and its ribbon kTrailUp.
constexpr float kRocketLevel = 100, kHeatLevel = 60, kPulsarLevel = 30, kEraserLow = 45;
constexpr float kAlienLevel = 150;  // alien_rocket_level (0x4478e0)
constexpr float kRocketUp = 45, kTrailUp = 50;
// The heat guided rocket then makes for a height of its own, by 5 three times a tick until within 10 of it
// (trailed_rocket_level, trailed_vert_speed, trailed_vert_accuracy; 0x47d540), whatever the ground under it.
constexpr float kCruise = 60, kCruiseStep = 5, kCruiseNear = 10;
constexpr int kCruiseMoves = 3;
constexpr float kGunAhead = 103, kGunSide = 112, kGunSize = 120;  // chain_gun_displacement, _width, _size
constexpr int kFlashTicks = 35;                                   // shooting_frames_no
constexpr float kBigAhead = 97, kBigSide = 112, kBigLevel = 30;   // chaingun_big_displacement, _width, _level
// A sprite of rr_soft.exe 0x460820 reaches its size times 1000 / 640 to each side.
constexpr float kReach = 1000 / 640.0f;
constexpr float kSparkHeight = 140, kSparkHalf = 50 * kReach;  // spark_pos_z, spark_scale
// The glows of the projectiles (adjust.ini): trailed_rocket_glow_* for the rocket launcher (0x47c6c0),
// guided_rocket_glow_* for the heat guided head (0x47d2b0), eraser_glow_* (0x4a1f70); how high each is over the
// projectile and how far behind it.
constexpr float kGlowBehind = 70, kRocketGlow = 100 * kReach, kRocketGlowUp = 65;
constexpr float kHeatGlow = 50 * kReach, kHeatGlowUp = 55;
constexpr float kEraserGlow = 120 * kReach, kEraserGlowUp = 20, kEraserGlowAhead = 25, kEraserGlowSide = 25;
constexpr int kEraserAlpha = 12 * 255 / 15;  // eraser_glow_alpha 128 is level 12 of the palette
// Which of shines_ a projectile takes, the original draws it at random: here by its number.
constexpr int kRocketShines[] = {4, 2, 3, 6}, kHeatShines[] = {0, 1, 7, 8, 9}, kEraserShines[] = {5, 2, 3};
// The smoke of a rocket of the launcher (0x48b690): fire_trail_size, shrinking by a quarter from each place to the one
// before, two sprites a place, the newest two left out.
constexpr float kTrailSize = 75, kTrailShrink = 0.75f;
constexpr int kTrailSkip = 2, kTrailPlaces = 8;
// The rocket of the alien head (0x47f690, 0x47e100): its smoke takes up a place only every alien_trail_update_every
// ticks and is, while the rocket flies, alien_trail_start_scale wide, shrinking by alien_trail_scale_mult, at half
// strength (0x48b9d0); left behind it is drawn as that of the launcher. Its glow is alien_rocket_glow_size,
// _displacement and _level, always the same sprite, and it lights ground and robots in alien_trail_color.
constexpr float kAlienTrailSize = 100, kAlienTrailShrink = 0.9f;
constexpr int kAlienTrailPlaces = 10, kAlienTrailEvery = 3, kAlienTrailAlpha = 128;
constexpr float kAlienGlow = 140 * kReach, kAlienGlowUp = 70, kAlienGlowBehind = 140;
constexpr int kAlienShine = 4;
// The ribbon behind the heat guided rocket (0x48aa80): where a place lies from the rocket (trailed_rocket_trail_delay
// behind, on a circle of 20 that goes round in 16 pictures, 50 up), its width and light, both less from place to place.
constexpr float kRibbonBehind = 60, kRibbonSwing = 20;
constexpr float kRibbonWidth = 50, kRibbonNarrow = 0.9f, kRibbonAlpha = 255, kRibbonFade = 0.8f;
constexpr int kRibbonPlaces = 20;
// The ribbon of the eraser: eraser_trail_len, _width, _alpha_falloff, one place for every step. Its projectiles start
// eraser_level under the seat of the weapon and come down to the ground at the target (eraser_place).
constexpr int kEraserPlaces = 15;
constexpr float kEraserWidth = 25, kEraserFade = 0.86f;
// guided_rocket_flash_displacement and trailed_rocket_flash_displacement: a rocket lights the ground behind itself.
constexpr float kFlashBehind = 60;
// guided_rocket_light_range, already squared, and the inner range as the original derives it.
constexpr float kHeatRange2 = 2250000, kHeatInner2 = 0.5625f * kHeatRange2;
constexpr float kLaserHalf = 50, kLaserSlope = 60;  // laser_len and laser_width, laser_slope
constexpr int kBursts = 10, kBurstDelay = 30;       // explosion_no, explosion_delay
// ponytail: the cloud of a base that falls is five explosions of particles in the original (0x48c2c0, explode.cpp);
// here as many fire balls as a robot gives, spread as wide as the cloud looks on the oracle.
constexpr float kRuinSpread = 130;
constexpr int kShakePictures = 30;                       // after a lost stage (0x41e54e)
constexpr int kNukeShake = 20;                           // nuke_earth_quake_len
constexpr int kShake = 2;                                // earthquake_delta, in 256ths of a turn
constexpr float kWaveLight = 35;                         // disturber_light_scale: the reach of the light per scale
constexpr float kBurstSpread = 200, kBurstHeight = 100;  // explosion_spread / 2, explosion_level
// 0x45fdac puts a fire ball this much over what it is given (bitmap_effect_level_adjust): for a projectile its own
// height (ponytail: a bolt is taken to stay at the seat of the weapon, the original lets it sink to its target).
constexpr float kBurstLift = 70;
constexpr float kHomingBurst = 100;  // the heat guided rocket asks for this much more (0x47d540)
constexpr float kRobotOver = 10;     // the original keeps its robots this far over the ground, its bases on it
// The infector hands the height of a ball that meets a robot over upside down and this much less (0x004a1780), so the
// fire ball stands the lower, the higher the ball flew.
constexpr float kInfectorBurst = 65;
// rr_soft.exe 0x49c3c0: num_nuke_bombs, nuke_range, nuke_display_delay.
constexpr int kNukeBursts = 150, kNukeBurstRange = 1000, kNukeBurstDelay = 40;
constexpr float kNukeBurstLift = 100;      // over the seat of the bearer, or over level 0 for a bomb (0x49c3c0)
constexpr float kBurstHalf = 60 * kReach;  // a fire ball of size 60 (0x4620b4)
constexpr float kHitSpread = 100;          // how far beside the robot hit its burst may be (0x489fa0)
// The ill robot (0x43e7c0; adjust.ini): infected_no sparks of infected_size within infected_radius, infected_level.
constexpr int kIllSparks = 20;
constexpr float kIllSize = 20, kIllRadius = 40, kIllHeight = 30;
// A robot with a mine on it (0x439474; adjust.ini danger_*): a glow of danger_glow_size and a danger sign of
// danger_indicator_scale, danger_indicator_level over the top of the robot, both pulsing with 32 ticks to a turn.
constexpr float kMineGlow = 40, kMineSign = 18, kMineHeight = 15;
constexpr int kMineGlowAlpha = 128;  // danger_glow_alpha
// The smoke behind every eighth piece of a robot that is destroyed (0x48c4e4, drawn by 0x48bb90): explosion_trail_len
// places, one taken up every robot_explosion_trail_update_every ticks, the newest two left out, each of
// fire_trail2_size (fire_trail2_decay 1.0), as bright as the piece up to explosion_trail_intensity, and not at all
// below alpha_threshold.
constexpr int kPieceTrailEvery = 8, kPieceTrailUpdate = 2, kPieceTrailSkip = 2, kPieceTrailBright = 128;
constexpr int kPieceTrailMin = 20;
constexpr float kPieceTrailSize = 50;
// The projectile of the infector (0x4a14e0, 0x4a1780): balls on a circle of 30 about its way, 25 over it, each with the
// model effect/bullet and a glow of infector_glow_size at infector_glow_alpha, infector_glow_displacement ahead, and a
// trail of 8 places of fire_trail3_size, of which the newest is left out. Its height is that of the shot
// (combat.cpp), and it lights the robots about it (255, 180, 0).
constexpr float kOrbSize = 30, kOrbRadius = 30, kOrbUp = 25, kOrbAhead = 10;
constexpr int kOrbTurn = 14, kOrbApart = 85, kOrbAlpha = 128, kOrbTrailSkip = 1;
constexpr float kOrbTrailSize = 30, kOrbRange2 = 1200.0f * 1200, kOrbInner2 = 100.0f * 100;
// The beams of the boosted laser (rr_soft.exe 0x490d80, adjust.ini long_laser_*): from under the top of the head, ahead
// and to its side, growing by long_laser_len_add a tick to the height aimed at; once there the far end trembles. Each
// is effect/laser, half of 50 wide, facing the camera, running along it. At its end smoke1, and blue light at both
// ends.
constexpr float kBeamAhead = 35, kBeamSide = 68, kBeamUnder = 75, kBeamGrows = 0.2f, kBeamTremble = 15;
constexpr float kBeamHalf = 25, kBeamTexture = 0.001f, kBeamScroll = 0.375f;
constexpr float kBeamSmoke = 50 * kReach, kBeamSmokeUp = 100 + 70, kBeamSmokeBack = 0.01f;
constexpr float kBeamLightUp = 100, kBeamRange2 = 2000000, kBeamInner2 = 0.5625f * kBeamRange2;
// The whirlwind (0x4a4a90, 0x4a4fb0): tornado_start_scale and _scale_add, tornado_rotate_speed, the offset of its
// model (0x40ec62), tornado_flash_color, tornado_light_range and the share of it that is at full strength.
constexpr float kWhirlStart = 0.1f, kWhirlGrows = 0.03f, kWhirlLevel = 15, kWhirlOffX = 30, kWhirlOffY = -20;
constexpr int kWhirlTurn = 20;
constexpr float kWhirlRange = 1500, kWhirlInner = 0.0036f;
constexpr int kBurstFrameTicks = 3;
constexpr int kBoomTicks = 32;      // the light of an explosion: up to a half turn, explosion_speed 4 a tick
constexpr float kBoomRange = 1000;  // explosion_light_range
constexpr int kShardTicks = 48;
// The nitrogrenade (rr_soft.exe 0x4932d0; adjust.ini): nitrogrenade_load_scale, and of its cloud
// nitro_cloud_timeout, nitro_cloud_level (up), cloud_start_scale, cloud_scale_add, cloud_max_scale and
// cloud_alpha_scale.
constexpr float kNitroScale = 0.1f, kCloudUp = 20, kCloudStart = 0.1f, kCloudGrows = 0.04f;
constexpr int kCloudTicks = 20, kCloudShine = 7;
// A puddle: sixteen points around its middle, that far out per tick while it spreads (oil_scale, oil_max_frame), each
// wandering by oil_grow_scale.
constexpr int kRim = 16, kSpreadTicks = 20;
constexpr float kSpread = 14, kWander = 0.05f;
// buzzer_level over the weapon's ends (both ways), buzzer_width, buzzer_texture_len, buzzer_level_amplitude.
// adjust.ini: buzzer_level over the ends, half of buzzer_width, buzzer_texture_len * 0.002, buzzer_level_amplitude *
// buzzer_amplitude * 0.00625; the rest are constants of the code (rr_soft.exe 0x4a0250).
constexpr float kZapHeight = 60, kZapHalf = 50, kZapTexture = 0.0016f, kZapShake = 0.00625f, kZapJitter = 5.625f;
constexpr float kZapWobble = 30;
constexpr int kZapPieces = 5;
constexpr float kPulsarSize = 1.5f;  // pulsar_max_size (below pulsar_size_mult)
constexpr float kRocketRange2 = 1500.0f * 1500, kRocketInner2 = 100.0f * 100;  // as the original sets them
// The dust of a landing (rr_soft.exe 0x4f4cb0, 0x4f4da0; adjust.ini dust1_min_dist, dust1_max_dist, dust1_width,
// dust1_min_level, dust1_max_level): four quads rising outwards about the spot, along x and y whatever the heading.
constexpr float kDustNear = 20, kDustFar = 200, kDustHalf = 200, kDustLow = 5, kDustHigh = 50;
constexpr float kHopDustAhead = 20, kHopDustScale = 0.6f;  // kangaroo_center_disp, kangaroo_dust_scale
constexpr int kSoulDelay = 60, kSoulGrow = 14;             // soul_delay, ticks up to soul_max_scale
constexpr float kSoulStep = 0.3f, kSoulMax = 5, kSoulHeight = 100;

uint32_t grey(int level) {
    return static_cast<uint32_t>(std::min(std::max(level, 0), 255)) * 0x010101u;
}

// What an ORed sprite shows of its alpha: the software renderer takes it as a step of 15 (0x20100 in rr_soft.exe).
uint32_t ored(int alpha) {
    alpha = std::min(std::max(alpha, 0), 255);
    return grey((alpha >> 5 | (alpha >> 4 & 8)) * 17);
}

// The same pseudo random number for the same seed: what flickers must not differ between two pictures of one tick.
uint32_t noise(uint32_t seed) {
    seed = (seed ^ 61) * 0x27d4eb2du;
    return seed ^ (seed >> 15);
}

// Everything of the list a tick older, without what has reached `last`.
template <class List>
void age(List& list, int last) {
    for (auto& item : list) ++item.age;
    list.erase(std::remove_if(list.begin(), list.end(), [last](const auto& i) { return i.age >= last; }), list.end());
}

}  // namespace

void Mission::load_effects(const PakSet& paks) {
    const auto sprite = [&](const std::string& name) {
        const std::vector<uint8_t> text = paks.read(name + ".bmd");
        const std::string head(text.begin(), text.end());
        int width = 0, height = 0, count = 0, cell_width = 0, cell_height = 0;
        if (std::sscanf(head.c_str(), " width=%d height=%d frameNo=%d xSize=%d ySize=%d", &width, &height, &count,
                        &cell_width, &cell_height) != 5 ||
            cell_width <= 0 || cell_height <= 0 || width < cell_width || height < cell_height || count <= 0)
            throw std::runtime_error(name + ".bmd: no sprite");
        Sprite out{make_batch(renderer_, decode_3df(paks.read(name + ".3df"))), width / cell_width,
                   height / cell_height, count};
        // What the original draws as a sprite (0x460820) is ORed into the picture.
        out.batch.oring = true;
        return out;
    };
    fire_ = sprite("effect/bigjebut");
    smoke_ = sprite("effect/SMOKE1/smokea");
    spark_ = sprite("effect/spark");
    magnet_ = sprite("effect/magnet");
    glow_ = sprite("effect/glow");
    danger_ = sprite("effect/danger");
    constexpr const char* kShines[] = {"flara1a", "flara2a", "flara3a", "flara4a", "flara5a",
                                       "flara6a", "blast1",  "blast3",  "blast5",  "blast6"};
    for (size_t i = 0; i < shines_.size(); ++i) shines_[i] = sprite(std::string("effect/") + kShines[i]);
    const auto whole = [&](const std::string& name) {
        Sprite out{make_batch(renderer_, decode_3df(paks.read(name + ".3df")))};
        out.batch.adding = true;
        return out;
    };
    muzzle_ = whole("effect/gunfire/crossf01");
    // ponytail: added to the picture; rr_dx5.exe screens it (ONE, INVSRCCOLOR), a little darker over bright ground.
    flake_ = whole("effect/snow");
    flake_.columns = flake_.count = 4;
    drop_ = whole("effect/ice");
    splash_ = whole("effect/rain");
    splash_.columns = splash_.count = 4;
    bolt_ = whole("txt/laser1");
    long_beam_ = whole("effect/laser");
    long_beam_.batch.adding = false, long_beam_.batch.oring = true;
    beam_smoke_ = sprite("effect/smoke1");
    bullet_ = load_animated(paks, "effect/bullet", "effect/bullet.msa", 1.0f, 15);
    // Drawn like a glow, its texels lit by the grey of the corners (0x48aa80 with the light byte 0xc42f58 set).
    ribbon_ = whole("effect/bluetr");
    ribbon_.batch.adding = false, ribbon_.batch.oring = true;
    pulsar_ = whole("effect/pulsar");
    zap_ = whole("effect/buzzer");
    field_ = whole("effect/force");
    oil_ = whole("effect/oil");
    glue_ = whole("effect/glue");
    // The first animated texture the original registers, the smoke of AIR-SMOK (26 pictures from s1): the dust takes
    // every other one, a step a tick, the first step in the tick it lands (0x4f5290; `tris` on the oracle).
    for (size_t i = 0; i < dust_.size(); ++i) {
        dust_[i] = whole("elemtxt/dymek/s" + std::to_string(2 * i + 3));
        dust_[i].batch.adding = false, dust_[i].batch.oring = true;
    }
    // All three rockets draw this one at scale 1 (0x40df00; alien_rocket_scale is 1.0): the first frame of rocket.vue,
    // which frame 0 of the .msa is, the one put() is given. The rest of the frames would roll it and are not used.
    rocket_ = load_animated(paks, "effect/rocket", "effect/rocket.msa", 1.0f, 15);
    frost_ = whole("effect/ice");
    frost_.batch.adding = false;
    granat_ = load_animated(paks, "effect/granat", "effect/granat.msa", kNitroScale, 15);
    cloud_ = load_animated(paks, "effect/cl", "effect/cl.msa", 1.0f, 15);
    for (Scene::Batch& batch : cloud_.batches) batch = frost_.batch, batch.oring = true;
    // adjust.ini: eraser_load_scale
    comet_ = load_animated(paks, "effect/kometa05", "effect/kometa05.msa", 0.12f, 15);
    for (Scene::Batch& batch : comet_.batches) batch.oring = true;
    // The bonuses on the ground; adjust.ini: spd_bst_load_scale, booster_load_scale.
    shield_ = whole("effect/shield");
    aura_ = whole("effect/robot");
    aura_.batch.adding = false, aura_.batch.oring = true;
    speed_bonus_ = load_animated(paks, "effect/aliensp", "effect/aliensp.msa", 1.2f, 15);
    weapon_bonus_ = load_animated(paks, "effect/boost_4", "effect/boost_4.msa", 1.0f, 15);
    // adjust.ini: tornado_load_scale
    tornado_ = load_animated(paks, "effect/tornado", "effect/tornado.msa", 1.0f, 15);
    for (Scene::Batch& batch : tornado_.batches) batch.oring = true;
    // adjust.ini: chaingun_load_scale
    big_flash_ = load_part(paks, "effect/chaingun", "effect/chaingun.msa", 1.0f);
}

// Once after every tick of the world, behind announce().
void Mission::advance_effects() {
    if (!world_) return;
    const World& world = *world_;
    age(bursts_, fire_.count * kBurstFrameTicks);
    age(booms_, kBoomTicks);
    age(clouds_, kCloudTicks);
    if (snow_) {
        snow_->tick(camera_);
        if (snow_->gusted()) sound("wind");
    }
    if (rain_) {
        rain_->tick(camera_, world.grid());
        if (rain_->thunder()) sound(rain_->thunder() == 1 ? "thunder1" : "thunder2");
    }
    age(dusts_, static_cast<int>(dust_.size()));
    age(shards_, kShardTicks);
    advance_shards();
    advance_robot_effects(world);
    advance_trails(world);
    advance_bases(world);
    for (const Blast& blast : world.blasts()) burst(world, blast);
}

float Mission::jitter(float spread) {
    return (static_cast<float>(noise(++seed_) % 2001) / 1000 - 1) * spread;
}

void Mission::advance_shards() {
    for (size_t i = 0; i < shards_.size(); ++i) {
        Shard& s = shards_[i];
        s.x += s.dx, s.y += s.dy, s.z += s.dz;
        s.dz -= 1.5f;
        s.turn += s.spin;
        const float ground = height_at(s.x, s.y);
        if (s.trailed && !(s.age % kPieceTrailUpdate)) {
            std::rotate(s.places.rbegin(), s.places.rbegin() + 1, s.places.rend());
            // Its own noise: seed_ stays as it was, so that nothing else in the picture moves.
            s.places[0] = {s.x, s.y, s.z, static_cast<float>(noise(static_cast<uint32_t>(i * 31 + s.age * 977)) % 4)};
            for (std::array<float, 4>& place : s.places) place[2] += place[3];
        }
        if (s.z >= ground) continue;
        s.z = ground;
        if (std::fabs(s.dz) >= 1) sound_at("bounce", {s.x, s.y, s.z});  // 0x48cda4
        s.dz *= -0.4f;
        s.dx *= 0.6f, s.dy *= 0.6f, s.spin *= 0.6f;
        s.glow >>= 1;
    }
}

// The shaking of a nuke, the dust of a landing and the afterimages of the speed bonus.
void Mission::advance_robot_effects(const World& world) {
    const std::vector<Robot>& robots = world.robots();
    for (const Robot& r : robots)
        if (r.shot_at == world.ticks() && r.weapon == kNukeHead) shake_ = std::max(shake_, kNukeShake);
    for (const Robot& r : robots) {
        if (r.dead || r.dust_at != world.ticks()) continue;
        if (r.legs == kCubeLegs) {
            dusts_.push_back({r.x, r.y, stand(r), 1, 0});
        } else {
            const float turn = r.heading * kTurn;
            dusts_.push_back({r.x + kHopDustAhead * std::cos(turn), r.y + kHopDustAhead * std::sin(turn), stand(r),
                              kHopDustScale, 0});
        }
    }
    past_.resize(robots.size());
    for (size_t i = 0; i < robots.size(); ++i) {
        const Robot& r = robots[i];
        if (r.dead || !r.has(kSpeedBonus)) {
            past_[i].clear();
            continue;
        }
        past_[i].push_front(stance(world, r));
        if (past_[i].size() > 6) past_[i].pop_back();
    }
}

// The smoke behind the rockets: each takes up the place of its rocket, or once that is gone the last one again and
// leaves out one more (0x48a920). Every place rises by its own 0 to 3 a tick (0x48b910).
void Mission::take_up(Trail& trail, int ticks) {
    std::rotate(trail.at.rbegin(), trail.at.rbegin() + 1, trail.at.rend());
    // The balls of the infector take their own noise: seed_ stays as it was, so that nothing else moves.
    const uint32_t rise =
        trail.orb < 0 ? noise(++seed_) : noise(trail.shot * 131u + static_cast<uint32_t>(trail.orb * 17 + ticks));
    trail.at[0] = {trail.last[0], trail.last[1], trail.last[2], static_cast<float>(rise % 4)};
    for (std::array<float, 4>& place : trail.at) place[2] += place[3];
}

// The ribbons: a new place with every second one taken up, the newest kept up to date in between (0x48aa10), for the
// heat guided rocket one a tick, for the eraser one a step. Without its projectile a ribbon takes up the last place
// again every tick and hides one more of the newest (0x48b5a0).
void Mission::push(Ribbon& ribbon, const std::array<float, 3>& place) {
    const int count = static_cast<int>(ribbon.at.size());
    if (!(ribbon.pushed++ & 1)) ribbon.head = (ribbon.head + count - 1) % count;
    ribbon.at[ribbon.head] = ribbon.last = place;
}

void Mission::advance_trails(const World& world) {
    std::vector<uint32_t> flying;
    for (const Shot& shot : world.spent()) follow_eraser(world, shot, flying);
    for (const Shot& shot : world.shots()) {
        follow_eraser(world, shot, flying);
        if (shot.delay == 0 && shot.weapon == kInfector) follow_orbs(world, shot, flying);
        if (shot.delay > 0 || (shot.weapon != kRockets && shot.weapon != kHoming)) continue;
        follow_rocket(world, shot, flying);
    }
    for (Trail& trail : trails_) {
        if (std::find(flying.begin(), flying.end(), trail.shot) != flying.end()) continue;
        ++trail.skip;
        take_up(trail, world.ticks());
    }
    trails_.erase(std::remove_if(trails_.begin(), trails_.end(),
                                 [](const Trail& t) { return t.skip >= static_cast<int>(t.at.size()); }),
                  trails_.end());
    for (Ribbon& ribbon : ribbons_) {
        if (std::find(flying.begin(), flying.end(), ribbon.shot) != flying.end()) continue;
        if (!(ribbon.pushed & 1)) ++ribbon.skip;
        push(ribbon, ribbon.last);
    }
    ribbons_.erase(std::remove_if(ribbons_.begin(), ribbons_.end(),
                                  [](const Ribbon& r) { return r.skip >= static_cast<int>(r.at.size()); }),
                   ribbons_.end());
}

// The ribbon of a projectile of the eraser, a place for every step it has taken.
void Mission::follow_eraser(const World& world, const Shot& shot, std::vector<uint32_t>& flying) {
    const float step = std::hypot(shot.dx, shot.dy);
    if (shot.weapon != kEraser || step <= 0) return;
    flying.push_back(shot.id);
    const int steps = static_cast<int>(std::lrint(shot.flown / step));
    if (steps == 0) return;
    const float length = std::max(shot.length, 1.0f);
    auto ribbon = std::find_if(ribbons_.begin(), ribbons_.end(), [&](const Ribbon& r) { return r.shot == shot.id; });
    if (ribbon == ribbons_.end()) {
        ribbon = ribbons_.insert(ribbons_.end(), {shot.id, {}, kEraserWidth, kEraserFade, {}});
        ribbon->from = under_top(world.robots()[shot.from], kEraserLow);
        ribbon->to = stand(shot.from_x + shot.dx / step * length, shot.from_y + shot.dy / step * length);
    }
    while (ribbon->steps < steps) {
        const EraserPlace at = eraser_place(shot, step * static_cast<float>(++ribbon->steps), ribbon->from, ribbon->to);
        // All places of a new ribbon lie on the projectile itself (0x48a950).
        if (ribbon->at.empty()) ribbon->at.assign(kEraserPlaces, at.projectile);
        push(*ribbon, at.ribbon);
        ribbon->head_height = at.projectile[2];
    }
}

// The trails of the balls of a projectile of the infector.
void Mission::follow_orbs(const World& world, const Shot& shot, std::vector<uint32_t>& flying) {
    flying.push_back(shot.id);
    const std::vector<std::array<float, 3>> balls = orbs(shot);
    for (int k = 0; k < static_cast<int>(balls.size()); ++k) {
        auto trail = std::find_if(trails_.begin(), trails_.end(),
                                  [&](const Trail& t) { return t.shot == shot.id && t.orb == k; });
        if (trail == trails_.end()) {
            Trail fresh{shot.id, {}, {}, kOrbTrailSkip, k};
            fresh.at.assign(kTrailPlaces, {balls[k][0], balls[k][1], balls[k][2], 0});
            trail = trails_.insert(trails_.end(), fresh);
        }
        trail->last = balls[k];
        take_up(*trail, world.ticks());
    }
}

// The ribbon behind a heat guided rocket, the smoke behind the others.
void Mission::follow_rocket(const World& world, const Shot& shot, std::vector<uint32_t>& flying) {
    const float z = flight(world.robots()[shot.from], shot.weapon, shot.age);
    flying.push_back(shot.id);
    if (shot.weapon == kHoming) {
        const float way = std::max(1e-3f, std::hypot(shot.dx, shot.dy));
        const float x = shot.x - kRibbonBehind * shot.dx / way, y = shot.y - kRibbonBehind * shot.dy / way;
        const float up = z + kTrailUp, turn = (frames_ & 15) * 16 * kTurn;
        auto ribbon =
            std::find_if(ribbons_.begin(), ribbons_.end(), [&](const Ribbon& r) { return r.shot == shot.id; });
        if (ribbon == ribbons_.end()) {
            ribbon = ribbons_.insert(ribbons_.end(), {shot.id, {}, kRibbonWidth, kRibbonFade, {}});
            ribbon->at.assign(kRibbonPlaces, {x, y, up});
        }
        push(*ribbon, {x + kRibbonSwing * std::cos(turn), y + kRibbonSwing * std::sin(turn), up});
        return;
    }
    auto trail = std::find_if(trails_.begin(), trails_.end(), [&](const Trail& t) { return t.shot == shot.id; });
    if (trail == trails_.end()) {
        const bool alien = shot.alien == 1;
        Trail fresh{shot.id, {}, {shot.x - shot.dx, shot.y - shot.dy, z + kTrailUp}, kTrailSkip, -1, alien};
        fresh.at.assign(alien ? kAlienTrailPlaces : kTrailPlaces, {fresh.last[0], fresh.last[1], fresh.last[2], 0});
        trail = trails_.insert(trails_.end(), fresh);
    }
    if (trail->alien && shot.age % kAlienTrailEvery != 0) return;
    trail->last = {shot.x, shot.y, z + kTrailUp};
    take_up(*trail, world.ticks());
}

// A base that loses a stage sends out its rings (world.waves()) with a bang and shakes the camera; one that falls bangs
// twice and goes up in fire (rr_soft.exe 0x41e23c). The player hears of his own.
void Mission::advance_bases(const World& world) {
    for (int i = 0; i < kPlayers; ++i) {
        const MainBase& b = world.base(i);
        if (b.stages >= shown_stages_[i]) continue;
        shown_stages_[i] = b.stages;
        const float x = b.at.x * 200.0f + 100, y = b.at.y * 200.0f + 100;  // 200 to a cell
        sound_at("expl_bas", {x, y, stand(x, y)});
        if (i == world.human()) say(lang_text(lang_, b.standing ? 16 : 17));
        if (b.standing) {
            shake_ = kShakePictures;
            continue;
        }
        sound_at("expl_bas", {x, y, stand(x, y)});
        const float up = stand(x, y) - kRobotOver + kBurstHeight + kBurstLift;  // 0x48c2c0
        for (int n = 0; n < kBursts; ++n)
            bursts_.push_back({x + jitter(kRuinSpread), y + jitter(kRuinSpread), up,
                               -static_cast<int>(noise(++seed_) % (kBurstDelay / 2))});
        booms_.push_back({x, y, stand(x, y) + 60, 0});
    }
}

// The fire, sound and pieces of what the world reports as burst in this tick.
void Mission::burst(const World& world, const Blast& blast) {
    if (blast.sound) {
        if (blast.cloud) clouds_.push_back({blast.x, blast.y, kCloudUp - blast.z, 0});
        sound_at(blast.sound, {blast.x, blast.y, (blast.cloud ? -blast.z : stand(blast.x, blast.y)) + blast.up});
        return;
    }
    if (blast.nuke) return burst_nuke(world, blast);
    const std::vector<Robot>& robots = world.robots();
    const auto level = [&](int weapon) { return burst_level(robots[blast.robot], blast, weapon); };
    // A base stands on the ground, not as high as a robot.
    const float ground = stand(blast.x, blast.y) - kRobotOver;
    if (blast.weapon == kHoming) {
        // Over the rocket where it runs out, at a fixed height where it hits a robot (rr_soft.exe 0x47d540).
        const float z = blast.hit ? 0 : level(kHoming);
        bursts_.push_back({blast.x, blast.y, z + kHomingBurst + kBurstLift, 0});
        return;
    }
    if (blast.ground) {
        // rocket_explosion_displacement: up to 65 to the side (rr_soft.exe 0x489e00), over the ground under the eraser
        // or over a rocket of the launcher.
        const float x = blast.x + jitter(65.5f), y = blast.y + jitter(65.5f);
        // The eraser comes down at the height of what it was aimed at.
        const float z = (blast.robot == Blast::kNobody ? stand(x, y) : level(kRockets)) + kBurstLift;
        bursts_.push_back({x, y, z, 0});
        return;
    }
    if (blast.field) {
        // Ten draws of one in thirty, up to 100 beside the base (rr_soft.exe 0x4a315c).
        for (int n = 0; n < kBursts; ++n)
            if (noise(++seed_) % 30 == 0)
                bursts_.push_back({blast.x + jitter(kHitSpread), blast.y + jitter(kHitSpread),
                                   ground + kBurstLift + static_cast<float>(noise(++seed_) % 30), 0});
        return;
    }
    if (blast.base) {
        const float z = (blast.robot == Blast::kNobody ? ground : level(robots[blast.robot].weapon)) + kBurstLift;
        bursts_.push_back({blast.x, blast.y, z, 0});
        return;
    }
    if (blast.placed) {
        bursts_.push_back({blast.x, blast.y, kBurstLift - blast.z, 0});
        return;
    }
    burst_on_robot(robots[blast.robot], blast);
}

// Where a projectile is when it bursts, asked of the robot that fired it.
float Mission::burst_level(const Robot& bearer, const Blast& blast, int weapon) const {
    if (weapon == kHolo) return stand(blast.x, blast.y) + kWhirlLevel;
    // A heat guided rocket that runs out has long reached the height it makes for.
    if (weapon == kRockets || weapon == kPulse || weapon == kHoming) return flight(bearer, weapon, 1000);
    return pose(bearer).second;
}

// What bursts on or of a robot: an infection, a hit, a shot on an obstacle, or the robot itself.
void Mission::burst_on_robot(const Robot& robot, const Blast& blast) {
    if (blast.ill) sound_at("infect1", place_in_world(robot));
    if (blast.thrown) {  // where the robot is, 0x497080
        bursts_.push_back({blast.x, blast.y, stand(robot) + kBurstLift, 0});
        return;
    }
    if (blast.ill) {
        bursts_.push_back({blast.x, blast.y, kInfectorBurst + kBurstLift + blast.z, 0});
        return;
    }
    if (blast.hit) {
        bursts_.push_back(
            {blast.x + jitter(kHitSpread), blast.y + jitter(kHitSpread), pose(robot).second + kBurstLift, 0});
        return;
    }
    if (!blast.death) {
        // on an obstacle (0x489f50)
        bursts_.push_back({blast.x, blast.y, burst_level(robot, blast, blast.weapon) + kBurstLift, 0});
        return;
    }
    blow_up(robot, blast);
}

void Mission::burst_nuke(const World& world, const Blast& blast) {
    // Its own noise: seed_ stays as it was, so that nothing else in the picture moves.
    // A bomb has no bearer to measure from: it goes off on level 0.
    const float from = blast.robot == Blast::kNobody ? 0 : pose(world.robots()[blast.robot]).second;
    if (blast.robot == Blast::kNobody) sound_at("nuke", {blast.x, blast.y, 0});  // 0x49d2b4
    const float z = from + kNukeBurstLift + kBurstLift;
    uint32_t n = static_cast<uint32_t>(world.ticks() * 977 + static_cast<int>(blast.x));
    for (int i = 0; i < kNukeBursts; ++i) {
        const float turn = static_cast<float>(noise(n++) % 256) * kTurn;
        const float reach = static_cast<float>(noise(n++) % kNukeBurstRange);
        bursts_.push_back({blast.x + reach * std::cos(turn), blast.y + reach * std::sin(turn), z,
                           -static_cast<int>(noise(n++) % kNukeBurstDelay)});
    }
}

// A robot is destroyed: fire, and legs and weapon fall apart into the objects of their meshes.
// ponytail: speed and gravity are chosen by eye, and the parts trail no fire as in the original.
void Mission::blow_up(const Robot& robot, const Blast& blast) {
    sound_at("expl_big", place_in_world(robot));  // 0x43c42b
    for (int i = 0; i < kBursts; ++i)             // 0x48c4e4
        bursts_.push_back({blast.x + jitter(kBurstSpread), blast.y + jitter(kBurstSpread),
                           stand(robot) + kBurstHeight + kBurstLift, -static_cast<int>(noise(++seed_) % kBurstDelay)});
    booms_.push_back({blast.x, blast.y, stand(blast.x, blast.y) + 60, 0});

    const auto [frame, height] = pose(robot);
    // The original numbers the objects of the weapon first, then those of the legs; every eighth trails smoke.
    const auto objects = [](const Animated& model) {
        int count = 0;
        for (const std::vector<int>& material : model.owner)
            for (int object : material) count = std::max(count, object + 1);
        return count;
    };
    const bool armed = robot.legs != kCubeLegs || robot.morph < kFolded;
    const float turn = (robot.heading + 128) * kTurn;
    const auto [legs, picture] = legs_of(robot);
    shatter(robot, legs->model, picture, {stand(robot), turn, armed ? objects(weapons_.at(robot.weapon).model) : 0});
    // A folded cube has no weapon to lose.
    if (armed) shatter(robot, weapons_.at(robot.weapon).model, 0, {height, turn + robot.turret * kTurn, 0});
}

// One picture of the model, turned and raised, broken into a shard for every object and material of it; the objects
// are numbered on from `first`.
void Mission::shatter(const Robot& robot, Animated& model, int picture, const Breakup& breakup) {
    const auto [z, turn, first] = breakup;
    const float c = std::cos(turn), s = std::sin(turn);
    std::map<std::pair<int, size_t>, std::vector<Scene::Point>> parts;
    const auto& skins = model.frames[picture % model.frames.size()];
    for (size_t m = 0; m < skins.size(); ++m)
        for (size_t i = 0; i < skins[m].size(); ++i) {
            Scene::Point p = skins[m][i];
            const float px = p.x, py = p.y;
            p.x = px * c - py * s, p.y = px * s + py * c, p.z += z;
            parts[{model.owner[m][i / 3], m}].push_back(p);
        }
    std::map<int, std::array<float, 3>> thrown;  // one throw for all materials of an object
    for (auto& [key, points] : parts) {
        std::array<float, 3> middle{};
        for (const Scene::Point& p : points) middle[0] += p.x, middle[1] += p.y, middle[2] += p.z;
        for (float& v : middle) v /= static_cast<float>(points.size());
        for (Scene::Point& p : points) p.x -= middle[0], p.y -= middle[1], p.z -= middle[2];
        auto found = thrown.find(key.first);
        if (found == thrown.end())
            found = thrown
                        .emplace(key.first, std::array<float, 3>{middle[0] * 0.12f + jitter(5),
                                                                 middle[1] * 0.12f + jitter(5), 12 + jitter(8)})
                        .first;
        const std::array<float, 3>& d = found->second;
        shards_.push_back({&model.batches[key.second], std::move(points), robot.x + middle[0], robot.y + middle[1],
                           middle[2], d[0], d[1], d[2], 0, d[0] * 0.03f, 0});
        Shard& piece = shards_.back();
        piece.trailed = (first + key.first) % kPieceTrailEvery == 0;
        piece.places.fill({piece.x, piece.y, piece.z, 0});
    }
}

Place Mission::soul_at(const Soul& soul) const {
    if (!world_) return {};
    const Robot& r = world_->robots()[soul.robot];
    const int on_the_way = std::max(0, soul.age - kSoulDelay - kSoulGrow);
    const float t = on_the_way / static_cast<float>(std::max(1, soul.ticks - kSoulDelay - kSoulGrow));
    return {r.x + (soul.to_x - r.x) * t, r.y + (soul.to_y - r.y) * t, kSoulHeight};
}

float Mission::seat_at(const std::vector<Robot>& robots, const Shot& shot, float x, float y) const {
    const Robot& aimed = robots[shot.chased >= 0 ? static_cast<size_t>(shot.chased) : shot.from];
    return stand(x, y) + pose(aimed).second - stand(aimed);
}

float Mission::under_top(const Robot& robot, float level) const {
    const Animated& weapon = weapons_.at(robot.weapon).model;
    return pose(robot).second + weapon.top[0] + weapon.lowest[0] - level;
}

float Mission::flight(const Robot& from, int weapon, int age) const {
    if (from.weapon == kAlienHead) return under_top(from, kAlienLevel);
    if (weapon == kPulse) return under_top(from, kPulsarLevel);
    if (weapon != kHoming) return under_top(from, kRocketLevel);
    const float start = under_top(from, kHeatLevel), off = start - kCruise;
    const int needed = static_cast<int>(std::ceil(std::max(std::fabs(off) - kCruiseNear, 0.0f) / kCruiseStep));
    return start - std::copysign(kCruiseStep * static_cast<float>(std::min(needed, kCruiseMoves * age)), off);
}

std::vector<std::array<float, 3>> Mission::orbs(const Shot& shot) const {
    const float height = kOrbUp - shot.z;
    // Across its way, mirrored for some of the ways (0x4a1194).
    const float way = std::max(1e-3f, std::hypot(shot.dx, shot.dy)), flip = shot.dx + shot.dy < 0 ? -1.0f : 1.0f;
    const float sx = flip * shot.dy / way, sy = -flip * shot.dx / way;
    std::vector<std::array<float, 3>> out;
    for (int k = 0; k < (shot.side > 1 ? 1 : 3); ++k) {
        const float a = ((shot.heading * kOrbTurn * shot.age - kOrbApart * k) & 255) * kTurn;
        const float out_by = kOrbRadius * std::sin(a);
        out.push_back({shot.x + sx * out_by, shot.y + sy * out_by, height - kOrbRadius * std::cos(a)});
    }
    return out;
}

// What lights the ground: every rocket and bolt in flight, and every force field.
std::vector<Flash> Mission::flashes() const {
    std::vector<Flash> out;
    if (rain_ && rain_->flash()) out.push_back({0, 0, rain_->ground_flash(), true});
    if (!world_) return out;
    for (const Shot& shot : world_->shots()) {
        // The buzzer lights no ground: rr_soft.exe loads buzzer_light_* and never reads them.
        if (shot.delay > 0 || shot.weapon == kBuzzer || shot.weapon == kOiler || shot.weapon == kNitro) continue;
        if (shot.weapon == kInfector) {
            out.push_back({shot.x, shot.y, 0xFFB400u});  // 0x4a1710
            continue;
        }
        if (shot.weapon == kHolo) {
            const uint32_t part = static_cast<uint32_t>(255 * std::min(kWhirlStart + kWhirlGrows * shot.age, 1.0f));
            out.push_back({shot.x, shot.y, part << 16 | part / 2 << 8 | part});
            continue;
        }
        // A rocket of the launcher flashes yellow, one in four red (ponytail: by its number, the original draws it at
        // random), the heat guided one blue (guided_rocket_flash_color). Both light the ground behind themselves.
        const bool blue = shot.weapon == kHoming || (shot.walls && shot.weapon != kPulse);  // pulsar: yellow
        // The eraser: eraser_flash_color (0x4a2600).
        const uint32_t rocket = shot.weapon == kEraser ? 0xFFFFFFu
                                : shot.alien == 1      ? 0xFF8000u
                                : shot.id % 4 == 0     ? 0xFF0000u
                                                       : 0xFFFF00u;
        const float way = std::hypot(shot.dx, shot.dy);
        const float behind = (shot.weapon == kRockets || shot.weapon == kHoming) && way > 0 ? kFlashBehind / way : 0;
        out.push_back({shot.x - behind * shot.dx, shot.y - behind * shot.dy,
                       blue         ? 0x0000FFu
                       : shot.walls ? 0xFFFF00u
                                    : rocket});
    }
    // A force field lights the ground blue at its middle (force_field_light_color, rr_soft.exe 0x4a39a0).
    // ponytail: it reaches as far as the light of a shot, force_field_light_range is not applied.
    for (const Field f : world_->fields()) {
        const Robot &a = world_->robots()[f.owner], &b = world_->robots()[f.partner];
        out.push_back({(a.x + b.x) / 2, (a.y + b.y) / 2, 0x0000FFu});
    }
    return out;
}

// What lights the robots from a side: rockets and explosions.
std::vector<Lamp> Mission::lamps() const {
    std::vector<Lamp> out;
    if (!world_) return out;
    for (const Shot& shot : world_->shots()) {
        if (shot.weapon == kHolo) {
            const float range = kWhirlRange * std::min(kWhirlStart + kWhirlGrows * shot.age, 1.0f);
            out.push_back({shot.x, shot.y, stand(shot.x, shot.y) + kWhirlLevel, 255, 128, 255, range * range,
                           range * range * kWhirlInner});
            continue;
        }
        // Blue at both ends of a beam, one pair for each of the two (0x4909a0).
        if (shot.beam) {
            const Robot& r = world_->robots()[shot.from];
            for (const std::array<float, 3> at :
                 {std::array<float, 3>{r.x, r.y, stand(r)},
                  std::array<float, 3>{shot.x, shot.y, seat_at(world_->robots(), shot, shot.x, shot.y)}})
                out.push_back({at[0], at[1], at[2] + kBeamLightUp, 0, 0, 255, kBeamRange2, kBeamInner2});
            continue;
        }
        if (shot.delay == 0 && shot.weapon == kInfector)
            out.push_back({shot.x, shot.y, orbs(shot)[0][2], 255, 180, 0, kOrbRange2, kOrbInner2});
        if (shot.walls || shot.delay > 0 || shot.weapon == kBuzzer || shot.weapon == kOiler || shot.weapon == kNitro ||
            shot.weapon == kInfector)
            continue;
        const float z = flight(world_->robots()[shot.from], shot.weapon, shot.age);
        // guided_rocket_light_color and guided_rocket_light_range for the heat guided one.
        if (shot.weapon == kHoming)
            out.push_back({shot.x, shot.y, z, 60, 60, 255, kHeatRange2, kHeatInner2});
        else
            out.push_back({shot.x, shot.y, z, 255, shot.alien == 1 ? 128.0f : 180.0f, 0, kRocketRange2, kRocketInner2});
    }
    for (const Spot& boom : booms_) {
        const float range = kBoomRange * std::sin(boom.age * 4 * kTurn);
        out.push_back({boom.x, boom.y, boom.z, 255, 255, 255, range * range, range * range});
    }
    const std::vector<Lamp> waves = wave_lamps();
    out.insert(out.end(), waves.begin(), waves.end());
    return out;
}

// mega_disturb_color, full within three quarters of its reach (0x49e870). The light of a disturber's or a nuke's ring
// has its own colour and fades with the ring (0x49e350, 0x49d230).
std::vector<Lamp> Mission::wave_lamps() const {
    std::vector<Lamp> out;
    if (!world_) return out;
    for (const Wave& wave : world_->waves()) {
        if (wave.delay > 0) continue;
        const float range = wave.scale * kWaveLight;
        const float alpha = wave.kind == Wave::kBase ? 1 : world_->left_of(wave);
        const auto part = [&](int shift) { return alpha * static_cast<float>(wave.colour >> shift & 255); };
        out.push_back(
            {wave.x, wave.y, wave.height, part(16), part(8), part(0), range * range, 0.5625f * range * range});
    }
    // Lightning lights the robots and the obstacles like a wave.
    if (rain_ && rain_->flash()) out.push_back(rain_->lamp());
    return out;
}

// rr_soft.exe 0x4eb660: green light over the middle of the cell, on the ground and on what stands about it.
void Mission::light_switches(std::vector<Flash>& floor, std::vector<Lamp>& lamps) const {
    if (!world_) return;
    for (const Glow& glow : world_->glows()) {
        const float shine = std::sin(glow.phase * kTurn);
        const long other = std::lrint(144 * shine), green = std::lrint(255 * shine);
        if (green <= 0) continue;
        float x = glow.at.x * kCell + kCell / 2, y = glow.at.y * kCell + kCell / 2;
        if (glow.piece >= 0) x += alien_places_[glow.piece][0], y += alien_places_[glow.piece][1];
        floor.push_back({x, y, static_cast<uint32_t>(other << 16 | green << 8 | other)});
        const float range2 = switch_.range * switch_.range;
        lamps.push_back({x, y, -switch_.level, 144 * shine, 255 * shine, 144 * shine, range2, 0.5625f * range2});
    }
}

// rr_soft.exe 0x4eb580: effect/sw-glow beside the middle of the cell, ORed into the picture at full strength as long
// as the glow shows at all: its alpha stays 255 while the light fades.
void Mission::draw_switches(const View& view) {
    if (!world_) return;
    for (const Glow& glow : world_->glows()) {
        if (std::lrint(255 * std::sin(glow.phase * kTurn)) <= 0) continue;
        const float x = glow.at.x * kCell + kCell / 2, y = glow.at.y * kCell + kCell / 2;
        Part& part = glow.piece < 0 ? switch_glow_ : alien_glows_[glow.piece];
        const std::array<float, 2> by = glow.piece < 0 ? std::array<float, 2>{} : alien_places_[glow.piece];
        put(part.model, 0, x + by[0] + switch_.dx, y + by[1] + switch_.dy, height_at(x, y) - switch_.level,
            switch_.turn * kTurn, 0xFFFFFF, true, camera_, view, nullptr, &part.glows[15]);
    }
}

// rr_soft.exe 0x513b70, 0x48e310: the laser shield of mission A16, the four sides and both diagonals of a square of
// four cells, each a beam at three heights: effect/pipe stretched to the length and ORed.
void Mission::draw_shield(const View& view) {
    if (!world_ || !world_->shield()) return;
    constexpr float kLeft = 9500, kRight = 10300, kTop = 10900, kBottom = 11700;
    constexpr float kLines[6][4] = {{kLeft, kTop, kRight, kTop},    {kLeft, kBottom, kRight, kBottom},
                                    {kLeft, kTop, kLeft, kBottom},  {kRight, kTop, kRight, kBottom},
                                    {kLeft, kTop, kRight, kBottom}, {kRight, kTop, kLeft, kBottom}};
    for (const auto& line : kLines) {
        const float dx = line[2] - line[0], dy = line[3] - line[1], length = std::hypot(dx, dy);
        const float floor = height_at(line[0], line[1]);
        for (const float level : beam_levels_) {
            for (size_t i = 0; i < beam_.batches.size(); ++i) {
                Scene::Batch& batch = beam_.batches[i];
                batch.points = beam_.frames[0][i];
                for (Scene::Point& p : batch.points) {
                    const float along = p.x * beam_stretch_ * length, across = p.y + beam_shift_;
                    p = {line[0] + (dx * along - dy * across) / length,
                         line[1] + (dy * along + dx * across) / length,
                         floor + level + p.z,
                         p.u,
                         p.v,
                         0xFFFFFF};
                }
                draw_batch(batch, camera_, view, true, renderer_);
            }
        }
    }
}

// rr_soft.exe 0x49ec50: a flat ring about the base, as wide as the reach of the wave, ORed into the picture and fading
// with it. The ground takes none of its light.
void Mission::draw_waves(const View& view) {
    if (!world_) return;
    for (const Wave& wave : world_->waves()) {
        if (wave.delay > 0) continue;
        const int alpha = static_cast<int>(std::nearbyint(255 * world_->left_of(wave)));
        const int level = alpha >> 5 | (alpha >> 4 & 8);  // of the palette, as for every glow with an alpha
        if (level == 0) continue;
        Scene::Batch& batch = wave_glows_[level];
        batch.points = wave_.frames[0][0];
        for (Scene::Point& p : batch.points)
            p = {wave.x + p.x * wave.scale, wave.y + p.y * wave.scale, wave.height, p.u, p.v};
        draw_batch(batch, camera_, view, true, renderer_);
    }
}

// rr_soft.exe 0x40b7c4: in each of those pictures the heading goes a step one way, the other or stays. It does not come
// back to where it was.
void Mission::shake_camera() {
    if (shake_ <= 0 || !shakes_) return;
    --shake_;
    const int way = static_cast<int>(noise(++seed_) % 3);
    const int heading = static_cast<int>(camera_.heading) + (way == 0 ? -kShake : way == 1 ? kShake : 0);
    camera_.heading = static_cast<float>(heading & 255);
}

// rr_soft.exe 0x4945c0: a fan on the ground that spreads in its first ticks and draws back in its last. Opaque, each
// corner lit grey, twice as bright as the ground (adjust.ini oil_light_mult 2).
void Mission::draw_puddles(const View& view) {
    if (!world_) return;
    for (const Puddle& p : world_->puddles()) {
        Sprite& sprite = p.strong ? glue_ : oil_;
        const float size = std::min({p.age, p.left, kSpreadTicks}) * kSpread;
        const uint32_t seed = static_cast<uint32_t>(p.x) * 73856093u ^ static_cast<uint32_t>(p.y) * 19349663u;
        const auto corner = [&](int k) {
            // The middle for k < 0.
            float far = 0, turn = 0;
            if (k >= 0) {
                float stretch = 1;
                for (int t = 0; t < std::min(p.age, kSpreadTicks); ++t)
                    stretch += kWander * std::cos((noise(seed + static_cast<uint32_t>(t * kRim + k)) & 255) * kTurn);
                far = size * stretch;
                turn = static_cast<float>(k % kRim) / kRim * 6.2831853f;
            }
            const float x = p.x + far * std::cos(turn), y = p.y + far * std::sin(turn);
            const float u = k < 0 ? 0.5f : 0.5f + 0.5f * std::cos(turn),
                        v = k < 0 ? 0.5f : 0.5f + 0.5f * std::sin(turn);
            const uint32_t light = light_at(x, y, 2, 0);
            const float grey = 0.59f * (light >> 16 & 255) + 0.3f * (light >> 8 & 255) + 0.11f * (light & 255);
            return Scene::Point{x, y, height_at(x, y) + 1, u, v, static_cast<uint32_t>(grey) * 0x010101u};
        };
        const Scene::Point middle = corner(-1);
        for (int k = 0; k < kRim; ++k)
            sprite.batch.points.insert(sprite.batch.points.end(), {middle, corner(k), corner(k + 1)});
    }
    for (Sprite* sprite : {&oil_, &glue_}) {
        draw_batch(sprite->batch, camera_, view, false, renderer_);
        sprite->batch.points.clear();
    }
}

void Mission::draw_dust(const View& view) {
    for (const Dust& d : dusts_) {
        const float s = d.scale, near = kDustNear * s, far = kDustFar * s, half = kDustHalf * s;
        // Each quad: its outer corners, raised, then its inner ones, just over the ground.
        // The original scales the first corner of the second quad twice.
        const float quads[4][4][2] = {
            {{-far, half}, {-far, -half}, {-near, -half}, {-near, half}},
            {{far * s, half * s}, {far, -half}, {near, -half}, {near, half}},
            {{-half, -far}, {half, -far}, {half, -near}, {-half, -near}},
            {{-half, far}, {half, far}, {half, near}, {-half, near}},
        };
        Sprite& sprite = dust_[d.age];
        for (const auto& quad : quads) {
            const auto corner = [&](int k) {
                const float u = k == 1 || k == 2 ? 1.0f : 0.0f, v = k < 2 ? 0.0f : 1.0f;
                return Scene::Point{d.x + quad[k][0], d.y + quad[k][1], d.z + (k < 2 ? kDustHigh * s : kDustLow), u, v,
                                    0xFFFFFF};
            };
            sprite.batch.points.insert(sprite.batch.points.end(),
                                       {corner(0), corner(1), corner(2), corner(0), corner(2), corner(3)});
        }
    }
    for (Sprite& sprite : dust_) {
        draw_batch(sprite.batch, camera_, view, true, renderer_);
        sprite.batch.points.clear();
    }
}

// What faces the camera: across and up the picture in world units, and the eye the glow of the weapon bonus is drawn
// towards.
struct Mission::Facing {
    std::array<float, 3> right, up, eye;

    static std::array<float, 3> times(const std::array<float, 3>& v, float f) { return {v[0] * f, v[1] * f, v[2] * f}; }

    // A picture of a sprite around a centre, across and high being its half axes.
    struct Panel {
        std::array<float, 3> at{}, across{}, high{};
        uint32_t light = 0;
        float inset = 0;
    };

    // A picture of a sprite that faces the camera.
    struct Board {
        std::array<float, 3> at{};
        float half = 0;
        uint32_t light = 0;
    };

    static void quad(Sprite& sprite, int frame, const Panel& panel) {
        // Plain references: clang-analyzer takes structured bindings captured by the lambda below as uninitialized.
        const std::array<float, 3>&at = panel.at, &across = panel.across, &high = panel.high;
        const float inset = panel.inset;
        const float u = static_cast<float>(frame % sprite.columns) / sprite.columns + inset;
        const int line = frame / sprite.columns;
        const float v = static_cast<float>(line) / sprite.rows + inset;
        const float wide = 1.0f / sprite.columns - 2 * inset, tall = 1.0f / sprite.rows - 2 * inset;
        const auto corner = [&](int x, int y) {
            return Scene::Point{at[0] + x * across[0] + y * high[0], at[1] + x * across[1] + y * high[1],
                                at[2] + x * across[2] + y * high[2], u + (x + 1) * 0.5f * wide,
                                v + (1 - y) * 0.5f * tall,           panel.light};
        };
        const Scene::Point a = corner(-1, 1), b = corner(1, 1), c = corner(1, -1), d = corner(-1, -1);
        sprite.batch.points.insert(sprite.batch.points.end(), {a, b, c, a, c, d});
    }

    void board(Sprite& sprite, int frame, const Board& place) const {
        // The original keeps a thousandth of the texture off every edge of a sprite (0x460404).
        quad(sprite, frame, {place.at, times(right, place.half), times(up, place.half), place.light, 0.001f});
    }
};

void Mission::draw_effects(const View& view) {
    if (!world_) return;
    const World& world = *world_;
    const float tilt = -camera_.pitch * kTurn, heading = camera_.heading * kTurn;
    const float ch = std::cos(heading), sh = std::sin(heading), ct = std::cos(tilt), st = std::sin(tilt);
    const float out = -camera_.z;
    const Facing facing{
        {ch, -sh, 0}, {-ct * sh, -ct * ch, st}, {camera_.x + out * st * sh, camera_.y + out * st * ch, out * ct}};

    draw_bonuses(world.grid(), view);
    draw_shards(view, facing);
    const std::vector<Robot>& robots = world.robots();
    for (size_t i = 0; i < robots.size(); ++i) {
        if (robots[i].dead) continue;
        draw_marks(facing, robots[i], i);
        draw_muzzles(view, robots[i], i);
    }
    draw_fields(world);
    // The cloud grows where the grenade burst, fading (rr_soft.exe 0x4932d0).
    for (const Cloud& c : clouds_)
        put(cloud_, c.age, c.x, c.y, c.z, 0, grey(std::min(255, (kCloudTicks - c.age) * kCloudShine)), true, camera_,
            view, nullptr, nullptr, std::min(kCloudStart + kCloudGrows * c.age, 1.0f));
    for (const Shot& shot : world.shots())
        if (shot.delay <= 0) draw_shot(world, view, facing, shot);
    draw_trails(facing);
    draw_ribbons(view);
    draw_fire(world, facing);
    draw_snow(facing);
    draw_rain(facing);
    draw_souls(world, view);

    const auto flush = [&](Sprite& sprite) {
        draw_batch(sprite.batch, camera_, view, false, renderer_);
        sprite.batch.points.clear();
    };
    for (Sprite* sprite :
         {&muzzle_, &spark_,  &magnet_, &glow_, &danger_, &bolt_,   &pulsar_, &zap_,   &ribbon_,    &smoke_,
          &fire_,   &shield_, &aura_,   &oil_,  &field_,  &splash_, &drop_,   &flake_, &long_beam_, &beam_smoke_})
        flush(*sprite);
    for (Sprite& sprite : shines_) flush(sprite);
}

// Three squares with an orange ring that rise and fall between the ground and a height (0x4395b0): around the defense
// bonus on the map (100) and around the robot that has taken it, up to the top of its weapon (0x43f6a4; the top is
// where 0x433cd0 has drawn the highest vertex).
void Mission::draw_rings(float x, float y, float high) {
    const float low = stand(x, y);
    for (int k = 0; k < 3; ++k) {
        const float swing = std::sin(((frames_ * 2 + k * 0x30) & 255) * kTurn);
        const float half = (1 - std::fabs(swing)) * 40 + 80;
        Facing::quad(shield_, 0,
                     {{x, y, (high + low) / 2 + (high - low) / 2 * swing}, {half, 0, 0}, {0, half, 0}, 0xFFFFFF});
    }
}

// The bonuses lying on the map (rr_soft.exe 0x471d60); the intelligence bonus has no picture.
void Mission::draw_bonuses(const Grid& grid, const View& view) {
    for (size_t i = 0; i < grid.flags.size(); ++i) {
        const int bonus = static_cast<int>((grid.flags[i] & kBonusMask) >> kBonusShift);
        if (bonus == 0) continue;
        const int cell = static_cast<int>(i), row = cell / grid.width;
        const float x = static_cast<float>(cell % grid.width * 200 + 100), y = static_cast<float>(row * 200 + 100);
        if (bonus == kSpeedBonus)
            put(speed_bonus_, 0, x, y, stand(x, y), (frames_ * 4 & 255) * kTurn, 0x808080, true, camera_, view);
        if (bonus == kWeaponBonus)
            put(weapon_bonus_, 0, x, y, stand(x, y), (frames_ & 255) * kTurn, 0xFFFFFF, true, camera_, view);
        if (bonus == kDefenseBonus) draw_rings(x, y, height_at(x, y) + 100);
    }
}

void Mission::draw_shards(const View& view, const Facing& facing) {
    for (const Shard& shard : shards_) {
        Scene::Batch& batch = *shard.batch;
        batch.points = shard.points;
        const float c = std::cos(shard.turn), s = std::sin(shard.turn);
        for (Scene::Point& p : batch.points) {
            const float px = p.x, py = p.y;
            p.x = shard.x + px * c - py * s;
            p.y = shard.y + px * s + py * c;
            p.z += shard.z;
            p.light = light_at(shard.x, shard.y, light_mult_, ambient_);
        }
        light_up(batch.points, lamps_, {shard.x, shard.y, shard.z});
        draw_batch(batch, camera_, view, false, renderer_);
        if (!shard.trailed || shard.glow <= kPieceTrailMin) continue;
        const uint32_t light = ored(std::min(shard.glow, kPieceTrailBright) * 2);
        for (size_t i = kPieceTrailSkip; i < shard.places.size(); ++i) {
            const std::array<float, 4>& at = shard.places[i];
            facing.board(smoke_, static_cast<int>(i) % smoke_.count,
                         {{at[0], at[1], at[2]}, kPieceTrailSize * kReach, light});
        }
    }
}

// What shows on and over a living robot: its bonuses, its illness, a mine on it and the spark of a hit.
void Mission::draw_marks(const Facing& facing, const Robot& r, size_t i) {
    if (r.has(kDefenseBonus)) draw_rings(r.x, r.y, pose(r).second + weapons_.at(r.weapon).model.top[0]);
    // The weapon bonus: a pulsing glow above the robot, drawn a part of the way to the eye (0x43f594; adjust.ini
    // robot_glow_pos 0.15, _level -70, _scale 160, _amplitude 15). A sprite of 0x460820 reaches 1000 / 640 of its
    // scale to each side.
    if (r.has(kWeaponBonus)) {
        const float part = 0.15f;
        const std::array<float, 3>& eye = facing.eye;
        facing.board(
            aura_, 0,
            {{r.x + (eye[0] - r.x) * part, r.y + (eye[1] - r.y) * part, (stand(r) + 70) * (1 - part) + eye[2] * part},
             (160 + 15 * std::sin((frames_ * 8 & 255) * kTurn)) * 1000 / 640,
             0xFFFFFF});
    }
    if (r.infected > 0)
        for (int k = 0; k < kIllSparks; ++k) {
            const uint32_t at = noise(static_cast<uint32_t>(frames_ * 97 + i * 31 + k));
            const float a = (at & 255) * kTurn, b = (at >> 8 & 255) * kTurn;
            // The magnet sprite, all twenty of the one picture of this tick (0x43e7c0).
            facing.board(magnet_, frames_ % magnet_.count,
                         {{r.x + kIllRadius * std::cos(a), r.y + kIllRadius * (std::cos(b) + std::sin(a)),
                           stand(r) + kIllHeight + kIllRadius * std::sin(b)},
                          kIllSize * kReach,
                          0xFFFFFF});
        }
    // The mine on a robot: two pulsing sprites over the top of it (0x439474), the glow as bright as the sign in
    // danger_glow_alpha parts of 256.
    if (r.mine > 0) {
        const float swing = std::sin((frames_ & 31) * 8 * kTurn);
        const int sign = static_cast<int>(std::lround(170 + 80 * swing)) & 255;
        const std::array<float, 3> top{r.x, r.y, pose(r).second + weapons_.at(r.weapon).model.top[0] + kMineHeight};
        facing.board(glow_, frames_ % glow_.count, {top, kMineGlow * kReach, ored(kMineGlowAlpha * sign >> 8)});
        facing.board(danger_, frames_ / 2 % danger_.count, {top, kMineSign * kReach, ored(sign)});
    }
    if (r.struck)
        facing.board(spark_, noise(static_cast<uint32_t>(frames_ + i)) % spark_.count,
                     {{r.x, r.y, stand(r) + kSparkHeight}, kSparkHalf, 0xFFFFFF});
}

// Every other picture, two muzzles with two crossed squares each, growing and fading with the shooting.
void Mission::draw_muzzles(const View& view, const Robot& r, size_t i) {
    if (r.fired < 0 || (frames_ & 1) == 0) return;
    // With the weapon bonus a flame of its own comes out of each on top (0x43e7c0, adjust.ini chaingun_big_*), ORed in
    // at the level of its alpha, which fades in and out over four ticks.
    if (r.has(kWeaponBonus)) {
        const int alpha = 128 >> (4 - std::min({r.fired, kFlashTicks - r.fired, 4}));
        const int level = alpha >> 5 | (alpha >> 4 & 8);
        const float aim = (r.heading + r.turret) * kTurn, ax = std::cos(aim), ay = std::sin(aim);
        if (level > 0)
            for (const float side : {-kBigSide, kBigSide})
                put(big_flash_.model, r.fired, r.x + kBigAhead * ax - side * ay, r.y + kBigAhead * ay + side * ax,
                    pose(r).second + kBigLevel, aim + 128 * kTurn, 0, true, camera_, view, nullptr,
                    &big_flash_.glows[level]);
    }
    const uint32_t flicker = noise(static_cast<uint32_t>(frames_ * 31 + i));
    const int n = std::min(r.fired, kFlashTicks - r.fired) - static_cast<int>(flicker & 1);
    const float size = kGunSize * std::min(n * 0.25f, 1.0f);
    if (size <= 0) return;
    const int strength = 128 >> (4 - std::min(std::min(n, kFlashTicks - n), 4));
    const float aim = (r.heading + r.turret) * kTurn, ax = std::cos(aim), ay = std::sin(aim);
    const float height = pose(r).second + kGunLevel;
    for (const float side : {-kGunSide, kGunSide}) {
        const std::array<float, 3> at{r.x + kGunAhead * ax - side * ay, r.y + kGunAhead * ay + side * ax, height};
        for (const float roll : {(flicker >> 1 & 255) * kTurn, (flicker >> 9 & 255) * kTurn}) {
            const float c = std::cos(roll), s = std::sin(roll), half = size / 2;
            Facing::quad(muzzle_, 0,
                         {at,
                          {-ay * c * half, ax * c * half, s * half},
                          {ay * s * half, -ax * s * half, c * half},
                          grey(strength)});
        }
    }
}

// rr_soft.exe 0x48e4f0: a force field is one upright quad between both robots, 70 to 150 above the weapon mount of
// each, its picture running along it.
void Mission::draw_fields(const World& world) {
    const std::vector<Robot>& robots = world.robots();
    const float scroll = std::fmod(world.ticks() * 0.03f, 1.0f);
    for (const Field f : world.fields()) {
        const Robot &a = robots[f.owner], &b = robots[f.partner];
        const float end = scroll + std::hypot(b.x - a.x, b.y - a.y) * 0.002f;
        const auto corner = [&](const Robot& r, float up, float along) {
            return Scene::Point{r.x, r.y, pose(r).second + up, along, up > 100 ? 0.0f : 1.0f, 0xFFFFFF};
        };
        const Scene::Point p = corner(a, 150, scroll), q = corner(b, 150, end), s = corner(b, 70, end),
                           t = corner(a, 70, scroll);
        field_.batch.points.insert(field_.batch.points.end(), {p, q, s, p, s, t});
    }
}

void Mission::draw_shot(const World& world, const View& view, const Facing& facing, const Shot& shot) {
    if (shot.weapon == kNitro) {
        put(granat_, shot.age, shot.x, shot.y, -shot.z, 0, 0xFFFFFF, false, camera_, view);
        return;
    }
    if (shot.weapon == kOiler) {
        // ponytail: a ball of the oil's texture, the original's model for it is not read.
        const float height = height_at(shot.x, shot.y) + world.depth(shot.x, shot.y) - shot.z;
        facing.board(oil_, 0, {{shot.x, shot.y, height}, 25, 0xFFFFFF});
        return;
    }
    if (shot.weapon == kBuzzer) return draw_zap(view, world.robots()[shot.from], shot);
    if (shot.beam) return draw_beam(view, facing, world.robots(), shot);
    if (shot.weapon == kEraser) return draw_comet(view, facing, shot);
    // The whirlwind: its model grows as it flies and spins.
    if (shot.weapon == kHolo) {
        const float turn = (kWhirlTurn * shot.age & 255) * kTurn, c = std::cos(turn), s = std::sin(turn);
        put(tornado_, frames_, shot.x + kWhirlOffX * c - kWhirlOffY * s, shot.y + kWhirlOffY * c + kWhirlOffX * s,
            stand(shot.x, shot.y) + kWhirlLevel, turn + 128 * kTurn, 0xFFFFFF, true, camera_, view, nullptr, nullptr,
            std::min(kWhirlStart + kWhirlGrows * shot.age, 1.0f));
        return;
    }
    if (shot.weapon == kInfector) return draw_orbs(view, facing, shot);
    draw_projectile(view, facing, world.robots(), shot);
}

// rr_soft.exe 0x4a0250: a ribbon of five pieces that faces the camera, from 60 over the weapon to 60 over the spot
// aimed at. That end wobbles, the joints between are thrown to both sides in turn, all anew with every picture, and it
// is half as wide in every second one.
void Mission::draw_zap(const View& view, const Robot& r, const Shot& shot) {
    const float quick = (frames_ & 15) * 16 * kTurn, slow = (frames_ & 63) * 4 * kTurn;
    const std::array<float, 3> from{r.x, r.y, pose(r).second + kZapHeight},
        to{shot.x + kZapWobble * std::cos(quick), shot.y + kZapWobble * std::sin(slow),
           stand(shot.x, shot.y) + kZapHeight - kZapWobble * std::sin(quick)};
    const int jolt = static_cast<int>(noise(static_cast<uint32_t>(frames_)) & 15) - 8;
    std::array<std::array<float, 3>, kZapPieces + 1> joint{from};
    for (int k = 1; k < kZapPieces; ++k) {
        const float t = static_cast<float>(k) / kZapPieces, side = (k % 2 ? 1 : -1) * jolt * kZapShake;
        joint[k] = {from[0] + (to[0] - from[0]) * t - (to[1] - from[1]) * side,
                    from[1] + (to[1] - from[1]) * t + (to[0] - from[0]) * side,
                    from[2] + (to[2] - from[2]) * t - jolt * kZapJitter};
    }
    joint[kZapPieces] = to;
    const std::array<float, 3> eye = ray_through(camera_, view, 0, 0).from;
    const float half = frames_ & 1 ? kZapHalf / 2 : kZapHalf;
    const float u = std::hypot(to[0] - from[0], to[1] - from[1], to[2] - from[2]) * kZapTexture;
    const float begin = frames_ & 1 ? 1.5f : 1.0f, top = frames_ & 2 ? 1.0f : 0.0f;
    const uint32_t light = grey(192 + static_cast<int>(63 * std::sin((frames_ * 64 & 255) * kTurn)));
    std::array<std::array<Scene::Point, 2>, kZapPieces + 1> edge{};
    for (int k = 0; k <= kZapPieces; ++k) {
        // Across the piece that begins here, the last joint across the last piece.
        const int piece = std::min(k, kZapPieces - 1);
        const std::array<float, 3>&a = joint[piece], &b = joint[piece + 1], &p = joint[k];
        const float sx = b[0] - a[0], sy = b[1] - a[1], sz = b[2] - a[2];
        const float ex = eye[0] - a[0], ey = eye[1] - a[1], ez = eye[2] - a[2];
        float x = sy * ez - sz * ey, y = sz * ex - sx * ez, z = sx * ey - sy * ex;
        const float wide = half / std::max(1e-3f, std::hypot(x, y, z));
        x *= wide, y *= wide, z *= wide;
        edge[k] = {Scene::Point{p[0] + x, p[1] + y, p[2] + z, begin + u * k, top, light},
                   Scene::Point{p[0] - x, p[1] - y, p[2] - z, begin + u * k, 1 - top, light}};
    }
    for (int k = 0; k < kZapPieces; ++k) {
        const Scene::Point a = edge[k][0], b = edge[k + 1][0], c = edge[k + 1][1], d = edge[k][1];
        zap_.batch.points.insert(zap_.batch.points.end(), {a, b, c, a, c, d});
    }
}

// The two beams of the boosted laser, from beside the head to the spot they burn, and the smoke there.
void Mission::draw_beam(const View& view, const Facing& facing, const std::vector<Robot>& robots, const Shot& shot) {
    const Robot& r = robots[shot.from];
    const float grown = std::min(kBeamGrows * shot.age, 1.0f);
    if (grown <= 0) return;
    const float aim = (r.heading + r.turret) * kTurn, ax = std::cos(aim), ay = std::sin(aim);
    const float side = kBeamSide * shot.side;
    const std::array<float, 3> from{r.x + kBeamAhead * ax - side * ay, r.y + kBeamAhead * ay + side * ax,
                                    pose(r).second + weapons_.at(r.weapon).model.top[0] - kBeamUnder},
        target{shot.x, shot.y, seat_at(robots, shot, shot.x, shot.y)};
    std::array<float, 3> to{};
    for (int k = 0; k < 3; ++k) to[k] = from[k] + (target[k] - from[k]) * grown;
    if (grown >= 1) {
        const float tremble = (frames_ & 15) * 16 * kTurn;
        to[0] += kBeamTremble * std::cos(tremble);
        to[1] += kBeamTremble * std::sin(tremble);
    }
    const std::array<float, 3> eye = ray_through(camera_, view, 0, 0).from;
    const float sx = to[0] - from[0], sy = to[1] - from[1], sz = to[2] - from[2];
    const float ex = eye[0] - from[0], ey = eye[1] - from[1], ez = eye[2] - from[2];
    float x = sy * ez - sz * ey, y = sz * ex - sx * ez, z = sx * ey - sy * ex;
    const float wide = kBeamHalf / std::max(1e-3f, std::hypot(x, y, z));
    x *= wide, y *= wide, z *= wide;
    const float begin = std::fmod(32 - (frames_ & 31) * kBeamScroll, 1.0f);
    const float end = begin + std::hypot(sx, sy, sz) * kBeamTexture;
    const Scene::Point a{from[0] + x, from[1] + y, from[2] + z, begin, 0, 0xFFFFFF},
        b{to[0] + x, to[1] + y, to[2] + z, end, 0, 0xFFFFFF}, c{to[0] - x, to[1] - y, to[2] - z, end, 1, 0xFFFFFF},
        d{from[0] - x, from[1] - y, from[2] - z, begin, 1, 0xFFFFFF};
    long_beam_.batch.points.insert(long_beam_.batch.points.end(), {a, b, c, a, c, d});
    if (grown >= 1) {
        std::array<float, 3> at{};
        for (int k = 0; k < 3; ++k) at[k] = target[k] + (from[k] - target[k]) * kBeamSmokeBack;
        at[2] += kBeamSmokeUp;
        facing.board(beam_smoke_, frames_ % beam_smoke_.count, {at, kBeamSmoke, 0xFFFFFF});
    }
}

// The eraser: its comet and the glow at the head (rr_soft.exe 0x4a1f70), the ribbon is drawn with the others.
void Mission::draw_comet(const View& view, const Facing& facing, const Shot& shot) {
    const auto ribbon =
        std::find_if(ribbons_.begin(), ribbons_.end(), [&](const Ribbon& r) { return r.shot == shot.id; });
    if (ribbon == ribbons_.end()) return;  // not a step taken yet
    const float way = std::max(1e-3f, std::hypot(shot.dx, shot.dy));
    const float ax = shot.dx / way, ay = shot.dy / way, height = ribbon->head_height;
    put(comet_, 0, shot.x, shot.y, height + comet_.lowest[0], std::atan2(ay, ax) + 64 * kTurn, grey(kEraserAlpha), true,
        camera_, view);
    facing.board(shines_[kEraserShines[shot.id % std::size(kEraserShines)]], 0,
                 {{shot.x + kEraserGlowAhead * ax + kEraserGlowSide * ay,
                   shot.y + kEraserGlowAhead * ay - kEraserGlowSide * ax, height + kEraserGlowUp},
                  kEraserGlow,
                  grey(kEraserAlpha)});
}

// The balls of the infector: the model and the glow just ahead of it, the trails are drawn with the others.
void Mission::draw_orbs(const View& view, const Facing& facing, const Shot& shot) {
    const float way = std::max(1e-3f, std::hypot(shot.dx, shot.dy));
    const float ax = shot.dx / way, ay = shot.dy / way;
    for (const std::array<float, 3>& at : orbs(shot)) {
        put(bullet_, 0, at[0], at[1], at[2], std::atan2(ay, ax) + 128 * kTurn, 0x808080, false, camera_, view);
        facing.board(glow_, 0,
                     {{at[0] + kOrbAhead * ax, at[1] + kOrbAhead * ay, at[2]}, kOrbSize * kReach, ored(kOrbAlpha)});
    }
}

// A pulse, a bolt of the laser or a rocket.
void Mission::draw_projectile(const View& view, const Facing& facing, const std::vector<Robot>& robots,
                              const Shot& shot) {
    const float length = std::hypot(shot.dx, shot.dy);
    if (length == 0) return;
    const float ax = shot.dx / length, ay = shot.dy / length;
    const float seat = pose(robots[shot.from]).second;
    if (shot.weapon == kPulse) {
        // A flat square at the height of the hips, its length swinging and its light rising over and over
        // (rr_soft.exe 0x4928a0).
        const float across = kPulsarSize * 100,
                    along = kPulsarSize * (100 + 40 * std::sin((frames_ * 16 & 255) * kTurn));
        Facing::quad(pulsar_, 0,
                     {{shot.x, shot.y, flight(robots[shot.from], kPulse, shot.age)},
                      {-ay * across, ax * across, 0},
                      {ax * along, ay * along, 0},
                      grey(128 + (frames_ * 8 & 127))});
        return;
    }
    if (shot.walls) {
        // A flat square along its way, its front lower than its back.
        Facing::quad(bolt_, 0,
                     {{shot.x, shot.y, seat + kLaserLevel},
                      {-ay * kLaserHalf, ax * kLaserHalf, 0},
                      {ax * kLaserHalf, ay * kLaserHalf, -kLaserSlope / 2},
                      0xFFFFFF});
        return;
    }
    const float height = flight(robots[shot.from], shot.weapon, shot.age);
    // put() takes the height of the lowest vertex.
    const float way = std::atan2(ay, ax) + shot.yaw * kTurn;
    put(rocket_, 0, shot.x, shot.y, height + kRocketUp + rocket_.lowest[0], way + 128 * kTurn,
        light_at(shot.x, shot.y, light_mult_, ambient_), false, camera_, view);
    if (shot.alien == 1) {
        facing.board(shines_[kAlienShine], 0,
                     {{shot.x - kAlienGlowBehind * std::cos(way), shot.y - kAlienGlowBehind * std::sin(way),
                       height + kAlienGlowUp},
                      kAlienGlow,
                      0xFFFFFF});
        return;
    }
    const bool heat = shot.weapon == kHoming;
    const int shine =
        heat ? kHeatShines[shot.id % std::size(kHeatShines)] : kRocketShines[shot.id % std::size(kRocketShines)];
    facing.board(shines_[shine], 0,
                 {{shot.x - kGlowBehind * ax, shot.y - kGlowBehind * ay, height + (heat ? kHeatGlowUp : kRocketGlowUp)},
                  heat ? kHeatGlow : kRocketGlow,
                  0xFFFFFF});
}

void Mission::draw_trails(const Facing& facing) {
    for (const Trail& trail : trails_) {
        if (trail.orb >= 0) {
            for (size_t i = static_cast<size_t>(trail.skip); i < trail.at.size(); ++i)
                facing.board(
                    smoke_, static_cast<int>(1 + 2 * i) % smoke_.count,
                    {{trail.at[i][0], trail.at[i][1], trail.at[i][2]}, kOrbTrailSize * kReach, ored(kOrbAlpha)});
            continue;
        }
        const bool alien = trail.alien && trail.skip == kTrailSkip;  // its rocket still flies
        const uint32_t light = alien ? ored(kAlienTrailAlpha) : 0xFFFFFF;
        float half = (alien ? kAlienTrailSize : kTrailSize) * kReach;
        for (size_t i = 0; i < trail.at.size(); ++i, half *= alien ? kAlienTrailShrink : kTrailShrink) {
            if (static_cast<int>(i) < trail.skip) continue;
            const std::array<float, 4>&a = trail.at[i - 1], &b = trail.at[i];
            const int frame = static_cast<int>(i) * 2;
            facing.board(smoke_, frame % smoke_.count,
                         {{(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2}, half, light});
            facing.board(smoke_, (frame + 1) % smoke_.count, {{b[0], b[1], b[2]}, half, light});
        }
    }
}

// The ribbons: a strip across the view, the whole texture on every piece, grey by the alpha of its places (0x48aa80:
// at most 14 of the 15 steps of light). The joints take the edge of the newer piece.
void Mission::draw_ribbons(const View& view) {
    const std::array<float, 3> eye = ray_through(camera_, view, 0, 0).from;
    for (const Ribbon& ribbon : ribbons_) {
        const int count = static_cast<int>(ribbon.at.size());
        std::vector<std::array<Scene::Point, 2>> edge(ribbon.at.size());
        const auto place = [&](int k) { return ribbon.at[(ribbon.head + k) % count]; };
        const auto joint = [&](int k, const std::array<float, 3>& across) {
            const std::array<float, 3> p = place(k);
            // The original is as wide across the picture as downwards, the view here is not. ponytail: right for a
            // ribbon that runs up or down the picture, 6 % narrow for one across.
            const float half =
                ribbon.width * std::pow(kRibbonNarrow, static_cast<float>(std::max(k, 1))) / 2 * view.tall;
            const float alpha = kRibbonAlpha * std::pow(ribbon.fade, static_cast<float>(k));
            const uint32_t light = grey(static_cast<int>(std::min(alpha / 17, 14.0f) * 17));
            for (int side = 0; side < 2; ++side) {
                const float f = side ? -half : half;
                edge[k][side] = {p[0] + f * across[0],     p[1] + f * across[1],
                                 p[2] + f * across[2],     0,
                                 static_cast<float>(side), light};
            }
        };
        for (int k = 0; k + 1 < count; ++k) {
            const std::array<float, 3> a = place(k), b = place(k + 1);
            const float sx = b[0] - a[0], sy = b[1] - a[1], sz = b[2] - a[2];
            const float ex = eye[0] - a[0], ey = eye[1] - a[1], ez = eye[2] - a[2];
            std::array<float, 3> across{sy * ez - sz * ey, sz * ex - sx * ez, sx * ey - sy * ex};
            const float length = std::hypot(across[0], across[1], across[2]);
            for (float& v : across) v = length > 0 ? v / length : 0;
            if (k == 0) joint(0, across);
            joint(k + 1, across);
            if (k < ribbon.skip) continue;
            Scene::Point newer = edge[k][0], far = edge[k + 1][0], far_side = edge[k + 1][1], side = edge[k][1];
            newer.u = side.u = 0;
            far.u = far_side.u = 1;
            ribbon_.batch.points.insert(ribbon_.batch.points.end(), {newer, far_side, side, newer, far, far_side});
        }
    }
}

// The fire balls, and the bombs of a nuke: a white ball (nuke_rain_ball_color, _alpha) with an orange tail
// (nuke_rain_trail_color), nuke_rain_start_scale 70, each place back nuke_rain_scale_mult 0.9 of it. ponytail: glows of
// the engine, the original draws its own ball and ribbon (0x49d0e0).
void Mission::draw_fire(const World& world, const Facing& facing) {
    for (const Spot& burst : bursts_)
        if (burst.age >= 0)
            facing.board(fire_, burst.age / kBurstFrameTicks, {{burst.x, burst.y, burst.z}, kBurstHalf, 0xFFFFFF});
    for (const Bomb& bomb : world.bombs()) {
        if (bomb.wait > 0) continue;
        float x = bomb.x, y = bomb.y, z = bomb.z, vz = bomb.vz, half = 70;
        facing.board(shines_[0], 0, {{x, y, z}, half, ored(128)});
        for (int i = 0; i < 12 && z >= 0; ++i) {
            vz += 1, x -= bomb.vx, y -= bomb.vy, z -= vz;
            half *= 0.9f;
            facing.board(shines_[0], 0, {{x, y, z}, half, 0xFF4000});
        }
    }
}

void Mission::draw_snow(const Facing& facing) {
    if (!snow_) return;
    const std::array<float, 3>&right = facing.right, &up = facing.up;
    for (const Flake& flake : snow_->flakes()) {
        // Turned in the plane of the picture (rr_dx5.exe 0x4f4da0).
        const float c = std::cos(flake.turn * kTurn) * snow_->half();
        const float s = std::sin(flake.turn * kTurn) * snow_->half();
        Facing::quad(flake_, flake.picture,
                     {{flake.x, flake.y, flake.z},
                      {right[0] * c + up[0] * s, right[1] * c + up[1] * s, right[2] * c + up[2] * s},
                      {up[0] * c - right[0] * s, up[1] * c - right[1] * s, up[2] * c - right[2] * s},
                      snow_->colour()});
    }
}

void Mission::draw_rain(const Facing& facing) {
    if (!rain_) return;
    const std::array<float, 3>&right = facing.right, &up = facing.up;
    const Raindrops& look = rain_->look();
    const View pixels = game_view(0, 0, 1);
    // A wedge from where the drop was a tick ago, black there, to two corners at its front (0x4f2fe0). The corners
    // take those of the texture in turn, as the vertex buffer of the original holds them.
    constexpr float kU[4] = {0, 1, 1, 0}, kV[4] = {0, 0, 1, 1};
    size_t next = 0;
    for (const Drop& d : rain_->drops()) {
        if (d.fresh) continue;
        const std::array<float, 3> front = project(camera_, pixels, d.x, d.y, d.z);
        const std::array<float, 3> back = project(camera_, pixels, d.x - d.vx, d.y - d.vy, d.z - d.vz);
        // As wide across the picture for a steep drop, up and down it for a flat one.
        const std::array<float, 3>& side = std::abs(front[1] - back[1]) <= std::abs(front[0] - back[0]) ? up : right;
        const float half = look.width * front[2] / pixels.lens();
        const auto corner = [&](float x, float y, float z, uint32_t light) {
            drop_.batch.points.push_back({x, y, z, kU[next % 4], kV[next % 4], light});
            ++next;
        };
        corner(d.x - d.vx, d.y - d.vy, d.z - d.vz, 0);
        for (const float s : {half, -half})
            corner(d.x + side[0] * s, d.y + side[1] * s, d.z + side[2] * s, look.drop_colour);
    }
    // A ring where it lands, its far edge shorter and nearer the middle than the near one (0x4f38a0).
    for (const Splash& splash : rain_->splashes()) {
        const float wide = splash.water ? look.water_splash : look.splash;
        const float top = wide * (1 - look.perspective * up[2]);
        const int picture = splash.age / 2;  // two ticks each
        const float u = static_cast<float>(picture) / splash_.columns;
        const auto corner = [&](float across, float high, float at_u, float at_v) {
            return Scene::Point{splash.x + right[0] * across + up[0] * high,
                                splash.y + right[1] * across + up[1] * high,
                                splash.z + right[2] * across + up[2] * high,
                                at_u,
                                at_v,
                                look.splash_colour};
        };
        const float next_u = u + 1.0f / splash_.columns;
        const Scene::Point a = corner(-top, top, u, 0), b = corner(top, top, next_u, 0),
                           c = corner(wide, -wide, next_u, 1), e = corner(-wide, -wide, u, 1);
        splash_.batch.points.insert(splash_.batch.points.end(), {a, b, c, a, c, e});
    }
}

// The souls on their way home: the two meshes of the robot, grey, added to the picture, grown and then shrinking.
void Mission::draw_souls(const World& world, const View& view) {
    for (const Soul& soul : world.souls()) draw_soul(world, soul, view);
}

void Mission::draw_soul(const World& world, const Soul& soul, const View& view) {
    const int grown = soul.age - kSoulDelay, under_way = grown - kSoulGrow;
    if (grown < 0) return;
    const float scale = under_way < 0 ? 1 + kSoulStep * grown : std::max(1.0f, kSoulMax - kSoulStep * under_way);
    const Robot& r = world.robots()[soul.robot];
    const Place at = soul_at(soul);
    const uint32_t light = grey(40 + static_cast<int>(10 * std::sin(frames_ * 16 * kTurn)));
    const float turn = (r.heading + 128) * kTurn;
    const auto [frame, height] = pose(r);
    const auto ghost = [&](Animated& model, int picture, float z, float angle) {
        const float c = std::cos(angle), s = std::sin(angle), wide = 0.8f * scale, tall = 0.3f * scale;
        const auto& skins = model.frames[picture % model.frames.size()];
        for (size_t m = 0; m < model.batches.size(); ++m) {
            Scene::Batch& batch = model.batches[m];
            batch.points = skins[m];
            for (Scene::Point& p : batch.points) {
                const float px = p.x * wide, py = p.y * wide;
                p.x = at.x + px * c - py * s;
                p.y = at.y + px * s + py * c;
                p.z = at.z + z + p.z * tall;
                p.light = light;
            }
            batch.adding = true;
            draw_batch(batch, camera_, view, false, renderer_);
            batch.adding = false;
        }
    };
    ghost(legs_.at(r.legs).model, frame, stand(r), turn);
    ghost(weapons_.at(r.weapon).model, 0, height, turn + r.turret * kTurn);
}

}  // namespace rr
