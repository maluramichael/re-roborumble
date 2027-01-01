// Sound without a device: what the mixer gives for which volume and panning, how a place in a mission sounds from the
// camera, which sound of a mission starts where, and which track of the CD belongs to what is on screen.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "assets/map.h"
#include "assets/pak.h"
#include "game/game.h"
#include "game/hearing.h"
#include "game/save.h"
#include "game/soundscape.h"
#include "game/speakers.h"
#include "platform/mixer.h"
#include "platform/music.h"
#include "re/file.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"
#include "tone_ogg.h"

using re::test::check;

namespace {

using Wav = std::shared_ptr<const std::vector<uint8_t>>;

// 8 bit mono at 100 Hz: `count` samples 64 above the middle, 16384 in 16 bits.
Wav plain_wav(char count) {
    const std::string header("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x64\0\0\0\x64\0\0\0\x01\0\x08\0data", 40);
    const std::string bytes = header + std::string({count, 0, 0, 0}) + std::string(static_cast<size_t>(count), '\xC0');
    return std::make_shared<const std::vector<uint8_t>>(bytes.begin(), bytes.end());
}

// Without the tracks an earlier run has left in it.
std::string music_folder(const char* name) {
    const std::string folder = rr::test::temp_folder(name);
    for (const char* place : {"/MUSIC/Track02.ogg", "/MUSIC/Track03.ogg", "/DATA/MUSIC/Track04.ogg"})
        rr::test::remove_file(folder + place);
    return folder;
}

// The first pair of the next `pairs`.
std::pair<int, int> next_pair(rr::Mixer& mixer, size_t pairs = 1) {
    std::vector<int16_t> out(pairs * 2);
    mixer.render(out.data(), pairs);
    return {out[0], out[1]};
}

bool about(double value, double wanted, double slack = 1) {
    return std::fabs(value - wanted) <= slack;
}

std::vector<rr::Cue> named(const std::vector<rr::Cue>& cues, const std::string& name) {
    std::vector<rr::Cue> out;
    std::copy_if(cues.begin(), cues.end(), std::back_inserter(out),
                 [&](const rr::Cue& cue) { return cue.name == "wav/" + name + ".wav"; });
    return out;
}

bool at(const rr::Cue& cue, float x, float y) {
    return cue.at && std::hypot(cue.at->x - x, cue.at->y - y) < 1;
}

// A mission with rules, its camera over a cell.
struct Field {
    explicit Field(const std::string& game_dir, int level)
        : paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir))),
          renderer(rr::make_soft_renderer(nullptr)),
          mission(paks, 0, level, *renderer) {}

    rr::World& world() { return *mission.world(); }
    // The frames until something of this name starts, with all that starts in that frame; empty after `most`.
    std::vector<rr::Cue> until(const std::string& name, int most) {
        for (int i = 0; i < most; ++i) {
            mission.frame({});
            const std::vector<rr::Cue> found = named(mission.take_sounds(), name);
            if (!found.empty()) return found;
        }
        return {};
    }

    rr::PakSet paks;
    std::unique_ptr<rr::Renderer> renderer;
    rr::Mission mission;
};

// A robot of the computer that attacks one of the human, `apart` cells away on free ground near the middle of the map.
// The human has a base, where the soul of his robot goes.
std::pair<size_t, size_t> duel(rr::World& world, int weapon, int apart) {
    const rr::Tile middle{world.grid().width / 2, world.grid().height / 2};
    const std::vector<size_t> attacker = rr::test::gather(world, 3, weapon, middle, 1);
    const std::vector<size_t> victim = rr::test::gather(world, 0, 0, {middle.x + apart, middle.y}, 1);
    if (attacker.empty() || victim.empty()) throw std::runtime_error("no room for a duel");
    world.attack(attacker[0], victim[0]);
    return {attacker[0], victim[0]};
}

}  // namespace

RE_TEST(sound_mixer_volume_and_panning) {
    rr::Mixer half(200, 0.5);
    check(half.play(plain_wav(4)) != 0, "a wave file");
    std::vector<int16_t> out(20);
    half.render(out.data(), 10);  // at twice the rate of the sample: four samples make eight pairs
    check(out[0] == 8192 && out[1] == 8192 && out[15] == 8192 && out[16] == 0 && out[19] == 0,
          "half of 64 * 256 on both sides for the length of the sample, then silence");

    rr::Mixer mixer(100);
    const rr::Mixer::Id id = mixer.play(plain_wav(100), -600, 0);
    auto [left, right] = next_pair(mixer);
    check(about(left, 16384 * std::pow(10, -0.3)) && left == right, "6 dB down: " + std::to_string(left));
    mixer.change(id, 0, -2000);
    std::tie(left, right) = next_pair(mixer);
    check(left == 16384 && about(right, 1638.4), "a negative panning takes from the right: " + std::to_string(right));
    mixer.change(id, 0, 2000);
    std::tie(left, right) = next_pair(mixer);
    check(right == 16384 && about(left, 1638.4), "a positive one from the left: " + std::to_string(left));
    mixer.change(id, rr::kSilent, 0);
    check(next_pair(mixer) == std::pair{0, 0} && mixer.playing(id), "silent, but it goes on");
    check(next_pair(mixer, 100).first == 0 && !mixer.playing(id), "until its end");

    const rr::Mixer::Id loop = mixer.play(plain_wav(4), 0, 0, true);
    next_pair(mixer, 1000);
    check(next_pair(mixer).first == 16384 && mixer.playing(loop), "what repeats goes on");
    mixer.stop(loop);
    check(next_pair(mixer).first == 0 && !mixer.playing(loop), "until it is stopped");

    mixer.film(*plain_wav(100));
    next_pair(mixer, 50);
    check(about(mixer.film_seconds(), 0.5, 0.01), "half a second of the film");
    mixer.film({});
    check(next_pair(mixer).first == 0, "an empty film sound stops the one before");

    for (int i = 0; i < 100; ++i) mixer.play(plain_wav(100));
    check(next_pair(mixer).first == 32767, "all together are turned down to full");
}

RE_TEST(sound_music_decodes_repeats_and_ends) {
    rr::MusicStream stream(rr::test::tone_ogg(), "tone");
    check(stream.rate() == 8000, "its rate");
    std::vector<int16_t> pairs(2 * 8000);
    const size_t length = stream.read(pairs.data(), 8000);
    check(length >= 1900 && length <= 2200, "a quarter of a second: " + std::to_string(length));
    const int peak = std::abs(*std::max_element(pairs.begin(), pairs.end()));
    check(peak > 10000, "with something to hear: " + std::to_string(peak));
    int crossings = 0;
    for (size_t i = 1; i < length; ++i) crossings += (pairs[i * 2] >= 0) != (pairs[i * 2 - 2] >= 0);
    check(about(crossings, length / 4.0, 20), "1000 Hz: " + std::to_string(crossings));

    const auto loudest = [](rr::Mixer& mixer, size_t count) {
        std::vector<int16_t> out(count * 2);
        mixer.render(out.data(), count);
        return static_cast<int>(*std::max_element(out.begin(), out.end()));
    };
    rr::Mixer mixer(16000);
    mixer.music(std::make_unique<rr::MusicStream>(rr::test::tone_ogg(), "tone"), false);
    const int full = loudest(mixer, 2000);
    mixer.music_gain(0.3);
    const int soft = loudest(mixer, 1500);
    check(full > 10000 && about(soft, 0.3 * full, 0.05 * full),
          "its volume is even: " + std::to_string(full) + " " + std::to_string(soft));
    loudest(mixer, 2000);
    check(!mixer.music_playing() && loudest(mixer, 100) == 0, "ends");
    mixer.music_gain(1);
    mixer.music(std::make_unique<rr::MusicStream>(rr::test::tone_ogg(), "tone"), true);
    loudest(mixer, 30000);
    check(mixer.music_playing() && loudest(mixer, 1000) > 10000, "or repeats");
    mixer.music(nullptr, false);
    check(!mixer.music_playing() && loudest(mixer, 100) == 0, "or is stopped");
}

RE_TEST(sound_music_mono_sounds_on_both_sides) {
    rr::MusicStream stream(rr::test::mono_tone_ogg(), "mono");
    std::vector<int16_t> pairs(2 * 20000);
    const size_t length = stream.read(pairs.data(), 20000);
    check(length == 11025, "half a second: " + std::to_string(length));
    bool same = true;
    for (size_t i = 0; i < length; ++i) same &= pairs[i * 2] == pairs[i * 2 + 1];
    check(same && *std::max_element(pairs.begin(), pairs.end()) > 1000, "left as right");
}

RE_TEST(sound_music_file_is_found) {
    const std::string folder = music_folder("rr-music-found");
    for (const char* name : {"/DATA", "/DATA/PAK", "/MUSIC"}) rr::test::make_folder(folder + name);
    check(rr::find_music(folder + "/DATA/PAK", 3).empty(), "none there");
    rr::test::write_file(folder + "/MUSIC/Track03.ogg", rr::test::tone_ogg());
    check(!rr::find_music(folder + "/DATA/PAK", 3).empty(), "beside DATA");
    check(rr::find_music(folder + "/DATA/PAK", 4).empty(), "another track is not");
    check(rr::open_music(rr::find_music(folder + "/DATA/PAK", 3))->rate() == 8000, "and it opens");
    rr::test::make_folder(folder + "/DATA/MUSIC");
    rr::test::write_file(folder + "/DATA/MUSIC/Track04.ogg", rr::test::tone_ogg());
    check(!rr::find_music(folder + "/DATA/PAK", 4).empty(), "in DATA, where the setup of GOG puts them");
}

// The music of GOG, decoded to the end: every sample as it was when the decoder came in.
RE_TEST_DATA(sound_music_tracks_decode_the_same) {
    struct Decoded {
        int track;
        size_t pairs;
        uint64_t sum;
    };
    const Decoded expected[] = {
        {2, 15390900, 1981379712787332932u},
        {3, 11064984, 8448539341911040876u},
        {4, 24356136, 16541741429735584256u},
        {5, 15367968, 7966567797270491635u},
        {6, 11303124, 14556323924420221812u},
        {7, 11855844, 6992017101635553452u},
        {8, 12642588, 2564202781592996515u},
        {9, 9460332, 939648060225366360u},
    };
    const std::string folder = rr::find_pak_folder(rr::test::path_of_argument(game_dir));
    std::vector<int16_t> out(2 * 4096);
    std::string wrong;
    for (const Decoded& track : expected) {
        const std::string path = rr::find_music(folder, track.track);
        if (path.empty()) continue;  // the CD has its music as audio tracks
        const std::unique_ptr<rr::MusicStream> stream = rr::open_music(path);
        size_t pairs = 0;
        uint64_t sum = 14695981039346656037u;  // FNV-1a
        while (const size_t got = stream->read(out.data(), out.size() / 2)) {
            pairs += got;
            for (size_t i = 0; i < got * 2; ++i) sum = (sum ^ static_cast<uint16_t>(out[i])) * 1099511628211u;
        }
        if (pairs != track.pairs || sum != track.sum)
            wrong += " {" + std::to_string(track.track) + ", " + std::to_string(pairs) + ", " + std::to_string(sum) + "u}";
    }
    check(wrong.empty(), "decoded differently:" + wrong);
}

// The numbers follow from the formulas of rr_soft.exe 0x51b1cc in docs/exploration.md.
RE_TEST(sound_places_from_the_camera) {
    rr::Camera ear{};
    ear.x = 5000, ear.y = 5000, ear.z = -1000;
    check(rr::loudness_at(ear, {5000, 5000, 1000}).volume == 0, "full volume at the ear");
    const auto near_by = rr::loudness_at(ear, {5000, 5000, 0});
    check(near_by.volume == 0 && near_by.pan == 0, "and right below it, in the middle: 200 - 180 is above full");
    check(rr::loudness_at(ear, {8000, 5000, 0}).volume == 200 - 1800, "3000 to the side");
    check(rr::loudness_at(ear, {5000, 9000, 0}).volume == 200 - 3060, "4000 ahead");
    check(rr::loudness_at(ear, {99999, 5000, 0}).volume == -10000, "never below silence");
    const int right = rr::loudness_at(ear, {6000, 5000, 0}).pan, left = rr::loudness_at(ear, {4000, 5000, 0}).pan;
    check(right == static_cast<int>(std::nearbyint(-5000 / std::sqrt(2.0))) && left == -right,
          "as far to the right as down: louder on the left, as in the original: " + std::to_string(right));
    ear.heading = 128;
    check(about(rr::loudness_at(ear, {6000, 5000, 0}).pan, left), "turned round it is on the other side");

    check(rr::effects_volume(100) == -1 && rr::effects_volume(95) == -1 && rr::effects_volume(30) == -512 &&
              rr::effects_volume(0) == -8192,
          "the volume of the effects in steps that double");
}

// What repeats at regular times: the first start and the time between two.
RE_TEST(sound_speakers_keep_their_time) {
    const rr::Speaker air{"air-in", {}, -1200, 25, 100};
    std::vector<int> starts;
    for (int tick = 0; tick < 300; ++tick)
        if (air.due(tick)) starts.push_back(tick);
    check(starts == std::vector<int>{75, 175, 275}, "at 100 - 25, then every 100");
    const rr::Speaker steam{"steam", {}, -2500, 0, 26};
    check(steam.due(0) && steam.due(26) && !steam.due(25), "without a start at once");
}

RE_TEST_DATA(sound_obstacles_of_the_maps) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto speakers = [&](const char* map) { return rr::load_speakers(paks, rr::load_map(paks, map)); };
    check(speakers("a-01").empty(), "none in Red Star 1");
    std::map<std::string, rr::Speaker> kinds;
    for (const char* map : {"a-02", "a-04"})
        for (const rr::Speaker& s : speakers(map)) kinds[s.name] = s;
    check(kinds.count("air-in") && kinds["air-in"].start == 25 && kinds["air-in"].every == 100 &&
              kinds["air-in"].volume == -1200,
          "the pump draws air");
    check(kinds.count("air-out") && kinds["air-out"].start == 55 && kinds["air-out"].every == 100, "and lets it out");
    for (const auto& [kind, speaker] : kinds) check(kind != "fan" && kind != "fan2", "the fans are silent");
    size_t steaming = 0;
    for (const std::string& map : rr::map_names(paks)) {
        for (const rr::Speaker& s : speakers(map.c_str())) {
            check(paks.contains("wav/" + s.name + ".wav"), s.name);
            steaming += s.name == "steam" && s.volume == -2500 && s.every == 26;
        }
    }
    check(steaming > 0, "steam somewhere");
}

// Impacts and explosions of a fight, each at the place where it happens.
RE_TEST_DATA(sound_impacts_and_explosions) {
    {
        Field field(game_dir, 1);
        const std::pair<size_t, size_t> pair = duel(field.world(), 0, 0);  // chain gun
        const size_t attacker = pair.first, victim = pair.second;
        std::vector<rr::Cue> all;
        const auto& robots = field.world().robots();
        for (int i = 0; i < 4000 && !robots[victim].dead; ++i) {
            field.mission.frame({});
            for (const rr::Cue& cue : field.mission.take_sounds()) all.push_back(cue);
        }
        check(robots[victim].dead, "the victim is destroyed");
        const auto shots = named(all, "wa-chain"), bang = named(all, "expl_big");
        check(!shots.empty() &&
                  std::any_of(shots.begin(), shots.end(),
                              [&](const rr::Cue& c) { return at(c, robots[attacker].x, robots[attacker].y); }),
              "the chain gun is heard at the robot that fires");
        const size_t ricochets = named(all, "ricoch1").size() + named(all, "ricoch2").size();
        check(ricochets > 0, "bullets glance off: " + std::to_string(ricochets));
        check(bang.size() >= 1 && bang.back().volume == 0 && at(bang.back(), robots[victim].x, robots[victim].y),
              "it blows up where it stands");
        std::vector<rr::Cue> bounces, money;
        for (int i = 0; i < 200 && money.empty(); ++i) {
            field.mission.frame({});
            const std::vector<rr::Cue> cues = field.mission.take_sounds();
            for (const rr::Cue& cue : named(cues, "bounce")) bounces.push_back(cue);
            money = named(cues, "money");
        }
        check(!bounces.empty(), "its pieces bounce");
        check(money.size() == 1 && money[0].source != 0 && field.mission.moving_sources().count(money[0].source) == 1,
              "its soul sets off and takes its sound along");
    }
    {
        Field field(game_dir, 1);
        duel(field.world(), 1, 6);  // rocket launcher
        const auto launch = field.until("wa-rockt", 2000);
        check(!launch.empty() && launch[0].source != 0, "a rocket");
        if (launch.empty()) return;
        const auto placed = field.mission.moving_sources();
        const auto rocket = placed.find(launch[0].source);
        check(rocket != placed.end(), "takes its sound along");
        if (rocket == placed.end()) return;
        for (int i = 0; i < 4; ++i) field.mission.frame({});
        const auto later = field.mission.moving_sources();
        const auto moved = later.find(launch[0].source);
        check(moved != later.end() && (moved->second.x != rocket->second.x || moved->second.y != rocket->second.y),
              "to where it flies");
    }
}

// The way from the mission into the mixer: volume and panning of the voices, with an ear that is moved about.
RE_TEST_DATA(sound_positions_reach_the_mixer) {
    const std::string folder = rr::find_pak_folder(rr::test::path_of_argument(game_dir));
    const rr::PakSet paks(folder);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    std::map<std::string, std::string> ini;
    rr::Game game(paks, *renderer, rr::test::temp_folder("rr-heard"), {}, 1);
    game.add_internal_menu({[](const char*, const char*) { return std::optional<std::string>(); },
                            [](const char*, const char*, const std::string&) {}},
                           true);
    const auto press = [&](int key) {
        game.input({rr::Event::Type::kKey, 0, 0, key});
        game.input({rr::Event::Type::kKeyUp, 0, 0, key});
    };
    for (int i = 0; i < 100; ++i) game.frame();
    press(re::kVkF10), press(re::kVkPrior), press(re::kVkDown), press(re::kVkDown), press(re::kVkReturn);
    check(game.mission() != nullptr, "in Red Star 1");
    if (!game.mission()) return;
    rr::Mixer mixer(44100);
    rr::Soundscape scape(paks, mixer, rr::test::temp_folder("rr-heard-paks"));
    game.take_sounds();
    const rr::Camera ear = game.heard()->camera();
    const auto cue = [&](float dx, const char* name = "wav/nuke.wav") {
        return rr::Cue{name, 0, rr::Place{ear.x + dx, ear.y, 0}};
    };
    const auto heard = [&](const rr::Cue& start) {
        scape.update(game, {start});
        check(!scape.voices().empty(), "a voice");
        return scape.voices().empty() ? rr::Loudness{} : scape.voices().back().loudness;
    };
    const rr::Loudness beside = rr::loudness_at(ear, {ear.x + 1500, ear.y, 0});
    const rr::Loudness got = heard(cue(1500));
    check(beside.volume < 0 && got.volume == beside.volume - 1 && got.pan == beside.pan && got.pan != 0,
          "volume and panning of the place, less the volume of the effects: " + std::to_string(got.volume) + " " +
              std::to_string(got.pan));
    rr::SoundSettings settings;
    settings.effects = 30;
    settings.reverse_stereo = true;
    scape.set(settings);
    const rr::Loudness swapped = heard(cue(1500));
    check(swapped.volume == beside.volume - 512 && swapped.pan == -beside.pan, "other settings");
    scape.set({});
    check(heard(cue(6000)).volume == rr::kSilent, "too far away");
    check(heard({"wav/click.wav"}).volume == -101, "without a place it is everywhere the same");
    const size_t voices = scape.voices().size();
    heard({"wav/click.wav"});
    check(scape.voices().size() == voices, "and starts over");
    check(heard({"wav/teksty.wav", -500}).volume == -601, "with a volume of its own");
    check(heard(cue(0, "wav/none.wav")).volume != 1, "a sound that is not there is none");

    press(re::kVkF10);
    scape.update(game, {});
    bool hushed = true;
    for (const auto& voice : scape.voices()) hushed &= !voice.cue.at || voice.loudness.volume == rr::kSilent;
    check(game.paused() && hushed, "nothing of the mission is heard behind the settings");
}

// The track for what is on screen (rr_soft.exe 0x4e8740), in docs/exploration.md.
RE_TEST_DATA(sound_track_of_every_screen_and_mission) {
    const std::string folder = rr::find_pak_folder(rr::test::path_of_argument(game_dir));
    const rr::PakSet paks(folder);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string saves = rr::test::temp_folder("rr-tracks");
    for (int slot = 1; slot <= 9; ++slot) rr::test::remove_file(saves + "/rr-save" + std::to_string(slot) + ".txt");
    rr::Game game(paks, *renderer, saves);
    game.add_internal_menu({[](const char*, const char*) { return std::optional<std::string>(); },
                            [](const char*, const char*, const std::string&) {}},
                           true);
    const auto press = [&](int key) {
        game.input({rr::Event::Type::kKey, 0, 0, key});
        game.input({rr::Event::Type::kKeyUp, 0, 0, key});
    };
    const auto frames = [&](int count) {
        for (int i = 0; i < count; ++i) game.frame();
    };
    check(game.menu().screen() == rr::Menu::Screen::kIntro && game.music().track == 0, "the first start is silent");
    press(re::kVkEscape);
    check(game.menu().screen() == rr::Menu::Screen::kChoose && game.music().track == 0, "so is the choice of a side");

    const auto row = [&](const std::string& start) { return game.internal_menu()->selected().rfind(start, 0) == 0; };
    // Steps through the maps of the teleporter, then goes there.
    const auto teleport = [&](int steps, int key) {
        press(re::kVkF10);  // opens where it was left
        for (int i = 0; i < 2 && !row("Cheats"); ++i) press(re::kVkPrior);
        for (int i = 0; i < 4 && !row("Cheats level"); ++i) press(re::kVkUp);
        for (int i = 0; i < steps; ++i) press(key);
        press(re::kVkDown), press(re::kVkDown), press(re::kVkReturn);
    };
    const auto plays = [&](int side, int level) {
        const int wanted = 3 + (level - 1) % 7;
        check(game.mission() && game.menu().side() == side && game.menu().level() == level &&
                  game.music().track == wanted && !game.music().repeats,
              (side == 0 ? "Red Star " : "Terraflux ") + std::to_string(level) + ": track " +
                  std::to_string(game.music().track));
    };
    for (int level = 1; level <= 16; ++level) {
        teleport(level > 1 ? 1 : 0, re::kVkRight);
        plays(0, level);
    }
    // The side makes no difference, 0x4e8740 does not ask for it.
    teleport(1, re::kVkRight);
    plays(1, 1);
    teleport(4, re::kVkRight);
    plays(1, 5);
    teleport(11, re::kVkRight);
    plays(1, 16);
    press(re::kVkEscape);
    check(game.menu().side() == 1 && game.music().track == 4, "the room over a mission of Terraflux keeps its music");
    press(re::kVkEscape);
    teleport(16, re::kVkLeft);
    plays(0, 16);
    // From one to the next, and after the last again the first.
    std::vector<int> played;
    for (int i = 0; i < 7; ++i) {
        game.next_track();
        played.push_back(game.music().track);
    }
    check(played == std::vector<int>{5, 6, 7, 8, 9, 3, 4}, "one after the other");

    // Lost: the mission starts again and the music goes on. The last one won: the credits, then the hideout.
    const auto decided = [&](rr::Outcome outcome) {
        game.mission()->world()->decide(outcome);
        frames(5);
        press(re::kVkReturn);
        frames(400);
    };
    decided(rr::Outcome::kLost);
    check(game.mission() && game.mission()->world()->outcome() == rr::Outcome::kRunning && game.music().track == 4,
          "a mission lost and begun again keeps the track");
    decided(rr::Outcome::kWon);
    check(game.credits() && game.music().track == 8 && game.music().repeats, "the credits");
    press(re::kVkEscape);
    frames(5);
    check(!game.credits() && game.music().track == 2 && game.music().repeats, "the hideout");

    const std::string films = folder + "/../PAK2";
    if (!re::file_exists(re::native_path(films + "/topware.avi"))) return;
    rr::Game shown(paks, *renderer, saves, films, 1);
    check(shown.films() && shown.music().track == 0, "silent while a film runs");
    for (int i = 0; i < 5 && shown.films(); ++i) {
        shown.input({rr::Event::Type::kKey, 0, 0, re::kVkEscape});
        shown.input({rr::Event::Type::kKeyUp, 0, 0, re::kVkEscape});
    }
    check(!shown.films() && shown.music().track == 2, "then the main menu");
}

// The files of the tracks on their way into the mixer, and a game folder without music.
RE_TEST_DATA(sound_music_plays_from_the_game_folder) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string folder = music_folder("rr-music");
    rr::test::make_folder(folder + "/PAK");
    rr::Game game(paks, *renderer, rr::test::temp_folder("rr-music-saves"), {}, 1);
    rr::Mixer mixer(8000);
    {
        rr::Soundscape silent(paks, mixer, folder + "/PAK");
        silent.update(game, {});
        check(silent.track() == 2 && !mixer.music_playing(), "silent without the files");
    }
    rr::test::make_folder(folder + "/MUSIC");
    rr::test::write_file(folder + "/MUSIC/Track02.ogg", rr::test::tone_ogg());
    {
        rr::Soundscape off(paks, mixer, folder + "/PAK", false);
        off.update(game, {});
        check(off.track() == 0 && !mixer.music_playing(), "and where nobody wants it");
    }
    rr::Soundscape scape(paks, mixer, folder + "/PAK");
    scape.update(game, {});
    check(scape.track() == 2 && mixer.music_playing(), "track 2 in the menu");
    std::vector<int16_t> out(2 * 8000);
    mixer.render(out.data(), 8000);
    const int soft = *std::max_element(out.begin(), out.end());
    rr::SoundSettings loud;
    loud.music = 90;
    scape.set(loud);
    mixer.render(out.data(), 8000);
    const int three_times = *std::max_element(out.begin(), out.end());
    check(soft > 1000 && about(three_times, 3.0 * soft, 0.1 * soft),
          "as loud as the setting says: " + std::to_string(soft) + " " + std::to_string(three_times));
}

// The game has no recorded speech: its .wav files are effects, and no line of a talk names one.
RE_TEST_DATA(sound_talks_have_no_voices) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    size_t waves = 0, talks = 0;
    double longest = 0;
    for (const std::string& name : paks.names()) {
        const bool wave = name.size() > 4 && name.compare(name.size() - 4, 4, ".wav") == 0;
        const bool talk = name.size() > 4 && name.compare(name.size() - 4, 4, ".dlg") == 0;
        if (!wave && !talk) continue;
        const std::vector<uint8_t> data = paks.read(name);
        if (wave) {
            ++waves;
            const rr::Sample sample = rr::parse_wav(data);
            check(name.rfind("wav/", 0) == 0 && sample.data, name + " is an effect");
            if (!sample.data) continue;
            const uint32_t rate = sample.format[8] | sample.format[9] << 8 | sample.format[10] << 16;
            longest = std::max(longest, rate ? static_cast<double>(sample.size) / rate : 0);
        } else {
            ++talks;
            std::string text(data.begin(), data.end());
            std::transform(text.begin(), text.end(), text.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
            check(text.find(".wav") == std::string::npos, name + " names no sound");
        }
    }
    check(waves == 89 && talks > 0, std::to_string(waves) + " sounds, " + std::to_string(talks) + " talks");
    check(longest < 15, "none as long as a talk: " + std::to_string(longest) + " s");
}
